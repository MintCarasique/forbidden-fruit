/*
 * GLENGINE and iOS's EAGL (D-043 step 4): what OpenGLES.framework and libGFXShared of 10B329 want from a GL plugin, on top
 * of IMG's GLES 2.0 driver. The interfaces are described in docs/hw/gpu-gles.md.
 *
 *   gliChoosePixelFormat          one renderer; its driver and its device are registered in libGFXShared
 *   gliCreateContextWithShared    a context of the driver, and the table of GL functions that EAGLContext calls through
 *   gliSetInteger 910             an IOSurface as a texture or a render buffer, in place (an "EGL image" for the driver)
 */
#include <pthread.h>
#include <string.h>
#include <dlfcn.h>
#include <sys/ioctl.h>
#include "egl_internal.h"
#include "srv.h"
#define GL_GLEXT_PROTOTYPES
#include "drvgl2.h"
#include "drvgl2ext.h"
#include "gx_gl.h"
#include "gx.h"

#define EXPORT __attribute__((visibility("default")))
#define SLOTS 914
#define GLI_BAD_ALLOC 10016
#define GLI_BAD_VALUE 10008
#define GX_RENDERER 0x00020700u		/* driver id = id & 0xffff00, device id = id & ~0xff */

extern const IMG_OGLES2EGL_Interface sGLES2FunctionTable;

typedef struct GX_SHARE { struct GX_CONTEXT *first; } GX_SHARE;		/* contexts that share their objects */
typedef struct GX_CONTEXT {		/* the "GLI context". Never freed: another thread may still have it as its last one */
	EGLContextHandle gc;
	GX_DRAWABLE *d;
	GX_SHARE *share;
	struct GX_CONTEXT *next;
	pthread_t owner;		/* the thread that made it current last */
	GLenum error;			/* seen by the watch below, not yet by the caller */
	int number;
	unsigned row_bytes;		/* GL_UNPACK_ROW_BYTES_APPLE; 0 = as the alignment says */
} GX_CONTEXT;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static pthread_key_t key;
static void init_once(void) { pthread_key_create(&key, IMG_NULL); }

/* ---------------------------------------------------------------- the current context */
static void make_current(GX_CONTEXT *c)
{
	GX_CONTEXT *old = pthread_getspecific(key);
	if (old && old->gc && old->owner == pthread_self()) {
		sGLES2FunctionTable.pfnGLESFlushBuffersGC(old->gc, IMG_NULL, IMG_TRUE, IMG_FALSE, IMG_TRUE);
		sGLES2FunctionTable.pfnGLESMakeUnCurrentGC();
		old->owner = 0;
	}
	if (c && c->gc) {
		sGLES2FunctionTable.pfnGLESMakeCurrentGC(&c->d->surface, &c->d->surface, c->gc);
		c->owner = pthread_self();
	}
	pthread_setspecific(key, c);
}

/* The driver's errors belong in the log: iOS hardly ever asks for them. They are kept for a caller that does. */
static void watch(GX_CONTEXT *c, const char *name)
{
	static int logs;
	GLenum e = glGetError();
	if (e == GL_NO_ERROR) return;
	if (c->error == GL_NO_ERROR) c->error = e;
	if (logs++ < 60) gx_log("gl: %s: error %#x (context %d)", name, (unsigned) e, c->number);
}

#define GX_IN(ctx) do { if (pthread_getspecific(key) != (ctx)) make_current(ctx); } while (0)
#define GX_OUT(name) watch(ctx, name)
#include "gx_dispatch.h"

/* ---------------------------------------------------------------- entries that need more than the driver's function */
static GLenum x_glGetError(void *ctx)
{
	GX_CONTEXT *c = ctx;
	GLenum e;
	GX_IN(ctx);
	e = c->error != GL_NO_ERROR ? c->error : glGetError();
	c->error = GL_NO_ERROR;
	return e;
}

static const GLubyte *x_glGetString(void *ctx, GLenum name)
{
	const GLubyte *s;
	if (name == 0x8A1E) return (const GLubyte *) "";		/* asked for by QuartzCore, not known to the driver */
	s = d_glGetString(ctx, name);
	return s ? s : (const GLubyte *) "";
}

/* APPLE_texture_format_BGRA8888: internal format RGBA for BGRA data. The driver wants BGRA for both. */
static GLenum plain_type(GLenum type) { return type == 0x8367 /* UNSIGNED_INT_8_8_8_8_REV */ ? GL_UNSIGNED_BYTE : type; }

