/*
 * GLENGINE and iOS's EAGL (D-043 step 4): what OpenGLES.framework and libGFXShared of 10B329 want from a GL plugin, on top
 * of IMG's GLES 2.0 driver. The interfaces are described in docs/hw/gpu-gles.md.
 *
 *   gliChoosePixelFormat          one renderer; its driver and its device are registered in libGFXShared
 *   gliCreateContextWithShared    a context of the driver, and the table of GL functions that EAGLContext calls through
 *   gliSetInteger 910             an IOSurface as a texture or a render buffer, in place (an "EGL image" for the driver)
 *
 * This file is compiled twice: with GX_ES1 for the driver of OpenGL ES 1.1 (gx_es1.h, D-097). A context and its share group belong to one of
 * the two drivers, so each copy has its own lists; the other one gets the calls of iOS first and hands them on.
 */
#include <pthread.h>
#include <string.h>
#include <stdio.h>
#include <dlfcn.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include "egl_internal.h"
#include "srv.h"
#define GL_GLEXT_PROTOTYPES
#if defined(GX_ES1)
#include "gx_es1.h"
#else
#include "drvgl2.h"
#include "drvgl2ext.h"
#endif
#include "gx_gl.h"
#include "gx.h"

#define EXPORT __attribute__((visibility("default")))
#define SLOTS 914
#define GLI_BAD_ALLOC 10016
#define GLI_BAD_VALUE 10008
#define GX_RENDERER 0x00020700u		/* driver id = id & 0xffff00, device id = id & ~0xff */

#if defined(GX_ES1)
extern const IMG_OGLES1EGL_Interface sGLES1FunctionTable;
#define driver sGLES1FunctionTable
#define ES1 1
#define ES_NAME "1.1"
#else
extern const IMG_OGLES2EGL_Interface sGLES2FunctionTable;
#define driver sGLES2FunctionTable
#define ES1 0
#define ES_NAME "2.0"
#endif

typedef struct GX_SHARE { struct GX_CONTEXT *first; } GX_SHARE;		/* contexts that share their objects */
#define FBOS 24
typedef struct GX_CONTEXT {		/* the "GLI context". Never freed: another thread may still have it as its last one */
	int es1;			/* whose it is */
	EGLContextHandle gc;
	GX_DRAWABLE *d;
	GX_SHARE *share;
	struct GX_CONTEXT *next;
	pthread_t owner;		/* the thread that made it current last */
	GLenum error;			/* seen by the watch below, not yet by the caller */
	int number;
	unsigned row_bytes;		/* GL_UNPACK_ROW_BYTES_APPLE; 0 = as the alignment says */
	GLuint fbo;			/* D-061: bound now */
	/* those with a surface as large as the screen (name: iOS's texture), or with a renderbuffer (name), which may be a window */
	struct GX_FBO { GLuint fbo, name, small; int rb; } fbos[FBOS];	/* small: our texture, if it is in use */
	int want;			/* the bound one is a window that may need its next buffer */
	int small;			/* the bound one has a small picture */
	int view[4], cut[4], view_set, cut_set;	/* viewport and scissor as iOS asked for them */
	GLuint read;			/* framebuffer object for reading, gx_more.h; and what resolving needs */
	struct { GLuint fbo, name; } multi[16];	/* those with a renderbuffer (name) that has samples */
	GLuint copy, vao, corners;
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
		driver.pfnGLESFlushBuffersGC(old->gc, IMG_NULL, IMG_TRUE, IMG_FALSE, IMG_TRUE);
		driver.pfnGLESMakeUnCurrentGC();
		old->owner = 0;
	}
	if (c && c->gc) {
		driver.pfnGLESMakeCurrentGC(&c->d->surface, &c->d->surface, c->gc);
		c->owner = pthread_self();
	}
	pthread_setspecific(key, c);
}

/*
 * The driver's errors belong in the log: iOS hardly ever asks for them. They are kept for a caller that does. The driver keeps its first
 * error until somebody asks, so once a frame is enough; galaxys_gl bit 16384 asks after every call and names it.
 */
#if !defined(GX_ES1)
int gx_careful;
#endif
static void watch(GX_CONTEXT *c, const char *name)
{
	static int logs;
	GLenum e = glGetError();
	if (e == GL_NO_ERROR) return;
	if (c->error == GL_NO_ERROR) c->error = e;
	if (logs++ < 60) gx_log("gl: %s: error %#x (context %d, ES " ES_NAME ")", name, (unsigned) e, c->number);
}

#define GX_IN(ctx) do { if (gx_mine(key) != (ctx)) make_current(ctx); } while (0)
#define GX_OUT(name) do { if (gx_careful) watch(ctx, name); } while (0)
#include "gx_small.h"
#if defined(GX_ES1)
#include "gx_dispatch1.h"
#else
#include "gx_dispatch.h"
#endif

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

