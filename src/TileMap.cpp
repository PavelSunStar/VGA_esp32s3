#include "TileMap.h"
#include <limits.h>
#include <math.h>

// ==========================================
// Wrap coordinates
// ==========================================

static inline int wrapCoord(int64_t x, int size){
    x %= size;
    return (x < 0) ? x + size : x;
}

// ==========================================
// Initialization
// ==========================================

bool TileMap::begin(uint8_t* map, int w, int h){
    auto& t = _t;

    if (!map || w <= 0 || h <= 0) return false;
    if (w > INT_MAX / 16)         return false;
    if (h > INT_MAX / 16)         return false;
    if (w > INT_MAX / h)          return false;

    int count = _sp.Count();

    if (count <= 0 || count > 256) return false;

    t.map    = map;
    t.width  = w;
    t.height = h;
    t.count  = count;
    t.cx     = 0;
    t.cy     = 0;

    t.fracX = t.fracY = 0;
    t.speedX = t.speedY = 0;
    t.lastFrame = _vga.Frame();

    clearAnimations();

    return true;
}

// ==========================================
// Fixed point scrolling (16.16)
// ==========================================

static inline int32_t toFixed(float value){
    if (isnan(value)) return 0;
    double scaled = double(value) * FP_ONE;
    if (scaled >= INT32_MAX) return INT32_MAX;
    if (scaled <= INT32_MIN) return INT32_MIN;
    return int32_t(scaled);
}

static inline void splitFixed(int64_t pos, int32_t& whole, uint16_t& frac){
    int64_t q = pos / FP_ONE;
    int64_t r = pos % FP_ONE;
    if (r < 0){ --q; r += FP_ONE; }
    whole = int32_t(q);
    frac = uint16_t(r);
}

static inline void advanceAxis(int32_t& whole, uint16_t& frac,
                               int32_t speed, uint32_t delta,
                               int world, int screen, bool wrap){
    if (!speed || !delta) return;

    int64_t pos = int64_t(whole) * FP_ONE + frac;
    int64_t step = int64_t(speed) * delta;

    if (wrap){
        const int64_t limit = int64_t(world) * FP_ONE;
        pos = (pos % limit + step % limit) % limit;
        if (pos < 0) pos += limit;
    } else {
        const int64_t limit = int64_t(world > screen ? world - screen : 0) * FP_ONE;
        // Compare before adding to avoid signed overflow.
        if (step > limit - pos) pos = limit;
        else if (step < -pos) pos = 0;
        else pos += step;
    }

    splitFixed(pos, whole, frac);
}

void TileMap::setCamera(int32_t x, int32_t y){
    _t.cx = x;
    _t.cy = y;
    _t.fracX = _t.fracY = 0;
    _t.lastFrame = _vga.Frame();
}

void TileMap::setPosition(float x, float y){
    setPositionFixed(toFixed(x), toFixed(y));
}

void TileMap::setPositionFixed(int32_t x, int32_t y){
    splitFixed(x, _t.cx, _t.fracX);
    splitFixed(y, _t.cy, _t.fracY);
    _t.lastFrame = _vga.Frame();
}

void TileMap::setScroll(float vx, float vy){
    setScrollFixed(toFixed(vx), toFixed(vy));
}

void TileMap::setScrollFixed(int32_t vx, int32_t vy){
    update();
    _t.speedX = vx;
    _t.speedY = vy;
}

int64_t TileMap::getPositionX() const{
    return int64_t(_t.cx) * FP_ONE + _t.fracX;
}

int64_t TileMap::getPositionY() const{
    return int64_t(_t.cy) * FP_ONE + _t.fracY;
}

void TileMap::update(){
    auto& t = _t;
    const uint32_t frame = _vga.Frame();
    const uint32_t delta = frame - t.lastFrame;
    t.lastFrame = frame;

    if (!t.map || !delta || (!t.speedX && !t.speedY)) return;

    advanceAxis(t.cx, t.fracX, t.speedX, delta,
                t.width << 4, _vga.Width(), t.wrapX);
    advanceAxis(t.cy, t.fracY, t.speedY, delta,
                t.height << 4, _vga.Height(), t.wrapY);
}

// ==========================================
// Set tile
// ==========================================

bool TileMap::setTile(int x, int y, uint8_t id){
    auto& t = _t;

    if (!t.map || id >= t.count) return false;
    if (x < 0 || x >= t.width)   return false;
    if (y < 0 || y >= t.height)  return false;

    t.map[y * t.width + x] = id;

    return true;
}

// ==========================================
// Get tile
// ==========================================

