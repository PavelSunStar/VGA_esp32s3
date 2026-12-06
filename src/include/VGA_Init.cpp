#include "../VGA_esp32.h"
#include <esp_LCD_panel_ops.h>
#include "esp_heap_caps.h"
#include "colorConverter.h"

void VGA_esp32::destroy() {
    auto& s = _s;
    s.inited = false;

    // Stop and delete RGB panel
    if (panel_handle) {
        esp_err_t err = esp_lcd_panel_del(panel_handle);

        if (err != ESP_OK) {
            Serial.printf("[VGA] Panel delete error: %d\n", err);
            return;
        }

        panel_handle = nullptr;
    }

    // Delete semaphores
    if (_sem_vsync_end) vSemaphoreDelete(_sem_vsync_end);
    if (_sem_gui_ready) vSemaphoreDelete(_sem_gui_ready);

    _sem_vsync_end = nullptr;
    _sem_gui_ready = nullptr;
    _semInited = false;

    // Framebuffers
    if (s.fb1 != s.fb0) free(s.fb1);
    free(s.fb0);

    // 8-bit line tables
    if (s.bLine8 != s.fLine8) free(s.bLine8);
    free(s.fLine8);

    // 16-bit line tables
    if (s.bLine16 != s.fLine16) free(s.bLine16);
    free(s.fLine16);

    // Palette and temporary buffer
    heap_caps_free(_s.pal);

    free(s.tmpBuf);

    // Background
    free(_bg.buf);

    // Reset structures
    _bg = {};
    _sp = {};
    _s = {};
}

bool VGA_esp32::setMode(ScreenMode m) {
    static const Mode* const modes[] = {
        &MODE640x480_60Hz,
        &MODE800x600_60Hz,
        &MODE512x384_60Hz,
        &MODE512x384_77Hz,
        &MODE640x400_60Hz,
        &MODE640x400_70Hz,
        &MODE720x400_60Hz,
        &MODE720x400_72Hz,
        &MODE640x350_70Hz,
        &MODE768x576_51Hz,
        &MODE1024x768_60Hz,
        &MODE768x576_60Hz
    };

    static const char* const names[] = {
        "640x480 @ 60Hz",
        "320x240 @ 60Hz",
        "160x120 @ 60Hz",

        "800x600 @ 60Hz",
        "400x300 @ 60Hz",
        "200x150 @ 60Hz",

        "512x384 @ 60Hz",
        "256x192 @ 60Hz",
        "128x96 @ 60Hz",

        "512x384 @ 77Hz",
        "256x192 @ 77Hz",
        "128x96 @ 77Hz",

        "640x400 @ 60Hz",
        "320x200 @ 60Hz",
        "160x100 @ 60Hz",

        "640x400 @ 70Hz",
        "320x200 @ 70Hz",
        "160x100 @ 70Hz",

        "720x400 @ 60Hz",
        "360x200 @ 60Hz",
        "180x100 @ 60Hz",

        "720x400 @ 72Hz",
        "360x200 @ 72Hz",
        "180x100 @ 72Hz",

        "640x350 @ 70Hz",
        "320x175 @ 70Hz",
        "160x87 @ 70Hz",

        "768x576 @ 51Hz",
        "384x288 @ 51Hz",
        "192x144 @ 51Hz",

        "1024x768 @ 60Hz",
        "512x384 XGA @ 60Hz",
        "256x192 XGA @ 60Hz",

        "768x576 @ 60Hz",
        "384x288 @ 60Hz",
        "192x144 @ 60Hz"
    };

    constexpr unsigned int count =
        sizeof(modes) / sizeof(modes[0]);

    static_assert(count * 3 == ScreenModeCount,
                  "Invalid VGA mode count");

    static_assert(sizeof(names) / sizeof(names[0])
                  == ScreenModeCount,
                  "Invalid VGA name count");

    const unsigned int index =
        static_cast<unsigned int>(m);

    if (index >= ScreenModeCount) {
        Serial.printf(
            "[VGA] Unsupported mode: %d\n", (int)m
        );

        return false;
    }

    const unsigned int scale = index % 3;

    // 350 is not divisible by 4
    if (m == Mode160x87_70Hz) {
        Serial.println(
            "[VGA] Unsupported vertical scaling: 350 / 4"
        );

        return false;
    }

    _m = *modes[index / 3];
    _s.scale = scale;

    Serial.printf(
        "[VGA] Mode: %s, scale: %d\n",
        names[index],
        (int)_s.scale
    );

    return true;
}

