/*
 * Functions of iOS's GL that IMG's driver does not have (D-097), part of gx_eagl.c, for both versions of OpenGL ES. No program that comes with
 * iOS 6.1.3 has called one of them so far (all phone logs up to 0212). The strings of glGetString do not name these extensions yet.
 */
static void x_glFinish(void *ctx);

/* APPLE_fence, APPLE_sync: whoever asks for one gets it finished. The order is right, only nothing goes on at the same time. */
static unsigned fences;
static void x_glGenFences(void *ctx, GLsizei n, GLuint *names) { while (n-- > 0) *names++ = __sync_add_and_fetch(&fences, 1); }
static void x_glNothing(void *ctx) { }		/* also for names of objects and marks for a debugger */
static GLboolean x_glIsFence(void *ctx, GLuint fence) { return fence && fence <= fences; }
static GLboolean x_glTestFence(void *ctx, GLuint fence) { x_glFinish(ctx); return GL_TRUE; }
static GLboolean x_glTestObject(void *ctx, GLenum kind, GLuint name) { x_glFinish(ctx); return GL_TRUE; }

static void x_glGetObjectLabel(void *ctx, GLenum kind, GLuint name, GLsizei size, GLsizei *length, char *label)
{
	if (length) *length = 0;
	if (size > 0 && label) *label = 0;
}

typedef struct { unsigned magic; } GX_SYNC;
#define SYNC_MAGIC 0x434E5953
static void *x_glFenceSync(void *ctx, GLenum condition, GLbitfield flags)
{
	GX_SYNC *s = malloc(sizeof(*s));
	if (s) s->magic = SYNC_MAGIC;
	return s;
}
static GLboolean x_glIsSync(void *ctx, const GX_SYNC *s) { return s && s->magic == SYNC_MAGIC; }
static void x_glDeleteSync(void *ctx, GX_SYNC *s)
{
	if (!s) return;
	s->magic = 0;
	free(s);
}
static GLenum x_glClientWaitSync(void *ctx, GX_SYNC *s, GLbitfield flags, unsigned long long ns)
{
	x_glFinish(ctx);
	return 0x911A;				/* ALREADY_SIGNALED */
}
static void x_glGetSynciv(void *ctx, GX_SYNC *s, GLenum name, GLsizei size, GLsizei *length, GLint *v)
{
	if (length) *length = size > 0;
	if (size < 1 || !v) return;
	switch (name) {
	case 0x9112: *v = 0x9116; break;	/* OBJECT_TYPE: SYNC_FENCE */
	case 0x9113: *v = 0x9117; break;	/* SYNC_CONDITION: SYNC_GPU_COMMANDS_COMPLETE */
	case 0x9114: x_glFinish(ctx); *v = 0x9119; break;	/* SYNC_STATUS: SIGNALED */
	default: *v = 0;
	}
}
static void x_glGetInteger64v(void *ctx, GLenum name, long long *v)
{
	GLint a[4] = { 0, 0, 0, 0 };
	if (name != 0x9111 /* MAX_SERVER_WAIT_TIMEOUT */) x_glGetIntegerv(ctx, name, a);
	if (v) *v = a[0];
}

