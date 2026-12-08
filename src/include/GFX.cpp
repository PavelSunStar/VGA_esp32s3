#include "../VGA_esp32.h"
#include "../colorConverter.h"
#include <memory>
#include <limits.h>
#include <stdlib.h>
#include <math.h>
#include <algorithm>
#include <string.h>

void VGA_esp32::testRGB(){
    auto& s = _s;

    if (!s.inited) return;

    int w = s.width;
    int h = s.height;

    cls(0);

    // ========================================================
    // Разбиваем экран по высоте
    // ========================================================

    int y0 = 0;
    int y1 = h * 12 / 100;
    int y2 = h * 25 / 100;
    int y3 = h * 37 / 100;
    int y4 = h * 58 / 100;
    int y5 = h * 79 / 100;
    int y6 = h - 1;

    if (s.bpp == ColorDepth::BPP_16){
        // ====================================================
        // RED — 32 уровня
        // ====================================================

        for (int i = 0; i < 32; i++){
            int x0 = i * w / 32;
            int x1 = (i + 1) * w / 32 - 1;
            fillRect(x0, y0, x1, y1 - 1, i << 11);
        }

        // ====================================================
        // GREEN — 64 уровня
        // ====================================================

        for (int i = 0; i < 64; i++){
            int x0 = i * w / 64;
            int x1 = (i + 1) * w / 64 - 1;
            fillRect(x0, y1, x1, y2 - 1, i << 5);
        }

        // ====================================================
        // BLUE — 32 уровня
        // ====================================================

        for (int i = 0; i < 32; i++){
            int x0 = i * w / 32;
            int x1 = (i + 1) * w / 32 - 1;
            fillRect(x0, y2, x1, y3 - 1, i);
        }

        // ====================================================
        // Основные цвета RGB565
        // ====================================================

        const uint16_t colors[] = {
            0x0000, 0xF800, 0x07E0, 0x001F,
            0xFFE0, 0xF81F, 0x07FF, 0xFFFF
        };

        for (int i = 0; i < 8; i++){
            int x0 = i * w / 8;
            int x1 = (i + 1) * w / 8 - 1;
            fillRect(x0, y3, x1, y4 - 1, colors[i]);
        }

        // ====================================================
        // RGB градиент
        // ====================================================

        for (int x = 0; x < w; x++){
            uint8_t r, g, b;
            int p = x * 3 * 255 / w;
            int part = p / 255;
            int v = p % 255;

            if (part == 0){
                r = 255 - v; g = v; b = 0;
            } else if (part == 1){
                r = 0; g = 255 - v; b = v;
            } else {
                r = v; g = 0; b = 255 - v;
            }

            uint16_t color = ((r & 0xF8) << 8) |
                             ((g & 0xFC) << 3) |
                             (b >> 3);

            vLine(x, y4, y5 - 1, color);
        }

        // ====================================================
        // Серый RGB565 — 32 уровня
        // ====================================================

        for (int x = 0; x < w; x++){
            int level = x * 32 / w;
            if (level > 31) level = 31;

            uint16_t r = level;
            uint16_t g = level * 63 / 31;
            uint16_t b = level;

            uint16_t color = (r << 11) | (g << 5) | b;

            vLine(x, y5, y6, color);
        }
    } else {
        // ====================================================
        // RGB332
        // RRR GGG BB
        // ====================================================

        // RED — 8 уровней
        for (int i = 0; i < 8; i++){
            int x0 = i * w / 8;
            int x1 = (i + 1) * w / 8 - 1;
            fillRect(x0, y0, x1, y1 - 1, i << 5);
        }

        // GREEN — 8 уровней
        for (int i = 0; i < 8; i++){
            int x0 = i * w / 8;
            int x1 = (i + 1) * w / 8 - 1;
            fillRect(x0, y1, x1, y2 - 1, i << 2);
        }

        // BLUE — 4 уровня
        for (int i = 0; i < 4; i++){
            int x0 = i * w / 4;
            int x1 = (i + 1) * w / 4 - 1;
            fillRect(x0, y2, x1, y3 - 1, i);
        }

        // ====================================================
        // Основные цвета RGB332
        // ====================================================

        const uint8_t colors[] = {
            0x00,       // Black
            0xE0,       // Red
            0x1C,       // Green
            0x03,       // Blue
            0xFC,       // Yellow
            0xE3,       // Magenta
            0x1F,       // Cyan
            0xFF        // White
        };

        for (int i = 0; i < 8; i++){
            int x0 = i * w / 8;
            int x1 = (i + 1) * w / 8 - 1;
            fillRect(x0, y3, x1, y4 - 1, colors[i]);
        }

        // ====================================================
        // RGB градиент
        // ====================================================

        for (int x = 0; x < w; x++){
            uint8_t r, g, b;
            int p = x * 3 * 255 / w;
            int part = p / 255;
            int v = p % 255;

            if (part == 0){
                r = 255 - v; g = v; b = 0;
            } else if (part == 1){
                r = 0; g = 255 - v; b = v;
            } else {
                r = v; g = 0; b = 255 - v;
            }

            uint8_t color = (r & 0xE0) |
                            ((g & 0xE0) >> 3) |
                            (b >> 6);

            vLine(x, y4, y5 - 1, color);
        }

        // ====================================================
        // Серый градиент RGB332 — 4 нейтральных уровня
        // ====================================================

        for (int x = 0; x < w; x++){
            int level = x * 4 / w;
            if (level > 3) level = 3;

            uint8_t r = level * 7 / 3;
            uint8_t g = level * 7 / 3;
            uint8_t b = level;

            uint8_t color = (r << 5) | (g << 2) | b;

            vLine(x, y5, y6, color);
        }
    }
}

void VGA_esp32::cls(uint16_t col){
    auto& s = _s;
    if (!s.inited) return;

    if (s.is8bit){
        memset(s.fb1, (uint8_t)col, s.size);
    } else {
        if ((uint8_t)col == (uint8_t)(col >> 8)){
            memset(s.fb1, col, s.fullSize);
        } else {
            uint16_t* cpy;
            uint16_t* scr = cpy = (uint16_t*)s.fb1;
            for (int i = 0; i < s.width; i++) *scr++ = col;

            int dummy = 1; 
            int lines = s.maxY;  
            int copyBytes = s.lineSize;
            int offset = s.width;
        
            while (lines > 0){ 
                if (lines >= dummy){
                    memcpy(scr, cpy, copyBytes);
                    lines -= dummy;
                    scr += offset;
                    copyBytes <<= 1;
                    offset <<= 1;
                    dummy <<= 1;
                } else {
                    copyBytes =s.lineSize * lines;
                    memcpy(scr, cpy, copyBytes);
                    break;
                }
            }            
        }
    }
}

uint16_t VGA_esp32::getPixel(int x, int y){
    auto& s = _s;
    if (!s.inited) return 0;
    if (x < s.vpX0 || y < s.vpY0 || x > s.vpX1 ||  y > s.vpY1) return 0;

    if (s.is8bit){
        return (uint16_t)s.bLine8[y][x];
    } else {
        return s.bLine16[y][x];
    }   
}

void VGA_esp32::hLine(int x0, int y, int x1, uint16_t col){
    auto& s = _s;

    if (!s.inited) return;
    if (y < s.vpY0 || y > s.vpY1) return;

    if (x0 > x1) std::swap(x0, x1);
    if (x0 > s.vpX1 || x1 < s.vpX0) return;

    x0 = std::max(s.vpX0, x0);
    x1 = std::min(s.vpX1, x1);

    int count = x1 - x0 + 1;

    if (s.is8bit){
        memset(&s.bLine8[y][x0], (uint8_t)col, count);
    } else {
        uint16_t* scr = &s.bLine16[y][x0];

        if ((uint8_t)col == (uint8_t)(col >> 8)){
            memset(scr, (uint8_t)col, count << 1);
        } else {

            // Align to 32-bit boundary
            if ((uintptr_t)scr & 2){
                *scr++ = col;
                --count;
            }

            // Duplicate RGB565 pixel
            const uint32_t c32 = (uint32_t)col |
                                ((uint32_t)col << 16);

            typedef uint32_t __attribute__((may_alias)) u32_alias;
            u32_alias* dst = reinterpret_cast<u32_alias*>(scr);

            // Write 8 pixels per iteration
            while (count >= 8){
                dst[0] = c32;
                dst[1] = c32;
                dst[2] = c32;
                dst[3] = c32;

                dst += 4;
                count -= 8;
            }

            // Remaining pixel pairs
            while (count >= 2){
                *dst++ = c32;
                count -= 2;
            }

            // Last pixel
            if (count)
                *reinterpret_cast<uint16_t*>(dst) = col;
        }
    }
}

void VGA_esp32::hLineLen(int x, int y, int len, uint16_t col){
    if (len <= 0) return;
    hLine(x, y, (int)std::min<int64_t>(INT_MAX, (int64_t)x + len - 1), col);
}

void VGA_esp32::vLine(int x, int y0, int y1, uint16_t col){
    auto& s = _s;

    if (!s.inited) return;

    if (x < s.vpX0 || x > s.vpX1) return;
    if (y0 > y1) std::swap(y0, y1);
    if (y0 > s.vpY1 || y1 < s.vpY0) return;

    y0 = std::max(s.vpY0, y0);
    y1 = std::min(s.vpY1, y1);

    int count = y1 - y0 + 1;

    const int w1 = s.width;
    const int w2 = w1 << 1;
    const int w3 = w1 * 3;
    const int w4 = w1 << 2;
    const int w5 = w1 * 5;
    const int w6 = w1 * 6;
    const int w7 = w1 * 7;
    const int w8 = w1 << 3;

    if (s.is8bit){
        const uint8_t color = (uint8_t)col;
        uint8_t* scr = &s.bLine8[y0][x];

        while (count >= 8){
            scr[0]  = color;
            scr[w1] = color;
            scr[w2] = color;
            scr[w3] = color;
            scr[w4] = color;
            scr[w5] = color;
            scr[w6] = color;
            scr[w7] = color;

            count -= 8;
            if (!count) return;
            scr += w8;
        }

        while (count > 0){
            *scr = color;

            if (--count == 0) break;
            scr += w1;
        }
    } else {
        uint16_t* scr = &s.bLine16[y0][x];

        while (count >= 8){
            scr[0]  = col;
            scr[w1] = col;
            scr[w2] = col;
            scr[w3] = col;
            scr[w4] = col;
            scr[w5] = col;
            scr[w6] = col;
            scr[w7] = col;

            count -= 8;
            if (!count) return;
            scr += w8;
        }

        while (count > 0){
            *scr = col;

            if (--count == 0) break;
            scr += w1;
        }
    }
}

void VGA_esp32::vLineLen(int x, int y, int len, uint16_t col){
    if (len <= 0) return;
    vLine(x, y, (int)std::min<int64_t>(INT_MAX, (int64_t)y + len - 1), col);
}