/* Applications ask for limits of extensions that only Apple's driver has. The answer is 0, and no error, as for "none". */
static void x_glGetIntegerv(void *ctx, GLenum name, GLint *v)
{
	static int logs;
	GX_CONTEXT *c = ctx;
	GLenum e;
	GX_IN(ctx);
	if (c->small && v && ((name == GL_VIEWPORT && c->view_set) || (name == GL_SCISSOR_BOX && c->cut_set))) {
		memcpy(v, name == GL_VIEWPORT ? c->view : c->cut, 4 * sizeof(*v));
		return;
	}
	watch(c, "before glGetIntegerv");
	if (name == 0x8CAA && v) {			/* READ_FRAMEBUFFER_BINDING_APPLE */
		*v = c->read;
		return;
	}
	if (name == 0x8D57 && !ES1) name = 0x9135;	/* MAX_SAMPLES_APPLE, _IMG */
	glGetIntegerv(name, v);
	if ((e = glGetError()) == GL_NO_ERROR) return;
	if (v) *v = 0;
	if (logs++ < 20) gx_log("gl: glGetIntegerv %#x: error %#x, not known to the driver, answer 0", (unsigned) name, (unsigned) e);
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
 * Opaque pictures of 16 bits (the thumbnails of photos and wallpapers) come as BGRA with 5_5_5_1. The words are x1R5G5B5, with x = 0 (found
 * in the memory of iOS in QEMU, compared with what it showed); QuartzCore ignores alpha for them. ES knows 5_5_5_1 for RGBA only: R5G5B5A1.
 */
#define BGRA_555(format, type) ((format) == GL_BGRA_EXT && (type) == GL_UNSIGNED_SHORT_5_5_5_1)
static char *rows_begin(GX_CONTEXT *c, GLsizei w, GLsizei h, GLenum *form, GLenum type, const void **data, GLint *align)
{
	static int logs;
	GLenum format = *form;
	unsigned line = w * pixel_bytes(format, type), y, x, from;
	char *copy;
	*align = 4;
	if (BGRA_555(format, type)) {
		*form = GL_RGBA;
		if (!*data || w <= 0 || h <= 0) return 0;
		GX_IN(c);
		glGetIntegerv(GL_UNPACK_ALIGNMENT, align);
		from = c->row_bytes ? c->row_bytes : (line + *align - 1) & ~(unsigned) (*align - 1);
		if (from < line || !(copy = malloc(line * h))) {
			if (logs++ < 10) gx_log("gl: image %dx%d of 16 bits with rows of %u bytes: cannot be read", (int) w, (int) h, from);
			*form = format;
			return 0;
		}
		for (y = 0; y < (unsigned) h; y++) {
			const unsigned short *a = (const void *) ((const char *) *data + y * from);
			unsigned short *b = (void *) (copy + y * line);
			for (x = 0; x < (unsigned) w; x++) b[x] = (unsigned short) (a[x] << 1 | 1);
		}
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		*data = copy;
		return copy;
	}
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

static void window_ready(GX_CONTEXT *c);
#define GX_WINDOW_IN(ctx) do { if (((GX_CONTEXT *) (ctx))->want) window_ready(ctx); } while (0)	/* before anything that draws or reads */

static int drawn;		/* something was drawn since the last frame */
static int loaded;		/* textures since the last frame: the driver writes them to device memory in the next draws */
static void loaded_more(IMG_UINT32 t0, GLsizei w, GLsizei h, GLenum format, GLenum type, const void *data)
{
	if (!data) return;
	loaded++;
	gx_stats.tex++;
	gx_stats.tex_kib += (w * h * pixel_bytes(format, type) + 512) >> 10;
	gx_stats.tex_us += PVRSRVClockus() - t0;
}

static void x_glDrawArrays(void *ctx, GLenum mode, GLint first, GLsizei n)
{
	IMG_UINT32 t0 = loaded ? PVRSRVClockus() : 0;
	drawn = 1;
	GX_WINDOW_IN(ctx);
	d_glDrawArrays(ctx, mode, first, n);
	if (loaded) gx_stats.draw_us += PVRSRVClockus() - t0;
}

static void x_glDrawElements(void *ctx, GLenum mode, GLsizei n, GLenum type, const GLvoid *at)
{
	IMG_UINT32 t0 = loaded ? PVRSRVClockus() : 0;
	drawn = 1;
	GX_WINDOW_IN(ctx);
	d_glDrawElements(ctx, mode, n, type, at);
	if (loaded) gx_stats.draw_us += PVRSRVClockus() - t0;
}

/* once a frame: what the textures of this one cost, if it was much, and now and then the sums */
static void loaded_report(unsigned frame)
{
	static struct gx_stats last;
	static unsigned lines;
	struct gx_stats n = gx_stats;
	unsigned us = n.tex_us - last.tex_us + n.draw_us - last.draw_us;
	if (us >= 8000 && lines < 150) {
		lines++;
		gx_log("gl: frame %u: %u textures (%u direct), %u KiB: %u us copying, %u us in draws; memory: %u new, %u KiB, %u us; %u used again; %u freed, %u us",
			   frame, n.tex - last.tex, n.direct - last.direct, n.tex_kib - last.tex_kib, n.tex_us - last.tex_us, n.draw_us - last.draw_us, n.mem - last.mem,
			   n.mem_kib - last.mem_kib, n.mem_us - last.mem_us, n.again - last.again, n.freed - last.freed, n.free_us - last.free_us);
	}
	if (frame % 100 == 0)
		gx_log("gl: %u frames so far: %u textures (%u direct), %u KiB: %u ms copying, %u ms in draws; memory: %u new, %u ms; %u used again; %u freed, %u ms",
			   frame, n.tex, n.direct, n.tex_kib, n.tex_us / 1000, n.draw_us / 1000, n.mem, n.mem_us / 1000, n.again, n.freed, n.free_us / 1000);
	last = n;
	loaded = drawn = 0;
}

/*
 * The driver copies a picture into a buffer of its own and at the next draw from there to device memory, in an order that suits
 * the GPU. That took most of a second for a screen on the phone (run 0099). A picture that is not a power of two (so it cannot
 * repeat or have mipmaps) goes straight to device memory here, row after row, and the texture reads it there, as with an
 * IOSurface. galaxys_gl bit 512: off.
 */
typedef struct GX_OWN {
	GX_IMAGE i;
	PVRSRV_CLIENT_MEM_INFO *mem, part;	/* part: a piece of a chunk looks like memory of its own */
	struct chunk *chunk;
	unsigned first, pages;
	GX_SHARE *share;
	struct GX_NAME *name;
} GX_OWN;
/*
 * What we know about a texture. The driver's names are multiples of 70001, so 4096 in a row fall into different places. A
 * texture whose place is taken goes the driver's way.
 */
typedef struct GX_NAME {
	unsigned name;
	GX_OWN *own;				/* its memory, if it is ours now */
	unsigned short w, h;		/* glTexImage2D came without a picture: QuartzCore brings it with glTexSubImage2D */
	GLint internal;
} GX_NAME;
#define NAMES 4096
static GX_NAME names[NAMES], no_name;

static GX_NAME *bound_name(GX_CONTEXT *c)	/* &no_name: not one we look after */
{
	static GX_SHARE *first;		/* names are only unique within a share group: we look after the first one */
	GX_NAME *t;
	GLint name = 0;
	no_name.w = 0;
	if (!first) first = c->share;
	if (c->share != first) return &no_name;
	GX_IN(c);
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &name);
	t = &names[(unsigned) name % NAMES];
	if (!name) return &no_name;
	if (t->name != (unsigned) name) {
		if (t->own) return &no_name;
		t->name = name;
		t->w = 0;
	}
	return t;
}

static unsigned row_from(GX_CONTEXT *c, unsigned line)	/* bytes from one row of the caller's picture to the next */
{
	GLint align = 4;
	if (c->row_bytes) return c->row_bytes;
	glGetIntegerv(GL_UNPACK_ALIGNMENT, &align);
	return (line + align - 1) & ~(unsigned) (align - 1);
}

static void rows_copy(char *to, unsigned row, const char *data, unsigned from, unsigned line, unsigned h)
{
	unsigned y;
	if (from == row) memcpy(to, data, row * (h - 1) + line);
	else for (y = 0; y < h; y++) memcpy(to + y * row, data + y * from, line);
	__asm__ volatile("dsb sy" ::: "memory");
}

/*
 * Memory from the kernel costs milliseconds, however small the piece. So textures up to 512 KiB are pieces of chunks of 1 MiB,
 * which stay. What is given back is free gx_lag frames later: by then the GPU has finished this one (frame_done).
 */
#define CHUNKS 12
#define CHUNK_PAGES 256
#define PAGE_USED ~0u
static struct chunk { PVRSRV_CLIENT_MEM_INFO *mem; unsigned from[CHUNK_PAGES]; } chunks[CHUNKS];	/* from: the frame from which a page is free */
static pthread_mutex_t chunk_lock = PTHREAD_MUTEX_INITIALIZER;

static int chunk_new(struct chunk *k)
{
	SrvSysContext *sys = gx_gl_sys();
	if (PVRSRVAllocDeviceMem(&sys->s3D, sys->hGeneralHeap, PVRSRV_MEM_READ | PVRSRV_MEM_WRITE, CHUNK_PAGES * 4096, 4096, &k->mem) == PVRSRV_OK) return 1;
	k->mem = 0;
	return 0;
}

static int chunk_piece(GX_OWN *o, unsigned size)
{
	static int began;
	unsigned pages = (size + 4095) / 4096, p, n;
	struct chunk *k;
	if (pages > CHUNK_PAGES / 2) return 0;
	pthread_mutex_lock(&chunk_lock);
	if (!began) for (began = 1, k = chunks; k < chunks + 4; k++) chunk_new(k);
	for (k = chunks; k < chunks + CHUNKS; k++) {
		if (!k->mem && !chunk_new(k)) break;
		for (p = n = 0; p < CHUNK_PAGES && n < pages; p++) n = k->from[p] != PAGE_USED && (int) (gx_frame - k->from[p]) >= 0 ? n + 1 : 0;
		if (n < pages) continue;
		o->chunk = k;
		o->first = p - pages;
		o->pages = pages;
		for (p = o->first; p < o->first + pages; p++) k->from[p] = PAGE_USED;
		o->part = *k->mem;
		o->part.pvLinAddr = (char *) k->mem->pvLinAddr + o->first * 4096;
		o->part.sDevVAddr.uiAddr += o->first * 4096;
		o->part.uAllocSize = pages * 4096;
		o->mem = &o->part;
		break;
	}
	pthread_mutex_unlock(&chunk_lock);
	return o->mem != 0;
}

static void own_free(GX_OWN *o)
{
	unsigned p;
	if (o->chunk) {
		pthread_mutex_lock(&chunk_lock);
		for (p = o->first; p < o->first + o->pages; p++) o->chunk->from[p] = gx_frame + gx_lag;
		pthread_mutex_unlock(&chunk_lock);
	} else if (o->mem) PVRSRVFreeDeviceMem(&gx_gl_sys()->s3D, o->mem);
	free(o);
}

static void own_release(GX_IMAGE *i)		/* the driver drops its reference when the GPU no longer needs the texture */
{
	GX_OWN *o = (GX_OWN *) i;
	__sync_bool_compare_and_swap(&o->name->own, o, 0);
	own_free(o);
}

static PVRSRV_PIXEL_FORMAT pixel_format(unsigned format, unsigned type);
static int load_direct(GX_CONTEXT *c, GLenum target, GLint level, GLint internal, unsigned w, unsigned h, GLint border, GLenum format, GLenum type,
					   const char *data)
{
	SrvSysContext *sys = gx_gl_sys();
	unsigned line = w * 4, from, row = ((w + 7) & ~7u) * 4;
	GX_NAME *t;
	GX_OWN *o;
	if (!gx_direct || !data || target != GL_TEXTURE_2D || level || border || !w || !h || w > 2048 || h > 2048) return 0;
	if ((type != GL_UNSIGNED_BYTE && type != 0x8367) || (format != GL_BGRA_EXT && format != GL_RGBA)) return 0;
	if (internal != GL_RGBA && internal != GL_BGRA_EXT && internal != 0x8058) return 0;
	if (!(w & (w - 1)) && !(h & (h - 1))) return 0;
	if ((t = bound_name(c)) == &no_name) return 0;
	from = row_from(c, line);
	if (from < line || !(o = calloc(1, sizeof(*o)))) return 0;
	if (!chunk_piece(o, row * h) &&
		PVRSRVAllocDeviceMem(&sys->s3D, sys->hGeneralHeap, PVRSRV_MEM_READ | PVRSRV_MEM_WRITE, row * h, 128, &o->mem) != PVRSRV_OK) {
		free(o);
		return 0;
	}
	rows_copy(o->mem->pvLinAddr, row, data, from, line, h);
	o->name = t;
	o->share = c->share;
	o->i.refs = 1;
	o->i.release = own_release;
	o->i.image.ui32Width = w;
	o->i.image.ui32Height = h;
	o->i.image.ePixelFormat = pixel_format(format, type);
	o->i.image.ui32Stride = row;
	o->i.image.pvLinSurfaceAddress = o->mem->pvLinAddr;
	o->i.image.ui32HWSurfaceAddress = o->mem->sDevVAddr.uiAddr;
	o->i.image.psMemInfo = o->mem;
	o->i.image.hImage = &o->i;
	watch(c, "before a texture");
	glEGLImageTargetTexture2DOES(target, &o->i);
	if (glGetError() != GL_NO_ERROR) {
		static int logs;
		if (logs++ < 5) gx_log("gl: texture %u, %ux%u: the driver does not take it directly", t->name, w, h);
		KEGLUnbindImage(&o->i);
		return 0;
	}
	t->own = o;
	KEGLUnbindImage(&o->i);			/* the driver holds its own reference */
	gx_stats.direct++;
	return 1;
}

static void large_forget(GX_CONTEXT *c, GLuint name);
static void x_glDeleteTextures(void *ctx, GLsizei n, const GLuint *list)
{
	GX_CONTEXT *c = ctx;
	GLsizei i;
	int k;
	for (i = 0; i < n; i++) {
		for (k = 0; list[i] && k < FBOS; k++) if (c->fbos[k].name == list[i] && !c->fbos[k].rb) c->fbos[k].fbo = c->fbos[k].name = 0;
		if (list[i]) large_forget(ctx, list[i]);
		GX_NAME *t = &names[list[i] % NAMES];
		if (t->name == list[i] && (!t->own || t->own->share == ((GX_CONTEXT *) ctx)->share)) { t->own = 0; t->name = t->w = 0; }
	}
	d_glDeleteTextures(ctx, n, list);
}

static void x_glTexImage2D(void *ctx, GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLint border, GLenum format,
						   GLenum type, const GLvoid *data)
{
	GLint align;
	IMG_UINT32 t0 = PVRSRVClockus();
	char *copy;
	GX_NAME *t = target == GL_TEXTURE_2D && !level ? bound_name(ctx) : &no_name;
	static int logs;
	if (target == GL_TEXTURE_2D && !level) large_forget(ctx, 0);
	t->own = 0;				/* the driver keeps the old picture for as long as the GPU needs it */
	t->w = 0;
	if (!data && !border && w > 0 && h > 0 && w <= 2048 && h <= 2048) {
		t->w = w;
		t->h = h;
		t->internal = internal;
	}
	if (load_direct(ctx, target, level, internal, w, h, border, format, type, data)) {
		loaded_more(t0, w, h, format, type, data);
		return;
	}
	if (gx_direct && logs < 24 && logs++ >= 0)
		gx_log("gl: texture %u, %dx%d level %d, internal %#x format %#x type %#x%s: the driver's way", t->name, (int) w, (int) h, (int) level,
			   (unsigned) internal, format, type, data ? "" : ", no picture yet");
	copy = rows_begin(ctx, w, h, &format, type, &data, &align);
	if (format == GL_BGRA_EXT && internal == GL_RGBA) internal = GL_BGRA_EXT;
	if (internal == 0x8058 /* RGBA8 */) internal = format;
	d_glTexImage2D(ctx, target, level, internal, w, h, border, format, plain_type(type), data);
	rows_done(copy, align);
	loaded_more(t0, w, h, format, type, data);
}

static void ahead_wait(int release);
static void quiet(void *ctx)		/* no draw still wants the old picture of a texture, and there is only one */
{
	if (drawn) d_glFinish(ctx);
	ahead_wait(0);
}

static void x_glTexSubImage2D(void *ctx, GLenum target, GLint level, GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type,
							  const GLvoid *data)
{
	GLint align;
	IMG_UINT32 t0 = PVRSRVClockus();
	char *copy;
	GX_NAME *t = target == GL_TEXTURE_2D && !level && data && w > 0 && h > 0 ? bound_name(ctx) : &no_name;
	GX_OWN *o = t->own;
	if (o && x >= 0 && y >= 0 && (unsigned) (x + w) <= o->i.image.ui32Width && (unsigned) (y + h) <= o->i.image.ui32Height &&
		(type == GL_UNSIGNED_BYTE || type == 0x8367) && pixel_format(format, type) == o->i.image.ePixelFormat && row_from(ctx, w * 4) >= (unsigned) w * 4) {
		quiet(ctx);
		rows_copy((char *) o->mem->pvLinAddr + y * o->i.image.ui32Stride + x * 4, o->i.image.ui32Stride, data, row_from(ctx, w * 4), w * 4, h);
		loaded_more(t0, w, h, format, type, data);
		return;
	}
	if (t->w == w && t->h == h && !x && !y) {
		t->w = 0;
		if (load_direct(ctx, target, 0, t->internal, w, h, 0, format, type, data)) {
			loaded_more(t0, w, h, format, type, data);
			return;
		}
	}
	if (o) quiet(ctx);
	t->w = 0;				/* the driver has a part of the picture now */
	copy = rows_begin(ctx, w, h, &format, type, &data, &align);
	d_glTexSubImage2D(ctx, target, level, x, y, w, h, format, plain_type(type), data);
	rows_done(copy, align);
	loaded_more(t0, w, h, format, type, data);
}

#if !defined(GX_ES1)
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

/*
 * The chip takes 8 attributes for a vertex, Apple's 16. A program that gives names numbers from 8 on is fine as long as it does not
 * use those names: Maps gives all its numbers to each of its programs. The log says if one is used.
 */
static struct { GLuint program, at; char name[40]; } highs[64];
static void x_glBindAttribLocation(void *ctx, GLuint program, GLuint at, const GLchar *name)
{
	int i;
	if (at < 8 || at > 15) {
		d_glBindAttribLocation(ctx, program, at, name);
		return;
	}
	pthread_mutex_lock(&lock);
	for (i = 0; i < 64 && highs[i].program; i++) ;
	if (i < 64) {
		highs[i].program = program;
		highs[i].at = at;
		strncpy(highs[i].name, name, sizeof(highs[i].name) - 1);
	}
	pthread_mutex_unlock(&lock);
}

static void highs_report(void *ctx, GLuint program)
{
	static int logs;
	int i;
	for (i = 0; i < 64; i++) if (highs[i].program == program) {
		int at = d_glGetAttribLocation(ctx, program, highs[i].name);
		if (at >= 0 && logs++ < 20) gx_log("gl: program %u uses attribute %s as number %u, which the chip does not have (it is %d)", (unsigned) program,
										   highs[i].name, (unsigned) highs[i].at, at);
		highs[i].program = 0;
	}
}

static void x_glLinkProgram(void *ctx, GLuint program)
{
	static int logs, good;
	char text[400];
	GLint ok = 1;
	IMG_UINT32 t0 = PVRSRVClockus();
	d_glLinkProgram(ctx, program);
	glGetProgramiv(program, GL_LINK_STATUS, &ok);
	highs_report(ctx, program);
	if (ok) {
		if (good++ < 40) gx_log("gl: program %u linked in %u us (%d so far)", (unsigned) program, (unsigned) (PVRSRVClockus() - t0), good);
		return;
	}
	if (logs++ >= 10) return;
	glGetProgramInfoLog(program, sizeof(text), 0, text);
	log_text("program does not link", text, 4);
	(void) glGetError();
}
#endif

/*
 * After glFlush iOS hands the surface over to the display or to another process, and on its hardware the kernel orders the
 * work of all of them. Here the display does so for its own surfaces: it is told of the render (surfaces_ahead), and the next
 * frame is prepared while the GPU draws this one. Nobody else knows that a render is under way, so for all other surfaces a
 * flush waits. galaxys_gl bit 1024: it always does.
 */
static unsigned surfaces_finish(void), surfaces_ahead(unsigned *left);
static void surfaces_note(unsigned frame, const char *when);
static void frame_done(void *ctx)
{
	static unsigned frames, sum, longest, late, ahead;
	IMG_UINT32 t0 = PVRSRVClockus(), us;
	unsigned n;
	GX_IN(ctx);
	watch(ctx, "a frame");
	if (gx_lag > 1) {
		ahead_wait(1);			/* one frame ahead, not more */
		surfaces_note(frames + 1, "before");
		d_glFlush(ctx);			/* starts what has not been started */
		surfaces_note(frames + 1, "after");
		n = surfaces_ahead(&ahead);
	} else {
		d_glFinish(ctx);
		n = surfaces_finish();
	}
	late += n;
	us = PVRSRVClockus() - t0;
	sum += us;
	if (us > longest) longest = us;
	gx_frame++;
	loaded_report(frames + 1);
	if (++frames <= 10 || frames % 200 == 0) {
		gx_log("gl: flush %u waited %u us for the GPU (%u on average, at most %u), %u surfaces were not finished (%u so far), %u left to the display", frames,
			   (unsigned) us, frames <= 10 ? sum / frames : sum / (frames == 200 ? 190 : 200), longest, n, late, ahead);
		if (frames >= 10) sum = longest = 0;
	}
}

/*
 * D-061: the panel shows 480x720 of iOS's 640x960. Its frame buffers hold the small picture (surface_small), and while one of
 * them is drawn to, viewport and scissor are converted here. iOS knows nothing of it. Everything else keeps its size.
 */
#if !defined(GX_ES1)
int gx_small, gx_windows, gx_large_h = 960;
#endif
static void x_glViewport(void *ctx, GLint x, GLint y, GLsizei w, GLsizei h)
{
	static int logs;
	GX_CONTEXT *c = ctx;
	int v[4] = { x, y, w, h };
	memcpy(c->view, v, sizeof(v));
	c->view_set = 1;
	if (c->small) {
		if (w && logs < 20 && (logs < 2 || small_inexact(v)) && logs++ >= 0)
			gx_log("gl: small picture: viewport %d,%d %dx%d%s", v[0], v[1], v[2], v[3], small_inexact(v) ? ", not a multiple of 4" : "");
		small_region(c->view, v);
	}
	d_glViewport(ctx, v[0], v[1], v[2], v[3]);
}

static void x_glScissor(void *ctx, GLint x, GLint y, GLsizei w, GLsizei h)
{
	static int logs;
	GX_CONTEXT *c = ctx;
	int v[4] = { x, y, w, h };
	memcpy(c->cut, v, sizeof(v));
	c->cut_set = 1;
	if (c->small && w >= 0 && h >= 0) {
		small_region(c->cut, v);
		if (w && (w != GX_LARGE_W || h != GX_LARGE_H) && logs < 20 && logs++ >= 0)
			gx_log("gl: small picture: scissor %d,%d %dx%d -> %d,%d %dx%d", (int) x, (int) y, (int) w, (int) h, v[0], v[1], v[2], v[3]);
	}
	d_glScissor(ctx, v[0], v[1], v[2], v[3]);
}

static void target_small(GX_CONTEXT *c, int small)
{
	if (c->small == small) return;
	c->small = small;
	if (c->view_set) x_glViewport(c, c->view[0], c->view[1], c->view[2], c->view[3]);
	if (c->cut_set) x_glScissor(c, c->cut[0], c->cut[1], c->cut[2], c->cut[3]);
}

static struct GX_FBO *fbo_find(GX_CONTEXT *c, GLuint fbo)	/* 0: the place of a free one; NULL: not there */
{
	int i;
	for (i = 0; i < FBOS; i++) if (c->fbos[i].fbo == fbo) return &c->fbos[i];
	return 0;
}

/*
 * iOS puts its texture into a framebuffer object once and then only binds the object. So this looks at every use whether the
 * surface has been on the panel by now, and takes our texture with the small picture instead from then on.
 */
static GLuint surface_small(GX_CONTEXT *c, GLuint name);
static struct GX_WINDOW *window_find(const GX_CONTEXT *c, GLuint name);
static void fbo_used(GX_CONTEXT *c)
{
	struct GX_FBO *f = c->fbo ? fbo_find(c, c->fbo) : 0;
	GLuint small;
	c->want = 0;
	if (f && f->rb) {
		if (window_find(c, f->name)) c->want = 1;	/* its buffer comes when something is drawn */
		else if (f->small) {				/* no window any more */
			d_glFramebufferRenderbuffer(c, GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, f->name);
			f->small = 0;
		}
		return;
	}
	if (f) {
		small = surface_small(c, f->name);
		if (small != f->small) d_glFramebufferTexture2D(c, GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, small ? small : f->name, 0);
		f->small = small;
	}
	target_small(c, f && f->small);
}

static void x_glBindFramebuffer(void *ctx, GLenum target, GLuint fbo)
{
	GX_CONTEXT *c = ctx;
	if (target != 0x8CA9 /* DRAW_FRAMEBUFFER_APPLE */) c->read = fbo;
	if (target == 0x8CA8 /* READ_FRAMEBUFFER_APPLE */) return;	/* only for x_glResolveMultisample */
	d_glBindFramebuffer(ctx, GL_FRAMEBUFFER, fbo);
	c->fbo = fbo;
	fbo_used(c);
}

static void x_glDeleteFramebuffers(void *ctx, GLsizei n, const GLuint *list)
{
	GX_CONTEXT *c = ctx;
	struct GX_FBO *f;
	GLsizei i;
	int k;
	for (i = 0; i < n; i++) {
		if (!list[i]) continue;
		if ((f = fbo_find(c, list[i]))) f->fbo = 0;
		if (c->fbo == list[i]) c->fbo = 0;
		if (c->read == list[i]) c->read = 0;
		for (k = 0; k < 16; k++) if (c->multi[k].fbo == list[i]) c->multi[k].fbo = 0;
	}
	d_glDeleteFramebuffers(ctx, n, list);
	fbo_used(c);
}

static int large_find(const GX_CONTEXT *c, GLuint name);
static void x_glFramebufferTexture2D(void *ctx, GLenum target, GLenum at, GLenum kind, GLuint name, GLint level)
{
	static int logs;
	GX_CONTEXT *c = ctx;
	struct GX_FBO *f;
	d_glFramebufferTexture2D(ctx, GL_FRAMEBUFFER, at, kind, name, level);
	if ((!gx_small && !gx_windows) || at != GL_COLOR_ATTACHMENT0 || !c->fbo) return;
	if ((f = fbo_find(c, c->fbo))) f->fbo = 0;
	if (gx_small && name && !level && large_find(c, name) >= 0) {
		if ((f = fbo_find(c, 0))) {
			f->fbo = c->fbo;
			f->name = name;
			f->small = 0;
			f->rb = 0;
		} else if (logs++ < 5) gx_log("gl: small picture: too many framebuffer objects");
	}
	fbo_used(c);
}

/*
 * iOS turns the filter off for pictures that lie exactly on its pixels. Those of the small picture are elsewhere; and where they
 * do coincide, in pictures that keep their size, the filter changes nothing.
 */
static GLint small_filter(GLenum name, GLint value)
{
	return gx_small && value == GL_NEAREST && (name == GL_TEXTURE_MIN_FILTER || name == GL_TEXTURE_MAG_FILTER) ? GL_LINEAR : value;
}
static void x_glTexParameteri(void *ctx, GLenum target, GLenum name, GLint value) { d_glTexParameteri(ctx, target, name, small_filter(name, value)); }
static void x_glTexParameterf(void *ctx, GLenum target, GLenum name, GLfloat value) { d_glTexParameterf(ctx, target, name, (GLfloat) small_filter(name, (GLint) value)); }

static GLuint window_bound(GX_CONTEXT *c);
#include "gx_more.h"

static void x_glFramebufferRenderbuffer(void *ctx, GLenum target, GLenum at, GLenum kind, GLuint name)
{
	static int logs;
	GX_CONTEXT *c = ctx;
	struct GX_FBO *f;
#if !defined(GX_ES1)
	if (!sampled_attach(c, at, name))
#endif
	d_glFramebufferRenderbuffer(ctx, GL_FRAMEBUFFER, at, kind, name);
	if (!gx_windows || at != GL_COLOR_ATTACHMENT0 || !c->fbo) return;
	if ((f = fbo_find(c, c->fbo))) f->fbo = 0;
	if (name) {
		if ((f = fbo_find(c, 0))) {
			f->fbo = c->fbo;
			f->name = name;
			f->small = 0;
			f->rb = 1;
		} else if (logs++ < 5) gx_log("gl: window: too many framebuffer objects");
	}
	fbo_used(c);
}

static void x_glClear(void *ctx, GLbitfield what) { GX_WINDOW_IN(ctx); d_glClear(ctx, what); }
static GLenum x_glCheckFramebufferStatus(void *ctx, GLenum target) { GX_WINDOW_IN(ctx); return d_glCheckFramebufferStatus(ctx, GL_FRAMEBUFFER); }
static void x_glReadPixels(void *ctx, GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, GLvoid *to)
{
	GX_WINDOW_IN(ctx);
	d_glReadPixels(ctx, x, y, w, h, format, type, to);
}
static void x_glCopyTexImage2D(void *ctx, GLenum target, GLint level, GLenum internal, GLint x, GLint y, GLsizei w, GLsizei h, GLint border)
{
	GX_WINDOW_IN(ctx);
	d_glCopyTexImage2D(ctx, target, level, internal, x, y, w, h, border);
}
static void x_glCopyTexSubImage2D(void *ctx, GLenum target, GLint level, GLint tx, GLint ty, GLint x, GLint y, GLsizei w, GLsizei h)
{
	GX_WINDOW_IN(ctx);
	d_glCopyTexSubImage2D(ctx, target, level, tx, ty, x, y, w, h);
}
static void x_glDiscardFramebufferEXT(void *ctx, GLenum target, GLsizei n, const GLenum *what)
{
#if !defined(GX_ES1)
	if (((GX_CONTEXT *) ctx)->want) return;		/* after the frame was shown: nothing has been drawn since */
	if (target != 0x8CA8 /* READ_FRAMEBUFFER_APPLE: only a hint */) d_glDiscardFramebufferEXT(ctx, GL_FRAMEBUFFER, n, what);
#endif
}

#if !defined(GX_ES1)
/* EXT_separate_shader_objects: a uniform of a program that is not the one in use. */
#define PROGRAM_UNIFORM(f, params, args) \
static void x_glProgram##f params \
{ \
	GLint now = 0; \
	GX_IN(ctx); \
	glGetIntegerv(GL_CURRENT_PROGRAM, &now); \
	if ((GLuint) now != program) d_glUseProgram(ctx, program); \
	d_gl##f args; \
	if ((GLuint) now != program) d_glUseProgram(ctx, now); \
}
PROGRAM_UNIFORM(Uniform1i, (void *ctx, GLuint program, GLint at, GLint a), (ctx, at, a))
PROGRAM_UNIFORM(Uniform2i, (void *ctx, GLuint program, GLint at, GLint a, GLint b), (ctx, at, a, b))
PROGRAM_UNIFORM(Uniform3i, (void *ctx, GLuint program, GLint at, GLint a, GLint b, GLint c), (ctx, at, a, b, c))
PROGRAM_UNIFORM(Uniform4i, (void *ctx, GLuint program, GLint at, GLint a, GLint b, GLint c, GLint d), (ctx, at, a, b, c, d))
PROGRAM_UNIFORM(Uniform1f, (void *ctx, GLuint program, GLint at, GLfloat a), (ctx, at, a))
PROGRAM_UNIFORM(Uniform2f, (void *ctx, GLuint program, GLint at, GLfloat a, GLfloat b), (ctx, at, a, b))
PROGRAM_UNIFORM(Uniform3f, (void *ctx, GLuint program, GLint at, GLfloat a, GLfloat b, GLfloat c), (ctx, at, a, b, c))
PROGRAM_UNIFORM(Uniform4f, (void *ctx, GLuint program, GLint at, GLfloat a, GLfloat b, GLfloat c, GLfloat d), (ctx, at, a, b, c, d))
#define PROGRAM_VECTOR(f, type) PROGRAM_UNIFORM(f, (void *ctx, GLuint program, GLint at, GLsizei n, const type *v), (ctx, at, n, v))
PROGRAM_VECTOR(Uniform1iv, GLint) PROGRAM_VECTOR(Uniform2iv, GLint) PROGRAM_VECTOR(Uniform3iv, GLint) PROGRAM_VECTOR(Uniform4iv, GLint)
PROGRAM_VECTOR(Uniform1fv, GLfloat) PROGRAM_VECTOR(Uniform2fv, GLfloat) PROGRAM_VECTOR(Uniform3fv, GLfloat) PROGRAM_VECTOR(Uniform4fv, GLfloat)
#define PROGRAM_MATRIX(f) PROGRAM_UNIFORM(f, (void *ctx, GLuint program, GLint at, GLsizei n, GLboolean t, const GLfloat *v), (ctx, at, n, t, v))
PROGRAM_MATRIX(UniformMatrix2fv) PROGRAM_MATRIX(UniformMatrix3fv) PROGRAM_MATRIX(UniformMatrix4fv)
#endif

static void x_glFinish(void *ctx) { d_glFinish(ctx); surfaces_finish(); }
static void x_glFinishObjectAPPLE(void *ctx, GLenum object, GLint name) { x_glFinish(ctx); }

static const struct { short slot; void *f; } dispatch[] = {
	GX_DISPATCH
	{ 470, x_glFinishObjectAPPLE }, { 901, x_glDiscardFramebufferEXT },
	GX_MORE
#if !defined(GX_ES1)
	GX_MORE_ES2
	{ 821, x_glProgramUniform1i }, { 822, x_glProgramUniform2i }, { 823, x_glProgramUniform3i }, { 824, x_glProgramUniform4i },
	{ 825, x_glProgramUniform1f }, { 826, x_glProgramUniform2f }, { 827, x_glProgramUniform3f }, { 828, x_glProgramUniform4f },
	{ 829, x_glProgramUniform1iv }, { 830, x_glProgramUniform2iv }, { 831, x_glProgramUniform3iv }, { 832, x_glProgramUniform4iv },
	{ 833, x_glProgramUniform1fv }, { 834, x_glProgramUniform2fv }, { 835, x_glProgramUniform3fv }, { 836, x_glProgramUniform4fv },
	{ 837, x_glProgramUniformMatrix2fv }, { 838, x_glProgramUniformMatrix3fv }, { 839, x_glProgramUniformMatrix4fv },
#endif
};
static void x_glGetRenderbufferParameteriv(void *ctx, GLenum target, GLenum name, GLint *v);
static void x_glGetFramebufferAttachmentParameteriv(void *ctx, GLenum target, GLenum at, GLenum name, GLint *v);
static void x_glDeleteRenderbuffers(void *ctx, GLsizei n, const GLuint *list);
static const struct { void *of, *f; } instead[] = {
	{ d_glGetError, x_glGetError }, { d_glGetString, x_glGetString }, { d_glGetIntegerv, x_glGetIntegerv }, { d_glTexImage2D, x_glTexImage2D },
	{ d_glTexSubImage2D, x_glTexSubImage2D }, { d_glPixelStorei, x_glPixelStorei },
	{ d_glDeleteTextures, x_glDeleteTextures }, { d_glDrawArrays, x_glDrawArrays }, { d_glDrawElements, x_glDrawElements },
	{ d_glFlush, frame_done }, { d_glFinish, x_glFinish }, { d_glViewport, x_glViewport }, { d_glScissor, x_glScissor },
	{ d_glBindFramebuffer, x_glBindFramebuffer }, { d_glDeleteFramebuffers, x_glDeleteFramebuffers },
	{ d_glFramebufferTexture2D, x_glFramebufferTexture2D }, { d_glTexParameteri, x_glTexParameteri }, { d_glTexParameterf, x_glTexParameterf },
	{ d_glFramebufferRenderbuffer, x_glFramebufferRenderbuffer }, { d_glClear, x_glClear }, { d_glCheckFramebufferStatus, x_glCheckFramebufferStatus },
	{ d_glReadPixels, x_glReadPixels }, { d_glCopyTexImage2D, x_glCopyTexImage2D }, { d_glCopyTexSubImage2D, x_glCopyTexSubImage2D },
	{ d_glGetRenderbufferParameteriv, x_glGetRenderbufferParameteriv },
	{ d_glGetFramebufferAttachmentParameteriv, x_glGetFramebufferAttachmentParameteriv }, { d_glDeleteRenderbuffers, x_glDeleteRenderbuffers },
#if !defined(GX_ES1)
	{ d_glShaderSource, x_glShaderSource }, { d_glCompileShader, x_glCompileShader }, { d_glLinkProgram, x_glLinkProgram },
	{ d_glBindAttribLocation, x_glBindAttribLocation }, { d_glRenderbufferStorage, x_glRenderbufferStorage },
#endif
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
		gx_log("gl: slot %u has no function in the driver (ES " ES_NAME ")", slot);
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
	struct GX_SURFACE *whole;	/* D-061: this is the small picture in the memory of that one; not in the list */
	GLuint small;			/* our texture with the small picture, 0: none now */
	int shrunk;			/* the memory holds the small picture, for good */
	const PVRSRV_CLIENT_SYNC_INFO *sync;	/* the record of what is drawn into it */
} GX_SURFACE;
static GX_SURFACE *surfaces;

static struct {
	void *(*lookup)(unsigned id);
	void *(*base)(void *);
	void *(*plane_base)(void *, unsigned long);
	unsigned long (*row)(void *), (*plane_row)(void *, unsigned long), (*planes)(void *), (*width)(void *), (*height)(void *);
	unsigned (*id)(void *);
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
		ios.width = h ? dlsym(h, "IOSurfaceGetWidth") : 0;
		ios.height = h ? dlsym(h, "IOSurfaceGetHeight") : 0;
		ios.id = h ? dlsym(h, "IOSurfaceGetID") : 0;
		ios.release = cf ? dlsym(cf, "CFRelease") : 0;
		state = ios.lookup && ios.base && ios.plane_base && ios.row && ios.plane_row && ios.planes && ios.width && ios.height && ios.id && ios.release ? 1 : -1;
		if (state < 0) gx_log("gl: IOSurface functions are missing");
	}
	return state > 0;
}

