/* VBA Next port layer for STM32H743
 * Implements: systemDrawScreen, systemReadJoypads, systemMessage, memory alloc
 * Display: LTDC (800x480 RGB565)
 * Input:   GT911 touch (800x480)
 */

#include "vba_port.h"
#include "vba_config.h"
#include "touch_800x480.h"
#include "ltdc.h"
#include "dma2d.h"
#include "dwt.h"
#include "gpio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdbool.h>
#include "fatfs.h"
#include "sound.h"

/* VBA Next core headers */
#include "system.h"
#include "gba.h"
#include "globals.h"
#include "memory.h"

/* Forward declarations */
extern bool has_frame;

/* From gba.c */
extern int CPULoadRomAlloc(void);
extern void CPULoadRomFinalize(int size);

/* Save buffer for flash/EEPROM placed in SDRAM at SAVE_BUF_ADDR.
 * Referenced as extern in memory.c (flashSaveMemory / eepromData). */
uint8_t libretro_save_buf[SAVE_BUF_SIZE] __attribute__((section(".bss.ARM.__at_0xC0180000")));

/* ============================================================
 * SDRAM bump allocator for emulator memory
 * ============================================================ */

/* Emulator heap starts at EMU_HEAP_ADDR in SDRAM (after LTDC framebuffer) */
#define EMU_HEAP_START  ((uint8_t *)EMU_HEAP_ADDR)
static volatile uint32_t emu_heap_used = 0;

void sdram_heap_init(void)
{
    emu_heap_used = 0;
}

void *sdram_alloc(size_t size, size_t alignment)
{
    uint32_t offset = emu_heap_used;
    if (alignment) {
        offset = (offset + alignment - 1) & ~(alignment - 1);
    }
    if (offset + size > EMU_HEAP_SIZE) {
        return NULL;
    }
    emu_heap_used = offset + size;
    return EMU_HEAP_START + offset;
}

/* ============================================================
 * Internal SRAM bump allocators
 * D2 SRAM (SRAM1+SRAM2+SRAM3): 0x30000000, 288KB
 *   - workRAM (256KB) and internalRAM (32KB)
 * AXI SRAM free space after .data/.bss: ~227KB
 *   - vram, pix, bios, paletteRAM, oam, ioMem
 * ============================================================ */

#define D2_SRAM_BASE    0x30000000
#define D2_SRAM_SIZE    0x00048000  /* 288KB */
static uint32_t d2_sram_used = 0;

static void *d2_sram_alloc(size_t size, size_t alignment)
{
    uint32_t offset = d2_sram_used;
    if (alignment) {
        offset = (offset + alignment - 1) & ~(alignment - 1);
    }
    if (offset + size > D2_SRAM_SIZE) {
        return NULL;
    }
    d2_sram_used = offset + size;
    return (void *)(D2_SRAM_BASE + offset);
}

#define DTCM_RAM_BASE    0x20000000
#define DTCM_RAM_SIZE    0x00020000  /* 288KB */
static uint32_t dtcm_ram_used = 0;

static void *dtcm_ram_alloc(size_t size, size_t alignment)
{
    uint32_t offset = dtcm_ram_used;
    if (alignment) {
        offset = (offset + alignment - 1) & ~(alignment - 1);
    }
    if (offset + size > DTCM_RAM_SIZE) {
        return NULL;
    }
    dtcm_ram_used = offset + size;
    return (void *)(DTCM_RAM_BASE + offset);
}

/* AXI SRAM free area starts after .data/.bss (Image$$RW_IRAM2$$ZI$$Limit) */
extern uint32_t Image$$RW_IRAM2$$ZI$$Limit;
#define AXI_SRAM_BASE    0x24000000
#define AXI_SRAM_SIZE    0x00080000
static uint32_t axi_sram_used = 0;
static uint32_t axi_sram_base = 0;
static uint32_t axi_sram_pool_size = 0;

