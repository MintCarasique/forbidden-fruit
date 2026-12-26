/* What stands in for EGL between GLENGINE and IMG's GLES 2.0 driver (gx_gl.c, D-043). Needs egl_internal.h before it. */
#ifndef GX_GL_H
#define GX_GL_H

typedef struct GX_DRAWABLE {        /* where a context draws when no framebuffer object is bound */
	EGLDrawableParams params;
	EGLRenderSurface surface;
	PVRSRV_CLIENT_MEM_INFO *mem;
} GX_DRAWABLE;

typedef struct GX_IMAGE {           /* memory of others that becomes a texture or a render target */
	EGLImage image;
	int refs;
	int upright;                    /* a window: the first row is the top one */
	void (*release)(struct GX_IMAGE *);
} GX_IMAGE;

SrvSysContext *gx_gl_sys(void);     /* connect once; IMG_NULL: no GPU */
GX_DRAWABLE *gx_drawable_create(SrvSysContext *sys, unsigned w, unsigned h);
void gx_drawable_destroy(SrvSysContext *sys, GX_DRAWABLE *d);
typedef IMG_BOOL GX_CREATE(SrvSysContext *, EGLContextHandle *, EGLcontextMode *, EGLContextHandle);
EGLContextHandle gx_context_create(GX_CREATE *create, SrvSysContext *sys, EGLContextHandle share);	/* create: of the driver */
#endif