void VGA_esp32::rect(int x0, int y0, int x1, int y1, uint16_t col){
    auto& s = _s;

    if (!s.inited) return;
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    if (x0 > s.vpX1 || y0 > s.vpY1 || x1 < s.vpX0 || y1 < s.vpY0) return;

    if (x0 == x1 && y0 == y1){
        putPixel(x0, y0, col);
        return;
    }

    if (x0 == x1){
        vLine(x0, y0, y1, col);
        return;
    }

    if (y0 == y1){
        hLine(x0, y0, x1, col);
        return;
    }

    if (x0 >= s.vpX0 && y0 >= s.vpY0 && x1 <= s.vpX1 && y1 <= s.vpY1){
        int sizeX = x1 - x0 + 1;
        int sizeY = y1 - y0 - 1;        
        int skip1 = x1 - x0; 
        int skip2 = s.width - x1 + x0;        

        if (s.is8bit){
            uint8_t* src = &s.bLine8[y0][x0];
            uint8_t color = (uint8_t)col;

            memset(src, color, sizeX); src += s.width;
            while (sizeY-- > 0){
                *src = color; src += skip1;
                *src = color; src += skip2;
            }
            memset(src, color, sizeX);
        } else {
            uint16_t* src = &s.bLine16[y0][x0];
            uint16_t* cpy = src;
            int lineSize = sizeX << 1;
            
            if ((uint8_t)col == (uint8_t)(col >> 8)){
                memset(src, (uint8_t)col, lineSize);
                src += s.width;
            } else {
                while (sizeX-- > 0) *src++ = col; 
                src += skip2 - 1;       
            }

            while (sizeY-- > 0){
                *src = col; src += skip1;
                *src = col; src += skip2;
            }

            memcpy(src, cpy, lineSize);            
        }

        return;
    }

    hLine(x0, y0, x1, col);
    hLine(x0, y1, x1, col);
    vLine(x0, y0 + 1, y1 - 1, col);
    vLine(x1, y0 + 1, y1 - 1, col);
}

void VGA_esp32::fillRect(
    int x0, int y0,
    int x1, int y1,
    uint16_t col
){
    auto& s = _s;

    if (!s.inited) return;

    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);

    // Полностью вне viewport
    if (x0 > s.vpX1 || y0 > s.vpY1 ||
        x1 < s.vpX0 || y1 < s.vpY0)
        return;

    // Clipping
    x0 = std::max(x0, s.vpX0);
    x1 = std::min(x1, s.vpX1);
    y0 = std::max(y0, s.vpY0);
    y1 = std::min(y1, s.vpY1);

    // Один пиксель
    if (x0 == x1 && y0 == y1){
        putPixel(x0, y0, col);
        return;
    }

    // Вертикальная линия
    if (x0 == x1){
        vLine(x0, y0, y1, col);
        return;
    }

    // Горизонтальная линия
    if (y0 == y1){
        hLine(x0, y0, x1, col);
        return;
    }

    // Весь framebuffer
    if (x0 == 0 && y0 == 0 &&
        x1 == s.maxX && y1 == s.maxY){
        cls(col);
        return;
    }

    const int sizeX = x1 - x0 + 1;
    const int sizeY = y1 - y0 + 1;
    const int stride = s.width;

    constexpr int DIRECT_LIMIT = 64;

    // ========================================
    // RGB332 — ROW COPY
    // ========================================

    if (s.is8bit){

        uint8_t* src = &s.bLine8[y0][x0];

        memset(src, (uint8_t)col, sizeX);

        uint8_t* dst = src;

        for (int y = 1; y < sizeY; ++y){
            dst += stride;
            memcpy(dst, src, sizeX);
        }

        return;
    }

    // ========================================
    // RGB565 — ROW COPY
    // ========================================

    if (sizeX > DIRECT_LIMIT){

        uint16_t* src = &s.bLine16[y0][x0];

        const int lineSize = sizeX << 1;

        hLine(x0, y0, x1, col);

        uint16_t* dst = src;

        for (int y = 1; y < sizeY; ++y){
            dst += stride;
            memcpy(dst, src, lineSize);
        }

        return;
    }

    // ========================================
    // RGB565 — DIRECT FILL
    // ========================================

    uint16_t* row = &s.bLine16[y0][x0];

    const uint32_t color32 =
        uint32_t(col) |
        (uint32_t(col) << 16);

    typedef uint32_t Alias32
        __attribute__((__may_alias__));

    // ========================================
    // SPECIALIZED SMALL WIDTH
    // ========================================

    if (sizeX <= 4 && (stride & 1) == 0){

        const bool aligned =
            ((uintptr_t)row & 2u) == 0;

        // ====================================
        // WIDTH = 2
        // ====================================

        if (sizeX == 2){

            if (aligned){

                int h = sizeY;

                do {
                    *reinterpret_cast<Alias32*>(row) =
                        color32;

                    if (--h == 0) break;

                    row += stride;

                } while (true);

            } else {

                int h = sizeY;

                do {
                    row[0] = col;
                    row[1] = col;

                    if (--h == 0) break;

                    row += stride;

                } while (true);
            }

            return;
        }

        // ====================================
        // WIDTH = 3
        // ====================================

        if (sizeX == 3){

            if (aligned){

                int h = sizeY;

                do {
                    *reinterpret_cast<Alias32*>(row) =
                        color32;

                    row[2] = col;

                    if (--h == 0) break;

                    row += stride;

                } while (true);

            } else {

                int h = sizeY;

                do {
                    row[0] = col;

                    *reinterpret_cast<Alias32*>(row + 1) =
                        color32;

                    if (--h == 0) break;

                    row += stride;

                } while (true);
            }

            return;
        }

        // ====================================
        // WIDTH = 4
        // ====================================

        if (aligned){

            int h = sizeY;

            do {
                Alias32* dst =
                    reinterpret_cast<Alias32*>(row);

                dst[0] = color32;
                dst[1] = color32;

                if (--h == 0) break;

                row += stride;

            } while (true);

        } else {

            int h = sizeY;

            do {
                row[0] = col;

                *reinterpret_cast<Alias32*>(row + 1) =
                    color32;

                row[3] = col;

                if (--h == 0) break;

                row += stride;

            } while (true);
        }

        return;
    }

    // ========================================
    // GENERAL DIRECT FILL — V4
    // ========================================

    for (int y = 0; y < sizeY; ++y){

        uint16_t* scr = row;
        int count = sizeX;

        // Выравнивание на 32 бита
        if ((uintptr_t)scr & 2u){
            *scr++ = col;
            --count;
        }

        Alias32* dst =
            reinterpret_cast<Alias32*>(scr);

        // 8 пикселей за итерацию
        while (count >= 8){

            dst[0] = color32;
            dst[1] = color32;
            dst[2] = color32;
            dst[3] = color32;

            dst += 4;
            count -= 8;
        }

        // 2 пикселя за итерацию
        while (count >= 2){

            *dst++ = color32;
            count -= 2;
        }

        // Последний пиксель
        if (count){
            *reinterpret_cast<uint16_t*>(dst) = col;
        }

        if (y + 1 < sizeY)
            row += stride;
    }
}

template<typename T>
static inline __attribute__((always_inline))
void drawLineFast(
    T* scr,
    int dx, int dy,
    int sx, int stride,
    T color
){
    // Exact 45-degree diagonal
    if (dx == dy){
        const int step = sx + stride;
        int count = dx;

        while (count > 0){
            *scr = color;
            scr += step;
            --count;
        }

        *scr = color;
        return;
    }

    uint32_t acc = 0x8000u;

    if (dx > dy){

        // X-major
        const uint32_t inc =
            (uint32_t(dy) << 16) / uint32_t(dx);

        const uint32_t inc2 = inc << 1;

        int count = dx;

        while (count >= 2){

            const uint32_t a1 = acc + inc;
            const uint32_t a2 = acc + inc2;

            const int c1 = int(a1 >> 16);
            const int c2 = int(a2 >> 16);

            scr[0] = color;
            scr[sx + stride * c1] = color;

            scr += sx * 2 + stride * c2;

            acc = a2 & 0xFFFFu;

            count -= 2;
        }

        // Remaining pixel
        if (count){
            *scr = color;

            acc += inc;
            scr += sx + stride * int(acc >> 16);
        }

    } else {

        // Y-major
        const uint32_t inc =
            (uint32_t(dx) << 16) / uint32_t(dy);

        const uint32_t inc2 = inc << 1;

        int count = dy;

        while (count >= 2){

            const uint32_t a1 = acc + inc;
            const uint32_t a2 = acc + inc2;

            const int c1 = int(a1 >> 16);
            const int c2 = int(a2 >> 16);

            scr[0] = color;
            scr[stride + sx * c1] = color;

            scr += stride * 2 + sx * c2;

            acc = a2 & 0xFFFFu;

            count -= 2;
        }

        // Remaining pixel
        if (count){
            *scr = color;

            acc += inc;
            scr += stride + sx * int(acc >> 16);
        }
    }

    // Last pixel
    *scr = color;
}

void VGA_esp32::line(
    int x0, int y0,
    int x1, int y1,
    uint16_t col
){
    auto& s = _s;

    if (!s.inited) return;

    // Horizontal
    if (y0 == y1){
        hLine(x0, y0, x1, col);
        return;
    }

    // Vertical
    if (x0 == x1){
        vLine(x0, y0, y1, col);
        return;
    }

    // Completely outside viewport
    if ((x0 < s.vpX0 && x1 < s.vpX0) ||
        (x0 > s.vpX1 && x1 > s.vpX1) ||
        (y0 < s.vpY0 && y1 < s.vpY0) ||
        (y0 > s.vpY1 && y1 > s.vpY1))
        return;

    // Clip only pathological long lines; normal clipped lines retain
    // the original Bresenham pixel phase and fast path.
    if (llabs((int64_t)x1 - x0) > 32767 || llabs((int64_t)y1 - y0) > 32767){
        double ax = x0, ay = y0, dx = (double)x1 - x0, dy = (double)y1 - y0;
        double t0 = 0.0, t1 = 1.0;
        auto clip = [&](double p, double q){
            if (p == 0.0) return q >= 0.0;
            double t = q / p;
            if (p < 0.0) t0 = std::max(t0, t);
            else t1 = std::min(t1, t);
            return t0 <= t1;
        };
        if (!clip(-dx, ax - s.vpX0) || !clip(dx, s.vpX1 - ax) ||
            !clip(-dy, ay - s.vpY0) || !clip(dy, s.vpY1 - ay)) return;
        x0 = (int)round(ax + dx*t0); y0 = (int)round(ay + dy*t0);
        x1 = (int)round(ax + dx*t1); y1 = (int)round(ay + dy*t1);
        line(x0, y0, x1, y1, col);
        return;
    }

    const int dx = abs(x1 - x0);
    const int dy = abs(y1 - y0);

    const int sx = (x0 < x1) ? 1 : -1;
    const int sy = (y0 < y1) ? 1 : -1;

    // Check both endpoints
    const bool inside =
        (uint32_t(x0) - uint32_t(s.vpX0) <= s.vpDX) &&
        (uint32_t(y0) - uint32_t(s.vpY0) <= s.vpDY) &&
        (uint32_t(x1) - uint32_t(s.vpX0) <= s.vpDX) &&
        (uint32_t(y1) - uint32_t(s.vpY0) <= s.vpDY);

    // ==============================
    // FAST PATH
    // ==============================

    if (inside){

        const int stride = sy * s.width;

        if (s.is8bit){
            drawLineFast(
                &s.bLine8[y0][x0],
                dx, dy,
                sx, stride,
                (uint8_t)col
            );
        } else {
            drawLineFast(
                &s.bLine16[y0][x0],
                dx, dy,
                sx, stride,
                col
            );
        }

        return;
    }

    // ==============================
    // SAFE PATH
    // ==============================

    int err = dx - dy;
    int count = std::max(dx, dy);

    if (s.is8bit){

        const uint8_t color = (uint8_t)col;

        while (true){

            if ((uint32_t(x0) - uint32_t(s.vpX0) <= s.vpDX) &&
                (uint32_t(y0) - uint32_t(s.vpY0) <= s.vpDY)){
                s.bLine8[y0][x0] = color;
            }

            if (count-- == 0) break;

            const int e2 = err * 2;

            if (e2 > -dy){
                err -= dy;
                x0 += sx;
            }

            if (e2 < dx){
                err += dx;
                y0 += sy;
            }
        }

    } else {

        while (true){

            if ((uint32_t(x0) - uint32_t(s.vpX0) <= s.vpDX) &&
                (uint32_t(y0) - uint32_t(s.vpY0) <= s.vpDY)){
                s.bLine16[y0][x0] = col;
            }

            if (count-- == 0) break;

            const int e2 = err * 2;

            if (e2 > -dy){
                err -= dy;
                x0 += sx;
            }

            if (e2 < dx){
                err += dx;
                y0 += sy;
            }
        }
    }
}

