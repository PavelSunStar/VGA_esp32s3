# VGA_esp32s3

![VGA Racer running on ESP32-S3](vga-racer-demo.jpg)

*VGA Racer — an earlier demonstration of sprites, a live palette and pseudo-3D scenery on ESP32-S3. The pictured run reached approximately 58 FPS; this is not a general performance guarantee.*

**VGA graphics engine for ESP32-S3 and Arduino IDE.**

A hardware VGA driver with SRAM-first framebuffers, PSRAM support, 8/16-bit graphics, live palettes, optimized drawing primitives, bitmap fonts, affine sprites, animated tile maps, vector/matrix mathematics and two software 3D renderers.

- **Author / Автор:** Pavel SunStar
- **License / Лицензия:** [MIT](LICENSE)
- **Status / Статус:** Active development; tested by the author on real ESP32-S3 hardware. No automated hardware CI is configured.

> **Русский:** Библиотека для вывода VGA через RGB LCD-периферию ESP32-S3. Работает с SRAM и PSRAM, поддерживает двухмерную графику, шрифты с эффектами, анимированные тайлы и текстурированную 3D-графику. Растеризация выполняется в вызывающей задаче; второй вычислительный поток для 3D не требуется.

## Features / Возможности

| Module | Functions / Возможности |
| --- | --- |
| [VGA_esp32](src/VGA_esp32.h) | VGA via `esp_lcd_rgb_panel`, DMA/bounce callbacks, single/double buffering, 35 selectable logical modes |
| [GFX](src/include/GFX.cpp) | Optimized pixels, lines, shapes, filled primitives, flood fill, blur and wind effects |
| [Palette](src/include/VGA_Palette.cpp) | 256 live RGB565 palette entries, gradients, rotation, save/restore, fades |
| [Font engine](src/include/VGA_Font.cpp) | 10 bitmap fonts, custom fonts, cursor text, affine transformations and text effects |
| [Sprite](src/Sprite.h) | Images, color-keyed sprites, affine rotation/scaling/shear, mirrored sprites, mask classification |
| [TileMap](src/TileMap.h) | 16×16 tiles, camera movement, fixed-point scrolling, wrapping and up to 64 animated tile IDs |
| [Matrix / Vector](src/Matrix.h) | 2D affine mathematics, vec2/vec3/vec4, 3×3 and 4×4 matrices |
| [Renderer3D](src/Renderer3D.h) | Flat-colored meshes, wireframe, face normals, clipping, depth sorting and profiling |
| [ZBuffer3D](src/ZBuffer3D.h) | 16/32-bit inverse-depth buffer, SRAM bands, perspective/affine textures, transparent billboards, horizontal planes |

## Hardware / Оборудование

- ESP32-S3 development board; PSRAM is recommended, especially for sprites, fonts, meshes and large framebuffers.
- VGA monitor compatible with the selected timing.
- A suitable analog VGA RGB resistor DAC and sync/GND wiring.
- Arduino IDE with Espressif's ESP32 board package. Select your actual board and enable its PSRAM configuration.

The RGB GPIO outputs are digital signals, **not analog VGA color outputs**. Use an appropriately designed resistor network for the monitor's 75 Ω inputs. The following table is the firmware pin assignment, not a complete schematic.

### Default pinout / Распиновка

Defined by `defPins_S3` in [structures.h](src/structures.h).

| Signal | ESP32-S3 GPIO (in bit order) |
| --- | --- |
| R0–R4 | 15, 7, 6, 5, 4 |
| G0–G5 | 14, 13, 12, 11, 10, 9 |
| B0–B4 | 3, 8, 18, 17, 16 |
| HSYNC | 1 |
| VSYNC | 2 |

There is no public `setPins()` method in the current class. Check board-specific pin availability before changing the defaults.

## Installation / Установка

1. Install Arduino IDE and the ESP32 board package.
2. Select your ESP32-S3 board and enable PSRAM when available.
3. Download this repository via **Code → Download ZIP**, or clone:
   ```bash
   git clone https://github.com/PavelSunStar/VGA_esp32s3.git
   ```
