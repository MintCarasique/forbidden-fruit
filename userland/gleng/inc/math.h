#ifndef GX_MATH
#define GX_MATH
double floor(double),ceil(double),fabs(double),sqrt(double),pow(double,double),sin(double),cos(double),tan(double),asin(double),acos(double),atan(double),atan2(double,double),exp(double),log(double),log10(double),log2(double),fmod(double,double),ldexp(double,int),frexp(double,int*),modf(double,double*),sinh(double),cosh(double),tanh(double),asinh(double),acosh(double),atanh(double),rint(double);
float floorf(float),ceilf(float),fabsf(float),sqrtf(float),powf(float,float),sinf(float),cosf(float),tanf(float),fmodf(float,float),expf(float),logf(float),log2f(float),frexpf(float,int*),ldexpf(float,int),exp2f(float),asinf(float),acosf(float),atanf(float),atan2f(float,float),rintf(float);
#define HUGE_VAL __builtin_huge_val()
#define INFINITY __builtin_inff()
#define NAN __builtin_nanf("")
#define isnan(x) __builtin_isnan(x)
#define isinf(x) __builtin_isinf(x)
#define isfinite(x) __builtin_isfinite(x)
#define signbit(x) __builtin_signbit(x)
#define M_PI 3.14159265358979323846
#endif