void VGA_esp32::setScreenDimentions(){
    auto& s = _s;
    s.is8bit   = s.usePal || s.bpp == ColorDepth::BPP_8;
    s.width    = _m.hRes >> _s.scale;
    s.height   = _m.vRes >> _s.scale;
    s.maxX     = s.width - 1;
    s.maxY     = s.height - 1;
    s.cx       = s.width >> 1;
    s.cy       = s.height >> 1;
    s.lineSize = s.width * ((s.bpp == ColorDepth::BPP_8 || s.usePal) ? 1 : 2);
    s.size     = s.width * s.height;
    s.fullSize = s.lineSize * s.height;

    //Viewport;
    s.vpX0 = 0; 
    s.vpY0 = 0;
    s.vpX1 = s.maxX;
    s.vpY1 = s.maxY;

    s.vpDX = uint32_t(s.vpX1) - uint32_t(s.vpX0);
    s.vpDY = uint32_t(s.vpY1) - uint32_t(s.vpY0);    
}

bool VGA_esp32::getMemory() {
    auto& s = _s;

    constexpr size_t SRAM_RESERVE = 96 * 1024;

    constexpr uint32_t SRAM_CAPS =
        MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;

    constexpr uint32_t PSRAM_CAPS =
        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;

    const bool hasPSRAM =
        psramFound() &&
        heap_caps_get_total_size(PSRAM_CAPS) > 0;

    const bool is8bit =
        (s.bpp == ColorDepth::BPP_8 || s.usePal);

    const size_t count = s.dBuff ? 2 : 1;

    const size_t fbSize = s.fullSize * count;
    const size_t lineTableSize = sizeof(void*) * s.height;
    const size_t palSize = s.usePal
        ? (512U << s.scale)
        : 0;

    const size_t tmpSize = s.lineSize * 10;

    const size_t required =
        fbSize +
        lineTableSize * count +
        palSize +
        tmpSize;

    // Initialize pointers
    s.fb0 = nullptr;
    s.fb1 = nullptr;

    s.fLine8 = nullptr;
    s.bLine8 = nullptr;

    s.fLine16 = nullptr;
    s.bLine16 = nullptr;

    s.pal = nullptr;
    s.tmpBuf = nullptr;

    // Release memory without double free
    auto freePair = [](auto& a, auto& b) {
        if (b && b != a) free(b);
        if (a) free(a);

        a = nullptr;
        b = nullptr;
    };

    // Release all allocated memory
    auto cleanup = [&]() {
        freePair(s.fb0, s.fb1);

        if (is8bit)
            freePair(s.fLine8, s.bLine8);
        else
            freePair(s.fLine16, s.bLine16);

        free(s.pal);
        free(s.tmpBuf);

        s.pal = nullptr;
        s.tmpBuf = nullptr;
    };

    // Check available SRAM
    auto canUseSRAM = [&](size_t size) -> bool {
        return
            heap_caps_get_free_size(SRAM_CAPS)
                >= size + SRAM_RESERVE &&
            heap_caps_get_largest_free_block(SRAM_CAPS)
                >= size;
    };

    // SRAM allocation with reserve protection
    auto allocSRAM = [&](size_t size,
                         size_t alignment = 4) -> void* {
        if (!canUseSRAM(size))
            return nullptr;

        void* ptr = heap_caps_aligned_alloc(
            alignment,
            size,
            SRAM_CAPS
        );

        if (ptr &&
            heap_caps_get_free_size(SRAM_CAPS) < SRAM_RESERVE) {
            free(ptr);
            return nullptr;
        }

        return ptr;
    };

    // PSRAM allocation
    auto allocPSRAM = [&](size_t size) -> void* {
        if (!hasPSRAM)
            return nullptr;

        return heap_caps_aligned_alloc(
            64,
            size,
            PSRAM_CAPS
        );
    };

    // SRAM priority, PSRAM fallback
    auto allocSafe = [&](size_t size) -> void* {
        void* ptr = allocSRAM(size);

        if (!ptr)
            ptr = allocPSRAM(size);

        return ptr;
    };

    // Allocate complete memory configuration
    auto allocateAll = [&](bool usePSRAM) -> bool {

        // Palette always in SRAM
        if (s.usePal) {
            s.pal = (uint16_t*)allocSRAM(palSize, 16);

            if (!s.pal)
                return false;
        }

        // Framebuffers
        s.fb0 = usePSRAM
            ? allocPSRAM(s.fullSize)
            : allocSRAM(s.fullSize);

        if (!s.fb0)
            return false;

        s.fb1 = s.dBuff
            ? (usePSRAM
                ? allocPSRAM(s.fullSize)
                : allocSRAM(s.fullSize))
            : s.fb0;

        if (!s.fb1)
            return false;

        // Auxiliary memory allocator
        auto allocAux = [&](size_t size) -> void* {
            return usePSRAM
                ? allocSafe(size)
                : allocSRAM(size);
        };

        // Line tables
        if (is8bit) {
            s.fLine8 = (uint8_t**)allocAux(lineTableSize);

            if (!s.fLine8)
                return false;

            s.bLine8 = s.dBuff
                ? (uint8_t**)allocAux(lineTableSize)
                : s.fLine8;

            if (!s.bLine8)
                return false;

        } else {
            s.fLine16 = (uint16_t**)allocAux(lineTableSize);

            if (!s.fLine16)
                return false;

            s.bLine16 = s.dBuff
                ? (uint16_t**)allocAux(lineTableSize)
                : s.fLine16;

            if (!s.bLine16)
                return false;
        }

        // Scroll buffer
        s.tmpBuf = allocAux(tmpSize);

        if (!s.tmpBuf)
            return false;

        return true;
    };

    // Memory information before allocation
    Serial.println("\n[VGA] Allocating memory");

    Serial.printf("[VGA] Required: %u bytes\n",
        (unsigned)required);

    Serial.printf("[VGA] PSRAM: %s\n",
        hasPSRAM ? "AVAILABLE" : "NOT AVAILABLE");

    // First attempt: everything in SRAM
    bool success = false;

    if (heap_caps_get_free_size(SRAM_CAPS)
            >= required + SRAM_RESERVE &&
        heap_caps_get_largest_free_block(SRAM_CAPS)
            >= s.fullSize) {

        Serial.println("[VGA] Trying SRAM");

        success = allocateAll(false);
    }

    // Second attempt: framebuffers in PSRAM
    if (!success) {
        cleanup();

        if (!hasPSRAM) {
            Serial.println(
                "[VGA] ERROR: Not enough SRAM, PSRAM unavailable"
            );

            return false;
        }

        Serial.println(
            "[VGA] Switching framebuffers to PSRAM"
        );

        success = allocateAll(true);

        if (!success) {
            cleanup();

            Serial.println(
                "[VGA] ERROR: Memory allocation failed"
            );

            return false;
        }
    }

    // Initialize palette
    if (s.usePal)
        loadPalDef();

    // Memory information
    Serial.println("\n========== VGA MEMORY ==========");

    Serial.printf("FB0:     %s\n", getMemoryType(s.fb0));
    Serial.printf("FB1:     %s\n", getMemoryType(s.fb1));

    if (is8bit) {
        Serial.printf("fLine8:  %s\n",
            getMemoryType(s.fLine8));

        Serial.printf("bLine8:  %s\n",
            getMemoryType(s.bLine8));
    } else {
        Serial.printf("fLine16: %s\n",
            getMemoryType(s.fLine16));

        Serial.printf("bLine16: %s\n",
            getMemoryType(s.bLine16));
    }

    Serial.printf("Palette: %s\n",
        s.pal ? getMemoryType(s.pal) : "DISABLED");

    Serial.printf("TMP:     %s\n",
        getMemoryType(s.tmpBuf));

    Serial.println("--------------------------------");

    Serial.printf("Required:     %u bytes\n",
        (unsigned)required);

    Serial.printf("SRAM reserve: %u bytes\n",
        (unsigned)SRAM_RESERVE);

    Serial.printf("Free SRAM:    %u bytes\n",
        (unsigned)heap_caps_get_free_size(SRAM_CAPS));

    Serial.printf("Max SRAM:     %u bytes\n",
        (unsigned)heap_caps_get_largest_free_block(SRAM_CAPS));

    Serial.printf("Free PSRAM:   %u bytes\n",
        (unsigned)heap_caps_get_free_size(PSRAM_CAPS));

    Serial.println("================================");

    memset(s.fb0, 0, s.fullSize);
    if (s.fb1) memset(s.fb1, 0, s.fullSize);
    
    return true;
}