4. Install the ZIP via **Sketch → Include Library → Add .ZIP Library**, or copy the repository to your Arduino libraries directory.
5. Open a sketch from [examples/](examples).

Public header: **`VGA_esp32.h`**. Class: **`VGA_esp32`**. Keep the known-good Arduino-ESP32 version and board settings when updating your toolchain.

## Quick start / Быстрый старт

The following example uses a 320×240 indexed framebuffer and double buffering with live palette entries.

```cpp
#include <VGA_esp32.h>

VGA_esp32 vga;

void setup() {
    Serial.begin(115200);
    if (!vga.init(Mode320x240, ColorDepth::BPP_8, true, true)) {
        Serial.println("VGA init failed");
        while (true) delay(1000);
    }
    vga.loadFont(Font::Arcade8x8);
    vga.setPalette(0, 0, 0, 0);
    vga.setPalette(1, 0, 220, 255);
    vga.setPalette(2, 255, 80, 150);
    vga.setPalette(3, 255, 255, 255);
}

void loop() {
    int x = 160 + (int)(80 * sinf(millis() * 0.002f));
    vga.cls(0);
    vga.fillCircle(x, 120, 25, 2);
    vga.rect(4, 4, 315, 235, 1);
    vga.putPrintf(12, 12, 3, "FPS %.1f", vga.FPS());
    vga.swap();
}
```

For direct RGB565 output, use `vga.init(Mode320x240, ColorDepth::BPP_16, false, true)` and pass RGB565 colors to drawing functions. To display the built-in RGB test, call `vga.testRGB()` in direct-color mode, then `vga.swap()` if double buffered.

## Video modes / Видеорежимы

```cpp
bool init(ScreenMode m = Mode640x480,
          ColorDepth cd = ColorDepth::BPP_8,
          bool usePal = false, bool dBuff = false);
```

The mode table is implemented in [VGA_Init.cpp](src/include/VGA_Init.cpp). Mode frequency labels describe the configured timing, not a measured rendering FPS.

| Output timing | 1× logical mode | 2× logical mode | 4× logical mode |
| --- | --- | --- | --- |
| 640×480 / 60 Hz | `Mode640x480` | `Mode320x240` | `Mode160x120` |
| 800×600 / 60 Hz | `Mode800x600` | `Mode400x300` | `Mode200x150` |
| 512×384 / 60 Hz | `Mode512x384_60Hz` | `Mode256x192_60Hz` | `Mode128x96_60Hz` |
| 512×384 / 77 Hz | `Mode512x384_77Hz` | `Mode256x192_77Hz` | `Mode128x96_77Hz` |
| 640×400 / 60 Hz | `Mode640x400_60Hz` | `Mode320x200_60Hz` | `Mode160x100_60Hz` |
| 640×400 / 70 Hz | `Mode640x400_70Hz` | `Mode320x200_70Hz` | `Mode160x100_70Hz` |
| 720×400 / 60 Hz | `Mode720x400_60Hz` | `Mode360x200_60Hz` | `Mode180x100_60Hz` |
| 720×400 / 72 Hz | `Mode720x400_72Hz` | `Mode360x200_72Hz` | `Mode180x100_72Hz` |
| 640×350 / 70 Hz | `Mode640x350_70Hz` | `Mode320x175_70Hz` | Not supported |
| 768×576 / 51 Hz | `Mode768x576_51Hz` | `Mode384x288_51Hz` | `Mode192x144_51Hz` |
| 1024×768 / 60 Hz | `Mode1024x768_60Hz` | `Mode512x384_XGA_60Hz` | `Mode256x192_XGA_60Hz` |
| 768×576 / 60 Hz | `Mode768x576_60Hz` | `Mode384x288_60Hz` | `Mode192x144_60Hz` |

`Mode160x87_70Hz` exists in the enum but is explicitly rejected because 350 is not divisible by four. Not all timings have been individually verified on every monitor.

