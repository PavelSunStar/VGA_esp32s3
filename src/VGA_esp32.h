#pragma once

#include <Arduino.h>
#include "esp_lcd_panel_ops.h"

//#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_lcd_panel_io.h"

#include "structures.h"
#include "Matrix.h"
#include "Vector.h"

class VGA_esp32{
    public:
        VGA_esp32();
        ~VGA_esp32();    

        int ISRCore() const { return _isrCore; }

        //Screen 
        void* Buf()         { return _s.fb1;    }
        ColorDepth BPP()    { return _s.bpp;    }
        int Width()         { return _s.width;  }
        int Height()        { return _s.height; }
        int MaxX()          { return _s.maxX;   }
        int MaxY()          { return _s.maxY;   }
        int CX()            { return _s.cx;     }
        int CY()            { return _s.cy;     }
        int MaxCol()        { return (_s.bpp == ColorDepth::BPP_16 ? 65536 : 256); }

        uint32_t Frame()    { return _f.frame; }        
        bool Triger(uint8_t timer);
        bool Triger(uint8_t on, uint8_t off); 
        uint8_t Animation(uint8_t frames, uint8_t timer);
        float FPS()         { updateFPS(); return _f.fps; }


        static const char* getMemoryType(const void* ptr);
        void* allocateMemory(size_t size, bool psram, bool fallback);

        bool init(ScreenMode m = ScreenMode::Mode640x480, ColorDepth cd = ColorDepth::BPP_8, bool usePal = false, bool dBuff = false);        
        void swap();

        void printPerformance();
/*
        // Scroll
        void scrollY(int y);

        // Back ground
        bool loadBG(const uint8_t* buffer);
        bool initBG(uint16_t width, uint16_t height);
        void drawBG(int offsetx = 0, int offsety = 0, int height = -1);
*/

        // Palette
        void setPalette(uint8_t index, uint8_t r, uint8_t g, uint8_t b);
        void setPalette(uint8_t index, uint16_t color);
        uint16_t getPalette(uint8_t index);

        void paletteLoad(uint8_t first, uint16_t count, const uint16_t* data);
        void paletteRotate(uint8_t first, uint8_t last, int step = 1);
        void paletteGradient(uint8_t first, uint8_t last, uint16_t color1, uint16_t color2);

        void paletteSave();
        void paletteReset();
        void paletteFade(uint8_t brightness, uint8_t first = 0, uint8_t last = 255);        

        // Font
            bool loadFont(const uint8_t* data);
            bool loadFont(Font font);

        // ------------------------------------------------------------
        // Direct drawing at exact coordinates
        // ------------------------------------------------------------

        void putChar(int x, int y, char ch, uint16_t col);
        void putString(int x, int y, const char* str, uint16_t col);
        void putInt(int x, int y, int value, uint16_t col);
        void putUInt(int x, int y, unsigned int value, uint16_t col);
        void putLong(int x, int y, long value, uint16_t col);
        void putULong(int x, int y, unsigned long value, uint16_t col);
        void putPrintf(int x, int y, uint16_t col, const char* format, ...);

        // ------------------------------------------------------------
        // Cursor text
        // ------------------------------------------------------------

        void setCursor(int x, int y);
        void setTextColor(uint16_t col);
        void setTextSize(uint8_t size);
        void setTextSpacing(uint8_t pixels);
        void setTextShadow(int8_t dx, int8_t dy, uint16_t col);
        void setTextOutline(uint8_t radius, uint16_t col);
        void setTextDepth(uint8_t depth, uint16_t col);
        void setTextGradient(uint16_t top, uint16_t bottom);
        void setTextBold(uint8_t pixels = 1);
        void setTextItalic(int8_t pixels = 4);
        void setTextGlow(uint8_t radius, uint16_t col);
        void setTextBlink(uint8_t timer);
        void setTextAlign(uint8_t align); // 0 left, 1 center, 2 right
        void resetTextEffects();
        int textWidth(const char* str) const;
        int textHeight(const char* str) const;

        void print(const char* str);
        void print(char ch);
        void print(int value);
        void print(unsigned int value);
        void print(long value);
        void print(unsigned long value);

        void println();
        void println(const char* str);
        void println(char ch);
        void println(int value);
        void println(unsigned int value);
        void println(long value);
        void println(unsigned long value);
        void printf(const char* format, ...);   
        
        void putAffineChar(int dstX, int dstY, char ch, uint16_t col, float ang, int zoomX, int zoomY);
        void putAffineString(int dstX, int dstY, const char* str, uint16_t col, float ang, int zoomX, int zoomY);
        void putAffineInt(int dstX, int dstY, int value, uint16_t col, float ang, int zoomX, int zoomY);
        void putAffineUInt(int dstX, int dstY, unsigned int value, uint16_t col, float ang, int zoomX, int zoomY);
        void putAffineLong(int dstX, int dstY, long value, uint16_t col, float ang, int zoomX, int zoomY);
        void putAffineULong(int dstX, int dstY, unsigned long value, uint16_t col, float ang, int zoomX, int zoomY);
        void putAffinePrintf(int dstX, int dstY, uint16_t col, float ang, int zoomX, int zoomY, const char* format, ...);            

        void testRGB();
        void cls(uint16_t col = 0);

        // Pixel
        uint16_t getPixel(int x, int y);