static void *axi_sram_alloc(size_t size, size_t alignment)
{
    if (!axi_sram_base) {
        axi_sram_base = (uint32_t)&Image$$RW_IRAM2$$ZI$$Limit;
        uint32_t region_end = AXI_SRAM_BASE + AXI_SRAM_SIZE;
        if (axi_sram_base < AXI_SRAM_BASE || axi_sram_base >= region_end)
            return NULL;
        axi_sram_pool_size = region_end - axi_sram_base;
    }
    uint32_t offset = axi_sram_used;
    if (alignment) {
        offset = (offset + alignment - 1) & ~(alignment - 1);
    }
    if (offset + size > axi_sram_pool_size) {
        return NULL;
    }
    axi_sram_used = offset + size;
    return (void *)(axi_sram_base + offset);
}

/* memalign stubs called by vba-next core */
void *memalign_alloc_aligned(size_t size)
{
    /* ROM (24MB) -> SDRAM */
    if (size >= 0x100000)
        return sdram_alloc(size, 32);

    /* workRAM (256KB) and internalRAM (32KB) -> D2 SRAM (fastest) */
    if (size == 0x40000 || size == 0x8000)
        return d2_sram_alloc(size, 32);

//		if (size == 0x20000)
//			return dtcm_ram_alloc(size, 32);
    /* Everything else -> AXI SRAM */
    void *p = axi_sram_alloc(size, 32);
    if (p) return p;

    /* Fallback to SDRAM */
//    return sdram_alloc(size, 32);
}

void memalign_free(void *ptr)
{
    (void)ptr; /* bump allocator - no free */
}

/* ============================================================
 * system.h implementations (called from gba.c)
 * ============================================================ */
static int display_counter = 0;
void systemDrawScreen(void)
{
    extern uint16_t *pix;  /* defined in gba.c */
    extern uint8_t *ioMem; /* defined in gba.c (non-static) */

    /* FPS counter — print every ~1 second */
    static uint32_t frame_count = 0;
    static uint32_t last_tick = 0;
    frame_count++;
    uint32_t now = HAL_GetTick();
    if (now - last_tick >= 1000) {
        printf("[VBA] %lu FPS\n", frame_count);
        frame_count = 0;
        last_tick = now;
    }

    /* Signal VBlank to the game by setting bit 0 of the soft-VBlank flag.
     * This game polls *(uint16_t*)(internalRAM + 0x2B54) waiting for bit 0.
     * Real GBA: VBlank interrupt handler writes this; our HLE BIOS doesn't
     * dispatch interrupts, so we set it directly on every frame. */
    extern uint8_t *internalRAM;
    if (internalRAM)
        *(volatile uint16_t *)(internalRAM + 0x2B54) |= 0x0001;
		display_counter++;
//     if (display_counter >= 2) {          // 每 2 个模拟帧输出一次
//         display_counter = 0;
//         vba_render_frame(pix);
//     }
    vba_render_frame(pix);
    has_frame = 1;
}

bool systemReadJoypads(void)
{
    vba_touch_to_joypad();
    return true;
}

uint32_t systemGetClock(void)
{
    /* Return approximate CPU clock in Hz (used for timing) */
    return 480000000; /* H743 at 480MHz */
}

void systemMessage(const char *fmt, ...)
{
    /* Debug output via ITM/SWO or USART */
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    printf("[VBA] %s\n", buf);
}

/* ============================================================
 * LTDC rendering: GBA pix buffer (240x160 RGB565) ->
 *                 LTDC framebuffer (800x480 RGB565)
 *
 * Uses DMA2D hardware accelerator for both clearing the
 * framebuffer (R2M fill) and the pixel copy
 * (M2M_PFC: RGB565 -> RGB565).  This eliminates the
 * tearing/ghosting caused by CPU writes to non-cacheable
 * SDRAM competing with LTDC scanout.
 * ============================================================ */

/* ---- DMA2D register-level helpers (H743 variant) ---- */