static unsigned pixel_bytes(unsigned format, unsigned type)
{
	if (type != GL_UNSIGNED_BYTE && type != 0x8367) return 2;
	return format == GL_ALPHA || format == GL_LUMINANCE ? 1 : format == GL_LUMINANCE_ALPHA ? 2 : format == GL_RGB ? 3 : 4;
}

/*
 * QuartzCore gives the distance between the rows of an image as GL_UNPACK_ROW_BYTES_APPLE, without asking for an extension.
 * The driver only knows rows that follow each other. If these do not, the answer is a copy with tight rows, for which the
 * unpack alignment is 1 until rows_done.
 */
static char *rows_begin(GX_CONTEXT *c, GLsizei w, GLsizei h, GLenum format, GLenum type, const void **data, GLint *align)
{
	static int logs;
	unsigned line = w * pixel_bytes(format, type), y;
	char *copy;
	*align = 4;
	if (!c->row_bytes || !*data || w <= 0 || h <= 0) return 0;
	GX_IN(c);
	glGetIntegerv(GL_UNPACK_ALIGNMENT, align);
	if (c->row_bytes == ((line + *align - 1) & ~(unsigned) (*align - 1))) return 0;
	if (c->row_bytes < line || !(copy = malloc(line * h))) {
		if (logs++ < 10) gx_log("gl: image %dx%d with rows of %u bytes: cannot be read", (int) w, (int) h, c->row_bytes);
		return 0;
	}
	for (y = 0; y < (unsigned) h; y++) memcpy(copy + y * line, (const char *) *data + y * c->row_bytes, line);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	*data = copy;
	return copy;
}

static void rows_done(char *copy, GLint align)
{
	if (!copy) return;
	glPixelStorei(GL_UNPACK_ALIGNMENT, align);
	free(copy);
}

static void x_glPixelStorei(void *ctx, GLenum name, GLint value)
{
	if (name == 0x8A16 /* UNPACK_ROW_BYTES_APPLE */) ((GX_CONTEXT *) ctx)->row_bytes = value;
	else if (name != 0x85B2 /* UNPACK_CLIENT_STORAGE_APPLE: only a hint */) d_glPixelStorei(ctx, name, value);
}

static void x_glTexImage2D(void *ctx, GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLint border, GLenum format,
						   GLenum type, const GLvoid *data)
{
	GLint align;
	char *copy = rows_begin(ctx, w, h, format, type, &data, &align);
	if (format == GL_BGRA_EXT && internal == GL_RGBA) internal = GL_BGRA_EXT;
	if (internal == 0x8058 /* RGBA8 */) internal = format;
	d_glTexImage2D(ctx, target, level, internal, w, h, border, format, plain_type(type), data);
	rows_done(copy, align);
}

static void x_glTexSubImage2D(void *ctx, GLenum target, GLint level, GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type,
							  const GLvoid *data)
{
	GLint align;
	char *copy = rows_begin(ctx, w, h, format, type, &data, &align);
	d_glTexSubImage2D(ctx, target, level, x, y, w, h, format, plain_type(type), data);
	rows_done(copy, align);
}

/*
 * QuartzCore's fixed shaders (blur, resampling, threshold) are written for rectangle textures, which ES does not have; their
 * coordinates are already scaled, so sampler2DRect -> sampler2D is all it takes. One declares a plain "uniform float" in a
 * fragment shader: Apple's compiler accepts it, the standard wants a precision.
 */