### Color depth / Цветовые режимы

| Configuration | Framebuffer bytes/pixel | Drawing color |
| --- | --- | --- |
| `BPP_8, false` | 1 | RGB332 (RRRGGGBB) |
| `BPP_8, true` | 1 | Palette index 0–255; output RGB565 |
| `BPP_16, false` | 2 | RGB565 (RRRRRGGGGGGBBBBB) |

Enabling `usePal` selects 8-bit storage regardless of the requested depth.

### Memory and double buffering / Память и буферы

The driver prefers SRAM for the complete framebuffer configuration, preserving a **96 KiB SRAM reserve** during allocation. If that configuration cannot fit, it retries with framebuffers in PSRAM, with SRAM preferred for auxiliary memory. The palette stays in SRAM. The Serial output reports where each allocation resides.

| Logical resolution | Single 8-bit | Double 8-bit | Single RGB565 | Double RGB565 |
| --- | ---: | ---: | ---: | ---: |
| 160×120 | 19,200 B | 38,400 B | 38,400 B | 76,800 B |
| 320×240 | 76,800 B | 153,600 B | 153,600 B | 307,200 B |
| 640×480 | 307,200 B | 614,400 B | 614,400 B | 1,228,800 B |

Additional memory is needed for row tables, DMA, palette, scratch buffers and application resources.

In double-buffer mode, finish rendering before `swap()`; it waits for synchronization. Single-buffer mode is useful for static displays or feedback effects; `swap()` is a no-op in that mode. The shared-buffer destruction path now checks aliases before freeing.

`Buf()` returns the **current drawing framebuffer**, not a permanent pointer. Reacquire it after each swap; use `Width()`, `Height()` and `BPP()` to interpret the contiguous row-major data.

## Public API / Справочник команд

The following is a reference to the current headers and implementation. Drawing methods use **logical screen coordinates**, with X rightward and Y downward.

### Screen, timing and diagnostics

| Methods | Purpose |
| --- | --- |
| `Width(), Height(), MaxX(), MaxY(), CX(), CY()` | Dimensions, inclusive limits and screen center |
| `BPP(), MaxCol(), Buf()` | Drawing depth, number of colors, drawing framebuffer |
| `init(...), swap()` | Initialization and presentation |
| `Frame()` | VGA VSYNC frame counter |
| `FPS()` | Rate of calls to FPS(), not automatically the VGA refresh rate; call once per completed application frame |
| `Triger(timer)` | Toggle using bit `timer` of VGA frame counter |
| `Triger(on, off)` | Periodic on/off signal, durations in VGA frames |
| `Animation(frames, timer)` | Animation index using frame counter divided by 2^timer |
| `ISRCore(), printPerformance()` | Last bounce-callback core and measured VGA callback cycles/time |
| `getMemoryType(ptr), allocateMemory(size, psram, fallback)` | Memory location and aligned zeroed allocation |
| `testRGB()` | Built-in direct-color test pattern |

`allocateMemory(size, true, ...)` requests PSRAM; only an SRAM-first request with fallback enabled retries in PSRAM. Free application-owned allocations when finished.

### Drawing primitives / Примитивы

