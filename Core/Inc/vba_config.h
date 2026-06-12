#ifndef VBA_CONFIG_H
#define VBA_CONFIG_H

/* ============================================================
 * Port configuration for VBA Next on STM32H743
 * Core features only: display via LTDC, control via touch
 * Stripped: sound, cheats, motion sensor, threaded renderer
 * ============================================================ */

/* -- Feature flags (match Makefile.common defines) -- */
//#define FRONTEND_SUPPORTS_RGB565   1     /* pix buffer is RGB565 */
#define USE_CHEATS                 0     /* No cheat support */
#define USE_TWEAKS                 1     /* Performance tweaks */
#define USE_FRAME_SKIP             1     /* Allow frameskip */
#define THREADED_RENDERER          0     /* Single-thread only */
#define USE_THREADED_RENDERER      0
#define USE_MOTION_SENSOR          0     /* No motion sensor */
#define LOAD_FROM_MEMORY           1     /* Load ROM from memory buffer */
#define HAVE_HLE_BIOS              1     /* Use HLE BIOS (no BIOS file) */

/* -- Compiler hints -- */
#define INLINE inline

/* ARMCC (Keil) doesn't support GCC __attribute__((always_inline)) */
/* FORCE_INLINE will fall back to INLINE via port.h */
#define FORCE_INLINE INLINE

/* Platform identification - used by SPIN_HINT() in port.h */
/* ARMCC defines __ARMCC_VERSION, and port.h uses defined(__arm__) */
#define __arm__ 1

/* Pixel format macros are defined by vba/port.h when FRONTEND_SUPPORTS_RGB565 is set */

/* -- Memory configuration -- */
#define SDRAM_BASE      0xC0000000

/* Each LTDC framebuffer: 800x480 RGB565 = 768,000 bytes */
#define FB_SIZE         0x000C0000  /* 768KB per buffer */

/* Double buffer: LTDC reads from one, DMA2D renders to the other */
#define FB_ADDR0        SDRAM_BASE              /* 0xC0000000, front buffer initially */
#define FB_ADDR1        (SDRAM_BASE + FB_SIZE)  /* 0xC00C0000, back buffer initially */

/* Total framebuffer reservation: 1.5MB for both buffers */
#define FB_TOTAL        (2 * FB_SIZE)            /* 0x00180000 */

/* Save buffer (FLASH + EEPROM) placed in SDRAM between framebuffers and heap */
#define SAVE_BUF_ADDR   (SDRAM_BASE + FB_TOTAL)  /* 0xC0180000 */
#define SAVE_BUF_SIZE   0x00020000               /* 128KB */

/* Emulator heap starts after both framebuffers and save buffer */
#define EMU_HEAP_ADDR   (SDRAM_BASE + FB_TOTAL + SAVE_BUF_SIZE)  /* 0xC01A0000 */
#define EMU_HEAP_SIZE   (0x02000000 - FB_TOTAL - SAVE_BUF_SIZE)  /* ~30.4MB */

/* -- Display parameters -- */
#define GBA_SCREEN_W    240
#define GBA_SCREEN_H    160
#define GBA_PITCH_W    256           /* PIX_BUFFER_SCREEN_WIDTH */
#define LCD_W           800
#define LCD_H           480
#define SCALE_FACTOR    1             /* 1:1 output, 240x160 centered in 800x480 */
#define BORDER_LEFT     ((LCD_W - GBA_SCREEN_W * SCALE_FACTOR) / 2)  /* 280 */
#define BORDER_TOP      ((LCD_H - GBA_SCREEN_H * SCALE_FACTOR) / 2)  /* 160 */

/* -- Touch button layout zones (800x480) -- */
#define TOUCH_ZONE_L_X1    0
#define TOUCH_ZONE_L_X2    100
#define TOUCH_ZONE_L_Y1    0
#define TOUCH_ZONE_L_Y2    50

#define TOUCH_ZONE_R_X1    700
#define TOUCH_ZONE_R_X2    800
#define TOUCH_ZONE_R_Y1    0
#define TOUCH_ZONE_R_Y2    50

#define TOUCH_DPAD_X1      10
#define TOUCH_DPAD_X2      190
#define TOUCH_DPAD_Y1      280
#define TOUCH_DPAD_Y2      460

#define TOUCH_AB_X1        610
#define TOUCH_AB_X2        790
#define TOUCH_AB_Y1        330
#define TOUCH_AB_Y2        420

#define TOUCH_START_X1     410
#define TOUCH_START_X2     500
#define TOUCH_START_Y1     450
#define TOUCH_START_Y2     480

#define TOUCH_SELECT_X1    300
#define TOUCH_SELECT_X2    390
#define TOUCH_SELECT_Y1    450
#define TOUCH_SELECT_Y2    480

/* -- GBA joypad bit definitions (match gba.c) -- */
#define GBA_JOY_A       (1 << 0)
#define GBA_JOY_B       (1 << 1)
#define GBA_JOY_SELECT  (1 << 2)
#define GBA_JOY_START   (1 << 3)
#define GBA_JOY_RIGHT   (1 << 4)
#define GBA_JOY_LEFT    (1 << 5)
#define GBA_JOY_UP      (1 << 6)
#define GBA_JOY_DOWN    (1 << 7)
#define GBA_JOY_R       (1 << 8)
#define GBA_JOY_L       (1 << 9)

#endif /* VBA_CONFIG_H */
