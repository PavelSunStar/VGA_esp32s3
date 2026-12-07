#include "../VGA_esp32.h"
#include "../Matrix.h"
#include <stdarg.h>
#include <stdio.h>
#include <algorithm> 

#include "../fonts/font_def.h"
#include "../fonts/font_arcade.h"
#include "../fonts/font_arcade_8x10.h"
#include "../fonts/font_digital_16x24.h"
#include "../fonts/font_lcd_italic_16x24.h"
#include "../fonts/font_vfd_16x24.h"
#include "../fonts/font_digital_8x16.h"
#include "../fonts/font_lcd_italic_8x16.h"
#include "../fonts/font_vfd_8x16.h"
#include "../fonts/font_lcd_italic_12x16.h"

bool VGA_esp32::destroyFont(){
    auto& f = _fnt;
    if (f.buf)
    free(f.buf);
    f.buf = nullptr;
    f.created = false;
    return false;
}

bool VGA_esp32::loadFont(Font font){
    switch (font){
        case Font::Default8x8:    return loadFont(FONT_8x8_Def);
        case Font::Arcade8x8:     return loadFont(FONT_8x8_Arcade);
        case Font::Arcade8x10:    return loadFont(FONT_8x10_Arcade);
        case Font::Digital16x24:  return loadFont(FONT_16x24_Digital);
        case Font::LCDItalic16x24:return loadFont(FONT_16x24_LCDItalic);
        case Font::VFD16x24:      return loadFont(FONT_16x24_VFD);
        case Font::Digital8x16:   return loadFont(FONT_8x16_Digital);
        case Font::LCDItalic8x16: return loadFont(FONT_8x16_LCDItalic);
        case Font::VFD8x16:       return loadFont(FONT_8x16_VFD);
        case Font::LCDItalic12x16: return loadFont(FONT_12x16_LCDItalic);
    }
    return false;
}

