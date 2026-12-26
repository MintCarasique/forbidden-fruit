/*
 * GLENGINE and IMG's GLES 2.0 driver (D-043 step 3): what the driver expects from EGL, and a first frame.
 * The driver (eurasiacon/opengles2) asks its EGL library for render surfaces, drawables and images. srv.c and srv_sgx.c of
 * that library are used as they are; the rest is here, without displays, windows and EGL's own thread state. The shader
 * compiler is linked in, so "loading" it only hands out its functions.
 */
#include <pthread.h>
#include <string.h>
#include <sys/ioctl.h>
#include "egl_internal.h"
#include "srv.h"
#define GL_GLEXT_PROTOTYPES
#include "drvgl2.h"
#include "drvgl2ext.h"
#include "glsl.h"
#include "glsl2uf.h"
#include "esbinshader.h"
#include "gx_gl.h"
#include "gx.h"

extern const IMG_OGLES2EGL_Interface sGLES2FunctionTable;

/* ---------------------------------------------------------------- the connection, one per process */
static pthread_mutex_t gl_lock = PTHREAD_MUTEX_INITIALIZER;
static IMGEGLAppHints gl_hints;
static SrvSysContext gl_sys;
static int gl_up;

SrvSysContext *gx_gl_sys(void)
{
	pthread_mutex_lock(&gl_lock);
	if (!gl_up) {
		gl_hints.ui32PDSFragBufferSize = EGL_DEFAULT_PDS_FRAG_BUFFER_SIZE;
		gl_hints.ui32ParamBufferSize = EGL_DEFAULT_PARAMETER_BUFFER_SIZE;
		gl_hints.ui32MaxParamBufferSize = EGL_DEFAULT_MAX_PARAMETER_BUFFER_SIZE;
		gl_hints.ui32ExternalZBufferMode = EXTERNAL_ZBUFFER_MODE_DEFAULT;
		gl_up = SRV_ServicesInit(&gl_sys, &gl_hints, 0.0f) ? 1 : -1;
		gx_log("gl: services %s", gl_up > 0 ? "ready" : "FAILED");
	}
	pthread_mutex_unlock(&gl_lock);
	return gl_up > 0 ? &gl_sys : IMG_NULL;
}

/* ---------------------------------------------------------------- drawables: a handle is our GX_DRAWABLE */
IMG_EXPORT IMG_BOOL IMG_CALLCONV KEGLGetDrawableParameters(EGLDrawableHandle hDrawable, EGLDrawableParams *psParams,
														   IMG_BOOL bAllowSurfaceRecreate)
{
	GX_DRAWABLE *d = hDrawable;
	PVR_UNREFERENCED_PARAMETER(bAllowSurfaceRecreate);
	if (!d) return IMG_FALSE;
	*psParams = d->params;
	return IMG_TRUE;
}

/* An off-screen drawable, first row = top of the picture for a window system (PVRSRV_FLIP_Y as for EGL's pbuffers) */
GX_DRAWABLE *gx_drawable_create(SrvSysContext *sys, unsigned w, unsigned h)
{
	GX_DRAWABLE *d = calloc(1, sizeof(*d));
	EGLDrawableParams *p;
	unsigned stride = ((w + EURASIA_TAG_STRIDE_ALIGN0 - 1) & ~(EURASIA_TAG_STRIDE_ALIGN0 - 1)) * 4;
	if (!d) return IMG_NULL;
	p = &d->params;
	if (PVRSRVAllocDeviceMem(&sys->s3D, sys->hGeneralHeap, PVRSRV_MEM_READ | PVRSRV_MEM_WRITE | PVRSRV_MEM_NO_SYNCOBJ,
							 stride * ((h + 3) & ~3u), 4096, &d->mem) != PVRSRV_OK) {
		free(d);
		return IMG_NULL;
	}
	p->ui32Width = p->ui32AccumWidth = w;
	p->ui32Height = p->ui32AccumHeight = h;
	p->ui32Stride = p->ui32AccumStride = stride;
	p->ePixelFormat = p->eAccumPixelFormat = PVRSRV_PIXEL_FORMAT_ARGB8888;
	p->eRotationAngle = p->eAccumRotationAngle = PVRSRV_FLIP_Y;
	p->eDrawableType = EGL_DRAWABLETYPE_PBUFFER;
	p->pvLinSurfaceAddress = d->mem->pvLinAddr;
	p->ui32HWSurfaceAddress = p->ui32AccumHWAddress = d->mem->sDevVAddr.uiAddr;
	p->psRenderSurface = &d->surface;
	d->surface.bFirstKick = IMG_TRUE;
	d->surface.bDepthStencilBits = IMG_TRUE;
	d->surface.hEGLSurface = d;
	d->surface.eColourSpace = PVRSRV_COLOURSPACE_FORMAT_NONLINEAR; /* unknown would mean: no colour output */
	if (!KEGLCreateRenderSurface(sys, p, IMG_FALSE, IMG_FALSE, IMG_FALSE, &d->surface)) {
		PVRSRVFreeDeviceMem(&sys->s3D, d->mem);
		free(d);
		return IMG_NULL;
	}
	p->psSyncInfo = p->psAccumSyncInfo = d->surface.psSyncInfo;
	return d;
}

