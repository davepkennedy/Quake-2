/*
** gl_shader.c
**
** OpenGL 4.5 Core Profile GLSL shader management for Quake 2.
** Compiles and links all shader programs, manages the per-frame UBO,
** and provides GL_UseShader / GL_UpdatePerFrameUBO helpers.
*/

#include "gl_local.h"

/* =========================================================================
   Per-frame UBO layout (std140)
   ========================================================================= */

typedef struct {
    float proj[16];      /* mat4 - 64 bytes */
    float view[16];      /* mat4 - 64 bytes */
    float vieworg[4];    /* vec4 - w=0 - 16 bytes */
    float time;          /* float - 4 bytes */
    float modulate;      /* float - 4 bytes */
    float _pad[2];       /* pad to 16-byte alignment - 8 bytes */
} perframe_ubo_t;        /* total: 160 bytes */

/* =========================================================================
   Shader globals
   ========================================================================= */

gl_shader_t sh_world;
gl_shader_t sh_world_alpha;
gl_shader_t sh_alias;
gl_shader_t sh_sky;
gl_shader_t sh_draw2d;
gl_shader_t sh_particle;
gl_shader_t sh_beam;

GLuint gl_perframe_ubo = 0;

/* =========================================================================
   GLSL per-frame UBO block (shared across all shaders that need it)
   ========================================================================= */

#define PERFRAME_UBO_BLOCK \
    "layout(binding=0, std140) uniform PerFrame {\n" \
    "    mat4  u_proj;\n" \
    "    mat4  u_view;\n" \
    "    vec4  u_vieworg;\n" \
    "    float u_time;\n" \
    "    float u_modulate;\n" \
    "};\n"

/* =========================================================================
   sh_world - opaque BSP surfaces with diffuse texture * lightmap
   ========================================================================= */

static const char *s_world_vert =
    "#version 450 core\n"
    PERFRAME_UBO_BLOCK
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec2 a_uv;\n"
    "layout(location=2) in vec2 a_lm;\n"
    "uniform mat4  u_model;\n"
    "uniform float u_scroll;\n"
    "out vec2 v_uv;\n"
    "out vec2 v_lm;\n"
    "void main() {\n"
    "    v_uv = a_uv;\n"
    "    v_uv.s += u_scroll;\n"
    "    v_lm = a_lm;\n"
    "    gl_Position = u_proj * u_view * u_model * vec4(a_pos, 1.0);\n"
    "}\n";

static const char *s_world_frag =
    "#version 450 core\n"
    PERFRAME_UBO_BLOCK
    "uniform sampler2D u_tex;\n"
    "uniform sampler2D u_lm;\n"
    "uniform float u_alphatest;\n"
    "in  vec2 v_uv;\n"
    "in  vec2 v_lm;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "    vec4 diffuse = texture(u_tex, v_uv);\n"
    "    if (diffuse.a < u_alphatest) discard;\n"
    "    vec3 lm = texture(u_lm, v_lm).rgb;\n"
    "    frag_color = vec4(diffuse.rgb * lm * u_modulate, diffuse.a);\n"
    "}\n";

/* =========================================================================
   sh_world_alpha - translucent surfaces + water/warp surfaces
   ========================================================================= */

static const char *s_world_alpha_vert =
    "#version 450 core\n"
    PERFRAME_UBO_BLOCK
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec2 a_uv;\n"
    "layout(location=2) in vec2 a_lm;\n"
    "uniform mat4  u_model;\n"
    "uniform float u_scroll;\n"
    "out vec2 v_uv;\n"
    "out vec2 v_lm;\n"
    "void main() {\n"
    "    v_uv = a_uv;\n"
    "    v_uv.s += u_scroll;\n"
    "    v_lm = a_lm;\n"
    "    gl_Position = u_proj * u_view * u_model * vec4(a_pos, 1.0);\n"
    "}\n";

static const char *s_world_alpha_frag =
    "#version 450 core\n"
    PERFRAME_UBO_BLOCK
    "uniform sampler2D u_tex;\n"
    "uniform sampler2D u_lm;\n"
    "uniform float u_warp;\n"
    "uniform float u_alpha;\n"
    "uniform float u_alphatest;\n"
    "in  vec2 v_uv;\n"
    "in  vec2 v_lm;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "    vec2 uv = v_uv;\n"
    "    if (u_warp > 0.5) {\n"
    "        /* sin-based warp distortion matching Quake 2 water effect */\n"
    "        uv.s += sin(v_uv.t * 0.125 + u_time) * 0.03125;\n"
    "        uv.t += sin(v_uv.s * 0.125 + u_time) * 0.03125;\n"
    "    }\n"
    "    vec4 diffuse = texture(u_tex, uv);\n"
    "    vec4 lm      = texture(u_lm,  v_lm);\n"
    "    if (u_alphatest > 0.5 && diffuse.a < 0.666) discard;\n"
    "    frag_color   = diffuse * lm;\n"
    "    frag_color.a = diffuse.a * u_alpha;\n"
    "}\n";

