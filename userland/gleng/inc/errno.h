#ifndef GX_ERRNO
#define GX_ERRNO
int *__error(void);
#define errno (*__error())
#define EINTR 4
#define EIO 5
#define ENOMEM 12
#define EACCES 13
#define EFAULT 14
#define EBUSY 16
#define EINVAL 22
#define EAGAIN 35
#define ETIMEDOUT 60
#endif