bool VGA_esp32::loadFont(const uint8_t* data){
    destroyFont();
    if (!data)
    return false;
    auto& f = _fnt;
    f.width  = *data++;
    f.height = *data++;
    if (f.width <= 1 || f.height <= 1)
    return destroyFont();
    f.maxX = f.width  - 1;
    f.maxY = f.height - 1;
    f.cx = f.width  >> 1;
    f.cy = f.height >> 1;
    const size_t bytesPerRow =
    (f.width + 7u) >> 3;
    const size_t bytesPerChar =
    bytesPerRow * f.height;
    f.size =
    bytesPerChar * 256u;
    if (!(f.buf = allocateMemory(f.size, true, true)))
    return destroyFont();
    memcpy( f.buf, data, f.size );
    f.created = true;
    return true;
}
void VGA_esp32::putChar( int x, int y, char ch, uint16_t col ){
    auto& s = _s;
    auto& f = _fnt;
    if (!s.inited || !f.created || !f.buf)
    return;
    int xx = x + f.maxX;
    int yy = y + f.maxY;
    if ( x  > s.vpX1 || y  > s.vpY1 || xx < s.vpX0 || yy < s.vpY0 ){
        return;
    }
    const int bytesPerRow =
    (f.width + 7) >> 3;
    const int bytesPerChar =
    bytesPerRow * f.height;
    const uint8_t* c =
    (const uint8_t*)f.buf +
    (uint8_t)ch * bytesPerChar;
    if ( f.width <= 8 && x  >= s.vpX0 && y  >= s.vpY0 && xx <= s.vpX1 && yy <= s.vpY1 ){
        int lines = f.height;
        if (s.usePal || s.bpp == BPP_8){
            uint8_t color =
            (uint8_t)col;
            uint8_t* scr =
            &s.bLine8[y][x];
            const int skip =
            s.width - f.width;
            while (lines--){
                uint8_t bits =
                *c++;
                int px =
                f.width;
                while (px--){
                    if (bits & 0x80)
                    *scr = color;
                    bits <<= 1;
                    scr++;
                }
                scr += skip;
            }
        } else {
            uint16_t* scr =
            &s.bLine16[y][x];
            const int skip =
            s.width - f.width;
            while (lines--){
                uint8_t bits =
                *c++;
                int px =
                f.width;
                while (px--){
                    if (bits & 0x80)
                    *scr = col;
                    bits <<= 1;
                    scr++;
                }
                scr += skip;
            }
        }
        return;
    }
    if ( x  >= s.vpX0 && y  >= s.vpY0 && xx <= s.vpX1 && yy <= s.vpY1 ){
        if (s.usePal || s.bpp == BPP_8){
            uint8_t color =
            (uint8_t)col;
            for ( int py = 0; py < f.height; py++ ){
                uint8_t* scr =
                &s.bLine8[y + py][x];
                const uint8_t* row =
                c + py * bytesPerRow;
                int px = 0;
                for ( int b = 0; b < bytesPerRow; b++ ){
                    uint8_t bits =
                    row[b];
                    int count =
                    std::min( 8, f.width - px );
                    while (count--){
                        if (bits & 0x80)
                        *scr = color;
                        bits <<= 1;
                        scr++;
                        px++;
                    }
                }
            }
        } else {
            for ( int py = 0; py < f.height; py++ ){
                uint16_t* scr =
                &s.bLine16[y + py][x];
                const uint8_t* row =
                c + py * bytesPerRow;
                int px = 0;
                for ( int b = 0; b < bytesPerRow; b++ ){
                    uint8_t bits =
                    row[b];
                    int count =
                    std::min( 8, f.width - px );
                    while (count--){
                        if (bits & 0x80)
                        *scr = col;
                        bits <<= 1;
                        scr++;
                        px++;
                    }
                }
            }
        }
        return;
    }
    int sxl =
    (x < s.vpX0 ? s.vpX0 - x : 0);
    int sxr =
    (xx > s.vpX1 ? xx - s.vpX1 : 0);
    int syu =
    (y < s.vpY0 ? s.vpY0 - y : 0);
    int syd =
    (yy > s.vpY1 ? yy - s.vpY1 : 0);
    int copyX =
    f.width - sxl - sxr;
    int copyY =
    f.height - syu - syd;
    if (copyX <= 0 || copyY <= 0)
    return;
    int sox =
    x + sxl;
    int soy =
    y + syu;
    if (s.usePal || s.bpp == BPP_8){
        uint8_t color =
        (uint8_t)col;
        for ( int py = 0; py < copyY; py++ ){
            uint8_t* scr =
            &s.bLine8[soy + py][sox];
            const uint8_t* row =
            c +
            (syu + py) *
            bytesPerRow;
            for ( int px = 0; px < copyX; px++ ){
                int fx =
                sxl + px;
                if ( row[fx >> 3] & (0x80 >> (fx & 7)) ){
                    scr[px] = color;
                }
            }
        }
    } else {
        for ( int py = 0; py < copyY; py++ ){
            uint16_t* scr =
            &s.bLine16[soy + py][sox];
            const uint8_t* row =
            c +
            (syu + py) *
            bytesPerRow;
            for ( int px = 0; px < copyX; px++ ){
                int fx =
                sxl + px;
                if ( row[fx >> 3] & (0x80 >> (fx & 7)) ){
                    scr[px] = col;
                }
            }
        }
    }
}
void VGA_esp32::putCharScaled( int x, int y, char ch, uint16_t col ){
    auto& s = _s;
    auto& f = _fnt;
    if (!s.inited || !f.created || !f.buf)
    return;
    const int scale =
    f.textSize;
    if (scale <= 1){
        putChar( x, y, ch, col );
        return;
    }
    const int charW =
    f.width * scale;
    const int charH =
    f.height * scale;
    const int xx =
    x + charW - 1;
    const int yy =
    y + charH - 1;
    if ( x  > s.vpX1 || y  > s.vpY1 || xx < s.vpX0 || yy < s.vpY0 ){
        return;
    }
    const int bytesPerRow =
    (f.width + 7) >> 3;
    const int bytesPerChar =
    bytesPerRow * f.height;
    const uint8_t* c =
    (const uint8_t*)f.buf +
    (uint8_t)ch * bytesPerChar;
    if (s.usePal || s.bpp == BPP_8){
        const uint8_t color =
        (uint8_t)col;
        for ( int fy = 0; fy < f.height; fy++ ){
            const uint8_t* row =
            c + fy * bytesPerRow;
            const int sy =
            y + fy * scale;
            for ( int fx = 0; fx < f.width; fx++ ){
                if (!( row[fx >> 3] & (0x80 >> (fx & 7)) )){
                    continue;
                }
                const int sx =
                x + fx * scale;
                for ( int dyOffset = 0; dyOffset < scale; dyOffset++ ){
                    const int dy =
                    sy + dyOffset;
                    if ( dy < s.vpY0 || dy > s.vpY1 ){
                        continue;
                    }
                    uint8_t* dst =
                    s.bLine8[dy];
                    for ( int dxOffset = 0; dxOffset < scale; dxOffset++ ){
                        const int dx =
                        sx + dxOffset;
                        if ( dx >= s.vpX0 && dx <= s.vpX1 ){
                            dst[dx] = color;
                        }
                    }
                }
            }
        }
    } else {
        for ( int fy = 0; fy < f.height; fy++ ){
            const uint8_t* row =
            c + fy * bytesPerRow;
            const int sy =
            y + fy * scale;
            for ( int fx = 0; fx < f.width; fx++ ){
                if (!( row[fx >> 3] & (0x80 >> (fx & 7)) )){
                    continue;
                }
                const int sx =
                x + fx * scale;
                for ( int dyOffset = 0; dyOffset < scale; dyOffset++ ){
                    const int dy =
                    sy + dyOffset;
                    if ( dy < s.vpY0 || dy > s.vpY1 ){
                        continue;
                    }
                    uint16_t* dst =
                    s.bLine16[dy];
                    for ( int dxOffset = 0; dxOffset < scale; dxOffset++ ){
                        const int dx =
                        sx + dxOffset;
                        if ( dx >= s.vpX0 && dx <= s.vpX1 ){
                            dst[dx] = col;
                        }
                    }
                }
            }
        }
    }
}
void VGA_esp32::drawChar( int x, int y, char ch, uint16_t col ){
    if (_fnt.textSize <= 1){
        putChar( x, y, ch, col );
    } else {
        putCharScaled( x, y, ch, col );
    }
}
void VGA_esp32::drawTextPass( int x, int y, const char* str, uint16_t col, int dx, int dy ){
    if (!str || !_fnt.created)
    return;
    auto& f = _fnt;
    auto& s = _s;
    const int charW =
    f.width * f.textSize;
    const int charH =
    f.height * f.textSize;
    int px = x;
    int py = y;
    while (*str){
        char ch =
        *str++;
        if (ch == '\n'){
            px = x;
            py += charH;
            if (py > s.vpY1)
            break;
            continue;
        }
        if (ch == '\r')
        continue;
        drawChar( px + dx, py + dy, ch, col );
        px += charW + _textFX.spacing;
        if ( px + charW - 1 > s.vpX1 ){
            px = x;
            py += charH;
            if (py > s.vpY1)
            break;
        }
    }
}
// Interpolate native RGB components (no framebuffer reads).
static uint16_t mixFontColor(uint16_t a, uint16_t b, int n, int d, bool eight){
    if (d <= 0) return a;
    int rs = eight ? 5 : 11, gs = eight ? 2 : 5;
    int rm = eight ? 7 : 31, gm = eight ? 7 : 63, bm = eight ? 3 : 31;
    int r = (((a >> rs)&rm)*(d-n) + ((b >> rs)&rm)*n + d/2)/d;
    int g = (((a >> gs)&gm)*(d-n) + ((b >> gs)&gm)*n + d/2)/d;
    int bl = ((a&bm)*(d-n) + (b&bm)*n + d/2)/d;
    return (r<<rs)|(g<<gs)|bl;
}