static int surface_busy(const GX_SURFACE *s)	/* renders into it that the GPU has not finished */
{
	const volatile PVRSRV_SYNC_DATA *d = s->sync ? s->sync->psSyncData : 0;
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

/* The surfaces that were drawn to and that the GPU has not finished, each with a reference for the caller. The others go off the list. */
#define BUSY 8
struct busy { GX_SURFACE *s; unsigned stamp; };
static int surfaces_drawn(struct busy *busy)
{
	const void *to[GX_DRAWN];
	unsigned stamp[GX_DRAWN];
	GX_SURFACE *s;
	int all, n = 0, i, k = gx_drawn(ES1, to, stamp, &all);
	if (!k && !all) return 0;
	pthread_mutex_lock(&lock);
	for (s = surfaces; s; s = s->next) {
		for (i = 0; i < k && to[i] != s->sync; i++) ;
		if (i == k ? !all : 0) continue;
		if (!surface_busy(s)) continue;
		if (i < k) to[i] = 0;			/* stays on the list until it is finished, for other threads */
		if (n == BUSY) continue;
		__sync_fetch_and_add(&s->i.refs, 1);
		busy[n].stamp = i < k ? stamp[i] : 0;
		busy[n++].s = s;
	}
	pthread_mutex_unlock(&lock);
	for (i = 0; i < k; i++) if (to[i]) gx_drawn_done(ES1, to[i], stamp[i]);
	return n;
}

/*
 * Wait for all renders into surfaces of iOS. glFinish is not enough: iOS takes its surface off the framebuffer object
 * before it shows it, the driver only starts the render then, and glFinish waits for the target that is bound now.
 */
static unsigned surfaces_finish(void)
{
	struct busy busy[BUSY];
	unsigned n = 0;
	int i, k;
	ahead_wait(0);
	while (n <= 32 && (k = surfaces_drawn(busy))) {	/* more: the GPU hangs, or another thread keeps on drawing */
		for (i = 0; i < k; i++) {
			surface_wait(busy[i].s);
			gx_drawn_done(ES1, busy[i].s->sync, busy[i].stamp);
			KEGLUnbindImage(&busy[i].s->i);
		}
		n += k;
	}
	return n;
}

static void surfaces_note(unsigned frame, const char *when)	/* renders begun and finished, for a look at a few frames */
{
	char line[150];
	int n = 0;
	GX_SURFACE *s;
	if (frame > 12 && frame % 200 > 2) return;
	line[0] = 0;
	pthread_mutex_lock(&lock);
	for (s = surfaces; s && n < 110; s = s->next) {
		const PVRSRV_CLIENT_SYNC_INFO *sync = s->i.image.psMemInfo->psClientSyncInfo;
		if ((int) s->i.image.ui32Height == GX_LARGE_H && sync)
			n += snprintf(line + n, sizeof(line) - n, " %u: %u/%u", s->id, (unsigned) sync->psSyncData->ui32WriteOpsComplete,
						  (unsigned) sync->psSyncData->ui32WriteOpsPending);
	}
	pthread_mutex_unlock(&lock);
	gx_log("gl: frame %u, renders done/begun %s the flush:%s", frame, when, line);
}

/*
 * The renders of the last frame that the display waits for. The GPU may be busy with them while the next frame is prepared:
 * what they read must stay as it is (ahead_wait).
 */
int gx_fence(const PVRSRV_CONNECTION *c, const PVRSRV_CLIENT_SYNC_INFO *sync, unsigned surface);
static struct { GX_SURFACE *s; IMG_UINT32 until; } ahead[4];
static int aheads;

static void ahead_wait(int release)
{
	static int logs;
	SrvSysContext *sys = gx_gl_sys();
	IMG_UINT32 t0 = PVRSRVClockus();
	int i;
	for (i = 0; i < aheads; i++) {
		const volatile PVRSRV_SYNC_DATA *d = ahead[i].s->i.image.psMemInfo->psClientSyncInfo->psSyncData;
		while ((int) (ahead[i].until - d->ui32WriteOpsComplete) > 0) {
			if (PVRSRVClockus() - t0 > 1000000) {
				if (logs++ < 10) gx_log("gl: surface %u: the GPU did not finish the last frame within a second", ahead[i].s->id);
				break;
			}
			if (PVRSRVEventObjectWait(sys->s3D.psConnection, sys->sHWInfo.sMiscInfo.hOSGlobalEvent) != PVRSRV_OK) PVRSRVWaitus(500);
		}
	}
	if (!release) return;
	while (aheads) KEGLUnbindImage(&ahead[--aheads].s->i);
}

/* Leave the renders under way to the display, where it takes them; wait for the others. The number of all. */
static unsigned surfaces_ahead(unsigned *left)
{
	struct busy busy[BUSY];
	int n = surfaces_drawn(busy), i;
	for (i = 0; i < n; i++) {
		const PVRSRV_CLIENT_SYNC_INFO *sync = busy[i].s->sync;
		if (aheads < 4 && !gx_fence(gx_gl_sys()->s3D.psConnection, sync, busy[i].s->id)) {
			ahead[aheads].s = busy[i].s;
			ahead[aheads++].until = sync->psSyncData->ui32WriteOpsPending;
			gx_drawn_done(ES1, sync, busy[i].stamp);
			continue;
		}
		surface_wait(busy[i].s);
		gx_drawn_done(ES1, sync, busy[i].stamp);
		KEGLUnbindImage(&busy[i].s->i);
	}
	*left += aheads;
	return n;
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
	ahead_wait(0);				/* the last frame may have read it */
	if ((int) i->image.ui32Height == GX_LARGE_H) gx_log("gl: surface %u given back", s->id);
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
	if (format == GL_BGRA_EXT && (type == 0x8366 || type == GL_UNSIGNED_SHORT_5_5_5_1 /* see BGRA_555 */)) return PVRSRV_PIXEL_FORMAT_ARGB1555;
	return PVRSRV_PIXEL_FORMAT_UNKNOWN;
}

/* The parts of a picture of the camera too (patches/sgx/gl-0002). iOS hands such a surface over once and then expects the texture to show
 * what is in the memory: with a copy the preview went round between old pictures (phone run 0201). */
static PVRSRV_PIXEL_FORMAT surface_format(unsigned format, unsigned type)
{
	if (!ES1 && format == GL_LUMINANCE && type == GL_UNSIGNED_BYTE) return PVRSRV_PIXEL_FORMAT_L8;
	if (!ES1 && format == GL_LUMINANCE_ALPHA && type == GL_UNSIGNED_BYTE) return PVRSRV_PIXEL_FORMAT_A8L8;
	return pixel_format(format, type);
}

/* What the driver does not take in place (masks of 8 bits, rows of odd length) is copied: right for as long as nobody draws there. */
static int surface_copy(GX_CONTEXT *ctx, unsigned target, unsigned w, unsigned h, unsigned format, unsigned type, const char *base, unsigned row)
{
	static unsigned count, us;
	unsigned before = ctx->row_bytes;
	struct timeval a, b;
	gettimeofday(&a, NULL);
	ctx->row_bytes = row;
	x_glTexImage2D(ctx, target, 0, format, w, h, 0, format, type, base);
	ctx->row_bytes = before;
	gettimeofday(&b, NULL);
	us += (b.tv_sec - a.tv_sec) * 1000000 + b.tv_usec - a.tv_usec;
	if (++count % 600 == 0) {
		gx_log("gl: 600 parts of surfaces copied, %u us each, the last one %ux%u, format %#x", us / 600, w, h, format);
		us = 0;
	}
	return 0;
}

/* ---------------------------------------------------------------- frame buffers of the panel's size (D-061) */
static struct { GX_SHARE *share; GLuint name; GX_SURFACE *s; } larges[16];	/* textures of iOS with a surface as large as its screen */

static int large_find(const GX_CONTEXT *c, GLuint name)
{
	int i;
	for (i = 0; i < 16; i++) if (larges[i].s && larges[i].name == name && larges[i].share == c->share) return i;
	return -1;
}

static int surface_there(const GX_SURFACE *s)
{
	const GX_SURFACE *p;
	pthread_mutex_lock(&lock);
	for (p = surfaces; p && p != s; p = p->next) ;
	pthread_mutex_unlock(&lock);
	return p != 0;
}

static void large_forget(GX_CONTEXT *c, GLuint name)	/* 0: the bound one; its texture gets another picture, or goes */
{
	GX_SURFACE *s;
	GLuint small;
	GLint bound = 0;
	int i;
	if (!gx_small) return;
	GX_IN(c);
	if (!name) {
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
		name = bound;
	}
	if ((i = large_find(c, name)) < 0) return;
	s = larges[i].s;
	larges[i].s = 0;
	if (!surface_there(s) || !(small = s->small)) return;
	s->small = 0;
	for (i = 0; i < FBOS; i++) if (c->fbos[i].small == small) c->fbos[i].small = ~0u;	/* to be put in anew */
	glDeleteTextures(1, &small);		/* holds the last reference to the small picture, and that one to the surface */
}

static void large_add(GX_CONTEXT *c, GX_SURFACE *s)	/* the bound texture shows it now */
{
	GLint name = 0;
	int i;
	if (!gx_small || s->i.image.ui32Width != GX_LARGE_W || (int) s->i.image.ui32Height != GX_LARGE_H || s->i.image.ui32Stride != GX_LARGE_W * 4 ||
		s->format != GL_BGRA_EXT || s->plane) return;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &name);
	for (i = 0; i < 16 && larges[i].s && surface_there(larges[i].s); i++) ;
	if (i == 16) {
		gx_log("gl: small picture: no room for surface %u", s->id);
		return;
	}
	larges[i].share = c->share;
	larges[i].name = name;
	larges[i].s = s;
}