void gx_drawable_destroy(SrvSysContext *sys, GX_DRAWABLE *d)
{
	KEGLDestroyRenderSurface(sys, &d->surface);
	PVRSRVFreeDeviceMem(&sys->s3D, d->mem);
	free(d);
}

/* ---------------------------------------------------------------- images: memory of others (IOSurfaces) as textures */
IMG_EXPORT IMG_BOOL IMG_CALLCONV KEGLGetImageSource(IMG_VOID *hEGLImage, EGLImage **ppsImage)
{
	GX_IMAGE *i = hEGLImage;
	if (!i) return IMG_FALSE;
	*ppsImage = &i->image;
	return IMG_TRUE;
}

IMG_EXPORT IMG_VOID IMG_CALLCONV KEGLBindImage(IMG_VOID *hImage)
{
	__sync_fetch_and_add(&((GX_IMAGE *) hImage)->refs, 1);
}

IMG_EXPORT IMG_VOID IMG_CALLCONV KEGLUnbindImage(IMG_VOID *hImage)
{
	GX_IMAGE *i = hImage;
	if (__sync_sub_and_fetch(&i->refs, 1) == 0 && i->release) i->release(i);
}

int gx_image_upright(const EGLImage *image) { return ((const GX_IMAGE *) image)->upright; }	/* called by the driver, patches/sgx/gl-0001 */

/* pbuffers as textures, an EGL extension: nobody has pbuffers here */
IMG_EXPORT IMG_VOID IMG_CALLCONV KEGLSurfaceBind(IMG_HANDLE hSurface) { PVR_UNREFERENCED_PARAMETER(hSurface); }
IMG_EXPORT IMG_VOID IMG_CALLCONV KEGLSurfaceUnbind(SrvSysContext *sys, IMG_HANDLE hSurface) { PVR_UNREFERENCED_PARAMETER(sys); PVR_UNREFERENCED_PARAMETER(hSurface); }

/* ---------------------------------------------------------------- "libraries": the shader compiler */
static const struct { const char *name; void *f; } compiler[] = {
	{ "GLSLInitCompiler", GLSLInitCompiler },
	{ "GLSLCompileToUniflex", GLSLCompileToUniflex },
	{ "GLSLFreeCompiledUniflexProgram", GLSLFreeCompiledUniflexProgram },
	{ "GLSLDisplayMetrics", GLSLDisplayMetrics },
	{ "GLSLShutDownCompiler", GLSLShutDownCompiler },
	{ "SGXBS_CreateBinaryProgram", SGXBS_CreateBinaryProgram },
};

IMG_EXPORT IMG_HANDLE PVRSRVLoadLibrary(const IMG_CHAR *pszLibraryName)
{
	PVR_UNREFERENCED_PARAMETER(pszLibraryName);
	return (IMG_HANDLE) compiler;
}

IMG_EXPORT PVRSRV_ERROR PVRSRVUnloadLibrary(IMG_HANDLE hExtDrv)
{
	PVR_UNREFERENCED_PARAMETER(hExtDrv);
	return PVRSRV_OK;
}

