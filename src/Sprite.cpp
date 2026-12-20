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
    delete _palette;
    _palette = nullptr;
    _transparentIndex = -1;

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

bool Sprite::loadSprites(const uint8_t* data, size_t dataSize,
                         std::initializer_list<uint8_t> indices){
    if (!data || dataSize < 2 || !_vga._s.inited) return false;

    // Indexed8 binary container: tag, count-1, flags, transparent index,
    // 256 little-endian RGB565 words, offsets, then frames.
    if (data[0] == 0x81) {
        if (dataSize < 516 || (data[2] & ~1u)) return false;
        return loadIndexedData(data + 516, dataSize - 516, uint16_t(data[1]) + 1,
                               nullptr, data + 4, (data[2] & 1) ? data[3] : -1, indices);
    }

    const uint8_t format = *data++;
    const uint16_t totalImages = uint16_t(*data++) + 1;

    if (format != 8 && format != 16) return false;

    const size_t tableSize = size_t(totalImages) * 4;
    if (dataSize - 2 < tableSize) return false;
    const size_t pixelSize = dataSize - 2 - tableSize;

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
    const uint8_t* pixels = data + tableSize;

    size_t size = 0;

    // Первый проход.
    // Заполнение структур выбранных изображений.

    for (int i = 0; i < images; i++){
        auto& im = _img[i];

        const int index = loadAll ? i : selected[i];
        const uint32_t offset = read32(offsets + (index << 2));
        if (offset > pixelSize || pixelSize - offset < 4) {
            destroy();
            return false;
        }
        const uint8_t* src = pixels + offset;

        im.width  = read16(src);
        im.height = read16(src + 2);

        if (!im.width || !im.height){
            destroy();
            return false;
        }

        const uint64_t count = uint64_t(im.width) * im.height;
        const uint64_t sourceBytes = count * (format / 8);
        if (sourceBytes > pixelSize - offset - 4) {
            destroy();
            return false;
        }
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

// Indexed8 keeps one index byte per pixel independently of the VGA framebuffer.
// Only the palette is expanded to both hardware color formats.
bool Sprite::videoModeMatches() const {
    if (!_vga._s.inited || !_created) return false;
    // Indexed pixels can be drawn in either supported mode after a mode change.
    if (IsIndexed()) {
        if (_vga._s.usePal)
            return _vga._s.bpp == ColorDepth::BPP_8 && _vga._s.bLine8 && _vga._s.pal;
        return (_vga._s.bpp == ColorDepth::BPP_8 && _vga._s.bLine8) ||
               (_vga._s.bpp == ColorDepth::BPP_16 && _vga._s.bLine16);
    }
    return (_format == 8 && _vga._s.bpp == ColorDepth::BPP_8) ||
           (_format == 16 && _vga._s.bpp == ColorDepth::BPP_16);
}

bool Sprite::loadIndexedSprites(const uint8_t* data, size_t dataSize,
                                const uint16_t* palette, int16_t transparentIndex,
                                std::initializer_list<uint8_t> indices) {
    if (!data || dataSize < 2 || data[0] != 0x81 || !palette) return false;
    return loadIndexedData(data + 2, dataSize - 2, uint16_t(data[1]) + 1,
                           palette, nullptr, transparentIndex, indices);
}

bool Sprite::loadIndexedData(const uint8_t* table, size_t size, uint16_t totalImages,
                             const uint16_t* palette, const uint8_t* paletteLE,
                             int16_t transparentIndex, std::initializer_list<uint8_t> indices) {
    if (!_vga._s.inited ||
        (_vga._s.bpp != ColorDepth::BPP_8 && _vga._s.bpp != ColorDepth::BPP_16) ||
        (_vga._s.usePal && (_vga._s.bpp != ColorDepth::BPP_8 || !_vga._s.pal || !_vga._s.bLine8)) ||
        (!palette && !paletteLE) || transparentIndex < -1 || transparentIndex > 255 ||
        !totalImages || totalImages > 256) return false;
    const size_t tableSize = size_t(totalImages) * 4;
    if (size < tableSize) return false;
    const uint8_t* pixels = table + tableSize;
    const size_t pixelSize = size - tableSize;
    const bool loadAll = indices.size() == 0;
    const size_t countImages = loadAll ? totalImages : indices.size();
    if (countImages > 256) return false;
    for (uint8_t i : indices) if (i >= totalImages) return false;

    // VGA Studio writes contiguous frames in table order. Validate the complete
    // container before allocating anything, even if only some frames are selected.
    // This also rejects most accidental .h/.bin mixups (both use tag 0x81).
    size_t cursor = 0;
    for (uint16_t i = 0; i < totalImages; ++i) {
        const uint32_t offset = read32(table + size_t(i) * 4);
        if (offset != cursor || offset > pixelSize || pixelSize - offset < 4) return false;
        const uint8_t* p = pixels + offset;
        const uint32_t w = read16(p), h = read16(p + 2);
        if (!w || !h || w > (0x7FFFFFFFu >> FP_SHIFT) || h > (0x7FFFFFFFu >> FP_SHIFT))
            return false;
        const uint64_t n = uint64_t(w) * h;
        if (n > pixelSize - offset - 4 || n > 0x7FFFFFFFu) return false;
        cursor += 4 + size_t(n);
    }
    if (cursor != pixelSize) return false;

    // Build new state first: failed loads preserve the current sprite.
    Image* images = new (std::nothrow) Image[countImages]{};
    if (!images) return false;
    size_t bytes = 0;
    const uint8_t* selected = indices.begin();
    for (size_t i = 0; i < countImages; ++i) {
        const uint16_t source = loadAll ? i : selected[i];
        const uint8_t* p = pixels + read32(table + size_t(source) * 4);
        Image& im = images[i];
        im.width = read16(p);
        im.height = read16(p + 2);
        const uint64_t n = uint64_t(im.width) * im.height;
        if (uint64_t(bytes) + n > 0x7FFFFFFFu) { delete[] images; return false; }
        im.maxX = im.width - 1; im.maxY = im.height - 1;
        im.cx = im.width >> 1; im.cy = im.height >> 1;
        im.lineSize = im.width;
        im.size = im.fullSize = int(n);
        im.offset = bytes;
        bytes += size_t(n);
    }
    IndexedPalette* colors = new (std::nothrow) IndexedPalette;
    if (!colors) { delete[] images; return false; }
    void* buffer = _vga.allocateMemory(bytes, true, true);
    if (!buffer) { delete colors; delete[] images; return false; }
    for (uint16_t i = 0; i < 256; ++i) {
        const uint16_t color = palette ? palette[i] : read16(paletteLE + size_t(i) * 2);
        colors->rgb565[i] = color;
        colors->rgb332[i] = rgb565To332(color);
    }
    for (size_t i = 0; i < countImages; ++i) {
        const uint16_t source = loadAll ? i : selected[i];
        const uint8_t* p = pixels + read32(table + size_t(source) * 4) + 4;
        memcpy((uint8_t*)buffer + images[i].offset, p, images[i].fullSize);
    }
    destroy();
    _img = images; _buf = buffer; _palette = colors;
    _images = uint16_t(countImages);
    _format = _vga._s.bpp == ColorDepth::BPP_8 ? 8 : 16;
    _shift = 0; // storage is always 8-bit indices
    _transparentIndex = transparentIndex;
    return (_created = true);
}

bool Sprite::IsScreenPaletteMode() const {
    return _vga._s.inited && _vga._s.usePal && _vga._s.bpp == ColorDepth::BPP_8 &&
           _vga._s.pal && _vga._s.bLine8;
}

bool Sprite::applyPaletteToScreen() {
    if (!IsIndexed() || !IsScreenPaletteMode()) return false;
    _vga.paletteLoad(0, 256, _palette->rgb565);
    return true;
}

bool Sprite::setPalette(const uint16_t* palette, size_t count) {
    if (!IsIndexed() || !palette || count != 256) return false;
    for (uint16_t i = 0; i < 256; ++i) setPaletteColor(uint8_t(i), palette[i]);
    return true;
}

bool Sprite::setPaletteColor(uint8_t index, uint16_t rgb565) {
    if (!IsIndexed()) return false;
    _palette->rgb565[index] = rgb565;
    _palette->rgb332[index] = rgb565To332(rgb565);
    return true; // mask classification is based on index, not palette color
}

uint16_t Sprite::getPaletteColor(uint8_t index) const {
    return IsIndexed() ? _palette->rgb565[index] : 0;
}

bool Sprite::setTransparentIndex(int16_t index) {
    if (!IsIndexed() || index < -1 || index > 255) return false;
    _transparentIndex = index;
    invalidateMask();
    return true;
}

void Sprite::putIndexed(int x, int y, uint8_t index, bool masked) {
    if (!videoModeMatches() || !IsIndexed() || index >= _images) return;
    auto& s = _vga._s;
    const Image& im = _img[index];
    if (x > s.vpX1 || y > s.vpY1 || int64_t(x) + im.maxX < s.vpX0 ||
        int64_t(y) + im.maxY < s.vpY0) return;
    const int left = x < s.vpX0 ? s.vpX0 : x;
    const int top = y < s.vpY0 ? s.vpY0 : y;
    const int right = int64_t(x) + im.maxX > s.vpX1 ? s.vpX1 : x + im.maxX;
    const int bottom = int64_t(y) + im.maxY > s.vpY1 ? s.vpY1 : y + im.maxY;
    const int width = right - left + 1;
    const int16_t mask = masked ? _transparentIndex : -1;
    const uint8_t* src = (const uint8_t*)_buf + im.offset + (top-y)*im.width + left-x;
    if (s.usePal) {
        // Native indexed framebuffer: write indices, not RGB332 colors.
        // Palette changes are explicit and use VGA's own scaled palette API.
        for (int j = top; j <= bottom; ++j, src += im.width) {
            uint8_t* dst = &s.bLine8[j][left];
            if (mask < 0) memcpy(dst, src, size_t(width));
            else for (int i = 0; i < width; ++i) {
                const uint8_t c = src[i];
                if (c != mask) dst[i] = c;
            }
        }
    } else if (s.bpp == ColorDepth::BPP_16) {
        for (int j = top; j <= bottom; ++j, src += im.width) {
            uint16_t* dst = &s.bLine16[j][left];
            for (int i = 0; i < width; ++i) {
                const uint8_t c = src[i];
                if (c != mask) dst[i] = _palette->rgb565[c];
            }
        }
    } else {
        for (int j = top; j <= bottom; ++j, src += im.width) {
            uint8_t* dst = &s.bLine8[j][left];
            for (int i = 0; i < width; ++i) {
                const uint8_t c = src[i];
                if (c != mask) dst[i] = _palette->rgb332[c];
            }
        }
    }
}

void Sprite::putImage(int x, int y, uint8_t index){
    if (IsIndexed()) { putIndexed(x, y, index, false); return; }
    auto& s = _vga._s;

    if (!videoModeMatches() || index >= _images) return;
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
    if (IsIndexed()) { putIndexed(x, y, index, true); return; }
    auto& s = _vga._s;

    if (!videoModeMatches() || index >= _images) return;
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

    if (!videoModeMatches() || index >= _images) return;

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

    if (IsIndexed()) {
        const int16_t mask = _transparentIndex;
        const bool output16 = s.bpp == ColorDepth::BPP_16;
        for (int y = y0; y <= y1; ++y) {
            int l = 0, r = w - 1;
            if (clipAffine(sx, da, maxU, l, r) && clipAffine(sy, dd, maxV, l, r)) {
                int32_t u = sx + da*l, v = sy + dd*l;
                if (output16) {
                    uint16_t* dst = &s.bLine16[y][x0];
                    for (int i = l; i <= r; ++i) {
                        const uint8_t c = img[(v >> FP_SHIFT)*iw + (u >> FP_SHIFT)];
                        if (c != mask) dst[i] = _palette->rgb565[c];
                        u += da; v += dd;
                    }
                } else {
                    uint8_t* dst = &s.bLine8[y][x0];
                    for (int i = l; i <= r; ++i) {
                        const uint8_t c = img[(v >> FP_SHIFT)*iw + (u >> FP_SHIFT)];
                        if (c != mask) dst[i] = s.usePal ? c : _palette->rgb332[c];
                        u += da; v += dd;
                    }
                }
            }
            sx += db; sy += de;
        }
        return;
    }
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
    if (IsIndexed()) {
        // A color collision in the target RGB332/RGB565 palette must not
        // make an unrelated index transparent.
        if (_maskReady) return;
        for (uint16_t i = 0; i < _images; ++i) {
            const Image& im = _img[i];
            const uint8_t* src = (const uint8_t*)_buf + im.offset;
            bool masked = false, opaque = false;
            for (int j = 0; j < im.size; ++j) {
                if (src[j] == _transparentIndex) masked = true;
                else opaque = true;
                if (masked && opaque) break;
            }
            _types[i] = !opaque ? SPRITE_EMPTY : !masked ? SPRITE_OPAQUE : SPRITE_MASKED;
        }
        _maskReady = true;
        return;
    }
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
