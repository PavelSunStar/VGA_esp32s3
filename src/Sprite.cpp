#include "Sprite.h"
#include "colorConverter.h"
#include <new>
#include <cstring>
#include <cstdlib>

Sprite::Sprite(VGA_esp32 &vga) : _vga(vga){

}

Sprite::~Sprite(){
    destroy();
}

void Sprite::destroy(){
    delete[] _img;
    free(_buf);

    _img     = nullptr;
    _buf     = nullptr;
    _format  = ColorDepth::BPP_8;
    _images  = 0;
    _shift   = 0;
    _created = false;

    _maskReady = false;
}

bool Sprite::create(int width, int height, uint8_t images){
    if (width <= 2 || height <=2 || images < 1) return false;

    destroy();
    _images = images;
    _format = (_vga._s.bpp == ColorDepth::BPP_8 ? 8 : 16);
    _shift = (_format == 8 ? 0 : 1);
    _img = new Image[_images];
    
    size_t size = 0;
    for (int i = 0; i < _images; i++){
        auto& im    = _img[i];
        im.width    = width;
        im.height   = height;
        im.maxX     = im.width - 1;
        im.maxY     = im.height - 1;
        im.cx       = im.width >> 1;
        im.cy       = im.height >> 1;
        im.lineSize = im.width << _shift;
        im.size     = im.width * im.height;
        im.fullSize = im.lineSize * im.height;
        im.offset   = size;

        size += im.fullSize;
    }

    if (!(_buf = _vga.allocateMemory(size, true, true))){
        destroy(); 
        return false;
    }
    memset(_buf, 0, size);   

    return (_created = true);
}

void Sprite::getImage(int x, int y, uint8_t index){
    if (!_created) return;

    auto &s = _vga._s;
}

static inline uint16_t read16(const uint8_t* p) {
    return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
}

static inline uint32_t read32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

bool Sprite::loadSprites(const uint8_t* data, std::initializer_list<uint8_t> indices){
    if (!data) return false;

    const uint8_t format = *data++;
    const uint16_t totalImages = uint16_t(*data++) + 1;

    if (format != 8 && format != 16) return false;

    // Пустой список означает загрузку всех изображений.
    const bool loadAll = indices.size() == 0;
    const size_t countImages = loadAll ? totalImages : indices.size();

    if (countImages > 256) return false;

    const uint16_t images = countImages;
    const uint8_t* selected = indices.begin();

    // Проверяем номера изображений.
    if (!loadAll){
        for (uint8_t index : indices){
            if (index >= totalImages) return false;
        }
    }

    destroy();

    // Формат текущего видеорежима.
    if (_vga._s.bpp == ColorDepth::BPP_8){
        _format = 8;
    } else if (_vga._s.bpp == ColorDepth::BPP_16){
        _format = 16;
    } else {
        return false;
    }

    _shift = (_format == 16);

    // Выделение массива структур.
    _img = new (std::nothrow) Image[images]{};

    if (!_img){
        destroy();
        return false;
    }

    _images = images;

    const uint8_t* offsets = data;
    const uint8_t* pixels = data + (totalImages << 2);

    size_t size = 0;

    // Первый проход.
    // Заполнение структур выбранных изображений.

    for (int i = 0; i < images; i++){
        auto& im = _img[i];

        const int index = loadAll ? i : selected[i];
        const uint8_t* src = pixels + read32(offsets + (index << 2));

        im.width  = read16(src);
        im.height = read16(src + 2);

        if (!im.width || !im.height){
            destroy();
            return false;
        }

        const uint64_t count = uint64_t(im.width) * im.height;
        const uint64_t bytes = count << _shift;

        if (bytes > 0x7FFFFFFFULL || uint64_t(size) + bytes > 0x7FFFFFFFULL){
            destroy();
            return false;
        }

        im.maxX     = im.width - 1;
        im.maxY     = im.height - 1;
        im.cx       = im.width >> 1;
        im.cy       = im.height >> 1;
        im.lineSize = im.width << _shift;
        im.size     = int(count);
        im.fullSize = int(bytes);
        im.offset   = size;

        size += im.fullSize;
    }

    // Выделение общего буфера.
    // Приоритет PSRAM, резервный вариант SRAM.

    _buf = _vga.allocateMemory(size, true, true);

    if (!_buf){
        destroy();
        return false;
    }

    // Второй проход.
    // Копирование и преобразование пикселей.

    for (int i = 0; i < images; i++){
        const auto& im = _img[i];

        const int index = loadAll ? i : selected[i];
        const uint8_t* src = pixels + read32(offsets + (index << 2)) + 4;

        uint8_t* dst = (uint8_t*)_buf + im.offset;

        if (format == _format){

            // RGB332 -> RGB332
            // RGB565 -> RGB565

            memcpy(dst, src, im.fullSize);

        } else if (_format == 8){

            // RGB565 -> RGB332

            for (int j = 0; j < im.size; j++){
                *dst++ = rgb565To332(read16(src));
                src += 2;
            }

        } else {

            // RGB332 -> RGB565

            uint16_t* dst16 = reinterpret_cast<uint16_t*>(dst);

            for (int j = 0; j < im.size; j++){
                *dst16++ = rgb332To565(*src++);
            }
        }
    }

    // Отладочная информация.

    Serial.println("------------------------------");
    Serial.printf("Source format: %d bit\n", format);
    Serial.printf("Buffer format: %d bit\n", _format);
    Serial.printf("Source images: %d\n", totalImages);
    Serial.printf("Loaded images: %d\n", _images);
    Serial.printf("Buffer: %u bytes\n", (unsigned)size);
    Serial.printf("Metadata: %u bytes\n", (unsigned)(sizeof(Image) * _images));

    for (int i = 0; i < images; i++){
        const auto& im = _img[i];
        const int index = loadAll ? i : selected[i];

        Serial.printf("Image %d -> %d: %dx%d, size: %d, offset: %d\n",
                      index, i, im.width, im.height, im.fullSize, im.offset);
    }

    Serial.println("------------------------------");

    return (_created = true);
}