void VGA_esp32::drawRasterPass(int x, int y, const char* str, uint16_t col,
                               int dx, int dy, int radius, bool face){
    auto& f = _fnt; auto& s = _s; const auto& e = _textFX;
    if (!str || !s.inited || !f.created || !f.buf) return;
    const int z = f.textSize, w = f.width*z, h = f.height*z;
    if (!z || !w || !h) return;
    const int stride = (f.width+7)>>3;
    const bool eight = s.usePal || s.bpp == BPP_8;
    int px=x, py=y;
    while (*str){
        uint8_t ch = (uint8_t)*str++;
        if (ch=='\r') continue;
        if (ch=='\n'){ px=x; py+=h; continue; }
        if (px != x && px+w-1>s.vpX1){ px=x; py+=h; }
        if (py+dy-radius>s.vpY1) break;
        const uint8_t* glyph = (const uint8_t*)f.buf + ch*stride*f.height;
        for (int row=0; row<h; ++row){
            int yy=py+dy+row;
            if (yy+radius<s.vpY0 || yy-radius>s.vpY1) continue;
            const uint8_t* bits=glyph+(row/z)*stride;
            int shift=e.italic*(h-1-row)/std::max(1,h-1);
            uint16_t c=face && e.gradient && !s.usePal ? mixFontColor(e.top,e.bottom,row,h-1,eight) : col;
            for (int k=0;k<f.width;){
                if (!(bits[k>>3] & (0x80>>(k&7)))){ ++k; continue; }
                int start=k++;
                while(k<f.width && (bits[k>>3] & (0x80>>(k&7)))) ++k;
                int left=px+dx+shift+start*z, right=px+dx+shift+k*z-1+e.bold;
                for(int v=-radius;v<=radius;++v){
                    int spread=radius-abs(v)/2;
                    int ry=yy+v;
                    if(ry<s.vpY0 || ry>s.vpY1) continue;
                    int l=std::max(left-spread,(int)s.vpX0), r=std::min(right+spread,(int)s.vpX1);
                    if(l>r) continue;
                    if(eight) memset(&s.bLine8[ry][l],(uint8_t)c,r-l+1);
                    else std::fill_n(&s.bLine16[ry][l],r-l+1,c);
                }
            }
        }
        px+=w+e.spacing;
    }
}

