#ifndef GX_FCNTL
#define GX_FCNTL
#include <stddef.h>
int open(const char*,int,...),fcntl(int,int,...);
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_CREAT 0x200
#define O_TRUNC 0x400
#define F_SETFD 2
#define FD_CLOEXEC 1
#endif
