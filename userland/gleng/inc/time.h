#ifndef GX_TIME
#define GX_TIME
#include <stddef.h>
typedef long time_t; typedef unsigned long clock_t; struct timespec{time_t tv_sec;long tv_nsec;}; struct tm{int tm_sec,tm_min,tm_hour,tm_mday,tm_mon,tm_year,tm_wday,tm_yday,tm_isdst;long tm_gmtoff;char*tm_zone;};
time_t time(time_t*); clock_t clock(void); int nanosleep(const struct timespec*,struct timespec*); struct tm*localtime(const time_t*); char*ctime(const time_t*),*asctime(const struct tm*); 
#define CLOCKS_PER_SEC 1000000
#endif
