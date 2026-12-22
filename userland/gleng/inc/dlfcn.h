void*dlopen(const char*,int);void*dlsym(void*,const char*);int dlclose(void*);const char*dlerror(void);
#define RTLD_NOW 2
#define RTLD_GLOBAL 8
#define RTLD_LAZY 1
#define RTLD_DEFAULT ((void *) -2)