static void x_glShaderSource(void *ctx, GLuint shader, GLsizei count, const GLchar **strings, const GLint *lengths)
{
	static const char precision[] = "precision mediump float;\n";
	unsigned size = 1, n = 0, i;
	const char *use;
	char *all, *p, *q;
	GLint type = 0;
	for (i = 0; (int) i < count; i++) size += lengths && lengths[i] >= 0 ? (unsigned) lengths[i] : strlen(strings[i]);
	if (count < 1 || !(all = malloc(size + sizeof(precision)))) {
		d_glShaderSource(ctx, shader, count, strings, lengths);
		return;
	}
	for (i = 0; (int) i < count; i++) {
		unsigned l = lengths && lengths[i] >= 0 ? (unsigned) lengths[i] : strlen(strings[i]);
		memcpy(all + n, strings[i], l);
		n += l;
	}
	all[n] = 0;
	for (p = all; (p = strstr(p, "2DRect")); ) memmove(p + 2, p + 6, strlen(p + 6) + 1);
	GX_IN(ctx);
	glGetShaderiv(shader, GL_SHADER_TYPE, &type);
	if (type == GL_FRAGMENT_SHADER && strstr(all, "uniform float ") && !strstr(all, "precision ")) {
		for (q = p = all; *p == '#' || *p == '\n'; q = p)	/* behind the #extension lines */
			while (*p && *p++ != '\n') { }
		memmove(q + sizeof(precision) - 1, q, strlen(q) + 1);
		memcpy(q, precision, sizeof(precision) - 1);
	}
	use = all;
	d_glShaderSource(ctx, shader, 1, &use, 0);
	free(all);
}

static void log_text(const char *what, const char *s, int lines)
{
	char line[150];
	while (*s && lines--) {
		int n = 0;
		while (s[n] && s[n] != '\n' && n < (int) sizeof(line) - 1) n++;
		memcpy(line, s, n);
		line[n] = 0;
		if (n) gx_log("gl: %s: %s", what, line);
		s += s[n] == '\n' ? n + 1 : n;
	}
}

static void x_glCompileShader(void *ctx, GLuint shader)
{
	static int logs;
	static char text[3000];
	GLint ok = 1;
	d_glCompileShader(ctx, shader);
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (ok || logs++ >= 6) return;
	glGetShaderInfoLog(shader, sizeof(text), 0, text);
	log_text("shader does not compile", text, 6);
	glGetShaderSource(shader, sizeof(text), 0, text);
	log_text("its source", text, 40);
	(void) glGetError();
}

static void x_glLinkProgram(void *ctx, GLuint program)
{
	static int logs, good;
	char text[400];
	GLint ok = 1;
	IMG_UINT32 t0 = PVRSRVClockus();
	d_glLinkProgram(ctx, program);
	glGetProgramiv(program, GL_LINK_STATUS, &ok);
	if (ok) {
		if (good++ < 40) gx_log("gl: program %u linked in %u us (%d so far)", (unsigned) program, (unsigned) (PVRSRVClockus() - t0), good);
		return;
	}
	if (logs++ >= 10) return;
	glGetProgramInfoLog(program, sizeof(text), 0, text);
	log_text("program does not link", text, 4);
	(void) glGetError();
}

/*
 * After glFlush iOS hands the surface over to the display or to another process, and on its hardware the kernel orders the
 * work of all of them. Here nobody else knows that a render is under way, so a flush waits for it.
 */
static unsigned surfaces_finish(void);
static void frame_done(void *ctx)
{
	static unsigned frames, sum, longest, late;
	IMG_UINT32 t0 = PVRSRVClockus(), us;
	unsigned n;
	d_glFinish(ctx);			/* starts what has not been started */
	n = surfaces_finish();
	late += n;
	us = PVRSRVClockus() - t0;
	sum += us;
	if (us > longest) longest = us;
	if (++frames <= 10 || frames % 200 == 0) {
		gx_log("gl: flush %u waited %u us for the GPU (%u on average, at most %u), %u surfaces were not finished (%u so far)", frames,
			   (unsigned) us, frames <= 10 ? sum / frames : sum / (frames == 200 ? 190 : 200), longest, n, late);
		if (frames >= 10) sum = longest = 0;
	}
}

static void x_glFinish(void *ctx) { d_glFinish(ctx); surfaces_finish(); }
static void x_glFinishObjectAPPLE(void *ctx, GLenum object, GLint name) { x_glFinish(ctx); }

static const struct { short slot; void *f; } dispatch[] = {
	GX_DISPATCH
	{ 470, x_glFinishObjectAPPLE },
};
static const struct { void *of, *f; } instead[] = {
	{ d_glGetError, x_glGetError }, { d_glGetString, x_glGetString }, { d_glTexImage2D, x_glTexImage2D },
	{ d_glTexSubImage2D, x_glTexSubImage2D }, { d_glPixelStorei, x_glPixelStorei }, { d_glShaderSource, x_glShaderSource }, { d_glCompileShader, x_glCompileShader }, { d_glLinkProgram, x_glLinkProgram },
	{ d_glFlush, frame_done }, { d_glFinish, x_glFinish },
};