/*
 * DMA2D register layout on STM32H7 (CR bits differ from F4/7):
 *   CR:   START=bit0, SUSP=bit1, ABORT=bit2, LOM=bit6, MODE=bits16-18
 *   ISR:  TEIF=bit0, TCIF=bit1
 *   IFCR: CTEIF=bit0, CTCIF=bit1
 *   NLR:  NL=bits0-15, PL=bits16-29
 */

/* Spin until any in-flight DMA2D transfer completes, then
 * clear the completion flag.  If a transfer-error flag is set
 * (configuration issue, bus fault) we clear it and keep waiting
 * for the TC flag — there is no useful recovery path. */
static inline void dma2d_wait_idle(void)
{
    /* Only poll if a transfer is actually in progress (START bit set).
     * On first call there is no prior transfer, so TCIF is 0 and would
     * never become 1, hanging the loop forever. */
    if (DMA2D->CR & DMA2D_CR_START) {
        while (!(DMA2D->ISR & DMA2D_ISR_TCIF)) {
            if (DMA2D->ISR & DMA2D_ISR_TEIF)
                DMA2D->IFCR = DMA2D_IFCR_CTEIF;
        }
    }
    /* Clear any stale flags so next wait is clean */
    DMA2D->IFCR = DMA2D_IFCR_CTCIF | DMA2D_IFCR_CTEIF;
}

/* Fill an RGB565 framebuffer region with a solid colour
 * using DMA2D R2M (register-to-memory) mode. */
static void dma2d_fill_rgb565(uint32_t dst, uint16_t color,
                             uint16_t w, uint16_t h, uint16_t stride)
{
    dma2d_wait_idle();                /* ensure DMA2D is free */

    DMA2D->CR     = DMA2D_R2M;              /* R2M mode */
    DMA2D->OPFCCR = DMA2D_OUTPUT_RGB565;    /* RGB565 output */
    DMA2D->OCOLR  = color;                  /* fill colour */
    DMA2D->OMAR   = dst;                    /* destination address */
    DMA2D->OOR    = stride - w;             /* output line offset (pixels) */
    DMA2D->NLR    = ((uint32_t)(w) << 16) | (h);
    DMA2D->CR    |= DMA2D_CR_START;         /* go */

    dma2d_wait_idle();
}

/* Copy a rectangular region using DMA2D M2M_PFC mode.
 * Both source and destination are RGB565 (pass-through PFC).
 *  src      – pointer to source RGB565 pixels
 *  dst      – output RGB565 address
 *  w, h     – region dimensions
 *  src_stride – source row pitch in pixels
 *  dst_stride – destination row pitch in pixels */
static void dma2d_copy_rgb565(const uint16_t *src,
                                       uint32_t dst,
                                       uint16_t w, uint16_t h,
                                       uint16_t src_stride,
                                       uint16_t dst_stride)
{
    dma2d_wait_idle();

    /* M2M with PFC, LOM=0 (offsets in pixels) */
    DMA2D->CR     = DMA2D_M2M_PFC;

    /* Foreground = source (RGB565) */
    DMA2D->FGMAR  = (uint32_t)src;
    DMA2D->FGOR   = src_stride - w;         /* gap = 256 - 240 = 16 pixels */
    DMA2D->FGPFCCR= DMA2D_INPUT_ARGB1555         /* CM=2 (RGB565) */
                  | (0xFFUL << 24);          /* ALPHA=0xFF (opaquify) */

    /* Output = destination (RGB565) */
    DMA2D->OMAR   = dst;
    DMA2D->OOR    = dst_stride - w;         /* gap = 800 - 240 = 560 pixels */
    DMA2D->OPFCCR = DMA2D_OUTPUT_RGB565;    /* RGB565 output */

    DMA2D->NLR    = ((uint32_t)(w) << 16) | (h);
    DMA2D->CR    |= DMA2D_CR_START;

    dma2d_wait_idle();
}