void VGA_esp32::drawTextEffects(int x, int y, const char* str, uint16_t col){
    const auto& e = _textFX;
    if (e.shadowX || e.shadowY) drawRasterPass(x,y,str,e.shadowColor,e.shadowX,e.shadowY,0,false);
    for(int d=e.depth;d>0;--d) drawRasterPass(x,y,str,e.depthColor,d,d,0,false);
    for(int r=e.glow;r>0;--r){
        uint16_t c=_s.usePal ? e.glowColor : mixFontColor(e.glowColor,0,r-1,std::max(1,(int)e.glow),_s.bpp==BPP_8);
        drawRasterPass(x,y,str,c,0,0,r,false);
    }
    if(e.outline) drawRasterPass(x,y,str,e.outlineColor,0,0,e.outline,false);
    drawRasterPass(x,y,str,col,0,0,0,true);
}

void VGA_esp32::putString(int x, int y, const char* str, uint16_t col){
    if (_textFX.blink && !Triger(_textFX.timer)) return;
    if (_textFX.align == 1) x -= textWidth(str)/2;
    else if (_textFX.align == 2) x -= textWidth(str);
    if (!_textFX.shadowX && !_textFX.shadowY && !_textFX.depth && !_textFX.outline && !_textFX.gradient && !_textFX.bold && !_textFX.italic && !_textFX.glow){
        if (_textFX.spacing){ drawTextPass(x, y, str, col, 0, 0); return; }

    if (!str || !_fnt.created)
    return;
    auto& f = _fnt;
    auto& s = _s;
    const int charW =
    f.width * f.textSize;
    const int charH =
    f.height * f.textSize;
    int px = x;
    int py = y;
    while (*str){
        char ch =
        *str++;
        if (ch == '\n'){
            px = x;
            py += charH;
            if (py > s.vpY1)
            break;
            continue;
        }
        if (ch == '\r')
        continue;
        drawChar( px, py, ch, col );
        px += charW;
        if ( px + charW - 1 > s.vpX1 ){
            px = x;
            py += charH;
            if (py > s.vpY1)
            break;
        }
    }
    } else drawTextEffects(x, y, str, col);
}

