#ifndef __LIBRETRO_STREAMS_FILE_STREAM_H__
#define __LIBRETRO_STREAMS_FILE_STREAM_H__

/* Stub - file streams not used in LOAD_FROM_MEMORY mode */
#include <stdint.h>
#include <stddef.h>

typedef struct RFILE RFILE;

enum {
    RETRO_VFS_FILE_ACCESS_READ = 1,
    RETRO_VFS_FILE_ACCESS_HINT_NONE = 0
};

#endif