void draw_buttons(uint32_t addr)
{
		/* Draw individual virtual-button overlays — one colour per button.
		* The D-pad and A/B zones are subdivided to match the touch-to-joypad
		* mapping logic.  None of these rectangles overlap the GBA screen
		* area (280,160)-(520,320). */
		/* L (top-left)      — Red    */  dma2d_fill_rgb565(addr + (uint32_t)(TOUCH_ZONE_L_Y1 * LCD_W + TOUCH_ZONE_L_X1) * 2, 0x8410, TOUCH_ZONE_L_X2 - TOUCH_ZONE_L_X1, TOUCH_ZONE_L_Y2 - TOUCH_ZONE_L_Y1, LCD_W);
		/* R (top-right)     — Blue   */  dma2d_fill_rgb565(addr + (uint32_t)(TOUCH_ZONE_R_Y1 * LCD_W + TOUCH_ZONE_R_X1) * 2, 0x8410, TOUCH_ZONE_R_X2 - TOUCH_ZONE_R_X1, TOUCH_ZONE_R_Y2 - TOUCH_ZONE_R_Y1, LCD_W);

		/* D-pad: cross layout, centre at (100, 370) */
		/* UP               — Cyan   */  dma2d_fill_rgb565(addr + (uint32_t)(280 * LCD_W +  55) * 2, 0x8410,  90,  85, LCD_W);
		/* DOWN             — Green  */  dma2d_fill_rgb565(addr + (uint32_t)(375 * LCD_W +  55) * 2, 0x8410,  90,  85, LCD_W);
		/* LEFT             — Yellow */  dma2d_fill_rgb565(addr + (uint32_t)(325 * LCD_W +  10) * 2, 0x8410,  85,  90, LCD_W);
		/* RIGHT            — Orange */  dma2d_fill_rgb565(addr + (uint32_t)(325 * LCD_W + 105) * 2, 0x8410,  85,  90, LCD_W);

		/* A/B row (lower-right): split at centre */
		/* B (left half)    — Pink   */  dma2d_fill_rgb565(addr + (uint32_t)(TOUCH_AB_Y1 * LCD_W + TOUCH_AB_X1) * 2, 0xCE59, (TOUCH_AB_X2 - TOUCH_AB_X1) / 2, TOUCH_AB_Y2 - TOUCH_AB_Y1, LCD_W);
		/* A (right half)   — Purple */  dma2d_fill_rgb565(addr + (uint32_t)(TOUCH_AB_Y1 * LCD_W + (TOUCH_AB_X1 + TOUCH_AB_X2) / 2) * 2, 0x8410, (TOUCH_AB_X2 - TOUCH_AB_X1) / 2, TOUCH_AB_Y2 - TOUCH_AB_Y1, LCD_W);

		/* SELECT — White */ dma2d_fill_rgb565(addr + (uint32_t)(TOUCH_SELECT_Y1 * LCD_W + TOUCH_SELECT_X1) * 2, 0xCE59, TOUCH_SELECT_X2 - TOUCH_SELECT_X1, TOUCH_SELECT_Y2 - TOUCH_SELECT_Y1, LCD_W);
		/* START  — Gray  */ dma2d_fill_rgb565(addr + (uint32_t)(TOUCH_START_Y1 * LCD_W + TOUCH_START_X1) * 2, 0x8410, TOUCH_START_X2 - TOUCH_START_X1, TOUCH_START_Y2 - TOUCH_START_Y1, LCD_W);
}
/* ---- public render entry point (double-buffered) ---- */