void VGA_esp32::setTextSpacing(uint8_t pixels){ _textFX.spacing = pixels; }
void VGA_esp32::setTextShadow(int8_t dx, int8_t dy, uint16_t col){
    _textFX.shadowX = dx; _textFX.shadowY = dy; _textFX.shadowColor = col;
}
void VGA_esp32::setTextOutline(uint8_t radius, uint16_t col){
    _textFX.outline = radius > 4 ? 4 : radius; _textFX.outlineColor = col;
}
void VGA_esp32::setTextDepth(uint8_t depth, uint16_t col){
    _textFX.depth = depth > 16 ? 16 : depth; _textFX.depthColor = col;
}
void VGA_esp32::setTextGradient(uint16_t top,uint16_t bottom){ _textFX.gradient=true; _textFX.top=top; _textFX.bottom=bottom; }
void VGA_esp32::setTextBold(uint8_t pixels){ _textFX.bold=std::min(8,(int)pixels); }
void VGA_esp32::setTextItalic(int8_t pixels){ _textFX.italic=std::max(-32,std::min(32,(int)pixels)); }
void VGA_esp32::setTextGlow(uint8_t radius,uint16_t col){ _textFX.glow=std::min(4,(int)radius); _textFX.glowColor=col; }
void VGA_esp32::setTextBlink(uint8_t timer){ _textFX.blink=true; _textFX.timer=std::min(31,(int)timer); }
void VGA_esp32::setTextAlign(uint8_t align){ _textFX.align=align<=2?align:0; }
void VGA_esp32::resetTextEffects(){ _textFX = TextEffects{}; }
int VGA_esp32::textWidth(const char* str) const {
    if (!str || !_fnt.created) return 0;
    int n = 0, best = 0;
    const int w = _fnt.width * _fnt.textSize;
    for (; *str; str++){
        if (*str == '\n'){ best = std::max(best, n); n = 0; }
        else if (*str != '\r') n += w + (n ? _textFX.spacing : 0);
    }
    return std::max(best, n);
}
int VGA_esp32::textHeight(const char* str) const {
    if (!str || !*str || !_fnt.created) return 0;
    int lines = 1;
    for (; *str; str++) if (*str == '\n') lines++;
    return lines * _fnt.height * _fnt.textSize;
}

