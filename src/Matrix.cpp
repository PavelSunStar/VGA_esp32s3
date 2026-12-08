#include "Matrix.h"

namespace Matrix {
    Affine2D identity(){
        return {1.0f, 0.0f, 0.0f,
                0.0f, 1.0f, 0.0f};
    }

    Affine2D translation(float tx, float ty){
        return {1.0f, 0.0f, tx,
                0.0f, 1.0f, ty};
    }

    Affine2D scale(float sx, float sy){
        return {sx,   0.0f, 0.0f,
                0.0f, sy,   0.0f};
    }

    Affine2D rotate(float rad){
        float s = sinf(rad);
        float c = cosf(rad);
        return {c, -s, 0.0f,
                s,  c, 0.0f};
    }

    Affine2D shear(float sx, float sy){
        return {1.0f, sx,   0.0f,
                sy,   1.0f, 0.0f};
    }

    Affine2D multiply(const Affine2D& m1, const Affine2D& m2){
        return {
            m1.a * m2.a + m1.b * m2.d,
            m1.a * m2.b + m1.b * m2.e,
            m1.a * m2.c + m1.b * m2.f + m1.c,

            m1.d * m2.a + m1.e * m2.d,
            m1.d * m2.b + m1.e * m2.e,
            m1.d * m2.c + m1.e * m2.f + m1.f
        };
    }

    void forward(const Affine2D& m, float x, float y, float& outx, float& outy){
        outx = m.a * x + m.b * y + m.c;
        outy = m.d * x + m.e * y + m.f;
    }

    RectBounds bounds(const Affine2D& m, float w, float h){
        const float ax=m.a*w, bx=m.b*h, ay=m.d*w, by=m.e*h;
        return {m.c+(ax<0?ax:0)+(bx<0?bx:0), m.f+(ay<0?ay:0)+(by<0?by:0),
                m.c+(ax>0?ax:0)+(bx>0?bx:0), m.f+(ay>0?ay:0)+(by>0?by:0)};
    }

    bool invert(Affine2DInv &out, const Affine2D &m){
        float det = m.a * m.e - m.b * m.d;
        if (fabsf(det) < 1e-6f) return false;

        float d = (float)FP_ONE / det;
        const float q[6]={d*m.e,-d*m.b,d*(m.b*m.f-m.e*m.c),-d*m.d,d*m.a,d*(m.d*m.c-m.a*m.f)};
        int32_t v[6];
        for(int i=0;i<6;++i){float r=roundf(q[i]);if(!isfinite(r)||r>=2147483648.0f||r< -2147483648.0f)return false;v[i]=(int32_t)r;}
        out={v[0],v[1],v[2],v[3],v[4],v[5]};
        return true;
    }
    
    Affine2D make(float dst_x, float dst_y, float src_x, float src_y, float angle, float zoom_x, float zoom_y){
        //const float rad   = fmodf(angle, 360.0f) * deg_to_rad;
        const float sin_f = sinf(angle); //sinf(rad);
        const float cos_f = cosf(angle); //cosf(rad);

        Affine2D m;
        m.a =  cos_f * zoom_x;
        m.b = -sin_f * zoom_y;
        m.c =  dst_x - src_x * m.a - src_y * m.b;
        m.d =  sin_f * zoom_x;
        m.e =  cos_f * zoom_y;
        m.f =  dst_y - src_x * m.d - src_y * m.e;

        return m;
    }  
    
    Affine2D make(float dst_x, float dst_y, float src_x, float src_y, float angle, float zoom_x, float zoom_y, float shear_x, float shear_y){
        const float rad = fmodf(angle, 360.0f) * deg_to_rad;

        const float c=cosf(rad), s=sinf(rad);
        Affine2D m;
        m.a=(c-s*shear_y)*zoom_x;
        m.b=(c*shear_x-s)*zoom_y;
        m.d=(s+c*shear_y)*zoom_x;
        m.e=(s*shear_x+c)*zoom_y;
        m.c=dst_x-m.a*src_x-m.b*src_y;
        m.f=dst_y-m.d*src_x-m.e*src_y;
        return m;
    }
}

