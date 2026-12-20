#pragma once

#include "VGA_esp32.h"
#include <initializer_list>
#include "Matrix.h"

enum SpriteType : uint8_t{
    SPRITE_EMPTY  = 0,
    SPRITE_OPAQUE = 1,
    SPRITE_MASKED = 2
};

class Sprite{
    public:
        Sprite(VGA_esp32 &vga);
        ~Sprite();

        inline uint16_t Count(){ return _images; }
        inline uint8_t Format(){
            if (IsIndexed() && _vga._s.inited) {
                if (_vga._s.bpp == ColorDepth::BPP_8) return 8;
                if (_vga._s.bpp == ColorDepth::BPP_16) return 16;
            }
            return _format;
        }
        int Width(uint8_t index = 0){ return (_created && index < _images) ? _img[index].width : 0; }
        int Height(uint8_t index = 0){ return (_created && index < _images) ? _img[index].height : 0; }

        bool create(int width, int height, uint8_t images = 1);
        void getImage(int x, int y, uint8_t index = 0);
        bool loadSprites(const uint8_t* data, size_t dataSize,
                         std::initializer_list<uint8_t> indices = {});

        // For arrays, determine the input size at compile time.
        template <size_t N>
        bool loadSprites(const uint8_t (&data)[N],
                         std::initializer_list<uint8_t> indices = {}) {
            return loadSprites(data, N, indices);
        }

        // Indexed8 .h from VGA Studio: separate RGB565 palette and transparency index.
        // Indexed8 .bin (embedded palette) is accepted by loadSprites(data, size).
        bool loadIndexedSprites(const uint8_t* data, size_t dataSize,
                                const uint16_t* palette, int16_t transparentIndex = -1,
                                std::initializer_list<uint8_t> indices = {});
        template <size_t N>
        bool loadIndexedSprites(const uint8_t (&data)[N], const uint16_t (&palette)[256],
                                int16_t transparentIndex = -1,
                                std::initializer_list<uint8_t> indices = {}) {
            return loadIndexedSprites(data, N, palette, transparentIndex, indices);
        }

        bool IsIndexed() const { return _palette != nullptr; }
        bool IsScreenPaletteMode() const;
        // Explicitly copy this sprite palette to the GLOBAL VGA palette.
        // In usePal mode drawing writes raw indices; other on-screen pixels
        // sharing those indices will also change color when the palette changes.
        bool applyPaletteToScreen();
        // Format() remains the framebuffer color depth (8 or 16), not the source tag.
        int16_t TransparentIndex() const { return IsIndexed() ? _transparentIndex : -1; }
        bool setPalette(const uint16_t* palette, size_t count = 256);
        bool setPaletteColor(uint8_t index, uint16_t rgb565);
        uint16_t getPaletteColor(uint8_t index) const;
        bool setTransparentIndex(int16_t index); // -1 = opaque, 0..255 = transparent
        // For indexed sprites, putImage is opaque. putSprite/affine use TransparentIndex;
        // their legacy maskColor argument is ignored, since transparency compares indices.
        void putImage(int x, int y, uint8_t index);
        void putSprite(int x, int y, uint16_t maskColor, uint8_t index);
        void putAffineSprite(const Affine2D& m, uint16_t maskColor, uint8_t index);

        void prepareMask(uint16_t maskColor);
        void invalidateMask();

        uint8_t getType(uint8_t index) const{
            if (!_maskReady || index >= _images) return SPRITE_MASKED;
            return _types[index];
        }

        // Custom pivot and shear
        inline void putAffineSprite(int x, int y, float cx, float cy, float ang, int zx, int zy, int shx, int shy, uint16_t maskColor, uint8_t index){
            if (!_created || index >= _images || !zx || !zy) return;

            Affine2D m = Matrix::make(x, y, cx, cy, angle(ang), zx * 0.01f, zy * 0.01f, shx * 0.01f, shy * 0.01f);
            putAffineSprite(m, maskColor, index);
        }

        // Automatic center
        inline void putAffineSprite(int x, int y, float ang, int zx, int zy, int shx, int shy, uint16_t maskColor, uint8_t index){
            if (!_created || index >= _images) return;

            Image &im = _img[index];
            putAffineSprite(x, y, im.width * 0.5f, im.height * 0.5f,
                            ang, zx, zy, shx, shy, maskColor, index);
        }

        // Rotation and independent scaling
        inline void putAffineSprite(int x, int y, float ang, int zx, int zy, uint16_t maskColor, uint8_t index){
            putAffineSprite(x, y, ang, zx, zy, 0, 0, maskColor, index);
        }

        // Rotation
        inline void putRotateSprite(int x, int y, float ang, uint16_t maskColor, uint8_t index){
            putAffineSprite(x, y, ang, 100, 100, maskColor, index);
        }

        // Uniform scaling
        inline void putZoomSprite(int x, int y, int zoom, uint16_t maskColor, uint8_t index){
            putAffineSprite(x, y, 0, zoom, zoom, maskColor, index);
        }

        // Independent scaling
        inline void putZoomSprite(int x, int y, int zx, int zy, uint16_t maskColor, uint8_t index){
            putAffineSprite(x, y, 0, zx, zy, maskColor, index);
        }

        // Rotation and scaling
        inline void putRotateZoomSprite(int x, int y, float ang, int zoom, uint16_t maskColor, uint8_t index){
            putAffineSprite(x, y, ang, zoom, zoom, maskColor, index);
        }

        // Horizontal mirror
        inline void putMirrorXSprite(int x, int y, uint16_t maskColor, uint8_t index){
            putAffineSprite(x, y, 0, -100, 100, maskColor, index);
        }

        // Vertical mirror
        inline void putMirrorYSprite(int x, int y, uint16_t maskColor, uint8_t index){
            putAffineSprite(x, y, 0, 100, -100, maskColor, index);
        }

        // Horizontal and vertical mirror
        inline void putMirrorXYSprite(int x, int y, uint16_t maskColor, uint8_t index){
            putAffineSprite(x, y, 0, -100, -100, maskColor, index);
        }

        // Shear
        inline void putShearSprite(int x, int y, int shx, int shy, uint16_t maskColor, uint8_t index){
            putAffineSprite(x, y, 0, 100, 100, shx, shy, maskColor, index);
        }

        // Shear and scaling
        inline void putShearSprite(int x, int y, int zx, int zy, int shx, int shy, uint16_t maskColor, uint8_t index){
            putAffineSprite(x, y, 0, zx, zy, shx, shy, maskColor, index);
        }

    private:
        Image*      _img = {};
        void*       _buf = nullptr;

        bool        _created = false;
        uint8_t     _format = 0;
        uint16_t    _images = 0;
        uint8_t     _shift = 0;

        struct IndexedPalette {
            uint16_t rgb565[256];
            uint8_t rgb332[256];
        };
        IndexedPalette* _palette = nullptr;
        int16_t _transparentIndex = -1;

        bool videoModeMatches() const;
        bool loadIndexedData(const uint8_t* table, size_t size, uint16_t totalImages,
                             const uint16_t* palette, const uint8_t* paletteLE,
                             int16_t transparentIndex, std::initializer_list<uint8_t> indices);
        void putIndexed(int x, int y, uint8_t index, bool masked);

        void destroy();

        VGA_esp32 &_vga;

        uint8_t _types[256];
        uint16_t _maskColor = 0;
        bool _maskReady    = false;        
};