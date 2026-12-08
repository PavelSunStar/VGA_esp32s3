#pragma once
#include "VGA_esp32.h"
#include "Matrix.h"

class Renderer3D {
public:
    enum class SortMode : uint8_t { STANDARD, BUCKET, BUCKET_EXACT };
    void setSortMode(SortMode mode){ sortMode=mode; }
    struct Face { uint16_t a,b,c,color; };
    struct Mesh { const vec3* vertices; const Face* faces; uint16_t vertexCount,faceCount; const vec3* normals=nullptr;
        Mesh(const vec3* v,const Face* f,uint16_t nv,uint16_t nf,const vec3* n=nullptr):vertices(v),faces(f),vertexCount(nv),faceCount(nf),normals(n) {} };
    struct Stats { unsigned vertices=0, triangles=0, culled=0, dropped=0, clipped=0, geometryUs=0, sortUs=0, rasterUs=0; };
    explicit Renderer3D(VGA_esp32& vga): vga(vga) {}
    void beginFrame(bool wire=false);
    void submit(const Mesh& mesh,const Mat3& rotation,vec3 position,float scale=1);
    void flush();
    void setCamera(const Mat3& worldToCamera,vec3 eye,float focal=150,float nearZ=0.25f);
    static bool prepareNormals(const Mesh& mesh,vec3* out);
    struct Profile { uint32_t setup=0, transform=0, cull=0, light=0, clip=0, queue=0; };
    Profile profile;
    void setProfiling(bool enabled){ profiling=enabled; }
    Stats stats;
private:
    struct Point { int16_t x,y; bool valid; };
    struct Tri { int16_t x[3],y[3]; float depth; uint16_t color; };
    static constexpr unsigned MAX_V=4096, MAX_T=8192;
    VGA_esp32& vga;
    vec3 vertices[MAX_V];
    Point projected[MAX_V];
    Tri queue[MAX_T];
    static constexpr unsigned BUCKETS=256;
    uint16_t order[MAX_T];
    uint16_t offsets[BUCKETS+1], cursor[BUCKETS];
    SortMode sortMode=SortMode::BUCKET;
    void sortBuckets();
    unsigned count=0;
    bool wire=false;
    bool profiling=false;
    Mat3 view=Matrix3D::identity();
    vec3 eye;
    float focal=150, nearZ=0.25f;
    Point project(const vec3& p);
    void emit(Point a,Point b,Point c,float depth,uint16_t color);
};
