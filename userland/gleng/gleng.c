/*
 * GLENGINE: our replacement for OpenGLES.framework/GLEngine.bundle/GLEngine (D-043, docs/hw/gpu-gles.md).
 * The kernel writes it to /private/var/GLENGINE and points OpenGLES.framework at it (patch 0092).
 *
 * The plugin loads and says so in the kernel log. When the DDK is there (GX_DDK, see tools/build-gleng.sh), the first
 * process runs a self-test against the GPU. With boot-arg galaxys_gl bit 16 backboardd gets OpenGL ES 2.0 (gx_eagl.c) and
 * draws the UI with it. With bit 2048 applications get it too (D-058, D-062). Everybody else is offered no pixel format: eagl_init
 * then fails as it does with Apple's GLEngine on this hardware, no EAGLContext can be created and the software renderer stays.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dlfcn.h>
#include <sys/ioctl.h>
#include "gx.h"

#define EXPORT __attribute__((visibility("default")))

#if !defined(GX_DDK)    /* else in gx_services.c */
int gx_fd(void)
{
    static int fd = -1;
    if (fd < 0) fd = open("/dev/gx", O_RDWR);
    return fd;
}

/* One line for the kernel log; the device adds the process name and pid. */
void gx_log(const char *fmt, ...)
{
    char s[160];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(s, sizeof(s), fmt, ap);
    va_end(ap);
    if (gx_fd() >= 0) write(gx_fd(), s, n < (int)sizeof(s) ? n : (int)sizeof(s) - 1);
}
#endif

static int talk, tries, level;

/* 1: backboardd, which draws the screen. 2: an application. 0: anybody else, daemons for example. */
static int gl_role(void)
{
    static int role = -1;
    if (role < 0) {
        char path[1024];
        unsigned size = sizeof(path);
        int (*get)(char *, unsigned *) = (int (*)(char *, unsigned *)) dlsym(RTLD_DEFAULT, "_NSGetExecutablePath");
        role = !strcmp(getprogname(), "backboardd") ? 1 :
               get && !get(path, &size) && strstr(path, "/Applications/") ? 2 : 0;
    }
    return role;
}

/* Boot-arg galaxys_gl bit 128, for QEMU: backboardd plays system sounds, to test mediaserverd and the audio driver (0103). */
static void *sound_test(void *unused)
{
    void *lib;
    void (*play)(unsigned);
    usleep(60 * 1000000);
    lib = dlopen("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox", RTLD_LAZY);
    play = lib ? (void (*)(unsigned)) dlsym(lib, "AudioServicesPlaySystemSound") : 0;
    gx_log("sound test: %s", play ? "ready" : "no AudioToolbox");
    for (int i = 0; play && i < 12; ++i) {
        gx_log("sound test %d", i);
        play(i & 1 ? 1101 : 1100);      /* unlock, lock */
        gx_log("sound test %d: back", i);
        usleep((i < 6 ? 5000 : 500) * 1000);
    }
    return 0;
}

/* eagl_init: called first; services = the IOAcceleratorES io_service_t list, n = its length */
EXPORT void gliInitializeLibrary(void *services, void *flags, int n, void *unused, unsigned options)
{
    struct gx_info info;
    memset(&info, 0, sizeof(info));
    if (gx_fd() >= 0) ioctl(gx_fd(), GXIOC_INFO, &info);
    level = info.level;
    talk = tries++ == 0;
    if (talk) dlopen("/private/var/GLENGINE", RTLD_LAZY);   /* once more: OpenGLES.framework unloads us after every failed try */
    if (talk) gx_log("GLENGINE loaded, %d accelerator service(s), options %#x, GPU %s, gliInitializeLibrary at %p", n, options,
                     info.gpu ? "ready" : "not available", (void *) gliInitializeLibrary);
    if (talk && (level & 128) && !strcmp(getprogname(), "backboardd")) {
        static void *thread;
        int (*create)(void **, const void *, void *(*)(void *), void *) = dlsym(RTLD_DEFAULT, "pthread_create");
        if (create) create(&thread, 0, sound_test, 0);
    }
#if defined(GX_DDK)
    gx_cpu_upload = !(level & 64);
    gx_pool = !(level & 256);
    gx_direct = !(level & 512);
    gx_careful = !!(level & 16384);
    gx_small = gl_role() == 1 && (level & 4096);
    if (level & 8192) gx_large_h = 1064;                /* set by the kernel for galaxys_tall=1, D-074 */
    gx_windows = gl_role() == 2;
    if (gl_role() != 1) gx_pool_bytes = 4u << 20;
    gx_lag = level & 1024 || gl_role() != 1 ? 1 : 2;    /* only the display knows of renders that are not finished */
    if (info.test && (level & 1)) {
        int bad = gx_self_test(info.level);
        gx_log("self-test %s", bad ? "FAILED" : "passed");
        if (!bad || (info.level & 4)) bad = gx_gl_test(info.level & 8);
        if (!bad || (info.level & 4)) {
            gx_es2_test();
            gx_es1_test();
        }
        if ((info.level & 32) && (!bad || (info.level & 4))) gx_upload_test(); /* 15 s on the phone */
    }
#endif
}
EXPORT void gliTerminateLibrary(void) {}

/* eagl_init goes on only if this returns non-zero; the numbers are not used there */
EXPORT int gliGetVersion(int *major, int *minor, int *gpu)
{
    *major = 1; *minor = 0; *gpu = 0;
    return 1;
}

#define GLI_NO_PIXEL_FORMAT 10002   /* kCGLBadPixelFormat */
#define GLI_NO_CONTEXT      10004   /* kCGLBadContext */
EXPORT int gliChoosePixelFormat(void **pf, const int *attribs)
{
    *pf = 0;
#if defined(GX_DDK)
    int role = gl_role();
    if (((role == 1 && (level & 16)) || (role == 2 && (level & 2048))) && gx_eagl_pixel_format(pf)) {
        gx_log("OpenGL ES 2.0 and 1.1 offered to %s", role == 1 ? "iOS" : "the application");
        return 0;
    }
#endif
    if (talk) gx_log("no GL yet: the software renderer stays");
    return GLI_NO_PIXEL_FORMAT;
}

/* Not reached while there is no pixel format, but eagl_init refuses a plugin that lacks one of them. */
#define STUB(name) EXPORT int name(void) { gx_log(#name " called without a context"); return GLI_NO_CONTEXT; }
EXPORT int gliDestroyPixelFormat(void *pf) { free(pf); return 0; }
STUB(gliQueryRendererInfo)
STUB(gliDestroyRendererInfo)
STUB(gliCreateContext)
#if !defined(GX_DDK)    /* else in gx_eagl.c */
STUB(gliCreateContextWithShared)
STUB(gliDestroyContext)
STUB(gliSetInteger)
STUB(gliGetInteger)
STUB(gliBindViewES)
STUB(gliPresentViewES)
#endif
STUB(gliAttachDrawable)
STUB(gliAttachDrawableWithOptions)
STUB(gliGetAttribute)
STUB(gliSetAttribute)
STUB(gliCopyAttributes)