int TileMap::getTile(int x, int y) const{
    const auto& t = _t;

    if (!t.map)                 return -1;
    if (x < 0 || x >= t.width)  return -1;
    if (y < 0 || y >= t.height) return -1;

    return t.map[y * t.width + x];
}

// ==========================================
// Add animation
// ==========================================

bool TileMap::addAnimation(uint8_t id, uint8_t frames, uint8_t timer){
    auto& t = _t;

    if (!t.map || frames < 2) return false;
    if (int(id) + frames > t.count) return false;

    if (timer > 31) timer = 31;

    int index = t.animationCount;

    // Find existing animation

    for (int i = 0; i < t.animationCount; i++){
        if (t.animations[i].id == id){
            index = i;
            break;
        }
    }

    if (index >= MAX_TILE_ANIMATIONS) return false;

    auto& a = t.animations[index];

    a.id     = id;
    a.frames = frames;
    a.timer  = timer;

    t.animationLUT[id] = id;

    if (index == t.animationCount){
        t.animationCount++;
    }

    return true;
}

// ==========================================
// Update animations
// ==========================================

void TileMap::updateAnimations(){
    auto& t = _t;

    if (!t.animationCount) return;

    const uint32_t frame = _vga.Frame();

    for (int i = 0; i < t.animationCount; i++){
        const auto& a = t.animations[i];

        uint32_t f = frame >> a.timer;

        if ((a.frames & (a.frames - 1)) == 0){
            f &= a.frames - 1;
        } else {
            f %= a.frames;
        }

        t.animationLUT[a.id] = a.id + f;
    }
}

// ==========================================
// Clear animations
// ==========================================

void TileMap::clearAnimations(){
    auto& t = _t;

    t.animationCount = 0;

    for (int i = 0; i < 256; i++){
        t.animationLUT[i] = i;
    }
}

// ==========================================
// Draw tile map
// ==========================================

void TileMap::draw(int x, int y, bool transparent, uint16_t maskColor){
    auto& t = _t;

    if (!t.map || !t.count) return;
    if (_sp.Count() != t.count) return;

    const int sw = _vga.Width();
    const int sh = _vga.Height();

    if (sw <= 0 || sh <= 0) return;

    // Update animation LUT

    updateAnimations();

    const uint8_t* lut = t.animationLUT;

    // World size

    const int worldW = t.width  << 4;
    const int worldH = t.height << 4;

    int64_t cx = int64_t(t.cx) + x;
    int64_t cy = int64_t(t.cy) + y;

    // Horizontal wrap

    if (t.wrapX){
        cx = wrapCoord(cx, worldW);
    } else {
        int maxX = worldW - sw;

        if (maxX < 0)  maxX = 0;
        if (cx < 0)    cx = 0;
        if (cx > maxX) cx = maxX;
    }

    // Vertical wrap

    if (t.wrapY){
        cy = wrapCoord(cy, worldH);
    } else {
        int maxY = worldH - sh;

        if (maxY < 0)  maxY = 0;
        if (cy < 0)    cy = 0;
        if (cy > maxY) cy = maxY;
    }

    const int tileX = cx >> 4;
    const int tileY = cy >> 4;

    const int startX = -(cx & 15);
    const int startY = -(cy & 15);

    int my = tileY;

    // ======================================
    // Opaque tile map
    // ======================================

    if (!transparent){

        for (int sy = startY; sy < sh; sy += 16){

            if (my >= t.height){
                if (!t.wrapY) break;
                my = 0;
            }

            const uint8_t* row = t.map + my * t.width;

            int mx = tileX;

            for (int sx = startX; sx < sw; sx += 16){

                if (mx >= t.width){
                    if (!t.wrapX) break;
                    mx = 0;
                }

                uint8_t id = lut[row[mx++]];

                _sp.putImage(sx, sy, id);
            }

            ++my;
        }

    // ======================================
    // Transparent tile map
    // ======================================

    } else {

        _sp.prepareMask(maskColor);

        for (int sy = startY; sy < sh; sy += 16){

            if (my >= t.height){
                if (!t.wrapY) break;
                my = 0;
            }

            const uint8_t* row = t.map + my * t.width;

            int mx = tileX;

            for (int sx = startX; sx < sw; sx += 16){

                if (mx >= t.width){
                    if (!t.wrapX) break;
                    mx = 0;
                }

                uint8_t id = lut[row[mx++]];

                if (id >= t.count) continue;

                switch (_sp.getType(id)){

                    case SPRITE_OPAQUE:
                        _sp.putImage(sx, sy, id);
                        break;

                    case SPRITE_MASKED:
                        _sp.putSprite(sx, sy, maskColor, id);
                        break;

                    case SPRITE_EMPTY:
                        break;
                }
            }

            ++my;
        }
    }
}