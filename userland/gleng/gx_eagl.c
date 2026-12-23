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
#include <stdio.h>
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
#define FBOS 8
typedef struct GX_CONTEXT {		/* the "GLI context". Never freed: another thread may still have it as its last one */
	EGLContextHandle gc;
	GX_DRAWABLE *d;
	GX_SHARE *share;
	struct GX_CONTEXT *next;
	pthread_t owner;		/* the thread that made it current last */
	GLenum error;			/* seen by the watch below, not yet by the caller */
	int number;
	unsigned row_bytes;		/* GL_UNPACK_ROW_BYTES_APPLE; 0 = as the alignment says */
	GLuint fbo;			/* D-061: bound now */
	struct GX_FBO { GLuint fbo, name, small; } fbos[FBOS];	/* those with a surface as large as the screen: iOS's texture; ours, if it is in use */
	int small;			/* the bound one has a small picture */
	int view[4], cut[4], view_set, cut_set;	/* viewport and scissor as iOS asked for them */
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
#include "gx_small.h"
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
	d_glDrawArrays(ctx, mode, first, n);
	if (loaded) gx_stats.draw_us += PVRSRVClockus() - t0;
}

static void x_glDrawElements(void *ctx, GLenum mode, GLsizei n, GLenum type, const GLvoid *at)
{
	IMG_UINT32 t0 = loaded ? PVRSRVClockus() : 0;
	drawn = 1;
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
		for (k = 0; list[i] && k < FBOS; k++) if (c->fbos[k].name == list[i]) c->fbos[k].fbo = c->fbos[k].name = 0;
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
	copy = rows_begin(ctx, w, h, format, type, &data, &align);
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
	copy = rows_begin(ctx, w, h, format, type, &data, &align);
	d_glTexSubImage2D(ctx, target, level, x, y, w, h, format, plain_type(type), data);
	rows_done(copy, align);
	loaded_more(t0, w, h, format, type, data);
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
int gx_small;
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
static void fbo_used(GX_CONTEXT *c)
{
	struct GX_FBO *f = c->fbo ? fbo_find(c, c->fbo) : 0;
	GLuint small;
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
	d_glBindFramebuffer(ctx, target, fbo);
	c->fbo = fbo;
	fbo_used(c);
}

static void x_glDeleteFramebuffers(void *ctx, GLsizei n, const GLuint *list)
{
	GX_CONTEXT *c = ctx;
	struct GX_FBO *f;
	GLsizei i;
	for (i = 0; i < n; i++) {
		if (!list[i]) continue;
		if ((f = fbo_find(c, list[i]))) f->fbo = 0;
		if (c->fbo == list[i]) c->fbo = 0;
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
	d_glFramebufferTexture2D(ctx, target, at, kind, name, level);
	if (!gx_small || at != GL_COLOR_ATTACHMENT0 || !c->fbo) return;
	if ((f = fbo_find(c, c->fbo))) f->fbo = 0;
	if (name && !level && large_find(c, name) >= 0) {
		if ((f = fbo_find(c, 0))) {
			f->fbo = c->fbo;
			f->name = name;
			f->small = 0;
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

static void x_glFinish(void *ctx) { d_glFinish(ctx); surfaces_finish(); }
static void x_glFinishObjectAPPLE(void *ctx, GLenum object, GLint name) { x_glFinish(ctx); }

static const struct { short slot; void *f; } dispatch[] = {
	GX_DISPATCH
	{ 470, x_glFinishObjectAPPLE },
};
static const struct { void *of, *f; } instead[] = {
	{ d_glGetError, x_glGetError }, { d_glGetString, x_glGetString }, { d_glGetIntegerv, x_glGetIntegerv }, { d_glTexImage2D, x_glTexImage2D },
	{ d_glTexSubImage2D, x_glTexSubImage2D }, { d_glPixelStorei, x_glPixelStorei }, { d_glShaderSource, x_glShaderSource }, { d_glCompileShader, x_glCompileShader }, { d_glLinkProgram, x_glLinkProgram },
	{ d_glDeleteTextures, x_glDeleteTextures }, { d_glDrawArrays, x_glDrawArrays }, { d_glDrawElements, x_glDrawElements },
	{ d_glFlush, frame_done }, { d_glFinish, x_glFinish }, { d_glViewport, x_glViewport }, { d_glScissor, x_glScissor },
	{ d_glBindFramebuffer, x_glBindFramebuffer }, { d_glDeleteFramebuffers, x_glDeleteFramebuffers },
	{ d_glFramebufferTexture2D, x_glFramebufferTexture2D }, { d_glTexParameteri, x_glTexParameteri }, { d_glTexParameterf, x_glTexParameterf },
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
	struct GX_SURFACE *whole;	/* D-061: this is the small picture in the memory of that one; not in the list */
	GLuint small;			/* our texture with the small picture, 0: none now */
	int shrunk;			/* the memory holds the small picture, for good */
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
		if (s->i.image.ui32Height == 960 && sync)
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
	GX_SURFACE *busy[8], *s;
	int n = 0, i;
	pthread_mutex_lock(&lock);
	for (s = surfaces; s && n < 8; s = s->next) if (surface_busy(s)) {
		__sync_fetch_and_add(&s->i.refs, 1);
		busy[n++] = s;
	}
	pthread_mutex_unlock(&lock);
	for (i = 0; i < n; i++) {
		const PVRSRV_CLIENT_SYNC_INFO *sync = busy[i]->i.image.psMemInfo->psClientSyncInfo;
		if (aheads < 4 && !gx_fence(gx_gl_sys()->s3D.psConnection, sync, busy[i]->id)) {
			ahead[aheads].s = busy[i];
			ahead[aheads++].until = sync->psSyncData->ui32WriteOpsPending;
			continue;
		}
		surface_wait(busy[i]);
		KEGLUnbindImage(&busy[i]->i);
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
	if (!gx_small || s->i.image.ui32Width != GX_LARGE_W || s->i.image.ui32Height != GX_LARGE_H || s->i.image.ui32Stride != GX_LARGE_W * 4 ||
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
