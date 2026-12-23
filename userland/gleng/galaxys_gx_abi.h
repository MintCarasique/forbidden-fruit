/*
 * /dev/gx (D-043, patch 0093): how the GL plugin reaches the GPU driver in the kernel. Used by both sides;
 * tools/build-kernel.sh copies it next to bsd/kern/galaxys_gx.c.
 */
#ifndef GALAXYS_GX_ABI_H
#define GALAXYS_GX_ABI_H

struct gx_bridge {              /* one call of the PowerVR services bridge (PVRSRV_BRIDGE_PACKAGE) */
	unsigned int id;            /* bridge function number */
	unsigned int in, in_size;   /* user address of the parameters, bytes */
	unsigned int out, out_size;
	unsigned int services;      /* kernel services handle, 0 for "connect" */
};

struct gx_map {                 /* map the memory behind a services handle into this process, uncached */
	unsigned int services, handle;
	unsigned int addr;          /* result: the first byte of the block */
	unsigned int size;          /* result: bytes mapped, whole pages */
	unsigned int refs;          /* result: how often this process has mapped it now */
};

struct gx_info {
	unsigned int gpu;           /* 1: the GPU runs and takes calls */
	unsigned int test;          /* 1: this process should run the self-test (answered once per boot) */
	unsigned int level;         /* boot-arg galaxys_gl */
};

struct gx_pte {                 /* the page table entry of an address in this process (0: not mapped yet) */
	unsigned int addr, pte;
};

struct gx_fence {               /* 0109: the display waits for the renders into a surface, up to the last one begun */
	unsigned int services, sync;    /* handle of the surface's sync object */
	unsigned int surface;           /* IOSurface id */
};                              /* EBUSY: not a surface of the display, or no room: the caller has to wait itself */

struct gx_shrink {              /* D-061: a frame buffer of 640x960 holds 480x720 from now on, rows of 1920 bytes */
	unsigned int surface;           /* IOSurface id */
	unsigned int now;               /* 0: would it be possible? 1: do it. The GPU must have finished with it */
};                              /* EBUSY, EINVAL: not (yet); no error for one that is small already */

/* Darwin's _IOWR/_IO, spelled out: the DDK's headers use the same names for something else */
#define GX_IOWR(n, t) (0xC0000000u | ((unsigned int)sizeof(t) << 16) | ('G' << 8) | (n))
#define GX_IO(n)      (0x20000000u | ('G' << 8) | (n))
#define GXIOC_BRIDGE GX_IOWR(1, struct gx_bridge)
#define GXIOC_MAP    GX_IOWR(2, struct gx_map)
#define GXIOC_UNMAP  GX_IOWR(3, struct gx_map)
#define GXIOC_INFO   GX_IOWR(4, struct gx_info)
#define GXIOC_PTE    GX_IOWR(5, struct gx_pte)
#define GXIOC_OPEN   GX_IO(6)   /* a services connection of this process begins ... */
#define GXIOC_CLOSE  GX_IO(7)   /* ... and ends; the end of the process ends all of them */
#define GXIOC_REPORT GX_IO(8)   /* the state of the GPU goes to the kernel log (0094) */
#define GXIOC_FENCE  GX_IOWR(9, struct gx_fence)
#define GXIOC_SHRINK GX_IOWR(10, struct gx_shrink)
#endif
