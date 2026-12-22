#pragma once
#if defined(__ANDROID__)
#include <GLES3/gl3.h>
#else
// Hand written subset of GLES 3.0. The web build imports these from web/gl.js,
// the headless test build links src/platform/gl_null.cpp instead.
#include <cstddef>
typedef unsigned int GLenum, GLuint, GLbitfield; typedef int GLint, GLsizei; typedef unsigned char GLboolean, GLubyte;
typedef float GLfloat; typedef char GLchar; typedef ptrdiff_t GLsizeiptr, GLintptr;
#ifdef __wasm__
#define GLF(name) __attribute__((import_module("gl"), import_name(#name))) name
#else
#define GLF(name) name
#endif
extern "C" {
GLuint GLF(glCreateShader)(GLenum); void GLF(glShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*); void GLF(glCompileShader)(GLuint);
void GLF(glGetShaderiv)(GLuint, GLenum, GLint*); void GLF(glGetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
GLuint GLF(glCreateProgram)(); void GLF(glAttachShader)(GLuint, GLuint); void GLF(glLinkProgram)(GLuint); void GLF(glDeleteShader)(GLuint);
void GLF(glGetProgramiv)(GLuint, GLenum, GLint*); void GLF(glGetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
void GLF(glBindAttribLocation)(GLuint, GLuint, const GLchar*); GLint GLF(glGetUniformLocation)(GLuint, const GLchar*); void GLF(glUseProgram)(GLuint);
void GLF(glUniform1i)(GLint, GLint); void GLF(glUniform1f)(GLint, GLfloat); void GLF(glUniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
void GLF(glUniform4fv)(GLint, GLsizei, const GLfloat*); void GLF(glUniformMatrix4fv)(GLint, GLsizei, GLboolean, const GLfloat*);
void GLF(glGenBuffers)(GLsizei, GLuint*); void GLF(glBindBuffer)(GLenum, GLuint); void GLF(glBufferData)(GLenum, GLsizeiptr, const void*, GLenum);
void GLF(glGenVertexArrays)(GLsizei, GLuint*); void GLF(glBindVertexArray)(GLuint); void GLF(glEnableVertexAttribArray)(GLuint);
void GLF(glVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*); void GLF(glVertexAttribIPointer)(GLuint, GLint, GLenum, GLsizei, const void*);
void GLF(glDrawElements)(GLenum, GLsizei, GLenum, const void*); void GLF(glDrawArrays)(GLenum, GLint, GLsizei);
void GLF(glGenTextures)(GLsizei, GLuint*); void GLF(glDeleteTextures)(GLsizei, const GLuint*); void GLF(glBindTexture)(GLenum, GLuint); void GLF(glActiveTexture)(GLenum);
void GLF(glTexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*); void GLF(glTexParameteri)(GLenum, GLenum, GLint);
void GLF(glTexStorage3D)(GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLsizei); void GLF(glTexSubImage3D)(GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void*);
void GLF(glGenerateMipmap)(GLenum); void GLF(glPixelStorei)(GLenum, GLint);
void GLF(glGenFramebuffers)(GLsizei, GLuint*); void GLF(glDeleteFramebuffers)(GLsizei, const GLuint*); void GLF(glBindFramebuffer)(GLenum, GLuint);
void GLF(glFramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint); void GLF(glFramebufferRenderbuffer)(GLenum, GLenum, GLenum, GLuint);
void GLF(glGenRenderbuffers)(GLsizei, GLuint*); void GLF(glDeleteRenderbuffers)(GLsizei, const GLuint*); void GLF(glBindRenderbuffer)(GLenum, GLuint);
void GLF(glRenderbufferStorageMultisample)(GLenum, GLsizei, GLenum, GLsizei, GLsizei); GLenum GLF(glCheckFramebufferStatus)(GLenum);
void GLF(glBlitFramebuffer)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
void GLF(glInvalidateFramebuffer)(GLenum, GLsizei, const GLenum*);
void GLF(glViewport)(GLint, GLint, GLsizei, GLsizei); void GLF(glClearColor)(GLfloat, GLfloat, GLfloat, GLfloat); void GLF(glClear)(GLbitfield);
void GLF(glEnable)(GLenum); void GLF(glDisable)(GLenum); void GLF(glBlendFunc)(GLenum, GLenum); void GLF(glDepthMask)(GLboolean); void GLF(glCullFace)(GLenum);
void GLF(glPolygonOffset)(GLfloat, GLfloat); void GLF(glColorMask)(GLboolean, GLboolean, GLboolean, GLboolean);
}
#undef GLF
enum : GLenum {
    GL_TRIANGLES = 4, GL_DEPTH_BUFFER_BIT = 0x100, GL_COLOR_BUFFER_BIT = 0x4000, GL_SRC_ALPHA = 0x302, GL_ONE_MINUS_SRC_ALPHA = 0x303, GL_ONE = 1,
    GL_CULL_FACE = 0xB44, GL_DEPTH_TEST = 0xB71, GL_BLEND = 0xBE2, GL_POLYGON_OFFSET_FILL = 0x8037, GL_BACK = 0x405, GL_FRONT = 0x404,
    GL_BYTE = 0x1400, GL_UNSIGNED_BYTE = 0x1401, GL_UNSIGNED_SHORT = 0x1403, GL_UNSIGNED_INT = 0x1405, GL_FLOAT = 0x1406,
    GL_RED = 0x1903, GL_RGBA = 0x1908, GL_R8 = 0x8229, GL_RGBA8 = 0x8058, GL_DEPTH_COMPONENT = 0x1902, GL_DEPTH_COMPONENT16 = 0x81A5, GL_DEPTH_COMPONENT24 = 0x81A6,
    GL_TEXTURE_2D = 0xDE1, GL_TEXTURE_2D_ARRAY = 0x8C1A, GL_TEXTURE0 = 0x84C0, GL_TEXTURE1 = 0x84C1, GL_TEXTURE2 = 0x84C2, GL_TEXTURE3 = 0x84C3, GL_TEXTURE_MAG_FILTER = 0x2800, GL_TEXTURE_MIN_FILTER = 0x2801,
    GL_TEXTURE_WRAP_S = 0x2802, GL_TEXTURE_WRAP_T = 0x2803, GL_REPEAT = 0x2901, GL_CLAMP_TO_EDGE = 0x812F, GL_NEAREST = 0x2600, GL_LINEAR = 0x2601, GL_LINEAR_MIPMAP_LINEAR = 0x2703,
    GL_TEXTURE_COMPARE_MODE = 0x884C, GL_TEXTURE_COMPARE_FUNC = 0x884D, GL_COMPARE_REF_TO_TEXTURE = 0x884E, GL_LEQUAL = 0x203,
    GL_ARRAY_BUFFER = 0x8892, GL_ELEMENT_ARRAY_BUFFER = 0x8893, GL_STATIC_DRAW = 0x88E4, GL_DYNAMIC_DRAW = 0x88E8,
    GL_FRAGMENT_SHADER = 0x8B30, GL_VERTEX_SHADER = 0x8B31, GL_COMPILE_STATUS = 0x8B81, GL_LINK_STATUS = 0x8B82,
    GL_FRAMEBUFFER = 0x8D40, GL_READ_FRAMEBUFFER = 0x8CA8, GL_DRAW_FRAMEBUFFER = 0x8CA9, GL_RENDERBUFFER = 0x8D41, GL_COLOR_ATTACHMENT0 = 0x8CE0, GL_DEPTH_ATTACHMENT = 0x8D00,
    GL_FRAMEBUFFER_COMPLETE = 0x8CD5, GL_UNPACK_ALIGNMENT = 0xCF5
};
constexpr GLboolean GL_FALSE = 0, GL_TRUE = 1;
#endif
