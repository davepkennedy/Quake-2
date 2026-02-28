/*
Copyright (C) 1997-2001 Id Software, Inc.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/
/*
** QGL.H  --  OpenGL 4.5 Core Profile function pointer declarations
**
** All OpenGL 1.x deprecated functions (immediate mode, matrix stack,
** fixed-function pipeline) have been removed.  Only Core Profile
** functions are declared here.
*/

#ifndef __QGL_H__
#define __QGL_H__

#ifdef _WIN32
#  include <windows.h>
#endif

#include <GL/gl.h>

/* ------------------------------------------------------------------
** Extra types not provided by the ancient Windows GL/gl.h
** ------------------------------------------------------------------ */
#ifndef APIENTRY
#  define APIENTRY
#endif

typedef char              GLchar;
typedef ptrdiff_t         GLsizeiptr;
typedef ptrdiff_t         GLintptr;
typedef unsigned short    GLhalf;

/* ------------------------------------------------------------------
** GL 1.2+ enum constants not in Windows GL/gl.h
** ------------------------------------------------------------------ */

/* Texture units */
#define GL_TEXTURE0                       0x84C0
#define GL_TEXTURE1                       0x84C1
#define GL_TEXTURE2                       0x84C2
#define GL_TEXTURE3                       0x84C3
#define GL_TEXTURE4                       0x84C4
#define GL_TEXTURE5                       0x84C5
#define GL_TEXTURE6                       0x84C6
#define GL_TEXTURE7                       0x84C7

/* Clamp modes */
#define GL_CLAMP_TO_EDGE                  0x812F

/* Texture formats / internal formats */
#define GL_RGB8                           0x8051
#define GL_RGBA8                          0x8058
#define GL_BGRA                           0x80E1
#define GL_BGR                            0x80E0
#define GL_UNSIGNED_INT_8_8_8_8_REV       0x8367
#define GL_TEXTURE_MAX_LEVEL              0x813D

/* Buffer objects */
#define GL_ARRAY_BUFFER                   0x8892
#define GL_ELEMENT_ARRAY_BUFFER           0x8893
#define GL_UNIFORM_BUFFER                 0x8A11
#define GL_STATIC_DRAW                    0x88E4
#define GL_STATIC_READ                    0x88E5
#define GL_STREAM_DRAW                    0x88E0
#define GL_STREAM_READ                    0x88E1
#define GL_DYNAMIC_DRAW                   0x88E8

/* Buffer map bits */
#define GL_MAP_READ_BIT                   0x0001
#define GL_MAP_WRITE_BIT                  0x0002
#define GL_MAP_INVALIDATE_RANGE_BIT       0x0004
#define GL_MAP_INVALIDATE_BUFFER_BIT      0x0008
#define GL_MAP_FLUSH_EXPLICIT_BIT         0x0010
#define GL_MAP_UNSYNCHRONIZED_BIT         0x0020
#define GL_MAP_PERSISTENT_BIT             0x0040
#define GL_MAP_COHERENT_BIT               0x0080
#define GL_DYNAMIC_STORAGE_BIT            0x0100
#define GL_CLIENT_STORAGE_BIT             0x0200

/* Point rendering */
#define GL_PROGRAM_POINT_SIZE             0x8642

/* Shader objects */
#define GL_FRAGMENT_SHADER                0x8B30
#define GL_VERTEX_SHADER                  0x8B31
#define GL_COMPILE_STATUS                 0x8B81
#define GL_LINK_STATUS                    0x8B82
#define GL_VALIDATE_STATUS                0x8B83
#define GL_INFO_LOG_LENGTH                0x8B84
#define GL_SHADING_LANGUAGE_VERSION       0x8B8C

/* Uniform buffers */
#define GL_UNIFORM_BUFFER_BINDING         0x8A28
#define GL_UNIFORM_BUFFER_START           0x8A29
#define GL_UNIFORM_BUFFER_SIZE            0x8A2A
#define GL_MAX_UNIFORM_BLOCK_SIZE         0x8A30

/* Debug output */
#define GL_DEBUG_OUTPUT                   0x92E0
#define GL_DEBUG_OUTPUT_SYNCHRONOUS       0x8242

/* Primitive restart */
#define GL_PRIMITIVE_RESTART_FIXED_INDEX  0x8D69

/* Vertex attrib arrays (GL 2.0, but not in old gl.h) */
#define GL_CURRENT_PROGRAM                0x8B8D
#define GL_MAX_VERTEX_ATTRIBS             0x8869