| Signature (color is the last argument) | Description |
| --- | --- |
| `cls(col = 0)` | Clear the complete drawing buffer |
| `putPixel(x,y,col), getPixel(x,y)` | Write/read pixel |
| `hLine(x0,y,x1,col), vLine(x,y0,y1,col)` | Inclusive endpoints |
| `hLineLen(x,y,len,col), vLineLen(x,y,len,col)` | Length-based lines |
| `line(x0,y0,x1,y1,col), thickLine(x0,y0,x1,y1,width,col)` | Thin/thick lines |
| `rect(x0,y0,x1,y1,col), fillRect(x0,y0,x1,y1,col)` | Rectangle defined by two inclusive corner coordinates, **not width and height** |
| `roundRect(x0,y0,x1,y1,r,col), fillRoundRect(...)` | Rounded outline/filled rectangle |
| `triangle(x0,y0,x1,y1,x2,y2,col), fillTriangle(...)` | Triangle outline/fill |
| `circle(xc,yc,r,col), fillCircle(...)` | Circle |
| `ellipse(xc,yc,rx,ry,col), fillEllipse(...)` | Ellipse |
| `arc(xc,yc,r,startAngle,endAngle,col)` | Clockwise arc, degrees, zero = right |
| `pie(xc,yc,r,startAngle,endAngle,col), fillPie(...)` | Sector outline/fill; equal normalized angles mean a full circle |
| `polygon(xc,yc,r,sides,angle,col), fillPolygon(...)` | Regular polygon |
| `star(x,y,radius,sides,rotation,col), fillStar(...)` | Star; filled version supports up to 64 points |
| `floodFill(x,y,col)` | Fill connected same-color region |
| `blur()` | In-place directional blur of full framebuffer |
| `blurWind(x,y,w,h,windX,windY=1,decay=8,turbulence=0)` | Weighted feedback blur in a rectangular region |

Most shapes clip to the screen. `blur()` and `blurWind()` operate on RGB332/RGB565 values, so arbitrary indexed palettes are not treated as actual RGB colors by these effects. The graphics code retains specialized 8/16-bit spans and aligned 32-bit writes. Very large geometric coordinates may be limited to avoid overflowing fixed-point arithmetic.

### Live palette / Живая палитра

```cpp
vga.setPalette(16, 255, 0, 100);  // RGB888 -> RGB565
vga.setPalette(17, 0x07E0);      // Direct RGB565
vga.paletteGradient(32, 63, 0x001F, 0xFFFF);
vga.paletteSave();
vga.paletteRotate(32, 63, 1);   // positive: move toward higher indices
vga.paletteFade(128, 16, 63);   // from saved colors, not cumulative
vga.paletteReset();
```

| Method | Description |
| --- | --- |
| `setPalette(index,r,g,b)`, `setPalette(index,color)` | Set RGB888 or RGB565 color |
| `getPalette(index)` | Read RGB565 |
| `paletteLoad(first,count,data)` | Load RGB565 array, clipped to 256 entries |
| `paletteRotate(first,last,step=1)` | Rotate inclusive index range |
| `paletteGradient(first,last,color1,color2)` | Generate RGB565 gradient |
| `paletteSave(), paletteReset()` | Save/restore all 256 entries |
| `paletteFade(brightness,first=0,last=255)` | 0 = black, 255 = saved brightness; call paletteSave first |

Palette methods require `usePal=true`. Live changes affect existing pixels because the drawing buffer stores indices. For older sketches, rename **`setPalCol()` to `setPalette()`**.

### Fonts and text / Шрифты и текст

Explicitly load a font before drawing text.

| Enum value | Size |
| --- | --- |
| `Font::Default8x8` | 8×8 |
| `Font::Arcade8x8` | 8×8 |
| `Font::Arcade8x10` | 8×10 |
| `Font::Digital8x16` | 8×16 |
| `Font::LCDItalic8x16` | 8×16 |
| `Font::VFD8x16` | 8×16 |
| `Font::LCDItalic12x16` | 12×16 |
| `Font::Digital16x24` | 16×24 |
| `Font::LCDItalic16x24` | 16×24 |
| `Font::VFD16x24` | 16×24 |

`loadFont(Font font)` selects a built-in font. `loadFont(const uint8_t* data)` copies a custom bitmap font with two initial bytes (width, height) followed by 256 glyphs; each glyph contains `height * ((width + 7) / 8)` row bytes. Supply a complete valid buffer; text uses byte-based glyph indices, not a UTF-8/Unicode decoder.