/* EXT_texture_storage: all levels of a texture at once */
static void x_glTexStorage2D(void *ctx, GLenum target, GLsizei levels, GLenum internal, GLsizei w, GLsizei h)
{
	static const struct { unsigned short internal, format, type; } known[] = {
		{ 0x8058, GL_RGBA, GL_UNSIGNED_BYTE }, { 0x93A1, GL_BGRA_EXT, GL_UNSIGNED_BYTE }, { 0x8051, GL_RGB, GL_UNSIGNED_BYTE },
		{ 0x8D62, GL_RGB, GL_UNSIGNED_SHORT_5_6_5 }, { 0x8056, GL_RGBA, GL_UNSIGNED_SHORT_4_4_4_4 }, { 0x8057, GL_RGBA, GL_UNSIGNED_SHORT_5_5_5_1 },
		{ 0x803C, GL_ALPHA, GL_UNSIGNED_BYTE }, { 0x8040, GL_LUMINANCE, GL_UNSIGNED_BYTE }, { 0x8045, GL_LUMINANCE_ALPHA, GL_UNSIGNED_BYTE },
	};
	unsigned i, face, faces = target == 0x8513 /* TEXTURE_CUBE_MAP */ ? 6 : 1;
	GLsizei level;
	for (i = 0; i < sizeof(known) / sizeof(known[0]) && known[i].internal != internal; i++) ;
	if (i == sizeof(known) / sizeof(known[0])) {
		((GX_CONTEXT *) ctx)->error = GL_INVALID_ENUM;
		return;
	}
	for (level = 0; level < levels; level++) {
		for (face = 0; face < faces; face++)
			x_glTexImage2D(ctx, faces == 6 ? 0x8515 + face : target, level, known[i].format, w, h, 0, known[i].format, known[i].type, 0);
		if (w > 1) w >>= 1;
		if (h > 1) h >>= 1;
	}
}

/* EXT_map_buffer_range: the driver maps the whole buffer, uncached, so there is nothing to flush */
static void *x_glMapBufferRange(void *ctx, GLenum target, long at, long size, GLbitfield access)
{
	char *p = d_glMapBufferOES(ctx, target, 0x88B9 /* WRITE_ONLY_OES */);
	return p ? p + at : 0;
}

#if !defined(GX_ES1)
/*
 * EXT_occlusion_query_boolean: "something was visible" is always allowed as an answer for the conservative kind, and harmless for the
 * other one: more is drawn than need be.
 */
static unsigned queries;
static void x_glGenQueries(void *ctx, GLsizei n, GLuint *names) { while (n-- > 0) *names++ = __sync_add_and_fetch(&queries, 1); }
static GLboolean x_glIsQuery(void *ctx, GLuint name) { return name && name <= queries; }
static void x_glGetQueryiv(void *ctx, GLenum target, GLenum what, GLint *v) { if (v) *v = 0; }
static void x_glGetQueryObjectuiv(void *ctx, GLuint name, GLenum what, GLuint *v) { if (v) *v = 1; }

/*
 * APPLE_framebuffer_multisample. The chip draws a tile with four samples for each point and writes one colour to memory; it cannot do otherwise.
 * So the renderbuffer with samples is a texture that is attached with IMG's extension for this, and "resolve" draws that texture over the
 * framebuffer object that is bound for drawing.
 */
#define SAMPLED 16
static struct GX_SAMPLED { GX_SHARE *share; GLuint name, texture; int samples; unsigned w, h; GLenum internal; } sampled[SAMPLED];

static struct GX_SAMPLED *sampled_find(const GX_CONTEXT *c, GLuint name)
{
	int i;
	for (i = 0; name && i < SAMPLED; i++) if (sampled[i].name == name && sampled[i].share == c->share) return &sampled[i];
	return 0;
}

static void sampled_drop(GX_CONTEXT *c, GLuint name)
{
	struct GX_SAMPLED *s = sampled_find(c, name);
	if (!s) return;
	GX_IN(c);
	glDeleteTextures(1, &s->texture);
	s->name = 0;
}

static void x_glRenderbufferStorage(void *ctx, GLenum target, GLenum internal, GLsizei w, GLsizei h)
{
	GX_CONTEXT *c = ctx;
	if (sampled[0].share) sampled_drop(c, window_bound(c));
	d_glRenderbufferStorage(ctx, target, internal, w, h);
}