/* A slot without a function: eight bytes of code each that know their number. The answer is 0. */
__asm__(".text\n.syntax unified\n.thumb\n.align 3\n.thumb_func _gx_missing\n_gx_missing:\n.set slot, 0\n"
		".rept 914\nmovw r12, #slot\nb.w _gx_missing_common\n.set slot, slot + 1\n.endr\n"
		".thumb_func _gx_missing_common\n_gx_missing_common:\npush {r0, lr}\nmov r0, r12\nbl _gx_missing_log\nmovs r0, #0\nmovs r1, #0\n"
		"add sp, #4\npop {pc}\n");
extern const char gx_missing[];
__attribute__((used)) void gx_missing_log(unsigned slot)
{
	static unsigned char seen[SLOTS];
	if (slot < SLOTS && !seen[slot]) {
		seen[slot] = 1;
		gx_log("gl: slot %u has no function in the driver", slot);
	}
}

static void fill(void **table)
{
	unsigned i, k;
	for (i = 0; i < SLOTS; i++) table[i] = (void *) (((unsigned) gx_missing & ~1u) + 8 * i + 1);
	for (i = 0; i < sizeof(dispatch) / sizeof(dispatch[0]); i++) {
		void *f = dispatch[i].f;
		for (k = 0; k < sizeof(instead) / sizeof(instead[0]); k++)
			if (f == instead[k].of) f = instead[k].f;
		table[dispatch[i].slot] = f;
	}
}

/* ---------------------------------------------------------------- IOSurfaces */
typedef struct GX_SURFACE {
	GX_IMAGE i;			/* first: the driver's handle */
	struct GX_SURFACE *next;
	void *surface;			/* IOSurfaceRef, retained: neither the memory nor the id is used again meanwhile */
	unsigned id, plane, format, type;
} GX_SURFACE;
static GX_SURFACE *surfaces;

static struct {
	void *(*lookup)(unsigned id);
	void *(*base)(void *);
	void *(*plane_base)(void *, unsigned long);
	unsigned long (*row)(void *), (*plane_row)(void *, unsigned long), (*planes)(void *);
	void (*release)(const void *);
} ios;

static int ios_ready(void)
{
	static int state;
	if (!state) {
		void *h = dlopen("/System/Library/PrivateFrameworks/IOSurface.framework/IOSurface", RTLD_LAZY);
		void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_LAZY);
		ios.lookup = h ? dlsym(h, "IOSurfaceLookup") : 0;
		ios.base = h ? dlsym(h, "IOSurfaceGetBaseAddress") : 0;
		ios.plane_base = h ? dlsym(h, "IOSurfaceGetBaseAddressOfPlane") : 0;
		ios.row = h ? dlsym(h, "IOSurfaceGetBytesPerRow") : 0;
		ios.plane_row = h ? dlsym(h, "IOSurfaceGetBytesPerRowOfPlane") : 0;
		ios.planes = h ? dlsym(h, "IOSurfaceGetPlaneCount") : 0;
		ios.release = cf ? dlsym(cf, "CFRelease") : 0;
		state = ios.lookup && ios.base && ios.plane_base && ios.row && ios.plane_row && ios.planes && ios.release ? 1 : -1;
		if (state < 0) gx_log("gl: IOSurface functions are missing");
	}
	return state > 0;
}

static int surface_busy(const GX_SURFACE *s)	/* renders into it that the GPU has not finished */
{
	const PVRSRV_CLIENT_SYNC_INFO *sync = s->i.image.psMemInfo->psClientSyncInfo;
	const volatile PVRSRV_SYNC_DATA *d = sync ? sync->psSyncData : 0;
	return d && (int) (d->ui32WriteOpsPending - d->ui32WriteOpsComplete) > 0;
}

static void surface_wait(const GX_SURFACE *s)
{
	static int logs;
	SrvSysContext *sys = gx_gl_sys();
	IMG_UINT32 t0 = PVRSRVClockus();
	while (surface_busy(s)) {
		if (PVRSRVClockus() - t0 > 1000000) {
			if (logs++ < 10) gx_log("gl: surface %u: the GPU did not finish within a second", s->id);
			return;
		}
		if (PVRSRVEventObjectWait(sys->s3D.psConnection, sys->sHWInfo.sMiscInfo.hOSGlobalEvent) != PVRSRV_OK) PVRSRVWaitus(500);
	}
}

