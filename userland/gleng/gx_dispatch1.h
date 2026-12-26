/*
 * iOS 6.1.3's GL dispatch table for an OpenGL ES 1.1 context: slot number -> function of IMG's driver (D-097), like gx_dispatch.h.
 * Generated. The slots are those that GLEngine's gliInitDispatchTable fills for such a context, named after the gl* functions of
 * OpenGLES.framework that jump through them.
 */
static void d_glAlphaFunc(void *ctx, GLenum a0, GLclampf a1) { GX_IN(ctx); glAlphaFunc(a0, a1); GX_OUT("glAlphaFunc"); }
static void d_glBindTexture(void *ctx, GLenum a0, GLuint a1) { GX_IN(ctx); glBindTexture(a0, a1); GX_OUT("glBindTexture"); }
static void d_glBlendFunc(void *ctx, GLenum a0, GLenum a1) { GX_IN(ctx); glBlendFunc(a0, a1); GX_OUT("glBlendFunc"); }
static void d_glClear(void *ctx, GLbitfield a0) { GX_IN(ctx); glClear(a0); GX_OUT("glClear"); }
static void d_glClearColor(void *ctx, GLclampf a0, GLclampf a1, GLclampf a2, GLclampf a3) { GX_IN(ctx); glClearColor(a0, a1, a2, a3); GX_OUT("glClearColor"); }
static void d_glClearStencil(void *ctx, GLint a0) { GX_IN(ctx); glClearStencil(a0); GX_OUT("glClearStencil"); }
static void d_glColor4f(void *ctx, GLfloat a0, GLfloat a1, GLfloat a2, GLfloat a3) { GX_IN(ctx); glColor4f(a0, a1, a2, a3); GX_OUT("glColor4f"); }
static void d_glColor4ub(void *ctx, GLubyte a0, GLubyte a1, GLubyte a2, GLubyte a3) { GX_IN(ctx); glColor4ub(a0, a1, a2, a3); GX_OUT("glColor4ub"); }
static void d_glColorMask(void *ctx, GLboolean a0, GLboolean a1, GLboolean a2, GLboolean a3) { GX_IN(ctx); glColorMask(a0, a1, a2, a3); GX_OUT("glColorMask"); }
static void d_glColorPointer(void *ctx, GLint a0, GLenum a1, GLsizei a2, const GLvoid * a3) { GX_IN(ctx); glColorPointer(a0, a1, a2, a3); GX_OUT("glColorPointer"); }
static void d_glCopyTexImage2D(void *ctx, GLenum a0, GLint a1, GLenum a2, GLint a3, GLint a4, GLsizei a5, GLsizei a6, GLint a7) { GX_IN(ctx); glCopyTexImage2D(a0, a1, a2, a3, a4, a5, a6, a7); GX_OUT("glCopyTexImage2D"); }
static void d_glCopyTexSubImage2D(void *ctx, GLenum a0, GLint a1, GLint a2, GLint a3, GLint a4, GLint a5, GLsizei a6, GLsizei a7) { GX_IN(ctx); glCopyTexSubImage2D(a0, a1, a2, a3, a4, a5, a6, a7); GX_OUT("glCopyTexSubImage2D"); }
static void d_glCullFace(void *ctx, GLenum a0) { GX_IN(ctx); glCullFace(a0); GX_OUT("glCullFace"); }
static void d_glDeleteTextures(void *ctx, GLsizei a0, const GLuint * a1) { GX_IN(ctx); glDeleteTextures(a0, a1); GX_OUT("glDeleteTextures"); }
static void d_glDepthFunc(void *ctx, GLenum a0) { GX_IN(ctx); glDepthFunc(a0); GX_OUT("glDepthFunc"); }
static void d_glDepthMask(void *ctx, GLboolean a0) { GX_IN(ctx); glDepthMask(a0); GX_OUT("glDepthMask"); }
static void d_glDisable(void *ctx, GLenum a0) { GX_IN(ctx); glDisable(a0); GX_OUT("glDisable"); }
static void d_glDisableClientState(void *ctx, GLenum a0) { GX_IN(ctx); glDisableClientState(a0); GX_OUT("glDisableClientState"); }
static void d_glDrawArrays(void *ctx, GLenum a0, GLint a1, GLsizei a2) { GX_IN(ctx); glDrawArrays(a0, a1, a2); GX_OUT("glDrawArrays"); }
static void d_glDrawElements(void *ctx, GLenum a0, GLsizei a1, GLenum a2, const GLvoid * a3) { GX_IN(ctx); glDrawElements(a0, a1, a2, a3); GX_OUT("glDrawElements"); }
static void d_glEnable(void *ctx, GLenum a0) { GX_IN(ctx); glEnable(a0); GX_OUT("glEnable"); }
static void d_glEnableClientState(void *ctx, GLenum a0) { GX_IN(ctx); glEnableClientState(a0); GX_OUT("glEnableClientState"); }
static void d_glFinish(void *ctx) { GX_IN(ctx); glFinish(); GX_OUT("glFinish"); }
static void d_glFlush(void *ctx) { GX_IN(ctx); glFlush(); GX_OUT("glFlush"); }
static void d_glFogf(void *ctx, GLenum a0, GLfloat a1) { GX_IN(ctx); glFogf(a0, a1); GX_OUT("glFogf"); }
static void d_glFogfv(void *ctx, GLenum a0, const GLfloat * a1) { GX_IN(ctx); glFogfv(a0, a1); GX_OUT("glFogfv"); }
static void d_glFrontFace(void *ctx, GLenum a0) { GX_IN(ctx); glFrontFace(a0); GX_OUT("glFrontFace"); }
static void d_glGenTextures(void *ctx, GLsizei a0, GLuint * a1) { GX_IN(ctx); glGenTextures(a0, a1); GX_OUT("glGenTextures"); }
static void d_glGetBooleanv(void *ctx, GLenum a0, GLboolean * a1) { GX_IN(ctx); glGetBooleanv(a0, a1); GX_OUT("glGetBooleanv"); }
static GLenum d_glGetError(void *ctx) { GLenum r; GX_IN(ctx); r = glGetError(); GX_OUT("glGetError"); return r; }
static void d_glGetFloatv(void *ctx, GLenum a0, GLfloat * a1) { GX_IN(ctx); glGetFloatv(a0, a1); GX_OUT("glGetFloatv"); }
static void d_glGetIntegerv(void *ctx, GLenum a0, GLint * a1) { GX_IN(ctx); glGetIntegerv(a0, a1); GX_OUT("glGetIntegerv"); }
static void d_glGetLightfv(void *ctx, GLenum a0, GLenum a1, GLfloat * a2) { GX_IN(ctx); glGetLightfv(a0, a1, a2); GX_OUT("glGetLightfv"); }
static void d_glGetMaterialfv(void *ctx, GLenum a0, GLenum a1, GLfloat * a2) { GX_IN(ctx); glGetMaterialfv(a0, a1, a2); GX_OUT("glGetMaterialfv"); }
static void d_glGetPointerv(void *ctx, GLenum a0, GLvoid ** a1) { GX_IN(ctx); glGetPointerv(a0, a1); GX_OUT("glGetPointerv"); }
static const GLubyte * d_glGetString(void *ctx, GLenum a0) { const GLubyte * r; GX_IN(ctx); r = glGetString(a0); GX_OUT("glGetString"); return r; }
static void d_glGetTexEnvfv(void *ctx, GLenum a0, GLenum a1, GLfloat * a2) { GX_IN(ctx); glGetTexEnvfv(a0, a1, a2); GX_OUT("glGetTexEnvfv"); }
static void d_glGetTexEnviv(void *ctx, GLenum a0, GLenum a1, GLint * a2) { GX_IN(ctx); glGetTexEnviv(a0, a1, a2); GX_OUT("glGetTexEnviv"); }
static void d_glGetTexParameterfv(void *ctx, GLenum a0, GLenum a1, GLfloat * a2) { GX_IN(ctx); glGetTexParameterfv(a0, a1, a2); GX_OUT("glGetTexParameterfv"); }
static void d_glGetTexParameteriv(void *ctx, GLenum a0, GLenum a1, GLint * a2) { GX_IN(ctx); glGetTexParameteriv(a0, a1, a2); GX_OUT("glGetTexParameteriv"); }
static void d_glHint(void *ctx, GLenum a0, GLenum a1) { GX_IN(ctx); glHint(a0, a1); GX_OUT("glHint"); }
static GLboolean d_glIsEnabled(void *ctx, GLenum a0) { GLboolean r; GX_IN(ctx); r = glIsEnabled(a0); GX_OUT("glIsEnabled"); return r; }
static GLboolean d_glIsTexture(void *ctx, GLuint a0) { GLboolean r; GX_IN(ctx); r = glIsTexture(a0); GX_OUT("glIsTexture"); return r; }
static void d_glLightModelf(void *ctx, GLenum a0, GLfloat a1) { GX_IN(ctx); glLightModelf(a0, a1); GX_OUT("glLightModelf"); }
static void d_glLightModelfv(void *ctx, GLenum a0, const GLfloat * a1) { GX_IN(ctx); glLightModelfv(a0, a1); GX_OUT("glLightModelfv"); }
static void d_glLightf(void *ctx, GLenum a0, GLenum a1, GLfloat a2) { GX_IN(ctx); glLightf(a0, a1, a2); GX_OUT("glLightf"); }
static void d_glLightfv(void *ctx, GLenum a0, GLenum a1, const GLfloat * a2) { GX_IN(ctx); glLightfv(a0, a1, a2); GX_OUT("glLightfv"); }
static void d_glLineWidth(void *ctx, GLfloat a0) { GX_IN(ctx); glLineWidth(a0); GX_OUT("glLineWidth"); }
static void d_glLoadIdentity(void *ctx) { GX_IN(ctx); glLoadIdentity(); GX_OUT("glLoadIdentity"); }
static void d_glLoadMatrixf(void *ctx, const GLfloat * a0) { GX_IN(ctx); glLoadMatrixf(a0); GX_OUT("glLoadMatrixf"); }
static void d_glLogicOp(void *ctx, GLenum a0) { GX_IN(ctx); glLogicOp(a0); GX_OUT("glLogicOp"); }
static void d_glMaterialf(void *ctx, GLenum a0, GLenum a1, GLfloat a2) { GX_IN(ctx); glMaterialf(a0, a1, a2); GX_OUT("glMaterialf"); }
static void d_glMaterialfv(void *ctx, GLenum a0, GLenum a1, const GLfloat * a2) { GX_IN(ctx); glMaterialfv(a0, a1, a2); GX_OUT("glMaterialfv"); }
static void d_glMatrixMode(void *ctx, GLenum a0) { GX_IN(ctx); glMatrixMode(a0); GX_OUT("glMatrixMode"); }
static void d_glMultMatrixf(void *ctx, const GLfloat * a0) { GX_IN(ctx); glMultMatrixf(a0); GX_OUT("glMultMatrixf"); }
static void d_glNormal3f(void *ctx, GLfloat a0, GLfloat a1, GLfloat a2) { GX_IN(ctx); glNormal3f(a0, a1, a2); GX_OUT("glNormal3f"); }
static void d_glNormalPointer(void *ctx, GLenum a0, GLsizei a1, const GLvoid * a2) { GX_IN(ctx); glNormalPointer(a0, a1, a2); GX_OUT("glNormalPointer"); }
static void d_glPixelStorei(void *ctx, GLenum a0, GLint a1) { GX_IN(ctx); glPixelStorei(a0, a1); GX_OUT("glPixelStorei"); }
static void d_glPointSize(void *ctx, GLfloat a0) { GX_IN(ctx); glPointSize(a0); GX_OUT("glPointSize"); }
static void d_glPolygonOffset(void *ctx, GLfloat a0, GLfloat a1) { GX_IN(ctx); glPolygonOffset(a0, a1); GX_OUT("glPolygonOffset"); }
static void d_glPopMatrix(void *ctx) { GX_IN(ctx); glPopMatrix(); GX_OUT("glPopMatrix"); }
static void d_glPushMatrix(void *ctx) { GX_IN(ctx); glPushMatrix(); GX_OUT("glPushMatrix"); }
static void d_glReadPixels(void *ctx, GLint a0, GLint a1, GLsizei a2, GLsizei a3, GLenum a4, GLenum a5, GLvoid * a6) { GX_IN(ctx); glReadPixels(a0, a1, a2, a3, a4, a5, a6); GX_OUT("glReadPixels"); }
static void d_glRotatef(void *ctx, GLfloat a0, GLfloat a1, GLfloat a2, GLfloat a3) { GX_IN(ctx); glRotatef(a0, a1, a2, a3); GX_OUT("glRotatef"); }
static void d_glScalef(void *ctx, GLfloat a0, GLfloat a1, GLfloat a2) { GX_IN(ctx); glScalef(a0, a1, a2); GX_OUT("glScalef"); }
static void d_glScissor(void *ctx, GLint a0, GLint a1, GLsizei a2, GLsizei a3) { GX_IN(ctx); glScissor(a0, a1, a2, a3); GX_OUT("glScissor"); }
static void d_glShadeModel(void *ctx, GLenum a0) { GX_IN(ctx); glShadeModel(a0); GX_OUT("glShadeModel"); }
static void d_glStencilFunc(void *ctx, GLenum a0, GLint a1, GLuint a2) { GX_IN(ctx); glStencilFunc(a0, a1, a2); GX_OUT("glStencilFunc"); }
static void d_glStencilMask(void *ctx, GLuint a0) { GX_IN(ctx); glStencilMask(a0); GX_OUT("glStencilMask"); }
static void d_glStencilOp(void *ctx, GLenum a0, GLenum a1, GLenum a2) { GX_IN(ctx); glStencilOp(a0, a1, a2); GX_OUT("glStencilOp"); }
static void d_glTexCoordPointer(void *ctx, GLint a0, GLenum a1, GLsizei a2, const GLvoid * a3) { GX_IN(ctx); glTexCoordPointer(a0, a1, a2, a3); GX_OUT("glTexCoordPointer"); }
static void d_glTexEnvf(void *ctx, GLenum a0, GLenum a1, GLfloat a2) { GX_IN(ctx); glTexEnvf(a0, a1, a2); GX_OUT("glTexEnvf"); }
static void d_glTexEnvfv(void *ctx, GLenum a0, GLenum a1, const GLfloat * a2) { GX_IN(ctx); glTexEnvfv(a0, a1, a2); GX_OUT("glTexEnvfv"); }
static void d_glTexEnvi(void *ctx, GLenum a0, GLenum a1, GLint a2) { GX_IN(ctx); glTexEnvi(a0, a1, a2); GX_OUT("glTexEnvi"); }
static void d_glTexEnviv(void *ctx, GLenum a0, GLenum a1, const GLint * a2) { GX_IN(ctx); glTexEnviv(a0, a1, a2); GX_OUT("glTexEnviv"); }
static void d_glTexImage2D(void *ctx, GLenum a0, GLint a1, GLint a2, GLsizei a3, GLsizei a4, GLint a5, GLenum a6, GLenum a7, const GLvoid * a8) { GX_IN(ctx); glTexImage2D(a0, a1, a2, a3, a4, a5, a6, a7, a8); GX_OUT("glTexImage2D"); }
static void d_glTexParameterf(void *ctx, GLenum a0, GLenum a1, GLfloat a2) { GX_IN(ctx); glTexParameterf(a0, a1, a2); GX_OUT("glTexParameterf"); }
static void d_glTexParameterfv(void *ctx, GLenum a0, GLenum a1, const GLfloat * a2) { GX_IN(ctx); glTexParameterfv(a0, a1, a2); GX_OUT("glTexParameterfv"); }
static void d_glTexParameteri(void *ctx, GLenum a0, GLenum a1, GLint a2) { GX_IN(ctx); glTexParameteri(a0, a1, a2); GX_OUT("glTexParameteri"); }
static void d_glTexParameteriv(void *ctx, GLenum a0, GLenum a1, const GLint * a2) { GX_IN(ctx); glTexParameteriv(a0, a1, a2); GX_OUT("glTexParameteriv"); }
static void d_glTexSubImage2D(void *ctx, GLenum a0, GLint a1, GLint a2, GLint a3, GLsizei a4, GLsizei a5, GLenum a6, GLenum a7, const GLvoid * a8) { GX_IN(ctx); glTexSubImage2D(a0, a1, a2, a3, a4, a5, a6, a7, a8); GX_OUT("glTexSubImage2D"); }
static void d_glTranslatef(void *ctx, GLfloat a0, GLfloat a1, GLfloat a2) { GX_IN(ctx); glTranslatef(a0, a1, a2); GX_OUT("glTranslatef"); }
static void d_glVertexPointer(void *ctx, GLint a0, GLenum a1, GLsizei a2, const GLvoid * a3) { GX_IN(ctx); glVertexPointer(a0, a1, a2, a3); GX_OUT("glVertexPointer"); }
static void d_glViewport(void *ctx, GLint a0, GLint a1, GLsizei a2, GLsizei a3) { GX_IN(ctx); glViewport(a0, a1, a2, a3); GX_OUT("glViewport"); }
static void d_glBlendFuncSeparateOES(void *ctx, GLenum a0, GLenum a1, GLenum a2, GLenum a3) { GX_IN(ctx); glBlendFuncSeparateOES(a0, a1, a2, a3); GX_OUT("glBlendFuncSeparateOES"); }
static void d_glBlendEquationOES(void *ctx, GLenum a0) { GX_IN(ctx); glBlendEquationOES(a0); GX_OUT("glBlendEquationOES"); }
static void d_glClientActiveTexture(void *ctx, GLenum a0) { GX_IN(ctx); glClientActiveTexture(a0); GX_OUT("glClientActiveTexture"); }
static void d_glActiveTexture(void *ctx, GLenum a0) { GX_IN(ctx); glActiveTexture(a0); GX_OUT("glActiveTexture"); }
static void d_glMultiTexCoord4f(void *ctx, GLenum a0, GLfloat a1, GLfloat a2, GLfloat a3, GLfloat a4) { GX_IN(ctx); glMultiTexCoord4f(a0, a1, a2, a3, a4); GX_OUT("glMultiTexCoord4f"); }
static void d_glCompressedTexImage2D(void *ctx, GLenum a0, GLint a1, GLenum a2, GLsizei a3, GLsizei a4, GLint a5, GLsizei a6, const GLvoid * a7) { GX_IN(ctx); glCompressedTexImage2D(a0, a1, a2, a3, a4, a5, a6, a7); GX_OUT("glCompressedTexImage2D"); }
static void d_glCompressedTexSubImage2D(void *ctx, GLenum a0, GLint a1, GLint a2, GLint a3, GLsizei a4, GLsizei a5, GLenum a6, GLsizei a7, const GLvoid * a8) { GX_IN(ctx); glCompressedTexSubImage2D(a0, a1, a2, a3, a4, a5, a6, a7, a8); GX_OUT("glCompressedTexSubImage2D"); }
static void d_glBlendEquationSeparateOES(void *ctx, GLenum a0, GLenum a1) { GX_IN(ctx); glBlendEquationSeparateOES(a0, a1); GX_OUT("glBlendEquationSeparateOES"); }
static void d_glSampleCoverage(void *ctx, GLclampf a0, GLboolean a1) { GX_IN(ctx); glSampleCoverage(a0, a1); GX_OUT("glSampleCoverage"); }
static void d_glPointParameterf(void *ctx, GLenum a0, GLfloat a1) { GX_IN(ctx); glPointParameterf(a0, a1); GX_OUT("glPointParameterf"); }
static void d_glPointParameterfv(void *ctx, GLenum a0, const GLfloat * a1) { GX_IN(ctx); glPointParameterfv(a0, a1); GX_OUT("glPointParameterfv"); }
static void d_glBindBuffer(void *ctx, GLenum a0, GLuint a1) { GX_IN(ctx); glBindBuffer(a0, a1); GX_OUT("glBindBuffer"); }
static void d_glDeleteBuffers(void *ctx, GLsizei a0, const GLuint * a1) { GX_IN(ctx); glDeleteBuffers(a0, a1); GX_OUT("glDeleteBuffers"); }
static void d_glGenBuffers(void *ctx, GLsizei a0, GLuint * a1) { GX_IN(ctx); glGenBuffers(a0, a1); GX_OUT("glGenBuffers"); }
static GLboolean d_glIsBuffer(void *ctx, GLuint a0) { GLboolean r; GX_IN(ctx); r = glIsBuffer(a0); GX_OUT("glIsBuffer"); return r; }
static void d_glBufferData(void *ctx, GLenum a0, GLsizeiptr a1, const GLvoid * a2, GLenum a3) { GX_IN(ctx); glBufferData(a0, a1, a2, a3); GX_OUT("glBufferData"); }
static void d_glBufferSubData(void *ctx, GLenum a0, GLintptr a1, GLsizeiptr a2, const GLvoid * a3) { GX_IN(ctx); glBufferSubData(a0, a1, a2, a3); GX_OUT("glBufferSubData"); }
static void* d_glMapBufferOES(void *ctx, GLenum a0, GLenum a1) { void* r; GX_IN(ctx); r = glMapBufferOES(a0, a1); GX_OUT("glMapBufferOES"); return r; }
static GLboolean d_glUnmapBufferOES(void *ctx, GLenum a0) { GLboolean r; GX_IN(ctx); r = glUnmapBufferOES(a0); GX_OUT("glUnmapBufferOES"); return r; }
static void d_glGetBufferParameteriv(void *ctx, GLenum a0, GLenum a1, GLint * a2) { GX_IN(ctx); glGetBufferParameteriv(a0, a1, a2); GX_OUT("glGetBufferParameteriv"); }
static void d_glGetBufferPointervOES(void *ctx, GLenum a0, GLenum a1, GLvoid** a2) { GX_IN(ctx); glGetBufferPointervOES(a0, a1, a2); GX_OUT("glGetBufferPointervOES"); }
static GLboolean d_glIsRenderbuffer(void *ctx, GLuint a0) { GLboolean r; GX_IN(ctx); r = glIsRenderbufferOES(a0); GX_OUT("glIsRenderbufferOES"); return r; }
static void d_glBindRenderbuffer(void *ctx, GLenum a0, GLuint a1) { GX_IN(ctx); glBindRenderbufferOES(a0, a1); GX_OUT("glBindRenderbufferOES"); }
static void d_glDeleteRenderbuffers(void *ctx, GLsizei a0, const GLuint* a1) { GX_IN(ctx); glDeleteRenderbuffersOES(a0, a1); GX_OUT("glDeleteRenderbuffersOES"); }
static void d_glGenRenderbuffers(void *ctx, GLsizei a0, GLuint* a1) { GX_IN(ctx); glGenRenderbuffersOES(a0, a1); GX_OUT("glGenRenderbuffersOES"); }
static void d_glRenderbufferStorage(void *ctx, GLenum a0, GLenum a1, GLsizei a2, GLsizei a3) { GX_IN(ctx); glRenderbufferStorageOES(a0, a1, a2, a3); GX_OUT("glRenderbufferStorageOES"); }
static void d_glGetRenderbufferParameteriv(void *ctx, GLenum a0, GLenum a1, GLint* a2) { GX_IN(ctx); glGetRenderbufferParameterivOES(a0, a1, a2); GX_OUT("glGetRenderbufferParameterivOES"); }
static GLboolean d_glIsFramebuffer(void *ctx, GLuint a0) { GLboolean r; GX_IN(ctx); r = glIsFramebufferOES(a0); GX_OUT("glIsFramebufferOES"); return r; }
static void d_glBindFramebuffer(void *ctx, GLenum a0, GLuint a1) { GX_IN(ctx); glBindFramebufferOES(a0, a1); GX_OUT("glBindFramebufferOES"); }
static void d_glDeleteFramebuffers(void *ctx, GLsizei a0, const GLuint* a1) { GX_IN(ctx); glDeleteFramebuffersOES(a0, a1); GX_OUT("glDeleteFramebuffersOES"); }
static void d_glGenFramebuffers(void *ctx, GLsizei a0, GLuint* a1) { GX_IN(ctx); glGenFramebuffersOES(a0, a1); GX_OUT("glGenFramebuffersOES"); }
static GLenum d_glCheckFramebufferStatus(void *ctx, GLenum a0) { GLenum r; GX_IN(ctx); r = glCheckFramebufferStatusOES(a0); GX_OUT("glCheckFramebufferStatusOES"); return r; }
static void d_glFramebufferTexture2D(void *ctx, GLenum a0, GLenum a1, GLenum a2, GLuint a3, GLint a4) { GX_IN(ctx); glFramebufferTexture2DOES(a0, a1, a2, a3, a4); GX_OUT("glFramebufferTexture2DOES"); }
static void d_glFramebufferRenderbuffer(void *ctx, GLenum a0, GLenum a1, GLenum a2, GLuint a3) { GX_IN(ctx); glFramebufferRenderbufferOES(a0, a1, a2, a3); GX_OUT("glFramebufferRenderbufferOES"); }
static void d_glGetFramebufferAttachmentParameteriv(void *ctx, GLenum a0, GLenum a1, GLenum a2, GLint* a3) { GX_IN(ctx); glGetFramebufferAttachmentParameterivOES(a0, a1, a2, a3); GX_OUT("glGetFramebufferAttachmentParameterivOES"); }
static void d_glGenerateMipmap(void *ctx, GLenum a0) { GX_IN(ctx); glGenerateMipmapOES(a0); GX_OUT("glGenerateMipmapOES"); }
static void d_glBindVertexArrayOES(void *ctx, GLuint a0) { GX_IN(ctx); glBindVertexArrayOES(a0); GX_OUT("glBindVertexArrayOES"); }
static void d_glDeleteVertexArraysOES(void *ctx, GLsizei a0, const GLuint * a1) { GX_IN(ctx); glDeleteVertexArraysOES(a0, a1); GX_OUT("glDeleteVertexArraysOES"); }
static void d_glGenVertexArraysOES(void *ctx, GLsizei a0, GLuint * a1) { GX_IN(ctx); glGenVertexArraysOES(a0, a1); GX_OUT("glGenVertexArraysOES"); }
static GLboolean d_glIsVertexArrayOES(void *ctx, GLuint a0) { GLboolean r; GX_IN(ctx); r = glIsVertexArrayOES(a0); GX_OUT("glIsVertexArrayOES"); return r; }
static void d_glAlphaFuncx(void *ctx, GLenum a0, GLclampx a1) { GX_IN(ctx); glAlphaFuncx(a0, a1); GX_OUT("glAlphaFuncx"); }
static void d_glClearColorx(void *ctx, GLclampx a0, GLclampx a1, GLclampx a2, GLclampx a3) { GX_IN(ctx); glClearColorx(a0, a1, a2, a3); GX_OUT("glClearColorx"); }
static void d_glClearDepthf(void *ctx, GLclampf a0) { GX_IN(ctx); glClearDepthf(a0); GX_OUT("glClearDepthf"); }
static void d_glClearDepthx(void *ctx, GLclampx a0) { GX_IN(ctx); glClearDepthx(a0); GX_OUT("glClearDepthx"); }
static void d_glClipPlanef(void *ctx, GLenum a0, const GLfloat * a1) { GX_IN(ctx); glClipPlanef(a0, a1); GX_OUT("glClipPlanef"); }
static void d_glClipPlanex(void *ctx, GLenum a0, const GLfixed * a1) { GX_IN(ctx); glClipPlanex(a0, a1); GX_OUT("glClipPlanex"); }
static void d_glColor4x(void *ctx, GLfixed a0, GLfixed a1, GLfixed a2, GLfixed a3) { GX_IN(ctx); glColor4x(a0, a1, a2, a3); GX_OUT("glColor4x"); }
static void d_glDepthRangef(void *ctx, GLclampf a0, GLclampf a1) { GX_IN(ctx); glDepthRangef(a0, a1); GX_OUT("glDepthRangef"); }
static void d_glDepthRangex(void *ctx, GLclampx a0, GLclampx a1) { GX_IN(ctx); glDepthRangex(a0, a1); GX_OUT("glDepthRangex"); }
static void d_glFogx(void *ctx, GLenum a0, GLfixed a1) { GX_IN(ctx); glFogx(a0, a1); GX_OUT("glFogx"); }
static void d_glFogxv(void *ctx, GLenum a0, const GLfixed * a1) { GX_IN(ctx); glFogxv(a0, a1); GX_OUT("glFogxv"); }
static void d_glFrustumf(void *ctx, GLfloat a0, GLfloat a1, GLfloat a2, GLfloat a3, GLfloat a4, GLfloat a5) { GX_IN(ctx); glFrustumf(a0, a1, a2, a3, a4, a5); GX_OUT("glFrustumf"); }
static void d_glFrustumx(void *ctx, GLfixed a0, GLfixed a1, GLfixed a2, GLfixed a3, GLfixed a4, GLfixed a5) { GX_IN(ctx); glFrustumx(a0, a1, a2, a3, a4, a5); GX_OUT("glFrustumx"); }
static void d_glGetClipPlanef(void *ctx, GLenum a0, GLfloat * a1) { GX_IN(ctx); glGetClipPlanef(a0, a1); GX_OUT("glGetClipPlanef"); }
static void d_glGetClipPlanex(void *ctx, GLenum a0, GLfixed * a1) { GX_IN(ctx); glGetClipPlanex(a0, a1); GX_OUT("glGetClipPlanex"); }
static void d_glGetFixedv(void *ctx, GLenum a0, GLfixed * a1) { GX_IN(ctx); glGetFixedv(a0, a1); GX_OUT("glGetFixedv"); }
static void d_glGetLightxv(void *ctx, GLenum a0, GLenum a1, GLfixed * a2) { GX_IN(ctx); glGetLightxv(a0, a1, a2); GX_OUT("glGetLightxv"); }
static void d_glGetMaterialxv(void *ctx, GLenum a0, GLenum a1, GLfixed * a2) { GX_IN(ctx); glGetMaterialxv(a0, a1, a2); GX_OUT("glGetMaterialxv"); }
static void d_glGetTexEnvxv(void *ctx, GLenum a0, GLenum a1, GLfixed * a2) { GX_IN(ctx); glGetTexEnvxv(a0, a1, a2); GX_OUT("glGetTexEnvxv"); }
static void d_glGetTexParameterxv(void *ctx, GLenum a0, GLenum a1, GLfixed * a2) { GX_IN(ctx); glGetTexParameterxv(a0, a1, a2); GX_OUT("glGetTexParameterxv"); }
static void d_glLightModelx(void *ctx, GLenum a0, GLfixed a1) { GX_IN(ctx); glLightModelx(a0, a1); GX_OUT("glLightModelx"); }
static void d_glLightModelxv(void *ctx, GLenum a0, const GLfixed * a1) { GX_IN(ctx); glLightModelxv(a0, a1); GX_OUT("glLightModelxv"); }
static void d_glLightx(void *ctx, GLenum a0, GLenum a1, GLfixed a2) { GX_IN(ctx); glLightx(a0, a1, a2); GX_OUT("glLightx"); }
static void d_glLightxv(void *ctx, GLenum a0, GLenum a1, const GLfixed * a2) { GX_IN(ctx); glLightxv(a0, a1, a2); GX_OUT("glLightxv"); }
static void d_glLineWidthx(void *ctx, GLfixed a0) { GX_IN(ctx); glLineWidthx(a0); GX_OUT("glLineWidthx"); }
static void d_glLoadMatrixx(void *ctx, const GLfixed * a0) { GX_IN(ctx); glLoadMatrixx(a0); GX_OUT("glLoadMatrixx"); }
static void d_glMaterialx(void *ctx, GLenum a0, GLenum a1, GLfixed a2) { GX_IN(ctx); glMaterialx(a0, a1, a2); GX_OUT("glMaterialx"); }
static void d_glMaterialxv(void *ctx, GLenum a0, GLenum a1, const GLfixed * a2) { GX_IN(ctx); glMaterialxv(a0, a1, a2); GX_OUT("glMaterialxv"); }
static void d_glMultMatrixx(void *ctx, const GLfixed * a0) { GX_IN(ctx); glMultMatrixx(a0); GX_OUT("glMultMatrixx"); }
static void d_glNormal3x(void *ctx, GLfixed a0, GLfixed a1, GLfixed a2) { GX_IN(ctx); glNormal3x(a0, a1, a2); GX_OUT("glNormal3x"); }
static void d_glOrthof(void *ctx, GLfloat a0, GLfloat a1, GLfloat a2, GLfloat a3, GLfloat a4, GLfloat a5) { GX_IN(ctx); glOrthof(a0, a1, a2, a3, a4, a5); GX_OUT("glOrthof"); }
static void d_glOrthox(void *ctx, GLfixed a0, GLfixed a1, GLfixed a2, GLfixed a3, GLfixed a4, GLfixed a5) { GX_IN(ctx); glOrthox(a0, a1, a2, a3, a4, a5); GX_OUT("glOrthox"); }
static void d_glPointSizex(void *ctx, GLfixed a0) { GX_IN(ctx); glPointSizex(a0); GX_OUT("glPointSizex"); }
static void d_glPolygonOffsetx(void *ctx, GLfixed a0, GLfixed a1) { GX_IN(ctx); glPolygonOffsetx(a0, a1); GX_OUT("glPolygonOffsetx"); }
static void d_glRotatex(void *ctx, GLfixed a0, GLfixed a1, GLfixed a2, GLfixed a3) { GX_IN(ctx); glRotatex(a0, a1, a2, a3); GX_OUT("glRotatex"); }
static void d_glScalex(void *ctx, GLfixed a0, GLfixed a1, GLfixed a2) { GX_IN(ctx); glScalex(a0, a1, a2); GX_OUT("glScalex"); }
static void d_glTexEnvx(void *ctx, GLenum a0, GLenum a1, GLfixed a2) { GX_IN(ctx); glTexEnvx(a0, a1, a2); GX_OUT("glTexEnvx"); }
static void d_glTexEnvxv(void *ctx, GLenum a0, GLenum a1, const GLfixed * a2) { GX_IN(ctx); glTexEnvxv(a0, a1, a2); GX_OUT("glTexEnvxv"); }
static void d_glTexParameterx(void *ctx, GLenum a0, GLenum a1, GLfixed a2) { GX_IN(ctx); glTexParameterx(a0, a1, a2); GX_OUT("glTexParameterx"); }
static void d_glTexParameterxv(void *ctx, GLenum a0, GLenum a1, const GLfixed * a2) { GX_IN(ctx); glTexParameterxv(a0, a1, a2); GX_OUT("glTexParameterxv"); }
static void d_glTranslatex(void *ctx, GLfixed a0, GLfixed a1, GLfixed a2) { GX_IN(ctx); glTranslatex(a0, a1, a2); GX_OUT("glTranslatex"); }
static void d_glMultiTexCoord4x(void *ctx, GLenum a0, GLfixed a1, GLfixed a2, GLfixed a3, GLfixed a4) { GX_IN(ctx); glMultiTexCoord4x(a0, a1, a2, a3, a4); GX_OUT("glMultiTexCoord4x"); }
static void d_glSampleCoveragex(void *ctx, GLclampx a0, GLboolean a1) { GX_IN(ctx); glSampleCoveragex(a0, a1); GX_OUT("glSampleCoveragex"); }
static void d_glPointParameterx(void *ctx, GLenum a0, GLfixed a1) { GX_IN(ctx); glPointParameterx(a0, a1); GX_OUT("glPointParameterx"); }
static void d_glPointParameterxv(void *ctx, GLenum a0, const GLfixed * a1) { GX_IN(ctx); glPointParameterxv(a0, a1); GX_OUT("glPointParameterxv"); }
static void d_glPointSizePointerOES(void *ctx, GLenum a0, GLsizei a1, const GLvoid * a2) { GX_IN(ctx); glPointSizePointerOES(a0, a1, a2); GX_OUT("glPointSizePointerOES"); }
static void d_glCurrentPaletteMatrixOES(void *ctx, GLuint a0) { GX_IN(ctx); glCurrentPaletteMatrixOES(a0); GX_OUT("glCurrentPaletteMatrixOES"); }
static void d_glLoadPaletteFromModelViewMatrixOES(void *ctx) { GX_IN(ctx); glLoadPaletteFromModelViewMatrixOES(); GX_OUT("glLoadPaletteFromModelViewMatrixOES"); }
static void d_glMatrixIndexPointerOES(void *ctx, GLint a0, GLenum a1, GLsizei a2, const GLvoid * a3) { GX_IN(ctx); glMatrixIndexPointerOES(a0, a1, a2, a3); GX_OUT("glMatrixIndexPointerOES"); }
static void d_glWeightPointerOES(void *ctx, GLint a0, GLenum a1, GLsizei a2, const GLvoid * a3) { GX_IN(ctx); glWeightPointerOES(a0, a1, a2, a3); GX_OUT("glWeightPointerOES"); }
static void d_glDrawTexsOES(void *ctx, GLshort a0, GLshort a1, GLshort a2, GLshort a3, GLshort a4) { GX_IN(ctx); glDrawTexsOES(a0, a1, a2, a3, a4); GX_OUT("glDrawTexsOES"); }
static void d_glDrawTexiOES(void *ctx, GLint a0, GLint a1, GLint a2, GLint a3, GLint a4) { GX_IN(ctx); glDrawTexiOES(a0, a1, a2, a3, a4); GX_OUT("glDrawTexiOES"); }
static void d_glDrawTexxOES(void *ctx, GLfixed a0, GLfixed a1, GLfixed a2, GLfixed a3, GLfixed a4) { GX_IN(ctx); glDrawTexxOES(a0, a1, a2, a3, a4); GX_OUT("glDrawTexxOES"); }
static void d_glDrawTexsvOES(void *ctx, const GLshort * a0) { GX_IN(ctx); glDrawTexsvOES(a0); GX_OUT("glDrawTexsvOES"); }
static void d_glDrawTexivOES(void *ctx, const GLint * a0) { GX_IN(ctx); glDrawTexivOES(a0); GX_OUT("glDrawTexivOES"); }
static void d_glDrawTexxvOES(void *ctx, const GLfixed * a0) { GX_IN(ctx); glDrawTexxvOES(a0); GX_OUT("glDrawTexxvOES"); }
static void d_glDrawTexfOES(void *ctx, GLfloat a0, GLfloat a1, GLfloat a2, GLfloat a3, GLfloat a4) { GX_IN(ctx); glDrawTexfOES(a0, a1, a2, a3, a4); GX_OUT("glDrawTexfOES"); }
static void d_glDrawTexfvOES(void *ctx, const GLfloat * a0) { GX_IN(ctx); glDrawTexfvOES(a0); GX_OUT("glDrawTexfvOES"); }