void vba_render_frame(uint16_t *pix)
{
    static uint32_t fb_front = FB_ADDR0;
    static uint32_t fb_back  = FB_ADDR1;
    static int fb_inited = 0;
    uint32_t dst;
    uint32_t tmp;

    /* First call: clear both buffers so no garbage appears on screen */
    if (!fb_inited) {
        dma2d_fill_rgb565(FB_ADDR0, 0x0000, LCD_W, LCD_H, LCD_W);
        dma2d_fill_rgb565(FB_ADDR1, 0x0000, LCD_W, LCD_H, LCD_W);
				draw_buttons(FB_ADDR0);
				draw_buttons(FB_ADDR1);
        fb_inited = 1;
    }

    /* Before writing to the back buffer (which was the front buffer last frame),
     * check that the LTDC has actually latched our previous buffer-switch request.
     * If SRCR_VBR is still set, the last VBlank hasn't happened yet and the LTDC
     * may still be scanning out the buffer we're about to overwrite — wait for it.
     *
     * At typical emulation speeds (15-30 FPS, 33-66ms between frames) the display
     * VBlank (every ~11-17ms) has long passed, so we rarely wait.  The poll is a
     * safety net so frameskip bursts never corrupt the display. */
    if (LTDC->SRCR & LTDC_SRCR_VBR) {
        while (LTDC->SRCR & LTDC_SRCR_VBR);
    }

    if (pix) {
        /* 1. Flush D-Cache so DMA2D sees the GBA's pixel data */
        SCB_CleanDCache_by_Addr((uint32_t *)pix,
                                GBA_SCREEN_H * GBA_PITCH_W * sizeof(uint16_t));

        /* 2. Copy GBA pix buffer (RGB565) to the centre of the back buffer */
        dst = fb_back + (uint32_t)(BORDER_TOP * LCD_W + BORDER_LEFT) * 2;
        dma2d_copy_rgb565(pix, dst,
                                   GBA_SCREEN_W, GBA_SCREEN_H,
                                   GBA_PITCH_W, LCD_W);
    }



    /* 3. Submit buffer to LTDC — it will latch at the next VBlank. */
    LTDC_Layer1->CFBAR = fb_back;
    LTDC->SRCR = LTDC_SRCR_VBR;

    /* 4. Swap pointers: the submitted buffer becomes the new front,
     *    the old front becomes the back (and will only be written to
     *    once the VBR check above confirms it's safe). */
    tmp = fb_front;
    fb_front = fb_back;
    fb_back  = tmp;
}

/* ============================================================
 * Touch -> GBA joypad mapping
 * Maps GT911 touch coordinates to GBA button bits
 * ============================================================ */

extern uint64_t joy;  /* defined in gba.c, global joypad state */
extern volatile TouchStructure touchInfo;

/* Helper: is point inside a rectangle? */
static inline int pt_in_rect(int px, int py, int x1, int y1, int x2, int y2)
{
    return (px >= x1 && px < x2 && py >= y1 && py < y2);
}