/*
 * Wait for all renders into surfaces of iOS. glFinish is not enough: iOS takes its surface off the framebuffer object
 * before it shows it, the driver only starts the render then, and glFinish waits for the target that is bound now.
 */
static unsigned surfaces_finish(void)
{
	unsigned n = 0;
	GX_SURFACE *s;
	for (;;) {
		pthread_mutex_lock(&lock);
		for (s = surfaces; s && !surface_busy(s); s = s->next) ;
		if (s) __sync_fetch_and_add(&s->i.refs, 1);
		pthread_mutex_unlock(&lock);
		if (!s) return n;
		surface_wait(s);
		KEGLUnbindImage(&s->i);
		if (++n > 32) return n;		/* the GPU hangs, or another thread keeps on drawing */
	}
}

static void surface_release(GX_IMAGE *i)	/* the last reference is gone */
{
	GX_SURFACE *s = (GX_SURFACE *) i, **p;
	int gone = 0;
	pthread_mutex_lock(&lock);
	for (p = &surfaces; *p; p = &(*p)->next)
		if (*p == s) {
			if (!i->refs) { *p = s->next; gone = 1; }	/* else found again in the meantime */
			break;
		}
	pthread_mutex_unlock(&lock);
	if (!gone) return;
	surface_wait(s);
	if (i->image.ui32Height == 960) gx_log("gl: surface %u given back", s->id);
	PVRSRVUnwrapExtMemory(&gx_gl_sys()->s3D, i->image.psMemInfo);
	ios.release(s->surface);
	free(s);
}

static PVRSRV_PIXEL_FORMAT pixel_format(unsigned format, unsigned type)
{
	int bytes = type == GL_UNSIGNED_BYTE || type == 0x8367;
	if (format == GL_BGRA_EXT && bytes) return PVRSRV_PIXEL_FORMAT_ARGB8888;
	if (format == GL_RGBA && bytes) return PVRSRV_PIXEL_FORMAT_ABGR8888;
	if (format == GL_RGB && type == GL_UNSIGNED_SHORT_5_6_5) return PVRSRV_PIXEL_FORMAT_RGB565;
	if (format == GL_BGRA_EXT && type == 0x8365) return PVRSRV_PIXEL_FORMAT_ARGB4444;
	if (format == GL_BGRA_EXT && type == 0x8366) return PVRSRV_PIXEL_FORMAT_ARGB1555;
	return PVRSRV_PIXEL_FORMAT_UNKNOWN;
}

/* Formats the driver does not take in place (8 bits: masks, video planes) are copied: right for as long as nobody draws there. */
static int surface_copy(GX_CONTEXT *ctx, unsigned target, unsigned w, unsigned h, unsigned format, unsigned type, const char *base, unsigned row)
{
	unsigned before = ctx->row_bytes;
	ctx->row_bytes = row;
	x_glTexImage2D(ctx, target, 0, format, w, h, 0, format, type, base);
	ctx->row_bytes = before;
	return 0;
}

