/* Ensure INLINE is defined before vba-next port.h uses it */
#ifndef INLINE
#define INLINE inline
#endif

/* ARMCC (Keil MDK) compatibility: GCC inline asm clobber syntax not supported.
 * Single-core Cortex-M7 has no SMT, so SPIN_HINT is a no-op. */
#if defined(__ARMCC_VERSION) || defined(__CC_ARM)
#undef SPIN_HINT
#define SPIN_HINT() ((void)0)
#endif

/* Redirect to vba/ subfolder */
#include "vba/port.h"