/* =========================================================================
   sh_alias - MD2 alias models with per-vertex lighting
   ========================================================================= */

static const char *s_alias_vert =
    "#version 450 core\n"
    PERFRAME_UBO_BLOCK
    "layout(location=0) in vec3  a_pos;\n"
    "layout(location=1) in vec2  a_uv;\n"
    "layout(location=2) in float a_light;\n"
    "uniform mat4 u_model;\n"
    "out vec2  v_uv;\n"
    "out float v_light;\n"
    "void main() {\n"
    "    v_uv    = a_uv;\n"
    "    v_light = a_light;\n"
    "    gl_Position = u_proj * u_view * u_model * vec4(a_pos, 1.0);\n"
    "}\n";

static const char *s_alias_frag =
    "#version 450 core\n"
    "uniform sampler2D u_tex;\n"
    "uniform vec3  u_shadecolor;\n"
    "uniform float u_alpha;\n"
    "in  vec2  v_uv;\n"
    "in  float v_light;\n"
    "out vec4  frag_color;\n"
    "void main() {\n"
    "    vec4 t = texture(u_tex, v_uv);\n"
    "    if (t.a < 0.5) discard;\n"
    "    frag_color = vec4(t.rgb * u_shadecolor * v_light, t.a * u_alpha);\n"
    "}\n";

/* =========================================================================
   sh_sky - sky box faces
   ========================================================================= */

static const char *s_sky_vert =
    "#version 450 core\n"
    PERFRAME_UBO_BLOCK
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec2 a_uv;\n"
    "uniform mat4 u_model;\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "    v_uv = a_uv;\n"
    "    gl_Position = u_proj * u_view * u_model * vec4(a_pos, 1.0);\n"
    "}\n";

static const char *s_sky_frag =
    "#version 450 core\n"
    "uniform sampler2D u_tex;\n"
    "in  vec2 v_uv;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "    frag_color = texture(u_tex, v_uv);\n"
    "}\n";

/* =========================================================================
   sh_draw2d - 2D UI rendering
   ========================================================================= */

static const char *s_draw2d_vert =
    "#version 450 core\n"
    "layout(binding=0, std140) uniform PerFrame {\n"
    "    mat4  u_proj;\n"
    "    mat4  u_view;\n"
    "    vec4  u_vieworg;\n"
    "    float u_time;\n"
    "    float u_modulate;\n"
    "};\n"
    "layout(location=0) in vec2 a_pos;\n"
    "layout(location=1) in vec2 a_uv;\n"
    "layout(location=2) in vec4 a_color;\n"
    "out vec2 v_uv;\n"
    "out vec4 v_color;\n"
    "void main() {\n"
    "    v_uv    = a_uv;\n"
    "    v_color = a_color;\n"
    "    gl_Position = u_proj * vec4(a_pos, 0.0, 1.0);\n"
    "}\n";

