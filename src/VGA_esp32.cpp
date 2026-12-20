#include "VGA_esp32.h"

#include <esp_heap_caps.h>
#include "esp_memory_utils.h"
#include <string.h>

#include <esp_cpu.h>
#include <esp_attr.h>

alignas(16) static DRAM_ATTR uint32_t palHigh[256];

void initPalHigh(const uint16_t* pal) {
    for (int i = 0; i < 256; i++) {
        palHigh[i] = (uint32_t)pal[i] << 16;
    }
}

static volatile uint32_t vga_cycles = 0;
static volatile uint32_t vga_cycles_max = 0;

VGA_esp32::VGA_esp32(){
    //loadFont(FONT_8x8_Def);
}

VGA_esp32::~VGA_esp32(){
    destroy();
}

const char* VGA_esp32::getMemoryType(const void* ptr) {
    if (!ptr) return "NULL";
    if (esp_ptr_external_ram(ptr)) return "PSRAM";
    if (esp_ptr_internal(ptr)) return "SRAM";
    return "UNKNOWN";
}

bool VGA_esp32::Triger(uint8_t timer){
    if (timer > 31) timer = 31;
    return (Frame() >> timer) & 1U;
}

bool VGA_esp32::Triger(uint8_t on, uint8_t off){
    uint16_t period = (uint16_t)on + off;
    if (!period) return false;

    uint32_t frame = Frame();
    if ((period & (period - 1)) == 0){
        return (frame & (period - 1)) < on;
    }

    return (frame % period) < on;
}

uint8_t VGA_esp32::Animation(uint8_t frames, uint8_t timer){
    if (frames < 2) return 0;
    if (timer > 31) timer = 31;

    uint32_t frame = Frame() >> timer;

    if ((frames & (frames - 1)) == 0){
        return frame & (frames - 1);
    }

    return frame % frames;
}

void* VGA_esp32::allocateMemory(size_t size, bool psram, bool fallback){
    uint32_t caps = MALLOC_CAP_8BIT | (psram ? MALLOC_CAP_SPIRAM : MALLOC_CAP_INTERNAL);
    void* ptr = heap_caps_aligned_alloc(psram ? 64 : 4, size, caps);

    // If the preferred memory region failed, try the other region.
    if (!ptr && fallback) {
        psram = !psram;
        caps = MALLOC_CAP_8BIT | (psram ? MALLOC_CAP_SPIRAM : MALLOC_CAP_INTERNAL);
        ptr = heap_caps_aligned_alloc(psram ? 64 : 4, size, caps);
    }

    if (!ptr) {
        Serial.printf(
            "[MEMORY] FAILED: %u bytes\n",
            (unsigned)size
        );
        return nullptr;
    }
    memset(ptr, 0, size);

    Serial.printf(
        "[MEMORY] Allocated %u bytes in %s\n",
        (unsigned)size,
        psram ? "PSRAM" : "SRAM"
    );

    return ptr;
}

bool VGA_esp32::init(ScreenMode m, ColorDepth cd, bool usePal, bool dBuff){
    destroy();

    Serial.println("\n[VGA] Starting...");
    if (!setMode(m)) return false;

    _s.usePal = usePal;
    _s.dBuff = dBuff;
    _s.bpp = (_s.usePal ? ColorDepth::BPP_8 : cd);
    setScreenDimentions();

    if (!getMemory()) return false;
    setBufferAddr();

    if (!setRGBPanel()) return false;

    if (_s.usePal || _s.dBuff) {
        if (!regSemaphore()) return (_s.inited = false);
    } else {
        _sem_vsync_end = nullptr;
        _sem_gui_ready = nullptr;
    }
    regCallBack();

    if (!initPanel()) return false;

    Serial.printf("SRAM: %u bytes\n", ESP.getHeapSize());
    Serial.printf("Free SRAM: %u bytes\n", ESP.getFreeHeap());
    Serial.printf("PSRAM: %u bytes\n", ESP.getPsramSize());
    Serial.printf("Free PSRAM: %u bytes\n", ESP.getFreePsram());    

    return (_s.inited = true);
}

bool IRAM_ATTR VGA_esp32::on_vsync(esp_lcd_panel_handle_t panel, const esp_lcd_rgb_panel_event_data_t *edata, void *user_ctx){
    VGA_esp32* vga = (VGA_esp32*)user_ctx;

    vga->_f.frame++;

    return false;
}

