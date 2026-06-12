#ifndef __LIBRETRO_BOOLEAN_H__
#define __LIBRETRO_BOOLEAN_H__

#include <stdint.h>

#ifndef __cplusplus
#if defined(_MSC_VER) && _MSC_VER < 1800
typedef int bool;
#define true 1
#define false 0
#else
#include <stdbool.h>
#endif
#endif

#endif