| Methods | Purpose |
| --- | --- |
| `putChar(x,y,ch,col), putString(x,y,str,col)` | Direct text |
| `putInt(), putUInt(), putLong(), putULong()` | Numeric text (x,y,value,col) |
| `putPrintf(x,y,col,format,...)` | Formatted text |
| `setCursor(x,y), setTextColor(col), setTextSize(size)` | Cursor text configuration |
| `print(), println(), printf()` | Cursor-based printing |
| `textWidth(str), textHeight(str)` | Logical text dimensions, excluding effect margins |
| `setTextSpacing(pixels)` | Character spacing |
| `setTextShadow(dx,dy,col)` | Offset shadow |
| `setTextOutline(radius,col)` | Outline, max radius 4 |
| `setTextDepth(depth,col)` | Extruded depth, max 16 |
| `setTextGradient(top,bottom)` | Gradient |
| `setTextBold(pixels=1), setTextItalic(pixels=4)` | Bold and slant |
| `setTextGlow(radius,col)` | Glow, max radius 4 |
| `setTextBlink(timer)` | Blink from frame counter |
| `setTextAlign(align)` | 0 left, 1 center, 2 right (direct string drawing) |
| `resetTextEffects()` | Restore effect defaults |
| `putAffineChar(), putAffineString()` | Rotation and independent scaling |
| `putAffineInt(), putAffineUInt(), putAffineLong(), putAffineULong(), putAffinePrintf()` | Transformed numbers/formatted text |

Affine text angles are in degrees; zoom X/Y are percentages (100 = original size). Use `putString()` / `putPrintf()` for the full direct text effects pipeline. Cursor and affine text have different rendering paths; do not assume every effect applies to every text method.

```cpp
vga.loadFont(Font::Arcade8x10);
vga.setTextSize(2);
vga.setTextShadow(2, 2, 0);
vga.setTextOutline(1, 1);
vga.putString(12, 20, "GAME OVER", 3);
vga.resetTextEffects();
vga.setTextSize(1);
vga.putAffineString(160, 120, "VGA", 3, 25.0f, 150, 150);
```

## Sprite engine / Спрайты

Include `<Sprite.h>` and construct a sprite collection with the active VGA instance. Images are allocated in PSRAM by the current loader.

```cpp
Sprite sprites(vga);
// assetData: a valid packed sprite collection generated for this library
// sprites.loadSprites(assetData);       // all images
// sprites.loadSprites(assetData, {0, 3, 5});  // only chosen images
```

| Methods | Purpose |
| --- | --- |
| `create(width,height,images=1)` | Allocate image collection in current screen format |
| `getImage(x,y,index=0)` | Capture framebuffer region into existing image |
| `loadSprites(data,indices={})` | Load all or selected packed images |
| `Count(), Format(), Width(index), Height(index)` | Collection/image metadata |
| `putImage(x,y,index)` | Opaque image, top-left position |
| `putSprite(x,y,maskColor,index)` | Color-keyed image |
| `prepareMask(maskColor), invalidateMask(), getType(index)` | Classify empty, opaque and masked images; invalidate after changing image pixels when necessary |
| `putAffineSprite(...)` | Matrix or angle/scale/shear overloads; custom pivot supported |
| `putRotateSprite(), putZoomSprite(), putRotateZoomSprite()` | Transformation shortcuts |
| `putMirrorXSprite(), putMirrorYSprite(), putMirrorXYSprite()` | Mirroring |
| `putShearSprite()` | Shearing with optional independent scaling |

```cpp
// After successful load/create:
sprites.prepareMask(0);
sprites.putSprite(10, 20, 0, 0);                   // top-left
sprites.putRotateZoomSprite(160, 120, 45, 150, 0, 0); // center, degrees, percent
```

Angles use degrees, zoom/shear use percentages; negative zoom mirrors. Mask color is the stored pixel value (index in palette mode). Image indices after selective loading refer to the new collection order.

Packed sprite format: byte 0 = 8 or 16 bits; byte 1 = number of images minus 1; then one little-endian uint32 offset per image relative to the pixel-data section. Each image starts with little-endian uint16 width and height, then row-major pixels (8-bit RGB332/indices or little-endian RGB565). See [Sprite.cpp](src/Sprite.cpp) and the [StressTest asset](examples/Sprites/StressTest/small_padlle.h). Supply trusted complete asset buffers; the loader has no input-length parameter.