__attribute__((optimize("O3,unroll-loops")))
bool IRAM_ATTR VGA_esp32::on_bounce_empty(
    esp_lcd_panel_handle_t panel,
    void* bounce_buf,
    int pos_px,
    int len_bytes,
    void* user_ctx)
{
    VGA_esp32* vga = (VGA_esp32*)user_ctx;

    vga->_isrCore = xPortGetCoreID();

    const uint32_t start = esp_cpu_get_cycle_count();

    auto& s  = vga->_s;
    auto& sp = vga->_sp;

    // =============================================
    // SCALE 0: 1x1
    // BPP_8 / BPP_16
    // =============================================

    if (s.scale == 0) {

        uint8_t* __restrict__ dst =
            (uint8_t*)bounce_buf;

        const uint8_t* __restrict__ src =
            (const uint8_t*)s.fb0 + (pos_px << sp.shift);

        memcpy(dst, src, len_bytes);
    }

    // =============================================
    // SCALE 1: 2x2
    // =============================================

    else if (s.scale == 1) {

        const int width     = s.width;
        const int copyBytes = sp.copyBytes;
        const int skip      = sp.skip;

        uint32_t* __restrict__ dst =
            (uint32_t*)bounce_buf;

        int lines = sp.lines;

        // -----------------------------------------
        // RGB565: 16 bit
        // -----------------------------------------

        if (s.bpp == ColorDepth::BPP_16) {

            const uint16_t* __restrict__ src =
                (const uint16_t*)s.fb0 + (pos_px >> 2);

            const int blocks = width >> 5;
            const int tail   = width & 31;

            while (lines-- > 0) {

                uint32_t* row = dst;

                int loops = blocks;

                while (loops--) {

                    #pragma GCC unroll 32
                    for (int i = 0; i < 32; i++) {

                        uint32_t c = src[i];

                        dst[i] = c | (c << 16);
                    }

                    src += 32;
                    dst += 32;
                }

                for (int i = 0; i < tail; i++) {

                    uint32_t c = *src++;

                    *dst++ = c | (c << 16);
                }

                memcpy(dst, row, copyBytes);

                dst += skip;
            }
        }

        // -----------------------------------------
        // RGB332: 8 bit
        // -----------------------------------------

        else {

            const uint8_t* __restrict__ src =
                (const uint8_t*)s.fb0 + (pos_px >> 2);

            const int blocks = width >> 6;
            const int tail   = (width & 63) >> 1;

            while (lines-- > 0) {

                uint32_t* row = dst;

                int loops = blocks;

                while (loops--) {

                    #pragma GCC unroll 32
                    for (int i = 0; i < 32; i++) {

                        uint32_t c =
                            (uint32_t)src[i * 2] |
                            ((uint32_t)src[i * 2 + 1] << 16);

                        dst[i] = c | (c << 8);
                    }

                    src += 64;
                    dst += 32;
                }

                for (int i = 0; i < tail; i++) {

                    uint32_t c =
                        (uint32_t)src[0] |
                        ((uint32_t)src[1] << 16);

                    *dst++ = c | (c << 8);

                    src += 2;
                }

                memcpy(dst, row, copyBytes);

                dst += skip;
            }
        }
    }

    // =============================================
    // SCALE 2: 4x4
    // =============================================

    else {

        const int width       = s.width;
        const int copyBytes   = sp.copyBytes;
        const int copyBytes2x = sp.copyBytes2x;

        int lines = sp.lines;

        // -----------------------------------------
        // RGB565: 16 bit
        // -----------------------------------------

        if (s.bpp == ColorDepth::BPP_16) {

            const uint16_t* __restrict__ src =
                (const uint16_t*)s.fb0 + (pos_px >> 4);

            uint64_t* __restrict__ dst =
                (uint64_t*)bounce_buf;

            const int blocks = width >> 4;
            const int tail   = width & 15;

            while (lines-- > 0) {

                uint64_t* row = dst;

                int loops = blocks;

                while (loops--) {

                    #pragma GCC unroll 16
                    for (int i = 0; i < 16; i++) {

                        uint32_t c = src[i];

                        c |= c << 16;

                        dst[i] =
                            (uint64_t)c |
                            ((uint64_t)c << 32);
                    }

                    src += 16;
                    dst += 16;
                }

                for (int i = 0; i < tail; i++) {

                    uint32_t c = *src++;

                    c |= c << 16;

                    *dst++ =
                        (uint64_t)c |
                        ((uint64_t)c << 32);
                }

                // 1 row -> 2 rows

                memcpy(dst, row, copyBytes);

                dst += width;

                // 2 rows -> 4 rows

                memcpy(dst, row, copyBytes2x);

                dst += width << 1;
            }
        }

        // -----------------------------------------
        // RGB332: 8 bit
        // -----------------------------------------

        else {

            const uint8_t* __restrict__ src =
                (const uint8_t*)s.fb0 + (pos_px >> 4);

            uint32_t* __restrict__ dst =
                (uint32_t*)bounce_buf;

            const int blocks = width >> 5;
            const int tail   = width & 31;

            while (lines-- > 0) {

                uint32_t* row = dst;

                int loops = blocks;

                while (loops--) {

                    #pragma GCC unroll 32
                    for (int i = 0; i < 32; i++) {

                        uint32_t c = src[i];

                        c |= c << 16;
                        c |= c << 8;

                        dst[i] = c;
                    }

                    src += 32;
                    dst += 32;
                }

                for (int i = 0; i < tail; i++) {

                    uint32_t c = *src++;

                    c |= c << 16;
                    c |= c << 8;

                    *dst++ = c;
                }

                // 1 row -> 2 rows

                memcpy(dst, row, copyBytes);

                dst += width;

                // 2 rows -> 4 rows

                memcpy(dst, row, copyBytes2x);

                dst += width << 1;
            }
        }
    }

    // =============================================
    // DOUBLE BUFFER SWAP
    // =============================================

    BaseType_t hp_task_woken = pdFALSE;

    if (s.dBuff && pos_px >= sp.lastPos) {

        if (xSemaphoreTakeFromISR(
                vga->_sem_gui_ready,
                &hp_task_woken) == pdTRUE) {

            std::swap(s.fb0, s.fb1);

            if (s.bpp == ColorDepth::BPP_8) {
                std::swap(s.fLine8, s.bLine8);
            }
            else {
                std::swap(s.fLine16, s.bLine16);
            }

            xSemaphoreGiveFromISR(
                vga->_sem_vsync_end,
                &hp_task_woken);
        }
    }

    // =============================================
    // PERFORMANCE MONITOR
    // =============================================

    const uint32_t elapsed =
        esp_cpu_get_cycle_count() - start;

    vga_cycles = elapsed;

    if (elapsed > vga_cycles_max) {
        vga_cycles_max = elapsed;
    }

    return hp_task_woken == pdTRUE;
}