static void x_glRenderbufferStorageMultisample(void *ctx, GLenum target, GLsizei samples, GLenum internal, GLsizei w, GLsizei h)
{
	static int logs;
	GX_CONTEXT *c = ctx;
	struct GX_SAMPLED *s;
	GLuint name = window_bound(c);
	GLint bound = 0;
	int small = internal == GL_RGB565, i;
	if (samples <= 0 || !name) {
		x_glRenderbufferStorage(ctx, target, internal, w, h);
		return;
	}
	if (internal != 0x8058 && internal != 0x8051 && internal != GL_RGB565 && internal != GL_RGBA4 && internal != GL_RGB5_A1) {	/* depth, stencil */
		sampled_drop(c, name);
		d_glRenderbufferStorageMultisampleIMG(ctx, target, samples, internal, w, h);
		return;
	}
	if (!(s = sampled_find(c, name))) {
		for (i = 0; i < SAMPLED && sampled[i].name; i++) ;
		if (i == SAMPLED) {
			c->error = GL_OUT_OF_MEMORY;
			return;
		}
		s = &sampled[i];
		glGenTextures(1, &s->texture);
		s->share = c->share;
		s->name = name;
	}
	s->samples = samples > 4 ? 4 : samples;
	s->w = w;
	s->h = h;
	s->internal = internal;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
	glBindTexture(GL_TEXTURE_2D, s->texture);
	glTexImage2D(GL_TEXTURE_2D, 0, small ? GL_RGB : GL_RGBA, w, h, 0, small ? GL_RGB : GL_RGBA, small ? GL_UNSIGNED_SHORT_5_6_5 : GL_UNSIGNED_BYTE, 0);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, bound);
	if (logs++ < 5) gx_log("gl: renderbuffer %u: %dx%d with %d samples", (unsigned) name, (int) w, (int) h, s->samples);
}

/* 1: "name" has samples, and it is attached to the framebuffer object that is bound */
static int sampled_attach(GX_CONTEXT *c, GLenum at, GLuint name)
{
	struct GX_SAMPLED *s = at == GL_COLOR_ATTACHMENT0 ? sampled_find(c, name) : 0;
	int i;
	if (at != GL_COLOR_ATTACHMENT0) return 0;
	for (i = 0; i < SAMPLED && c->multi[i].fbo != c->fbo; i++) ;
	if (i < SAMPLED) c->multi[i].fbo = 0;
	if (!s || !c->fbo) return 0;
	for (i = 0; i < SAMPLED && c->multi[i].fbo; i++) ;
	if (i < SAMPLED) {
		c->multi[i].fbo = c->fbo;
		c->multi[i].name = name;
	}
	GX_IN(c);
	glFramebufferTexture2DMultisampleIMG(GL_FRAMEBUFFER, at, GL_TEXTURE_2D, s->texture, 0, s->samples);
	return 1;
}

static GLuint copy_program(void)
{
	static const char vs[] = "attribute vec4 a; varying vec2 t; void main() { gl_Position = vec4(a.xy, 0.0, 1.0); t = a.zw; }";
	static const char fs[] = "precision mediump float; varying highp vec2 t; uniform sampler2D s; void main() { gl_FragColor = texture2D(s, t); }";
	const char *src[2] = { vs, fs };
	GLuint p = glCreateProgram(), sh;
	GLint ok = 0;
	int i;
	for (i = 0; i < 2; i++) {
		sh = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
		glShaderSource(sh, 1, &src[i], 0);
		glCompileShader(sh);
		glAttachShader(p, sh);
		glDeleteShader(sh);
	}
	glBindAttribLocation(p, 0, "a");
	glLinkProgram(p);
	glGetProgramiv(p, GL_LINK_STATUS, &ok);
	if (!ok) gx_log("gl: the program that copies samples does not link");
	return p;
}