/* v: surface id, target, internal format, width, height, format, type, plane, 0 */
static int surface_bind(GX_CONTEXT *ctx, const unsigned *v)
{
	static int logs, copies, failures, odd;
	SrvSysContext *sys = gx_gl_sys();
	PVRSRV_CLIENT_MEM_INFO *mem = IMG_NULL;
	unsigned id = v[0], target = v[1], w = v[3], h = v[4], format = v[5], type = v[6], plane = v[7], row;
	PVRSRV_PIXEL_FORMAT pf = pixel_format(format, type);
	GX_SURFACE *s;
	void *surface, *base;
	GLenum e;
	if (!ios_ready() || (target != GL_TEXTURE_2D && target != GL_RENDERBUFFER) || !w || !h) goto bad;
	GX_IN(ctx);
	watch(ctx, "before a surface");
	pthread_mutex_lock(&lock);
	for (s = surfaces; s; s = s->next)
		if (s->id == id && s->plane == plane && s->format == format && s->type == type && s->i.image.ui32Width == w && s->i.image.ui32Height == h) {
			__sync_fetch_and_add(&s->i.refs, 1);
			break;
		}
	pthread_mutex_unlock(&lock);
	if (!s) {
		surface = ios.lookup(id);
		if (!surface) goto bad;
		if (ios.planes(surface)) {
			base = ios.plane_base(surface, plane);
			row = ios.plane_row(surface, plane);
		} else {
			base = ios.base(surface);
			row = ios.row(surface);
		}
		if (!base || !row) { ios.release(surface); goto bad; }
		if (pf == PVRSRV_PIXEL_FORMAT_UNKNOWN || ((unsigned) base & 3) || (row & 3)) {	/* textures start and advance in 32-bit words */
			int r = target == GL_TEXTURE_2D ? surface_copy(ctx, target, w, h, format, type, base, row) : GLI_BAD_VALUE;
			if (copies++ < 12) gx_log("gl: surface %u, %ux%u, format %#x type %#x: copied, result %d", id, w, h, format, type, r);
			ios.release(surface);
			return r;
		}
		if (PVRSRVWrapExtMemory(&sys->s3D, sys->hDevMemContext, row * h, (unsigned) base & 4095, IMG_FALSE, IMG_NULL, base,
								PVRSRV_MEM_READ | PVRSRV_MEM_WRITE, &mem) != PVRSRV_OK || !(s = calloc(1, sizeof(*s)))) {
			if (mem) PVRSRVUnwrapExtMemory(&sys->s3D, mem);
			ios.release(surface);
			goto bad;
		}
		s->surface = surface;
		s->id = id;
		s->plane = plane;
		s->format = format;
		s->type = type;
		s->i.refs = 1;
		s->i.release = surface_release;
		s->i.image.ui32Width = w;
		s->i.image.ui32Height = h;
		s->i.image.ePixelFormat = pf;
		s->i.image.ui32Stride = row;
		s->i.image.pvLinSurfaceAddress = base;
		s->i.image.ui32HWSurfaceAddress = mem->sDevVAddr.uiAddr;
		s->i.image.psMemInfo = mem;
		s->i.image.hImage = &s->i;
		pthread_mutex_lock(&lock);
		s->next = surfaces;
		surfaces = s;
		pthread_mutex_unlock(&lock);
		if ((((unsigned) base & 127) || (row & 31)) && odd++ < 10)	/* fine as a texture; as a render target it would not be */
			gx_log("gl: surface %u at %08x, %u bytes a row: only good as a texture", id, (unsigned) base, row);
		if (logs++ < 30) gx_log("gl: surface %u, %ux%u, %u bytes a row, format %#x type %#x, target %#x: %08x here, %08x for the GPU", id, w, h, row,
								format, type, target, (unsigned) base, (unsigned) mem->sDevVAddr.uiAddr);
	}
	if (target == GL_RENDERBUFFER) glEGLImageTargetRenderbufferStorageOES(target, &s->i);
	else glEGLImageTargetTexture2DOES(target, &s->i);
	e = glGetError();
	KEGLUnbindImage(&s->i);				/* the driver holds its own reference */
	if (e == GL_NO_ERROR) return 0;
	gx_log("gl: surface %u: the driver does not take it, error %#x", id, (unsigned) e);
bad:
	if (failures++ < 20) gx_log("gl: surface %u, target %#x, %ux%u, format %#x type %#x plane %u: failed", id, target, w, h, format, type, plane);
	return GLI_BAD_VALUE;
}

/* ---------------------------------------------------------------- libGFXShared: our driver and our device */
static int gfx_create_shared(void *device, void **shared) { *shared = calloc(1, sizeof(GX_SHARE)); return *shared ? 0 : GLI_BAD_ALLOC; }
static int gfx_destroy_shared(void *shared) { free(shared); return 0; }
static int gfx_nothing(void) { return 0; }

static int gfx_register(void)
{
	static int state;
	char *(*plugins)(void) = dlsym(RTLD_DEFAULT, "gfxGetPlugins");
	unsigned code = (unsigned) plugins & ~1u, i;
	void **plugin, **device;
	if (state) return state > 0;
	state = -1;
	/* The functions that add an entry are not exported. They follow the one that is; make sure they are the ones we know. */
	if (!plugins || *(unsigned short *) (code + 0xD0) != 0xB5B0 || *(unsigned short *) (code + 0x118) != 0xB590) {
		gx_log("gl: libGFXShared is not the known one");
		return 0;
	}
	plugin = ((void **(*)(void)) (code + 0x118 + 1))();
	device = ((void **(*)(void)) (code + 0xD0 + 1))();
	if (!plugin || !device) return 0;
	for (i = 280 / 4; i < 760 / 4; i++) plugin[i] = gfx_nothing;	/* driver functions; only the shared state is used without GLEngine */
	strcpy((char *) plugin + 4, "GLENGINE");
	plugin[264 / 4] = (void *) (GX_RENDERER & 0xFFFF00);
	plugin[268 / 4] = (void *) 1;
	plugin[272 / 4] = (void *) 1;
	plugin[320 / 4] = gfx_create_shared;
	plugin[324 / 4] = gfx_destroy_shared;
	device[4 / 4] = plugin;
	device[8 / 4] = (void *) (GX_RENDERER & ~0xFFu);
	device[12 / 4] = (void *) 1;
	device[16 / 4] = device;
	state = 1;
	return 1;
}