void VGA_esp32::triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t col){
    line(x0, y0, x1, y1, col);
    line(x1, y1, x2, y2, col);
    line(x2, y2, x0, y0, col);
}

// ============================================
// TRIANGLE SPAN 8 BIT
// ============================================

static inline __attribute__((always_inline))
void triangleSpan(uint8_t* scr, int count, uint8_t col)
{
    memset(scr, col, count);
}


// ============================================
// TRIANGLE SPAN 16 BIT
// ============================================

static inline __attribute__((always_inline))
void triangleSpan(uint16_t* scr, int count, uint16_t col)
{
    // Align to 32 bits
    if ((uintptr_t)scr & 2u){
        *scr++ = col;
        --count;
    }

    const uint32_t color32 =
        uint32_t(col) | (uint32_t(col) << 16);

    typedef uint32_t Alias32
        __attribute__((__may_alias__));

    Alias32* dst =
        reinterpret_cast<Alias32*>(scr);

    // 8 pixels per iteration
    while (count >= 8){

        dst[0] = color32;
        dst[1] = color32;
        dst[2] = color32;
        dst[3] = color32;

        dst += 4;
        count -= 8;
    }

    // 2 pixels per iteration
    while (count >= 2){
        *dst++ = color32;
        count -= 2;
    }

    // Last pixel
    if (count)
        *reinterpret_cast<uint16_t*>(dst) = col;
}


// ============================================
// TRIANGLE RASTERIZER CORE
// ============================================

template<typename T, bool Clip, bool Ordered>
static inline __attribute__((always_inline))
void triangleHalfCore(
    T** rows,
    int ys,
    int ye,
    int32_t xa,
    int32_t xb,
    int32_t stepA,
    int32_t stepB,
    int minX,
    int maxX,
    T color
){
    for (int y = ys; y <= ye; ++y){

        int a = xa >> 16;
        int b = xb >> 16;

        xa += stepA;
        xb += stepB;

        // Only for crossing edges
        if (!Ordered){

            if (a > b)
                std::swap(a, b);
        }

        // Only for clipped triangles
        if (Clip){

            if (a < minX)
                a = minX;

            if (b > maxX)
                b = maxX;

            if (a > b)
                continue;
        }

        triangleSpan(
            rows[y] + a,
            b - a + 1,
            color
        );
    }
}


// ============================================
// TRIANGLE HALF DISPATCHER
// ============================================

template<typename T>
static inline __attribute__((always_inline))
void triangleHalf(
    T** rows,
    int ys,
    int ye,
    int32_t xa,
    int32_t xb,
    int32_t stepA,
    int32_t stepB,
    int minX,
    int maxX,
    T color
){
    const int dy = ye - ys;

    int32_t endA = xa + stepA * dy;
    int32_t endB = xb + stepB * dy;

    // Determine left and right edges
    if (xa > xb || (xa == xb && endA > endB)){

        std::swap(xa, xb);
        std::swap(stepA, stepB);
        std::swap(endA, endB);
    }

    // Check fixed-point edge crossing
    const bool ordered = endA <= endB;

    const int a0 = xa >> 16;
    const int b0 = xb >> 16;

    const int a1 = endA >> 16;
    const int b1 = endB >> 16;

    // Check viewport
    const bool inside =
        a0 >= minX && a0 <= maxX &&
        b0 >= minX && b0 <= maxX &&
        a1 >= minX && a1 <= maxX &&
        b1 >= minX && b1 <= maxX;

    if (ordered){

        if (inside){

            // FAST PATH
            // No clipping, no edge swapping

            triangleHalfCore<T, false, true>(
                rows,
                ys, ye,
                xa, xb,
                stepA, stepB,
                minX, maxX,
                color
            );

        } else {

            // Clipping, ordered edges

            triangleHalfCore<T, true, true>(
                rows,
                ys, ye,
                xa, xb,
                stepA, stepB,
                minX, maxX,
                color
            );
        }

    } else {

        if (inside){

            // No clipping, crossing edges

            triangleHalfCore<T, false, false>(
                rows,
                ys, ye,
                xa, xb,
                stepA, stepB,
                minX, maxX,
                color
            );

        } else {

            // General safe path

            triangleHalfCore<T, true, false>(
                rows,
                ys, ye,
                xa, xb,
                stepA, stepB,
                minX, maxX,
                color
            );
        }
    }
}


// ============================================
// FILL TRIANGLE V5
// ============================================

void VGA_esp32::fillTriangle(
    int x0, int y0,
    int x1, int y1,
    int x2, int y2,
    uint16_t col
){
    auto& s = _s;

    if (!s.inited) return;

    // Sort vertices by Y
    if (y0 > y1){
        std::swap(y0, y1);
        std::swap(x0, x1);
    }

    if (y1 > y2){
        std::swap(y1, y2);
        std::swap(x1, x2);
    }

    if (y0 > y1){
        std::swap(y0, y1);
        std::swap(x0, x1);
    }

    // Vertical rejection
    if (y2 < s.vpY0 || y0 > s.vpY1)
        return;

    const int minX =
        std::min(x0, std::min(x1, x2));

    const int maxX =
        std::max(x0, std::max(x1, x2));

    // Horizontal rejection
    if (maxX < s.vpX0 || minX > s.vpX1)
        return;

    // Horizontal degenerate triangle
    if (y0 == y2){
        hLine(minX, y0, maxX, col);
        return;
    }

    // Vertical degenerate triangle
    if (minX == maxX){
        vLine(minX, y0, y2, col);
        return;
    }

    // 16.16 fast path is bounded; very large off-screen inputs use a
    // clipped floating-point fallback rather than overflowing signed arithmetic.
    if (minX < -8191 || maxX > 8191 || y0 < -8191 || y2 > 8191){
        const int ya = std::max(y0, s.vpY0);
        const int yb = std::min(y2, s.vpY1);
        for (int y = ya; y <= yb; ++y){
            if (y == y2){
                hLine(y1 == y2 ? x1 : x2, y, x2, col);
                continue;
            }
            double a = x0 + ((double)x2 - x0) * ((double)y - y0) / ((double)y2 - y0);
            double b;
            if (y < y1)
                b = x0 + ((double)x1 - x0) * ((double)y - y0) / ((double)y1 - y0);
            else
                b = x1 + ((double)x2 - x1) * ((double)y - y1) / ((double)y2 - y1);
            double l = std::max<double>(s.vpX0, floor(std::min(a,b)));
            double r = std::min<double>(s.vpX1, floor(std::max(a,b)));
            if (l <= r) hLine((int)l, y, (int)r, col);
        }
        return;
    }

    constexpr int32_t FP = 65536;

    // Long edge 0 -> 2
    const int32_t stepB =
        ((x2 - x0) * FP) / (y2 - y0);

    const int vpX0 = s.vpX0;
    const int vpX1 = s.vpX1;
    const int vpY0 = s.vpY0;
    const int vpY1 = s.vpY1;

    // ========================================
    // UPPER HALF
    // ========================================

    if (y1 > y0){

        const int ys = std::max(y0, vpY0);
        const int ye = std::min(y1 - 1, vpY1);

        if (ys <= ye){

            const int32_t stepA =
                ((x1 - x0) * FP) / (y1 - y0);

            const int32_t xa =
                x0 * FP + stepA * (ys - y0);

            const int32_t xb =
                x0 * FP + stepB * (ys - y0);

            if (s.is8bit){

                triangleHalf(
                    s.bLine8,
                    ys, ye,
                    xa, xb,
                    stepA, stepB,
                    vpX0, vpX1,
                    (uint8_t)col
                );

            } else {

                triangleHalf(
                    s.bLine16,
                    ys, ye,
                    xa, xb,
                    stepA, stepB,
                    vpX0, vpX1,
                    col
                );
            }
        }
    }

    // ========================================
    // LOWER HALF
    // ========================================

    const int ys = std::max(y1, vpY0);
    const int ye = std::min(y2 - 1, vpY1);

    if (ys <= ye){

        const int32_t stepA =
            (y2 != y1)
            ? ((x2 - x1) * FP) / (y2 - y1)
            : 0;

        const int32_t xa =
            x1 * FP + stepA * (ys - y1);

        const int32_t xb =
            x0 * FP + stepB * (ys - y0);

        if (s.is8bit){

            triangleHalf(
                s.bLine8,
                ys, ye,
                xa, xb,
                stepA, stepB,
                vpX0, vpX1,
                (uint8_t)col
            );

        } else {

            triangleHalf(
                s.bLine16,
                ys, ye,
                xa, xb,
                stepA, stepB,
                vpX0, vpX1,
                col
            );
        }
    }
    // Do not lose the final vertex to fixed-point truncation.
    if (y2 >= vpY0 && y2 <= vpY1)
        hLine(y1 == y2 ? x1 : x2, y2, x2, col);
}