void Sprite::putImage(int x, int y, uint8_t index){
    auto& s = _vga._s;

    if (!s.inited || !_created || index >= _images) return;
    if (x > s.vpX1 || y > s.vpY1) return;

    Image &im = _img[index];
    int xx = x + im.maxX;
    int yy = y + im.maxY;
    if (xx < s.vpX0 || yy < s.vpY0) return;
    if (x >= s.vpX0 && y >= s.vpY0 && xx <= s.vpX1 && yy <= s.vpY1){
        uint8_t* img = (uint8_t*)_buf + im.offset;
        uint8_t* scr = _shift ? (uint8_t*)&s.bLine16[y][x] : &s.bLine8[y][x];

        for (int j = 0; j < im.height; j++){
            memcpy(scr, img, im.lineSize);
            img += im.lineSize;
            scr += s.lineSize;
        }
    } else {
        int sl = (x < s.vpX0) ? s.vpX0 - x : 0;
        int su = (y < s.vpY0) ? s.vpY0 - y : 0;

        x += sl; y += su;
        if (xx > s.vpX1) xx = s.vpX1;
        if (yy > s.vpY1) yy = s.vpY1;
        int copyBytes = (xx - x + 1) << _shift;

        uint8_t* img = (uint8_t*)_buf + im.offset + im.lineSize * su + (sl << _shift);
        uint8_t* scr = _shift ? (uint8_t*)&s.bLine16[y][x] : &s.bLine8[y][x];

        for (int h = yy - y + 1; h > 0; h--){
            memcpy(scr, img, copyBytes);
            img += im.lineSize;
            scr += s.lineSize;
        }
    }
}

void Sprite::putSprite(int x, int y, uint16_t maskColor, uint8_t index){
    auto& s = _vga._s;

    if (!s.inited || !_created || index >= _images) return;
    if (x > s.vpX1 || y > s.vpY1) return;

    Image &im = _img[index];
    int xx = x + im.maxX;
    int yy = y + im.maxY;
    if (xx < s.vpX0 || yy < s.vpY0) return;

    uint8_t* img = (uint8_t*)_buf + im.offset;
    int w = im.width;
    int h = im.height;

    if (x < s.vpX0 || y < s.vpY0 || xx > s.vpX1 || yy > s.vpY1){
        int sl = (x < s.vpX0) ? s.vpX0 - x : 0;
        int su = (y < s.vpY0) ? s.vpY0 - y : 0;

        x += sl; y += su;
        if (xx > s.vpX1) xx = s.vpX1;
        if (yy > s.vpY1) yy = s.vpY1;

        w = xx - x + 1;
        h = yy - y + 1;
        img += im.lineSize * su + (sl << _shift);
    }

    int w4 = w & ~3;

    if (_shift){
        uint16_t* src = (uint16_t*)img;
        uint16_t* scr = &s.bLine16[y][x];

        for (; h > 0; h--){
            int i = 0;
            for (; i < w4; i += 4){
                uint16_t c0 = src[i];
                uint16_t c1 = src[i + 1];
                uint16_t c2 = src[i + 2];
                uint16_t c3 = src[i + 3];
                if (c0 != maskColor) scr[i] = c0;
                if (c1 != maskColor) scr[i + 1] = c1;
                if (c2 != maskColor) scr[i + 2] = c2;
                if (c3 != maskColor) scr[i + 3] = c3;
            }
            for (; i < w; i++){
                uint16_t c = src[i];
                if (c != maskColor) scr[i] = c;
            }
            src += im.width;
            scr += s.width;
        }
    } else {
        uint8_t* src = img;
        uint8_t* scr = &s.bLine8[y][x];
        uint8_t mask = (uint8_t)maskColor;

        for (; h > 0; h--){
            int i = 0;
            for (; i < w4; i += 4){
                uint8_t c0 = src[i];
                uint8_t c1 = src[i + 1];
                uint8_t c2 = src[i + 2];
                uint8_t c3 = src[i + 3];
                if (c0 != mask) scr[i] = c0;
                if (c1 != mask) scr[i + 1] = c1;
                if (c2 != mask) scr[i + 2] = c2;
                if (c3 != mask) scr[i + 3] = c3;
            }
            for (; i < w; i++){
                uint8_t c = src[i];
                if (c != mask) scr[i] = c;
            }
            src += im.width;
            scr += s.width;
        }
    }
}

