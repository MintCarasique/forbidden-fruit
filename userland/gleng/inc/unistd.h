#ifndef GX_UNISTD
#define GX_UNISTD
#include <stddef.h>
int close(int),usleep(unsigned),getpagesize(void),unlink(const char*),access(const char*,int),isatty(int); pid_t getpid(void),fork(void); void _exit(int) __attribute__((noreturn)); ssize_t read(int,void*,size_t),write(int,const void*,size_t); unsigned sleep(unsigned); off_t lseek(int,off_t,int); long sysconf(int);
#define _SC_PAGESIZE 29
#endif
