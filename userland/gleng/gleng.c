/*
 * GLENGINE: our replacement for OpenGLES.framework/GLEngine.bundle/GLEngine (D-043, docs/hw/gpu-gles.md).
 * The kernel writes it to /private/var/GLENGINE and points OpenGLES.framework at it (patch 0092).
 *
 * Steps 1 and 2: the plugin loads, says so in the kernel log and offers no pixel format. eagl_init then fails as it does
 * with Apple's GLEngine on this hardware, no EAGLContext can be created and iOS keeps its software renderer. When the
 * DDK is there (GX_DDK, see tools/build-gleng.sh), the first process runs a self-test against the GPU.
 */
#include <stdio.h>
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

static int talk, tries;

/* eagl_init: called first; services = the IOAcceleratorES io_service_t list, n = its length */
EXPORT void gliInitializeLibrary(void *services, void *flags, int n, void *unused, unsigned options)
{
    struct gx_info info;
    memset(&info, 0, sizeof(info));
    if (gx_fd() >= 0) ioctl(gx_fd(), GXIOC_INFO, &info);
    talk = tries++ == 0;
    if (talk) dlopen("/private/var/GLENGINE", RTLD_LAZY);   /* once more: OpenGLES.framework unloads us after every failed try */
    if (talk) gx_log("GLENGINE loaded, %d accelerator service(s), options %#x, GPU %s", n, options, info.gpu ? "ready" : "not available");
#if defined(GX_DDK)
    if (info.test) {
        int bad = gx_self_test(info.level);
        gx_log("self-test %s", bad ? "FAILED" : "passed");
        if (!bad || (info.level & 4)) gx_gl_test(info.level & 8);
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
    if (talk) gx_log("no GL yet: the software renderer stays");
    return GLI_NO_PIXEL_FORMAT;
}

/* Not reached while there is no pixel format, but eagl_init refuses a plugin that lacks one of them. */
#define STUB(name) EXPORT int name(void) { gx_log(#name " called without a context"); return GLI_NO_CONTEXT; }
STUB(gliDestroyPixelFormat)
STUB(gliQueryRendererInfo)
STUB(gliDestroyRendererInfo)
STUB(gliCreateContext)
STUB(gliCreateContextWithShared)
STUB(gliDestroyContext)
STUB(gliAttachDrawable)
STUB(gliAttachDrawableWithOptions)
STUB(gliSetInteger)
STUB(gliGetInteger)
STUB(gliGetAttribute)
STUB(gliSetAttribute)
STUB(gliCopyAttributes)
STUB(gliBindViewES)
STUB(gliPresentViewES)