__attribute__((optimize("O3,unroll-loops")))
bool IRAM_ATTR VGA_esp32::on_bounce_empty_pal(
    esp_lcd_panel_handle_t panel,
    void* bounce_buf,
    int pos_px,
    int len_bytes,
    void* user_ctx)
{
    VGA_esp32* vga = (VGA_esp32*)user_ctx;

    vga->_isrCore = xPortGetCoreID();

    const uint32_t start = esp_cpu_get_cycle_count();

    auto& s  = vga->_s;
    auto& sp = vga->_sp;

    // =============================================
    // SCALE 0: 1x1
    // RGB332 -> RGB565
    // 64 pixels per block
    // =============================================

    if (s.scale == 0) {

        const uint16_t* __restrict__ pal16 = s.pal;

        const uint8_t* __restrict__ src =
            (const uint8_t*)s.fb0 + pos_px;

        uint32_t* __restrict__ dst =
            (uint32_t*)bounce_buf;

        int loops = len_bytes >> 7;

        while (loops--) {

            #pragma GCC unroll 32
            for (int i = 0; i < 32; i++) {

                dst[i] =
                    (uint32_t)pal16[src[i * 2]] |
                    ((uint32_t)pal16[src[i * 2 + 1]] << 16);
            }

            src += 64;
            dst += 32;
        }

        // Remaining pixel pairs

        int tail = (len_bytes & 127) >> 2;

        while (tail--) {

            *dst++ =
                (uint32_t)pal16[src[0]] |
                ((uint32_t)pal16[src[1]] << 16);

            src += 2;
        }

        // Last pixel

        if (len_bytes & 2) {
            *(uint16_t*)dst = pal16[*src];
        }
    }

    // =============================================
    // SCALE 1: 2x2
    // 32-bit palette
    // 32 pixels per block
    // =============================================

    else if (s.scale == 1) {

        const uint32_t* __restrict__ pal32 =
            (const uint32_t*)s.pal;

        const uint8_t* __restrict__ src =
            (const uint8_t*)s.fb0 + (pos_px >> 2);

        uint32_t* __restrict__ dst =
            (uint32_t*)bounce_buf;

        const int width    = s.width;
        const int blocks   = width >> 5;
        const int tail     = width & 31;
        const int rowBytes = width << 2;

        int lines = sp.lines;

        while (lines-- > 0) {

            uint32_t* row = dst;

            int loops = blocks;

            while (loops--) {

                #pragma GCC unroll 32
                for (int i = 0; i < 32; i++) {
                    dst[i] = pal32[src[i]];
                }

                src += 32;
                dst += 32;
            }

            // Remaining pixels

            for (int i = 0; i < tail; i++) {
                *dst++ = pal32[*src++];
            }

            // Vertical scaling 2x

            memcpy(dst, row, rowBytes);

            dst += width;
        }
    }

    // =============================================
    // SCALE 2: 4x4
    // 64-bit palette
    // 16 pixels per block
    // =============================================

    else {

        const uint64_t* __restrict__ pal64 =
            (const uint64_t*)s.pal;

        const uint8_t* __restrict__ src =
            (const uint8_t*)s.fb0 + (pos_px >> 4);

        uint64_t* __restrict__ dst =
            (uint64_t*)bounce_buf;

        const int width      = s.width;
        const int blocks     = width >> 4;
        const int tail       = width & 15;
        const int rowBytes   = width << 3;
        const int rowBytes2x = rowBytes << 1;

        int lines = sp.lines;

        while (lines-- > 0) {

            uint64_t* row = dst;

            int loops = blocks;

            while (loops--) {

                #pragma GCC unroll 16
                for (int i = 0; i < 16; i++) {
                    dst[i] = pal64[src[i]];
                }

                src += 16;
                dst += 16;
            }

            // Remaining pixels

            for (int i = 0; i < tail; i++) {
                *dst++ = pal64[*src++];
            }

            // Vertical scaling 4x
            // 1 row -> 2 rows

            memcpy(dst, row, rowBytes);

            dst += width;

            // 2 rows -> 4 rows

            memcpy(dst, row, rowBytes2x);

            dst += width << 1;
        }
    }

    // =============================================
    // DOUBLE BUFFER SWAP
    // =============================================

    BaseType_t hp_task_woken = pdFALSE;

    if (s.dBuff && pos_px >= sp.lastPos) {

        if (xSemaphoreTakeFromISR(
                vga->_sem_gui_ready,
                &hp_task_woken) == pdTRUE) {

            std::swap(s.fb0, s.fb1);

            if (s.bpp == ColorDepth::BPP_8) {
                std::swap(s.fLine8, s.bLine8);
            }
            else {
                std::swap(s.fLine16, s.bLine16);
            }

            xSemaphoreGiveFromISR(
                vga->_sem_vsync_end,
                &hp_task_woken);
        }
    }

    // =============================================
    // PERFORMANCE MONITOR
    // =============================================

    const uint32_t elapsed =
        esp_cpu_get_cycle_count() - start;

    vga_cycles = elapsed;

    if (elapsed > vga_cycles_max) {
        vga_cycles_max = elapsed;
    }

    return hp_task_woken == pdTRUE;
}