void VGA_esp32::circle(int xc, int yc, int r, uint16_t col){
    auto& s = _s;

    if (!s.inited || r < 0) return;
    if (r > 16384 || xc < -1048576 || xc > 1048576 || yc < -1048576 || yc > 1048576) return;

    if (r == 0){
        putPixel(xc, yc, col);
        return;
    }

    // Круг полностью вне clipping area
    if (xc + r < s.vpX0 || xc - r > s.vpX1 ||
        yc + r < s.vpY0 || yc - r > s.vpY1) return;

    int x = 0;
    int y = r;
    int d = 1 - r;

    // Быстрый путь: весь круг внутри clipping
    if (xc - r >= s.vpX0 && xc + r <= s.vpX1 &&
        yc - r >= s.vpY0 && yc + r <= s.vpY1){

        if (s.is8bit){
            uint8_t color = (uint8_t)col;

            while (x <= y){
                s.bLine8[yc + y][xc + x] = color;
                s.bLine8[yc + y][xc - x] = color;
                s.bLine8[yc - y][xc + x] = color;
                s.bLine8[yc - y][xc - x] = color;

                s.bLine8[yc + x][xc + y] = color;
                s.bLine8[yc + x][xc - y] = color;
                s.bLine8[yc - x][xc + y] = color;
                s.bLine8[yc - x][xc - y] = color;

                x++;

                if (d < 0){
                    d += (x << 1) + 1;
                } else {
                    y--;
                    d += (2 * (x - y)) + 1;
                }
            }

        } else {
            while (x <= y){
                s.bLine16[yc + y][xc + x] = col;
                s.bLine16[yc + y][xc - x] = col;
                s.bLine16[yc - y][xc + x] = col;
                s.bLine16[yc - y][xc - x] = col;

                s.bLine16[yc + x][xc + y] = col;
                s.bLine16[yc + x][xc - y] = col;
                s.bLine16[yc - x][xc + y] = col;
                s.bLine16[yc - x][xc - y] = col;

                x++;

                if (d < 0){
                    d += (x << 1) + 1;
                } else {
                    y--;
                    d += (2 * (x - y)) + 1;
                }
            }
        }

        return;
    }

    // Частично за пределами clipping
    while (x <= y){
        putPixel(xc + x, yc + y, col);
        putPixel(xc - x, yc + y, col);
        putPixel(xc + x, yc - y, col);
        putPixel(xc - x, yc - y, col);

        putPixel(xc + y, yc + x, col);
        putPixel(xc - y, yc + x, col);
        putPixel(xc + y, yc - x, col);
        putPixel(xc - y, yc - x, col);

        x++;

        if (d < 0){
            d += (x << 1) + 1;
        } else {
            y--;
            d += (2 * (x - y)) + 1;
        }
    }
}

void VGA_esp32::fillCircle(int xc, int yc, int r, uint16_t col){
    auto& s = _s;

    if (!s.inited || r < 0) return;
    if (r > 16384 || xc < -1048576 || xc > 1048576 || yc < -1048576 || yc > 1048576) return;

    if (r == 0){
        putPixel(xc, yc, col);
        return;
    }

    if (xc + r < s.vpX0 || xc - r > s.vpX1 ||
        yc + r < s.vpY0 || yc - r > s.vpY1) return;

    // Small/normal circles: integer monotonic scan, no sqrt per row.
    int x = r;
    const int rr = r * r + r;
    int xx = x * x;
    int yy = 0;
    hLine(xc - r, yc, xc + r, col);
    for (int y = 1; y <= r; ++y){
        yy += 2 * y - 1;
        while (x > 0 && xx + yy > rr){
            xx -= 2 * x - 1;
            --x;
        }
        hLine(xc - x, yc + y, xc + x, col);
        hLine(xc - x, yc - y, xc + x, col);
    }
}

void VGA_esp32::thickLine(int x0, int y0, int x1, int y1, int width, uint16_t col){
    auto& s = _s;

    if (!s.inited || width <= 0) return;
    if (width > 32768 || x0 < -1048576 || x0 > 1048576 || x1 < -1048576 || x1 > 1048576 ||
        y0 < -1048576 || y0 > 1048576 || y1 < -1048576 || y1 > 1048576) return;

    if (width == 1){
        line(x0, y0, x1, y1, col);
        return;
    }

    int dx = x1 - x0;
    int dy = y1 - y0;

    if (dx == 0 && dy == 0){
        fillCircle(x0, y0, width >> 1, col);
        return;
    }

    float len = sqrtf((float)dx * dx + (float)dy * dy);
    float half = width * 0.5f;

    int ox = (int)roundf(-dy * half / len);
    int oy = (int)roundf( dx * half / len);

    int ax = x0 + ox;
    int ay = y0 + oy;

    int bx = x1 + ox;
    int by = y1 + oy;

    int cx = x1 - ox;
    int cy = y1 - oy;

    int dx2 = x0 - ox;
    int dy2 = y0 - oy;

    fillTriangle(ax, ay, bx, by, cx, cy, col);
    fillTriangle(ax, ay, cx, cy, dx2, dy2, col);
}

void VGA_esp32::roundRect(int x0, int y0, int x1, int y1, int r, uint16_t col){
    auto& s = _s;
    if (!s.inited) return;
    // Avoid overflow in dimension and midpoint calculations.
    if (x0 < -1048576 || x0 > 1048576 || x1 < -1048576 || x1 > 1048576 ||
        y0 < -1048576 || y0 > 1048576 || y1 < -1048576 || y1 > 1048576) return;
    if (r > 16384) r = 16384;

    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);

    if (x0 > s.vpX1 || y0 > s.vpY1 || x1 < s.vpX0 || y1 < s.vpY0) return;

    int w = x1 - x0;
    int h = y1 - y0;

    if (r <= 0){
        rect(x0, y0, x1, y1, col);
        return;
    }

    int maxR = std::min(w, h) >> 1;
    if (r > maxR) r = maxR;

    if (r == 0){
        rect(x0, y0, x1, y1, col);
        return;
    }

    hLine(x0 + r, y0, x1 - r, col);
    hLine(x0 + r, y1, x1 - r, col);
    vLine(x0, y0 + r, y1 - r, col);
    vLine(x1, y0 + r, y1 - r, col);

    int xl = x0 + r;
    int xr = x1 - r;
    int yt = y0 + r;
    int yb = y1 - r;

    int x = 0;
    int y = r;
    int d = 1 - r;

    bool inside = x0 >= s.vpX0 && y0 >= s.vpY0 &&
                  x1 <= s.vpX1 && y1 <= s.vpY1;

    if (inside){
        if (s.is8bit){
            uint8_t color = (uint8_t)col;

            while (x <= y){
                s.bLine8[yt - x][xl - y] = color;
                s.bLine8[yt - y][xl - x] = color;

                s.bLine8[yt - x][xr + y] = color;
                s.bLine8[yt - y][xr + x] = color;

                s.bLine8[yb + x][xl - y] = color;
                s.bLine8[yb + y][xl - x] = color;

                s.bLine8[yb + x][xr + y] = color;
                s.bLine8[yb + y][xr + x] = color;

                x++;

                if (d < 0) d += (x << 1) + 1;
                else {
                    y--;
                    d += (2 * (x - y)) + 1;
                }
            }
        } else {
            while (x <= y){
                s.bLine16[yt - x][xl - y] = col;
                s.bLine16[yt - y][xl - x] = col;

                s.bLine16[yt - x][xr + y] = col;
                s.bLine16[yt - y][xr + x] = col;

                s.bLine16[yb + x][xl - y] = col;
                s.bLine16[yb + y][xl - x] = col;

                s.bLine16[yb + x][xr + y] = col;
                s.bLine16[yb + y][xr + x] = col;

                x++;

                if (d < 0) d += (x << 1) + 1;
                else {
                    y--;
                    d += (2 * (x - y)) + 1;
                }
            }
        }

        return;
    }

    // Частично за пределами clipping
    while (x <= y){
        putPixel(xl - y, yt - x, col);
        putPixel(xl - x, yt - y, col);

        putPixel(xr + y, yt - x, col);
        putPixel(xr + x, yt - y, col);

        putPixel(xl - y, yb + x, col);
        putPixel(xl - x, yb + y, col);

        putPixel(xr + y, yb + x, col);
        putPixel(xr + x, yb + y, col);

        x++;

        if (d < 0) d += (x << 1) + 1;
        else {
            y--;
            d += (2 * (x - y)) + 1;
        }
    }
}

void VGA_esp32::fillRoundRect(int x0, int y0, int x1, int y1, int r, uint16_t col){
    auto& s = _s;
    if (!s.inited) return;
    // Avoid overflow in dimension and midpoint calculations.
    if (x0 < -1048576 || x0 > 1048576 || x1 < -1048576 || x1 > 1048576 ||
        y0 < -1048576 || y0 > 1048576 || y1 < -1048576 || y1 > 1048576) return;
    if (r > 16384) r = 16384;

    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);

    if (x0 > s.vpX1 || y0 > s.vpY1 || x1 < s.vpX0 || y1 < s.vpY0) return;

    int w = x1 - x0;
    int h = y1 - y0;

    if (r <= 0){
        fillRect(x0, y0, x1, y1, col);
        return;
    }

    int maxR = std::min(w, h) >> 1;
    if (r > maxR) r = maxR;

    if (r == 0){
        fillRect(x0, y0, x1, y1, col);
        return;
    }

    int xl = x0 + r;
    int xr = x1 - r;

    // Центральная часть
    fillRect(x0, y0 + r, x1, y1 - r, col);

    int x = r;
    const int64_t rr = (int64_t)r * r + r;
    int64_t xx = (int64_t)x * x;
    for (int dy = 1; dy <= r; ++dy){
        const int64_t yy = (int64_t)dy * dy;
        while (x > 0 && xx + yy > rr){
            xx -= 2LL * x - 1;
            --x;
        }
        hLine(xl - x, y0 + r - dy, xr + x, col);
        hLine(xl - x, y1 - r + dy, xr + x, col);
    }
}

