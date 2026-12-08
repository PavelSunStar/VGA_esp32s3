#pragma once
#include <Arduino.h>
#include <VGA_esp32.h>

class ZBuffer3D {
public:
    enum class Depth : uint8_t { Z32, Z16 };
    enum class Mapping : uint8_t { Perspective, Affine };
    enum class Cull : uint8_t { None, Back, Front };

    struct Config {
        uint16_t maxTriangles = 600;
        uint16_t maxVertices = 1280;
        uint8_t bandHeight = 16;
        uint8_t cacheSlots = 64;
        uint8_t maxPlanes = 24;
        Depth depth = Depth::Z32;
    };
    struct Vertex {
        float x, y, z, u, v; // normalized UV in [0,1]
    };
    struct Texture {
        const uint8_t* pixels;
        uint16_t width, height; // row-major palette indices, 1..256
        int16_t transparent;   // -1 = opaque; 0..255 = color key
        Texture(const uint8_t* p=nullptr, uint16_t w=0, uint16_t h=0, int16_t key=-1)
            : pixels(p), width(w), height(h), transparent(key) {}
    };
    struct Stats {
        uint32_t vertices=0, triangles=0, culled=0, dropped=0, fragments=0;
        uint32_t planePixels=0, cacheHits=0, geometryUs=0, rasterUs=0;
        uint32_t depthBytes=0;
    };

    explicit ZBuffer3D(VGA_esp32& vga);
    ~ZBuffer3D();
    ZBuffer3D(const ZBuffer3D&) = delete;
    ZBuffer3D& operator=(const ZBuffer3D&) = delete;

    bool begin();
    bool begin(const Config& config);
    void end();
    bool ready() const;
    // Camera looks along positive Z. Angles in radians. Focal length in pixels.
    bool setCamera(float x,float y,float z,float yaw,float pitch,float focal,
                   float nearZ=0.25f,float farZ=100.0f);
    // Half-open screen rectangle. Call between frames. Defaults to entire framebuffer.
    bool setViewport(int x0,int y0,int x1,int y1);
    void setDepthView(bool enabled);
    // Texture storage remains owned by caller and must survive until flush().
    bool setTexture(uint8_t id,const Texture& texture);
    bool beginFrame(bool clearColor=true,uint8_t color=0);
    // World-space and camera-space geometry. Texture ID 0..31.
    bool triangle(const Vertex& a,const Vertex& b,const Vertex& c,uint8_t texture,
                  Mapping mapping=Mapping::Perspective,Cull cull=Cull::None);
    bool triangleView(const Vertex& a,const Vertex& b,const Vertex& c,uint8_t texture,
                      Mapping mapping=Mapping::Perspective,Cull cull=Cull::None);
    bool quad(const Vertex& a,const Vertex& b,const Vertex& c,const Vertex& d,uint8_t texture,
              Mapping mapping=Mapping::Perspective,Cull cull=Cull::None);
    bool solidTriangle(const Vertex& a,const Vertex& b,const Vertex& c,uint8_t color,
                       Cull cull=Cull::None);
    bool billboard(float x,float y,float z,float width,float height,float rotation,uint8_t texture);
    // Horizontal world-space rectangle (floor or ceiling), repeat counts 1..256.
    // Exact perspective: one ray/plane division per row, integer UV stepping.
    bool horizontalPlane(float y,float x0,float z0,float x1,float z1,uint8_t texture,
                         float repeatsX=1,float repeatsZ=1);
    bool flush(); // Does not call swap(); draw HUD afterwards, then call vga.swap().
    const Stats& stats() const;
private:
    struct Impl;
    VGA_esp32& _vga;
    Impl* _p;
};
