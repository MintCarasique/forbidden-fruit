#ifndef GX_STDDEF
#define GX_STDDEF
typedef __SIZE_TYPE__ size_t; typedef __PTRDIFF_TYPE__ ptrdiff_t; typedef __WCHAR_TYPE__ wchar_t; typedef long ssize_t; typedef long long off_t; typedef unsigned short mode_t; typedef int pid_t;
#ifndef NULL
#define NULL ((void*)0)
#endif
#define offsetof(t,m) __builtin_offsetof(t,m)
#endif
