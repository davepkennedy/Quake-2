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
** QGL_WIN.C  --  OpenGL 4.5 Core Profile function pointer binding (Windows)
**
** QGL_Init()     -- load opengl32.dll, resolve WGL and GL 1.1 entry points
**                   via GetProcAddress; resolve GL 1.2+ entry points via
**                   wglGetProcAddress after a context is current.
** QGL_Shutdown() -- unload library, NULL all pointers
*/
#include <float.h>
#include "../ref_gl/gl_local.h"
#include "glw_win.h"

/* ------------------------------------------------------------------
** WGL function pointers (loaded from opengl32.dll via GetProcAddress)
** ------------------------------------------------------------------ */
int    (WINAPI * qwglChoosePixelFormat)(HDC, CONST PIXELFORMATDESCRIPTOR *);
int    (WINAPI * qwglDescribePixelFormat)(HDC, int, UINT, LPPIXELFORMATDESCRIPTOR);
int    (WINAPI * qwglGetPixelFormat)(HDC);
BOOL   (WINAPI * qwglSetPixelFormat)(HDC, int, CONST PIXELFORMATDESCRIPTOR *);
BOOL   (WINAPI * qwglSwapBuffers)(HDC);

HGLRC  (WINAPI * qwglCreateContext)(HDC);
BOOL   (WINAPI * qwglDeleteContext)(HGLRC);
HGLRC  (WINAPI * qwglGetCurrentContext)(VOID);
HDC    (WINAPI * qwglGetCurrentDC)(VOID);
PROC   (WINAPI * qwglGetProcAddress)(LPCSTR);
BOOL   (WINAPI * qwglMakeCurrent)(HDC, HGLRC);

BOOL   (WINAPI * qwglSwapIntervalEXT)(int interval);

/* ------------------------------------------------------------------
** GL 1.1 Core function pointers (loaded from opengl32.dll)
** ------------------------------------------------------------------ */
void      (APIENTRY * qglBindTexture)(GLenum, GLuint);
void      (APIENTRY * qglBlendFunc)(GLenum, GLenum);
void      (APIENTRY * qglClear)(GLbitfield);
void      (APIENTRY * qglClearColor)(GLclampf, GLclampf, GLclampf, GLclampf);
void      (APIENTRY * qglClearDepth)(GLclampd);
void      (APIENTRY * qglClearStencil)(GLint);
void      (APIENTRY * qglColorMask)(GLboolean, GLboolean, GLboolean, GLboolean);
void      (APIENTRY * qglCopyTexImage2D)(GLenum, GLint, GLenum, GLint, GLint, GLsizei, GLsizei, GLint);
void      (APIENTRY * qglCopyTexSubImage2D)(GLenum, GLint, GLint, GLint, GLint, GLint, GLsizei, GLsizei);
void      (APIENTRY * qglCullFace)(GLenum);
void      (APIENTRY * qglDeleteTextures)(GLsizei, const GLuint *);
void      (APIENTRY * qglDepthFunc)(GLenum);
void      (APIENTRY * qglDepthMask)(GLboolean);
void      (APIENTRY * qglDepthRange)(GLclampd, GLclampd);
void      (APIENTRY * qglDisable)(GLenum);
void      (APIENTRY * qglDrawArrays)(GLenum, GLint, GLsizei);
void      (APIENTRY * qglDrawBuffer)(GLenum);
void      (APIENTRY * qglDrawElements)(GLenum, GLsizei, GLenum, const GLvoid *);
void      (APIENTRY * qglEnable)(GLenum);
void      (APIENTRY * qglFinish)(void);
void      (APIENTRY * qglFlush)(void);
void      (APIENTRY * qglFrontFace)(GLenum);
void      (APIENTRY * qglGenTextures)(GLsizei, GLuint *);
void      (APIENTRY * qglGetBooleanv)(GLenum, GLboolean *);
GLenum    (APIENTRY * qglGetError)(void);
void      (APIENTRY * qglGetFloatv)(GLenum, GLfloat *);
void      (APIENTRY * qglGetIntegerv)(GLenum, GLint *);
const GLubyte * (APIENTRY * qglGetString)(GLenum);
void      (APIENTRY * qglHint)(GLenum, GLenum);
GLboolean (APIENTRY * qglIsEnabled)(GLenum);
GLboolean (APIENTRY * qglIsTexture)(GLuint);
void      (APIENTRY * qglLineWidth)(GLfloat);
void      (APIENTRY * qglPixelStoref)(GLenum, GLfloat);
void      (APIENTRY * qglPixelStorei)(GLenum, GLint);
void      (APIENTRY * qglPointSize)(GLfloat);
void      (APIENTRY * qglPolygonMode)(GLenum, GLenum);
void      (APIENTRY * qglPolygonOffset)(GLfloat, GLfloat);
void      (APIENTRY * qglReadBuffer)(GLenum);
void      (APIENTRY * qglReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, GLvoid *);
void      (APIENTRY * qglScissor)(GLint, GLint, GLsizei, GLsizei);
void      (APIENTRY * qglStencilFunc)(GLenum, GLint, GLuint);
void      (APIENTRY * qglStencilMask)(GLuint);
void      (APIENTRY * qglStencilOp)(GLenum, GLenum, GLenum);
void      (APIENTRY * qglTexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const GLvoid *);
void      (APIENTRY * qglTexParameterf)(GLenum, GLenum, GLfloat);
void      (APIENTRY * qglTexParameterfv)(GLenum, GLenum, const GLfloat *);
void      (APIENTRY * qglTexParameteri)(GLenum, GLenum, GLint);
void      (APIENTRY * qglTexParameteriv)(GLenum, GLenum, const GLint *);
void      (APIENTRY * qglTexSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const GLvoid *);
void      (APIENTRY * qglViewport)(GLint, GLint, GLsizei, GLsizei);

