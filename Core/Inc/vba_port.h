#ifndef VBA_PORT_H
#define VBA_PORT_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "vba_config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -- SDRAM heap allocator (bump allocator) -- */
void sdram_heap_init(void);
void *sdram_alloc(size_t size, size_t alignment);

/* -- LTDC framebuffer -- */
extern volatile uint32_t fb_back;  /* back buffer address for double-buffering */

/* GBA frame rendered to pix buffer, this function copies+pixes to LTDC */
void vba_render_frame(uint16_t *pix);

/* Touch -> GBA joypad mapping */
void vba_touch_to_joypad(void);

/* Init emulator core and allocate all buffers (rom, workRAM, etc.) */
int vba_emu_init(void);

/* After emulator init, finalize ROM loading */
void vba_emu_rom_loaded(int size);

/* Run one frame of emulation */
void vba_emu_frame(void);

/* Load ROM from SD card via FATFS */
int vba_load_rom_from_sd(const char *path, uint8_t **rom_out, uint32_t *size_out);

/* Save/Load game save data (libretro_save_buf) to/from SD card */
void vba_save_load(const char *path);
void vba_save_store(const char *path);

/* Re-copy HLE BIOS myROM to bios buffer after allocation (see gba.c) */
void CPUInstallHLEBios(void);

#ifdef __cplusplus
}
#endif

#endif /* VBA_PORT_H */
