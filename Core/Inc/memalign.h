#ifndef __LIBRETRO_MEMALIGN_H__
#define __LIBRETRO_MEMALIGN_H__

#include <stdlib.h>

/* Memory allocation from SDRAM heap.
 * vba_port.c implements these using a simple bump allocator in SDRAM. */
void *memalign_alloc_aligned(size_t size);
void memalign_free(void *ptr);

#endif
