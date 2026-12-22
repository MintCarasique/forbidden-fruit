#ifndef GX_MMAN
#define GX_MMAN
#include <stddef.h>
void *mmap(void*,size_t,int,int,int,off_t); int munmap(void*,size_t);
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_SHARED 1
#define MAP_PRIVATE 2
#define MAP_FAILED ((void*)-1)
#endif