static const char *s_draw2d_frag =
    "#version 450 core\n"
    "uniform sampler2D u_tex;\n"
    "uniform float u_has_texture;\n"
    "in  vec2 v_uv;\n"
    "in  vec4 v_color;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "    if (u_has_texture > 0.5) {\n"
    "        vec4 t = texture(u_tex, v_uv);\n"
    "        frag_color = t * v_color;\n"
    "        if (frag_color.a < 0.5) discard;\n"
    "    } else {\n"
    "        frag_color = v_color;\n"
    "    }\n"
    "}\n";

/* =========================================================================
   sh_particle - point sprite particles
   ========================================================================= */

static const char *s_particle_vert =
    "#version 450 core\n"
    PERFRAME_UBO_BLOCK
    "layout(location=0) in vec3 a_pos;\n"
    "layout(location=1) in vec4 a_color;\n"
    "uniform mat4 u_model;\n"
    "out vec4 v_color;\n"
    "void main() {\n"
    "    v_color      = a_color;\n"
    "    gl_PointSize = 4.0;\n"
    "    gl_Position  = u_proj * u_view * u_model * vec4(a_pos, 1.0);\n"
    "}\n";

static const char *s_particle_frag =
    "#version 450 core\n"
    "in  vec4 v_color;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "    float dist  = length(gl_PointCoord - vec2(0.5));\n"
    "    float alpha = 1.0 - smoothstep(0.3, 0.5, dist);\n"
    "    if (alpha < 0.01) discard;\n"
    "    frag_color  = vec4(v_color.rgb, v_color.a * alpha);\n"
    "}\n";

/* =========================================================================
   sh_beam - beams, null models, dlight halos (solid color geometry)
   ========================================================================= */

static const char *s_beam_vert =
    "#version 450 core\n"
    PERFRAME_UBO_BLOCK
    "layout(location=0) in vec3 a_pos;\n"
    "uniform mat4 u_model;\n"
    "uniform vec4 u_color;\n"
    "out vec4 v_color;\n"
    "void main() {\n"
    "    v_color = u_color;\n"
    "    gl_Position = u_proj * u_view * u_model * vec4(a_pos, 1.0);\n"
    "}\n";

static const char *s_beam_frag =
    "#version 450 core\n"
    "in  vec4 v_color;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "    frag_color = v_color;\n"
    "}\n";

/* =========================================================================
   Compile / link helpers
   ========================================================================= */

static GLuint compile_shader(GLenum type, const char *src)
{
    GLuint s;
    GLint  ok;
    GLint  log_len;

    s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);

    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char buf[4096];
        glGetShaderiv(s, GL_INFO_LOG_LENGTH, &log_len);
        if (log_len > 0 && log_len < (GLint)sizeof(buf)) {
            glGetShaderInfoLog(s, sizeof(buf), NULL, buf);
            ri.Con_Printf(PRINT_ALL, "GL shader compile error:\n%s\n", buf);
        } else {
            ri.Con_Printf(PRINT_ALL, "GL shader compile error (no log)\n");
        }
    }

    return s;
}

static GLuint link_program(const char *vert_src, const char *frag_src)
{
    GLuint vs, fs, prog;
    GLint  ok;
    GLint  log_len;

    vs   = compile_shader(GL_VERTEX_SHADER,   vert_src);
    fs   = compile_shader(GL_FRAGMENT_SHADER, frag_src);
    prog = glCreateProgram();

    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);

    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char buf[4096];
        glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &log_len);
        if (log_len > 0 && log_len < (GLint)sizeof(buf)) {
            glGetProgramInfoLog(prog, sizeof(buf), NULL, buf);
            ri.Con_Printf(PRINT_ALL, "GL program link error:\n%s\n", buf);
        } else {
            ri.Con_Printf(PRINT_ALL, "GL program link error (no log)\n");
        }
    }

    /* Shaders are no longer needed once linked */
    glDeleteShader(vs);
    glDeleteShader(fs);

    return prog;
}

/* =========================================================================
   init_shader_uniforms - cache all uniform locations for a shader
   ========================================================================= */

static void init_shader_uniforms(gl_shader_t *sh)
{
    GLuint p = sh->prog;

    sh->u_model       = glGetUniformLocation(p, "u_model");
    sh->u_color       = glGetUniformLocation(p, "u_color");
    sh->u_alpha       = glGetUniformLocation(p, "u_alpha");
    sh->u_scroll      = glGetUniformLocation(p, "u_scroll");
    sh->u_warp        = glGetUniformLocation(p, "u_warp");
    sh->u_alphatest   = glGetUniformLocation(p, "u_alphatest");
    sh->u_has_texture = glGetUniformLocation(p, "u_has_texture");
    sh->u_shadecolor  = glGetUniformLocation(p, "u_shadecolor");
    sh->u_tex         = glGetUniformLocation(p, "u_tex");
    sh->u_lm          = glGetUniformLocation(p, "u_lm");
}

/* =========================================================================
   GL_InitShaders
   ========================================================================= */

