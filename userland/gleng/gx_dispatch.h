/*
 * iOS 6.1.3's GL dispatch table for an OpenGL ES 2.0 context: slot number -> function of IMG's driver (D-043).
 * Generated. The slots come from two places in the shared cache that agree on all of them: GLEngine's gliInitDispatchTable and the gl*
 * functions of OpenGLES.framework. Every entry gets the GLI context first, which the driver does not know: it has its
 * current context in thread local storage: GX_IN makes that context current, GX_OUT looks for errors (gx_eagl.c).
 * Slots that the driver has no function for are not listed.
 */
static void d_glBindTexture(void *ctx, GLenum a0, GLuint a1) { GX_IN(ctx); glBindTexture(a0, a1); GX_OUT("glBindTexture"); }
static void d_glBlendFunc(void *ctx, GLenum a0, GLenum a1) { GX_IN(ctx); glBlendFunc(a0, a1); GX_OUT("glBlendFunc"); }
static void d_glClear(void *ctx, GLbitfield a0) { GX_IN(ctx); glClear(a0); GX_OUT("glClear"); }
static void d_glClearColor(void *ctx, GLclampf a0, GLclampf a1, GLclampf a2, GLclampf a3) { GX_IN(ctx); glClearColor(a0, a1, a2, a3); GX_OUT("glClearColor"); }
static void d_glClearStencil(void *ctx, GLint a0) { GX_IN(ctx); glClearStencil(a0); GX_OUT("glClearStencil"); }
static void d_glColorMask(void *ctx, GLboolean a0, GLboolean a1, GLboolean a2, GLboolean a3) { GX_IN(ctx); glColorMask(a0, a1, a2, a3); GX_OUT("glColorMask"); }
static void d_glCopyTexImage2D(void *ctx, GLenum a0, GLint a1, GLenum a2, GLint a3, GLint a4, GLsizei a5, GLsizei a6, GLint a7) { GX_IN(ctx); glCopyTexImage2D(a0, a1, a2, a3, a4, a5, a6, a7); GX_OUT("glCopyTexImage2D"); }
static void d_glCopyTexSubImage2D(void *ctx, GLenum a0, GLint a1, GLint a2, GLint a3, GLint a4, GLint a5, GLsizei a6, GLsizei a7) { GX_IN(ctx); glCopyTexSubImage2D(a0, a1, a2, a3, a4, a5, a6, a7); GX_OUT("glCopyTexSubImage2D"); }
static void d_glCullFace(void *ctx, GLenum a0) { GX_IN(ctx); glCullFace(a0); GX_OUT("glCullFace"); }
static void d_glDeleteTextures(void *ctx, GLsizei a0, const GLuint* a1) { GX_IN(ctx); glDeleteTextures(a0, a1); GX_OUT("glDeleteTextures"); }
static void d_glDepthFunc(void *ctx, GLenum a0) { GX_IN(ctx); glDepthFunc(a0); GX_OUT("glDepthFunc"); }
static void d_glDepthMask(void *ctx, GLboolean a0) { GX_IN(ctx); glDepthMask(a0); GX_OUT("glDepthMask"); }
static void d_glDisable(void *ctx, GLenum a0) { GX_IN(ctx); glDisable(a0); GX_OUT("glDisable"); }
static void d_glDrawArrays(void *ctx, GLenum a0, GLint a1, GLsizei a2) { GX_IN(ctx); glDrawArrays(a0, a1, a2); GX_OUT("glDrawArrays"); }
static void d_glDrawElements(void *ctx, GLenum a0, GLsizei a1, GLenum a2, const GLvoid* a3) { GX_IN(ctx); glDrawElements(a0, a1, a2, a3); GX_OUT("glDrawElements"); }
static void d_glEnable(void *ctx, GLenum a0) { GX_IN(ctx); glEnable(a0); GX_OUT("glEnable"); }
static void d_glFinish(void *ctx) { GX_IN(ctx); glFinish(); GX_OUT("glFinish"); }
static void d_glFlush(void *ctx) { GX_IN(ctx); glFlush(); GX_OUT("glFlush"); }
static void d_glFrontFace(void *ctx, GLenum a0) { GX_IN(ctx); glFrontFace(a0); GX_OUT("glFrontFace"); }
static void d_glGenTextures(void *ctx, GLsizei a0, GLuint* a1) { GX_IN(ctx); glGenTextures(a0, a1); GX_OUT("glGenTextures"); }
static void d_glGetBooleanv(void *ctx, GLenum a0, GLboolean * a1) { GX_IN(ctx); glGetBooleanv(a0, a1); GX_OUT("glGetBooleanv"); }
static GLenum d_glGetError(void *ctx) { GLenum r; GX_IN(ctx); r = glGetError(); GX_OUT("glGetError"); return r; }
static void d_glGetFloatv(void *ctx, GLenum a0, GLfloat * a1) { GX_IN(ctx); glGetFloatv(a0, a1); GX_OUT("glGetFloatv"); }
static void d_glGetIntegerv(void *ctx, GLenum a0, GLint * a1) { GX_IN(ctx); glGetIntegerv(a0, a1); GX_OUT("glGetIntegerv"); }
static const GLubyte * d_glGetString(void *ctx, GLenum a0) { const GLubyte * r; GX_IN(ctx); r = glGetString(a0); GX_OUT("glGetString"); return r; }
static void d_glGetTexParameterfv(void *ctx, GLenum a0, GLenum a1, GLfloat * a2) { GX_IN(ctx); glGetTexParameterfv(a0, a1, a2); GX_OUT("glGetTexParameterfv"); }
static void d_glGetTexParameteriv(void *ctx, GLenum a0, GLenum a1, GLint* a2) { GX_IN(ctx); glGetTexParameteriv(a0, a1, a2); GX_OUT("glGetTexParameteriv"); }
static void d_glHint(void *ctx, GLenum a0, GLenum a1) { GX_IN(ctx); glHint(a0, a1); GX_OUT("glHint"); }
static GLboolean d_glIsEnabled(void *ctx, GLenum a0) { GLboolean r; GX_IN(ctx); r = glIsEnabled(a0); GX_OUT("glIsEnabled"); return r; }
static GLboolean d_glIsTexture(void *ctx, GLuint a0) { GLboolean r; GX_IN(ctx); r = glIsTexture(a0); GX_OUT("glIsTexture"); return r; }
static void d_glLineWidth(void *ctx, GLfloat a0) { GX_IN(ctx); glLineWidth(a0); GX_OUT("glLineWidth"); }
static void d_glPixelStorei(void *ctx, GLenum a0, GLint a1) { GX_IN(ctx); glPixelStorei(a0, a1); GX_OUT("glPixelStorei"); }
static void d_glPolygonOffset(void *ctx, GLfloat a0, GLfloat a1) { GX_IN(ctx); glPolygonOffset(a0, a1); GX_OUT("glPolygonOffset"); }
static void d_glReadPixels(void *ctx, GLint a0, GLint a1, GLsizei a2, GLsizei a3, GLenum a4, GLenum a5, GLvoid* a6) { GX_IN(ctx); glReadPixels(a0, a1, a2, a3, a4, a5, a6); GX_OUT("glReadPixels"); }
static void d_glScissor(void *ctx, GLint a0, GLint a1, GLsizei a2, GLsizei a3) { GX_IN(ctx); glScissor(a0, a1, a2, a3); GX_OUT("glScissor"); }
static void d_glStencilFunc(void *ctx, GLenum a0, GLint a1, GLuint a2) { GX_IN(ctx); glStencilFunc(a0, a1, a2); GX_OUT("glStencilFunc"); }
static void d_glStencilMask(void *ctx, GLuint a0) { GX_IN(ctx); glStencilMask(a0); GX_OUT("glStencilMask"); }
static void d_glStencilOp(void *ctx, GLenum a0, GLenum a1, GLenum a2) { GX_IN(ctx); glStencilOp(a0, a1, a2); GX_OUT("glStencilOp"); }
static void d_glTexImage2D(void *ctx, GLenum a0, GLint a1, GLint a2, GLsizei a3, GLsizei a4, GLint a5, GLenum a6, GLenum a7, const GLvoid* a8) { GX_IN(ctx); glTexImage2D(a0, a1, a2, a3, a4, a5, a6, a7, a8); GX_OUT("glTexImage2D"); }
static void d_glTexParameterf(void *ctx, GLenum a0, GLenum a1, GLfloat a2) { GX_IN(ctx); glTexParameterf(a0, a1, a2); GX_OUT("glTexParameterf"); }
static void d_glTexParameterfv(void *ctx, GLenum a0, GLenum a1, const GLfloat * a2) { GX_IN(ctx); glTexParameterfv(a0, a1, a2); GX_OUT("glTexParameterfv"); }
static void d_glTexParameteri(void *ctx, GLenum a0, GLenum a1, GLint a2) { GX_IN(ctx); glTexParameteri(a0, a1, a2); GX_OUT("glTexParameteri"); }
static void d_glTexParameteriv(void *ctx, GLenum a0, GLenum a1, const GLint* a2) { GX_IN(ctx); glTexParameteriv(a0, a1, a2); GX_OUT("glTexParameteriv"); }
static void d_glTexSubImage2D(void *ctx, GLenum a0, GLint a1, GLint a2, GLint a3, GLsizei a4, GLsizei a5, GLenum a6, GLenum a7, const GLvoid* a8) { GX_IN(ctx); glTexSubImage2D(a0, a1, a2, a3, a4, a5, a6, a7, a8); GX_OUT("glTexSubImage2D"); }
static void d_glViewport(void *ctx, GLint a0, GLint a1, GLsizei a2, GLsizei a3) { GX_IN(ctx); glViewport(a0, a1, a2, a3); GX_OUT("glViewport"); }
static void d_glBlendFuncSeparate(void *ctx, GLenum a0, GLenum a1, GLenum a2, GLenum a3) { GX_IN(ctx); glBlendFuncSeparate(a0, a1, a2, a3); GX_OUT("glBlendFuncSeparate"); }
static void d_glBlendColor(void *ctx, GLclampf a0, GLclampf a1, GLclampf a2, GLclampf a3) { GX_IN(ctx); glBlendColor(a0, a1, a2, a3); GX_OUT("glBlendColor"); }
static void d_glBlendEquation(void *ctx, GLenum a0) { GX_IN(ctx); glBlendEquation(a0); GX_OUT("glBlendEquation"); }
static void d_glActiveTexture(void *ctx, GLenum a0) { GX_IN(ctx); glActiveTexture(a0); GX_OUT("glActiveTexture"); }
static void d_glCompressedTexImage2D(void *ctx, GLenum a0, GLint a1, GLenum a2, GLsizei a3, GLsizei a4, GLint a5, GLsizei a6, const GLvoid* a7) { GX_IN(ctx); glCompressedTexImage2D(a0, a1, a2, a3, a4, a5, a6, a7); GX_OUT("glCompressedTexImage2D"); }
static void d_glCompressedTexSubImage2D(void *ctx, GLenum a0, GLint a1, GLint a2, GLint a3, GLsizei a4, GLsizei a5, GLenum a6, GLsizei a7, const GLvoid* a8) { GX_IN(ctx); glCompressedTexSubImage2D(a0, a1, a2, a3, a4, a5, a6, a7, a8); GX_OUT("glCompressedTexSubImage2D"); }
static void d_glBlendEquationSeparate(void *ctx, GLenum a0, GLenum a1) { GX_IN(ctx); glBlendEquationSeparate(a0, a1); GX_OUT("glBlendEquationSeparate"); }
static void d_glSampleCoverage(void *ctx, GLclampf a0, GLboolean a1) { GX_IN(ctx); glSampleCoverage(a0, a1); GX_OUT("glSampleCoverage"); }
static void d_glVertexAttrib1f(void *ctx, GLuint a0, GLfloat a1) { GX_IN(ctx); glVertexAttrib1f(a0, a1); GX_OUT("glVertexAttrib1f"); }
static void d_glVertexAttrib2f(void *ctx, GLuint a0, GLfloat a1, GLfloat a2) { GX_IN(ctx); glVertexAttrib2f(a0, a1, a2); GX_OUT("glVertexAttrib2f"); }
static void d_glVertexAttrib3f(void *ctx, GLuint a0, GLfloat a1, GLfloat a2, GLfloat a3) { GX_IN(ctx); glVertexAttrib3f(a0, a1, a2, a3); GX_OUT("glVertexAttrib3f"); }
static void d_glVertexAttrib4f(void *ctx, GLuint a0, GLfloat a1, GLfloat a2, GLfloat a3, GLfloat a4) { GX_IN(ctx); glVertexAttrib4f(a0, a1, a2, a3, a4); GX_OUT("glVertexAttrib4f"); }
static void d_glVertexAttrib1fv(void *ctx, GLuint a0, const GLfloat * a1) { GX_IN(ctx); glVertexAttrib1fv(a0, a1); GX_OUT("glVertexAttrib1fv"); }
static void d_glVertexAttrib2fv(void *ctx, GLuint a0, const GLfloat * a1) { GX_IN(ctx); glVertexAttrib2fv(a0, a1); GX_OUT("glVertexAttrib2fv"); }
static void d_glVertexAttrib3fv(void *ctx, GLuint a0, const GLfloat * a1) { GX_IN(ctx); glVertexAttrib3fv(a0, a1); GX_OUT("glVertexAttrib3fv"); }
static void d_glVertexAttrib4fv(void *ctx, GLuint a0, const GLfloat * a1) { GX_IN(ctx); glVertexAttrib4fv(a0, a1); GX_OUT("glVertexAttrib4fv"); }
static void d_glVertexAttribPointer(void *ctx, GLuint a0, GLint a1, GLenum a2, GLboolean a3, GLsizei a4, const GLvoid* a5) { GX_IN(ctx); glVertexAttribPointer(a0, a1, a2, a3, a4, a5); GX_OUT("glVertexAttribPointer"); }
static void d_glEnableVertexAttribArray(void *ctx, GLuint a0) { GX_IN(ctx); glEnableVertexAttribArray(a0); GX_OUT("glEnableVertexAttribArray"); }
static void d_glDisableVertexAttribArray(void *ctx, GLuint a0) { GX_IN(ctx); glDisableVertexAttribArray(a0); GX_OUT("glDisableVertexAttribArray"); }
static void d_glGetVertexAttribfv(void *ctx, GLuint a0, GLenum a1, GLfloat * a2) { GX_IN(ctx); glGetVertexAttribfv(a0, a1, a2); GX_OUT("glGetVertexAttribfv"); }
static void d_glGetVertexAttribiv(void *ctx, GLuint a0, GLenum a1, GLint * a2) { GX_IN(ctx); glGetVertexAttribiv(a0, a1, a2); GX_OUT("glGetVertexAttribiv"); }
static void d_glGetVertexAttribPointerv(void *ctx, GLuint a0, GLenum a1, GLvoid** a2) { GX_IN(ctx); glGetVertexAttribPointerv(a0, a1, a2); GX_OUT("glGetVertexAttribPointerv"); }
static void d_glStencilOpSeparate(void *ctx, GLenum a0, GLenum a1, GLenum a2, GLenum a3) { GX_IN(ctx); glStencilOpSeparate(a0, a1, a2, a3); GX_OUT("glStencilOpSeparate"); }
static void d_glDeleteShader(void *ctx, GLuint a0) { GX_IN(ctx); glDeleteShader(a0); GX_OUT("glDeleteShader"); }
static void d_glDetachShader(void *ctx, GLuint a0, GLuint a1) { GX_IN(ctx); glDetachShader(a0, a1); GX_OUT("glDetachShader"); }
static GLuint d_glCreateShader(void *ctx, GLenum a0) { GLuint r; GX_IN(ctx); r = glCreateShader(a0); GX_OUT("glCreateShader"); return r; }
static void d_glShaderSource(void *ctx, GLuint a0, GLsizei a1, const GLchar** a2, const GLint* a3) { GX_IN(ctx); glShaderSource(a0, a1, a2, a3); GX_OUT("glShaderSource"); }
static void d_glCompileShader(void *ctx, GLuint a0) { GX_IN(ctx); glCompileShader(a0); GX_OUT("glCompileShader"); }
static GLuint d_glCreateProgram(void *ctx) { GLuint r; GX_IN(ctx); r = glCreateProgram(); GX_OUT("glCreateProgram"); return r; }
static void d_glAttachShader(void *ctx, GLuint a0, GLuint a1) { GX_IN(ctx); glAttachShader(a0, a1); GX_OUT("glAttachShader"); }
static void d_glLinkProgram(void *ctx, GLuint a0) { GX_IN(ctx); glLinkProgram(a0); GX_OUT("glLinkProgram"); }
static void d_glUseProgram(void *ctx, GLuint a0) { GX_IN(ctx); glUseProgram(a0); GX_OUT("glUseProgram"); }
static void d_glValidateProgram(void *ctx, GLuint a0) { GX_IN(ctx); glValidateProgram(a0); GX_OUT("glValidateProgram"); }
static void d_glUniform1f(void *ctx, GLint a0, GLfloat a1) { GX_IN(ctx); glUniform1f(a0, a1); GX_OUT("glUniform1f"); }
static void d_glUniform2f(void *ctx, GLint a0, GLfloat a1, GLfloat a2) { GX_IN(ctx); glUniform2f(a0, a1, a2); GX_OUT("glUniform2f"); }
static void d_glUniform3f(void *ctx, GLint a0, GLfloat a1, GLfloat a2, GLfloat a3) { GX_IN(ctx); glUniform3f(a0, a1, a2, a3); GX_OUT("glUniform3f"); }
static void d_glUniform4f(void *ctx, GLint a0, GLfloat a1, GLfloat a2, GLfloat a3, GLfloat a4) { GX_IN(ctx); glUniform4f(a0, a1, a2, a3, a4); GX_OUT("glUniform4f"); }
static void d_glUniform1i(void *ctx, GLint a0, GLint a1) { GX_IN(ctx); glUniform1i(a0, a1); GX_OUT("glUniform1i"); }
static void d_glUniform2i(void *ctx, GLint a0, GLint a1, GLint a2) { GX_IN(ctx); glUniform2i(a0, a1, a2); GX_OUT("glUniform2i"); }
static void d_glUniform3i(void *ctx, GLint a0, GLint a1, GLint a2, GLint a3) { GX_IN(ctx); glUniform3i(a0, a1, a2, a3); GX_OUT("glUniform3i"); }
static void d_glUniform4i(void *ctx, GLint a0, GLint a1, GLint a2, GLint a3, GLint a4) { GX_IN(ctx); glUniform4i(a0, a1, a2, a3, a4); GX_OUT("glUniform4i"); }
static void d_glUniform1fv(void *ctx, GLint a0, GLsizei a1, const GLfloat * a2) { GX_IN(ctx); glUniform1fv(a0, a1, a2); GX_OUT("glUniform1fv"); }
static void d_glUniform2fv(void *ctx, GLint a0, GLsizei a1, const GLfloat * a2) { GX_IN(ctx); glUniform2fv(a0, a1, a2); GX_OUT("glUniform2fv"); }
static void d_glUniform3fv(void *ctx, GLint a0, GLsizei a1, const GLfloat * a2) { GX_IN(ctx); glUniform3fv(a0, a1, a2); GX_OUT("glUniform3fv"); }
static void d_glUniform4fv(void *ctx, GLint a0, GLsizei a1, const GLfloat * a2) { GX_IN(ctx); glUniform4fv(a0, a1, a2); GX_OUT("glUniform4fv"); }
static void d_glUniform1iv(void *ctx, GLint a0, GLsizei a1, const GLint* a2) { GX_IN(ctx); glUniform1iv(a0, a1, a2); GX_OUT("glUniform1iv"); }
static void d_glUniform2iv(void *ctx, GLint a0, GLsizei a1, const GLint* a2) { GX_IN(ctx); glUniform2iv(a0, a1, a2); GX_OUT("glUniform2iv"); }
static void d_glUniform3iv(void *ctx, GLint a0, GLsizei a1, const GLint* a2) { GX_IN(ctx); glUniform3iv(a0, a1, a2); GX_OUT("glUniform3iv"); }
static void d_glUniform4iv(void *ctx, GLint a0, GLsizei a1, const GLint* a2) { GX_IN(ctx); glUniform4iv(a0, a1, a2); GX_OUT("glUniform4iv"); }
static void d_glUniformMatrix2fv(void *ctx, GLint a0, GLsizei a1, GLboolean a2, const GLfloat * a3) { GX_IN(ctx); glUniformMatrix2fv(a0, a1, a2, a3); GX_OUT("glUniformMatrix2fv"); }
static void d_glUniformMatrix3fv(void *ctx, GLint a0, GLsizei a1, GLboolean a2, const GLfloat * a3) { GX_IN(ctx); glUniformMatrix3fv(a0, a1, a2, a3); GX_OUT("glUniformMatrix3fv"); }
static void d_glUniformMatrix4fv(void *ctx, GLint a0, GLsizei a1, GLboolean a2, const GLfloat * a3) { GX_IN(ctx); glUniformMatrix4fv(a0, a1, a2, a3); GX_OUT("glUniformMatrix4fv"); }
static int d_glGetUniformLocation(void *ctx, GLuint a0, const GLchar* a1) { int r; GX_IN(ctx); r = glGetUniformLocation(a0, a1); GX_OUT("glGetUniformLocation"); return r; }
static void d_glGetActiveUniform(void *ctx, GLuint a0, GLuint a1, GLsizei a2, GLsizei* a3, GLint* a4, GLenum* a5, GLchar* a6) { GX_IN(ctx); glGetActiveUniform(a0, a1, a2, a3, a4, a5, a6); GX_OUT("glGetActiveUniform"); }
static void d_glGetUniformfv(void *ctx, GLuint a0, GLint a1, GLfloat * a2) { GX_IN(ctx); glGetUniformfv(a0, a1, a2); GX_OUT("glGetUniformfv"); }
static void d_glGetUniformiv(void *ctx, GLuint a0, GLint a1, GLint * a2) { GX_IN(ctx); glGetUniformiv(a0, a1, a2); GX_OUT("glGetUniformiv"); }
static void d_glGetShaderSource(void *ctx, GLuint a0, GLsizei a1, GLsizei* a2, GLchar* a3) { GX_IN(ctx); glGetShaderSource(a0, a1, a2, a3); GX_OUT("glGetShaderSource"); }
static void d_glBindAttribLocation(void *ctx, GLuint a0, GLuint a1, const GLchar* a2) { GX_IN(ctx); glBindAttribLocation(a0, a1, a2); GX_OUT("glBindAttribLocation"); }
static void d_glGetActiveAttrib(void *ctx, GLuint a0, GLuint a1, GLsizei a2, GLsizei* a3, GLint* a4, GLenum* a5, GLchar* a6) { GX_IN(ctx); glGetActiveAttrib(a0, a1, a2, a3, a4, a5, a6); GX_OUT("glGetActiveAttrib"); }
static int d_glGetAttribLocation(void *ctx, GLuint a0, const GLchar* a1) { int r; GX_IN(ctx); r = glGetAttribLocation(a0, a1); GX_OUT("glGetAttribLocation"); return r; }
static void d_glBindBuffer(void *ctx, GLenum a0, GLuint a1) { GX_IN(ctx); glBindBuffer(a0, a1); GX_OUT("glBindBuffer"); }
static void d_glDeleteBuffers(void *ctx, GLsizei a0, const GLuint * a1) { GX_IN(ctx); glDeleteBuffers(a0, a1); GX_OUT("glDeleteBuffers"); }
static void d_glGenBuffers(void *ctx, GLsizei a0, GLuint* a1) { GX_IN(ctx); glGenBuffers(a0, a1); GX_OUT("glGenBuffers"); }
static GLboolean d_glIsBuffer(void *ctx, GLuint a0) { GLboolean r; GX_IN(ctx); r = glIsBuffer(a0); GX_OUT("glIsBuffer"); return r; }
static void d_glBufferData(void *ctx, GLenum a0, GLsizeiptr a1, const GLvoid* a2, GLenum a3) { GX_IN(ctx); glBufferData(a0, a1, a2, a3); GX_OUT("glBufferData"); }
static void d_glBufferSubData(void *ctx, GLenum a0, GLintptr a1, GLsizeiptr a2, const GLvoid* a3) { GX_IN(ctx); glBufferSubData(a0, a1, a2, a3); GX_OUT("glBufferSubData"); }
static void* d_glMapBufferOES(void *ctx, GLenum a0, GLenum a1) { void* r; GX_IN(ctx); r = glMapBufferOES(a0, a1); GX_OUT("glMapBufferOES"); return r; }
static GLboolean d_glUnmapBufferOES(void *ctx, GLenum a0) { GLboolean r; GX_IN(ctx); r = glUnmapBufferOES(a0); GX_OUT("glUnmapBufferOES"); return r; }
static void d_glGetBufferParameteriv(void *ctx, GLenum a0, GLenum a1, GLint * a2) { GX_IN(ctx); glGetBufferParameteriv(a0, a1, a2); GX_OUT("glGetBufferParameteriv"); }
static GLboolean d_glIsShader(void *ctx, GLuint a0) { GLboolean r; GX_IN(ctx); r = glIsShader(a0); GX_OUT("glIsShader"); return r; }
static GLboolean d_glIsProgram(void *ctx, GLuint a0) { GLboolean r; GX_IN(ctx); r = glIsProgram(a0); GX_OUT("glIsProgram"); return r; }
static void d_glGetShaderiv(void *ctx, GLuint a0, GLenum a1, GLint* a2) { GX_IN(ctx); glGetShaderiv(a0, a1, a2); GX_OUT("glGetShaderiv"); }
static void d_glGetProgramiv(void *ctx, GLuint a0, GLenum a1, GLint * a2) { GX_IN(ctx); glGetProgramiv(a0, a1, a2); GX_OUT("glGetProgramiv"); }
static void d_glGetShaderInfoLog(void *ctx, GLuint a0, GLsizei a1, GLsizei* a2, GLchar* a3) { GX_IN(ctx); glGetShaderInfoLog(a0, a1, a2, a3); GX_OUT("glGetShaderInfoLog"); }
static void d_glGetProgramInfoLog(void *ctx, GLuint a0, GLsizei a1, GLsizei* a2, GLchar* a3) { GX_IN(ctx); glGetProgramInfoLog(a0, a1, a2, a3); GX_OUT("glGetProgramInfoLog"); }
static void d_glStencilFuncSeparate(void *ctx, GLenum a0, GLenum a1, GLint a2, GLuint a3) { GX_IN(ctx); glStencilFuncSeparate(a0, a1, a2, a3); GX_OUT("glStencilFuncSeparate"); }
static void d_glStencilMaskSeparate(void *ctx, GLenum a0, GLuint a1) { GX_IN(ctx); glStencilMaskSeparate(a0, a1); GX_OUT("glStencilMaskSeparate"); }
static GLboolean d_glIsRenderbuffer(void *ctx, GLuint a0) { GLboolean r; GX_IN(ctx); r = glIsRenderbuffer(a0); GX_OUT("glIsRenderbuffer"); return r; }
static void d_glBindRenderbuffer(void *ctx, GLenum a0, GLuint a1) { GX_IN(ctx); glBindRenderbuffer(a0, a1); GX_OUT("glBindRenderbuffer"); }
static void d_glDeleteRenderbuffers(void *ctx, GLsizei a0, const GLuint* a1) { GX_IN(ctx); glDeleteRenderbuffers(a0, a1); GX_OUT("glDeleteRenderbuffers"); }
static void d_glGenRenderbuffers(void *ctx, GLsizei a0, GLuint* a1) { GX_IN(ctx); glGenRenderbuffers(a0, a1); GX_OUT("glGenRenderbuffers"); }
static void d_glRenderbufferStorage(void *ctx, GLenum a0, GLenum a1, GLsizei a2, GLsizei a3) { GX_IN(ctx); glRenderbufferStorage(a0, a1, a2, a3); GX_OUT("glRenderbufferStorage"); }
static void d_glGetRenderbufferParameteriv(void *ctx, GLenum a0, GLenum a1, GLint* a2) { GX_IN(ctx); glGetRenderbufferParameteriv(a0, a1, a2); GX_OUT("glGetRenderbufferParameteriv"); }
static GLboolean d_glIsFramebuffer(void *ctx, GLuint a0) { GLboolean r; GX_IN(ctx); r = glIsFramebuffer(a0); GX_OUT("glIsFramebuffer"); return r; }
static void d_glBindFramebuffer(void *ctx, GLenum a0, GLuint a1) { GX_IN(ctx); glBindFramebuffer(a0, a1); GX_OUT("glBindFramebuffer"); }
static void d_glDeleteFramebuffers(void *ctx, GLsizei a0, const GLuint* a1) { GX_IN(ctx); glDeleteFramebuffers(a0, a1); GX_OUT("glDeleteFramebuffers"); }
static void d_glGenFramebuffers(void *ctx, GLsizei a0, GLuint* a1) { GX_IN(ctx); glGenFramebuffers(a0, a1); GX_OUT("glGenFramebuffers"); }
static GLenum d_glCheckFramebufferStatus(void *ctx, GLenum a0) { GLenum r; GX_IN(ctx); r = glCheckFramebufferStatus(a0); GX_OUT("glCheckFramebufferStatus"); return r; }
static void d_glFramebufferTexture2D(void *ctx, GLenum a0, GLenum a1, GLenum a2, GLuint a3, GLint a4) { GX_IN(ctx); glFramebufferTexture2D(a0, a1, a2, a3, a4); GX_OUT("glFramebufferTexture2D"); }
static void d_glFramebufferRenderbuffer(void *ctx, GLenum a0, GLenum a1, GLenum a2, GLuint a3) { GX_IN(ctx); glFramebufferRenderbuffer(a0, a1, a2, a3); GX_OUT("glFramebufferRenderbuffer"); }
static void d_glGetFramebufferAttachmentParameteriv(void *ctx, GLenum a0, GLenum a1, GLenum a2, GLint* a3) { GX_IN(ctx); glGetFramebufferAttachmentParameteriv(a0, a1, a2, a3); GX_OUT("glGetFramebufferAttachmentParameteriv"); }
static void d_glGenerateMipmap(void *ctx, GLenum a0) { GX_IN(ctx); glGenerateMipmap(a0); GX_OUT("glGenerateMipmap"); }
static void d_glRenderbufferStorageMultisampleIMG(void *ctx, GLenum a0, GLsizei a1, GLenum a2, GLsizei a3, GLsizei a4) { GX_IN(ctx); glRenderbufferStorageMultisampleIMG(a0, a1, a2, a3, a4); GX_OUT("glRenderbufferStorageMultisampleIMG"); }
static void d_glGetAttachedShaders(void *ctx, GLuint a0, GLsizei a1, GLsizei * a2, GLuint * a3) { GX_IN(ctx); glGetAttachedShaders(a0, a1, a2, a3); GX_OUT("glGetAttachedShaders"); }
static void d_glBindVertexArrayOES(void *ctx, GLuint a0) { GX_IN(ctx); glBindVertexArrayOES(a0); GX_OUT("glBindVertexArrayOES"); }
static void d_glDeleteVertexArraysOES(void *ctx, GLsizei a0, const GLuint * a1) { GX_IN(ctx); glDeleteVertexArraysOES(a0, a1); GX_OUT("glDeleteVertexArraysOES"); }
static void d_glGenVertexArraysOES(void *ctx, GLsizei a0, GLuint * a1) { GX_IN(ctx); glGenVertexArraysOES(a0, a1); GX_OUT("glGenVertexArraysOES"); }
static GLboolean d_glIsVertexArrayOES(void *ctx, GLuint a0) { GLboolean r; GX_IN(ctx); r = glIsVertexArrayOES(a0); GX_OUT("glIsVertexArrayOES"); return r; }
static void d_glClearDepthf(void *ctx, GLclampf a0) { GX_IN(ctx); glClearDepthf(a0); GX_OUT("glClearDepthf"); }
static void d_glDepthRangef(void *ctx, GLclampf a0, GLclampf a1) { GX_IN(ctx); glDepthRangef(a0, a1); GX_OUT("glDepthRangef"); }
static void d_glShaderBinary(void *ctx, GLsizei a0, const GLuint* a1, GLenum a2, const GLvoid* a3, GLsizei a4) { GX_IN(ctx); glShaderBinary(a0, a1, a2, a3, a4); GX_OUT("glShaderBinary"); }
static void d_glGetShaderPrecisionFormat(void *ctx, GLenum a0, GLenum a1, GLint* a2, GLint* a3) { GX_IN(ctx); glGetShaderPrecisionFormat(a0, a1, a2, a3); GX_OUT("glGetShaderPrecisionFormat"); }
static void d_glReleaseShaderCompiler(void *ctx) { GX_IN(ctx); glReleaseShaderCompiler(); GX_OUT("glReleaseShaderCompiler"); }
static void d_glDiscardFramebufferEXT(void *ctx, GLenum a0, GLsizei a1, const GLenum * a2) { GX_IN(ctx); glDiscardFramebufferEXT(a0, a1, a2); GX_OUT("glDiscardFramebufferEXT"); }

