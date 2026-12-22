#ifndef GX_SETJMP
#define GX_SETJMP
typedef int jmp_buf[28]; int setjmp(jmp_buf) __attribute__((returns_twice)); void longjmp(jmp_buf,int) __attribute__((noreturn));
#endif