namespace {
    template<int N,class M> M mul(const M& a,const M& b){
        M r={}; for(int i=0;i<N;++i) for(int j=0;j<N;++j){
            float v=a.m[i][0]*b.m[0][j];
            for(int k=1;k<N;++k) v+=a.m[i][k]*b.m[k][j];
            r.m[i][j]=v;
        } return r;
    }
    template<int N,class M> M trans(const M& a){
        M r; for(int i=0;i<N;++i) for(int j=0;j<N;++j) r.m[i][j]=a.m[j][i]; return r;
    }
    template<int N,class M> bool eliminate(const M& a,M* out,float& det){
        float q[N][2*N]={}; det=1;
        for(int i=0;i<N;++i){for(int j=0;j<N;++j){if(!isfinite(a.m[i][j])) return false; q[i][j]=a.m[i][j];} q[i][N+i]=1;}
        for(int i=0;i<N;++i){
            int p=i; for(int j=i+1;j<N;++j) if(fabsf(q[j][i])>fabsf(q[p][i])) p=j;
            if(q[p][i]==0 || !isfinite(q[p][i])){det=0;return false;}
            if(p!=i){for(int j=0;j<2*N;++j){float t=q[i][j];q[i][j]=q[p][j];q[p][j]=t;}det=-det;}
            float d=q[i][i];det*=d;float k=1.0f/d;
            for(int j=i;j<2*N;++j) q[i][j]*=k;
            for(int r=0;r<N;++r) if(r!=i){float f=q[r][i];for(int j=i;j<2*N;++j) q[r][j]-=f*q[i][j];}
        }
        if(out){M r;for(int i=0;i<N;++i) for(int j=0;j<N;++j){r.m[i][j]=q[i][N+j];if(!isfinite(r.m[i][j])) return false;}*out=r;}
        return true;
    }
}
namespace Matrix3D {
    Mat3 identity(){return scale(1,1,1);}
    Mat3 scale(float x,float y,float z){return {{{x,0,0},{0,y,0},{0,0,z}}};}
    Mat3 rotateX(float r){float s=sinf(r),c=cosf(r);return {{{1,0,0},{0,c,-s},{0,s,c}}};}
    Mat3 rotateY(float r){float s=sinf(r),c=cosf(r);return {{{c,0,s},{0,1,0},{-s,0,c}}};}
    Mat3 rotateZ(float r){float s=sinf(r),c=cosf(r);return {{{c,-s,0},{s,c,0},{0,0,1}}};}
    Mat3 rotate(float x,float y,float z){
        float sx=sinf(x),cx=cosf(x),sy=sinf(y),cy=cosf(y),sz=sinf(z),cz=cosf(z);
        return {{{cz*cy,cz*sy*sx-sz*cx,cz*sy*cx+sz*sx},{sz*cy,sz*sy*sx+cz*cx,sz*sy*cx-cz*sx},{-sy,cy*sx,cy*cx}}};
    }
    Mat3 multiply(const Mat3& a,const Mat3& b){return mul<3>(a,b);}
    Mat3 transpose(const Mat3& a){return trans<3>(a);}
    float determinant(const Mat3& a){const auto& m=a.m;return m[0][0]*(m[1][1]*m[2][2]-m[1][2]*m[2][1])-m[0][1]*(m[1][0]*m[2][2]-m[1][2]*m[2][0])+m[0][2]*(m[1][0]*m[2][1]-m[1][1]*m[2][0]);}
    bool invert(Mat3& out,const Mat3& a){float d;return eliminate<3>(a,&out,d);}
}
namespace Matrix4D {
    Mat4 identity(){return scale(1,1,1);}
    Mat4 scale(float x,float y,float z){return {{{x,0,0,0},{0,y,0,0},{0,0,z,0},{0,0,0,1}}};}
    Mat4 translation(float x,float y,float z){Mat4 a=identity();a.m[0][3]=x;a.m[1][3]=y;a.m[2][3]=z;return a;}
    Mat4 rotation(const Mat3& a){Mat4 r=identity();for(int i=0;i<3;++i)for(int j=0;j<3;++j)r.m[i][j]=a.m[i][j];return r;}
    Mat4 multiply(const Mat4& a,const Mat4& b){return mul<4>(a,b);}
    Mat4 transpose(const Mat4& a){return trans<4>(a);}
    float determinant(const Mat4& a){float d;return eliminate<4>(a,(Mat4*)nullptr,d)?d:0;}
    bool invert(Mat4& out,const Mat4& a){float d;return eliminate<4>(a,&out,d);}
    bool perspective(Mat4& out,float fov,float aspect,float n,float f){
        if(!(fov>0 && fov<3.14159265f && aspect>0 && n>0 && f>n) || !isfinite(f) || !isfinite(aspect)) return false;
        float k=1/tanf(fov*0.5f),d=1/(n-f);
        out={{{k/aspect,0,0,0},{0,k,0,0},{0,0,(f+n)*d,2*f*n*d},{0,0,-1,0}}};return true;
    }
    bool orthographic(Mat4& out,float l,float r,float b,float t,float n,float f){
        if(!(r>l && t>b && f>n && n>=0) || !isfinite(l)||!isfinite(r)||!isfinite(b)||!isfinite(t)||!isfinite(f))return false;
        float x=1/(r-l),y=1/(t-b),z=1/(f-n);
        out={{{2*x,0,0,-(r+l)*x},{0,2*y,0,-(t+b)*y},{0,0,-2*z,-(f+n)*z},{0,0,0,1}}};return true;
    }
    bool lookAt(Mat4& out,const vec3& eye,const vec3& target,const vec3& up){
        vec3 f=(target-eye).normalized(),s=f.cross(up).normalized(),u=s.cross(f);
        if(!(f.lengthSq()>0 && s.lengthSq()>0) || !isfinite(f.lengthSq()) || !isfinite(s.lengthSq()))return false;
        out={{{s.x,s.y,s.z,-s.dot(eye)},{u.x,u.y,u.z,-u.dot(eye)},{-f.x,-f.y,-f.z,f.dot(eye)},{0,0,0,1}}};return true;
    }
}