/* Framebuffer sRGB */
#define GL_FRAMEBUFFER_SRGB               0x8DB9

/* Texture swizzle */
#define GL_TEXTURE_SWIZZLE_R              0x8E42
#define GL_TEXTURE_SWIZZLE_G              0x8E43
#define GL_TEXTURE_SWIZZLE_B              0x8E44
#define GL_TEXTURE_SWIZZLE_A              0x8E45

qboolean QGL_Init( const char *dllname );
void     QGL_Shutdown( void );

/* ------------------------------------------------------------------
** OpenGL 1.1 Core Profile function pointers (non-deprecated)
** ------------------------------------------------------------------ */
extern void      (APIENTRY * qglBindTexture)(GLenum target, GLuint texture);
extern void      (APIENTRY * qglBlendFunc)(GLenum sfactor, GLenum dfactor);
extern void      (APIENTRY * qglClear)(GLbitfield mask);
extern void      (APIENTRY * qglClearColor)(GLclampf red, GLclampf green, GLclampf blue, GLclampf alpha);
extern void      (APIENTRY * qglClearDepth)(GLclampd depth);
extern void      (APIENTRY * qglClearStencil)(GLint s);
extern void      (APIENTRY * qglColorMask)(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha);
extern void      (APIENTRY * qglCopyTexImage2D)(GLenum target, GLint level, GLenum internalFormat, GLint x, GLint y, GLsizei width, GLsizei height, GLint border);
extern void      (APIENTRY * qglCopyTexSubImage2D)(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint x, GLint y, GLsizei width, GLsizei height);
extern void      (APIENTRY * qglCullFace)(GLenum mode);
extern void      (APIENTRY * qglDeleteTextures)(GLsizei n, const GLuint *textures);
extern void      (APIENTRY * qglDepthFunc)(GLenum func);
extern void      (APIENTRY * qglDepthMask)(GLboolean flag);
extern void      (APIENTRY * qglDepthRange)(GLclampd zNear, GLclampd zFar);
extern void      (APIENTRY * qglDisable)(GLenum cap);
extern void      (APIENTRY * qglDrawArrays)(GLenum mode, GLint first, GLsizei count);
extern void      (APIENTRY * qglDrawBuffer)(GLenum mode);
extern void      (APIENTRY * qglDrawElements)(GLenum mode, GLsizei count, GLenum type, const GLvoid *indices);
extern void      (APIENTRY * qglEnable)(GLenum cap);
extern void      (APIENTRY * qglFinish)(void);
extern void      (APIENTRY * qglFlush)(void);
extern void      (APIENTRY * qglFrontFace)(GLenum mode);
extern void      (APIENTRY * qglGenTextures)(GLsizei n, GLuint *textures);
extern void      (APIENTRY * qglGetBooleanv)(GLenum pname, GLboolean *params);
extern GLenum    (APIENTRY * qglGetError)(void);
extern void      (APIENTRY * qglGetFloatv)(GLenum pname, GLfloat *params);
extern void      (APIENTRY * qglGetIntegerv)(GLenum pname, GLint *params);
extern const GLubyte * (APIENTRY * qglGetString)(GLenum name);
extern void      (APIENTRY * qglHint)(GLenum target, GLenum mode);
extern GLboolean (APIENTRY * qglIsEnabled)(GLenum cap);
extern GLboolean (APIENTRY * qglIsTexture)(GLuint texture);
extern void      (APIENTRY * qglLineWidth)(GLfloat width);
extern void      (APIENTRY * qglPixelStoref)(GLenum pname, GLfloat param);
extern void      (APIENTRY * qglPixelStorei)(GLenum pname, GLint param);
extern void      (APIENTRY * qglPointSize)(GLfloat size);
extern void      (APIENTRY * qglPolygonMode)(GLenum face, GLenum mode);
extern void      (APIENTRY * qglPolygonOffset)(GLfloat factor, GLfloat units);
extern void      (APIENTRY * qglReadBuffer)(GLenum mode);
extern void      (APIENTRY * qglReadPixels)(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, GLvoid *pixels);
extern void      (APIENTRY * qglScissor)(GLint x, GLint y, GLsizei width, GLsizei height);
extern void      (APIENTRY * qglStencilFunc)(GLenum func, GLint ref, GLuint mask);
extern void      (APIENTRY * qglStencilMask)(GLuint mask);
extern void      (APIENTRY * qglStencilOp)(GLenum fail, GLenum zfail, GLenum zpass);
extern void      (APIENTRY * qglTexImage2D)(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const GLvoid *pixels);
extern void      (APIENTRY * qglTexParameterf)(GLenum target, GLenum pname, GLfloat param);
extern void      (APIENTRY * qglTexParameterfv)(GLenum target, GLenum pname, const GLfloat *params);
extern void      (APIENTRY * qglTexParameteri)(GLenum target, GLenum pname, GLint param);
extern void      (APIENTRY * qglTexParameteriv)(GLenum target, GLenum pname, const GLint *params);
extern void      (APIENTRY * qglTexSubImage2D)(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels);
extern void      (APIENTRY * qglViewport)(GLint x, GLint y, GLsizei width, GLsizei height);

