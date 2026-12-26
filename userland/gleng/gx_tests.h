/*
 * The end of gx_eagl.c: a picture drawn through the functions that iOS gets, and its points read back (galaxys_gl bit 1, D-097). Copy one
 * checks what gx_more.h adds to OpenGL ES 2.0, copy two the driver for 1.1. Like gx_gl_test it needs the chip: QEMU draws nothing.
 */
#define TW 64
#define TH 64
static int test_bad;
static void test_px(void *ctx, const char *what, int x, int y, int r, int g, int b)
{
	GLubyte c[4] = { 1, 2, 3, 4 };
	d_glReadPixels(ctx, x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, c);
	if (abs(c[0] - r) <= 3 && abs(c[1] - g) <= 3 && abs(c[2] - b) <= 3) return;
	test_bad++;
	gx_log("gl test ES " ES_NAME ": %s: (%d,%d) is %u %u %u, not %d %d %d", what, x, y, c[0], c[1], c[2], r, g, b);
}

static GLuint test_target(void *ctx, GLuint *texture)	/* a framebuffer object with a texture, both bound */
{
	GLuint fbo;
	d_glGenTextures(ctx, 1, texture);
	d_glBindTexture(ctx, GL_TEXTURE_2D, *texture);
	x_glTexStorage2D(ctx, GL_TEXTURE_2D, 1, 0x8058, TW, TH);
	d_glTexParameterf(ctx, GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	d_glTexParameterf(ctx, GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	d_glGenFramebuffers(ctx, 1, &fbo);
	x_glBindFramebuffer(ctx, GL_FRAMEBUFFER, fbo);
	x_glFramebufferTexture2D(ctx, GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, *texture, 0);
	return fbo;
}

static GX_CONTEXT *test_context(void)
{
	static GX_SHARE share;
	SrvSysContext *sys = gx_gl_sys();
	GX_CONTEXT *c = sys ? context_new(sys, &share) : 0;
	if (!c || !c->gc) {
		gx_log("gl test ES " ES_NAME ": no context");
		return 0;
	}
	GX_IN(c);
	gx_log("gl test ES " ES_NAME ": %s, %s, %s", (const char *) x_glGetString(c, GL_RENDERER), (const char *) x_glGetString(c, GL_VERSION),
		   (const char *) x_glGetString(c, GL_EXTENSIONS));
	return c;
}

static int test_end(GX_CONTEXT *c, IMG_UINT32 t0)
{
	GLenum e = x_glGetError(c);
	if (e != GL_NO_ERROR) test_bad++;
	gx_log("gl test ES " ES_NAME ": %s, %d wrong points, error %#x, %u ms", test_bad ? "FAILED" : "PASSED", test_bad, (unsigned) e,
		   (unsigned) (PVRSRVClockus() - t0) / 1000);
	gliDestroyContext(c);
	return test_bad;
}

#if !defined(GX_ES1)
/*
 * The driver's copies of vertices, two of which are ours (gl-0003): every size, stride and count against a plain loop. Needs no chip, so
 * QEMU checks it too. Booter 0214 took a stride of bytes for one of words, and no test had vertices with something between them.
 */
extern void (*const CopyData[4][7])(const unsigned char *src, unsigned char *dst, unsigned stride, unsigned count);
extern void (*const MemCopyData[4][7])(const unsigned char *src, unsigned char *dst, unsigned stride, unsigned count);
static int copy_test(void)
{
	static const unsigned char bytes[7] = { 1, 1, 2, 2, 4, 2, 4 };	/* GLES2_STREAMTYPE_... */
	static unsigned char src[64 * 20 + 16], dst[16 * 20 + 16];
	unsigned words, type, size, step, n, i, k, checks = 0, wrong = 0;
	for (i = 0; i < sizeof(src); i++) src[i] = i * 7 + (i >> 8) * 3 + 1;
	for (words = 1; words <= 4; words++) for (type = 0; type < 7; type++) {
		size = words * bytes[type];
		for (step = size; step <= 64; step += bytes[type]) for (n = 0; n <= 19; n++) {
			memset(dst, 0, sizeof(dst));
			(step == size ? MemCopyData : CopyData)[words - 1][type](src + bytes[type], dst, step, n);
			for (k = 0; k < n; k++) if (memcmp(dst + k * size, src + bytes[type] + k * step, size)) break;
			for (i = n * size; i < sizeof(dst) && !dst[i]; i++) ;
			checks++;
			if (k == n && i == sizeof(dst)) continue;
			if (wrong++ < 5) gx_log("gl test: copy of %u vertices, %u of type %u, %u bytes apart: vertex %u is wrong", n, words, type, step, k);
		}
	}
	gx_log("gl test: copies of vertices %s, %u of %u wrong", wrong ? "FAILED" : "PASSED", wrong, checks);
	return wrong;
}

int gx_es2_test(void)
{
	/* Lower left half; the texture's first point everywhere. As iOS has it: other things between the vertices, which must not be drawn */
	static const GLfloat tri[] = { -1, -1, 0, 0, 9, 9, 9, 9, 1, -1, 0, 0, 9, 9, 9, 9, -1, 1, 0, 0, 9, 9, 9, 9 };
	static const GLubyte white[4] = { 255, 255, 255, 255 };
	IMG_UINT32 t0 = PVRSRVClockus();
	GX_CONTEXT *c = test_context();
	GLuint target, texture, fbo, rb, dot, p;
	GLint v = 0;
	GLubyte e[4];
	void *sync;
	int i, soft = 0;
	if (copy_test()) test_bad++;
	if (!c) return 1;
	target = test_target(c, &texture);
	d_glGenFramebuffers(c, 1, &fbo);
	x_glBindFramebuffer(c, GL_FRAMEBUFFER, fbo);
	d_glGenRenderbuffers(c, 1, &rb);
	d_glBindRenderbuffer(c, GL_RENDERBUFFER, rb);
	x_glGetIntegerv(c, 0x8D57, &v);
	x_glRenderbufferStorageMultisample(c, GL_RENDERBUFFER, 4, 0x8058, TW, TH);
	x_glFramebufferRenderbuffer(c, GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb);
	gx_log("gl test ES 2.0: %d samples at most, framebuffer object with samples: status %#x", (int) v, (unsigned) x_glCheckFramebufferStatus(c, GL_FRAMEBUFFER));
	x_glViewport(c, 0, 0, TW, TH);
	d_glClearColor(c, 0, 0, 1, 1);
	x_glClear(c, GL_COLOR_BUFFER_BIT);
	d_glGenTextures(c, 1, &dot);
	d_glBindTexture(c, GL_TEXTURE_2D, dot);
	x_glTexImage2D(c, GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
	d_glTexParameterf(c, GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	p = copy_program();
	d_glUseProgram(c, p);
	d_glVertexAttribPointer(c, 0, 4, GL_FLOAT, GL_FALSE, 32, tri);
	d_glEnableVertexAttribArray(c, 0);
	x_glDrawArrays(c, GL_TRIANGLES, 0, 3);
	d_glEnable(c, GL_BLEND);
	x_glBindFramebuffer(c, 0x8CA9, target);
	x_glBindFramebuffer(c, 0x8CA8, fbo);
	x_glResolveMultisample(c);
	sync = x_glFenceSync(c, 0x9117, 0);
	if (x_glClientWaitSync(c, sync, 1, 1000000000ull) != 0x911A) test_bad++;
	x_glDeleteSync(c, sync);
	test_px(c, "resolved, lower left", 8, 8, 255, 255, 255);
	test_px(c, "resolved, upper right", TW - 8, TH - 8, 0, 0, 255);
	for (i = 8; i < TW - 8; i++) {			/* the edge: with samples its points are neither white nor blue */
		d_glReadPixels(c, i, TH - 1 - i, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, e);
		if (e[0] > 20 && e[0] < 235) soft++;
	}
	if (!soft) test_bad++;
	if (!d_glIsEnabled(c, GL_BLEND)) test_bad++;	/* everything as it was */
	gx_log("gl test ES 2.0: %d of %d points on the edge are mixed", soft, TW - 16);
	return test_end(c, t0);
}
#else
EXPORT int gx_es1_test(void)
{
	static const GLfloat tri[] = { 0, 0, 64, 0, 0, 64 }, quad[] = { 16, 16, 48, 16, 16, 48, 48, 48 }, st[] = { 0, 0, 1, 0, 0, 1, 1, 1 };
	static const GLfloat front[] = { 0, 0, 1, 0 }, green[] = { 0, 1, 0, 1 }, black[] = { 0, 0, 0, 1 }, full[] = { 1, 1, 1, 1 };
	static const GLubyte colours[] = { 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255 };
	static const GLubyte img[] = { 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255 };
	IMG_UINT32 t0 = PVRSRVClockus();
	GX_CONTEXT *c = test_context();
	GLuint texture, tex;
	if (!c) return 1;
	test_target(c, &texture);
	gx_log("gl test ES 1.1: framebuffer object: status %#x", (unsigned) x_glCheckFramebufferStatus(c, GL_FRAMEBUFFER));
	x_glViewport(c, 0, 0, TW, TH);
	d_glClearColor(c, 0, 0, 1, 1);
	x_glClear(c, GL_COLOR_BUFFER_BIT);
	d_glMatrixMode(c, GL_PROJECTION);
	d_glLoadIdentity(c);
	d_glOrthof(c, 0, TW, 0, TH, -1, 1);
	d_glMatrixMode(c, GL_MODELVIEW);
	d_glLoadIdentity(c);
	/* colours of the vertices */
	d_glDisable(c, GL_TEXTURE_2D);
	d_glVertexPointer(c, 2, GL_FLOAT, 0, tri);
	d_glEnableClientState(c, GL_VERTEX_ARRAY);
	d_glColorPointer(c, 4, GL_UNSIGNED_BYTE, 0, colours);
	d_glEnableClientState(c, GL_COLOR_ARRAY);
	x_glDrawArrays(c, GL_TRIANGLES, 0, 3);
	test_px(c, "triangle", 4, 4, 255, 0, 0);
	test_px(c, "beside it", TW - 4, TH - 4, 0, 0, 255);
	/* a texture, times a colour */
	d_glDisableClientState(c, GL_COLOR_ARRAY);
	d_glColor4f(c, 1, 1, 0, 1);
	d_glGenTextures(c, 1, &tex);
	d_glBindTexture(c, GL_TEXTURE_2D, tex);
	d_glTexParameterf(c, GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	d_glTexParameterf(c, GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	x_glTexImage2D(c, GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, img);
	d_glEnable(c, GL_TEXTURE_2D);
	d_glVertexPointer(c, 2, GL_FLOAT, 0, quad);
	d_glTexCoordPointer(c, 2, GL_FLOAT, 0, st);
	d_glEnableClientState(c, GL_TEXTURE_COORD_ARRAY);
	x_glDrawArrays(c, GL_TRIANGLE_STRIP, 0, 4);
	test_px(c, "texture, red", 24, 24, 255, 0, 0);
	test_px(c, "texture, green", 40, 24, 0, 255, 0);
	test_px(c, "texture, blue times yellow", 24, 40, 0, 0, 0);
	test_px(c, "texture, white times yellow", 40, 40, 255, 255, 0);
	/* a light: green material, white light from the front */
	d_glDisable(c, GL_TEXTURE_2D);
	d_glDisableClientState(c, GL_TEXTURE_COORD_ARRAY);
	d_glEnable(c, GL_LIGHTING);
	d_glEnable(c, GL_LIGHT0);
	d_glLightfv(c, GL_LIGHT0, GL_POSITION, front);
	d_glLightfv(c, GL_LIGHT0, GL_DIFFUSE, full);
	d_glLightModelfv(c, GL_LIGHT_MODEL_AMBIENT, black);
	d_glMaterialfv(c, GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, green);
	d_glNormal3f(c, 0, 0, 1);
	x_glDrawArrays(c, GL_TRIANGLE_STRIP, 0, 4);
	test_px(c, "light", 32, 32, 0, 255, 0);
	return test_end(c, t0);
}
#endif
