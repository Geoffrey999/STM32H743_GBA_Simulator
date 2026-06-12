/* Thread stub - threaded renderer stripped from this H743 port */
#ifndef __THREAD_H__
#define __THREAD_H__

#define THREAD_PRIORITY_HIGHEST  1
#define THREAD_PRIORITY_HIGH     2
#define THREAD_PRIORITY_NORMAL   3
#define THREAD_PRIORITY_LOW      4
#define THREAD_PRIORITY_LOWEST   5

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void* thread_t;

/* Stubs - only compiled if THREADED_RENDERER is 1 (it's not) */
#ifdef THREADED_RENDERER
typedef void(*threadfunc_t)(void*);
static inline thread_t thread_get() { return 0; }
static inline thread_t thread_run(threadfunc_t func, void* p, int priority)
    { (void)func; (void)p; (void)priority; return 0; }
static inline void thread_sleep(int ms) { (void)ms; }
static inline void thread_set_priority(thread_t id, int priority)
    { (void)id; (void)priority; }
#endif

#ifdef __cplusplus
}
#endif

#endif