/*
bool VGA_esp32::getMemory(){
    if (!PSRAM_OK) {
        Serial.println("\nPlease turn on [PSRAM]...");
        return false;
    }

    auto& s = _s;
    int lines = s.height;
    bool is8bit = (s.bpp == ColorDepth::BPP_8 || s.usePal);

    // Front buffer
    if (s.scale > 0){
        if (!(s.fb0 = allocateMemory(s.fullSize, false))) return false;
    } else {
        if (!(s.fb0 = allocateMemory(s.fullSize, true))) return false;
    }
    memset(s.fb0, 0, s.fullSize);

    if (is8bit) {
        s.fLine8 = (uint8_t**)malloc(sizeof(uint8_t*) * lines);
        if (!s.fLine8) return false;
    } else {
        s.fLine16 = (uint16_t**)malloc(sizeof(uint16_t*) * lines);
        if (!s.fLine16) return false;
    }

    // Back buffer
    if (s.dBuff){
        if (s.scale > 0){
            if (!(s.fb0 = allocateMemory(s.fullSize, false))) return false;
        } else {
            if (!(s.fb0 = allocateMemory(s.fullSize, true))) return false;
        }
        memset(s.fb1, 0, s.fullSize);

        if (is8bit) {            
            s.bLine8 = (uint8_t**)malloc(sizeof(uint8_t*) * lines);
            if (!s.bLine8) return false;
        } else {
            s.bLine16 = (uint16_t**)malloc(sizeof(uint16_t*) * lines);
            if (!s.bLine16) return false;
        }
    } else {
        s.fb1 = s.fb0;
    }

    // Palette
    if (s.usePal){
        size_t size = (256 << s.scale) * sizeof(uint16_t);                
        if (!(s.pal = (uint16_t*)malloc(size))) return false;
        Serial.println(size);
        loadPalDef();
    }

    s.tmpBuf = malloc(s.lineSize * 10);
    if (!s.tmpBuf) return false;

    return true;
}
*/
void VGA_esp32::setBufferAddr(){
    bool is8bit = (_s.bpp == ColorDepth::BPP_8 || _s.usePal);

    // FRONT
    if (is8bit){
        uint8_t* src = (uint8_t*)_s.fb0;

        for (int y = 0; y < _s.height; y++){
            _s.fLine8[y] = src;
            src += _s.width;
        }
    } else {
        uint16_t* src = (uint16_t*)_s.fb0;

        for (int y = 0; y < _s.height; y++){
            _s.fLine16[y] = src;
            src += _s.width;
        }
    }

    // BACK
    if (_s.dBuff){
        if (is8bit)        {
            uint8_t* src = (uint8_t*)_s.fb1;

            for (int y = 0; y < _s.height; y++){
                _s.bLine8[y] = src;
                src += _s.width;
            }
        } else {
            uint16_t* src = (uint16_t*)_s.fb1;

            for (int y = 0; y < _s.height; y++){
                _s.bLine16[y] = src;
                src += _s.width;
            }
        }
    } else {
        _s.bLine8  = _s.fLine8;
        _s.bLine16 = _s.fLine16;
    }
}