IMG_EXPORT PVRSRV_ERROR PVRSRVGetLibFuncAddr(IMG_HANDLE hExtDrv, const IMG_CHAR *pszFunctionName, IMG_VOID **ppvFuncAddr)
{
	unsigned i;
	PVR_UNREFERENCED_PARAMETER(hExtDrv);
	for (i = 0; i < sizeof(compiler) / sizeof(compiler[0]); i++)
		if (!strcmp(compiler[i].name, pszFunctionName)) {
			*ppvFuncAddr = compiler[i].f;
			return PVRSRV_OK;
		}
	*ppvFuncAddr = IMG_NULL;
	return PVRSRV_ERROR_UNABLE_GET_FUNC_ADDR;
}

/* ---------------------------------------------------------------- contexts */
EGLContextHandle gx_context_create(GX_CREATE *create, SrvSysContext *sys, EGLContextHandle share)
{
	EGLcontextMode mode;
	EGLContextHandle gc = IMG_NULL;
	memset(&mode, 0, sizeof(mode));
	mode.ui32RedBits = mode.ui32GreenBits = mode.ui32BlueBits = mode.ui32AlphaBits = 8;
	mode.ui32ColorBits = 32;
	mode.ui32DepthBits = 24;
	mode.ui32StencilBits = 8;
	mode.ui32MaxViewportX = mode.ui32MaxViewportY = EURASIA_RENDERSIZE_MAXX;
#if defined(SUPPORT_SGX_LOW_LATENCY_SCHEDULING)
	mode.eContextPriority = SGX_CONTEXT_PRIORITY_MEDIUM;
#endif
	return create(sys, &gc, &mode, share) ? gc : IMG_NULL;
}

/* ---------------------------------------------------------------- self-test: a frame drawn by the 3D core, looked at by the CPU */
#define W 128
#define H 96

static GLuint test_shader(GLenum type, const char *src)
{
	GLuint s = glCreateShader(type);
	GLint ok = 0;
	char log[120] = "";
	glShaderSource(s, 1, &src, 0);
	glCompileShader(s);
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		glGetShaderInfoLog(s, sizeof(log), 0, log);
		gx_log("gl test: %s shader does not compile: %s", type == GL_VERTEX_SHADER ? "vertex" : "fragment", log);
	}
	return s;
}

static GLuint test_program(const char *vs, const char *fs)
{
	GLuint p = glCreateProgram();
	GLint ok = 0;
	char log[120] = "";
	IMG_UINT32 t0 = PVRSRVClockus();
	glAttachShader(p, test_shader(GL_VERTEX_SHADER, vs));
	glAttachShader(p, test_shader(GL_FRAGMENT_SHADER, fs));
	glBindAttribLocation(p, 0, "pos");
	glBindAttribLocation(p, 1, "tex");
	glLinkProgram(p);
	glGetProgramiv(p, GL_LINK_STATUS, &ok);
	if (!ok) glGetProgramInfoLog(p, sizeof(log), 0, log);
	gx_log("gl test: program %u: compiled and linked = %d in %u us %s", (unsigned) p, (int) ok,
		   (unsigned) (PVRSRVClockus() - t0), log);
	return ok ? p : 0;
}

/*
 * The surface is read directly (it is uncached for the CPU). With PVRSRV_FLIP_Y the first row in memory is y = 0, the bottom
 * of the picture in GL, exactly as in a framebuffer object (phone run 0094).
 */
static IMG_UINT32 px(GX_DRAWABLE *d, int x, int y)
{
	volatile IMG_UINT32 *p = d->mem->pvLinAddr;
	return p[y * (d->params.ui32Stride / 4) + x];
}

static int reported;

static int near(IMG_UINT32 a, IMG_UINT32 b)
{
	int i, bad = 0;
	for (i = 0; i < 32; i += 8) {
		int x = (int) ((a >> i) & 255) - (int) ((b >> i) & 255);
		if (x > 2 || x < -2) bad = 1;
	}
	return !bad;
}

