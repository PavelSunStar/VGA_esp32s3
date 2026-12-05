#pragma once

#include <Arduino.h>
#include <VGA_esp32.h>
#include <Sprite.h>

#define MAX_TILE_ANIMATIONS 64

struct TileAnimation{
    uint8_t id     = 0;
    uint8_t frames = 0;
    uint8_t timer  = 0;
};

struct Tiles{
    bool wrapX = false;
    bool wrapY = false;

    uint8_t* map = nullptr;

    uint16_t count = 0;

    int width  = 0;
    int height = 0;

    int32_t cx = 0;
    int32_t cy = 0;

    uint16_t fracX = 0;
    uint16_t fracY = 0;
    int32_t speedX = 0;
    int32_t speedY = 0;
    uint32_t lastFrame = 0;

    uint8_t animationCount = 0;
    uint8_t animationLUT[256];

    TileAnimation animations[MAX_TILE_ANIMATIONS];
};

class TileMap{
    public:
        TileMap(VGA_esp32& vga, Sprite& sp) : _vga(vga), _sp(sp) {}

        bool begin(uint8_t* map, int w, int h);

        void draw(int x = 0, int y = 0,
                  bool transparent = false,
                  uint16_t maskColor = 0);

        void setWrap(bool x, bool y)         { _t.wrapX = x; _t.wrapY = y; }
        void setCamera(int32_t x, int32_t y);

        // Speed in pixels per VGA frame; position in pixels.
        void setScroll(float vx, float vy);
        void setPosition(float x, float y);
        void setScrollFixed(int32_t vx, int32_t vy);
        void setPositionFixed(int32_t x, int32_t y);
        int64_t getPositionX() const;
        int64_t getPositionY() const;
        void update();

        bool setTile(int x, int y, uint8_t id);
        int getTile(int x, int y) const;

        bool addAnimation(uint8_t id, uint8_t frames, uint8_t timer);
        void updateAnimations();
        void clearAnimations();

    private:
        VGA_esp32& _vga;
        Sprite& _sp;

        Tiles _t;
};