int VGA_esp32::optimal_bounce_buffer_px() {
    struct BounceConfig {
        uint16_t width;
        uint16_t height;
        uint16_t bpp8;
        uint16_t bpp16;
    };

    static constexpr BounceConfig configs[] = {
        // Width Height  BPP_8  BPP_16
        {  512,   384,   16384, 16384 },
        {  640,   350,   16000, 16000 },
        {  640,   400,   25600, 25600 },
        {  640,   480,   30720, 15360 },
        {  720,   400,   14400, 14400 },
        {  768,   576,   18432, 18432 },
        {  800,   600,   16000, 16000 },
        { 1024,   768,   49152, 49152 }
    };

    int res = 0;
    const bool is16bit = _s.usePal || _s.bpp == ColorDepth::BPP_16;

    // Find optimal bounce buffer size
    for (const auto& cfg : configs) {
        if (cfg.width  == _m.hRes && cfg.height == _m.vRes) {
            res = is16bit ? cfg.bpp16 : cfg.bpp8;
            break;
        }
    }

    // Default for unknown resolutions
    if (!res) { res = _m.hRes << 3; }

    _sp.lastPos     = _m.hRes * _m.vRes - res;
    _sp.shift       = (_s.bpp == ColorDepth::BPP_16 ? 1 : 0);
    _sp.lines       = (res / _m.hRes) >> _s.scale;
    _sp.pixels      = _m.hRes >> 3;
    _sp.copyBytes   = _m.hRes << _sp.shift;
    _sp.copyBytes2x = _sp.copyBytes << 1;
    _sp.copyBytes4x = _sp.copyBytes << 2;
    _sp.skip        = (_m.hRes >> 2) << _sp.shift;

    Serial.printf("[VGA] Bounce: %d pixels, %d bytes, %d lines\n", res, res << 1, (int)_sp.lines);

    return res;
}

