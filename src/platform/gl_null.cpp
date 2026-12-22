// Does nothing, successfully. Lets the whole game run in a test without a GPU.
#include "../gfx/gl.h"
static GLuint ids = 1;
extern "C" {
GLuint glCreateShader(GLenum) { return ids++; }
void glShaderSource(GLuint, GLsizei, const GLchar* const*, const GLint*) {}
void glCompileShader(GLuint) {}
void glGetShaderiv(GLuint, GLenum, GLint* v) { *v = 1; }
void glGetShaderInfoLog(GLuint, GLsizei, GLsizei*, GLchar* s) { *s = 0; }
GLuint glCreateProgram() { return ids++; }
void glAttachShader(GLuint, GLuint) {}
void glLinkProgram(GLuint) {}
void glDeleteShader(GLuint) {}
void glGetProgramiv(GLuint, GLenum, GLint* v) { *v = 1; }
void glGetProgramInfoLog(GLuint, GLsizei, GLsizei*, GLchar* s) { *s = 0; }
void glBindAttribLocation(GLuint, GLuint, const GLchar*) {}
GLint glGetUniformLocation(GLuint, const GLchar*) { return 0; }
void glUseProgram(GLuint) {}
void glUniform1i(GLint, GLint) {}
void glUniform1f(GLint, GLfloat) {}
void glUniform4f(GLint, GLfloat, GLfloat, GLfloat, GLfloat) {}
void glUniform4fv(GLint, GLsizei, const GLfloat*) {}
void glUniformMatrix4fv(GLint, GLsizei, GLboolean, const GLfloat*) {}
void glGenBuffers(GLsizei n, GLuint* p) { while (n--) *p++ = ids++; }
void glBindBuffer(GLenum, GLuint) {}
void glBufferData(GLenum, GLsizeiptr, const void*, GLenum) {}
void glGenVertexArrays(GLsizei n, GLuint* p) { while (n--) *p++ = ids++; }
void glBindVertexArray(GLuint) {}
void glEnableVertexAttribArray(GLuint) {}
void glVertexAttribPointer(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) {}
void glVertexAttribIPointer(GLuint, GLint, GLenum, GLsizei, const void*) {}
void glDrawElements(GLenum, GLsizei, GLenum, const void*) {}
void glDrawArrays(GLenum, GLint, GLsizei) {}
void glGenTextures(GLsizei n, GLuint* p) { while (n--) *p++ = ids++; }
void glDeleteTextures(GLsizei, const GLuint*) {}
void glBindTexture(GLenum, GLuint) {}
void glActiveTexture(GLenum) {}
void glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) {}
void glTexParameteri(GLenum, GLenum, GLint) {}
void glTexStorage3D(GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLsizei) {}
void glTexSubImage3D(GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void*) {}
void glGenerateMipmap(GLenum) {}
void glPixelStorei(GLenum, GLint) {}
void glGenFramebuffers(GLsizei n, GLuint* p) { while (n--) *p++ = ids++; }
void glDeleteFramebuffers(GLsizei, const GLuint*) {}
void glBindFramebuffer(GLenum, GLuint) {}
void glFramebufferTexture2D(GLenum, GLenum, GLenum, GLuint, GLint) {}
void glFramebufferRenderbuffer(GLenum, GLenum, GLenum, GLuint) {}
void glGenRenderbuffers(GLsizei n, GLuint* p) { while (n--) *p++ = ids++; }
void glDeleteRenderbuffers(GLsizei, const GLuint*) {}
void glBindRenderbuffer(GLenum, GLuint) {}
void glRenderbufferStorageMultisample(GLenum, GLsizei, GLenum, GLsizei, GLsizei) {}
GLenum glCheckFramebufferStatus(GLenum) { return GL_FRAMEBUFFER_COMPLETE; }
void glBlitFramebuffer(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum) {}
void glInvalidateFramebuffer(GLenum, GLsizei, const GLenum*) {}
void glViewport(GLint, GLint, GLsizei, GLsizei) {}
void glClearColor(GLfloat, GLfloat, GLfloat, GLfloat) {}
void glClear(GLbitfield) {}
void glEnable(GLenum) {}
void glDisable(GLenum) {}
void glBlendFunc(GLenum, GLenum) {}
void glDepthMask(GLboolean) {}
void glCullFace(GLenum) {}
void glPolygonOffset(GLfloat, GLfloat) {}
void glColorMask(GLboolean, GLboolean, GLboolean, GLboolean) {}
}