static int check(GX_DRAWABLE *d, const char *what, int x, int y, IMG_UINT32 want)
{
	IMG_UINT32 got = px(d, x, y);
	if (near(got, want)) return 0;
	gx_log("gl test: %s: pixel (%d,%d) is %08x, not %08x", what, x, y, (unsigned) got, (unsigned) want);
	if (!reported) {	/* the first wrong point: what did the GPU write at all, and in which state is it? */
		int i, n = 0;
		reported = 1;
		for (i = 0; i < W * H; i++) n += px(d, i % W, i / W) != 0xDEADBEEF;
		gx_log("gl test: %d of %d pixels were written; rows from the top:", n, W * H);
		for (i = H - 8; i > 0; i -= 16)
			gx_log("gl test: y %2d: %08x %08x %08x %08x %08x %08x", i, (unsigned) px(d, 8, i), (unsigned) px(d, 28, i),
				   (unsigned) px(d, 52, i), (unsigned) px(d, 76, i), (unsigned) px(d, 100, i), (unsigned) px(d, 120, i));
		ioctl(gx_fd(), GXIOC_REPORT, 0);
	}
	return 1;
}

static void finish(const char *what)
{
	IMG_UINT32 t0 = PVRSRVClockus();
	glFinish();
	gx_log("gl test: %s: finished in %u us, GL error %#x", what, (unsigned) (PVRSRVClockus() - t0), (unsigned) glGetError());
}

/*
 * Which row lengths of a surface does the chip read right? A picture 10 pixels wide with rows of 10, 12, 14 and 16. 16 is what the
 * chip works out from the width itself; the others have to be told to it. Phone run 0137: only 10 is read wrong, as if it were 9.
 * Rows that are no multiple of 16 bytes are copied (surface_bind). This only reports; it changes nothing.
 * The program and its attributes are set, and the texture fills the picture.
 */
#define SW 10
#define SH 16
static IMG_UINT32 stride_px(int x, int y) { return 0xFF000060u | x * 24 << 16 | y * 15 << 8; }
static void stride_keep(GX_IMAGE *i) { (void) i; }
static void stride_test(SrvSysContext *sys, GX_DRAWABLE *d)
{
	static GX_IMAGE image[4];		/* they and their memory stay: the driver may look at them later */
	int n, x, y, wrong;
	for (n = 0; n < 4; n++) {
		GX_IMAGE *i = &image[n];
		PVRSRV_CLIENT_MEM_INFO *mem = IMG_NULL;
		int row = SW + 2 * n;
		GLuint tex;
		if (PVRSRVAllocDeviceMem(&sys->s3D, sys->hGeneralHeap, PVRSRV_MEM_READ | PVRSRV_MEM_WRITE, 4096, 4096, &mem) != PVRSRV_OK) break;
		memset(mem->pvLinAddr, 0, 4096);
		for (y = 0; y < SH; y++) for (x = 0; x < SW; x++) ((volatile IMG_UINT32 *) mem->pvLinAddr)[y * row + x] = stride_px(x, y);
		__asm__ volatile("dsb sy" ::: "memory");
		i->refs = 1;
		i->release = stride_keep;
		i->image.ui32Width = SW;
		i->image.ui32Height = SH;
		i->image.ePixelFormat = PVRSRV_PIXEL_FORMAT_ARGB8888;
		i->image.ui32Stride = row * 4;
		i->image.pvLinSurfaceAddress = mem->pvLinAddr;
		i->image.ui32HWSurfaceAddress = mem->sDevVAddr.uiAddr;
		i->image.psMemInfo = mem;
		i->image.hImage = i;
		glGenTextures(1, &tex);
		glBindTexture(GL_TEXTURE_2D, tex);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, i);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		finish("rows of a surface");
#define AT(x, y) px(d, (2 * (x) + 1) * W / (2 * SW), (2 * (y) + 1) * H / (2 * SH))
		for (y = wrong = 0; y < SH; y++) for (x = 0; x < SW; x++) wrong += !near(AT(x, y), stride_px(x, y));
		gx_log("gl test: rows of %d pixels: %d of %d wrong; (0,0) %08x (1,0) %08x (9,0) %08x (0,1) %08x (1,1) %08x (0,2) %08x (0,8) %08x",
			   row, wrong, SW * SH, (unsigned) AT(0, 0), (unsigned) AT(1, 0), (unsigned) AT(9, 0), (unsigned) AT(0, 1), (unsigned) AT(1, 1),
			   (unsigned) AT(0, 2), (unsigned) AT(0, 8));
#undef AT
		glBindTexture(GL_TEXTURE_2D, 0);
		glDeleteTextures(1, &tex);
	}
}

