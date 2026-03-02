#ifndef __AUTO_INIT_PORT_H__
#define __AUTO_INIT_PORT_H__
#include <stdarg.h>
#define SECTION(x)                  __attribute__((section(x)))
#define RT_UNUSED                   __attribute__((unused))
#define RT_USED                     __attribute__((used))
#define ALIGN(n)                    __attribute__((aligned(n)))

#define RT_WEAK                     __attribute__((weak))
#define rt_inline                   static __inline


void rt_components_init(void);
typedef int (*init_fn_t)(void);

#define INIT_EXPORT(fn, level) \
    RT_USED const init_fn_t __rt_init_##fn SECTION(".rti_fn." level) = fn


/* board init routines will be called in board_init() function */
#define INIT_BOARD_EXPORT(fn)           INIT_EXPORT(fn, "1")

/* pre/device/component/env/app init routines will be called in init_thread */
/* components pre-initialization (pure software initilization) */
#define INIT_PREV_EXPORT(fn)            INIT_EXPORT(fn, "2")
/* device initialization */
#define INIT_DEVICE_EXPORT(fn)          INIT_EXPORT(fn, "3")
/* components initialization (dfs, lwip, ...) */
#define INIT_COMPONENT_EXPORT(fn)       INIT_EXPORT(fn, "4")
/* environment initialization (mount disk, ...) */
#define INIT_ENV_EXPORT(fn)             INIT_EXPORT(fn, "5")
/* appliation initialization (rtgui application etc ...) */
#define INIT_APP_EXPORT(fn)             INIT_EXPORT(fn, "6")

#endif