        inline __attribute__((always_inline))
        void putPixel(int x, int y, uint16_t col){
            auto& s = _s;
            if (!s.inited) return;
        
            if ((uint32_t(x) - uint32_t(s.vpX0)) > s.vpDX) return;
            if ((uint32_t(y) - uint32_t(s.vpY0)) > s.vpDY) return;
        
            if (s.is8bit){
                s.bLine8[y][x] = (uint8_t)col;
            } else {
                s.bLine16[y][x] = col;
            }
        }

        // Lines
        void hLine(int x0, int y, int x1, uint16_t col);
        void hLineLen(int x, int y, int len, uint16_t col);
        void vLine(int x, int y0, int y1, uint16_t col);
        void vLineLen(int x, int y, int len, uint16_t col);
        void line(int x0, int y0, int x1, int y1, uint16_t col);
        void thickLine(int x0, int y0, int x1, int y1, int width, uint16_t col);

        // Rectangles
        void rect(int x0, int y0, int x1, int y1, uint16_t col);
        void fillRect(int x0, int y0, int x1, int y1, uint16_t col);
        void roundRect(int x0, int y0, int x1, int y1, int r, uint16_t col);
        void fillRoundRect(int x0, int y0, int x1, int y1, int r, uint16_t col);

        // Triangles
        void triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t col);
        void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t col);

        // Circles / Ellipses
        void circle(int xc, int yc, int r, uint16_t col);
        void fillCircle(int xc, int yc, int r, uint16_t col);
        void ellipse(int xc, int yc, int rx, int ry, uint16_t col);
        void fillEllipse(int xc, int yc, int rx, int ry, uint16_t col);

        // Arcs / Pies
        void arc(int xc, int yc, int r, int startAngle, int endAngle, uint16_t col);
        void pie(int xc, int yc, int r, int startAngle, int endAngle, uint16_t col);
        void fillPie(int xc, int yc, int r, int startAngle, int endAngle, uint16_t col);

        // Polygons
        void polygon(int xc, int yc, int r, int sides, int angle, uint16_t col);
        void fillPolygon(int xc, int yc, int r, int sides, int angle, uint16_t col);
        void star(int x, int y, int radius, int sides, int rotation, uint16_t col);   
        void fillStar(int x, int y, int radius, int sides, int rotation, uint16_t col);
        
        // Flood Fill
        void floodFill(int x, int y, uint16_t col);
void blurWind(
    int x,
    int y,
    int w,
    int h,
    int windX,
    int windY = 1,
    uint8_t decay = 8,
    uint8_t turbulence = 0
);
        void blur();

    private:
        volatile int _isrCore = -1;
        
        friend class Sprite;

        uint16_t _paletteSaved[256];
        bool _paletteSavedReady = false;

        void updateFPS();
        void destroy();
        bool setMode(ScreenMode m);
        void setScreenDimentions();
        bool getMemory();
        void setBufferAddr();     
        
        int optimal_bounce_buffer_px();
        bool setRGBPanel();
        void regCallBack();
        bool regSemaphore();
        bool initPanel();
        void loadPalDef();

        bool destroyFont();
        void drawChar(int x, int y, char ch, uint16_t col);
        void drawTextPass(int x, int y, const char* str, uint16_t col, int dx, int dy);
        void drawRasterPass(int x, int y, const char* str, uint16_t col, int dx, int dy, int radius, bool face);
        void drawTextEffects(int x, int y, const char* str, uint16_t col);
        void putCharScaled(int x, int y, char ch, uint16_t col);
        void drawAffineChar(float dstX, float dstY, char ch, uint16_t col, float rad, float zoomX, float zoomY);

        static bool IRAM_ATTR on_vsync(esp_lcd_panel_handle_t panel, const esp_lcd_rgb_panel_event_data_t *edata, void *user_ctx);
        static bool IRAM_ATTR on_bounce_empty(esp_lcd_panel_handle_t panel, void *bounce_buf, int pos_px, int len_bytes, void *user_ctx);
        static bool IRAM_ATTR on_bounce_empty_pal(esp_lcd_panel_handle_t panel, void *bounce_buf, int pos_px, int len_bytes, void *user_ctx);

        Pins        _p  = defPins_S3;
        Mode        _m  = MODE640x480_60Hz;
        ScreenMode  _sm = Mode640x480;
        Screen      _s  = {};
        Panel       _sp = {};
        FPS_Struct  _f  = {};
        BackGround  _bg = {};

        Font_Struct _fnt = {};
        struct TextEffects {
            uint8_t spacing = 0, outline = 0, depth = 0;
            int8_t shadowX = 0, shadowY = 0;
            uint16_t shadowColor = 0, outlineColor = 0, depthColor = 0;
            bool gradient = false, blink = false;
            uint8_t bold = 0, glow = 0, timer = 0, align = 0;
            int8_t italic = 0;
            uint16_t top = 0, bottom = 0, glowColor = 0;
        } _textFX;

        esp_err_t                   err;
        esp_lcd_rgb_panel_config_t  panel_config = {};
        esp_lcd_panel_handle_t      panel_handle = nullptr; 
        
        bool                _semInited      = false;
        SemaphoreHandle_t   _sem_vsync_end  = nullptr;
        SemaphoreHandle_t   _sem_gui_ready  = nullptr; 
        
        Affine2D _mat;
        RectBounds _rectMat;  
        Affine2DInv _invMat;      
};