void VGA_esp32::putInt( int x, int y, int value, uint16_t col ){
    char buf[16];
    snprintf( buf, sizeof(buf), "%d", value );
    putString( x, y, buf, col );
}
void VGA_esp32::putUInt( int x, int y, unsigned int value, uint16_t col ){
    char buf[16];
    snprintf( buf, sizeof(buf), "%u", value );
    putString( x, y, buf, col );
}
void VGA_esp32::putLong( int x, int y, long value, uint16_t col ){
    char buf[24];
    snprintf( buf, sizeof(buf), "%ld", value );
    putString( x, y, buf, col );
}
void VGA_esp32::putULong( int x, int y, unsigned long value, uint16_t col ){
    char buf[24];
    snprintf( buf, sizeof(buf), "%lu", value );
    putString( x, y, buf, col );
}
void VGA_esp32::putPrintf( int x, int y, uint16_t col, const char* format, ... ){
    if (!format)
    return;
    char buf[256];
    va_list args;
    va_start( args, format );
    vsnprintf( buf, sizeof(buf), format, args );
    va_end(args);
    putString( x, y, buf, col );
}
void VGA_esp32::setCursor( int x, int y ){
    auto& f = _fnt;
    f.cursorX = x;
    f.cursorY = y;
    f.cursorStartX = x;
}
void VGA_esp32::setTextColor( uint16_t col ){
    _fnt.textColor = col;
}
void VGA_esp32::setTextSize( uint8_t size ){
    if (size < 1)
    size = 1;
    if (size > 8)
    size = 8;
    _fnt.textSize = size;
}
void VGA_esp32::print(char ch){
    auto& f = _fnt;
    auto& s = _s;
    if (!f.created)
    return;
    const int charW =
    f.width * f.textSize;
    const int charH =
    f.height * f.textSize;
    if (ch == '\n'){
        f.cursorX =
        f.cursorStartX;
        f.cursorY +=
        charH;
        return;
    }
    if (ch == '\r')
    return;
    if (_textFX.shadowX || _textFX.shadowY || _textFX.depth || _textFX.outline){
        const char str[] = {ch, 0};
        drawTextEffects(f.cursorX, f.cursorY, str, f.textColor);
    } else drawChar( f.cursorX, f.cursorY, ch, f.textColor );
    f.cursorX +=
    charW + _textFX.spacing;
    if ( f.cursorX + charW - 1 > s.vpX1 ){
        f.cursorX =
        f.cursorStartX;
        f.cursorY +=
        charH;
    }
}
void VGA_esp32::print( const char* str ){
    if (!str)
    return;
    while (*str)
    print(*str++);
}
void VGA_esp32::print( int value ){
    char buf[16];
    snprintf( buf, sizeof(buf), "%d", value );
    print(buf);
}
void VGA_esp32::print( unsigned int value ){
    char buf[16];
    snprintf( buf, sizeof(buf), "%u", value );
    print(buf);
}
void VGA_esp32::print( long value ){
    char buf[24];
    snprintf( buf, sizeof(buf), "%ld", value );
    print(buf);
}
void VGA_esp32::print( unsigned long value ){
    char buf[24];
    snprintf( buf, sizeof(buf), "%lu", value );
    print(buf);
}
void VGA_esp32::printf( const char* format, ... ){
    if (!format)
    return;
    char buf[256];
    va_list args;
    va_start( args, format );
    vsnprintf( buf, sizeof(buf), format, args );
    va_end(args);
    print(buf);
}
void VGA_esp32::println(){
    print('\n');
}
void VGA_esp32::println( const char* str ){
    print(str);
    print('\n');
}
void VGA_esp32::println( char ch ){
    print(ch);
    print('\n');
}
void VGA_esp32::println( int value ){
    print(value);
    print('\n');
}
void VGA_esp32::println( unsigned int value ){
    print(value);
    print('\n');
}
void VGA_esp32::println( long value ){
    print(value);
    print('\n');
}
void VGA_esp32::println( unsigned long value ){
    print(value);
    print('\n');
}
void VGA_esp32::drawAffineChar( float dstX, float dstY, char ch, uint16_t col, float rad, float zoomX, float zoomY ){
    auto& s = _s;
    auto& f = _fnt;
    if ( !s.inited || !f.created || !f.buf ){
        return;
    }
    const int fontW =
    f.width;
    const int fontH =
    f.height;
    const int bytesPerRow =
    (fontW + 7) >> 3;
    const int bytesPerChar =
    bytesPerRow * fontH;
    const uint8_t* glyph =
    (const uint8_t*)f.buf +
    (uint8_t)ch * bytesPerChar;
    Affine2D m = Matrix::make( dstX, dstY, (float)f.cx, (float)f.cy, rad, zoomX, zoomY );
    RectBounds rb = Matrix::bounds( m, (float)fontW, (float)fontH );
    int x0 =
    (int)floorf(rb.sx);
    int y0 =
    (int)floorf(rb.sy);
    int x1 =
    (int)ceilf(rb.ex);
    int y1 =
    (int)ceilf(rb.ey);
    if (x0 < s.vpX0)
    x0 = s.vpX0;
    if (y0 < s.vpY0)
    y0 = s.vpY0;
    if (x1 > s.vpX1 + 1)
    x1 = s.vpX1 + 1;
    if (y1 > s.vpY1 + 1)
    y1 = s.vpY1 + 1;
    if ( x0 >= x1 || y0 >= y1 ){
        return;
    }
    Affine2DInv inv;
    if (!Matrix::invert(inv, m))
    return;
    int32_t rowU = inv.a * x0 + inv.b * y0 + inv.c + (inv.a + inv.b) / 2;
    int32_t rowV = inv.d * x0 + inv.e * y0 + inv.f + (inv.d + inv.e) / 2;
    if ( s.usePal || s.bpp == BPP_8 ){
        const uint8_t color =
        (uint8_t)col;
        for ( int y = y0; y < y1; y++ ){
            uint8_t* dst =
            &s.bLine8[y][x0];
            int32_t u =
            rowU;
            int32_t v =
            rowV;
            for ( int x = x0; x < x1; x++ ){
                const int sx =
                u >> FP_SHIFT;
                const int sy =
                v >> FP_SHIFT;
                if ( (unsigned)sx < (unsigned)fontW && (unsigned)sy < (unsigned)fontH ){
                    const uint8_t* srcRow =
                    glyph +
                    sy * bytesPerRow;
                    if ( srcRow[sx >> 3] & (0x80 >> (sx & 7)) ){
                        *dst = color;
                    }
                }
                dst++;
                u += inv.a;
                v += inv.d;
            }
            rowU += inv.b;
            rowV += inv.e;
        }
    } else {
        for ( int y = y0; y < y1; y++ ){
            uint16_t* dst =
            &s.bLine16[y][x0];
            int32_t u =
            rowU;
            int32_t v =
            rowV;
            for ( int x = x0; x < x1; x++ ){
                const int sx =
                u >> FP_SHIFT;
                const int sy =
                v >> FP_SHIFT;
                if ( (unsigned)sx < (unsigned)fontW && (unsigned)sy < (unsigned)fontH ){
                    const uint8_t* srcRow =
                    glyph +
                    sy * bytesPerRow;
                    if ( srcRow[sx >> 3] & (0x80 >> (sx & 7)) ){
                        *dst = col;
                    }
                }
                dst++;
                u += inv.a;
                v += inv.d;
            }
            rowU += inv.b;
            rowV += inv.e;
        }
    }
}
void VGA_esp32::putAffineChar( int dstX, int dstY, char ch, uint16_t col, float ang, int zoomX, int zoomY ){
    auto& s = _s;
    auto& f = _fnt;
    if ( !s.inited || !f.created || !f.buf ){
        return;
    }
    if ( zoomX == 0 || zoomY == 0 ){
        return;
    }
    const float rad =
    angle(ang);
    const float zx =
    zoomX * 0.01f;
    const float zy =
    zoomY * 0.01f;
    drawAffineChar( (float)dstX, (float)dstY, ch, col, rad, zx, zy );
}
void VGA_esp32::putAffineString( int dstX, int dstY, const char* str, uint16_t col, float ang, int zoomX, int zoomY ){
    auto& s = _s;
    auto& f = _fnt;
    if ( !s.inited || !f.created || !f.buf || !str ){
        return;
    }
    if ( zoomX == 0 || zoomY == 0 ){
        return;
    }
    const float rad =
    angle(ang);
    const float zx =
    zoomX * 0.01f;
    const float zy =
    zoomY * 0.01f;
    const float cs =
    cosf(rad);
    const float sn =
    sinf(rad);
    const float advanceX =
    (float)f.width *
    zx *
    cs;
    const float advanceY =
    (float)f.width *
    zx *
    sn;
    const float lineX =
    -(float)f.height *
    zy *
    sn;
    const float lineY =
    (float)f.height *
    zy *
    cs;
    float baseX =
    (float)dstX;
    float baseY =
    (float)dstY;
    float penX =
    baseX;
    float penY =
    baseY;
    while (*str){
        const char ch =
        *str++;
        if (ch == '\n'){
            baseX += lineX;
            baseY += lineY;
            penX = baseX;
            penY = baseY;
            continue;
        }
        if (ch == '\r')
        continue;
        drawAffineChar( penX, penY, ch, col, rad, zx, zy );
        penX += advanceX;
        penY += advanceY;
    }
}
void VGA_esp32::putAffineInt( int dstX, int dstY, int value, uint16_t col, float ang, int zoomX, int zoomY ){
    char buf[16];
    snprintf( buf, sizeof(buf), "%d", value );
    putAffineString( dstX, dstY, buf, col, ang, zoomX, zoomY );
}
void VGA_esp32::putAffineUInt( int dstX, int dstY, unsigned int value, uint16_t col, float ang, int zoomX, int zoomY ){
    char buf[16];
    snprintf( buf, sizeof(buf), "%u", value );
    putAffineString( dstX, dstY, buf, col, ang, zoomX, zoomY );
}
void VGA_esp32::putAffineLong( int dstX, int dstY, long value, uint16_t col, float ang, int zoomX, int zoomY ){
    char buf[24];
    snprintf( buf, sizeof(buf), "%ld", value );
    putAffineString( dstX, dstY, buf, col, ang, zoomX, zoomY );
}
void VGA_esp32::putAffineULong( int dstX, int dstY, unsigned long value, uint16_t col, float ang, int zoomX, int zoomY ){
    char buf[24];
    snprintf( buf, sizeof(buf), "%lu", value );
    putAffineString( dstX, dstY, buf, col, ang, zoomX, zoomY );
}
void VGA_esp32::putAffinePrintf( int dstX, int dstY, uint16_t col, float ang, int zoomX, int zoomY, const char* format, ... ){
    if (!format)
    return;
    char buf[256];
    va_list args;
    va_start( args, format );
    vsnprintf( buf, sizeof(buf), format, args );
    va_end(args);
    putAffineString( dstX, dstY, buf, col, ang, zoomX, zoomY );
}