bool VGA_esp32::setRGBPanel(){
    panel_config = {};
    auto& p = panel_config;

    //Timing
    p.clk_src                       = LCD_CLK_SRC_DEFAULT;
    p.timings.pclk_hz               = _m.pclk_hz;
    p.timings.h_res                 = _m.hRes;
    p.timings.v_res                 = _m.vRes;

    p.timings.hsync_pulse_width     = _m.hSync;
    p.timings.hsync_back_porch      = _m.hBack;
    p.timings.hsync_front_porch     = _m.hFront;
    p.timings.flags.hsync_idle_low  = (_m.hPol == 1) ^ 1;

    p.timings.vsync_pulse_width     = _m.vSync;
    p.timings.vsync_back_porch      = _m.vBack;
    p.timings.vsync_front_porch     = _m.vFront;
    p.timings.flags.vsync_idle_low  = (_m.vPol == 1) ^ 1;
    
    p.timings.flags.de_idle_high    = true;
    p.timings.flags.pclk_active_neg = true;
    p.timings.flags.pclk_idle_high  = true;

    //Panel config
    p.data_width             = (_s.usePal || _s.bpp == ColorDepth::BPP_16) ? 16 : 8;        
    p.bits_per_pixel         = p.data_width;   
    p.num_fbs                = 0;

    p.bounce_buffer_size_px  = optimal_bounce_buffer_px();
    p.sram_trans_align       = 4;
    p.psram_trans_align      = 32;

    //Pins config
    if (_s.usePal || _s.bpp == ColorDepth::BPP_16){
        // B0..B4
        for (int i = 0; i < 5; i++)
            panel_config.data_gpio_nums[i] = _p.b[i];

        // G0..G5
        for (int i = 0; i < 6; i++)
            panel_config.data_gpio_nums[5 + i] = _p.g[i];

        // R0..R4
        for (int i = 0; i < 5; i++)
            panel_config.data_gpio_nums[11 + i] = _p.r[i];
    } else {
        panel_config.data_gpio_nums[0] = _p.b[3];
        panel_config.data_gpio_nums[1] = _p.b[4];
        panel_config.data_gpio_nums[2] = _p.g[3];
        panel_config.data_gpio_nums[3] = _p.g[4];
        panel_config.data_gpio_nums[4] = _p.g[5];
        panel_config.data_gpio_nums[5] = _p.r[2];
        panel_config.data_gpio_nums[6] = _p.r[3];
        panel_config.data_gpio_nums[7] = _p.r[4];
    }
    panel_config.hsync_gpio_num = _p.h;
    panel_config.vsync_gpio_num = _p.v;
    panel_config.de_gpio_num = -1;
    panel_config.pclk_gpio_num = -1; //??
    panel_config.disp_gpio_num = -1;

    //Flags
    panel_config.flags.disp_active_low = true;
    panel_config.flags.refresh_on_demand = false;
    panel_config.flags.fb_in_psram = false;
    panel_config.flags.double_fb = false;
    panel_config.flags.no_fb = true;
    panel_config.flags.bb_invalidate_cache = false;
    
    esp_err_t err = esp_lcd_new_rgb_panel(&panel_config, &panel_handle);
    if (err != ESP_OK) {
        Serial.printf("esp_lcd_new_rgb_panel error: %d\n", err);
        return false;
    }

    Serial.println("RGB Panel set...Ok");
    return true;
}