static int large_same(GX_CONTEXT *c, const GX_SURFACE *s)	/* the bound texture has shown it before */
{
	GLint name = 0;
	int i;
	if (!gx_small) return 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &name);
	return (i = large_find(c, name)) >= 0 && larges[i].s == s;
}

static int surface_shrunk(unsigned id)
{
	const GX_SURFACE *p;
	pthread_mutex_lock(&lock);
	for (p = surfaces; p && !(p->id == id && p->shrunk); p = p->next) ;
	pthread_mutex_unlock(&lock);
	return p != 0;
}

static void small_release(GX_IMAGE *i)
{
	GX_SURFACE *k = (GX_SURFACE *) i, *whole = k->whole;
	free(k);
	KEGLUnbindImage(&whole->i);
}

static GX_SURFACE *small_view(GX_SURFACE *s)	/* the caller's reference to it */
{
	GX_SURFACE *k = calloc(1, sizeof(*k));
	if (!k) return 0;
	__sync_fetch_and_add(&s->i.refs, 1);
	k->whole = s;
	k->id = s->id;
	k->i.refs = 1;
	k->i.release = small_release;
	k->i.image = s->i.image;		/* the same memory, and the same record of the renders into it */
	k->i.image.ui32Width = GX_SMALL_W;
	k->i.image.ui32Height = GX_SMALL_H;
	k->i.image.ui32Stride = GX_SMALL_W * 4;
	k->i.image.hImage = &k->i;
	k->sync = s->sync;
	return k;
}

