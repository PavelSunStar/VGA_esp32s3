#include "ZBuffer3D.h"
#include <esp_heap_caps.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <new>

namespace {
constexpr int TEX_SLOTS=32;
constexpr float QMAX=1073741824.0f;
static inline int loI(int a,int b){return a<b?a:b;}
static inline int hiI(int a,int b){return a>b?a:b;}
static inline float loF(float a,float b){return a<b?a:b;}
static inline float hiF(float a,float b){return a>b?a:b;}
static inline int pixelCeil(float x){return (int)ceilf(x-.5f);}
static inline uint32_t roundU(float f){return (uint32_t)llroundf(f);}
static inline int32_t fixed(float f){return (int32_t)lrintf(f*65536.0f);}
static void* allocFast(size_t n){
    void* p=heap_caps_malloc(n,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    return p?p:heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
}
static inline bool valid(float v){return isfinite(v)&&fabsf(v)<=1000000.0f;}
struct Projected {float x,y,q,u,v;};
struct Plane {uint32_t base,dx,dy;};
struct Edge {int32_t xl,xr,dl,dr;int16_t y0,y1;};
struct Packet {Edge edges[2];Plane q,u,v;uint8_t tex,color;bool perspective,solid;};
struct Candidate {uint16_t a,b,c;int16_t slot;uint16_t b0,b1;uint8_t tex,color;bool perspective,solid;};
struct Cache {Packet packet;int32_t owner;uint16_t last;};
struct Floor {float y,x0,z0,x1,z1,rx,rz;uint8_t tex;};
static inline uint32_t eval(const Plane& p,int x,int y){return p.base+p.dx*(uint32_t)x+p.dy*(uint32_t)y;}
static Plane makePlane(float a,float b,float c,float ux,float uy,float vx,float vy,float inv,int ax,int ay,float fx,float fy){
    float ab=b-a,ac=c-a,dx=(ab*vy-ac*uy)*inv,dy=(ux*ac-vx*ab)*inv;
    uint32_t qx=roundU(dx),qy=roundU(dy);
    return {roundU(a+fx*dx+fy*dy)-qx*(uint32_t)ax-qy*(uint32_t)ay,qx,qy};
}
static inline int clampTex(int v,int size){return v<0?0:v>=size?size-1:v;}
static inline uint8_t sample(const ZBuffer3D::Texture& t,int32_t u,int32_t v){
    return t.pixels[clampTex(v>>16,t.height)*t.width+clampTex(u>>16,t.width)];
}
static inline uint8_t sampleWrapped(const ZBuffer3D::Texture& t,uint32_t u,uint32_t v){
    // Normalized repeating 16.16 UV, works for any texture size.
    return t.pixels[((v&65535u)*t.height>>16)*t.width+((u&65535u)*t.width>>16)];
}
template<class Z> static inline uint32_t depthQ(uint32_t q){return sizeof(Z)==2?q>>15:q;}
static bool clipLinear(float a,float d,float l,float r,int& lo,int& hi){
    if(fabsf(d)<1e-8f)return a>=l&&a<r;
    float x=(l-a)/d,y=(r-a)/d;
    if(d>0){
        if(y<=lo||x>=hi)return false;
        if(x>lo)lo=(int)ceilf(x);
        if(y<hi)hi=(int)ceilf(y);
    }else{
        if(x<lo||y>=hi)return false;
        if(y>=lo)lo=(int)floorf(y)+1;
        if(x<hi-1)hi=(int)floorf(x)+1;
    }
    return lo<hi;
}
}

struct ZBuffer3D::Impl {
    Config cfg;
    Stats stat;
    Texture textures[TEX_SLOTS];
    bool opened=false,depthView=false;
    int W=0,H=0,x0=0,y0=0,x1=0,y1=0,band=0,bands=0,words=0;
    uint8_t* fb=nullptr;
    void* depth=nullptr;
    uint32_t* bins=nullptr;
    Candidate* candidates=nullptr;
    Projected* vertices=nullptr;
    Cache* cache=nullptr;
    uint16_t* slots=nullptr;
    Floor* floors=nullptr;
    int n=0,nv=0,nf=0,cacheN=0,freeN=0;
    float cx=0,cy=0,cz=0,cosY=1,sinY=0,cosP=1,sinP=0,focal=160,nearZ=.25f,farZ=100;
    float centerX=160,centerY=120,scaleQ=QMAX*.25f;
    ~Impl(){free(depth);free(bins);free(candidates);free(vertices);free(cache);free(slots);free(floors);}
    bool textureOK(uint8_t t) const {return t<TEX_SLOTS&&textures[t].pixels;}
    Vertex view(Vertex a)const {
        float x=a.x-cx,y=a.y-cy,z=a.z-cz;
        float xx=x*cosY-z*sinY,zz=x*sinY+z*cosY;
        return {xx,y*cosP-zz*sinP,y*sinP+zz*cosP,a.u,a.v};
    }
    float distance(const Vertex& v,int plane)const{
        switch(plane){
        case 0:return v.z-nearZ;case 1:return farZ-v.z;
        case 2:return v.x-(x0-centerX)*v.z/focal;
        case 3:return (x1-centerX)*v.z/focal-v.x;
        case 4:return (centerY-y0)*v.z/focal-v.y;
        default:return v.y-(centerY-y1)*v.z/focal;
        }
    }
    static Vertex mix(const Vertex& a,const Vertex& b,float k){
        return {a.x+(b.x-a.x)*k,a.y+(b.y-a.y)*k,a.z+(b.z-a.z)*k,a.u+(b.u-a.u)*k,a.v+(b.v-a.v)*k};
    }
    bool poly(const Vertex* input,int count,uint8_t tex,uint8_t col,bool solid,Mapping mapping,Cull cull){
        if(!opened||(!solid&&!textureOK(tex)))return false;
        uint32_t started=micros();
        Vertex a[16],b[16];
        for(int i=0;i<count;i++){
            const Vertex& p=input[i];
            if(!valid(p.x)||!valid(p.y)||!valid(p.z)||!valid(p.u)||!valid(p.v)||p.u<0||p.u>1||p.v<0||p.v>1)return false;
            a[i]=p;
        }
        // Six-plane clipping keeps projected edges bounded even near the camera.
        for(int j=0;j<6&&count>=3;j++){
            int m=0;
            for(int i=0;i<count;i++){
                const Vertex& p=a[i];const Vertex& q=a[(i+1)%count];
                float dp=distance(p,j),dq=distance(q,j);
                if(dp>=0)b[m++]=p;
                if((dp>=0)!=(dq>=0))b[m++]=mix(p,q,dp/(dp-dq));
            }
            count=m;memcpy(a,b,m*sizeof(Vertex));
        }
        if(count<3){stat.geometryUs+=micros()-started;return true;}
        if(nv+count>cfg.maxVertices||n+count-2>cfg.maxTriangles){
            stat.dropped+=count-2;stat.geometryUs+=micros()-started;return false;
        }
        int base=nv;
        int tw=solid?1:textures[tex].width,th=solid?1:textures[tex].height;
        for(int i=0;i<count;i++){
            float inv=1.0f/a[i].z;
            vertices[nv++]={centerX+a[i].x*focal*inv,centerY-a[i].y*focal*inv,scaleQ*inv,a[i].u*tw,a[i].v*th};
        }
        for(int i=1;i<count-1;i++){
            const Projected& p=vertices[base];const Projected& q=vertices[base+i];const Projected& r=vertices[base+i+1];
            float det=(q.x-p.x)*(r.y-p.y)-(q.y-p.y)*(r.x-p.x);
            if(fabsf(det)<.00001f||(cull==Cull::Back&&det<=0)||(cull==Cull::Front&&det>=0)){stat.culled++;continue;}
            int top=hiI(y0,pixelCeil(loF(p.y,loF(q.y,r.y)))),bottom=loI(y1,pixelCeil(hiF(p.y,hiF(q.y,r.y))));
            int left=hiI(x0,pixelCeil(loF(p.x,loF(q.x,r.x)))),right=loI(x1,pixelCeil(hiF(p.x,hiF(q.x,r.x))));
            if(top>=bottom||left>=right)continue;
            int k=n++;
            Candidate& t=candidates[k];
            t={(uint16_t)base,(uint16_t)(base+i),(uint16_t)(base+i+1),-1,(uint16_t)(top/band),(uint16_t)((bottom-1)/band),tex,col,mapping==Mapping::Perspective&&!solid,solid};
            for(int j=t.b0;j<=t.b1;j++)bins[j*words+(k>>5)]|=1u<<(k&31);
        }
        stat.vertices=nv;stat.triangles=n;stat.geometryUs+=micros()-started;return true;
    }
    void edge(Edge& e,const Projected& a,const Projected& b,const Projected& p,float slope,bool left,int top,int bottom){
        e.y0=e.y1=0;if(top>=bottom||b.y<=a.y)return;
        float s=(b.x-a.x)/(b.y-a.y),y=top+.5f;
        float x=a.x+(y-a.y)*s,l=p.x+(y-p.y)*slope;
        e.xl=fixed(left?x:l);e.xr=fixed(left?l:x);
        e.dl=bottom-top>1?fixed(left?s:slope):0;e.dr=bottom-top>1?fixed(left?slope:s):0;
        e.y0=top;e.y1=bottom;
    }
    bool prepare(const Candidate& c,Packet& t){
        const Projected &a=vertices[c.a],&b=vertices[c.b],&d=vertices[c.c];
        const Projected *p=&a,*r=&b,*s=&d,*tmp;
        if(p->y>r->y){tmp=p;p=r;r=tmp;}
        if(r->y>s->y){tmp=r;r=s;s=tmp;}
        if(p->y>r->y){tmp=p;p=r;r=tmp;}
        int top=hiI(y0,pixelCeil(p->y)),mid=pixelCeil(r->y),bottom=loI(y1,pixelCeil(s->y));
        if(top>=bottom||s->y<=p->y)return false;
        float sl=(s->x-p->x)/(s->y-p->y);
        bool shortLeft=r->x<p->x+(r->y-p->y)*sl;
        edge(t.edges[0],*p,*r,*p,sl,shortLeft,top,loI(bottom,mid));
        edge(t.edges[1],*r,*s,*p,sl,shortLeft,hiI(top,mid),bottom);
        float ux=b.x-a.x,uy=b.y-a.y,vx=d.x-a.x,vy=d.y-a.y;
        float det=ux*vy-uy*vx;
        if(fabsf(det)<.00001f)return false;
        float inv=1.0f/det;int ax=(int)a.x,ay=(int)a.y;
        float fx=ax+.5f-a.x,fy=ay+.5f-a.y;
        t.q=makePlane(a.q,b.q,d.q,ux,uy,vx,vy,inv,ax,ay,fx,fy);
        t.tex=c.tex;t.color=c.color;t.perspective=c.perspective;t.solid=c.solid;
        if(!c.solid){
            if(c.perspective){
                t.u=makePlane(a.u*a.q/256,b.u*b.q/256,d.u*d.q/256,ux,uy,vx,vy,inv,ax,ay,fx,fy);
                t.v=makePlane(a.v*a.q/256,b.v*b.q/256,d.v*d.q/256,ux,uy,vx,vy,inv,ax,ay,fx,fy);
            }else{
                t.u=makePlane(a.u*65536,b.u*65536,d.u*65536,ux,uy,vx,vy,inv,ax,ay,fx,fy);
                t.v=makePlane(a.v*65536,b.v*65536,d.v*65536,ux,uy,vx,vy,inv,ax,ay,fx,fy);
            }
        }
        return true;
    }
    template<class Z> void half(const Edge& e,const Packet& t,int top,int bottom){
        int ys=hiI(top,e.y0),ye=loI(bottom,e.y1);if(ys>=ye)return;
        int off=ys-e.y0;int32_t xl=e.xl+e.dl*off,xr=e.xr+e.dr*off;
        uint32_t qr=eval(t.q,0,ys),ur=t.solid?0:eval(t.u,0,ys),vr=t.solid?0:eval(t.v,0,ys);
        Z* zrow=(Z*)depth+(ys-top)*W;uint8_t* drow=fb+ys*W;
        const Texture& tex=textures[t.tex];
        for(int y=ys;y<ye;y++){
            int l=hiI(x0,(xl+32767)>>16),r=loI(x1,(xr+32767)>>16),len=r-l;
            if(len>0){
                stat.fragments+=len;
                uint32_t q=qr+t.q.dx*(uint32_t)l;
                Z* z=zrow+l;uint8_t* dest=drow+l;
                if(t.solid){
                    for(int i=0;i<len;i++,q+=t.q.dx){
                        uint32_t zz=depthQ<Z>(q);
                        if(q<=uint32_t(QMAX+128)&&zz>z[i]){z[i]=(Z)zz;dest[i]=depthView?(uint8_t)loI(255,q>>22):t.color;}
                    }
                }else{
                    uint32_t u=ur+t.u.dx*(uint32_t)l,v=vr+t.v.dx*(uint32_t)l;
                    for(int i=0;i<len;i++,q+=t.q.dx,u+=t.u.dx,v+=t.v.dx){
                        uint32_t zz=depthQ<Z>(q);
                        if(q>uint32_t(QMAX+128)||zz<=z[i])continue;
                        uint8_t color;
                        if(t.perspective){
                            // One reciprocal shared by U and V; no coarse depth truncation.
                            float inv=256.0f/(float)q;
                            int uu=clampTex((int)((int32_t)u*inv),tex.width);
                            int vv=clampTex((int)((int32_t)v*inv),tex.height);
                            color=tex.pixels[vv*tex.width+uu];
                        }else color=sample(tex,(int32_t)u,(int32_t)v);
                        if(color==tex.transparent)continue;
                        z[i]=(Z)zz;dest[i]=depthView?(uint8_t)loI(255,q>>22):color;
                    }
                }
            }
            if(y+1<ye){xl+=e.dl;xr+=e.dr;}
            qr+=t.q.dy;if(!t.solid){ur+=t.u.dy;vr+=t.v.dy;}zrow+=W;drow+=W;
        }
    }
    template<class Z> void castFloor(const Floor& f,int top,int bottom,bool first){
        const Texture& tex=textures[f.tex];
        float invF=1.0f/focal,rx0=(.5f-centerX)*invF;
        float invX=f.rx/(f.x1-f.x0),invZ=f.rz/(f.z1-f.z0);
        for(int y=top;y<bottom;y++){
            float ry=(centerY-y-.5f)*invF,wy=ry*cosP+sinP;
            if(fabsf(wy)<1e-8f)continue;
            float t=(f.y-cy)/wy;if(t<nearZ||t>farZ)continue;
            float rz=cosP-ry*sinP;
            float ax=cx+t*(rx0*cosY+rz*sinY),az=cz+t*(-rx0*sinY+rz*cosY);
            float dx=t*cosY*invF,dz=-t*sinY*invF;
            int l=x0,r=x1;
            if(!clipLinear(ax,dx,f.x0,f.x1,l,r)||!clipLinear(az,dz,f.z0,f.z1,l,r))continue;
            uint32_t q=roundU(scaleQ/t),zz=depthQ<Z>(q);
            uint32_t u=roundU((ax+dx*l-f.x0)*invX*65536.0f),v=roundU((az+dz*l-f.z0)*invZ*65536.0f);
            uint32_t du=roundU(dx*invX*65536.0f),dv=roundU(dz*invZ*65536.0f);
            Z* z=(Z*)depth+(y-top)*W+l;uint8_t* dest=fb+y*W+l;
            stat.planePixels+=r-l;
            if(first&&tex.transparent<0&&!depthView){
                for(int i=0;i<r-l;i++,u+=du,v+=dv){z[i]=(Z)zz;dest[i]=sampleWrapped(tex,u,v);}
            }else{
                for(int i=0;i<r-l;i++,u+=du,v+=dv){
                    if(zz<=z[i])continue;uint8_t col=sampleWrapped(tex,u,v);
                    if(col==tex.transparent)continue;
                    z[i]=(Z)zz;dest[i]=depthView?(uint8_t)loI(255,q>>22):col;
                }
            }
        }
    }
    template<class Z> void render(){
        freeN=cacheN;for(int i=0;i<cacheN;i++){slots[i]=i;cache[i].owner=-1;}
        Packet local;
        for(int b=y0/band;b<=(y1-1)/band;b++){
            int top=hiI(y0,b*band),bottom=loI(y1,(b+1)*band);
            memset(depth,0,(size_t)W*(bottom-top)*sizeof(Z));
            for(int i=0;i<nf;i++)castFloor<Z>(floors[i],top,bottom,i==0);
            for(int i=0;i<cacheN;i++)if(cache[i].owner>=0&&cache[i].last<b){
                cache[i].owner=-1;slots[freeN++]=i;
            }
            for(int w=0;w<words;w++){
                uint32_t mask=bins[b*words+w];
                while(mask){
                    int k=w*32+__builtin_ctz(mask);mask&=mask-1;
                    Candidate& c=candidates[k];Packet* t=&local;
                    if(c.slot==-2)continue;
                    if(c.slot>=0){t=&cache[c.slot].packet;stat.cacheHits++;}
                    else if(c.b1>b&&freeN){
                        int slot=slots[--freeN];Cache& e=cache[slot];
                        if(!prepare(c,e.packet)){slots[freeN++]=slot;c.slot=-2;continue;}
                        c.slot=slot;e.owner=k;e.last=c.b1;t=&e.packet;
                    }else if(!prepare(c,local)){c.slot=-2;continue;}
                    half<Z>(t->edges[0],*t,top,bottom);half<Z>(t->edges[1],*t,top,bottom);
                }
            }
        }
    }
};

ZBuffer3D::ZBuffer3D(VGA_esp32& vga):_vga(vga),_p(nullptr){}
ZBuffer3D::~ZBuffer3D(){end();}
bool ZBuffer3D::begin(){return begin(Config());}
bool ZBuffer3D::begin(const Config& c){
    end();
    if(_vga.BPP()!=ColorDepth::BPP_8||!_vga.Buf()||_vga.Width()<1||_vga.Height()<1||
       _vga.Width()>2048||_vga.Height()>2048||!c.maxTriangles||c.maxVertices<3||!c.bandHeight)return false;
    Impl* p=new(std::nothrow) Impl;if(!p)return false;
    p->cfg=c;p->W=_vga.Width();p->H=_vga.Height();p->x1=p->W;p->y1=p->H;
    p->centerX=p->W*.5f;p->centerY=p->H*.5f;p->focal=p->H*.68f;
    p->words=(c.maxTriangles+31)/32;
    size_t bytes=c.depth==Depth::Z32?4:2;
    for(int h=loI(c.bandHeight,p->H);h>=1;h=h/2){
        p->band=h;p->bands=(p->H+h-1)/h;
        p->depth=heap_caps_malloc((size_t)p->W*h*bytes,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
        p->bins=(uint32_t*)allocFast((size_t)p->bands*p->words*4);
        if(p->depth&&p->bins)break;
        free(p->depth);free(p->bins);p->depth=nullptr;p->bins=nullptr;
    }
    p->candidates=(Candidate*)allocFast((size_t)c.maxTriangles*sizeof(Candidate));
    p->vertices=(Projected*)allocFast((size_t)c.maxVertices*sizeof(Projected));
    if(c.maxPlanes)p->floors=(Floor*)allocFast((size_t)c.maxPlanes*sizeof(Floor));
    for(int i=c.cacheSlots;i>0;i/=2){
        p->cache=(Cache*)heap_caps_malloc(i*sizeof(Cache),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
        p->slots=(uint16_t*)heap_caps_malloc(i*sizeof(uint16_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
        if(p->cache&&p->slots){p->cacheN=i;break;}
        free(p->cache);free(p->slots);p->cache=nullptr;p->slots=nullptr;
    }
    if(!p->depth||!p->bins||!p->candidates||!p->vertices||(c.maxPlanes&&!p->floors)){delete p;return false;}
    p->stat.depthBytes=p->W*p->band*bytes;_p=p;return true;
}
void ZBuffer3D::end(){delete _p;_p=nullptr;}
bool ZBuffer3D::ready()const{return _p!=nullptr;}
bool ZBuffer3D::setCamera(float x,float y,float z,float yaw,float pitch,float focal,float n,float f){
    if(!_p||_p->opened||!valid(x)||!valid(y)||!valid(z)||!valid(yaw)||!valid(pitch)||!valid(focal)||!valid(n)||!valid(f)||
       focal<1||n<.001f||f<=n||f/n>8192)return false;
    auto& p=*_p;p.cx=x;p.cy=y;p.cz=z;p.cosY=cosf(yaw);p.sinY=sinf(yaw);p.cosP=cosf(pitch);p.sinP=sinf(pitch);
    p.focal=focal;p.nearZ=n;p.farZ=f;p.scaleQ=QMAX*n;return true;
}
bool ZBuffer3D::setViewport(int x0,int y0,int x1,int y1){
    if(!_p||_p->opened||x0<0||y0<0||x1>_p->W||y1>_p->H||x0>=x1||y0>=y1)return false;
    _p->x0=x0;_p->y0=y0;_p->x1=x1;_p->y1=y1;return true;
}
void ZBuffer3D::setDepthView(bool enabled){if(_p&&!_p->opened)_p->depthView=enabled;}
bool ZBuffer3D::setTexture(uint8_t id,const Texture& t){
    if(!_p||_p->opened||id>=TEX_SLOTS||!t.pixels||!t.width||!t.height||t.width>256||t.height>256||t.transparent< -1||t.transparent>255)return false;
    _p->textures[id]=t;return true;
}
bool ZBuffer3D::beginFrame(bool clear,uint8_t col){
    if(!_p||_p->opened||!_vga.Buf()||_vga.BPP()!=ColorDepth::BPP_8||_vga.Width()!=_p->W||_vga.Height()!=_p->H)return false;
    auto& p=*_p;p.fb=(uint8_t*)_vga.Buf();p.n=p.nv=p.nf=0;
    uint32_t bytes=p.stat.depthBytes;p.stat=Stats();p.stat.depthBytes=bytes;
    memset(p.bins,0,(size_t)p.bands*p.words*4);
    if(clear)for(int y=p.y0;y<p.y1;y++)memset(p.fb+y*p.W+p.x0,col,p.x1-p.x0);
    p.opened=true;return true;
}
bool ZBuffer3D::triangleView(const Vertex& a,const Vertex& b,const Vertex& c,uint8_t tex,Mapping m,Cull cul){
    if(!_p)return false;Vertex v[]={a,b,c};return _p->poly(v,3,tex,0,false,m,cul);
}
bool ZBuffer3D::triangle(const Vertex& a,const Vertex& b,const Vertex& c,uint8_t tex,Mapping m,Cull cul){
    if(!_p)return false;return triangleView(_p->view(a),_p->view(b),_p->view(c),tex,m,cul);
}
bool ZBuffer3D::quad(const Vertex& a,const Vertex& b,const Vertex& c,const Vertex& d,uint8_t tex,Mapping m,Cull cul){
    if(!_p)return false;Vertex v[]={_p->view(a),_p->view(b),_p->view(c),_p->view(d)};return _p->poly(v,4,tex,0,false,m,cul);
}
bool ZBuffer3D::solidTriangle(const Vertex& a,const Vertex& b,const Vertex& c,uint8_t color,Cull cul){
    if(!_p)return false;Vertex v[]={_p->view(a),_p->view(b),_p->view(c)};return _p->poly(v,3,0,color,true,Mapping::Affine,cul);
}
bool ZBuffer3D::billboard(float x,float y,float z,float w,float h,float angle,uint8_t tex){
    if(!_p||!valid(w)||!valid(h)||!valid(angle)||w<=0||h<=0)return false;
    Vertex ctr=_p->view({x,y,z,0,0});float c=cosf(angle),s=sinf(angle);
    Vertex p[4];float a[]={-.5f,.5f,.5f,-.5f},b[]={.5f,.5f,-.5f,-.5f};
    for(int i=0;i<4;i++){float xx=a[i]*w,yy=b[i]*h;p[i]={ctr.x+xx*c-yy*s,ctr.y+xx*s+yy*c,ctr.z,(i==1||i==2)?1.f:0.f,i>=2?1.f:0.f};}
    return _p->poly(p,4,tex,0,false,Mapping::Affine,Cull::None);
}
bool ZBuffer3D::horizontalPlane(float y,float x0,float z0,float x1,float z1,uint8_t tex,float rx,float rz){
    if(!_p||!_p->opened||!_p->textureOK(tex)||!valid(y)||!valid(x0)||!valid(z0)||!valid(x1)||!valid(z1)||
       !valid(rx)||!valid(rz)||x1-x0<.001f||z1-z0<.001f||rx<1||rz<1||rx>256||rz>256)return false;
    if(_p->nf>=_p->cfg.maxPlanes){_p->stat.dropped++;return false;}
    _p->floors[_p->nf++]={y,x0,z0,x1,z1,rx,rz,tex};return true;
}
bool ZBuffer3D::flush(){
    if(!_p||!_p->opened)return false;
    auto& p=*_p;uint32_t started=micros();
    if(p.cfg.depth==Depth::Z32)p.render<uint32_t>();else p.render<uint16_t>();
    p.stat.rasterUs=micros()-started;p.opened=false;return p.stat.dropped==0;
}
const ZBuffer3D::Stats& ZBuffer3D::stats()const{static const Stats empty;return _p?_p->stat:empty;}