void VGA_esp32::ellipse(int xc, int yc, int rx, int ry, uint16_t col){
    auto& s = _s;
    if (!s.inited || rx < 0 || ry < 0) return;
    if (rx > 16384 || ry > 16384 || xc < -1048576 || xc > 1048576 || yc < -1048576 || yc > 1048576) return;

    if (rx == 0 && ry == 0){
        putPixel(xc, yc, col);
        return;
    }

    if (rx == 0){
        vLine(xc, yc - ry, yc + ry, col);
        return;
    }

    if (ry == 0){
        hLine(xc - rx, yc, xc + rx, col);
        return;
    }

    // Полностью вне clipping
    if (xc + rx < s.vpX0 || xc - rx > s.vpX1 ||
        yc + ry < s.vpY0 || yc - ry > s.vpY1) return;

    int64_t rx2 = (int64_t)rx * rx;
    int64_t ry2 = (int64_t)ry * ry;

    int x = 0;
    int y = ry;

    int64_t px = 0;
    int64_t py = 2 * rx2 * y;

    int64_t p = ry2 - rx2 * ry + (rx2 >> 2);

    bool inside =
        xc - rx >= s.vpX0 && xc + rx <= s.vpX1 &&
        yc - ry >= s.vpY0 && yc + ry <= s.vpY1;

    if (inside){
        if (s.is8bit){
            uint8_t color = (uint8_t)col;

            // Region 1
            while (px < py){
                s.bLine8[yc + y][xc + x] = color;
                s.bLine8[yc + y][xc - x] = color;
                s.bLine8[yc - y][xc + x] = color;
                s.bLine8[yc - y][xc - x] = color;

                x++;
                px += 2 * ry2;

                if (p < 0){
                    p += ry2 + px;
                } else {
                    y--;
                    py -= 2 * rx2;
                    p += ry2 + px - py;
                }
            }

            // Region 2
            p = ry2 * (2LL * x + 1) * (2LL * x + 1) +
                4LL * rx2 * (y - 1) * (y - 1) -
                4LL * rx2 * ry2;

            while (y >= 0){
                if (y == 0 && x < rx){
                    hLine(xc - rx, yc, xc - x, col);
                    hLine(xc + x, yc, xc + rx, col);
                    break;
                }
                s.bLine8[yc + y][xc + x] = color;
                s.bLine8[yc + y][xc - x] = color;
                s.bLine8[yc - y][xc + x] = color;
                s.bLine8[yc - y][xc - x] = color;

                y--;

                if (p > 0){
                    p += 4LL * rx2 * (1 - 2LL * y);
                } else {
                    x++;
                    p += 8LL * ry2 * x +
                         4LL * rx2 * (1 - 2LL * y);
                }
            }
        } else {
            // Region 1
            while (px < py){
                s.bLine16[yc + y][xc + x] = col;
                s.bLine16[yc + y][xc - x] = col;
                s.bLine16[yc - y][xc + x] = col;
                s.bLine16[yc - y][xc - x] = col;

                x++;
                px += 2 * ry2;

                if (p < 0){
                    p += ry2 + px;
                } else {
                    y--;
                    py -= 2 * rx2;
                    p += ry2 + px - py;
                }
            }

            // Region 2
            p = ry2 * (2LL * x + 1) * (2LL * x + 1) +
                4LL * rx2 * (y - 1) * (y - 1) -
                4LL * rx2 * ry2;

            while (y >= 0){
                if (y == 0 && x < rx){
                    hLine(xc - rx, yc, xc - x, col);
                    hLine(xc + x, yc, xc + rx, col);
                    break;
                }
                s.bLine16[yc + y][xc + x] = col;
                s.bLine16[yc + y][xc - x] = col;
                s.bLine16[yc - y][xc + x] = col;
                s.bLine16[yc - y][xc - x] = col;

                y--;

                if (p > 0){
                    p += 4LL * rx2 * (1 - 2LL * y);
                } else {
                    x++;
                    p += 8LL * ry2 * x +
                         4LL * rx2 * (1 - 2LL * y);
                }
            }
        }

        return;
    }

    // Частично выходит за clipping
    while (px < py){
        putPixel(xc + x, yc + y, col);
        putPixel(xc - x, yc + y, col);
        putPixel(xc + x, yc - y, col);
        putPixel(xc - x, yc - y, col);

        x++;
        px += 2 * ry2;

        if (p < 0){
            p += ry2 + px;
        } else {
            y--;
            py -= 2 * rx2;
            p += ry2 + px - py;
        }
    }

    p = ry2 * (2LL * x + 1) * (2LL * x + 1) +
        4LL * rx2 * (y - 1) * (y - 1) -
        4LL * rx2 * ry2;

    while (y >= 0){
        if (y == 0 && x < rx){
            hLine(xc - rx, yc, xc - x, col);
            hLine(xc + x, yc, xc + rx, col);
            break;
        }
        putPixel(xc + x, yc + y, col);
        putPixel(xc - x, yc + y, col);
        putPixel(xc + x, yc - y, col);
        putPixel(xc - x, yc - y, col);

        y--;

        if (p > 0){
            p += 4LL * rx2 * (1 - 2LL * y);
        } else {
            x++;
            p += 8LL * ry2 * x +
                 4LL * rx2 * (1 - 2LL * y);
        }
    }
}

void VGA_esp32::fillEllipse(int xc, int yc, int rx, int ry, uint16_t col){
    auto& s = _s;
    if (!s.inited || rx < 0 || ry < 0) return;
    if (rx > 16384 || ry > 16384 || xc < -1048576 || xc > 1048576 || yc < -1048576 || yc > 1048576) return;

    if (rx == 0 && ry == 0){
        putPixel(xc, yc, col);
        return;
    }

    if (rx == 0){
        vLine(xc, yc - ry, yc + ry, col);
        return;
    }

    if (ry == 0){
        hLine(xc - rx, yc, xc + rx, col);
        return;
    }

    if (xc + rx < s.vpX0 || xc - rx > s.vpX1 ||
        yc + ry < s.vpY0 || yc - ry > s.vpY1) return;

    // Smooth filled ellipse; use the same radial tolerance as fillCircle.
    // 64-bit products are safe for the bounded radii above.
    const int64_t rx2 = (int64_t)rx * rx;
    const int64_t ry2 = (int64_t)ry * ry;
    const int64_t rr = rx2 * ry2;
    const int64_t limit = rr + rr / std::max(rx, ry);
    int x = rx;
    int64_t xx = rx2 * ry2;
    int64_t yy = 0;
    hLine(xc - x, yc, xc + x, col);
    for (int y = 1; y <= ry; ++y){
        yy += (2LL * y - 1) * rx2;
        while (x > 0 && xx + yy > limit){
            xx -= (2LL * x - 1) * ry2;
            --x;
        }
        hLine(xc - x, yc - y, xc + x, col);
        hLine(xc - x, yc + y, xc + x, col);
    }
}

void VGA_esp32::arc(int xc, int yc, int r, int startAngle, int endAngle, uint16_t col){
    auto& s = _s;
    if (!s.inited || r < 0) return;
    if (r > 16384 || xc < -1048576 || xc > 1048576 || yc < -1048576 || yc > 1048576) return;

    if (r == 0){
        putPixel(xc, yc, col);
        return;
    }

    if (xc + r < s.vpX0 || xc - r > s.vpX1 ||
        yc + r < s.vpY0 || yc - r > s.vpY1) return;

    startAngle %= 360;
    endAngle %= 360;

    if (startAngle < 0) startAngle += 360;
    if (endAngle < 0) endAngle += 360;

    // Если одинаковые углы — считаем полным кругом
    bool fullCircle = (startAngle == endAngle);

    constexpr float DEG = 0.01745329251994329577f;

    float a0 = startAngle * DEG;
    float a1 = endAngle * DEG;

    // Масштабируем векторы, чтобы дальше работать с int32
    constexpr int SCALE = 32767;

    int32_t sx = (int32_t)roundf(cosf(a0) * SCALE);
    int32_t sy = (int32_t)roundf(sinf(a0) * SCALE);

    int32_t ex = (int32_t)roundf(cosf(a1) * SCALE);
    int32_t ey = (int32_t)roundf(sinf(a1) * SCALE);

    const int sweep = (endAngle - startAngle + 360) % 360;

    auto inArc = [&](int px, int py) -> bool {
        if (fullCircle) return true;

        int32_t dx = px - xc;
        int32_t dy = py - yc;

        int64_t crossStart = (int64_t)sx * dy - (int64_t)sy * dx;
        int64_t crossEnd   = (int64_t)ex * dy - (int64_t)ey * dx;

        if (sweep <= 180)
            return crossStart >= 0 && crossEnd <= 0;

        return crossStart >= 0 || crossEnd <= 0;
    };

    bool inside =
        xc - r >= s.vpX0 && xc + r <= s.vpX1 &&
        yc - r >= s.vpY0 && yc + r <= s.vpY1;

    int x = 0;
    int y = r;
    int d = 1 - r;

    if (inside){
        if (s.is8bit){
            uint8_t color = (uint8_t)col;

            auto draw = [&](int px, int py){
                if (inArc(px, py))
                    s.bLine8[py][px] = color;
            };

            while (x <= y){
                draw(xc + x, yc + y);
                draw(xc - x, yc + y);
                draw(xc + x, yc - y);
                draw(xc - x, yc - y);

                draw(xc + y, yc + x);
                draw(xc - y, yc + x);
                draw(xc + y, yc - x);
                draw(xc - y, yc - x);

                x++;

                if (d < 0){
                    d += (x << 1) + 1;
                } else {
                    y--;
                    d += (2 * (x - y)) + 1;
                }
            }
        } else {
            auto draw = [&](int px, int py){
                if (inArc(px, py))
                    s.bLine16[py][px] = col;
            };

            while (x <= y){
                draw(xc + x, yc + y);
                draw(xc - x, yc + y);
                draw(xc + x, yc - y);
                draw(xc - x, yc - y);

                draw(xc + y, yc + x);
                draw(xc - y, yc + x);
                draw(xc + y, yc - x);
                draw(xc - y, yc - x);

                x++;

                if (d < 0){
                    d += (x << 1) + 1;
                } else {
                    y--;
                    d += (2 * (x - y)) + 1;
                }
            }
        }

        return;
    }

    // Частично за clipping
    auto draw = [&](int px, int py){
        if (inArc(px, py))
            putPixel(px, py, col);
    };

    while (x <= y){
        draw(xc + x, yc + y);
        draw(xc - x, yc + y);
        draw(xc + x, yc - y);
        draw(xc - x, yc - y);

        draw(xc + y, yc + x);
        draw(xc - y, yc + x);
        draw(xc + y, yc - x);
        draw(xc - y, yc - x);

        x++;

        if (d < 0){
            d += (x << 1) + 1;
        } else {
            y--;
            d += (2 * (x - y)) + 1;
        }
    }
}

void VGA_esp32::pie(int xc, int yc, int r, int startAngle, int endAngle, uint16_t col){
    auto& s = _s;
    if (!s.inited || r < 0) return;
    if (r > 16384 || xc < -1048576 || xc > 1048576 || yc < -1048576 || yc > 1048576) return;

    if (r == 0){
        putPixel(xc, yc, col);
        return;
    }

    // Полностью вне clipping
    if (xc + r < s.vpX0 || xc - r > s.vpX1 ||
        yc + r < s.vpY0 || yc - r > s.vpY1) return;

    startAngle %= 360;
    endAngle %= 360;

    if (startAngle < 0) startAngle += 360;
    if (endAngle < 0) endAngle += 360;

    // Одинаковые углы = полный круг
    if (startAngle == endAngle){
        circle(xc, yc, r, col);
        return;
    }

    constexpr float DEG = 0.01745329251994329577f;

    float a0 = startAngle * DEG;
    float a1 = endAngle * DEG;

    int x0 = xc + (int)roundf(cosf(a0) * r);
    int y0 = yc + (int)roundf(sinf(a0) * r);

    int x1 = xc + (int)roundf(cosf(a1) * r);
    int y1 = yc + (int)roundf(sinf(a1) * r);

    // Дуга
    arc(xc, yc, r, startAngle, endAngle, col);

    // Две стороны сектора
    line(xc, yc, x0, y0, col);
    line(xc, yc, x1, y1, col);
}