/* ---------------------------------------------------------------- what gleng.c exports for OpenGLES.framework */
int gx_eagl_pixel_format(void **pf)
{
	unsigned *p;
	if (!gx_gl_sys() || !gfx_register() || !(p = calloc(1, 64))) return 0;
	p[1] = GX_RENDERER;
	((unsigned char *) p)[9] = 1;	/* accelerated: EAGLSharegroup takes no other */
	*pf = p;
	return 1;
}

/* shared: libGFXShared's object, with ours at +296; table, table2: EAGLContext's functions; api: 8 = ES 2.0, 4 = ES 1.1 */
EXPORT int gliCreateContextWithShared(void **ctx, void *pf, char *shared, void **table, void **table2, unsigned api)
{
	static int number;
	SrvSysContext *sys = gx_gl_sys();
	GX_SHARE *share = shared ? *(GX_SHARE **) (shared + 296) : 0;
	GX_CONTEXT *c;
	*ctx = 0;
	if (!sys || !share || api != 8) {
		gx_log("gl: no context: api %u, share group %p", api, share);
		return GLI_BAD_VALUE;
	}
	pthread_once(&once, init_once);
	if (!(c = calloc(1, sizeof(*c)))) return GLI_BAD_ALLOC;
	pthread_mutex_lock(&lock);
	c->d = gx_drawable_create(sys, 32, 32);		/* never drawn to: iOS only uses framebuffer objects */
	if (c->d) c->gc = gx_context_create(sys, share->first ? share->first->gc : IMG_NULL);
	if (c->gc) {
		c->share = share;
		c->next = share->first;
		share->first = c;
		c->number = ++number;
	}
	pthread_mutex_unlock(&lock);
	gx_log("gl: context %d %s, shares with %d", c->number, c->gc ? "created" : "FAILED", c->next ? c->next->number : 0);
	if (!c->gc) return GLI_BAD_ALLOC;
	fill(table);
	if (table2) fill(table2);
	*ctx = c;
	return 0;
}

EXPORT int gliDestroyContext(GX_CONTEXT *c)
{
	GX_CONTEXT **p;
	EGLContextHandle gc;
	if (!c || !c->gc) return 0;
	gx_log("gl: context %d destroyed", c->number);
	if (pthread_getspecific(key) == c) make_current(IMG_NULL);
	pthread_mutex_lock(&lock);
	for (p = &c->share->first; *p; p = &(*p)->next)
		if (*p == c) { *p = c->next; break; }
	gc = c->gc;
	c->gc = IMG_NULL;
	pthread_mutex_unlock(&lock);
	sGLES2FunctionTable.pfnGLESDestroyGC(gc);	/* may release surfaces, which takes the lock */
	gx_drawable_destroy(gx_gl_sys(), c->d);
	return 0;
}

EXPORT int gliSetInteger(GX_CONTEXT *c, int name, const unsigned *v)
{
	static int logs;
	if (!c || !c->gc) return GLI_BAD_VALUE;
	switch (name) {
	case 910: return surface_bind(c, v);
	case 921:					/* target, upside down? QuartzCore always says no */
		if (v[1]) gx_log("gl: target %#x wants to be drawn upside down, which we cannot do", v[0]);
		return 0;
	case 705: frame_done(c); return 0;		/* the frame goes to the display */
	}
	if (logs++ < 20) gx_log("gl: gliSetInteger %d = %u (nothing done)", name, v ? v[0] : 0);
	return 0;
}

EXPORT int gliGetInteger(GX_CONTEXT *c, int name, unsigned *v)
{
	static int logs;
	if (logs++ < 20) gx_log("gl: gliGetInteger %d (answer 0)", name);
	if (v) *v = 0;
	return 0;
}