static inline bool clipAffine(int p, int dp, int maxP, int &l, int &r){
    if (!dp) return (unsigned)p < (unsigned)maxP;

    int a, b;
    if (dp > 0){
        a = (p < 0) ? (-p + dp - 1) / dp : 0;
        if (p >= maxP) return false;
        b = (maxP - 1 - p) / dp;
    } else {
        dp = -dp;
        a = (p >= maxP) ? (p - maxP + dp) / dp : 0;
        if (p < 0) return false;
        b = p / dp;
    }

    if (a > l) l = a;
    if (b < r) r = b;
    return l <= r;
}

__attribute__((optimize("O3")))
void Sprite::putAffineSprite(const Affine2D& m, uint16_t maskColor, uint8_t index){
    auto& s = _vga._s;

    if (!s.inited || !_created || index >= _images) return;

    Image &im = _img[index];
    const int iw = im.width;
    const int ih = im.height;
    const int sw = s.width;

    RectBounds r = Matrix::bounds(m, iw, ih);
    int x0 = (int)floorf(r.sx);
    int y0 = (int)floorf(r.sy);
    int x1 = (int)ceilf(r.ex) - 1;
    int y1 = (int)ceilf(r.ey) - 1;

    if (x0 > s.vpX1 || y0 > s.vpY1 || x1 < s.vpX0 || y1 < s.vpY0) return;

    if (x0 < s.vpX0) x0 = s.vpX0;
    if (y0 < s.vpY0) y0 = s.vpY0;
    if (x1 > s.vpX1) x1 = s.vpX1;
    if (y1 > s.vpY1) y1 = s.vpY1;
    if (x1 < x0 || y1 < y0) return;

    Affine2DInv inv;
    if (!Matrix::invert(inv, m)) return;

    const int32_t da = inv.a, db = inv.b;
    const int32_t dd = inv.d, de = inv.e;

    int32_t sx = da * x0 + db * y0 + inv.c + (da + db) / 2;
    int32_t sy = dd * x0 + de * y0 + inv.f + (dd + de) / 2;

    const uint8_t* img = (uint8_t*)_buf + im.offset;
    const int maxU = iw << FP_SHIFT;
    const int maxV = ih << FP_SHIFT;
    const int w = x1 - x0 + 1;
    int h = y1 - y0 + 1;

    if (_shift){
        const uint16_t* __restrict src = (const uint16_t*)img;
        uint16_t* __restrict scr = &s.bLine16[y0][x0];

        for (; h > 0; h--){
            int l = 0, r = w - 1;

            if (clipAffine(sx, da, maxU, l, r) && clipAffine(sy, dd, maxV, l, r)){

                int32_t u = sx + da * l;
                int32_t v = sy + dd * l;

                #pragma GCC unroll 4
                for (int i = l; i <= r; i++){
                    uint16_t c = src[(v >> FP_SHIFT) * iw + (u >> FP_SHIFT)];
                    if (c != maskColor) scr[i] = c;
                    u += da; v += dd;
                }
            }

            sx += db; sy += de;
            scr += sw;
        }
    } else {
        const uint8_t* __restrict src = img;
        uint8_t* __restrict scr = &s.bLine8[y0][x0];
        const uint8_t mask = (uint8_t)maskColor;

        for (; h > 0; h--){
            int l = 0, r = w - 1;

            if (clipAffine(sx, da, maxU, l, r) &&
                clipAffine(sy, dd, maxV, l, r)){

                int32_t u = sx + da * l;
                int32_t v = sy + dd * l;

                #pragma GCC unroll 4
                for (int i = l; i <= r; i++){
                    uint8_t c = src[(v >> FP_SHIFT) * iw + (u >> FP_SHIFT)];
                    if (c != mask) scr[i] = c;
                    u += da; v += dd;
                }
            }

            sx += db; sy += de;
            scr += sw;
        }
    }
}


void Sprite::invalidateMask(){
    _maskReady = false;
}

void Sprite::prepareMask(uint16_t maskColor){
    if (!_created || !_buf || !_img) return;
    if (!_shift) maskColor &= 0xFF;
    if (_maskReady && _maskColor == maskColor) return;

    invalidateMask();
    _maskColor = maskColor;

    for (int i = 0; i < _images; i++){
        const auto& im = _img[i];
        const uint8_t* src = (const uint8_t*)_buf + im.offset;
        bool masked = false, opaque = false;

        for (int j = 0; j < im.size; j++){
            uint16_t color = _shift ? ((const uint16_t*)src)[j] : src[j];
            if (color == maskColor) masked = true;
            else                    opaque = true;
            if (masked && opaque) break;
        }

        _types[i] = !opaque ? SPRITE_EMPTY :
                    !masked ? SPRITE_OPAQUE : SPRITE_MASKED;
    }
    _maskReady = true;
}