/* ------------------------------------------------------------------
** GL 1.3+ / GL 2.0+ / GL 3.0+ / GL 4.5 DSA
** (loaded via wglGetProcAddress after context creation)
** ------------------------------------------------------------------ */

/* GL 1.3 */
void (APIENTRY * qglActiveTexture)(GLenum);

/* GL 1.5 */
void     (APIENTRY * qglBindBuffer)(GLenum, GLuint);
void     (APIENTRY * qglBufferData)(GLenum, GLsizeiptr, const GLvoid *, GLenum);
void     (APIENTRY * qglBufferSubData)(GLenum, GLintptr, GLsizeiptr, const GLvoid *);
void     (APIENTRY * qglDeleteBuffers)(GLsizei, const GLuint *);
void     (APIENTRY * qglGenBuffers)(GLsizei, GLuint *);
GLvoid * (APIENTRY * qglMapBuffer)(GLenum, GLenum);
GLboolean (APIENTRY * qglUnmapBuffer)(GLenum);

/* GL 2.0 */
void   (APIENTRY * qglAttachShader)(GLuint, GLuint);
void   (APIENTRY * qglCompileShader)(GLuint);
GLuint (APIENTRY * qglCreateProgram)(void);
GLuint (APIENTRY * qglCreateShader)(GLenum);
void   (APIENTRY * qglDeleteProgram)(GLuint);
void   (APIENTRY * qglDeleteShader)(GLuint);
void   (APIENTRY * qglDetachShader)(GLuint, GLuint);
void   (APIENTRY * qglDisableVertexAttribArray)(GLuint);
void   (APIENTRY * qglEnableVertexAttribArray)(GLuint);
void   (APIENTRY * qglGetProgramInfoLog)(GLuint, GLsizei, GLsizei *, GLchar *);
void   (APIENTRY * qglGetProgramiv)(GLuint, GLenum, GLint *);
void   (APIENTRY * qglGetShaderInfoLog)(GLuint, GLsizei, GLsizei *, GLchar *);
void   (APIENTRY * qglGetShaderiv)(GLuint, GLenum, GLint *);
GLint  (APIENTRY * qglGetUniformLocation)(GLuint, const GLchar *);
void   (APIENTRY * qglLinkProgram)(GLuint);
void   (APIENTRY * qglShaderSource)(GLuint, GLsizei, const GLchar * const *, const GLint *);
void   (APIENTRY * qglUniform1f)(GLint, GLfloat);
void   (APIENTRY * qglUniform1fv)(GLint, GLsizei, const GLfloat *);
void   (APIENTRY * qglUniform1i)(GLint, GLint);
void   (APIENTRY * qglUniform2f)(GLint, GLfloat, GLfloat);
void   (APIENTRY * qglUniform3f)(GLint, GLfloat, GLfloat, GLfloat);
void   (APIENTRY * qglUniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
void   (APIENTRY * qglUniform4fv)(GLint, GLsizei, const GLfloat *);
void   (APIENTRY * qglUniformMatrix4fv)(GLint, GLsizei, GLboolean, const GLfloat *);
void   (APIENTRY * qglUseProgram)(GLuint);
void   (APIENTRY * qglVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const GLvoid *);
void   (APIENTRY * qglVertexAttribIPointer)(GLuint, GLint, GLenum, GLsizei, const GLvoid *);

/* GL 3.0 */
void   (APIENTRY * qglBindBufferBase)(GLenum, GLuint, GLuint);
void   (APIENTRY * qglBindBufferRange)(GLenum, GLuint, GLuint, GLintptr, GLsizeiptr);
void   (APIENTRY * qglBindVertexArray)(GLuint);
void   (APIENTRY * qglDeleteVertexArrays)(GLsizei, const GLuint *);
void   (APIENTRY * qglGenVertexArrays)(GLsizei, GLuint *);
const GLubyte * (APIENTRY * qglGetStringi)(GLenum, GLuint);
void   (APIENTRY * qglGenerateMipmap)(GLenum);

/* GL 3.1 */
GLuint (APIENTRY * qglGetUniformBlockIndex)(GLuint, const GLchar *);
void   (APIENTRY * qglUniformBlockBinding)(GLuint, GLuint, GLuint);

/* GL 4.3 debug */
void (APIENTRY * qglDebugMessageCallback)(GLDEBUGPROC, const void *);
void (APIENTRY * qglDebugMessageControl)(GLenum, GLenum, GLenum, GLsizei, const GLuint *, GLboolean);

/* GL 4.5 DSA — buffers */
void      (APIENTRY * qglCreateBuffers)(GLsizei, GLuint *);
void      (APIENTRY * qglNamedBufferData)(GLuint, GLsizeiptr, const void *, GLenum);
void      (APIENTRY * qglNamedBufferSubData)(GLuint, GLintptr, GLsizeiptr, const void *);
void      (APIENTRY * qglNamedBufferStorage)(GLuint, GLsizeiptr, const void *, GLbitfield);
GLvoid *  (APIENTRY * qglMapNamedBuffer)(GLuint, GLenum);
GLvoid *  (APIENTRY * qglMapNamedBufferRange)(GLuint, GLintptr, GLsizeiptr, GLbitfield);
GLboolean (APIENTRY * qglUnmapNamedBuffer)(GLuint);
void      (APIENTRY * qglFlushMappedNamedBufferRange)(GLuint, GLintptr, GLsizeiptr);

/* GL 4.5 DSA — VAOs */
void (APIENTRY * qglCreateVertexArrays)(GLsizei, GLuint *);
void (APIENTRY * qglEnableVertexArrayAttrib)(GLuint, GLuint);
void (APIENTRY * qglDisableVertexArrayAttrib)(GLuint, GLuint);
void (APIENTRY * qglVertexArrayVertexBuffer)(GLuint, GLuint, GLuint, GLintptr, GLsizei);
void (APIENTRY * qglVertexArrayAttribBinding)(GLuint, GLuint, GLuint);
void (APIENTRY * qglVertexArrayAttribFormat)(GLuint, GLuint, GLint, GLenum, GLboolean, GLuint);
void (APIENTRY * qglVertexArrayAttribIFormat)(GLuint, GLuint, GLint, GLenum, GLuint);
void (APIENTRY * qglVertexArrayElementBuffer)(GLuint, GLuint);
void (APIENTRY * qglVertexArrayBindingDivisor)(GLuint, GLuint, GLuint);

/* GL 4.5 DSA — textures */
void (APIENTRY * qglCreateTextures)(GLenum, GLsizei, GLuint *);
void (APIENTRY * qglTextureStorage2D)(GLuint, GLsizei, GLenum, GLsizei, GLsizei);
void (APIENTRY * qglTextureSubImage2D)(GLuint, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *);
void (APIENTRY * qglTextureParameteri)(GLuint, GLenum, GLint);
void (APIENTRY * qglTextureParameterf)(GLuint, GLenum, GLfloat);
void (APIENTRY * qglGenerateTextureMipmap)(GLuint);
void (APIENTRY * qglBindTextureUnit)(GLuint, GLuint);

/* ------------------------------------------------------------------
** Helpers
** ------------------------------------------------------------------ */
static HMODULE gl_hmodule = NULL;

#define GPA(name)  GetProcAddress(gl_hmodule, name)
#define WGPA(name) (PROC)qwglGetProcAddress(name)

/* Null-safe wglGetProcAddress wrapper — falls back to GetProcAddress */
static void *GL_GetProc(const char *name)
{
    void *p = (void *)qwglGetProcAddress(name);
    if (!p)
        p = (void *)GetProcAddress(gl_hmodule, name);
    return p;
}

/* ------------------------------------------------------------------
** QGL_Shutdown
** ------------------------------------------------------------------ */
void QGL_Shutdown(void)
{
    /* WGL */
    qwglChoosePixelFormat    = NULL;
    qwglDescribePixelFormat  = NULL;
    qwglGetPixelFormat       = NULL;
    qwglSetPixelFormat       = NULL;
    qwglSwapBuffers          = NULL;
    qwglCreateContext        = NULL;
    qwglDeleteContext        = NULL;
    qwglGetCurrentContext    = NULL;
    qwglGetCurrentDC         = NULL;
    qwglGetProcAddress       = NULL;
    qwglMakeCurrent          = NULL;
    qwglSwapIntervalEXT      = NULL;

    /* GL 1.1 */
    qglBindTexture        = NULL;
    qglBlendFunc          = NULL;
    qglClear              = NULL;
    qglClearColor         = NULL;
    qglClearDepth         = NULL;
    qglClearStencil       = NULL;
    qglColorMask          = NULL;
    qglCopyTexImage2D     = NULL;
    qglCopyTexSubImage2D  = NULL;
    qglCullFace           = NULL;
    qglDeleteTextures     = NULL;
    qglDepthFunc          = NULL;
    qglDepthMask          = NULL;
    qglDepthRange         = NULL;
    qglDisable            = NULL;
    qglDrawArrays         = NULL;
    qglDrawBuffer         = NULL;
    qglDrawElements       = NULL;
    qglEnable             = NULL;
    qglFinish             = NULL;
    qglFlush              = NULL;
    qglFrontFace          = NULL;
    qglGenTextures        = NULL;
    qglGetBooleanv        = NULL;
    qglGetError           = NULL;
    qglGetFloatv          = NULL;
    qglGetIntegerv        = NULL;
    qglGetString          = NULL;
    qglHint               = NULL;
    qglIsEnabled          = NULL;
    qglIsTexture          = NULL;
    qglLineWidth          = NULL;
    qglPixelStoref        = NULL;
    qglPixelStorei        = NULL;
    qglPointSize          = NULL;
    qglPolygonMode        = NULL;
    qglPolygonOffset      = NULL;
    qglReadBuffer         = NULL;
    qglReadPixels         = NULL;
    qglScissor            = NULL;
    qglStencilFunc        = NULL;
    qglStencilMask        = NULL;
    qglStencilOp          = NULL;
    qglTexImage2D         = NULL;
    qglTexParameterf      = NULL;
    qglTexParameterfv     = NULL;
    qglTexParameteri      = NULL;
    qglTexParameteriv     = NULL;
    qglTexSubImage2D      = NULL;
    qglViewport           = NULL;

    /* GL 1.3+ */
    qglActiveTexture      = NULL;
    qglBindBuffer         = NULL;
    qglBufferData         = NULL;
    qglBufferSubData      = NULL;
    qglDeleteBuffers      = NULL;
    qglGenBuffers         = NULL;
    qglMapBuffer          = NULL;
    qglUnmapBuffer        = NULL;

    /* GL 2.0 */
    qglAttachShader            = NULL;
    qglCompileShader           = NULL;
    qglCreateProgram           = NULL;
    qglCreateShader            = NULL;
    qglDeleteProgram           = NULL;
    qglDeleteShader            = NULL;
    qglDetachShader            = NULL;
    qglDisableVertexAttribArray = NULL;
    qglEnableVertexAttribArray = NULL;
    qglGetProgramInfoLog       = NULL;
    qglGetProgramiv            = NULL;
    qglGetShaderInfoLog        = NULL;
    qglGetShaderiv             = NULL;
    qglGetUniformLocation      = NULL;
    qglLinkProgram             = NULL;
    qglShaderSource            = NULL;
    qglUniform1f               = NULL;
    qglUniform1fv              = NULL;
    qglUniform1i               = NULL;
    qglUniform2f               = NULL;
    qglUniform3f               = NULL;
    qglUniform4f               = NULL;
    qglUniform4fv              = NULL;
    qglUniformMatrix4fv        = NULL;
    qglUseProgram              = NULL;
    qglVertexAttribPointer     = NULL;
    qglVertexAttribIPointer    = NULL;

    /* GL 3.0 */
    qglBindBufferBase      = NULL;
    qglBindBufferRange     = NULL;
    qglBindVertexArray     = NULL;
    qglDeleteVertexArrays  = NULL;
    qglGenVertexArrays     = NULL;
    qglGetStringi          = NULL;
    qglGenerateMipmap      = NULL;

    /* GL 3.1 */
    qglGetUniformBlockIndex = NULL;
    qglUniformBlockBinding  = NULL;

    /* GL 4.3 */
    qglDebugMessageCallback = NULL;
    qglDebugMessageControl  = NULL;

    /* GL 4.5 DSA — buffers */
    qglCreateBuffers               = NULL;
    qglNamedBufferData             = NULL;
    qglNamedBufferSubData          = NULL;
    qglNamedBufferStorage          = NULL;
    qglMapNamedBuffer              = NULL;
    qglMapNamedBufferRange         = NULL;
    qglUnmapNamedBuffer            = NULL;
    qglFlushMappedNamedBufferRange = NULL;

    /* GL 4.5 DSA — VAOs */
    qglCreateVertexArrays        = NULL;
    qglEnableVertexArrayAttrib   = NULL;
    qglDisableVertexArrayAttrib  = NULL;
    qglVertexArrayVertexBuffer   = NULL;
    qglVertexArrayAttribBinding  = NULL;
    qglVertexArrayAttribFormat   = NULL;
    qglVertexArrayAttribIFormat  = NULL;
    qglVertexArrayElementBuffer  = NULL;
    qglVertexArrayBindingDivisor = NULL;

    /* GL 4.5 DSA — textures */
    qglCreateTextures          = NULL;
    qglTextureStorage2D        = NULL;
    qglTextureSubImage2D       = NULL;
    qglTextureParameteri       = NULL;
    qglTextureParameterf       = NULL;
    qglGenerateTextureMipmap   = NULL;
    qglBindTextureUnit         = NULL;

    if (gl_hmodule)
    {
        FreeLibrary(gl_hmodule);
        gl_hmodule = NULL;
    }
}

/* ------------------------------------------------------------------
** QGL_Init  --  load opengl32.dll, bind all function pointers
**
** The GL 1.1 functions are resolved directly via GetProcAddress from
** opengl32.dll because they are exported by name.
**
** GL 1.2+ functions must be resolved via wglGetProcAddress; that
** requires a current context.  We load them lazily in
** QGL_InitExtensions(), called from GLimp_Init() after the 4.5
** Core context is made current.
** ------------------------------------------------------------------ */
qboolean QGL_Init(const char *dllname)
{
    if ((gl_hmodule = LoadLibrary(dllname)) == 0)
    {
        char buf[1024];
        ri.Con_Printf(PRINT_ALL, "QGL_Init: LoadLibrary('%s') failed\n", dllname);
        FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM, NULL, GetLastError(),
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            buf, sizeof(buf), NULL);
        ri.Con_Printf(PRINT_ALL, " ...%s\n", buf);
        return false;
    }

    /* --- WGL --- */
    qwglChoosePixelFormat   = (int (WINAPI *)(HDC, CONST PIXELFORMATDESCRIPTOR *))GPA("wglChoosePixelFormat");
    qwglDescribePixelFormat = (int (WINAPI *)(HDC, int, UINT, LPPIXELFORMATDESCRIPTOR))GPA("wglDescribePixelFormat");
    qwglGetPixelFormat      = (int (WINAPI *)(HDC))GPA("wglGetPixelFormat");
    qwglSetPixelFormat      = (BOOL (WINAPI *)(HDC, int, CONST PIXELFORMATDESCRIPTOR *))GPA("wglSetPixelFormat");
    qwglSwapBuffers         = (BOOL (WINAPI *)(HDC))GPA("wglSwapBuffers");
    qwglCreateContext       = (HGLRC (WINAPI *)(HDC))GPA("wglCreateContext");
    qwglDeleteContext       = (BOOL (WINAPI *)(HGLRC))GPA("wglDeleteContext");
    qwglGetCurrentContext   = (HGLRC (WINAPI *)(VOID))GPA("wglGetCurrentContext");
    qwglGetCurrentDC        = (HDC (WINAPI *)(VOID))GPA("wglGetCurrentDC");
    qwglGetProcAddress      = (PROC (WINAPI *)(LPCSTR))GPA("wglGetProcAddress");
    qwglMakeCurrent         = (BOOL (WINAPI *)(HDC, HGLRC))GPA("wglMakeCurrent");

    /* --- GL 1.1 (direct export from opengl32.dll) --- */
    qglBindTexture       = (void (APIENTRY *)(GLenum, GLuint))GPA("glBindTexture");
    qglBlendFunc         = (void (APIENTRY *)(GLenum, GLenum))GPA("glBlendFunc");
    qglClear             = (void (APIENTRY *)(GLbitfield))GPA("glClear");
    qglClearColor        = (void (APIENTRY *)(GLclampf, GLclampf, GLclampf, GLclampf))GPA("glClearColor");
    qglClearDepth        = (void (APIENTRY *)(GLclampd))GPA("glClearDepth");
    qglClearStencil      = (void (APIENTRY *)(GLint))GPA("glClearStencil");
    qglColorMask         = (void (APIENTRY *)(GLboolean, GLboolean, GLboolean, GLboolean))GPA("glColorMask");
    qglCopyTexImage2D    = (void (APIENTRY *)(GLenum, GLint, GLenum, GLint, GLint, GLsizei, GLsizei, GLint))GPA("glCopyTexImage2D");
    qglCopyTexSubImage2D = (void (APIENTRY *)(GLenum, GLint, GLint, GLint, GLint, GLint, GLsizei, GLsizei))GPA("glCopyTexSubImage2D");
    qglCullFace          = (void (APIENTRY *)(GLenum))GPA("glCullFace");
    qglDeleteTextures    = (void (APIENTRY *)(GLsizei, const GLuint *))GPA("glDeleteTextures");
    qglDepthFunc         = (void (APIENTRY *)(GLenum))GPA("glDepthFunc");
    qglDepthMask         = (void (APIENTRY *)(GLboolean))GPA("glDepthMask");
    qglDepthRange        = (void (APIENTRY *)(GLclampd, GLclampd))GPA("glDepthRange");
    qglDisable           = (void (APIENTRY *)(GLenum))GPA("glDisable");
    qglDrawArrays        = (void (APIENTRY *)(GLenum, GLint, GLsizei))GPA("glDrawArrays");
    qglDrawBuffer        = (void (APIENTRY *)(GLenum))GPA("glDrawBuffer");
    qglDrawElements      = (void (APIENTRY *)(GLenum, GLsizei, GLenum, const GLvoid *))GPA("glDrawElements");
    qglEnable            = (void (APIENTRY *)(GLenum))GPA("glEnable");
    qglFinish            = (void (APIENTRY *)(void))GPA("glFinish");
    qglFlush             = (void (APIENTRY *)(void))GPA("glFlush");
    qglFrontFace         = (void (APIENTRY *)(GLenum))GPA("glFrontFace");
    qglGenTextures       = (void (APIENTRY *)(GLsizei, GLuint *))GPA("glGenTextures");
    qglGetBooleanv       = (void (APIENTRY *)(GLenum, GLboolean *))GPA("glGetBooleanv");
    qglGetError          = (GLenum (APIENTRY *)(void))GPA("glGetError");
    qglGetFloatv         = (void (APIENTRY *)(GLenum, GLfloat *))GPA("glGetFloatv");
    qglGetIntegerv       = (void (APIENTRY *)(GLenum, GLint *))GPA("glGetIntegerv");
    qglGetString         = (const GLubyte * (APIENTRY *)(GLenum))GPA("glGetString");
    qglHint              = (void (APIENTRY *)(GLenum, GLenum))GPA("glHint");
    qglIsEnabled         = (GLboolean (APIENTRY *)(GLenum))GPA("glIsEnabled");
    qglIsTexture         = (GLboolean (APIENTRY *)(GLuint))GPA("glIsTexture");
    qglLineWidth         = (void (APIENTRY *)(GLfloat))GPA("glLineWidth");
    qglPixelStoref       = (void (APIENTRY *)(GLenum, GLfloat))GPA("glPixelStoref");
    qglPixelStorei       = (void (APIENTRY *)(GLenum, GLint))GPA("glPixelStorei");
    qglPointSize         = (void (APIENTRY *)(GLfloat))GPA("glPointSize");
    qglPolygonMode       = (void (APIENTRY *)(GLenum, GLenum))GPA("glPolygonMode");
    qglPolygonOffset     = (void (APIENTRY *)(GLfloat, GLfloat))GPA("glPolygonOffset");
    qglReadBuffer        = (void (APIENTRY *)(GLenum))GPA("glReadBuffer");
    qglReadPixels        = (void (APIENTRY *)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, GLvoid *))GPA("glReadPixels");
    qglScissor           = (void (APIENTRY *)(GLint, GLint, GLsizei, GLsizei))GPA("glScissor");
    qglStencilFunc       = (void (APIENTRY *)(GLenum, GLint, GLuint))GPA("glStencilFunc");
    qglStencilMask       = (void (APIENTRY *)(GLuint))GPA("glStencilMask");
    qglStencilOp         = (void (APIENTRY *)(GLenum, GLenum, GLenum))GPA("glStencilOp");
    qglTexImage2D        = (void (APIENTRY *)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const GLvoid *))GPA("glTexImage2D");
    qglTexParameterf     = (void (APIENTRY *)(GLenum, GLenum, GLfloat))GPA("glTexParameterf");
    qglTexParameterfv    = (void (APIENTRY *)(GLenum, GLenum, const GLfloat *))GPA("glTexParameterfv");
    qglTexParameteri     = (void (APIENTRY *)(GLenum, GLenum, GLint))GPA("glTexParameteri");
    qglTexParameteriv    = (void (APIENTRY *)(GLenum, GLenum, const GLint *))GPA("glTexParameteriv");
    qglTexSubImage2D     = (void (APIENTRY *)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const GLvoid *))GPA("glTexSubImage2D");
    qglViewport          = (void (APIENTRY *)(GLint, GLint, GLsizei, GLsizei))GPA("glViewport");

    return true;
}