void GL_InitShaders(void)
{
    ri.Con_Printf(PRINT_ALL, "GL_InitShaders: compiling GLSL programs...\n");

    /* -- Per-frame UBO -------------------------------------------------- */
    glCreateBuffers(1, &gl_perframe_ubo);
    glNamedBufferData(gl_perframe_ubo, sizeof(perframe_ubo_t), NULL,
                      GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, gl_perframe_ubo);

    /* -- Compile all programs ------------------------------------------- */

    /* sh_world */
    sh_world.prog = link_program(s_world_vert, s_world_frag);
    init_shader_uniforms(&sh_world);
    glUseProgram(sh_world.prog);
    if (sh_world.u_tex >= 0) glUniform1i(sh_world.u_tex, 0);
    if (sh_world.u_lm  >= 0) glUniform1i(sh_world.u_lm,  1);

    /* sh_world_alpha */
    sh_world_alpha.prog = link_program(s_world_alpha_vert, s_world_alpha_frag);
    init_shader_uniforms(&sh_world_alpha);
    glUseProgram(sh_world_alpha.prog);
    if (sh_world_alpha.u_tex >= 0) glUniform1i(sh_world_alpha.u_tex, 0);
    if (sh_world_alpha.u_lm  >= 0) glUniform1i(sh_world_alpha.u_lm,  1);

    /* sh_alias */
    sh_alias.prog = link_program(s_alias_vert, s_alias_frag);
    init_shader_uniforms(&sh_alias);
    glUseProgram(sh_alias.prog);
    if (sh_alias.u_tex >= 0) glUniform1i(sh_alias.u_tex, 0);

    /* sh_sky */
    sh_sky.prog = link_program(s_sky_vert, s_sky_frag);
    init_shader_uniforms(&sh_sky);
    glUseProgram(sh_sky.prog);
    if (sh_sky.u_tex >= 0) glUniform1i(sh_sky.u_tex, 0);

    /* sh_draw2d */
    sh_draw2d.prog = link_program(s_draw2d_vert, s_draw2d_frag);
    init_shader_uniforms(&sh_draw2d);
    glUseProgram(sh_draw2d.prog);
    if (sh_draw2d.u_tex >= 0) glUniform1i(sh_draw2d.u_tex, 0);

    /* sh_particle */
    sh_particle.prog = link_program(s_particle_vert, s_particle_frag);
    init_shader_uniforms(&sh_particle);

    /* sh_beam */
    sh_beam.prog = link_program(s_beam_vert, s_beam_frag);
    init_shader_uniforms(&sh_beam);

    /* Leave no program active */
    glUseProgram(0);

    ri.Con_Printf(PRINT_ALL, "GL_InitShaders: done.\n");
}

/* =========================================================================
   GL_ShutdownShaders
   ========================================================================= */

void GL_ShutdownShaders(void)
{
    glDeleteProgram(sh_world.prog);
    glDeleteProgram(sh_world_alpha.prog);
    glDeleteProgram(sh_alias.prog);
    glDeleteProgram(sh_sky.prog);
    glDeleteProgram(sh_draw2d.prog);
    glDeleteProgram(sh_particle.prog);
    glDeleteProgram(sh_beam.prog);

    if (gl_perframe_ubo) {
        glDeleteBuffers(1, &gl_perframe_ubo);
        gl_perframe_ubo = 0;
    }
}

/* =========================================================================
   GL_UseShader
   ========================================================================= */

void GL_UseShader(gl_shader_t *sh)
{
    GLuint prog = sh ? sh->prog : 0;
    gl_state.current_program = prog;
    glUseProgram(prog);
}

/* =========================================================================
   GL_UpdatePerFrameUBO  (3D world frame)
   ========================================================================= */

void GL_UpdatePerFrameUBO(const float proj[16], const float view[16],
                           const float vieworg[3], float time, float modulate)
{
    perframe_ubo_t ubo;

    memcpy(ubo.proj,    proj, 16 * sizeof(float));
    memcpy(ubo.view,    view, 16 * sizeof(float));
    ubo.vieworg[0] = vieworg[0];
    ubo.vieworg[1] = vieworg[1];
    ubo.vieworg[2] = vieworg[2];
    ubo.vieworg[3] = 0.0f;
    ubo.time       = time;
    ubo.modulate   = modulate;
    ubo._pad[0]    = 0.0f;
    ubo._pad[1]    = 0.0f;

    glNamedBufferSubData(gl_perframe_ubo, 0, sizeof(perframe_ubo_t), &ubo);
}

/* =========================================================================
   GL_UpdatePerFrameUBO2D  (2D orthographic frame - no view matrix needed)
   ========================================================================= */

void GL_UpdatePerFrameUBO2D(const float proj[16], float time, float modulate)
{
    perframe_ubo_t ubo;
    float identity[16] = {
        1,0,0,0,
        0,1,0,0,
        0,0,1,0,
        0,0,0,1
    };

    memcpy(ubo.proj,    proj,     16 * sizeof(float));
    memcpy(ubo.view,    identity, 16 * sizeof(float));
    ubo.vieworg[0] = 0.0f;
    ubo.vieworg[1] = 0.0f;
    ubo.vieworg[2] = 0.0f;
    ubo.vieworg[3] = 0.0f;
    ubo.time       = time;
    ubo.modulate   = modulate;
    ubo._pad[0]    = 0.0f;
    ubo._pad[1]    = 0.0f;

    glNamedBufferSubData(gl_perframe_ubo, 0, sizeof(perframe_ubo_t), &ubo);
}
