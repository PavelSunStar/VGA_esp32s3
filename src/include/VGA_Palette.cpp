#include "../VGA_esp32.h"
#include "../colorConverter.h"

// RGB888 -> RGB565
void VGA_esp32::setPalette(uint8_t index, uint8_t r, uint8_t g, uint8_t b){
    setPalette(index, RGB565(r, g, b));
}

// Direct RGB565
void VGA_esp32::setPalette(uint8_t index, uint16_t color){
    if (!_s.inited || !_s.usePal || !_s.pal) return;

    uint16_t* pal = _s.pal + (index << _s.scale);

    for (int i = 0; i < scaleMul[_s.scale]; i++)
        *pal++ = color;
}

// Read RGB565
uint16_t VGA_esp32::getPalette(uint8_t index){
    if (!_s.inited || !_s.usePal || !_s.pal) return 0;

    return _s.pal[index << _s.scale];
}

// Load RGB565 LUT
void VGA_esp32::paletteLoad(uint8_t first, uint16_t count, const uint16_t* data){
    if (!_s.inited || !_s.usePal || !_s.pal || !data) return;

    if (count > 256 - first)
        count = 256 - first;

    const int mul = scaleMul[_s.scale];
    uint16_t* dst = _s.pal + (first << _s.scale);

    while (count--){
        uint16_t color = *data++;

        for (int i = 0; i < mul; i++)
            *dst++ = color;
    }
}

// Rotate palette range
void VGA_esp32::paletteRotate(uint8_t first, uint8_t last, int step){
    if (!_s.inited || !_s.usePal || !_s.pal) return;
    if (first >= last) return;

    const int count = last - first + 1;

    step %= count;

    if (step < 0) step += count;
    if (!step) return;

    uint16_t temp[256];

    for (int i = 0; i < count; i++)
        temp[i] = getPalette(first + i);

    int pos = count - step;

    const int mul = scaleMul[_s.scale];
    uint16_t* dst = _s.pal + (first << _s.scale);

    for (int i = 0; i < count; i++){
        uint16_t color = temp[pos++];

        if (pos == count) pos = 0;

        for (int j = 0; j < mul; j++)
            *dst++ = color;
    }
}

// Generate RGB565 gradient
void VGA_esp32::paletteGradient(uint8_t first, uint8_t last,
                               uint16_t color1, uint16_t color2){
    if (!_s.inited || !_s.usePal || !_s.pal) return;
    if (first > last) return;

    if (first == last){
        setPalette(first, color1);
        return;
    }

    const int count = last - first;

    int r1 = (color1 >> 11) & 31;
    int g1 = (color1 >> 5)  & 63;
    int b1 =  color1        & 31;

    int r2 = (color2 >> 11) & 31;
    int g2 = (color2 >> 5)  & 63;
    int b2 =  color2        & 31;

    for (int i = 0; i <= count; i++){
        int r = (r1 * (count - i) + r2 * i) / count;
        int g = (g1 * (count - i) + g2 * i) / count;
        int b = (b1 * (count - i) + b2 * i) / count;

        setPalette(first + i, (r << 11) | (g << 5) | b);
    }
}

// Save current palette
void VGA_esp32::paletteSave(){
    if (!_s.inited || !_s.usePal || !_s.pal) return;

    for (int i = 0; i < 256; i++)
        _paletteSaved[i] = _s.pal[i << _s.scale];

    _paletteSavedReady = true;
}

// Restore saved palette
void VGA_esp32::paletteReset(){
    if (!_paletteSavedReady) return;

    paletteLoad(0, 256, _paletteSaved);
}

// Brightness: 0...255
void VGA_esp32::paletteFade(uint8_t brightness,
                           uint8_t first, uint8_t last){
    if (!_s.inited || !_s.usePal || !_s.pal) return;
    if (!_paletteSavedReady || first > last) return;

    const int mul = scaleMul[_s.scale];
    uint16_t* dst = _s.pal + (first << _s.scale);

    for (int i = first; i <= last; i++){
        uint16_t color = _paletteSaved[i];

        uint32_t r = (color >> 11) & 31;
        uint32_t g = (color >> 5)  & 63;
        uint32_t b =  color        & 31;

        r = (r * brightness + 127) / 255;
        g = (g * brightness + 127) / 255;
        b = (b * brightness + 127) / 255;

        color = (r << 11) | (g << 5) | b;

        for (int j = 0; j < mul; j++)
            *dst++ = color;
    }
}
