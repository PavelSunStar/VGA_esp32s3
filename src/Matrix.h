#pragma once
#include <stdint.h>
#include <math.h>

static constexpr int   FP_SHIFT     = 16;
static constexpr int   FP_ONE       = 1 << FP_SHIFT;
static constexpr int   HALF         = 1 << (FP_SHIFT - 1);
static constexpr float deg_to_rad   = 0.01745329251994329577f; // π / 180
static inline    float angle(float deg)         { return (fmodf(deg, 360.0f) * deg_to_rad);}
static constexpr float percentTo(uint16_t p)    { return p * 0.01f; }

struct Affine2D{
    float a, b, c;
    float d, e, f;
};

struct Affine2DInv{
    int32_t a, b, c;
    int32_t d, e, f;
};

struct RectBounds{
    float sx, sy;
    float ex, ey;
};

namespace Matrix {
    Affine2D identity();
    Affine2D translation(float tx, float ty);
    Affine2D scale(float sx, float sy);
    Affine2D rotate(float rad);
    Affine2D shear(float sx, float sy);

    Affine2D multiply(const Affine2D& m1, const Affine2D& m2);
    bool invert(Affine2DInv &out, const Affine2D &m);  

    void forward(const Affine2D& m, float x, float y, float& outx, float& outy);
    RectBounds bounds(const Affine2D& m, float imgW, float imgH);

    Affine2D make(float dst_x, float dst_y, float src_x, float src_y, float angle, float zoom_x, float zoom_y);
    Affine2D make(float dst_x, float dst_y, float src_x, float src_y, float angle, float zoom_x, float zoom_y, float shear_x, float shear_y);
}

//1494
// 1676 void LGFXBase::push_image_affine_aa(const float* matrix, pixelcopy_t* pc, pixelcopy_t* pc2)
#include "Vector.h"
#include <stddef.h>

struct Mat3 { float m[3][3]; };
struct Mat4 { float m[4][4]; };

namespace Matrix3D {
    Mat3 identity();
    Mat3 rotateX(float rad);
    Mat3 rotateY(float rad);
    Mat3 rotateZ(float rad);
    Mat3 rotate(float rx,float ry,float rz);
    Mat3 scale(float x,float y,float z);
    Mat3 multiply(const Mat3& a,const Mat3& b);
    Mat3 transpose(const Mat3& a);
    float determinant(const Mat3& a);
    bool invert(Mat3& out,const Mat3& a);
    inline vec3 transform(const Mat3& a,const vec3& v){
        return {a.m[0][0]*v.x+a.m[0][1]*v.y+a.m[0][2]*v.z,
                a.m[1][0]*v.x+a.m[1][1]*v.y+a.m[1][2]*v.z,
                a.m[2][0]*v.x+a.m[2][1]*v.y+a.m[2][2]*v.z};
    }
    inline void transform(const Mat3& a,const vec3* src,vec3* dst,size_t n){
        for(size_t i=0;i<n;++i) dst[i]=transform(a,src[i]);
    }
}
namespace Matrix4D {
    Mat4 identity();
    Mat4 translation(float x,float y,float z);
    Mat4 scale(float x,float y,float z);
    Mat4 rotation(const Mat3& a);
    Mat4 multiply(const Mat4& a,const Mat4& b);
    Mat4 transpose(const Mat4& a);
    float determinant(const Mat4& a);
    bool invert(Mat4& out,const Mat4& a);
    // Right-handed camera, -Z forward, NDC depth [-1,1].
    bool perspective(Mat4& out,float fovRad,float aspect,float nearZ,float farZ);
    bool orthographic(Mat4& out,float l,float r,float b,float t,float n,float f);
    bool lookAt(Mat4& out,const vec3& eye,const vec3& target,const vec3& up);
    inline vec4 transform(const Mat4& a,const vec4& v){
        float q[4];
        for(int i=0;i<4;++i) q[i]=a.m[i][0]*v.x+a.m[i][1]*v.y+a.m[i][2]*v.z+a.m[i][3]*v.w;
        return {q[0],q[1],q[2],q[3]};
    }
    inline void transform(const Mat4& a,const vec4* src,vec4* dst,size_t n){
        for(size_t i=0;i<n;++i) dst[i]=transform(a,src[i]);
    }
    inline bool project(const vec4& v,float width,float height,vec3& out){
        if(!(v.w>0) || !isfinite(v.w) || !isfinite(v.x) || !isfinite(v.y) || !isfinite(v.z)) return false;
        if(v.x < -v.w || v.x > v.w || v.y < -v.w || v.y > v.w || v.z < -v.w || v.z > v.w) return false;
        const float k=1.0f/v.w;
        out={(v.x*k+1)*width*0.5f,(1-v.y*k)*height*0.5f,v.z*k};
        return true;
    }
}