/* ------------------------------------------------------------------
** QGL_InitExtensions  --  resolve GL 1.2+ function pointers.
** Call this after a GL context has been made current.
** ------------------------------------------------------------------ */
void QGL_InitExtensions(void)
{
    /* GL 1.3 */
    qglActiveTexture = (void (APIENTRY *)(GLenum))GL_GetProc("glActiveTexture");

    /* GL 1.5 */
    qglBindBuffer    = (void (APIENTRY *)(GLenum, GLuint))GL_GetProc("glBindBuffer");
    qglBufferData    = (void (APIENTRY *)(GLenum, GLsizeiptr, const GLvoid *, GLenum))GL_GetProc("glBufferData");
    qglBufferSubData = (void (APIENTRY *)(GLenum, GLintptr, GLsizeiptr, const GLvoid *))GL_GetProc("glBufferSubData");
    qglDeleteBuffers = (void (APIENTRY *)(GLsizei, const GLuint *))GL_GetProc("glDeleteBuffers");
    qglGenBuffers    = (void (APIENTRY *)(GLsizei, GLuint *))GL_GetProc("glGenBuffers");
    qglMapBuffer     = (GLvoid * (APIENTRY *)(GLenum, GLenum))GL_GetProc("glMapBuffer");
    qglUnmapBuffer   = (GLboolean (APIENTRY *)(GLenum))GL_GetProc("glUnmapBuffer");

    /* GL 2.0 */
    qglAttachShader            = (void (APIENTRY *)(GLuint, GLuint))GL_GetProc("glAttachShader");
    qglCompileShader           = (void (APIENTRY *)(GLuint))GL_GetProc("glCompileShader");
    qglCreateProgram           = (GLuint (APIENTRY *)(void))GL_GetProc("glCreateProgram");
    qglCreateShader            = (GLuint (APIENTRY *)(GLenum))GL_GetProc("glCreateShader");
    qglDeleteProgram           = (void (APIENTRY *)(GLuint))GL_GetProc("glDeleteProgram");
    qglDeleteShader            = (void (APIENTRY *)(GLuint))GL_GetProc("glDeleteShader");
    qglDetachShader            = (void (APIENTRY *)(GLuint, GLuint))GL_GetProc("glDetachShader");
    qglDisableVertexAttribArray= (void (APIENTRY *)(GLuint))GL_GetProc("glDisableVertexAttribArray");
    qglEnableVertexAttribArray = (void (APIENTRY *)(GLuint))GL_GetProc("glEnableVertexAttribArray");
    qglGetProgramInfoLog       = (void (APIENTRY *)(GLuint, GLsizei, GLsizei *, GLchar *))GL_GetProc("glGetProgramInfoLog");
    qglGetProgramiv            = (void (APIENTRY *)(GLuint, GLenum, GLint *))GL_GetProc("glGetProgramiv");
    qglGetShaderInfoLog        = (void (APIENTRY *)(GLuint, GLsizei, GLsizei *, GLchar *))GL_GetProc("glGetShaderInfoLog");
    qglGetShaderiv             = (void (APIENTRY *)(GLuint, GLenum, GLint *))GL_GetProc("glGetShaderiv");
    qglGetUniformLocation      = (GLint (APIENTRY *)(GLuint, const GLchar *))GL_GetProc("glGetUniformLocation");
    qglLinkProgram             = (void (APIENTRY *)(GLuint))GL_GetProc("glLinkProgram");
    qglShaderSource            = (void (APIENTRY *)(GLuint, GLsizei, const GLchar * const *, const GLint *))GL_GetProc("glShaderSource");
    qglUniform1f               = (void (APIENTRY *)(GLint, GLfloat))GL_GetProc("glUniform1f");
    qglUniform1fv              = (void (APIENTRY *)(GLint, GLsizei, const GLfloat *))GL_GetProc("glUniform1fv");
    qglUniform1i               = (void (APIENTRY *)(GLint, GLint))GL_GetProc("glUniform1i");
    qglUniform2f               = (void (APIENTRY *)(GLint, GLfloat, GLfloat))GL_GetProc("glUniform2f");
    qglUniform3f               = (void (APIENTRY *)(GLint, GLfloat, GLfloat, GLfloat))GL_GetProc("glUniform3f");
    qglUniform4f               = (void (APIENTRY *)(GLint, GLfloat, GLfloat, GLfloat, GLfloat))GL_GetProc("glUniform4f");
    qglUniform4fv              = (void (APIENTRY *)(GLint, GLsizei, const GLfloat *))GL_GetProc("glUniform4fv");
    qglUniformMatrix4fv        = (void (APIENTRY *)(GLint, GLsizei, GLboolean, const GLfloat *))GL_GetProc("glUniformMatrix4fv");
    qglUseProgram              = (void (APIENTRY *)(GLuint))GL_GetProc("glUseProgram");
    qglVertexAttribPointer     = (void (APIENTRY *)(GLuint, GLint, GLenum, GLboolean, GLsizei, const GLvoid *))GL_GetProc("glVertexAttribPointer");
    qglVertexAttribIPointer    = (void (APIENTRY *)(GLuint, GLint, GLenum, GLsizei, const GLvoid *))GL_GetProc("glVertexAttribIPointer");

    /* GL 3.0 */
    qglBindBufferBase     = (void (APIENTRY *)(GLenum, GLuint, GLuint))GL_GetProc("glBindBufferBase");
    qglBindBufferRange    = (void (APIENTRY *)(GLenum, GLuint, GLuint, GLintptr, GLsizeiptr))GL_GetProc("glBindBufferRange");
    qglBindVertexArray    = (void (APIENTRY *)(GLuint))GL_GetProc("glBindVertexArray");
    qglDeleteVertexArrays = (void (APIENTRY *)(GLsizei, const GLuint *))GL_GetProc("glDeleteVertexArrays");
    qglGenVertexArrays    = (void (APIENTRY *)(GLsizei, GLuint *))GL_GetProc("glGenVertexArrays");
    qglGetStringi         = (const GLubyte * (APIENTRY *)(GLenum, GLuint))GL_GetProc("glGetStringi");
    qglGenerateMipmap     = (void (APIENTRY *)(GLenum))GL_GetProc("glGenerateMipmap");

    /* GL 3.1 */
    qglGetUniformBlockIndex = (GLuint (APIENTRY *)(GLuint, const GLchar *))GL_GetProc("glGetUniformBlockIndex");
    qglUniformBlockBinding  = (void (APIENTRY *)(GLuint, GLuint, GLuint))GL_GetProc("glUniformBlockBinding");

    /* GL 4.3 debug */
    qglDebugMessageCallback = (void (APIENTRY *)(GLDEBUGPROC, const void *))GL_GetProc("glDebugMessageCallback");
    qglDebugMessageControl  = (void (APIENTRY *)(GLenum, GLenum, GLenum, GLsizei, const GLuint *, GLboolean))GL_GetProc("glDebugMessageControl");

    /* GL 4.5 DSA — buffers */
    qglCreateBuffers               = (void (APIENTRY *)(GLsizei, GLuint *))GL_GetProc("glCreateBuffers");
    qglNamedBufferData             = (void (APIENTRY *)(GLuint, GLsizeiptr, const void *, GLenum))GL_GetProc("glNamedBufferData");
    qglNamedBufferSubData          = (void (APIENTRY *)(GLuint, GLintptr, GLsizeiptr, const void *))GL_GetProc("glNamedBufferSubData");
    qglNamedBufferStorage          = (void (APIENTRY *)(GLuint, GLsizeiptr, const void *, GLbitfield))GL_GetProc("glNamedBufferStorage");
    qglMapNamedBuffer              = (GLvoid * (APIENTRY *)(GLuint, GLenum))GL_GetProc("glMapNamedBuffer");
    qglMapNamedBufferRange         = (GLvoid * (APIENTRY *)(GLuint, GLintptr, GLsizeiptr, GLbitfield))GL_GetProc("glMapNamedBufferRange");
    qglUnmapNamedBuffer            = (GLboolean (APIENTRY *)(GLuint))GL_GetProc("glUnmapNamedBuffer");
    qglFlushMappedNamedBufferRange = (void (APIENTRY *)(GLuint, GLintptr, GLsizeiptr))GL_GetProc("glFlushMappedNamedBufferRange");

    /* GL 4.5 DSA — VAOs */
    qglCreateVertexArrays       = (void (APIENTRY *)(GLsizei, GLuint *))GL_GetProc("glCreateVertexArrays");
    qglEnableVertexArrayAttrib  = (void (APIENTRY *)(GLuint, GLuint))GL_GetProc("glEnableVertexArrayAttrib");
    qglDisableVertexArrayAttrib = (void (APIENTRY *)(GLuint, GLuint))GL_GetProc("glDisableVertexArrayAttrib");
    qglVertexArrayVertexBuffer  = (void (APIENTRY *)(GLuint, GLuint, GLuint, GLintptr, GLsizei))GL_GetProc("glVertexArrayVertexBuffer");
    qglVertexArrayAttribBinding = (void (APIENTRY *)(GLuint, GLuint, GLuint))GL_GetProc("glVertexArrayAttribBinding");
    qglVertexArrayAttribFormat  = (void (APIENTRY *)(GLuint, GLuint, GLint, GLenum, GLboolean, GLuint))GL_GetProc("glVertexArrayAttribFormat");
    qglVertexArrayAttribIFormat = (void (APIENTRY *)(GLuint, GLuint, GLint, GLenum, GLuint))GL_GetProc("glVertexArrayAttribIFormat");
    qglVertexArrayElementBuffer = (void (APIENTRY *)(GLuint, GLuint))GL_GetProc("glVertexArrayElementBuffer");
    qglVertexArrayBindingDivisor= (void (APIENTRY *)(GLuint, GLuint, GLuint))GL_GetProc("glVertexArrayBindingDivisor");

    /* GL 4.5 DSA — textures */
    qglCreateTextures        = (void (APIENTRY *)(GLenum, GLsizei, GLuint *))GL_GetProc("glCreateTextures");
    qglTextureStorage2D      = (void (APIENTRY *)(GLuint, GLsizei, GLenum, GLsizei, GLsizei))GL_GetProc("glTextureStorage2D");
    qglTextureSubImage2D     = (void (APIENTRY *)(GLuint, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *))GL_GetProc("glTextureSubImage2D");
    qglTextureParameteri     = (void (APIENTRY *)(GLuint, GLenum, GLint))GL_GetProc("glTextureParameteri");
    qglTextureParameterf     = (void (APIENTRY *)(GLuint, GLenum, GLfloat))GL_GetProc("glTextureParameterf");
    qglGenerateTextureMipmap = (void (APIENTRY *)(GLuint))GL_GetProc("glGenerateTextureMipmap");
    qglBindTextureUnit       = (void (APIENTRY *)(GLuint, GLuint))GL_GetProc("glBindTextureUnit");

    /* WGL extension: swap interval */
    qwglSwapIntervalEXT = (BOOL (WINAPI *)(int))GL_GetProc("wglSwapIntervalEXT");

    ri.Con_Printf(PRINT_ALL, "QGL_InitExtensions: GL 4.5 Core Profile functions loaded\n");
}

void GLimp_EnableLogging( qboolean enable )
{
	/* GL call logging not implemented */
}

void GLimp_LogNewFrame( void )
{
	/* GL call logging not implemented */
}