void VGA_esp32::fillPie(int xc, int yc, int r, int startAngle, int endAngle, uint16_t col){
    auto& s = _s;
    if (!s.inited || r < 0) return;
    if (r > 16384 || xc < -1048576 || xc > 1048576 || yc < -1048576 || yc > 1048576) return;

    if (r == 0){
        putPixel(xc, yc, col);
        return;
    }

    if (xc + r < s.vpX0 || xc - r > s.vpX1 ||
        yc + r < s.vpY0 || yc - r > s.vpY1) return;

    startAngle %= 360;
    endAngle %= 360;

    if (startAngle < 0) startAngle += 360;
    if (endAngle < 0) endAngle += 360;

    if (startAngle == endAngle){
        fillCircle(xc, yc, r, col);
        return;
    }

    int sweep = endAngle - startAngle;
    if (sweep < 0) sweep += 360;

    constexpr float DEG = 0.01745329251994329577f;
    constexpr int SCALE = 32767;

    // -------------------------------------------------------
    // Ширина видимой строки по тому же правилу, что fillCircle().
    // -------------------------------------------------------

    // No radius-sized stack allocation. Match fillCircle's coverage.
    const double rr = (double)r * r + r;

    // -------------------------------------------------------
    // Заполнение сектора <= 180°
    // -------------------------------------------------------

    auto fillSector = [&](int a0, int a1){

        float r0 = a0 * DEG;
        float r1 = a1 * DEG;

        int32_t sx = (int32_t)roundf(cosf(r0) * SCALE);
        int32_t sy = (int32_t)roundf(sinf(r0) * SCALE);

        int32_t ex = (int32_t)roundf(cosf(r1) * SCALE);
        int32_t ey = (int32_t)roundf(sinf(r1) * SCALE);

        int ya = std::max(yc - r, s.vpY0);
        int yb = std::min(yc + r, s.vpY1);

        for (int py = ya; py <= yb; py++){

            int dy = py - yc;

            // Ширина текущей строки круга
            int xr = (int)std::min<double>(r, sqrt(std::max(0.0, rr - (double)dy * dy)));

            if (xr < 0) continue;

            int left  = xc - xr;
            int right = xc + xr;

            if (left < s.vpX0) left = s.vpX0;
            if (right > s.vpX1) right = s.vpX1;

            if (left > right) continue;

            int minX = left - xc;
            int maxX = right - xc;

            // -------------------------
            // START ray
            // -------------------------

            if (sy > 0){
                int64_t num = (int64_t)sx * dy;
                int bound = (int)floor((double)num / sy);

                if (bound < maxX)
                    maxX = bound;
            }
            else if (sy < 0){
                int64_t num = (int64_t)sx * dy;
                int bound = (int)ceil((double)num / sy);

                if (bound > minX)
                    minX = bound;
            }
            else{
                if ((int64_t)sx * dy < 0)
                    continue;
            }

            // -------------------------
            // END ray
            // -------------------------

            if (ey > 0){
                int64_t num = (int64_t)dy * ex;
                int bound = (int)ceil((double)num / ey);

                if (bound > minX)
                    minX = bound;
            }
            else if (ey < 0){
                int64_t num = (int64_t)dy * ex;
                int bound = (int)floor((double)num / ey);

                if (bound < maxX)
                    maxX = bound;
            }
            else{
                if (-(int64_t)dy * ex < 0)
                    continue;
            }

            if (minX <= maxX)
                hLine(xc + minX, py, xc + maxX, col);
        }
    };

    // -------------------------------------------------------
    // Сам сектор
    // -------------------------------------------------------

    if (sweep <= 180){
        fillSector(startAngle, startAngle + sweep);
    }else{
        int middle = startAngle + 180;

        fillSector(startAngle, middle);
        fillSector(middle, startAngle + sweep);
    }
}

void VGA_esp32::polygon(int xc, int yc, int r, int sides, int angle, uint16_t col){
    auto& s = _s;
    if (!s.inited || r < 0 || sides < 3 || sides > 32768) return;
    if (r > 16384 || xc < -1048576 || xc > 1048576 || yc < -1048576 || yc > 1048576) return;

    if (r == 0){
        putPixel(xc, yc, col);
        return;
    }

    constexpr float DEG = 0.01745329251994329577f;

    float a = (angle % 360) * DEG;
    float step = (360.0f / sides) * DEG;

    // Начальный вектор
    float vx = cosf(a) * r;
    float vy = sinf(a) * r;

    // Матрица поворота на одну вершину
    float cs = cosf(step);
    float sn = sinf(step);

    int firstX = xc + (int)roundf(vx);
    int firstY = yc + (int)roundf(vy);

    int prevX = firstX;
    int prevY = firstY;

    for (int i = 1; i < sides; i++){
        float nx = vx * cs - vy * sn;
        float ny = vx * sn + vy * cs;

        vx = nx;
        vy = ny;

        int px = xc + (int)roundf(vx);
        int py = yc + (int)roundf(vy);

        line(prevX, prevY, px, py, col);

        prevX = px;
        prevY = py;
    }

    // Последняя вершина -> первая
    line(prevX, prevY, firstX, firstY, col);
}

void VGA_esp32::fillPolygon(int xc, int yc, int r, int sides, int angle, uint16_t col){
    auto& s = _s;
    if (!s.inited || r < 0 || sides < 3 || sides > 32768) return;
    if (r > 16384 || xc < -1048576 || xc > 1048576 || yc < -1048576 || yc > 1048576) return;

    if (r == 0){
        putPixel(xc, yc, col);
        return;
    }

    if (xc + r < s.vpX0 || xc - r > s.vpX1 ||
        yc + r < s.vpY0 || yc - r > s.vpY1) return;

    constexpr float DEG = 0.01745329251994329577f;

    float a = (angle % 360) * DEG;
    float step = (360.0f / sides) * DEG;

    float vx = cosf(a) * r;
    float vy = sinf(a) * r;

    float cs = cosf(step);
    float sn = sinf(step);

    // -----------------------------------------------------
    // Вершины
    // -----------------------------------------------------

    std::unique_ptr<int, decltype(&free)> vertices(
        (int*)malloc((size_t)sides * 2 * sizeof(int)), &free);
    if (!vertices) return;
    int* px = vertices.get();
    int* py = px + sides;

    px[0] = xc + (int)roundf(vx);
    py[0] = yc + (int)roundf(vy);

    int minY = py[0];
    int maxY = py[0];

    for (int i = 1; i < sides; i++){
        float nx = vx * cs - vy * sn;
        float ny = vx * sn + vy * cs;

        vx = nx;
        vy = ny;

        px[i] = xc + (int)roundf(vx);
        py[i] = yc + (int)roundf(vy);

        if (py[i] < minY) minY = py[i];
        if (py[i] > maxY) maxY = py[i];
    }

    // -----------------------------------------------------
    // Ограничиваем Y clipping-областью
    // -----------------------------------------------------

    int drawMinY = std::max(minY, s.vpY0);
    int drawMaxY = std::min(maxY, s.vpY1);

    if (drawMinY > drawMaxY) return;

    int height = drawMaxY - drawMinY + 1;

    // -----------------------------------------------------
    // Левая и правая граница каждой строки
    // -----------------------------------------------------

    std::unique_ptr<int, decltype(&free)> spans(
        (int*)malloc((size_t)height * 2 * sizeof(int)), &free);
    if (!spans) return;
    int* left = spans.get();
    int* right = left + height;

    for (int i = 0; i < height; i++){
        left[i]  = INT_MAX;
        right[i] = INT_MIN;
    }

    // -----------------------------------------------------
    // Растеризация всех рёбер
    // -----------------------------------------------------

    for (int i = 0, j = sides - 1; i < sides; j = i++){

        int x0 = px[j];
        int y0 = py[j];
        int x1 = px[i];
        int y1 = py[i];

        // Горизонтальное ребро отдельно
        if (y0 == y1){
            if (y0 >= drawMinY && y0 <= drawMaxY){
                int idx = y0 - drawMinY;

                int xl = std::min(x0, x1);
                int xr = std::max(x0, x1);

                if (xl < left[idx])  left[idx]  = xl;
                if (xr > right[idx]) right[idx] = xr;
            }

            continue;
        }

        // Всегда сверху вниз
        if (y0 > y1){
            std::swap(x0, x1);
            std::swap(y0, y1);
        }

        int ya = std::max(y0, drawMinY);
        int yb = std::min(y1, drawMaxY);

        if (ya > yb) continue;

        int dy = y1 - y0;
        int dx = x1 - x0;

        // 16.16 fixed point
        int64_t xFixed =
            ((int64_t)x0 * 65536) +
            ((int64_t)dx * (ya - y0) * 65536) / dy;

        int64_t stepFixed =
            ((int64_t)dx * 65536) / dy;

        for (int y = ya; y <= yb; y++){
            int xx = (int)((xFixed + 0x8000) >> 16);
            int idx = y - drawMinY;

            if (xx < left[idx])  left[idx]  = xx;
            if (xx > right[idx]) right[idx] = xx;

            xFixed += stepFixed;
        }
    }

    // -----------------------------------------------------
    // Заполнение
    // -----------------------------------------------------

    for (int y = drawMinY; y <= drawMaxY; y++){
        int idx = y - drawMinY;

        int x0 = left[idx];
        int x1 = right[idx];

        if (x0 == INT_MAX || x1 == INT_MIN)
            continue;

        if (x0 < s.vpX0) x0 = s.vpX0;
        if (x1 > s.vpX1) x1 = s.vpX1;

        if (x0 <= x1)
            hLine(x0, y, x1, col);
    }
}