## TileMap / Тайловый движок

Include `<TileMap.h>`. Uses 16×16 images in a `Sprite` collection and a caller-owned row-major `uint8_t` map. Up to 256 tile image IDs and 64 animation definitions. Separate instances with different scroll rates can produce parallax.

```cpp
// Requires initialized VGA and a loaded Sprite containing 16×16 tiles.
static uint8_t mapData[32 * 16] = {};
TileMap map(vga, sprites);

// Initialization:
// map.begin(mapData, 32, 16);
// map.setWrap(true, true);
// map.setScroll(0.75f, 0.0f);    // pixels per VGA frame
// map.addAnimation(0, 4, 3);    // tile IDs 0..3, if available

// Each rendering frame:
// map.update();
// map.draw(0, 0, false, 0);
```

| Methods | Purpose |
| --- | --- |
| `begin(map,w,h)` | Map dimensions in tiles |
| `setWrap(x,y)` | Repeat horizontally/vertically |
| `setCamera(x,y)` | Integer camera coordinates in pixels |
| `setPosition(x,y)` | Fractional pixel camera coordinates |
| `setScroll(vx,vy)` | Pixels per VGA frame |
| `setPositionFixed(x,y), setScrollFixed(vx,vy)` | Signed 16.16 fixed-point arguments |
| `getPositionX(), getPositionY()` | Current position as signed 64-bit 16.16 value |
| `update()` | Advance camera by elapsed VGA frames |
| `draw(x=0,y=0,transparent=false,maskColor=0)` | Additional camera offsets; draw current tiles |
| `setTile(x,y,id), getTile(x,y)` | Modify/read tile; invalid read returns -1 |
| `addAnimation(id,frames,timer)` | Consecutive tile images from id; timer is frame-counter shift |
| `updateAnimations(), clearAnimations()` | Refresh/reset animated tile definitions |

The map and sprite collection must remain alive while in use. `draw()` updates tile animations but call `update()` to advance scrolling. With wrapping disabled, the camera is clamped to world bounds.

## Mathematics / Математика

[Vector.h](src/Vector.h): `vec2`, `vec3`, `vec4` arithmetic, dot product, normalization, distance and vector helpers; vec3 also supports cross product.

[Matrix.h](src/Matrix.h) and [Matrix.cpp](src/Matrix.cpp):

- `Affine2D`, `Affine2DInv` (16.16 inverse), `RectBounds`; `Matrix::identity/translation/scale/rotate/shear/multiply/invert/forward/bounds/make`.
- `Mat3` / `Matrix3D`: rotation, scaling, multiplication, inversion, transpose, determinant and single/batch vector transforms.
- `Mat4` / `Matrix4D`: translation, scaling, rotation, multiplication, transpose, determinant, inverse, perspective, orthographic, lookAt, transform and project.

Math rotations use **radians**; `angle(degrees)` converts degrees to radians. The matrix-based Mat4 camera uses -Z forward and NDC depth [-1,1]; the two software renderers below use +Z forward. Do not mix the conventions without converting them.

## 3D rendering / Трёхмерная графика

Two independent rendering modules are available. Neither creates a second rendering task.

| | Renderer3D | ZBuffer3D |
| --- | --- | --- |
| Surfaces | Flat-color triangles, wireframe | Flat triangles, textured polygons, billboards |
| Visibility | Painter-style depth sorting | Per-pixel inverse-depth comparison |
| Transparency | No textured cutouts | Optional palette-index color key |
| Color mode | VGA drawing colors | 8-bit framebuffer only |
| Memory | Fixed-size member arrays | Dynamic budgets, SRAM band buffer |
| Best use | Low-poly models, wireframe, diagnostics | Intersecting surfaces, texture-mapped worlds |

### Renderer3D

`#include <Renderer3D.h>`

