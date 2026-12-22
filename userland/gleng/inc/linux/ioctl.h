/* The DDK numbers its bridge calls with Linux's _IOWR. The kernel side of this port counts plainly (patches/sgx/0001). */
#ifndef GX_IOCTL
#define GX_IOCTL
#define _IOWR(g,n,t) (n)
#define _IOW(g,n,t) (n)
#define _IOR(g,n,t) (n)
#define _IO(g,n) (n)
#define _IOC_NR(n) (n)
int ioctl(int, unsigned long, ...);
#endif
