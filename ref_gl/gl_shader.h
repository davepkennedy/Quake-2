#ifndef __GL_SHADER_H__
#define __GL_SHADER_H__

/* GL type for function pointers - needs to come after windows.h */
#ifdef _WIN32
#  include <windows.h>
#endif
#include <GL/gl.h>

typedef struct {
    GLuint  prog;        /* GL program object */
    /* per-frame UBO (binding 0) - set once per frame via gl_rmain.c */
    /* per-draw uniforms */
    GLint   u_model;        /* mat4 model matrix */
    GLint   u_color;        /* vec4 solid color */
    GLint   u_alpha;        /* float alpha */
    GLint   u_scroll;       /* float scroll offset for SURF_FLOWING */
    GLint   u_warp;         /* float 0/1 enable warp UV distortion */
    GLint   u_alphatest;    /* float 0/1 enable alpha discard */
    GLint   u_has_texture;  /* float 0/1 for sh_draw2d */
    GLint   u_shadecolor;   /* vec3 for alias model lighting */
    GLint   u_tex;          /* sampler2D unit 0 */
    GLint   u_lm;           /* sampler2D unit 1 (lightmap) */
} gl_shader_t;

/* Shader globals - defined in gl_shader.c */
extern gl_shader_t sh_world;        /* opaque BSP diffuse*lightmap */
extern gl_shader_t sh_world_alpha;  /* translucent + water (warp) surfaces */
extern gl_shader_t sh_alias;        /* MD2 alias models */
extern gl_shader_t sh_sky;          /* sky faces */
extern gl_shader_t sh_draw2d;       /* 2D UI */
extern gl_shader_t sh_particle;     /* particles */
extern gl_shader_t sh_beam;         /* beams, null models, dlight halos */

/* Per-frame UBO - updated once per frame in R_SetupGL / R_SetGL2D */
extern GLuint gl_perframe_ubo;

void GL_InitShaders(void);
void GL_ShutdownShaders(void);
void GL_UseShader(gl_shader_t *sh);
void GL_UpdatePerFrameUBO(const float proj[16], const float view[16],
                          const float vieworg[3], float time, float modulate);
void GL_UpdatePerFrameUBO2D(const float proj[16], float time, float modulate);

#endif /* __GL_SHADER_H__ */