void vba_touch_to_joypad(void)
{
    uint64_t j = 0;
    int i;

    if (!touchInfo.flag || touchInfo.num == 0) {
        joy = j;
        return;
    }

    for (i = 0; i < touchInfo.num && i < TOUCH_MAX; i++) {
        int tx = touchInfo.x[i];
        int ty = touchInfo.y[i];

        /* L / R shoulder buttons (top-left / top-right corners) */
        if (pt_in_rect(tx, ty, TOUCH_ZONE_L_X1, TOUCH_ZONE_L_Y1, TOUCH_ZONE_L_X2, TOUCH_ZONE_L_Y2))
            j |= GBA_JOY_L;
        if (pt_in_rect(tx, ty, TOUCH_ZONE_R_X1, TOUCH_ZONE_R_Y1, TOUCH_ZONE_R_X2, TOUCH_ZONE_R_Y2))
            j |= GBA_JOY_R;

        /* D-pad (lower-left area) */
        if (pt_in_rect(tx, ty, TOUCH_DPAD_X1, TOUCH_DPAD_Y1, TOUCH_DPAD_X2, TOUCH_DPAD_Y2)) {
            int cx = (TOUCH_DPAD_X1 + TOUCH_DPAD_X2) / 2;  /* center X */
            int cy = (TOUCH_DPAD_Y1 + TOUCH_DPAD_Y2) / 2;  /* center Y */
            int dx = tx - cx;
            int dy = ty - cy;

            if (abs(dx) > abs(dy)) {
                /* Horizontal */
                if (dx < 0) j |= GBA_JOY_LEFT;
                else        j |= GBA_JOY_RIGHT;
            } else {
                /* Vertical */
                if (dy < 0) j |= GBA_JOY_UP;
                else        j |= GBA_JOY_DOWN;
            }
        }

        /* A / B buttons (lower-right area) */
        if (pt_in_rect(tx, ty, TOUCH_AB_X1, TOUCH_AB_Y1, TOUCH_AB_X2, TOUCH_AB_Y2)) {
            int cx = (TOUCH_AB_X1 + TOUCH_AB_X2) / 2;
            int cy = (TOUCH_AB_Y1 + TOUCH_AB_Y2) / 2;
            if (tx < cx) j |= GBA_JOY_B;    /* left side = B */
            else         j |= GBA_JOY_A;    /* right side = A */
        }

        /* Start / Select (bottom-center) */
        if (pt_in_rect(tx, ty, TOUCH_SELECT_X1, TOUCH_SELECT_Y1, TOUCH_SELECT_X2, TOUCH_SELECT_Y2))
            j |= GBA_JOY_SELECT;
        if (pt_in_rect(tx, ty, TOUCH_START_X1, TOUCH_START_Y1, TOUCH_START_X2, TOUCH_START_Y2))
            j |= GBA_JOY_START;

        /* Print first touch point for debugging */

//        if (pt_in_rect(tx, ty, TOUCH_ZONE_L_X1, TOUCH_ZONE_L_Y1, TOUCH_ZONE_L_X2, TOUCH_ZONE_L_Y2)) printf("L");
//        if (pt_in_rect(tx, ty, TOUCH_ZONE_R_X1, TOUCH_ZONE_R_Y1, TOUCH_ZONE_R_X2, TOUCH_ZONE_R_Y2)) printf("R");
//        if (pt_in_rect(tx, ty, TOUCH_DPAD_X1, TOUCH_DPAD_Y1, TOUCH_DPAD_X2, TOUCH_DPAD_Y2)) printf("DPAD");
//        if (pt_in_rect(tx, ty, TOUCH_AB_X1, TOUCH_AB_Y1, TOUCH_AB_X2, TOUCH_AB_Y2)) printf("AB");
//        if (pt_in_rect(tx, ty, TOUCH_START_X1, TOUCH_START_Y1, TOUCH_START_X2, TOUCH_START_Y2)) printf("START");
//        if (pt_in_rect(tx, ty, TOUCH_SELECT_X1, TOUCH_SELECT_Y1, TOUCH_SELECT_X2, TOUCH_SELECT_Y2)) printf("SELECT");

    }

    joy = j;
}

/* ============================================================
 * GBA emulator initialization
 * ============================================================ */

int vba_emu_init(void)
{
    sdram_heap_init();

    /* CPUInit writes to rom/bios which are NULL at this point. On the H743
     * address 0 maps to the Flash alias and writes silently succeed without
     * modifying Flash, so passing NULL is harmless. After CPULoadRomAlloc
     * the real buffers are allocated and the pre-NULL writes are re-done
     * inside CPUReset() and/or the first ARM_PREFETCH at 0x08000000. */
    CPUInit(NULL, false);

    /* Enable RTC if needed */
    enableRtc = false;

    /* Allocate all internal buffers (rom, workRAM, bios, etc.) */
    if (!CPULoadRomAlloc()) {
        return -1;
    }

    /* CPUReset() is called AFTER ROM is loaded to ensure ARM_PREFETCH
     * reads valid ROM data instead of stale zeros from the cleared buffer. */

    /* Re-copy HLE BIOS to the real bios buffer (CPUInit's copy went to
     * NULL bios and was lost; CPUSetupBuffers only 0x01-fills it) */
    CPUInstallHLEBios();

    /* Enable frameskip: skip per-scanline rendering every other frame.
     * This roughly doubles emulation speed for render-bound games at
     * the cost of half the visual updates. */
    SetFrameskip(0);

    return 0;
}

void vba_emu_rom_loaded(int size)
{
    CPULoadRomFinalize(size);
}