#define GX_DISPATCH \
	{ 1, d_glAlphaFunc }, \
	{ 5, d_glBindTexture }, \
	{ 7, d_glBlendFunc }, \
	{ 10, d_glClear }, \
	{ 12, d_glClearColor }, \
	{ 15, d_glClearStencil }, \
	{ 37, d_glColor4f }, \
	{ 43, d_glColor4ub }, \
	{ 49, d_glColorMask }, \
	{ 51, d_glColorPointer }, \
	{ 54, d_glCopyTexImage2D }, \
	{ 56, d_glCopyTexSubImage2D }, \
	{ 57, d_glCullFace }, \
	{ 59, d_glDeleteTextures }, \
	{ 60, d_glDepthFunc }, \
	{ 61, d_glDepthMask }, \
	{ 63, d_glDisable }, \
	{ 64, d_glDisableClientState }, \
	{ 65, d_glDrawArrays }, \
	{ 67, d_glDrawElements }, \
	{ 72, d_glEnable }, \
	{ 73, d_glEnableClientState }, \
	{ 89, d_glFinish }, \
	{ 90, d_glFlush }, \
	{ 91, d_glFogf }, \
	{ 92, d_glFogfv }, \
	{ 95, d_glFrontFace }, \
	{ 98, d_glGenTextures }, \
	{ 99, d_glGetBooleanv }, \
	{ 102, d_glGetError }, \
	{ 103, d_glGetFloatv }, \
	{ 104, d_glGetIntegerv }, \
	{ 105, d_glGetLightfv }, \
	{ 110, d_glGetMaterialfv }, \
	{ 115, d_glGetPointerv }, \
	{ 117, d_glGetString }, \
	{ 118, d_glGetTexEnvfv }, \
	{ 119, d_glGetTexEnviv }, \
	{ 126, d_glGetTexParameterfv }, \
	{ 127, d_glGetTexParameteriv }, \
	{ 128, d_glHint }, \
	{ 143, d_glIsEnabled }, \
	{ 145, d_glIsTexture }, \
	{ 146, d_glLightModelf }, \
	{ 147, d_glLightModelfv }, \
	{ 150, d_glLightf }, \
	{ 151, d_glLightfv }, \
	{ 155, d_glLineWidth }, \
	{ 157, d_glLoadIdentity }, \
	{ 159, d_glLoadMatrixf }, \
	{ 161, d_glLogicOp }, \
	{ 170, d_glMaterialf }, \
	{ 171, d_glMaterialfv }, \
	{ 174, d_glMatrixMode }, \
	{ 176, d_glMultMatrixf }, \
	{ 182, d_glNormal3f }, \
	{ 188, d_glNormalPointer }, \
	{ 195, d_glPixelStorei }, \
	{ 199, d_glPointSize }, \
	{ 201, d_glPolygonOffset }, \
	{ 205, d_glPopMatrix }, \
	{ 210, d_glPushMatrix }, \
	{ 237, d_glReadPixels }, \
	{ 248, d_glRotatef }, \
	{ 250, d_glScalef }, \
	{ 251, d_glScissor }, \
	{ 253, d_glShadeModel }, \
	{ 254, d_glStencilFunc }, \
	{ 255, d_glStencilMask }, \
	{ 256, d_glStencilOp }, \
	{ 289, d_glTexCoordPointer }, \
	{ 290, d_glTexEnvf }, \
	{ 291, d_glTexEnvfv }, \
	{ 292, d_glTexEnvi }, \
	{ 293, d_glTexEnviv }, \
	{ 301, d_glTexImage2D }, \
	{ 302, d_glTexParameterf }, \
	{ 303, d_glTexParameterfv }, \
	{ 304, d_glTexParameteri }, \
	{ 305, d_glTexParameteriv }, \
	{ 307, d_glTexSubImage2D }, \
	{ 309, d_glTranslatef }, \
	{ 334, d_glVertexPointer }, \
	{ 335, d_glViewport }, \
	{ 336, d_glBlendFuncSeparateOES }, \
	{ 338, d_glBlendEquationOES }, \
	{ 341, d_glClientActiveTexture }, \
	{ 342, d_glActiveTexture }, \
	{ 369, d_glMultiTexCoord4f }, \
	{ 380, d_glCompressedTexImage2D }, \
	{ 383, d_glCompressedTexSubImage2D }, \
	{ 458, d_glBlendEquationSeparateOES }, \
	{ 459, d_glSampleCoverage }, \
	{ 540, d_glPointParameterf }, \
	{ 541, d_glPointParameterfv }, \
	{ 642, d_glBindBuffer }, \
	{ 643, d_glDeleteBuffers }, \
	{ 644, d_glGenBuffers }, \
	{ 645, d_glIsBuffer }, \
	{ 646, d_glBufferData }, \
	{ 647, d_glBufferSubData }, \
	{ 649, d_glMapBufferOES }, \
	{ 650, d_glUnmapBufferOES }, \
	{ 651, d_glGetBufferParameteriv }, \
	{ 652, d_glGetBufferPointervOES }, \
	{ 665, d_glIsRenderbuffer }, \
	{ 666, d_glBindRenderbuffer }, \
	{ 667, d_glDeleteRenderbuffers }, \
	{ 668, d_glGenRenderbuffers }, \
	{ 669, d_glRenderbufferStorage }, \
	{ 670, d_glGetRenderbufferParameteriv }, \
	{ 671, d_glIsFramebuffer }, \
	{ 672, d_glBindFramebuffer }, \
	{ 673, d_glDeleteFramebuffers }, \
	{ 674, d_glGenFramebuffers }, \
	{ 675, d_glCheckFramebufferStatus }, \
	{ 677, d_glFramebufferTexture2D }, \
	{ 679, d_glFramebufferRenderbuffer }, \
	{ 680, d_glGetFramebufferAttachmentParameteriv }, \
	{ 681, d_glGenerateMipmap }, \
	{ 768, d_glBindVertexArrayOES }, \
	{ 769, d_glDeleteVertexArraysOES }, \
	{ 770, d_glGenVertexArraysOES }, \
	{ 771, d_glIsVertexArrayOES }, \
	{ 840, d_glAlphaFuncx }, \
	{ 841, d_glClearColorx }, \
	{ 842, d_glClearDepthf }, \
	{ 843, d_glClearDepthx }, \
	{ 844, d_glClipPlanef }, \
	{ 845, d_glClipPlanex }, \
	{ 846, d_glColor4x }, \
	{ 847, d_glDepthRangef }, \
	{ 848, d_glDepthRangex }, \
	{ 849, d_glFogx }, \
	{ 850, d_glFogxv }, \
	{ 851, d_glFrustumf }, \
	{ 852, d_glFrustumx }, \
	{ 853, d_glGetClipPlanef }, \
	{ 854, d_glGetClipPlanex }, \
	{ 855, d_glGetFixedv }, \
	{ 856, d_glGetLightxv }, \
	{ 857, d_glGetMaterialxv }, \
	{ 858, d_glGetTexEnvxv }, \
	{ 859, d_glGetTexParameterxv }, \
	{ 860, d_glLightModelx }, \
	{ 861, d_glLightModelxv }, \
	{ 862, d_glLightx }, \
	{ 863, d_glLightxv }, \
	{ 864, d_glLineWidthx }, \
	{ 865, d_glLoadMatrixx }, \
	{ 866, d_glMaterialx }, \
	{ 867, d_glMaterialxv }, \
	{ 868, d_glMultMatrixx }, \
	{ 869, d_glNormal3x }, \
	{ 870, d_glOrthof }, \
	{ 871, d_glOrthox }, \
	{ 872, d_glPointSizex }, \
	{ 873, d_glPolygonOffsetx }, \
	{ 874, d_glRotatex }, \
	{ 875, d_glScalex }, \
	{ 876, d_glTexEnvx }, \
	{ 877, d_glTexEnvxv }, \
	{ 878, d_glTexParameterx }, \
	{ 879, d_glTexParameterxv }, \
	{ 880, d_glTranslatex }, \
	{ 881, d_glMultiTexCoord4x }, \
	{ 882, d_glSampleCoveragex }, \
	{ 883, d_glPointParameterx }, \
	{ 884, d_glPointParameterxv }, \
	{ 885, d_glPointSizePointerOES }, \
	{ 886, d_glCurrentPaletteMatrixOES }, \
	{ 887, d_glLoadPaletteFromModelViewMatrixOES }, \
	{ 888, d_glMatrixIndexPointerOES }, \
	{ 889, d_glWeightPointerOES }, \
	{ 890, d_glDrawTexsOES }, \
	{ 891, d_glDrawTexiOES }, \
	{ 892, d_glDrawTexxOES }, \
	{ 893, d_glDrawTexsvOES }, \
	{ 894, d_glDrawTexivOES }, \
	{ 895, d_glDrawTexxvOES }, \
	{ 896, d_glDrawTexfOES }, \
	{ 897, d_glDrawTexfvOES }, \