#define GX_DISPATCH \
	{ 5, d_glBindTexture }, \
	{ 7, d_glBlendFunc }, \
	{ 10, d_glClear }, \
	{ 12, d_glClearColor }, \
	{ 15, d_glClearStencil }, \
	{ 49, d_glColorMask }, \
	{ 54, d_glCopyTexImage2D }, \
	{ 56, d_glCopyTexSubImage2D }, \
	{ 57, d_glCullFace }, \
	{ 59, d_glDeleteTextures }, \
	{ 60, d_glDepthFunc }, \
	{ 61, d_glDepthMask }, \
	{ 63, d_glDisable }, \
	{ 65, d_glDrawArrays }, \
	{ 67, d_glDrawElements }, \
	{ 72, d_glEnable }, \
	{ 89, d_glFinish }, \
	{ 90, d_glFlush }, \
	{ 95, d_glFrontFace }, \
	{ 98, d_glGenTextures }, \
	{ 99, d_glGetBooleanv }, \
	{ 102, d_glGetError }, \
	{ 103, d_glGetFloatv }, \
	{ 104, d_glGetIntegerv }, \
	{ 117, d_glGetString }, \
	{ 126, d_glGetTexParameterfv }, \
	{ 127, d_glGetTexParameteriv }, \
	{ 128, d_glHint }, \
	{ 143, d_glIsEnabled }, \
	{ 145, d_glIsTexture }, \
	{ 155, d_glLineWidth }, \
	{ 195, d_glPixelStorei }, \
	{ 201, d_glPolygonOffset }, \
	{ 237, d_glReadPixels }, \
	{ 251, d_glScissor }, \
	{ 254, d_glStencilFunc }, \
	{ 255, d_glStencilMask }, \
	{ 256, d_glStencilOp }, \
	{ 301, d_glTexImage2D }, \
	{ 302, d_glTexParameterf }, \
	{ 303, d_glTexParameterfv }, \
	{ 304, d_glTexParameteri }, \
	{ 305, d_glTexParameteriv }, \
	{ 307, d_glTexSubImage2D }, \
	{ 335, d_glViewport }, \
	{ 336, d_glBlendFuncSeparate }, \
	{ 337, d_glBlendColor }, \
	{ 338, d_glBlendEquation }, \
	{ 342, d_glActiveTexture }, \
	{ 380, d_glCompressedTexImage2D }, \
	{ 383, d_glCompressedTexSubImage2D }, \
	{ 458, d_glBlendEquationSeparate }, \
	{ 459, d_glSampleCoverage }, \
	{ 476, d_glVertexAttrib1f }, \
	{ 479, d_glVertexAttrib2f }, \
	{ 482, d_glVertexAttrib3f }, \
	{ 485, d_glVertexAttrib4f }, \
	{ 489, d_glVertexAttrib1fv }, \
	{ 492, d_glVertexAttrib2fv }, \
	{ 495, d_glVertexAttrib3fv }, \
	{ 503, d_glVertexAttrib4fv }, \
	{ 511, d_glVertexAttribPointer }, \
	{ 512, d_glEnableVertexAttribArray }, \
	{ 513, d_glDisableVertexAttribArray }, \
	{ 515, d_glGetVertexAttribfv }, \
	{ 516, d_glGetVertexAttribiv }, \
	{ 517, d_glGetVertexAttribPointerv }, \
	{ 586, d_glStencilOpSeparate }, \
	{ 591, d_glDeleteShader }, \
	{ 593, d_glDetachShader }, \
	{ 594, d_glCreateShader }, \
	{ 595, d_glShaderSource }, \
	{ 596, d_glCompileShader }, \
	{ 597, d_glCreateProgram }, \
	{ 598, d_glAttachShader }, \
	{ 599, d_glLinkProgram }, \
	{ 600, d_glUseProgram }, \
	{ 601, d_glValidateProgram }, \
	{ 602, d_glUniform1f }, \
	{ 603, d_glUniform2f }, \
	{ 604, d_glUniform3f }, \
	{ 605, d_glUniform4f }, \
	{ 606, d_glUniform1i }, \
	{ 607, d_glUniform2i }, \
	{ 608, d_glUniform3i }, \
	{ 609, d_glUniform4i }, \
	{ 610, d_glUniform1fv }, \
	{ 611, d_glUniform2fv }, \
	{ 612, d_glUniform3fv }, \
	{ 613, d_glUniform4fv }, \
	{ 614, d_glUniform1iv }, \
	{ 615, d_glUniform2iv }, \
	{ 616, d_glUniform3iv }, \
	{ 617, d_glUniform4iv }, \
	{ 618, d_glUniformMatrix2fv }, \
	{ 619, d_glUniformMatrix3fv }, \
	{ 620, d_glUniformMatrix4fv }, \
	{ 625, d_glGetUniformLocation }, \
	{ 626, d_glGetActiveUniform }, \
	{ 627, d_glGetUniformfv }, \
	{ 628, d_glGetUniformiv }, \
	{ 629, d_glGetShaderSource }, \
	{ 630, d_glBindAttribLocation }, \
	{ 631, d_glGetActiveAttrib }, \
	{ 632, d_glGetAttribLocation }, \
	{ 642, d_glBindBuffer }, \
	{ 643, d_glDeleteBuffers }, \
	{ 644, d_glGenBuffers }, \
	{ 645, d_glIsBuffer }, \
	{ 646, d_glBufferData }, \
	{ 647, d_glBufferSubData }, \
	{ 649, d_glMapBufferOES }, \
	{ 650, d_glUnmapBufferOES }, \
	{ 651, d_glGetBufferParameteriv }, \
	{ 655, d_glIsShader }, \
	{ 656, d_glIsProgram }, \
	{ 657, d_glGetShaderiv }, \
	{ 658, d_glGetProgramiv }, \
	{ 659, d_glGetShaderInfoLog }, \
	{ 660, d_glGetProgramInfoLog }, \
	{ 661, d_glStencilFuncSeparate }, \
	{ 662, d_glStencilMaskSeparate }, \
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
	{ 756, d_glRenderbufferStorageMultisampleIMG }, \
	{ 759, d_glGetAttachedShaders }, \
	{ 768, d_glBindVertexArrayOES }, \
	{ 769, d_glDeleteVertexArraysOES }, \
	{ 770, d_glGenVertexArraysOES }, \
	{ 771, d_glIsVertexArrayOES }, \
	{ 842, d_glClearDepthf }, \
	{ 847, d_glDepthRangef }, \
	{ 898, d_glShaderBinary }, \
	{ 899, d_glGetShaderPrecisionFormat }, \
	{ 900, d_glReleaseShaderCompiler }, \
	{ 901, d_glDiscardFramebufferEXT }, \

