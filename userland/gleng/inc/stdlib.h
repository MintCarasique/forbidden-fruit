#ifndef GX_STDLIB
#define GX_STDLIB
#include <stddef.h>
#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define RAND_MAX 0x7fffffff
void *malloc(size_t),*calloc(size_t,size_t),*realloc(void*,size_t); void free(void*); void abort(void) __attribute__((noreturn)); void exit(int) __attribute__((noreturn));
long labs(long); int atoi(const char*); double atof(const char*),strtod(const char*,char**); long strtol(const char*,char**,int); unsigned long strtoul(const char*,char**,int); int abs(int),rand(void),atexit(void(*)(void)); void srand(unsigned); char *getenv(const char*);
void qsort(void*,size_t,size_t,int(*)(const void*,const void*)); void *bsearch(const void*,const void*,size_t,size_t,int(*)(const void*,const void*)); int posix_memalign(void**,size_t,size_t); int system(const char*); const char *getprogname(void);
#ifdef GX_POOL	/* the GL driver: large blocks are kept and used again (gx_services.c) */
void *gx_malloc(size_t); void gx_free(void*);
#define malloc gx_malloc
#define free gx_free
#endif
#endif
