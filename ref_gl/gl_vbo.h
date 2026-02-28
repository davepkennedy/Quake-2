#ifndef __GL_VBO_H__
#define __GL_VBO_H__

/* All GL types come via gl_local.h -> qgl.h */

/*
 * 2D ring buffer for UI rendering (sh_draw2d)
 * Vertex: vec2 pos, vec2 uv, vec4 color = 32 bytes
 */
#define DRAW2D_RING_VERTS  (65536)   /* 2MB: 65536 * 32 */

typedef struct {
    float x, y;        /* screen position */
    float s, t;        /* texture UV */
    float r, g, b, a;  /* color */
} draw2d_vert_t;       /* 32 bytes */

/*
 * World VBO vertex layout (interleaved, stride=28)
 * attrib 0: vec3 pos        (offset  0)
 * attrib 1: vec2 diffuseUV  (offset 12)
 * attrib 2: vec2 lightmapUV (offset 20)
 */
typedef struct {
    float x, y, z;
    float s1, t1;   /* diffuse UV */
    float s2, t2;   /* lightmap UV */
} world_vert_t;     /* 28 bytes */

/*
 * Alias model dynamic vertex (per draw-call, CPU lerped)
 * attrib 0: vec3 pos   (offset 0)
 * attrib 2: float light (offset 12) -- note: UV is in a separate static VBO
 */
typedef struct {
    float x, y, z;
    float light;    /* normalized 0..1 lighting */
} alias_pos_t;      /* 16 bytes */

/* alias UV vertex (static, one per index, loaded at model load time) */
typedef struct {
    float s, t;
} alias_uv_t;       /* 8 bytes */

/* -- World VBO -- */
extern GLuint gl_world_vbo;
extern GLuint gl_world_vao;

void GL_BuildWorldVBO(struct model_s *mod);
void GL_FreeWorldVBO(void);

/* -- 2D ring buffer -- */
extern GLuint gl_draw2d_vbo;
extern GLuint gl_draw2d_vao;

void GL_Init2DRingBuffer(void);
void GL_Shutdown2DRingBuffer(void);

/* Reserve N vertices from the ring buffer. Returns pointer to write into.
   Call GL_Flush2D() before binding a new texture if ring is nonempty. */
draw2d_vert_t *GL_Reserve2D(int nverts);
void GL_Flush2D(void);
/* Reset cached 2D texture state so the next draw call rebinds unconditionally.
   Call after the 3D pass to prevent stale texture unit 0 bleeding into HUD. */
void GL_Invalidate2DBatch(void);

/* -- Scratch VBO for dynamic geometry (alias models, sky, particles, beams) -- */
extern GLuint gl_scratch_vbo;
extern GLuint gl_scratch_vao;

void GL_InitScratchVBO(void);
void GL_ShutdownScratchVBO(void);

/* Upload vertices to scratch VBO, return VAO bound */
void GL_UploadScratch(const void *verts, int byte_size);

#endif /* __GL_VBO_H__ */