int gx_gl_test(int clean_up_always)
{
	static const char vs1[] = "attribute vec4 pos; void main() { gl_Position = pos; }";
	static const char fs1[] = "precision mediump float; uniform vec4 col; void main() { gl_FragColor = col; }";
	static const char vs2[] = "attribute vec4 pos; attribute vec2 tex; varying vec2 t; uniform mat4 m;"
							  "void main() { gl_Position = m * pos; t = tex; }";
	static const char fs2[] = "precision mediump float; varying vec2 t; uniform sampler2D s; void main() { gl_FragColor = texture2D(s, t); }";
	static const GLfloat tri[] = { -1, -1, 1, -1, -1, 1 };                      /* the lower left half */
	static const GLfloat quad[] = { -1, -1, 1, -1, -1, 1, 1, 1 };
	static const GLfloat st[] = { 0, 0, 1, 0, 0, 1, 1, 1 };
	static const GLfloat m[] = { .5f, 0, 0, 0, 0, .5f, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };  /* half size, in the middle */
	static const GLubyte img[] = { 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255 };
	SrvSysContext *sys = gx_gl_sys();
	GX_DRAWABLE *d = IMG_NULL;
	EGLContextHandle gc = IMG_NULL;
	int bad = 0, i;
	GLuint p, tex, fbo;
	if (!sys) return 1;
	d = gx_drawable_create(sys, W, H);
	if (d) gc = gx_context_create(sGLES2FunctionTable.pfnGLESCreateGC, sys, IMG_NULL);
	gx_log("gl test: surface %s, context %s", d ? "ok" : "FAILED", gc ? "ok" : "FAILED");
	if (!gc) { bad = 1; goto out; }
	for (i = 0; i < (int) (d->params.ui32Stride / 4 * H); i++) ((volatile IMG_UINT32 *) d->mem->pvLinAddr)[i] = 0xDEADBEEF;
	sGLES2FunctionTable.pfnGLESMakeCurrentGC(&d->surface, &d->surface, gc);
	gx_log("gl test: %s, %s, %s", (const char *) glGetString(GL_RENDERER), (const char *) glGetString(GL_VERSION),
		   (const char *) glGetString(GL_SHADING_LANGUAGE_VERSION));

	/* 1: clear only */
	glClearColor(0.2f, 0.4f, 0.6f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	finish("clear");
	bad += check(d, "clear", 0, 0, 0xFF336699) + check(d, "clear", W - 1, H - 1, 0xFF336699) + check(d, "clear", W / 2, H / 2, 0xFF336699);

	/* 2: a triangle through a compiled shader */
	p = test_program(vs1, fs1);
	if (!p) { bad++; goto off; }
	glUseProgram(p);
	glUniform4f(glGetUniformLocation(p, "col"), 1.0f, 0.4f, 0.0f, 1.0f);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, tri);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	finish("triangle");
	bad += check(d, "triangle", 4, 4, 0xFFFF6600) + check(d, "triangle", W / 4, H / 4, 0xFFFF6600)
		 + check(d, "triangle background", W - 4, H - 4, 0xFF336699)
		 /* these two tell the lower left half from the upper left one */
		 + check(d, "triangle lower right", W - 28, 8, 0xFFFF6600) + check(d, "triangle upper right", W - 28, H - 8, 0xFF336699);

	/* 3: a texture, half transparent colours blended over the picture, as the UI is drawn */
	p = test_program(vs2, fs2);
	if (!p) { bad++; goto off; }
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, img);
	glUseProgram(p);
	glUniformMatrix4fv(glGetUniformLocation(p, "m"), 1, GL_FALSE, m);
	glUniform1i(glGetUniformLocation(p, "s"), 0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, st);
	glEnableVertexAttribArray(1);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	finish("texture");
	bad += check(d, "texture red", W * 3 / 8, H * 3 / 8, 0xFFFF0000) + check(d, "texture green", W * 5 / 8, H * 3 / 8, 0xFF00FF00)
		 + check(d, "texture blue", W * 3 / 8, H * 5 / 8, 0xFF0000FF) + check(d, "texture white", W * 5 / 8, H * 5 / 8, 0xFFFFFFFF)
		 + check(d, "beside the texture", 4, 4, 0xFFFF6600);

	/* 4: render to a texture (iOS draws everything into framebuffer objects), then draw that texture over all */
	{
		static const GLfloat one[] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
		GLuint t2;
		glGenTextures(1, &t2);
		glBindTexture(GL_TEXTURE_2D, t2);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
		glGenFramebuffers(1, &fbo);
		glBindFramebuffer(GL_FRAMEBUFFER, fbo);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t2, 0);
		gx_log("gl test: framebuffer object status %#x", (unsigned) glCheckFramebufferStatus(GL_FRAMEBUFFER));
		glViewport(0, 0, 64, 64);
		glClearColor(0.0f, 0.6f, 0.2f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		glBindTexture(GL_TEXTURE_2D, tex);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glViewport(0, 0, W, H);
		glBindTexture(GL_TEXTURE_2D, t2);
		glUniformMatrix4fv(glGetUniformLocation(p, "m"), 1, GL_FALSE, one);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		finish("render to texture");
		bad += check(d, "fbo border", 4, 4, 0xFF009933) + check(d, "fbo red", W * 3 / 8, H * 3 / 8, 0xFFFF0000)
			 + check(d, "fbo white", W * 5 / 8, H * 5 / 8, 0xFFFFFFFF);
		/* 5: the texture itself, through the driver */
		{
			GLubyte c[4] = { 1, 2, 3, 4 };
			glBindFramebuffer(GL_FRAMEBUFFER, fbo);
			glReadPixels(4, 4, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, c);
			if (!near(c[0] | c[1] << 8 | c[2] << 16 | (IMG_UINT32) c[3] << 24, 0xFF339900)) {
				gx_log("gl test: glReadPixels gives %u %u %u %u, not 0 153 51 255", c[0], c[1], c[2], c[3]);
				bad++;
			}
			glBindFramebuffer(GL_FRAMEBUFFER, 0);
		}
	}
	if (!bad) stride_test(sys, d);
	gx_log("gl test: OpenGL ES 2.0 frames %s (%d wrong points)", bad ? "FAILED" : "PASSED", bad);