/* ------------------------------------------------------------------
** GL 1.3 — multitexture
** ------------------------------------------------------------------ */
extern void (APIENTRY * qglActiveTexture)(GLenum texture);

/* ------------------------------------------------------------------
** GL 1.5 — buffer objects (non-DSA fallback / gen)
** ------------------------------------------------------------------ */
extern void    (APIENTRY * qglBindBuffer)(GLenum target, GLuint buffer);
extern void    (APIENTRY * qglBufferData)(GLenum target, GLsizeiptr size, const GLvoid *data, GLenum usage);
extern void    (APIENTRY * qglBufferSubData)(GLenum target, GLintptr offset, GLsizeiptr size, const GLvoid *data);
extern void    (APIENTRY * qglDeleteBuffers)(GLsizei n, const GLuint *buffers);
extern void    (APIENTRY * qglGenBuffers)(GLsizei n, GLuint *buffers);
extern GLvoid *(APIENTRY * qglMapBuffer)(GLenum target, GLenum access);
extern GLboolean (APIENTRY * qglUnmapBuffer)(GLenum target);

/* ------------------------------------------------------------------
** GL 2.0 — GLSL shaders + vertex attribs
** ------------------------------------------------------------------ */
extern void    (APIENTRY * qglAttachShader)(GLuint program, GLuint shader);
extern void    (APIENTRY * qglCompileShader)(GLuint shader);
extern GLuint  (APIENTRY * qglCreateProgram)(void);
extern GLuint  (APIENTRY * qglCreateShader)(GLenum type);
extern void    (APIENTRY * qglDeleteProgram)(GLuint program);
extern void    (APIENTRY * qglDeleteShader)(GLuint shader);
extern void    (APIENTRY * qglDetachShader)(GLuint program, GLuint shader);
extern void    (APIENTRY * qglDisableVertexAttribArray)(GLuint index);
extern void    (APIENTRY * qglEnableVertexAttribArray)(GLuint index);
extern void    (APIENTRY * qglGetProgramInfoLog)(GLuint program, GLsizei bufSize, GLsizei *length, GLchar *infoLog);
extern void    (APIENTRY * qglGetProgramiv)(GLuint program, GLenum pname, GLint *params);
extern void    (APIENTRY * qglGetShaderInfoLog)(GLuint shader, GLsizei bufSize, GLsizei *length, GLchar *infoLog);
extern void    (APIENTRY * qglGetShaderiv)(GLuint shader, GLenum pname, GLint *params);
extern GLint   (APIENTRY * qglGetUniformLocation)(GLuint program, const GLchar *name);
extern void    (APIENTRY * qglLinkProgram)(GLuint program);
extern void    (APIENTRY * qglShaderSource)(GLuint shader, GLsizei count, const GLchar * const *string, const GLint *length);
extern void    (APIENTRY * qglUniform1f)(GLint location, GLfloat v0);
extern void    (APIENTRY * qglUniform1fv)(GLint location, GLsizei count, const GLfloat *value);
extern void    (APIENTRY * qglUniform1i)(GLint location, GLint v0);
extern void    (APIENTRY * qglUniform2f)(GLint location, GLfloat v0, GLfloat v1);
extern void    (APIENTRY * qglUniform3f)(GLint location, GLfloat v0, GLfloat v1, GLfloat v2);
extern void    (APIENTRY * qglUniform4f)(GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3);
extern void    (APIENTRY * qglUniform4fv)(GLint location, GLsizei count, const GLfloat *value);
extern void    (APIENTRY * qglUniformMatrix4fv)(GLint location, GLsizei count, GLboolean transpose, const GLfloat *value);
extern void    (APIENTRY * qglUseProgram)(GLuint program);
extern void    (APIENTRY * qglVertexAttribPointer)(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const GLvoid *pointer);
extern void    (APIENTRY * qglVertexAttribIPointer)(GLuint index, GLint size, GLenum type, GLsizei stride, const GLvoid *pointer);