void VGA_esp32::regCallBack(){
    esp_lcd_rgb_panel_event_callbacks_t cb = {
        .on_color_trans_done = nullptr,
        .on_vsync            = on_vsync,
        .on_bounce_empty = (_s.usePal ? on_bounce_empty_pal : on_bounce_empty),           
        .on_frame_buf_complete = nullptr
    };

    ESP_ERROR_CHECK(esp_lcd_rgb_panel_register_event_callbacks(panel_handle, &cb, this)); 
    Serial.println("Registered callBacks...Ok"); 
}

bool VGA_esp32::initPanel(){
    err = esp_lcd_panel_reset(panel_handle);
    if (err != ESP_OK) {
        Serial.printf("ERROR: Failed to reset panel: %s\n", esp_err_to_name(err));
        return false;
    }

    err = esp_lcd_panel_init(panel_handle);
    if (err != ESP_OK) {
        Serial.printf("ERROR: Failed to init panel: %s\n", esp_err_to_name(err));
        return false;
    }

    Serial.println("Init panel complete...Ok");
    return true;
}

bool VGA_esp32::regSemaphore(){
    _sem_vsync_end = xSemaphoreCreateBinary();
    _sem_gui_ready = xSemaphoreCreateBinary();

    if (!_sem_vsync_end || !_sem_gui_ready){
        Serial.println("Error: Semaphores init fail.");
        return (_semInited = false);
    }

    Serial.println("Registered semaphores...Ok");
    return (_semInited = true);
}

extern void initPalHigh(const uint16_t* pal);

void VGA_esp32::loadPalDef() {
    if (!_s.pal) return;

    switch (_s.scale) {
        case 0: {
            memcpy(_s.pal, RGB332_TO_RGB565,
                sizeof(RGB332_TO_RGB565));

            initPalHigh(_s.pal);

            break;
        }

        case 1: {
            uint32_t* pal = (uint32_t*)_s.pal;

            for (int i = 0; i < 256; i++) {
                uint32_t col = RGB332_TO_RGB565[i];
                *pal++ = col | (col << 16);
            }
            break;
        }

        case 2: {
            uint64_t* pal = (uint64_t*)_s.pal;

            for (int i = 0; i < 256; i++) {
                uint32_t col = RGB332_TO_RGB565[i];
                col |= col << 16;

                *pal++ = (uint64_t)col |
                         ((uint64_t)col << 32);
            }
            break;
        }
    }

Serial.printf("Palette address: %p\n", (void*)_s.pal);

Serial.printf("Palette size: %u bytes\n",
              512U << _s.scale);

Serial.printf("Palette aligned: %s\n",
              ((uintptr_t)_s.pal & 15) == 0
              ? "YES" : "NO");    
}