/*
 * iOS is about to draw into its texture "name". If that is a surface which has been on the panel, its memory gets the small
 * picture, once, and the answer is the texture to draw into instead. A texture of our own, because the driver keeps what it
 * prepared for drawing into the old one at its old size. 0: draw into it as it is, for example into a picture of the screen
 * that iOS takes for itself.
 */
static GLuint surface_small(GX_CONTEXT *c, GLuint name)
{
	static int logs;
	int i = large_find(c, name);
	GX_SURFACE *s = i >= 0 ? larges[i].s : 0, *k;
	struct gx_shrink a;
	GLint bound = 0;
	GLuint small = 0;
	GLenum e;
	if (!s || !surface_there(s)) return 0;
	if (s->small) return s->small;
	a.surface = s->id;
	a.now = 0;
	if (ioctl(gx_fd(), GXIOC_SHRINK, &a) || !(k = small_view(s))) return 0;
	GX_IN(c);
	watch(c, "before a small picture");
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
	glGenTextures(1, &small);
	glBindTexture(GL_TEXTURE_2D, small);
	glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, &k->i);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	e = glGetError();
	if (e == GL_NO_ERROR) {
		surface_wait(s);
		a.now = 1;
		if (!ioctl(gx_fd(), GXIOC_SHRINK, &a)) {
			s->shrunk = 1;
			s->small = small;
			glBindTexture(GL_TEXTURE_2D, name);	/* in case iOS reads it */
			glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, &k->i);
		}
	}
	glBindTexture(GL_TEXTURE_2D, bound);
	if (!s->small) glDeleteTextures(1, &small);
	KEGLUnbindImage(&k->i);			/* the driver holds its own references */
	watch(c, "a small picture");
	if (logs++ < 12) gx_log("gl: surface %u: %s (texture %u for %u, error %#x)", s->id, s->small ? "480x720 from now on" : "stays as it is",
							(unsigned) small, (unsigned) name, (unsigned) e);
	return s->small;
}