void vba_emu_frame(void)
{
    /* This matches the libretro retro_run flow */
    extern bool has_frame;
    extern void UpdateJoypad(void);

    

    /* Read touch input and convert to GBA joypad state BEFORE UpdateJoypad
     * writes it to the GBA IO registers.  systemReadJoypads() -> vba_touch_to_joypad()
     * updates the global 'joy' variable that UpdateJoypad() and CPULoop() consume. */
    systemReadJoypads();


    has_frame = 0;
    UpdateJoypad();

    do {
        CPULoop();
    } while (!has_frame);


}

/* ============================================================
 * has_frame - set by systemDrawScreen, cleared by vba_emu_frame
 * ============================================================ */
bool has_frame = 0;

/* ============================================================
 * ROM loading from SD card via FATFS
 * ============================================================ */

int vba_load_rom_from_sd(const char *path, uint8_t **rom_out, uint32_t *size_out)
{
    /* Requires FATFS to be mounted. ROM buffer allocated from SDRAM heap.
     * Simple implementation: read entire file into a buffer. */

    extern uint8_t *rom;   /* from gba.c - already allocated in CPUSetupBuffers */

    /* File size and reading handled by FATFS */
    /* User needs to implement file reading from SD card.
     * For now, rom is assumed to be pre-loaded. */

    if (rom_out) *rom_out = rom;
    if (size_out) *size_out = 0x2000000; /* max, actual size unknown */

    return 0;
}

/* ============================================================
 * SD card save/load for game saves (FLASH/SRAM/EEPROM)
 * ============================================================ */

void vba_save_load(const char *path)
{
    FIL fil;
    UINT bytes_read;
    FRESULT res;

    res = f_open(&fil, path, FA_READ);
    if (res != FR_OK) {
        printf("[VBA] No save file '%s' (%d), starting fresh\n", path, res);
        return;
    }

    res = f_read(&fil, libretro_save_buf, SAVE_BUF_SIZE, &bytes_read);
    f_close(&fil);

    if (res == FR_OK)
        printf("[VBA] Loaded save '%s' (%lu bytes)\n", path, (unsigned long)bytes_read);
    else
        printf("[VBA] Failed to load save '%s': %d\n", path, res);
}

void vba_save_store(const char *path)
{
    FIL fil;
    UINT bytes_written;
    FRESULT res;

    res = f_open(&fil, path, FA_CREATE_ALWAYS | FA_WRITE);
    if (res != FR_OK) {
        printf("[VBA] Cannot create save '%s': %d\n", path, res);
        return;
    }

    res = f_write(&fil, libretro_save_buf, SAVE_BUF_SIZE, &bytes_written);
    f_close(&fil);

    if (res == FR_OK && bytes_written == SAVE_BUF_SIZE)
        printf("[VBA] Saved '%s' (%lu bytes)\n", path, (unsigned long)bytes_written);
    else
        printf("[VBA] Failed to save '%s': %d\n", path, res);
}

/* ============================================================
 * Sound stub implementations
 * ============================================================ */

int SOUND_CLOCK_TICKS = 512;
int soundTicks = 512;

void soundSetVolume(float unused) { (void)unused; }
void soundPause(void) {}
void soundResume(void) {}
void soundSetSampleRate(long sampleRate) { (void)sampleRate; }
void soundReset(void) {}
void soundCleanUp(void) {}
void soundEvent_u8(int gb_addr, uint32_t addr, uint8_t data) { (void)gb_addr; (void)addr; (void)data; }
void soundEvent_u16(uint32_t addr, uint16_t data) { (void)addr; (void)data; }
void soundTimerOverflow(int which) { (void)which; }
void process_sound_tick_fn(void) {}
void soundSaveGameMem(uint8_t **data) { (void)data; }
void soundReadGameMem(const uint8_t **data, int version) { (void)data; (void)version; }
void systemOnWriteDataToSoundBuffer(int16_t *finalWave, int length) { (void)finalWave; (void)length; }