off:
	sGLES2FunctionTable.pfnGLESMakeUnCurrentGC();
	if (bad && !clean_up_always) return bad;	/* the driver may still wait for the GPU: leave everything as it is */
out:
	if (gc) sGLES2FunctionTable.pfnGLESDestroyGC(gc);
	if (d) gx_drawable_destroy(sys, d);
	gx_log("gl test: context and surface destroyed");
	return bad;
}

/*
 * A thin line across the wallpaper (phone run 0098): is a large texture complete after glTexImage2D? Each round loads a new
 * 640x960 picture whose pixels tell their row and round, draws it 1:1 and compares every row. First with the driver's way (the
 * GPU copies it out of a small ring that the CPU refills meanwhile), then with the CPU writing the texture. iOS gets the CPU's
 * way unless this shows that only the GPU's is right. On the phone both were right (run 0099), so it is off: galaxys_gl bit 32.
 */
#define UW 640
#define UH 960

static IMG_UINT32 up_px(int x, int y, int round)
{
	return 0xFF000000u | (y * 37 & 255) << 16 | ((y >> 8) * 64 + (round & 7) * 8) << 8 | (x * 5 & 255);
}

/* number of wrong rows, < 0: could not be tried */
static int upload_rounds(SrvSysContext *sys, int cpu, int rounds, IMG_UINT32 *pic, IMG_UINT32 *row)
{
	static const char vs[] = "attribute vec4 pos; attribute vec2 tex; varying vec2 t; void main() { gl_Position = pos; t = tex; }";
	static const char fs[] = "precision mediump float; varying highp vec2 t; uniform sampler2D s; void main() { gl_FragColor = texture2D(s, t); }";
	static const GLfloat quad[] = { -1, -1, 1, -1, -1, 1, 1, 1 }, st[] = { 0, 0, 1, 0, 0, 1, 1, 1 };
	const char *who = cpu ? "CPU" : "GPU";
	GX_DRAWABLE *d;
	EGLContextHandle gc = IMG_NULL;
	int bad = -1, r = 0, x, y, logs = 0;
	IMG_UINT32 t0, load = 0;
	GLuint p, tex;
	gx_cpu_upload = cpu;
	d = gx_drawable_create(sys, UW, UH);
	if (d) gc = gx_context_create(sGLES2FunctionTable.pfnGLESCreateGC, sys, IMG_NULL);
	if (!gc) goto out;
	sGLES2FunctionTable.pfnGLESMakeCurrentGC(&d->surface, &d->surface, gc);
	p = test_program(vs, fs);
	if (p) {
		bad = 0;
		glUseProgram(p);
		glUniform1i(glGetUniformLocation(p, "s"), 0);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
		glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, st);
		glEnableVertexAttribArray(0);
		glEnableVertexAttribArray(1);
		glViewport(0, 0, UW, UH);
		for (r = 0; r < rounds; r++) {
			for (y = 0; y < UH; y++) for (x = 0; x < UW; x++) pic[y * UW + x] = up_px(x, y, r);
			glGenTextures(1, &tex);
			glBindTexture(GL_TEXTURE_2D, tex);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			t0 = PVRSRVClockus();
			glTexImage2D(GL_TEXTURE_2D, 0, GL_BGRA_EXT, UW, UH, 0, GL_BGRA_EXT, GL_UNSIGNED_BYTE, pic);
			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);	/* the driver loads a texture when it is first drawn */
			glFinish();
			load += PVRSRVClockus() - t0;
			for (y = 0; y < UH; y++) {
				int n = 0, first = 0, last = 0;
				memcpy(row, (char *) d->mem->pvLinAddr + y * d->params.ui32Stride, UW * 4);
				for (x = 0; x < UW; x++) if (!near(row[x], up_px(x, y, r))) {
					if (!n++) first = x;
					last = x;
				}
				if (!n) continue;
				bad++;
				if (logs++ < 12) {	/* whose pixel is it? */
					int y2, r2, yf = -1, rf = -1;
					for (r2 = 0; r2 < 8; r2++) for (y2 = 0; y2 < UH; y2++) if (yf < 0 && near(row[first], up_px(first, y2, r2))) { yf = y2; rf = r2; }
					gx_log("upload test: %s, round %d: row %d: %d wrong pixels, %d to %d, first %08x, like row %d of round %d", who, r, y, n, first,
						   last, (unsigned) row[first], yf, rf);
				}
			}
			glDeleteTextures(1, &tex);
			if (bad > UH) { r++; break; }	/* nothing is right (QEMU has no 3D core) */
		}
	}
	gx_log("upload test: textures loaded by the %s: %d wrong rows in %d pictures, %u us each, GL error %#x", who, bad, r, (unsigned) (r ? load / r : 0),
		   (unsigned) glGetError());
	sGLES2FunctionTable.pfnGLESMakeUnCurrentGC();
out:
	if (gc) sGLES2FunctionTable.pfnGLESDestroyGC(gc);
	if (d) gx_drawable_destroy(sys, d);
	return bad;
}

void gx_upload_test(void)
{
	SrvSysContext *sys = gx_gl_sys();
	IMG_UINT32 *pic = malloc(UW * UH * 4 + UW * 4);
	int gpu, cpu;
	if (sys && pic) {
		gpu = upload_rounds(sys, 0, 8, pic, pic + UW * UH);
		cpu = upload_rounds(sys, 1, 4, pic, pic + UW * UH);
		gx_cpu_upload = !(gpu == 0 && cpu != 0);
		gx_log("upload test: iOS gets textures loaded by the %s", gx_cpu_upload ? "CPU" : "GPU");
	}
	free(pic);
}