/* ------------------------------------------------------------------
** GL 3.0 — VAOs, integer attribs, string indexed query
** ------------------------------------------------------------------ */
extern void    (APIENTRY * qglBindBufferBase)(GLenum target, GLuint index, GLuint buffer);
extern void    (APIENTRY * qglBindBufferRange)(GLenum target, GLuint index, GLuint buffer, GLintptr offset, GLsizeiptr size);
extern void    (APIENTRY * qglBindVertexArray)(GLuint array);
extern void    (APIENTRY * qglDeleteVertexArrays)(GLsizei n, const GLuint *arrays);
extern void    (APIENTRY * qglGenVertexArrays)(GLsizei n, GLuint *arrays);
extern const GLubyte * (APIENTRY * qglGetStringi)(GLenum name, GLuint index);
extern void    (APIENTRY * qglGenerateMipmap)(GLenum target);

/* ------------------------------------------------------------------
** GL 3.1 — uniform buffer objects
** ------------------------------------------------------------------ */
extern GLuint  (APIENTRY * qglGetUniformBlockIndex)(GLuint program, const GLchar *uniformBlockName);
extern void    (APIENTRY * qglUniformBlockBinding)(GLuint program, GLuint uniformBlockIndex, GLuint uniformBlockBinding);

/* ------------------------------------------------------------------
** GL 4.3 — debug callback
** ------------------------------------------------------------------ */
typedef void (APIENTRY *GLDEBUGPROC)(GLenum source, GLenum type, GLuint id,
    GLenum severity, GLsizei length, const GLchar *message, const void *userParam);
extern void (APIENTRY * qglDebugMessageCallback)(GLDEBUGPROC callback, const void *userParam);
extern void (APIENTRY * qglDebugMessageControl)(GLenum source, GLenum type,
    GLenum severity, GLsizei count, const GLuint *ids, GLboolean enabled);

/* ------------------------------------------------------------------
** GL 4.5 — Direct State Access (DSA)
** ------------------------------------------------------------------ */

/* DSA buffer functions */
extern void     (APIENTRY * qglCreateBuffers)(GLsizei n, GLuint *buffers);
extern void     (APIENTRY * qglNamedBufferData)(GLuint buffer, GLsizeiptr size, const void *data, GLenum usage);
extern void     (APIENTRY * qglNamedBufferSubData)(GLuint buffer, GLintptr offset, GLsizeiptr size, const void *data);
extern void     (APIENTRY * qglNamedBufferStorage)(GLuint buffer, GLsizeiptr size, const void *data, GLbitfield flags);
extern GLvoid  *(APIENTRY * qglMapNamedBuffer)(GLuint buffer, GLenum access);
extern GLvoid  *(APIENTRY * qglMapNamedBufferRange)(GLuint buffer, GLintptr offset, GLsizeiptr length, GLbitfield access);
extern GLboolean (APIENTRY * qglUnmapNamedBuffer)(GLuint buffer);
extern void     (APIENTRY * qglFlushMappedNamedBufferRange)(GLuint buffer, GLintptr offset, GLsizeiptr length);

/* DSA VAO functions */
extern void (APIENTRY * qglCreateVertexArrays)(GLsizei n, GLuint *arrays);
extern void (APIENTRY * qglEnableVertexArrayAttrib)(GLuint vaobj, GLuint index);
extern void (APIENTRY * qglDisableVertexArrayAttrib)(GLuint vaobj, GLuint index);
extern void (APIENTRY * qglVertexArrayVertexBuffer)(GLuint vaobj, GLuint bindingindex, GLuint buffer, GLintptr offset, GLsizei stride);
extern void (APIENTRY * qglVertexArrayAttribBinding)(GLuint vaobj, GLuint attribindex, GLuint bindingindex);
extern void (APIENTRY * qglVertexArrayAttribFormat)(GLuint vaobj, GLuint attribindex, GLint size, GLenum type, GLboolean normalized, GLuint relativeoffset);
extern void (APIENTRY * qglVertexArrayAttribIFormat)(GLuint vaobj, GLuint attribindex, GLint size, GLenum type, GLuint relativeoffset);
extern void (APIENTRY * qglVertexArrayElementBuffer)(GLuint vaobj, GLuint buffer);
extern void (APIENTRY * qglVertexArrayBindingDivisor)(GLuint vaobj, GLuint bindingindex, GLuint divisor);

