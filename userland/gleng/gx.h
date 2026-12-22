/* GLENGINE internals (D-043) */
#ifndef GX_H
#define GX_H
#include "galaxys_gx_abi.h"
void gx_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));    /* one line in the kernel log */
int gx_fd(void);                                                            /* /dev/gx, open for good; < 0: none */
int gx_self_test(int level);                                                /* 0 = everything right */
int gx_gl_test(int clean_up_always);                                                       /* number of wrong points, 0 = right */
void gx_upload_test(void);                                                   /* sets gx_cpu_upload */
extern int gx_cpu_upload;                                                   /* new contexts: 1 = the CPU writes textures, 0 = the GPU copies them */
int gx_eagl_pixel_format(void **pf);                                         /* 1 = there is one: iOS draws with us */
#endif