- `Face {a,b,c,color}`: three vertex indices and a VGA color.
- `Mesh(vertices,faces,vertexCount,faceCount,normals=nullptr)`: non-owning mesh.
- `prepareNormals(mesh,out)`: precompute one normal per face.
- `setCamera(worldToCamera,eye,focal=150,nearZ=0.25f)`.
- `setSortMode(Renderer3D::SortMode::STANDARD/BUCKET/BUCKET_EXACT)`.
- `beginFrame(wire=false)`, `submit(mesh,rotation,position,scale=1)`, `flush()`.
- `stats`: vertices, triangles, culled, dropped, clipped, geometry/sort/raster times; `setProfiling()` and `profile` for detailed timings.

The object contains storage for up to 4096 transformed vertices and 8192 queued triangles, so it is large. Avoid allocating it on the small Arduino task stack or as an oversized global in internal DRAM. When appropriate, allocate the object dynamically in PSRAM using `heap_caps_malloc(sizeof(Renderer3D), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)` and construct it using placement new after checking allocation. Keep all input arrays valid during submission. Sorting cannot resolve arbitrary interpenetrating surfaces; use ZBuffer3D for those.

### ZBuffer3D (textured 3D)

`#include <ZBuffer3D.h>`

The following standalone sketch draws a textured triangle with true per-pixel depth testing.

```cpp
#include <VGA_esp32.h>
#include <ZBuffer3D.h>

VGA_esp32 vga;
ZBuffer3D z3d(vga);
static const uint8_t tex[] = {40, 50, 50, 40};

void setup() {
    Serial.begin(115200);
    if (!vga.init(Mode320x240, ColorDepth::BPP_8, true, true)) {
        while (true) delay(1000);
    }
    vga.setPalette(40, 255, 60, 120);
    vga.setPalette(50, 160, 25, 70);
    ZBuffer3D::Config cfg;
    cfg.maxTriangles = 600;
    cfg.maxVertices = 1800;
    cfg.bandHeight = 16;
    cfg.depth = ZBuffer3D::Depth::Z32;
    if (!z3d.begin(cfg)) while (true) delay(1000);
    z3d.setTexture(0, {tex, 2, 2});
}
void loop() {
    z3d.setCamera(0, 0, 0, 0, 0, 160);
    z3d.beginFrame(true, 0);
    z3d.triangle({-1,-1,4,0,1}, {1,-1,4,1,1}, {0,1,3,0.5f,0}, 0);
    z3d.flush();
    vga.swap();
}
```

| Method | Purpose |
| --- | --- |
| `begin(), begin(config), end(), ready()` | Manage work buffers |
| `setCamera(x,y,z,yaw,pitch,focal,nearZ=.25,farZ=100)` | +Z forward, Y up, radians, focal length in pixels |
| `setViewport(x0,y0,x1,y1)` | Half-open raster area; optical center stays at full screen center |
| `setTexture(id,Texture(ptr,w,h,key=-1))` | 32 slots; row-major 8-bit textures, width/height 1–256 |
| `beginFrame(clearColor=true,color=0)` | Reset frame geometry and optionally clear viewport |
| `triangle(a,b,c,texture,mapping,cull)` | World-space textured triangles |
| `triangleView(...)` | Camera-space vertices |
| `quad(a,b,c,d,texture,mapping,cull)` | Convex planar quad, ordered boundary vertices |
| `solidTriangle(a,b,c,color,cull)` | Flat-color triangle |
| `billboard(x,y,z,width,height,rotation,texture)` | Camera-facing sprite with rotation in radians |
| `horizontalPlane(y,x0,z0,x1,z1,texture,repeatsX=1,repeatsZ=1)` | Perspective-correct horizontal floor or ceiling, repeating UV |
| `setDepthView(enabled)` | Depth visualization; supply grayscale palette for grayscale output |
| `flush()` | Rasterize; does not swap |
| `stats()` | Frame counters, geometry/raster microseconds, depth bytes and fragment statistics |