/* DSA texture functions */
extern void (APIENTRY * qglCreateTextures)(GLenum target, GLsizei n, GLuint *textures);
extern void (APIENTRY * qglTextureStorage2D)(GLuint texture, GLsizei levels, GLenum internalformat, GLsizei width, GLsizei height);
extern void (APIENTRY * qglTextureSubImage2D)(GLuint texture, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const void *pixels);
extern void (APIENTRY * qglTextureParameteri)(GLuint texture, GLenum pname, GLint param);
extern void (APIENTRY * qglTextureParameterf)(GLuint texture, GLenum pname, GLfloat param);
extern void (APIENTRY * qglGenerateTextureMipmap)(GLuint texture);
extern void (APIENTRY * qglBindTextureUnit)(GLuint unit, GLuint texture);

/* ------------------------------------------------------------------
** WGL function pointers (Windows-specific)
** ------------------------------------------------------------------ */
#ifdef _WIN32

extern int    (WINAPI * qwglChoosePixelFormat)(HDC, CONST PIXELFORMATDESCRIPTOR *);
extern int    (WINAPI * qwglDescribePixelFormat)(HDC, int, UINT, LPPIXELFORMATDESCRIPTOR);
extern int    (WINAPI * qwglGetPixelFormat)(HDC);
extern BOOL   (WINAPI * qwglSetPixelFormat)(HDC, int, CONST PIXELFORMATDESCRIPTOR *);
extern BOOL   (WINAPI * qwglSwapBuffers)(HDC);

extern HGLRC  (WINAPI * qwglCreateContext)(HDC);
extern BOOL   (WINAPI * qwglDeleteContext)(HGLRC);
extern HGLRC  (WINAPI * qwglGetCurrentContext)(VOID);
extern HDC    (WINAPI * qwglGetCurrentDC)(VOID);
extern PROC   (WINAPI * qwglGetProcAddress)(LPCSTR);
extern BOOL   (WINAPI * qwglMakeCurrent)(HDC, HGLRC);

extern BOOL   (WINAPI * qwglSwapIntervalEXT)(int interval);

#endif /* _WIN32 */