static void *surface_look(unsigned id, unsigned plane, void **base, unsigned *row)	/* the caller releases it */
{
	void *surface = ios.lookup(id);
	if (!surface) return 0;
	if (ios.planes(surface)) {
		*base = ios.plane_base(surface, plane);
		*row = ios.plane_row(surface, plane);
	} else {
		*base = ios.base(surface);
		*row = ios.row(surface);
	}
	if (*base && *row) return surface;
	ios.release(surface);
	return 0;
}

static int surface_odd(const void *base, unsigned row) { return ((unsigned) base & 127) || (row & 31); }	/* fine as a texture, not to be drawn to */

/* The memory of an IOSurface for the GPU, with a reference for the caller. 0: failed */
static GX_SURFACE *surface_get(unsigned id, unsigned plane, unsigned w, unsigned h, unsigned format, unsigned type)
{
	static int logs, odd, parts;
	SrvSysContext *sys = gx_gl_sys();
	PVRSRV_CLIENT_MEM_INFO *mem = IMG_NULL;
	PVRSRV_PIXEL_FORMAT pf = surface_format(format, type);
	GX_SURFACE *s;
	void *surface, *base;
	unsigned row;
	pthread_mutex_lock(&lock);
	for (s = surfaces; s; s = s->next)
		if (s->id == id && s->plane == plane && s->format == format && s->type == type && s->i.image.ui32Width == w && s->i.image.ui32Height == h) {
			__sync_fetch_and_add(&s->i.refs, 1);
			break;
		}
	pthread_mutex_unlock(&lock);
	if (s) return s;
	surface = surface_look(id, plane, &base, &row);
	if (!surface) return 0;
	if (PVRSRVWrapExtMemory(&sys->s3D, sys->hDevMemContext, row * h, (unsigned) base & 4095, IMG_FALSE, IMG_NULL, base,
							PVRSRV_MEM_READ | PVRSRV_MEM_WRITE, &mem) != PVRSRV_OK || !(s = calloc(1, sizeof(*s)))) {
		if (mem) PVRSRVUnwrapExtMemory(&sys->s3D, mem);
		ios.release(surface);
		return 0;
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
	s->sync = mem->psClientSyncInfo;
	pthread_mutex_lock(&lock);
	s->next = surfaces;
	surfaces = s;
	pthread_mutex_unlock(&lock);
	if (surface_odd(base, row) && odd++ < 10) gx_log("gl: surface %u at %08x, %u bytes a row: only good as a texture", id, (unsigned) base, row);
	if (logs++ < 30 || ((format == GL_LUMINANCE || format == GL_LUMINANCE_ALPHA) ? parts++ < 24 : w * h >= 640 * 480))
		gx_log("gl: surface %u, %ux%u, %u bytes a row, format %#x type %#x: %08x here, %08x for the GPU", id, w, h, row, format, type,
							(unsigned) base, (unsigned) mem->sDevVAddr.uiAddr);
	return s;
}

/* v: surface id, target, internal format, width, height, format, type, plane, 0 */
static int surface_bind(GX_CONTEXT *ctx, const unsigned *v)
{
	static int copies, failures;
	unsigned id = v[0], target = v[1], w = v[3], h = v[4], format = v[5], type = v[6], plane = v[7], row;
	GX_SURFACE *s;
	void *surface, *base;
	GLenum e;
	if (!ios_ready() || (target != GL_TEXTURE_2D && target != GL_RENDERBUFFER) || !w || !h) goto bad;
	GX_IN(ctx);
	watch(ctx, "before a surface");
	if (!(surface = surface_look(id, plane, &base, &row))) goto bad;
	/* Textures start at a 32-bit word. Rows of 10 pixels are read one pixel short by the chip, those of 12, 14 and 16 are right (measured
	 * at the start, phone run 0137); the "+" of Messages, 58 pixels, came out slanted too. Whatever is no multiple of 16 bytes is copied, to be
	 * on the safe side. Only pictures have such rows, layers advance by 32 bytes */
	if (surface_format(format, type) == PVRSRV_PIXEL_FORMAT_UNKNOWN || ((unsigned) base & 3) || (row & (target == GL_TEXTURE_2D ? 15 : 3))) {
		int r = target == GL_TEXTURE_2D ? surface_copy(ctx, target, w, h, format, type, base, row) : GLI_BAD_VALUE;
		if (copies++ < 12) gx_log("gl: surface %u, %ux%u, format %#x type %#x: copied, result %d", id, w, h, format, type, r);
		ios.release(surface);
		return r;
	}
	s = surface_get(id, plane, w, h, format, type);
	ios.release(surface);
	if (!s) goto bad;
	if (target == GL_RENDERBUFFER) glEGLImageTargetRenderbufferStorageOES(target, &s->i);
	else {
		GX_NAME *t = bound_name(ctx);
		GX_SURFACE *k = gx_small && w == GX_LARGE_W && h == GX_LARGE_H && surface_shrunk(id) ? small_view(s) : 0;
		if (!large_same(ctx, s)) large_forget(ctx, 0);
		t->own = 0;
		t->w = 0;
		glEGLImageTargetTexture2DOES(target, k ? &k->i : &s->i);
		if (k) KEGLUnbindImage(&k->i);
		if (!large_same(ctx, s)) large_add(ctx, s);
	}
	e = glGetError();
	KEGLUnbindImage(&s->i);				/* the driver holds its own reference */
	if (e == GL_NO_ERROR) return 0;
	gx_log("gl: surface %u: the driver does not take it, error %#x", id, (unsigned) e);
bad:
	if (failures++ < 20) gx_log("gl: surface %u, target %#x, %ux%u, format %#x type %#x plane %u: failed", id, target, w, h, format, type, plane);
	return GLI_BAD_VALUE;
}

/* ---------------------------------------------------------------- windows of applications (D-062) */
/*
 * CAEAGLLayer gives us its "native window": a queue of up to three IOSurfaces between the application and backboardd. For the
 * application the window is a renderbuffer. The driver would set up its render targets anew for every surface that such a
 * renderbuffer gets, so each surface has a texture of ours instead, and the framebuffer object gets the one whose turn it is.
 */
typedef struct GX_NATIVE {
	int version;				/* 3 */
	int (*begin)(struct GX_NATIVE *, unsigned pixels, const void *calls);	/* 1: good. pixels: 'BGRA' or 'L565' */
	void (*end)(struct GX_NATIVE *);
	void *(*buffer)(struct GX_NATIVE *);	/* the IOSurface to draw into; waits until one is free */
	int (*present)(struct GX_NATIVE *, int);	/* 1: shown, and the next one is another */
	void (*collect)(struct GX_NATIVE *);
	int (*layout)(struct GX_NATIVE *);	/* bits: 1, 2, 4 turned, 8 tiled */
} GX_NATIVE;

typedef struct GX_WINDOW {
	GX_NATIVE *n;				/* 0: this place is free */
	struct { void *w; int (*good)(void *, void *); void (*gone)(void *, void *); int (*layout)(void *, unsigned, unsigned, int); } calls;
	GX_SHARE *share;
	GLuint name;				/* the application's renderbuffer */
	int keep;				/* the next frame starts with the picture of the last one */
	unsigned w, h, format, type, frames;
	struct { GX_SURFACE *s; GLuint texture; int gone; } b[6];
	int now, last;				/* drawn to; shown last. -1: none */
} GX_WINDOW;
static GX_WINDOW windows[8];

static int window_good(void *w, void *surface) { return 1; }
static int window_layout(void *w, unsigned width, unsigned height, int wanted) { return 0; }	/* row after row, not turned */
static void window_gone(void *p, void *surface)		/* the layer gives the surface up; it holds a lock, and this may be any thread */
{
	GX_WINDOW *w = p;
	unsigned id = ios.id(surface), i;
	for (i = 0; i < 6; i++) if (w->b[i].s && w->b[i].s->id == id) w->b[i].gone = 1;
}

static GX_WINDOW *window_find(const GX_CONTEXT *c, GLuint name)
{
	int i;
	if (!gx_windows || !name) return 0;
	for (i = 0; i < 8; i++) if (windows[i].n && windows[i].name == name && windows[i].share == c->share) return &windows[i];
	return 0;
}

static GLuint window_bound(GX_CONTEXT *c)	/* the renderbuffer that is bound */
{
	GLint name = 0;
	GX_IN(c);
	glGetIntegerv(GL_RENDERBUFFER_BINDING, &name);
	return name;
}

static void window_drop(GX_WINDOW *w, int i)
{
	if (!w->b[i].s) return;
	glDeleteTextures(1, &w->b[i].texture);		/* the driver gives the surface back when the GPU is done with it */
	w->b[i].s = 0;
	w->b[i].gone = 0;
	if (w->last == i) w->last = -1;
}

/* The picture of the last frame for the next one. The memory is slow to read; hardly anybody asks for this. */
static void window_keep(GX_WINDOW *w)
{
	static int logs;
	GX_SURFACE *from = w->b[w->last].s, *to = w->b[w->now].s;
	IMG_UINT32 t0 = PVRSRVClockus();
	memcpy(to->i.image.pvLinSurfaceAddress, from->i.image.pvLinSurfaceAddress, from->i.image.ui32Stride * w->h);
	if (logs++ < 5) gx_log("gl: window %u: the last picture kept, %u us", (unsigned) w->name, (unsigned) (PVRSRVClockus() - t0));
}

static int window_next(GX_CONTEXT *c, GX_WINDOW *w)	/* takes the surface for the next frame; 0: there is none */
{
	static int logs, slow;
	IMG_UINT32 t0 = PVRSRVClockus(), us;
	void *surface = w->n->buffer(w->n);
	GX_SURFACE *s;
	GLint bound = 0;
	GLenum e;
	unsigned id;
	int i;
	if ((us = PVRSRVClockus() - t0) > 100000 && slow++ < 20) gx_log("gl: window %u: waited %u us for a surface", (unsigned) w->name, (unsigned) us);
	if (!surface) {
		if (logs++ < 20) gx_log("gl: window %u: no surface to draw into", (unsigned) w->name);
		return 0;
	}
	GX_IN(c);
	id = ios.id(surface);
	w->w = ios.width(surface);
	w->h = ios.height(surface);
	for (i = 0; i < 6; i++) if (w->b[i].gone) window_drop(w, i);
	for (i = 0; i < 6 && !(w->b[i].s && w->b[i].s->id == id); i++) ;
	if (i == 6) {
		for (i = 0; i < 6 && w->b[i].s; i++) ;
		if (i == 6) window_drop(w, i = 0);
		watch(c, "before a window");
		if (!(s = surface_get(id, 0, w->w, w->h, w->format, w->type))) return 0;
		if (surface_odd(s->i.image.pvLinSurfaceAddress, s->i.image.ui32Stride)) {
			KEGLUnbindImage(&s->i);
			return 0;
		}
		s->i.upright = 1;
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
		glGenTextures(1, &w->b[i].texture);
		glBindTexture(GL_TEXTURE_2D, w->b[i].texture);
		glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, &s->i);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		e = glGetError();
		glBindTexture(GL_TEXTURE_2D, bound);
		KEGLUnbindImage(&s->i);			/* the driver holds its own reference */
		if (logs++ < 20) gx_log("gl: window %u: surface %u, %ux%u, is its picture %d (error %#x)", (unsigned) w->name, id, w->w, w->h, i, (unsigned) e);
		if (e != GL_NO_ERROR) {
			glDeleteTextures(1, &w->b[i].texture);
			return 0;
		}
		w->b[i].s = s;
	}
	w->now = i;
	if (w->keep && w->last >= 0 && w->last != i) window_keep(w);
	return 1;
}

