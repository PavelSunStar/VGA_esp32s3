#include "Renderer3D.h"
#include <algorithm>
#include <esp_cpu.h>
#define MARK() (profiling ? esp_cpu_get_cycle_count() : 0U)
#define END(field) do { if(profiling) profile.field += esp_cpu_get_cycle_count()-stamp; } while(0)

void Renderer3D::setCamera(const Mat3& m,vec3 e,float f,float n){
    view=m; eye=e; focal=f>0?f:150; nearZ=n>0?n:0.25f;
}
void Renderer3D::beginFrame(bool w){ count=0; stats=Stats(); profile=Profile(); wire=w; }
bool Renderer3D::prepareNormals(const Mesh& mesh,vec3* out){
    if(!out || !mesh.vertices || !mesh.faces) return false;
    for(unsigned i=0;i<mesh.faceCount;i++){
        const Face& f=mesh.faces[i];
        if(f.a>=mesh.vertexCount || f.b>=mesh.vertexCount || f.c>=mesh.vertexCount) return false;
        vec3 n=(mesh.vertices[f.b]-mesh.vertices[f.a]).cross(mesh.vertices[f.c]-mesh.vertices[f.a]);
        out[i]=n.normalized();
    }
    return true;
}
Renderer3D::Point Renderer3D::project(const vec3& p){
    if(p.z<nearZ) return {0,0,false};
    float k=focal/p.z, x=vga.Width()*0.5f+p.x*k,y=vga.Height()*0.5f-p.y*k;
    if(!isfinite(x)||!isfinite(y)||fabsf(x)>8192||fabsf(y)>8192) return {0,0,false};
    return {(int16_t)x,(int16_t)y,true};
}
void Renderer3D::emit(Point a,Point b,Point c,float depth,uint16_t color){
    if(!a.valid||!b.valid||!c.valid||!isfinite(depth)||count==MAX_T){++stats.dropped;return;}
    Tri& t=queue[count++]; t.x[0]=a.x;t.x[1]=b.x;t.x[2]=c.x;
    t.y[0]=a.y;t.y[1]=b.y;t.y[2]=c.y;t.depth=depth;t.color=color;
}
void Renderer3D::submit(const Mesh& mesh,const Mat3& rotation,vec3 position,float scale){
    if(!mesh.vertices || !mesh.faces || mesh.vertexCount>MAX_V || scale<=0){ ++stats.dropped; return; }
    uint32_t start=micros();
    uint32_t stamp=MARK();
    Mat3 m=Matrix3D::multiply(view,rotation);
    vec3 offset=Matrix3D::transform(view,position-eye);
    Mat3 ms=m;
    for(unsigned i=0;i<3;i++) for(unsigned j=0;j<3;j++) ms.m[i][j]*=scale;
    const float cx=vga.Width()*0.5f, cy=vga.Height()*0.5f;
    END(setup); stamp=MARK();
    for(unsigned i=0;i<mesh.vertexCount;i++){
        vec3 p=Matrix3D::transform(ms,mesh.vertices[i])+offset;
        vertices[i]=p;
        Point q={0,0,false};
        if(p.z>=nearZ){
            float k=focal/p.z, x=cx+p.x*k, y=cy-p.y*k;
            if(x>=-8192 && x<=8192 && y>=-8192 && y<=8192)
                q={(int16_t)x,(int16_t)y,true};
        }
        projected[i]=q;
    }
    END(transform); stamp=MARK();
    Mat3 inv=Matrix3D::transpose(m);
    vec3 localLight=Matrix3D::transform(inv,vec3(-0.36f,0.48f,-0.8f));
    vec3 localOffset=Matrix3D::transform(inv,offset)*(1.0f/scale);
    END(setup);
    stats.vertices+=mesh.vertexCount;
    for(unsigned i=0;i<mesh.faceCount;i++){
        const Face& f=mesh.faces[i];
        if(f.a>=mesh.vertexCount || f.b>=mesh.vertexCount || f.c>=mesh.vertexCount){ ++stats.dropped; continue; }
        
        stamp=MARK();
        float light;
        if(mesh.normals){
            const vec3& normal=mesh.normals[i];
            if(normal.dot(mesh.vertices[f.a]+localOffset)>=0){END(cull); ++stats.culled;continue;}
            END(cull); stamp=MARK();
            light=normal.dot(localLight);
        }else{
            const vec3& a=vertices[f.a];
            vec3 normal=(vertices[f.b]-a).cross(vertices[f.c]-a);
            if(normal.dot(a)>=0){END(cull); ++stats.culled;continue;}
            END(cull); stamp=MARK();
            light=normal.normalized().dot(vec3(-0.36f,0.48f,-0.8f));
        }
        light=0.28f+0.72f*(light>0?light:0);
        // RGB332 direct color
        unsigned r=((f.color>>5)&7)*light+0.5f,g=((f.color>>2)&7)*light+0.5f,b=(f.color&3)*light+0.5f;
        uint16_t color=(r<<5)|(g<<2)|b;
        END(light); stamp=MARK();
        const float za=vertices[f.a].z, zb=vertices[f.b].z, zc=vertices[f.c].z;
        if(za>=nearZ && zb>=nearZ && zc>=nearZ){
            END(clip); stamp=MARK();
            emit(projected[f.a],projected[f.b],projected[f.c],(za+zb+zc)/3,color);
            END(queue);
            continue;
        }
        ++stats.clipped;
        vec3 p[3]={vertices[f.a],vertices[f.b],vertices[f.c]};
        vec3 out[4]; unsigned n=0;
        for(unsigned j=0;j<3;j++){
            vec3 a=p[j],b=p[(j+1)%3]; bool ia=a.z>=nearZ,ib=b.z>=nearZ;
            if(ia) out[n++]=a;
            if(ia!=ib){ vec3 q=a+(b-a)*((nearZ-a.z)/(b.z-a.z)); q.z=nearZ; out[n++]=q; }
        }
        END(clip);
        for(unsigned j=1;j+1<n;j++){
            stamp=MARK();
            Point a=project(out[0]), b=project(out[j]), c=project(out[j+1]);
            float depth=(out[0].z+out[j].z+out[j+1].z)/3;
            END(clip); stamp=MARK();
            emit(a,b,c,depth,color); END(queue);
        }
    }
    stats.geometryUs+=micros()-start;
}
void Renderer3D::sortBuckets(){
    if(!count) return;
    float lo=queue[0].depth, hi=lo;
    for(unsigned i=1;i<count;i++){
        float z=queue[i].depth;
        if(z<lo) lo=z;
        if(z>hi) hi=z;
    }
    float range=hi-lo;
    float factor=range>0 ? 255.0f/range : 0.0f;
    if(!isfinite(factor)) factor=0;
    auto bucket=[&](float z)->unsigned{
        float k=(z-lo)*factor;
        return k>=255 ? 255 : (k>0 ? (unsigned)k : 0);
    };
    for(unsigned b=0;b<BUCKETS;b++) cursor[b]=0;
    for(unsigned i=0;i<count;i++) ++cursor[bucket(queue[i].depth)];
    offsets[BUCKETS]=0;
    for(int b=BUCKETS-1;b>=0;b--){
        offsets[b]=offsets[b+1]+cursor[b];
        cursor[b]=offsets[b+1];
    }
    for(unsigned i=0;i<count;i++) order[cursor[bucket(queue[i].depth)]++]=i;
    if(sortMode==SortMode::BUCKET_EXACT){
        for(unsigned b=0;b<BUCKETS;b++){
            std::sort(order+offsets[b+1],order+offsets[b],
                [&](uint16_t a,uint16_t c){ return queue[a].depth>queue[c].depth; });
        }
    }
}
void Renderer3D::flush(){
    uint32_t start=micros();
    if(sortMode==SortMode::STANDARD)
        std::sort(queue,queue+count,[](const Tri& a,const Tri& b){return a.depth>b.depth;});
    else sortBuckets();
    stats.sortUs+=micros()-start; start=micros();
    for(unsigned i=0;i<count;i++){
        const Tri& t=queue[sortMode==SortMode::STANDARD ? i : order[i]]; const int16_t* x=t.x; const int16_t* y=t.y;
        if(wire){ for(int j=0;j<3;j++) vga.line(x[j],y[j],x[(j+1)%3],y[(j+1)%3],t.color); }
        else vga.fillTriangle(x[0],y[0],x[1],y[1],x[2],y[2],t.color);
        ++stats.triangles;
    }
    stats.rasterUs+=micros()-start;
    count=0;
}