void VGA_esp32::floodFill(int x, int y, uint16_t col){
    auto& s = _s;

    if (!s.inited) return;
    if (x < s.vpX0 || x > s.vpX1 || y < s.vpY0 || y > s.vpY1) return;

    struct Span{
        int16_t x1;
        int16_t x2;
        int16_t y;
    };

    int capacity = 256;

    Span* stack = (Span*)malloc(capacity * sizeof(Span));
    if (!stack) return;

    int sp = 0;
    auto reserveSpan = [&]() -> bool {
        if (sp < capacity) return true;
        if (capacity > INT_MAX / 2 / (int)sizeof(Span)) return false;
        int next = capacity * 2;
        Span* p = (Span*)realloc(stack, (size_t)next * sizeof(Span));
        if (!p) return false;
        stack = p;
        capacity = next;
        return true;
    };

    // ========================================================
    // 8 BIT / PALETTE
    // ========================================================

    if (s.is8bit){
        uint8_t newCol = (uint8_t)col;
        uint8_t oldCol = s.bLine8[y][x];

        if (oldCol == newCol){
            free(stack);
            return;
        }

        uint8_t* row = s.bLine8[y];

        // ----------------------------------------------------
        // Первый span
        // ----------------------------------------------------

        int xl = x;
        int xr = x;

        while (xl > s.vpX0 && row[xl - 1] == oldCol)
            xl--;

        while (xr < s.vpX1 && row[xr + 1] == oldCol)
            xr++;

        memset(row + xl, newCol, xr - xl + 1);

        stack[sp++] = {
            (int16_t)xl,
            (int16_t)xr,
            (int16_t)y
        };

        // ----------------------------------------------------
        // Обработка spans
        // ----------------------------------------------------

        while (sp > 0){
            Span p = stack[--sp];

            // Строка сверху и снизу
            for (int dir = -1; dir <= 1; dir += 2){
                int ny = p.y + dir;

                if (ny < s.vpY0 || ny > s.vpY1)
                    continue;

                uint8_t* scan = s.bLine8[ny];

                int xx = p.x1;

                while (xx <= p.x2){

                    // Пропускаем пиксели другого цвета
                    while (xx <= p.x2 && scan[xx] != oldCol)
                        xx++;

                    if (xx > p.x2)
                        break;

                    // ----------------------------------------
                    // Начало нового span
                    // ----------------------------------------

                    int start = xx;

                    while (start > s.vpX0 && scan[start - 1] == oldCol)
                        start--;

                    // ----------------------------------------
                    // Конец нового span
                    // ----------------------------------------

                    int end = xx;

                    while (end < s.vpX1 && scan[end + 1] == oldCol)
                        end++;

                    // ----------------------------------------
                    // Быстрая заливка 8-bit
                    // ----------------------------------------

                    if (!reserveSpan()){ free(stack); return; }
                    memset(
                        scan + start,
                        newCol,
                        end - start + 1
                    );

                    // ----------------------------------------
                    // Добавление span в рабочий стек
                    // ----------------------------------------

                    stack[sp++] = {
                        (int16_t)start,
                        (int16_t)end,
                        (int16_t)ny
                    };

                    xx = end + 1;
                }
            }
        }
    }

    // ========================================================
    // RGB565 16 BIT
    // ========================================================

    else{
        uint16_t newCol = col;
        uint16_t oldCol = s.bLine16[y][x];

        if (oldCol == newCol){
            free(stack);
            return;
        }

        // ----------------------------------------------------
        // Быстрая заливка RGB565
        //
        // После выравнивания пишем два пикселя
        // одной 32-bit операцией.
        // ----------------------------------------------------

        auto fill16 = [](uint16_t* dst, int count, uint16_t color){
            if (count <= 0) return;

            // Выравниваем dst на 32-bit
            if ((uintptr_t)dst & 3){
                *dst++ = color;
                count--;
            }

            uint32_t color32 =
                (uint32_t)color |
                ((uint32_t)color << 16);

            typedef uint32_t Alias32 __attribute__((may_alias));
            Alias32* dst32 = (Alias32*)dst;

            while (count >= 2){
                *dst32++ = color32;
                count -= 2;
            }

            // Нечётный последний пиксель
            if (count)
                *(uint16_t*)dst32 = color;
        };

        uint16_t* row = s.bLine16[y];

        // ----------------------------------------------------
        // Первый span
        // ----------------------------------------------------

        int xl = x;
        int xr = x;

        while (xl > s.vpX0 && row[xl - 1] == oldCol)
            xl--;

        while (xr < s.vpX1 && row[xr + 1] == oldCol)
            xr++;

        fill16(
            row + xl,
            xr - xl + 1,
            newCol
        );

        stack[sp++] = {
            (int16_t)xl,
            (int16_t)xr,
            (int16_t)y
        };

        // ----------------------------------------------------
        // Обработка spans
        // ----------------------------------------------------

        while (sp > 0){
            Span p = stack[--sp];

            // Строка сверху и снизу
            for (int dir = -1; dir <= 1; dir += 2){
                int ny = p.y + dir;

                if (ny < s.vpY0 || ny > s.vpY1)
                    continue;

                uint16_t* scan = s.bLine16[ny];

                int xx = p.x1;

                while (xx <= p.x2){

                    // Пропускаем пиксели другого цвета
                    while (xx <= p.x2 && scan[xx] != oldCol)
                        xx++;

                    if (xx > p.x2)
                        break;

                    // ----------------------------------------
                    // Начало span
                    // ----------------------------------------

                    int start = xx;

                    while (start > s.vpX0 && scan[start - 1] == oldCol)
                        start--;

                    // ----------------------------------------
                    // Конец span
                    // ----------------------------------------

                    int end = xx;

                    while (end < s.vpX1 && scan[end + 1] == oldCol)
                        end++;

                    // ----------------------------------------
                    // Быстрая RGB565 заливка
                    // ----------------------------------------

                    if (!reserveSpan()){ free(stack); return; }
                    fill16(
                        scan + start,
                        end - start + 1,
                        newCol
                    );

                    // ----------------------------------------
                    // Добавление span в рабочий стек
                    // ----------------------------------------

                    stack[sp++] = {
                        (int16_t)start,
                        (int16_t)end,
                        (int16_t)ny
                    };

                    xx = end + 1;
                }
            }
        }
    }

    free(stack);
}

void VGA_esp32::star(int x, int y, int radius, int sides, int rotation, uint16_t col){
    auto& s = _s;

    if (!s.inited || radius < 0 || sides < 2) return;
    if (radius > 16384 || sides > 32768 || x < -1048576 || x > 1048576 || y < -1048576 || y > 1048576) return;

    if (radius == 0){
        putPixel(x, y, col);
        return;
    }

    // Полностью вне clipping area
    if (x + radius < s.vpX0 || x - radius > s.vpX1 ||
        y + radius < s.vpY0 || y - radius > s.vpY1)
        return;

    constexpr float DEG = 0.01745329251994329577f;

    // Внутренний радиус = 45% внешнего
    float innerScale = 0.45f;

    // Всего вершин в 2 раза больше числа лучей
    int vertices = sides << 1;

    // Угол между соседними вершинами
    float step = (180.0f / sides) * DEG;
    float angle = (rotation % 360) * DEG;

    // ========================================================
    // Начальный единичный вектор
    // ========================================================

    float vx = cosf(angle);
    float vy = sinf(angle);

    // ========================================================
    // Матрица поворота на один шаг
    //
    // [ cos -sin ]
    // [ sin  cos ]
    // ========================================================

    float cs = cosf(step);
    float sn = sinf(step);

    // ========================================================
    // Первая вершина всегда внешняя
    // ========================================================

    int firstX = x + (int)roundf(vx * radius);
    int firstY = y + (int)roundf(vy * radius);

    int prevX = firstX;
    int prevY = firstY;

    // ========================================================
    // Остальные вершины
    // ========================================================

    for (int i = 1; i < vertices; i++){

        // Поворачиваем единичный вектор
        float nx = vx * cs - vy * sn;
        float ny = vx * sn + vy * cs;

        vx = nx;
        vy = ny;

        float r;

        if (i & 1)
            r = radius * innerScale;
        else
            r = radius;

        int px = x + (int)roundf(vx * r);
        int py = y + (int)roundf(vy * r);

        line(
            prevX,
            prevY,
            px,
            py,
            col
        );

        prevX = px;
        prevY = py;
    }

    // ========================================================
    // Замыкаем последнюю вершину с первой
    // ========================================================

    line(
        prevX,
        prevY,
        firstX,
        firstY,
        col
    );
}

void VGA_esp32::fillStar(int xc, int yc, int radius, int sides, int rotation, uint16_t col){
    auto& s = _s;

    if (!s.inited || radius < 0 || sides < 2) return;
    if (radius > 16384 || sides > 32768 || xc < -1048576 || xc > 1048576 || yc < -1048576 || yc > 1048576) return;

    constexpr int MAX_SIDES = 64;
    constexpr int MAX_EDGES = MAX_SIDES * 2;

    if (sides > MAX_SIDES) return;

    if (radius == 0){
        putPixel(xc, yc, col);
        return;
    }

    if (xc + radius < s.vpX0 || xc - radius > s.vpX1 ||
        yc + radius < s.vpY0 || yc - radius > s.vpY1)
        return;

    constexpr float DEG = 0.01745329251994329577f;

    struct Edge{
        int16_t yStart;
        int16_t yEnd;
        int64_t x;
        int64_t dx;
    };

    struct Work {
        int px[MAX_EDGES], py[MAX_EDGES], nodes[MAX_EDGES];
        Edge edges[MAX_EDGES], active[MAX_EDGES];
    };
    std::unique_ptr<Work, decltype(&free)> work((Work*)malloc(sizeof(Work)), &free);
    if (!work) return;
    int* px = work->px;
    int* py = work->py;
    int* nodes = work->nodes;
    Edge* edges = work->edges;
    Edge* active = work->active;

    int count = sides << 1;

    // ========================================================
    // Генерация вершин
    // ========================================================

    float innerRadius = radius * 0.45f;

    float angle = (rotation % 360) * DEG;
    float step = (180.0f / sides) * DEG;

    float vx = cosf(angle);
    float vy = sinf(angle);

    float cs = cosf(step);
    float sn = sinf(step);

    int minY = INT_MAX;
    int maxY = INT_MIN;

    for (int i = 0; i < count; i++){
        float r = (i & 1) ? innerRadius : (float)radius;

        int xx = xc + (int)roundf(vx * r);
        int yy = yc + (int)roundf(vy * r);

        px[i] = xx;
        py[i] = yy;

        if (yy < minY) minY = yy;
        if (yy > maxY) maxY = yy;

        float nx = vx * cs - vy * sn;
        float ny = vx * sn + vy * cs;

        vx = nx;
        vy = ny;
    }

    // ========================================================
    // Y clipping
    // ========================================================

    int drawMinY = std::max(minY, s.vpY0);
    int drawMaxY = std::min(maxY, s.vpY1);

    if (drawMinY > drawMaxY) return;

    // Include horizontal boundary edges and isolated uppermost vertices.
    for (int i = 0, j = count - 1; i < count; j = i++){
        if (py[i] == py[j]) hLine(px[j], py[i], px[i], col);
        else if (py[i] == minY) putPixel(px[i], py[i], col);
    }

    // ========================================================
    // Формируем Edge Table
    // ========================================================

    int edgeCount = 0;

    for (int i = 0, j = count - 1; i < count; j = i++){
        int x0 = px[j];
        int y0 = py[j];

        int x1 = px[i];
        int y1 = py[i];

        // Горизонтальное ребро не участвует в even-odd
        if (y0 == y1) continue;

        // Всегда сверху вниз
        if (y0 > y1){
            std::swap(x0, x1);
            std::swap(y0, y1);
        }

        int dy = y1 - y0;
        int dx = x1 - x0;

        // Полуоткрытый диапазон:
        // y0 < y <= y1

        int yStart = y0 + 1;
        int yEnd = y1;

        if (yStart < drawMinY) yStart = drawMinY;
        if (yEnd > drawMaxY) yEnd = drawMaxY;

        if (yStart > yEnd) continue;

        Edge& e = edges[edgeCount++];

        e.yStart = (int16_t)yStart;
        e.yEnd = (int16_t)yEnd;

        // X increment для каждой следующей строки, 16.16
        e.dx = ((int64_t)dx * 65536) / dy;

        // Начальный X на yStart
        e.x = (int64_t)x0 * 65536 + e.dx * (yStart - y0);
    }

    // ========================================================
    // Сортируем рёбра по yStart
    //
    // Это выполняется только один раз.
    // ========================================================

    for (int i = 1; i < edgeCount; i++){
        Edge value = edges[i];
        int j = i - 1;

        while (j >= 0 && edges[j].yStart > value.yStart){
            edges[j + 1] = edges[j];
            j--;
        }

        edges[j + 1] = value;
    }

    // ========================================================
    // Active Edge Table
    // ========================================================

    int activeCount = 0;
    int nextEdge = 0;

    for (int y = drawMinY; y <= drawMaxY; y++){

        // ----------------------------------------------------
        // Удаляем закончившиеся рёбра
        // ----------------------------------------------------

        int dst = 0;

        for (int i = 0; i < activeCount; i++){
            if (active[i].yEnd >= y)
                active[dst++] = active[i];
        }

        activeCount = dst;

        // ----------------------------------------------------
        // Добавляем рёбра, которые начинаются на этой строке
        //
        // edges[] уже отсортирован по yStart.
        // Поэтому полного перебора edgeCount больше нет.
        // ----------------------------------------------------

        while (nextEdge < edgeCount &&
               edges[nextEdge].yStart == y){

            active[activeCount++] = edges[nextEdge++];
        }

        // ----------------------------------------------------
        // Получаем X пересечения
        // ----------------------------------------------------

        int nodeCount = activeCount;

        for (int i = 0; i < nodeCount; i++)
            nodes[i] = (int)(active[i].x >> 16);

        // ----------------------------------------------------
        // Сортируем X
        // ----------------------------------------------------

        for (int i = 1; i < nodeCount; i++){
            int value = nodes[i];
            int j = i - 1;

            while (j >= 0 && nodes[j] > value){
                nodes[j + 1] = nodes[j];
                j--;
            }

            nodes[j + 1] = value;
        }

        // ----------------------------------------------------
        // Even-Odd fill
        // ----------------------------------------------------

        for (int i = 0; i + 1 < nodeCount; i += 2){
            int x0 = nodes[i];
            int x1 = nodes[i + 1];

            if (x0 > x1)
                std::swap(x0, x1);

            if (x0 < s.vpX0) x0 = s.vpX0;
            if (x1 > s.vpX1) x1 = s.vpX1;

            if (x0 <= x1)
                hLine(x0, y, x1, col);
        }

        // ----------------------------------------------------
        // Переходим на следующую строку
        // ----------------------------------------------------

        for (int i = 0; i < activeCount; i++)
            active[i].x += active[i].dx;
    }
}

