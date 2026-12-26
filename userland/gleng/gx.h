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
struct gx_stats { unsigned kicks, tex, direct, tex_kib, tex_us, draw_us, mem, mem_kib, mem_us, again, freed, free_us; };
extern struct gx_stats gx_stats;                                             /* since the start; written by the drawing thread */
#define GX_DRAWN 24
/* The sync records of what was drawn to and has not been dealt with; which: 0 = by the driver for OpenGL ES 2.0, 1 = by the one for 1.1 */
int gx_drawn(int which, const void **to, unsigned *stamp, int *all);
void gx_drawn_done(int which, const void *sync, unsigned stamp);             /* off the list, unless it was drawn to again */
int gx_es2_test(void);                                                       /* number of wrong points: what gx_more.h adds; needs gx_gl_test's success */
int gx_es1_test(void);                                                       /* the same for OpenGL ES 1.1 */
extern int gx_careful;                                                       /* 1 = look for an error after every GL call, not once a frame */
/* pthread_getspecific without the call: iOS keeps the values of a thread in an array of words behind TPIDRURO */
static inline void *gx_mine(unsigned long key)
{
	unsigned t;
	__asm__("mrc p15, 0, %0, c13, c0, 3" : "=r" (t));
	return ((void **) (t & ~3u))[key];
}
int gx_eagl_pixel_format(void **pf);                                         /* 1 = there is one: iOS draws with us */
#endif