static void window_ready(GX_CONTEXT *c)		/* something is drawn to the bound framebuffer object, which is a window */
{
	struct GX_FBO *f = c->fbo ? fbo_find(c, c->fbo) : 0;
	GX_WINDOW *w = f && f->rb ? window_find(c, f->name) : 0;
	int i;
	c->want = 0;
	if (!w || (w->now < 0 && !window_next(c, w) && w->last < 0)) return;
	i = w->now >= 0 ? w->now : w->last;		/* better the picture on the screen than none */
	if (w->b[i].texture == f->small) return;
	d_glFramebufferTexture2D(c, GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, w->b[i].texture, 0);
	f->small = w->b[i].texture;
}

static void window_end(GX_CONTEXT *c, GX_WINDOW *w)
{
	GX_NATIVE *n = w->n;
	int i, k;
	gx_log("gl: window %u: closed after %u frames", (unsigned) w->name, w->frames);
	GX_IN(c);
	for (i = 0; i < 6; i++) {
		for (k = 0; w->b[i].s && k < FBOS; k++) if (c->fbos[k].rb && c->fbos[k].small == w->b[i].texture) c->fbos[k].small = ~0u;	/* another one next time */
		window_drop(w, i);
	}
	n->end(n);
	w->n = 0;
}

#if defined(GX_ES1)
#define TO_ES1(call)
#else
int gx1_bind_view(GX_CONTEXT *c, GX_NATIVE *n, int keep, unsigned format), gx1_present_view(GX_CONTEXT *c), gx1_destroy_context(GX_CONTEXT *c);
int gx1_create_context(void **ctx, void *pf, char *shared, void **table, void **table2, unsigned api);
int gx1_set_integer(GX_CONTEXT *c, int name, const unsigned *v), gx1_get_integer(GX_CONTEXT *c, int name, unsigned *v);
#define TO_ES1(call) if (c && c->es1) return call;
#endif