/* ------------------------------------------------------------------
** Convenience macros so gl_*.c files can use standard names
** ------------------------------------------------------------------ */
#define glActiveTexture             qglActiveTexture
#define glAttachShader              qglAttachShader
#define glBindBuffer                qglBindBuffer
#define glBindBufferBase            qglBindBufferBase
#define glBindBufferRange           qglBindBufferRange
#define glBindTexture               qglBindTexture
#define glBindTextureUnit           qglBindTextureUnit
#define glBindVertexArray           qglBindVertexArray
#define glBlendFunc                 qglBlendFunc
#define glBufferData                qglBufferData
#define glBufferSubData             qglBufferSubData
#define glClear                     qglClear
#define glClearColor                qglClearColor
#define glClearDepth                qglClearDepth
#define glClearStencil              qglClearStencil
#define glColorMask                 qglColorMask
#define glCompileShader             qglCompileShader
#define glCopyTexImage2D            qglCopyTexImage2D
#define glCopyTexSubImage2D         qglCopyTexSubImage2D
#define glCreateBuffers             qglCreateBuffers
#define glCreateProgram             qglCreateProgram
#define glCreateShader              qglCreateShader
#define glCreateTextures            qglCreateTextures
#define glCreateVertexArrays        qglCreateVertexArrays
#define glCullFace                  qglCullFace
#define glDebugMessageCallback      qglDebugMessageCallback
#define glDebugMessageControl       qglDebugMessageControl
#define glDeleteBuffers             qglDeleteBuffers
#define glDeleteProgram             qglDeleteProgram
#define glDeleteShader              qglDeleteShader
#define glDeleteTextures            qglDeleteTextures
#define glDeleteVertexArrays        qglDeleteVertexArrays
#define glDepthFunc                 qglDepthFunc
#define glDepthMask                 qglDepthMask
#define glDepthRange                qglDepthRange
#define glDetachShader              qglDetachShader
#define glDisable                   qglDisable
#define glDisableVertexAttribArray  qglDisableVertexAttribArray
#define glDisableVertexArrayAttrib  qglDisableVertexArrayAttrib
#define glDrawArrays                qglDrawArrays
#define glDrawBuffer                qglDrawBuffer
#define glDrawElements              qglDrawElements
#define glEnable                    qglEnable
#define glEnableVertexAttribArray   qglEnableVertexAttribArray
#define glEnableVertexArrayAttrib   qglEnableVertexArrayAttrib
#define glFinish                    qglFinish
#define glFlush                     qglFlush
#define glFlushMappedNamedBufferRange qglFlushMappedNamedBufferRange
#define glFrontFace                 qglFrontFace
#define glGenBuffers                qglGenBuffers
#define glGenTextures               qglGenTextures
#define glGenVertexArrays           qglGenVertexArrays
#define glGenerateMipmap            qglGenerateMipmap
#define glGenerateTextureMipmap     qglGenerateTextureMipmap
#define glGetBooleanv               qglGetBooleanv
#define glGetError                  qglGetError
#define glGetFloatv                 qglGetFloatv
#define glGetIntegerv               qglGetIntegerv
#define glGetProgramInfoLog         qglGetProgramInfoLog
#define glGetProgramiv              qglGetProgramiv
#define glGetShaderInfoLog          qglGetShaderInfoLog
#define glGetShaderiv               qglGetShaderiv
#define glGetString                 qglGetString
#define glGetStringi                qglGetStringi
#define glGetUniformBlockIndex      qglGetUniformBlockIndex
#define glGetUniformLocation        qglGetUniformLocation
#define glHint                      qglHint
#define glIsEnabled                 qglIsEnabled
#define glIsTexture                 qglIsTexture
#define glLineWidth                 qglLineWidth
#define glLinkProgram               qglLinkProgram
#define glMapBuffer                 qglMapBuffer
#define glMapNamedBuffer            qglMapNamedBuffer
#define glMapNamedBufferRange       qglMapNamedBufferRange
#define glNamedBufferData           qglNamedBufferData
#define glNamedBufferStorage        qglNamedBufferStorage
#define glNamedBufferSubData        qglNamedBufferSubData
#define glPixelStoref               qglPixelStoref
#define glPixelStorei               qglPixelStorei
#define glPointSize                 qglPointSize
#define glPolygonMode               qglPolygonMode
#define glPolygonOffset             qglPolygonOffset
#define glReadBuffer                qglReadBuffer
#define glReadPixels                qglReadPixels
#define glScissor                   qglScissor
#define glShaderSource              qglShaderSource
#define glStencilFunc               qglStencilFunc
#define glStencilMask               qglStencilMask
#define glStencilOp                 qglStencilOp
#define glTexImage2D                qglTexImage2D
#define glTexParameterf             qglTexParameterf
#define glTexParameterfv            qglTexParameterfv
#define glTexParameteri             qglTexParameteri
#define glTexParameteriv            qglTexParameteriv
#define glTexSubImage2D             qglTexSubImage2D
#define glTextureParameterf         qglTextureParameterf
#define glTextureParameteri         qglTextureParameteri
#define glTextureStorage2D          qglTextureStorage2D
#define glTextureSubImage2D         qglTextureSubImage2D
#define glUniform1f                 qglUniform1f
#define glUniform1fv                qglUniform1fv
#define glUniform1i                 qglUniform1i
#define glUniform2f                 qglUniform2f
#define glUniform3f                 qglUniform3f
#define glUniform4f                 qglUniform4f
#define glUniform4fv                qglUniform4fv
#define glUniformBlockBinding       qglUniformBlockBinding
#define glUniformMatrix4fv          qglUniformMatrix4fv
#define glUnmapBuffer               qglUnmapBuffer
#define glUnmapNamedBuffer          qglUnmapNamedBuffer
#define glUseProgram                qglUseProgram
#define glVertexArrayAttribBinding  qglVertexArrayAttribBinding
#define glVertexArrayAttribFormat   qglVertexArrayAttribFormat
#define glVertexArrayAttribIFormat  qglVertexArrayAttribIFormat
#define glVertexArrayBindingDivisor qglVertexArrayBindingDivisor
#define glVertexArrayElementBuffer  qglVertexArrayElementBuffer
#define glVertexArrayVertexBuffer   qglVertexArrayVertexBuffer
#define glVertexAttribIPointer      qglVertexAttribIPointer
#define glVertexAttribPointer       qglVertexAttribPointer
#define glViewport                  qglViewport

#endif /* __QGL_H__ */
