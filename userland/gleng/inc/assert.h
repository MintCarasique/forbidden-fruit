#ifndef GX_ASSERT
#define GX_ASSERT
void abort(void) __attribute__((noreturn));
#ifdef NDEBUG
#define assert(e) ((void)0)
#else
#define assert(e) ((e)?(void)0:abort())
#endif
#endif