static void x_glResolveMultisample(void *ctx)
{
	static const GLfloat quad[] = { -1, -1, 0, 0, 1, -1, 1, 0, -1, 1, 0, 1, 1, 1, 1, 1 };
	static const GLenum off[] = { GL_BLEND, GL_CULL_FACE, GL_DEPTH_TEST, GL_STENCIL_TEST };
	GX_CONTEXT *c = ctx;
	struct GX_SAMPLED *s;
	GLboolean on[4], mask[4];
	GLint program, unit, texture, vao, view[4];
	int i;
	for (i = 0; i < SAMPLED && !(c->multi[i].fbo && c->multi[i].fbo == c->read); i++) ;
	s = i < SAMPLED ? sampled_find(c, c->multi[i].name) : 0;
	if (!s || c->read == c->fbo) {
		c->error = GL_INVALID_OPERATION;
		return;
	}
	if (c->want) window_ready(c);
	GX_IN(ctx);
	glGetIntegerv(GL_CURRENT_PROGRAM, &program);
	glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
	glGetIntegerv(0x85B5 /* VERTEX_ARRAY_BINDING_OES */, &vao);
	glGetIntegerv(GL_VIEWPORT, view);
	glGetBooleanv(GL_COLOR_WRITEMASK, mask);
	for (i = 0; i < 4; i++) if ((on[i] = glIsEnabled(off[i]))) glDisable(off[i]);
	if (!c->copy) c->copy = copy_program();
	if (!c->vao) glGenVertexArraysOES(1, &c->vao);
	glActiveTexture(GL_TEXTURE0);
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
	glBindTexture(GL_TEXTURE_2D, s->texture);
	glBindVertexArrayOES(c->vao);
	if (!c->corners) glGenBuffers(1, &c->corners);
	{
		GLint buffer;
		glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buffer);
		glBindBuffer(GL_ARRAY_BUFFER, c->corners);
		glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
		glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, 0);
		glEnableVertexAttribArray(0);
		glBindBuffer(GL_ARRAY_BUFFER, buffer);
	}
	glUseProgram(c->copy);
	glUniform1i(glGetUniformLocation(c->copy, "s"), 0);
	glViewport(0, 0, s->w, s->h);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	drawn = 1;
	glColorMask(mask[0], mask[1], mask[2], mask[3]);
	glViewport(view[0], view[1], view[2], view[3]);
	glUseProgram(program);
	glBindVertexArrayOES(vao);
	glBindTexture(GL_TEXTURE_2D, texture);
	glActiveTexture(unit);
	for (i = 0; i < 4; i++) if (on[i]) glEnable(off[i]);
}
#else
static void x_glRenderbufferStorageMultisample(void *ctx, GLenum target, GLsizei samples, GLenum internal, GLsizei w, GLsizei h)
{
	d_glRenderbufferStorage(ctx, target, internal, w, h);	/* the driver for 1.1 has no samples. Nothing says that there are any */
}
#endif

#define GX_MORE \
	{ 463, x_glGenFences }, { 464, x_glNothing }, { 465, x_glNothing }, { 466, x_glIsFence }, { 467, x_glTestFence }, { 468, x_glTestFence }, \
	{ 469, x_glTestObject }, { 787, x_glMapBufferRange }, { 788, x_glNothing }, { 806, x_glNothing }, { 807, x_glGetObjectLabel }, { 808, x_glNothing }, \
	{ 809, x_glNothing }, { 810, x_glNothing }, { 902, x_glNothing }, { 903, x_glNothing }, { 905, x_glFenceSync }, { 906, x_glIsSync }, \
	{ 907, x_glDeleteSync }, { 908, x_glClientWaitSync }, { 909, x_glNothing }, { 910, x_glGetInteger64v }, { 911, x_glGetSynciv }, \
	{ 912, x_glTexStorage2D }, { 756, x_glRenderbufferStorageMultisample },
#define GX_MORE_ES2 \
	{ 634, x_glGenQueries }, { 635, x_glNothing }, { 636, x_glIsQuery }, { 637, x_glNothing }, { 638, x_glNothing }, { 639, x_glGetQueryiv }, \
	{ 640, x_glGetQueryObjectuiv }, { 641, x_glGetQueryObjectuiv }, { 904, x_glResolveMultisample },