void VGA_esp32::swap(){
    if (_s.dBuff && _sem_gui_ready && _sem_vsync_end){
        xSemaphoreGive(_sem_gui_ready);
        xSemaphoreTake(_sem_vsync_end, portMAX_DELAY);
    }
}

void VGA_esp32::updateFPS(){
    uint32_t now = millis();
    uint32_t elapsed = now - _f.fpsStartTime;
    _f.frameCount++;

    if (elapsed >= 1000){
        uint32_t frames = _f.frameCount;
        _f.fps = (uint32_t)(frames - _f.lastFrameCount) * 1000.0f / elapsed;
        _f.lastFrameCount = frames;
        _f.fpsStartTime = now;
    }
}

void VGA_esp32::printPerformance() {
    const uint32_t mhz = getCpuFrequencyMhz();

    const uint32_t cycles = vga_cycles;
    const uint32_t maxCycles = vga_cycles_max;

    Serial.printf(
        "[VGA] Cycles: %lu | Time: %.2f us | Max: %.2f us\n",
        (unsigned long)cycles,
        (float)cycles / mhz,
        (float)maxCycles / mhz
    );
}

/*
void VGA_esp32::scrollY(int y){
    auto& s = _s;
    if (!s.inited || y == 0) return;

    y = std::clamp(y, -10, 10);
    size_t sizeFirst  = s.lineSize * abs(y);
    size_t sizeSecond = s.fullSize - sizeFirst;

    if (y > 0){
        memcpy(s.tmpBuf, s.fb1, sizeFirst);
        memcpy(s.fb1, s.fb1 + sizeFirst, sizeSecond);
        memcpy(s.fb1 + sizeSecond, s.tmpBuf, sizeFirst);
    } else {
        memcpy(s.tmpBuf, s.fb1 + sizeSecond, sizeFirst);
        memmove(s.fb1 + sizeFirst, s.fb1, sizeSecond);
        memcpy(s.fb1, s.tmpBuf, sizeFirst);
    }
}
*/