void VGA_esp32::blur() {
    auto& s = _s;
    if (!s.inited) return;

    int width  = _s.width;
    int height = _s.height;

    if (s.is8bit){
        uint8_t* buf = s.bLine8[0];

        for (int y = 0; y < height - 1; y++) {
            uint8_t* line0 = buf + y * width;
            uint8_t* line1 = buf + (y + 1) * width;

            for (int x = 1; x < width - 1; x++) {
                uint8_t c0 = line0[x];
                uint8_t c1 = line1[x];
                uint8_t c2 = line1[x - 1];
                uint8_t c3 = line1[x + 1];

                int r = (R8(c0) + R8(c1) + ((R8(c2) + R8(c3)) >> 1)) / 3;
                int g = (G8(c0) + G8(c1) + ((G8(c2) + G8(c3)) >> 1)) / 3;
                int b = (B8(c0) + B8(c1) + ((B8(c2) + B8(c3)) >> 1)) / 3;

                line0[x] = (r << 5) | (g << 2) | b;
            }
        }
    } else {
        uint16_t* buf = s.bLine16[0];

        for (int y = 0; y < height - 1; y++) {
            uint16_t* line0 = buf + y * width;
            uint16_t* line1 = buf + (y + 1) * width;

            for (int x = 1; x < width - 1; x++) {
                uint16_t c0 = line0[x];
                uint16_t c1 = line1[x];
                uint16_t c2 = line1[x - 1];
                uint16_t c3 = line1[x + 1];

                int r = (R16(c0) + R16(c1) + ((R16(c2) + R16(c3)) >> 1)) / 3;
                int g = (G16(c0) + G16(c1) + ((G16(c2) + G16(c3)) >> 1)) / 3;
                int b = (B16(c0) + B16(c1) + ((B16(c2) + B16(c3)) >> 1)) / 3;

                line0[x] = (r << 11) | (g << 5) | b;
            }
        }
    }
}

// ==========================================
// SWAR RGB565
// ==========================================

struct WindRGB565 {

    using Pixel = uint16_t;

    static inline __attribute__((always_inline))
    uint32_t expand(uint16_t c) {
        return (uint32_t(c) & 0xF81F) |
               ((uint32_t(c) & 0x07E0) << 16);
    }

    static inline __attribute__((always_inline))
    uint16_t pack(uint32_t sum) {
        sum = (sum >> 3) & 0x07E0F81F;
        return uint16_t(sum | (sum >> 16));
    }

    static inline __attribute__((always_inline))
    uint16_t packDecay(uint32_t sum, uint32_t keep) {

        uint32_t r = (sum >> 11) & 0xFF;
        uint32_t g = (sum >> 21) & 0x1FF;
        uint32_t b = sum & 0xFF;

        r = (r * keep) >> 11;
        g = (g * keep) >> 11;
        b = (b * keep) >> 11;

        return (r << 11) | (g << 5) | b;
    }
};

// ==========================================
// SWAR RGB332
// ==========================================

struct WindRGB332 {

    using Pixel = uint8_t;

    static inline __attribute__((always_inline))
    uint32_t expand(uint8_t c) {
        return ((uint32_t(c) & 0xE0) << 15) |
               ((uint32_t(c) & 0x1C) << 8) |
                (uint32_t(c) & 0x03);
    }

    static inline __attribute__((always_inline))
    uint8_t pack(uint32_t sum) {
        return ((sum >> 18) & 0xE0) |
               ((sum >> 11) & 0x1C) |
               ((sum >> 3)  & 0x03);
    }

    static inline __attribute__((always_inline))
    uint8_t packDecay(uint32_t sum, uint32_t keep) {

        uint32_t r = sum >> 20;
        uint32_t g = (sum >> 10) & 0x3FF;
        uint32_t b = sum & 0x3FF;

        r = (r * keep) >> 11;
        g = (g * keep) >> 11;
        b = (b * keep) >> 11;

        return (r << 5) | (g << 2) | b;
    }
};

// ==========================================
// Обработка одного пикселя
// ==========================================

template<class RGB, bool UseDecay>
static inline __attribute__((always_inline))
void windPixel(
    typename RGB::Pixel*& dp,
    const typename RGB::Pixel*& sp,
    uint32_t& left,
    uint32_t& center,
    uint32_t keep
) {
    const uint32_t right = RGB::expand(*sp++);
    const uint32_t current = RGB::expand(*dp);

    const uint32_t sum =
        (current << 1) +
        (center << 2) +
        left + right;

    if (UseDecay) {
        *dp++ = RGB::packDecay(sum, keep);
    } else {
        *dp++ = RGB::pack(sum);
    }

    left = center;
    center = right;
}

// ==========================================
// Обработка строки
// ==========================================

template<class RGB, bool UseDecay>
static inline __attribute__((always_inline))
void windRow(
    typename RGB::Pixel* dst,
    const typename RGB::Pixel* src,
    int x0,
    int x1,
    int dx,
    uint32_t keep
) {
    using Pixel = typename RGB::Pixel;

    int begin = x0 + dx + 1;
    int end   = x1 + dx - 1;

    if (begin < x0) begin = x0;
    if (begin > x1) begin = x1;

    if (end < begin) end = begin;
    if (end > x1) end = x1;

    // Очистка левой границы
    if (begin > x0) {
        memset(
            dst + x0,
            0,
            (begin - x0) * sizeof(Pixel)
        );
    }

    // Очистка правой границы
    if (end < x1) {
        memset(
            dst + end,
            0,
            (x1 - end) * sizeof(Pixel)
        );
    }

    if (begin >= end)
        return;

    const Pixel* sp = src + begin - dx;
    Pixel* dp = dst + begin;

    uint32_t left   = RGB::expand(sp[-1]);
    uint32_t center = RGB::expand(sp[0]);

    ++sp;

    int count = end - begin;

    // ======================================
    // Основной цикл: 4 пикселя за итерацию
    // ======================================

    while (count >= 4) {

        windPixel<RGB, UseDecay>(
            dp, sp, left, center, keep
        );

        windPixel<RGB, UseDecay>(
            dp, sp, left, center, keep
        );

        windPixel<RGB, UseDecay>(
            dp, sp, left, center, keep
        );

        windPixel<RGB, UseDecay>(
            dp, sp, left, center, keep
        );

        count -= 4;
    }

    // Оставшиеся пиксели
    while (count > 0) {

        windPixel<RGB, UseDecay>(
            dp, sp, left, center, keep
        );

        --count;
    }
}

// ==========================================
// BLUR WIND V4
// ==========================================

void VGA_esp32::blurWind(
    int x,
    int y,
    int w,
    int h,
    int windX,
    int windY,
    uint8_t decay,
    uint8_t turbulence
) {
    auto& s = _s;

    if (!s.inited || w <= 0 || h <= 0)
        return;

    const int width  = s.width;
    const int height = s.height;

    // ======================================
    // Ограничение области
    // ======================================

    int x0 = x;
    int y0 = y;
    int x1 = (int)std::min<int64_t>(width, (int64_t)x + w);
    int y1 = (int)std::min<int64_t>(height, (int64_t)y + h);

    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;

    if (x1 > width)  x1 = width;
    if (y1 > height) y1 = height;

    if (x1 <= x0 || y1 <= y0) return;
    w = x1 - x0;
    h = y1 - y0;

    if (w < 3 || h < 2)
        return;

    // ======================================
    // Ограничение ветра
    // ======================================

    if (windX > w - 2) windX = w - 2;
    if (windX < 2 - w) windX = 2 - w;

    if (windY >= h)  windY = h - 1;
    if (windY <= -h) windY = 1 - h;

    if (windY == 0) windY = 1;

    const int yStart =
        windY > 0 ? y0 : y1 - 1;

    const int yEnd =
        windY > 0 ? y1 - windY
                  : y0 - windY - 1;

    const int yStep =
        windY > 0 ? 1 : -1;

    const uint32_t keep = 256 - decay;

    // ======================================
    // Турбулентность
    // ======================================

    static uint32_t rng = 123456789;

    const uint32_t turbRange =
        2 * turbulence + 1;

    // ======================================
    // Основной цикл строк
    // ======================================

    for (int py = yStart;
             py != yEnd;
             py += yStep) {

        int dx = windX;

        if (turbulence) {

            rng ^= rng << 13;
            rng ^= rng >> 17;
            rng ^= rng << 5;

            dx += int(rng % turbRange)
                  - turbulence;
        }

        // ==================================
        // RGB332
        // ==================================

        if (s.is8bit) {

            uint8_t* dst = s.bLine8[py];

            const uint8_t* src =
                s.bLine8[py + windY];

            if (decay == 0) {

                windRow<WindRGB332, false>(
                    dst, src,
                    x0, x1,
                    dx, keep
                );

            } else {

                windRow<WindRGB332, true>(
                    dst, src,
                    x0, x1,
                    dx, keep
                );
            }

        // ==================================
        // RGB565
        // ==================================

        } else {

            uint16_t* dst = s.bLine16[py];

            const uint16_t* src =
                s.bLine16[py + windY];

            if (decay == 0) {

                windRow<WindRGB565, false>(
                    dst, src,
                    x0, x1,
                    dx, keep
                );

            } else {

                windRow<WindRGB565, true>(
                    dst, src,
                    x0, x1,
                    dx, keep
                );
            }
        }
    }
}