Vertex layout: `{x,y,z,u,v}`, normalized UV 0–1. `Mapping::Perspective` is default; `Mapping::Affine` is faster but can distort large tilted polygons. `Cull::None` is default; Back/Front select screen winding. `Texture::transparent=-1` is opaque; 0–255 is a color key that writes neither color nor depth.

Call camera, viewport and texture configuration **between frames**. Textures are caller-owned, must remain valid through flush, and may live in PSRAM. Draw HUD/2D overlays after flush and call VGA swap last. If a submission or flush fails due to geometry limits, consult `stats().dropped` and adjust capacity. Six-plane clipping and the band cache reduce unnecessary raster work.

#### Z-buffer memory

Default config: Z32, 16-row band, 600 clipped triangles, 1280 projected vertices, 64 cache slots and 24 planes. The depth buffer stores **fixed-point inverse depth**, not linear distance.

| 320×240 | Z32 | Z16 |
| --- | ---: | ---: |
| Full screen | 307,200 B | 153,600 B |
| 16-row band | 20,480 B | 10,240 B |

Depth bands live in SRAM and can shrink if allocation fails; other geometry storage prefers SRAM with PSRAM fallback. The table excludes geometry, cache and framebuffer. Texture mapping throughput depends on visible fragments, overdraw and swap synchronization; no fixed 60 FPS guarantee.

## Examples / Примеры

Only examples present in this repository are linked below.

| Example | Description |
| --- | --- |
| [Mode_RGB_Test](examples/Mode_RGB_Test/Mode_RGB_Test.ino) | Built-in color pattern |
| [Circles](examples/Circles/Circles.ino) | Moving circles and blur feedback |
| [Doughnut_3d](examples/Doughnut_3d/Doughnut_3d.ino) | RGB565 torus demo with its own Z-buffer |
| [GraphicsShowcase](examples/GraphicsShowcase/GraphicsShowcase.ino) | Graphics primitives, fonts, indexed palette effects |
| [GraphicsShowcase2](examples/GraphicsShowcase2/GraphicsShowcase2.ino) | Animated graphics, text effects and sprite demonstration |
| [Sprites/StressTest](examples/Sprites/StressTest/StressTest.ino) | 330 moving affine sprites and 180 stars; performance reporting |

The ZBuffer3D quick start above demonstrates the library's new standalone renderer. The pictured VGA Racer is historical; its sketch is not currently in the repository.

## Source structure / Структура

```text
src/
├── VGA_esp32.h / VGA_esp32.cpp
├── structures.h / colorConverter.h
├── Sprite.h / Sprite.cpp
├── TileMap.h / TileMap.cpp
├── Vector.h / Matrix.h / Matrix.cpp
├── Renderer3D.h / Renderer3D.cpp
├── ZBuffer3D.h / ZBuffer3D.cpp
├── fonts/                       10 built-in fonts
└── include/
    ├── VGA_Init.cpp
    ├── VGA_Palette.cpp
    ├── VGA_Font.cpp
    └── GFX.cpp
examples/
├── Mode_RGB_Test/
├── Circles/
├── Doughnut_3d/
├── GraphicsShowcase/
├── GraphicsShowcase2/
└── Sprites/StressTest/
```

Legacy `setPalCol()`, `setPins()`, `scrollY()`, `initBG()`, `loadBG()` and `drawBG()` are not active public interfaces. Use the actual headers, TileMap scrolling or your own operations on Buf() as appropriate.

## Development / Разработка

- Keep a backup of tested source and sketches; work on a separate branch for substantial changes.
- Record board, Arduino-ESP32 core, PSRAM configuration, resolution and color mode when benchmarking.
- Report application FPS separately from monitor refresh and include render time, swap time, triangle/fragment count and memory usage when comparing 3D renderers.
- Test on real hardware after changes to memory allocation, VGA timing or rasterization. Not every mode or API path has been hardware-qualified.
- The current library version is declared in [library.properties](library.properties).

## License

MIT — [LICENSE](LICENSE).
