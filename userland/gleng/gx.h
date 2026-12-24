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
extern int gx_pool;                                                         /* 1 = memory that the GL driver gives back is kept and used again */
extern int gx_direct;                                                       /* 1 = textures are copied once, straight to where the GPU reads them */
extern int gx_small;                                                        /* 1 = the frame buffers of iOS hold 480x720, the size of the panel (D-061) */
extern int gx_large_h;                                                      /* rows of iOS's screen: 960, or 1064 with galaxys_tall=1 (D-074) */
extern int gx_windows;                                                      /* 1 = an application: it draws to windows (D-062) */
extern unsigned gx_pool_bytes;                                               /* how much of it at most */
extern unsigned gx_lag;                                                      /* what one frame gives back is free this many frames later: 1, or 2 if the next one is prepared while the GPU draws */
extern unsigned gx_frame;                                                    /* frames so far; the GPU has finished all but the last gx_lag - 1 */
struct gx_stats { unsigned tex, direct, tex_kib, tex_us, draw_us, mem, mem_kib, mem_us, again, freed, free_us; };
extern struct gx_stats gx_stats;                                             /* since the start; written by the drawing thread */
int gx_eagl_pixel_format(void **pf);                                         /* 1 = there is one: iOS draws with us */
#endif
