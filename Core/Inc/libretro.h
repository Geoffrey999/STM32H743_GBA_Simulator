#ifndef __LIBRETRO_RETRO_H__
#define __LIBRETRO_RETRO_H__

/* Minimal retro types stub for VBA Next core compilation.
 * Only defines what gba.c/memory.c reference. */

#include <stdint.h>
#include <stddef.h>

enum retro_pixel_format {
    RETRO_PIXEL_FORMAT_0RGB1555 = 0,
    RETRO_PIXEL_FORMAT_RGB565,
    RETRO_PIXEL_FORMAT_XRGB8888,
    RETRO_PIXEL_FORMAT_UNKNOWN
};

#endif