/* renderbufferStorage:fromDrawable:, first always without a window. keep: kEAGLDrawablePropertyRetainedBacking */
EXPORT int gliBindViewES(GX_CONTEXT *c, GX_NATIVE *n, int keep, unsigned format)
{
	GX_WINDOW *w;
	GLuint name;
	int i, layout;
	TO_ES1(gx1_bind_view(c, n, keep, format))
	if (!c || !c->gc || !ios_ready()) return 0;
	if (!(name = window_bound(c))) {
		c->error = GL_INVALID_OPERATION;
		return 0;
	}
	if ((w = window_find(c, name))) window_end(c, w);
	if (n) {
		for (i = 0; i < 8 && windows[i].n; i++) ;
		if (i == 8 || !gx_windows || n->version < 2) {
			gx_log("gl: window %u: no room, or version %d", (unsigned) name, n->version);
			return 0;
		}
		w = &windows[i];
		memset(w, 0, sizeof(*w));
		w->share = c->share;
		w->name = name;
		w->keep = keep & 1;
		w->now = w->last = -1;
		w->format = format == GL_RGB565 ? GL_RGB : GL_BGRA_EXT;
		w->type = format == GL_RGB565 ? GL_UNSIGNED_SHORT_5_6_5 : 0x8367;
		w->calls.w = w;
		w->calls.good = window_good;
		w->calls.gone = window_gone;
		w->calls.layout = window_layout;
		if (n->begin(n, format == GL_RGB565 ? 0x4C353635 : 0x42475241, &w->calls) != 1) {
			gx_log("gl: window %u: its layer has no size, or another window", (unsigned) name);
			return 0;
		}
		layout = n->layout(n);
		w->n = n;
		gx_log("gl: window %u: opened, format %#x, layout %d%s", (unsigned) name, format, layout, w->keep ? ", keeps its picture" : "");
		if (!window_next(c, w)) {
			window_end(c, w);
			return 0;
		}
	}
	fbo_used(c);
	return 1;
}

/* presentRenderbuffer: */
/* Says that a frame is shown, with nine of its pixels: rows near the top, the middle and near the bottom, each left, middle, right. */
static void window_look(GX_WINDOW *w)
{
	GX_SURFACE *s = w->b[w->last].s;
	unsigned v[9], i, size = w->format == GL_RGB ? 2 : 4;
	for (i = 0; i < 9; i++) {
		const unsigned char *at = (const unsigned char *) s->i.image.pvLinSurfaceAddress + w->h * (1 + 4 * (i / 3)) / 10 * s->i.image.ui32Stride + w->w * (1 + 2 * (i % 3)) / 6 * size;
		v[i] = size == 2 ? *(const unsigned short *) at : *(const unsigned *) at;
	}
	gx_log("gl: window %u: frame %u shown: %x %x %x, %x %x %x, %x %x %x", (unsigned) w->name, w->frames, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8]);
}

EXPORT int gliPresentViewES(GX_CONTEXT *c)
{
	static int logs;
	GX_CONTEXT *o;
	GX_WINDOW *w;
	GLuint bound;
	int i;
	TO_ES1(gx1_present_view(c))
	if (!c || !c->gc) return 0;
	if (!(w = window_find(c, window_bound(c)))) {
		c->error = GL_INVALID_OPERATION;
		return 0;
	}
	if (w->now < 0) return 1;			/* nothing has been drawn since the last time */
	/* The driver starts and waits for the render of the framebuffer object that is bound. */
	bound = c->fbo;
	for (i = 0; i < FBOS && !(c->fbos[i].fbo && c->fbos[i].rb && c->fbos[i].name == w->name); i++) ;
	if (i < FBOS && c->fbos[i].fbo != bound) {
		glBindFramebuffer(GL_FRAMEBUFFER, c->fbos[i].fbo);
		frame_done(c);
		glBindFramebuffer(GL_FRAMEBUFFER, bound);
	} else frame_done(c);
	if (w->n->present(w->n, 1) != 1) {
		if (logs++ < 20) gx_log("gl: window %u: the layer does not take the frame", (unsigned) w->name);
		return 1;
	}
	w->last = w->now;
	w->now = -1;
	if (++w->frames <= 3 || w->frames == 10 || w->frames == 50 || w->frames % 200 == 0) window_look(w);
	pthread_mutex_lock(&lock);
	for (o = c->share->first; o; o = o->next) {
		struct GX_FBO *f = o->fbo ? fbo_find(o, o->fbo) : 0;
		if (f && f->rb && f->name == w->name) o->want = 1;
	}
	pthread_mutex_unlock(&lock);
	return 1;
}

static void x_glGetRenderbufferParameteriv(void *ctx, GLenum target, GLenum name, GLint *v)
{
	GX_WINDOW *w = gx_windows ? window_find(ctx, window_bound(ctx)) : 0;
	int small;
#if !defined(GX_ES1)
	struct GX_SAMPLED *s = sampled[0].share && v ? sampled_find(ctx, window_bound(ctx)) : 0;
	if (s && name >= GL_RENDERBUFFER_WIDTH && name <= GL_RENDERBUFFER_INTERNAL_FORMAT) {
		*v = name == GL_RENDERBUFFER_WIDTH ? s->w : name == GL_RENDERBUFFER_HEIGHT ? s->h : s->internal;
		return;
	}
	if (s && name == 0x8CAB) {			/* RENDERBUFFER_SAMPLES_APPLE */
		*v = s->samples;
		return;
	}
#endif
	if (!w || !v) {
		d_glGetRenderbufferParameteriv(ctx, target, name, v);
		return;
	}
	small = w->format == GL_RGB;
	switch (name) {
	case GL_RENDERBUFFER_WIDTH: *v = w->w; break;
	case GL_RENDERBUFFER_HEIGHT: *v = w->h; break;
	case GL_RENDERBUFFER_INTERNAL_FORMAT: *v = small ? GL_RGB565 : 0x8058; break;
	case GL_RENDERBUFFER_RED_SIZE: case GL_RENDERBUFFER_BLUE_SIZE: *v = small ? 5 : 8; break;
	case GL_RENDERBUFFER_GREEN_SIZE: *v = small ? 6 : 8; break;
	case GL_RENDERBUFFER_ALPHA_SIZE: *v = small ? 0 : 8; break;
	default: *v = 0;
	}
}

static void x_glGetFramebufferAttachmentParameteriv(void *ctx, GLenum target, GLenum at, GLenum name, GLint *v)
{
	GX_CONTEXT *c = ctx;
	struct GX_FBO *f = c->fbo && at == GL_COLOR_ATTACHMENT0 ? fbo_find(c, c->fbo) : 0;
	if (v && f && f->rb && window_find(c, f->name) && (name == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE || name == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME))
		*v = name == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE ? GL_RENDERBUFFER : f->name;
	else d_glGetFramebufferAttachmentParameteriv(ctx, target, at, name, v);
}

static void x_glDeleteRenderbuffers(void *ctx, GLsizei n, const GLuint *list)
{
	GX_CONTEXT *c = ctx;
	GX_WINDOW *w;
	GLsizei i;
	int k;
	for (i = 0; gx_windows && i < n; i++) {
		if (!list[i]) continue;
		if ((w = window_find(c, list[i]))) window_end(c, w);
		for (k = 0; k < FBOS; k++) if (c->fbos[k].rb && c->fbos[k].name == list[i]) c->fbos[k].fbo = c->fbos[k].rb = 0;
	}
#if !defined(GX_ES1)
	for (i = 0; i < n; i++) sampled_drop(c, list[i]);
#endif
	d_glDeleteRenderbuffers(ctx, n, list);
	fbo_used(c);
}

#if !defined(GX_ES1)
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
#endif

static int number;
static GX_CONTEXT *context_new(SrvSysContext *sys, GX_SHARE *share)
{
	GX_CONTEXT *c;
	pthread_once(&once, init_once);
	if (!(c = calloc(1, sizeof(*c)))) return 0;
	c->es1 = ES1;
	pthread_mutex_lock(&lock);
	c->d = gx_drawable_create(sys, 32, 32);		/* never drawn to: iOS only uses framebuffer objects */
	if (c->d) c->gc = gx_context_create(driver.pfnGLESCreateGC, sys, share->first ? share->first->gc : IMG_NULL);
	if (c->gc) {
		c->share = share;
		c->next = share->first;
		share->first = c;
		c->number = ++number;
	}
	pthread_mutex_unlock(&lock);
	return c;
}

/* shared: libGFXShared's object, with ours at +296; table, table2: EAGLContext's functions; api: 8 = ES 2.0, 4 = ES 1.1 */
EXPORT int gliCreateContextWithShared(void **ctx, void *pf, char *shared, void **table, void **table2, unsigned api)
{
	SrvSysContext *sys = gx_gl_sys();
	GX_SHARE *share = shared ? *(GX_SHARE **) (shared + 296) : 0;
	GX_CONTEXT *c;
	*ctx = 0;
#if !defined(GX_ES1)
	if (api == 4) return gx1_create_context(ctx, pf, shared, table, table2, api);
#endif
	if (!sys || !share || api != (ES1 ? 4 : 8)) {
		gx_log("gl: no context: api %u, share group %p", api, share);
		return GLI_BAD_VALUE;
	}
	if (!(c = context_new(sys, share))) return GLI_BAD_ALLOC;
	gx_log("gl: context %d for ES " ES_NAME " %s, shares with %d", c->number, c->gc ? "created" : "FAILED", c->next ? c->next->number : 0);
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
	TO_ES1(gx1_destroy_context(c))
	if (!c || !c->gc) return 0;
	gx_log("gl: context %d destroyed", c->number);
	if (c->share->first == c && !c->next) {		/* the last one of its group: its windows go with it */
		int i;
		for (i = 0; i < 8; i++) if (windows[i].n && windows[i].share == c->share) window_end(c, &windows[i]);
	}
	if (pthread_getspecific(key) == c) make_current(IMG_NULL);
	pthread_mutex_lock(&lock);
	for (p = &c->share->first; *p; p = &(*p)->next)
		if (*p == c) { *p = c->next; break; }
	gc = c->gc;
	c->gc = IMG_NULL;
	pthread_mutex_unlock(&lock);
	driver.pfnGLESDestroyGC(gc);	/* may release surfaces, which takes the lock */
	gx_drawable_destroy(gx_gl_sys(), c->d);
	return 0;
}

EXPORT int gliSetInteger(GX_CONTEXT *c, int name, const unsigned *v)
{
	static int logs;
	TO_ES1(gx1_set_integer(c, name, v))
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
	TO_ES1(gx1_get_integer(c, name, v))
	if (logs++ < 20) gx_log("gl: gliGetInteger %d (answer 0)", name);
	if (v) *v = 0;
	return 0;
}

#include "gx_tests.h"
