/*
 * GLENGINE: our replacement for OpenGLES.framework/GLEngine.bundle/GLEngine (D-043, docs/hw/gpu-gles.md).
 * The kernel writes it to /private/var/GLENGINE and points OpenGLES.framework at it (patch 0092).
 *
 * Step 1: the plugin loads, says so in the kernel log and offers no pixel format. eagl_init then fails as it does with
 * Apple's GLEngine on this hardware, no EAGLContext can be created and iOS keeps its software renderer.
 */
typedef __SIZE_TYPE__ size_t;
int open(const char *, int, ...);
long write(int, const void *, size_t);
int close(int);
int snprintf(char *, size_t, const char *, ...);

#define EXPORT __attribute__((visibility("default")))

/* One line for the kernel log; the device adds the process name and pid. */
static void gx_log(const char *fmt, int a, int b)
{
    char s[160];
    int n = snprintf(s, sizeof(s), fmt, a, b), fd = open("/dev/gx", 1 /* O_WRONLY */);
    if (fd < 0) return;
    write(fd, s, n < (int)sizeof(s) ? n : (int)sizeof(s) - 1);
    close(fd);
}

/* eagl_init: called first; services = the IOAcceleratorES io_service_t list, n = its length */
EXPORT void gliInitializeLibrary(void *services, void *flags, int n, void *unused, unsigned options)
{
    gx_log("GLENGINE loaded, %d accelerator service(s), options %#x", n, (int)options);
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
    gx_log("no GL yet (step 1): the software renderer stays", 0, 0);
    return GLI_NO_PIXEL_FORMAT;
}

/* Not reached while there is no pixel format, but eagl_init refuses a plugin that lacks one of them. */
#define STUB(name) EXPORT int name(void) { gx_log(#name " called without a context", 0, 0); return GLI_NO_CONTEXT; }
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
