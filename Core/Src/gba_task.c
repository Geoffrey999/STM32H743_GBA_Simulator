/* GBA Emulator FreeRTOS task
 * Initializes VBA Next core, loads ROM from SD card, runs emulation loop.
 * Handles game save persistence to SD card.
 */

#include "vba_port.h"
#include "vba_config.h"
#include "gba.h"
#include "fatfs.h"
#include "cmsis_os.h"
#include <string.h>
#include <stdio.h>

/* emulator's ROM buffer (allocated by CPUSetupBuffers inside vba_emu_init) */
extern uint8_t *rom;

/* Dirty flag from memory.c — set when game writes to FLASH/SRAM/EEPROM */
extern volatile bool save_dirty;

/* ------------------------------------------------------------------ */
/*  Main GBA emulator task                                             */
/* ------------------------------------------------------------------ */

void StartGbaEmulator(void *argument)
{
    FATFS fs;
    FIL fil;
    UINT bytes_read;
    uint32_t rom_size;
    FRESULT res;

    (void)argument;
		__HAL_RCC_D2SRAM1_CLK_ENABLE();
		__HAL_RCC_D2SRAM2_CLK_ENABLE();
		__HAL_RCC_D2SRAM3_CLK_ENABLE();
    /* Give other tasks time to initialize */
    osDelay(100);

    /* Mount SD card */
    printf("[VBA] Mounting SD...\n");
    res = f_mount(&fs, "0:", 1);
    if (res != FR_OK) {
        printf("[VBA] SD mount failed: %d\n", res);
        while (1) osDelay(1000);
    }

    /* Open ROM file to get size */
    res = f_open(&fil, "pkm.gba", FA_READ);
    if (res != FR_OK) {
        printf("[VBA] Cannot open gba file: %d\n", res);
        f_mount(NULL, "0:", 0);
        while (1) osDelay(1000);
    }
    rom_size = f_size(&fil);
    printf("[VBA] ROM file size: %lu bytes\n", (unsigned long)rom_size);

    /* Initialize emulator — allocates all internal buffers (24MB rom, etc.) */
    printf("[VBA] Initializing emulator...\n");
    if (vba_emu_init() != 0) {
        printf("[VBA] Emulator init failed\n");
        f_close(&fil);
        f_mount(NULL, "0:", 0);
        while (1) osDelay(1000);
    }

    /* Read ROM directly into emulator's pre-allocated rom buffer */
    /* (avoids double-allocation of a separate temp buffer) */
    res = f_read(&fil, rom, rom_size, &bytes_read);
    f_close(&fil);

    if (res != FR_OK || bytes_read != rom_size) {
        printf("[VBA] ROM read failed: %d\n", res);
        f_mount(NULL, "0:", 0);
        while (1) osDelay(1000);
    }
    printf("[VBA] Loaded game (%lu bytes)\n", (unsigned long)rom_size);

    /* Finalize ROM loading — sets romSize, runs CPULoadRomGeneric */
    vba_emu_rom_loaded(rom_size);

    /* Reset CPU now that ROM data is in place so ARM_PREFETCH reads valid instructions */
    CPUReset();

    /* Load game save data (FLASH/SRAM/EEPROM) from SD card if present */
    vba_save_load("pkm.sav");

    printf("[VBA] Running...\n");

    /* Emulation loop — debounced save to SD on game writes.
     *
     * Game save operations span multiple frames (FLASH command sequences,
     * EEPROM bit-banging).  We debounce: each write resets a 2-second
     * timer; the SD write fires only after the game has stopped writing
     * for 2 seconds.  This guarantees one SD write per logical save,
     * no matter how many individual byte writes the game does. */
    uint32_t save_debounce = 0;

    while (1) {
        vba_emu_frame();

        if (save_dirty) {
            save_debounce = 180;   /* ~2s at 60fps — reset on any save write */
            save_dirty = false;
        }

        if (save_debounce > 0) {
            save_debounce--;
            if (save_debounce == 0)
                vba_save_store("pkm.sav");
        }
				osDelay(1);
    }
}
