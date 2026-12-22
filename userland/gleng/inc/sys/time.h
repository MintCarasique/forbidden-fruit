#ifndef GX_SYSTIME
#define GX_SYSTIME
#include <time.h>
struct timeval{long tv_sec;int tv_usec;}; int gettimeofday(struct timeval*,void*);
#endif
