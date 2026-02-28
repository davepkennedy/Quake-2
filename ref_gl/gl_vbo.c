/*
** gl_vbo.c
**
** OpenGL 4.5 Core Profile VBO/VAO management for Quake 2.
** Provides:
**   - World static VBO (BSP surfaces, triangulated from glpoly_t chains)
**   - 2D ring buffer (persistent mapped, for Draw_* UI calls)
**   - Scratch VBO (stream, for alias models, sky, particles, beams)
*/

#include "gl_local.h"
#include <stddef.h>   /* offsetof */
#include <stdlib.h>   /* malloc, free */
#include <string.h>   /* memcpy */

#ifndef GL_READ_ONLY
#define GL_READ_ONLY 0x88B8
#endif

/* =========================================================================
   World VBO globals
   ========================================================================= */

GLuint gl_world_vbo = 0;
GLuint gl_world_vao = 0;

/* =========================================================================
   GL_BuildWorldVBO
**
** Walks all surfaces of the given world brush model, triangulates each
** convex glpoly_t polygon using a triangle fan, and uploads the result
** as an immutable (or dynamic) vertex buffer.
**
** Each surface gains two fields that callers use for drawing:
**   surf->vbo_first_vertex  - first vertex index in the VBO
**   surf->vbo_vertex_count  - number of vertices to pass to glDrawArrays
**
** Note: msurface_t is extended with vbo_first_vertex / vbo_vertex_count
** in the migration.  If those fields are not yet in the struct this file
** will still compile; the assignments just have to be added to gl_model.h.
   ========================================================================= */

void GL_BuildWorldVBO(model_t *mod)
{
    int          i;
    int          total_verts = 0;
    world_vert_t *verts      = NULL;
    world_vert_t *dst;
    msurface_t   *surf;
    glpoly_t     *poly;

    if (!mod || mod->type != mod_brush) {
        ri.Con_Printf(PRINT_ALL, "GL_BuildWorldVBO: not a brush model\n");
        return;
    }

    /* First pass: count required vertices */
    for (i = 0; i < mod->numsurfaces; i++) {
        surf = &mod->surfaces[i];
        for (poly = surf->polys; poly; poly = poly->chain) {
            int nverts = poly->numverts;
            if (nverts >= 3) {
                /* triangle fan: (nverts-2) triangles, each 3 verts */
                total_verts += (nverts - 2) * 3;
            }
        }
    }

    if (total_verts == 0) {
        ri.Con_Printf(PRINT_ALL, "GL_BuildWorldVBO: no geometry found\n");
        return;
    }

    ri.Con_Printf(PRINT_ALL, "GL_BuildWorldVBO: %d vertices for %d surfaces\n",
                  total_verts, mod->numsurfaces);

    /* Allocate staging buffer */
    verts = (world_vert_t *)malloc(total_verts * sizeof(world_vert_t));
    if (!verts) {
        ri.Con_Printf(PRINT_ALL, "GL_BuildWorldVBO: out of memory\n");
        return;
    }

    dst = verts;

    /* Second pass: triangulate and pack */
    for (i = 0; i < mod->numsurfaces; i++) {
        int surf_vbo_start = (int)(dst - verts);
        int surf_vbo_count = 0;

        surf = &mod->surfaces[i];

        for (poly = surf->polys; poly; poly = poly->chain) {
            int   nverts = poly->numverts;
            int   fan;

            if (nverts < 3)
                continue;

            /* Triangle fan: vert 0 is the hub.
               BSP vertices are already CW from the player's viewpoint,
               matching glCullFace(GL_FRONT)+glFrontFace(GL_CCW). */
            for (fan = 1; fan <= nverts - 2; fan++) {
                int idxs[3];
                int t;
                idxs[0] = 0;
                idxs[1] = fan;
                idxs[2] = fan + 1;

                for (t = 0; t < 3; t++) {
                    float *v = poly->verts[idxs[t]];
                    dst->x  = v[0];
                    dst->y  = v[1];
                    dst->z  = v[2];
                    dst->s1 = v[3];
                    dst->t1 = v[4];
                    dst->s2 = v[5];
                    dst->t2 = v[6];
                    dst++;
                    surf_vbo_count++;
                }
            }
        }

        /*
         * Store per-surface draw range so the renderer can call:
         *   glDrawArrays(GL_TRIANGLES, surf->vbo_first_vertex,
         *                              surf->vbo_vertex_count);
         *
         * These fields must be added to msurface_t in gl_model.h as part
         * of the Core Profile migration.
         */
        surf->vbo_first_vertex = surf_vbo_start;
        surf->vbo_vertex_count = surf_vbo_count;
    }

    /* Upload to GPU */
    glGenBuffers(1, &gl_world_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, gl_world_vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 (GLsizeiptr)(total_verts * (int)sizeof(world_vert_t)),
                 verts,
                 GL_STATIC_DRAW);

    /* Create VAO using traditional binding — bakes the VBO association
       into the VAO so glBindVertexArray(gl_world_vao) at draw time is
       the only call needed. */
    glGenVertexArrays(1, &gl_world_vao);
    glBindVertexArray(gl_world_vao);
    glBindBuffer(GL_ARRAY_BUFFER, gl_world_vbo);

    /* Attrib 0: vec3 position (offset 0) */
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE,
                          (GLsizei)sizeof(world_vert_t),
                          (void *)offsetof(world_vert_t, x));

    /* Attrib 1: vec2 diffuseUV (offset 12) */
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE,
                          (GLsizei)sizeof(world_vert_t),
                          (void *)offsetof(world_vert_t, s1));

    /* Attrib 2: vec2 lightmapUV (offset 20) */
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE,
                          (GLsizei)sizeof(world_vert_t),
                          (void *)offsetof(world_vert_t, s2));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    /* Done - free the CPU staging buffer */
    free(verts);

    ri.Con_Printf(PRINT_ALL,
                  "GL_BuildWorldVBO: uploaded %d verts (%d KB) vbo=%u vao=%u\n",
                  total_verts,
                  (int)(total_verts * sizeof(world_vert_t) / 1024),
                  gl_world_vbo, gl_world_vao);
}

/* =========================================================================
   GL_FreeWorldVBO
   ========================================================================= */

void GL_FreeWorldVBO(void)
{
    if (gl_world_vao) {
        glDeleteVertexArrays(1, &gl_world_vao);
        gl_world_vao = 0;
    }
    if (gl_world_vbo) {
        glDeleteBuffers(1, &gl_world_vbo);
        gl_world_vbo = 0;
    }
}

/* =========================================================================
   2D ring buffer
   ========================================================================= */

GLuint gl_draw2d_vbo = 0;
GLuint gl_draw2d_vao = 0;

static draw2d_vert_t *gl_draw2d_ptr   = NULL; /* persistent mapped pointer */
static int            gl_draw2d_head  = 0;     /* next write position (in verts) */
static int            gl_draw2d_start = 0;     /* start of pending batch */
static int            gl_draw2d_count = 0;     /* verts in pending batch */

void GL_Init2DRingBuffer(void)
{
    GLsizeiptr buf_size = (GLsizeiptr)(DRAW2D_RING_VERTS * (int)sizeof(draw2d_vert_t));
    GLbitfield  flags   = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT |
                          GL_MAP_COHERENT_BIT;

    glCreateBuffers(1, &gl_draw2d_vbo);
    glNamedBufferStorage(gl_draw2d_vbo, buf_size, NULL, flags);

    gl_draw2d_ptr = (draw2d_vert_t *)glMapNamedBufferRange(
        gl_draw2d_vbo, 0, buf_size, flags);

    if (!gl_draw2d_ptr) {
        ri.Con_Printf(PRINT_ALL,
                      "GL_Init2DRingBuffer: persistent map failed\n");
    }

    gl_draw2d_head  = 0;
    gl_draw2d_start = 0;
    gl_draw2d_count = 0;

    /* Create VAO */
    glCreateVertexArrays(1, &gl_draw2d_vao);

    /* Attrib 0: vec2 pos (offset 0) */
    glEnableVertexArrayAttrib(gl_draw2d_vao, 0);
    glVertexArrayAttribFormat(gl_draw2d_vao, 0, 2, GL_FLOAT, GL_FALSE,
                              (GLuint)offsetof(draw2d_vert_t, x));
    glVertexArrayVertexBuffer(gl_draw2d_vao, 0, gl_draw2d_vbo, 0,
                              (GLsizei)sizeof(draw2d_vert_t));
    glVertexArrayAttribBinding(gl_draw2d_vao, 0, 0);

    /* Attrib 1: vec2 uv (offset 8) */
    glEnableVertexArrayAttrib(gl_draw2d_vao, 1);
    glVertexArrayAttribFormat(gl_draw2d_vao, 1, 2, GL_FLOAT, GL_FALSE,
                              (GLuint)offsetof(draw2d_vert_t, s));
    glVertexArrayVertexBuffer(gl_draw2d_vao, 1, gl_draw2d_vbo, 0,
                              (GLsizei)sizeof(draw2d_vert_t));
    glVertexArrayAttribBinding(gl_draw2d_vao, 1, 0);

    /* Attrib 2: vec4 color (offset 16) */
    glEnableVertexArrayAttrib(gl_draw2d_vao, 2);
    glVertexArrayAttribFormat(gl_draw2d_vao, 2, 4, GL_FLOAT, GL_FALSE,
                              (GLuint)offsetof(draw2d_vert_t, r));
    glVertexArrayVertexBuffer(gl_draw2d_vao, 2, gl_draw2d_vbo, 0,
                              (GLsizei)sizeof(draw2d_vert_t));
    glVertexArrayAttribBinding(gl_draw2d_vao, 2, 0);
}

void GL_Shutdown2DRingBuffer(void)
{
    if (gl_draw2d_vbo && gl_draw2d_ptr) {
        glUnmapNamedBuffer(gl_draw2d_vbo);
        gl_draw2d_ptr = NULL;
    }
    if (gl_draw2d_vao) {
        glDeleteVertexArrays(1, &gl_draw2d_vao);
        gl_draw2d_vao = 0;
    }
    if (gl_draw2d_vbo) {
        glDeleteBuffers(1, &gl_draw2d_vbo);
        gl_draw2d_vbo = 0;
    }
    gl_draw2d_head  = 0;
    gl_draw2d_start = 0;
    gl_draw2d_count = 0;
}

draw2d_vert_t *GL_Reserve2D(int nverts)
{
    draw2d_vert_t *p;

    if (!gl_draw2d_ptr)
        return NULL;

    /* Wrap around if we would overflow */
    if (gl_draw2d_head + nverts > DRAW2D_RING_VERTS) {
        /* Flush pending geometry before wrapping */
        GL_Flush2D();
        /* Stall to ensure GPU has finished with the buffer */
        glFinish();
        gl_draw2d_head  = 0;
        gl_draw2d_start = 0;
    }

    p = gl_draw2d_ptr + gl_draw2d_head;
    gl_draw2d_head  += nverts;
    gl_draw2d_count += nverts;

    return p;
}

void GL_Flush2D(void)
{
    if (gl_draw2d_count == 0)
        return;

    glBindVertexArray(gl_draw2d_vao);
    glDrawArrays(GL_TRIANGLES, gl_draw2d_start, gl_draw2d_count);

    gl_draw2d_start += gl_draw2d_count;
    gl_draw2d_count  = 0;
}

/* =========================================================================
   Scratch VBO (1 MB stream buffer for dynamic geometry)
   ========================================================================= */

GLuint gl_scratch_vbo = 0;
GLuint gl_scratch_vao = 0;

#define SCRATCH_VBO_SIZE  (1 * 1024 * 1024)   /* 1 MB */

void GL_InitScratchVBO(void)
{
    glCreateBuffers(1, &gl_scratch_vbo);
    /* Allocate without data; content will be overwritten each draw call */
    glNamedBufferData(gl_scratch_vbo, (GLsizeiptr)SCRATCH_VBO_SIZE,
                      NULL, GL_STREAM_DRAW);

    /*
     * The scratch VAO is intentionally minimal - callers that need
     * a different layout (alias pos+light, beam pos, etc.) bind their
     * own format by calling glVertexArrayAttribFormat on gl_scratch_vao
     * before drawing, or they set up a temporary VAO.  For the common
     * case (world_vert_t compatible) the same layout as the world VAO
     * is used.
     *
     * We set up the scratch VAO with the most common layout:
     *   attrib 0: vec3 pos (offset 0, stride varies per caller)
     * Full layout reconfiguration is expected from the calling code.
     */
    glCreateVertexArrays(1, &gl_scratch_vao);

    /* Attrib 0: vec3 pos at offset 0, stride 12 (will be overridden) */
    glEnableVertexArrayAttrib(gl_scratch_vao, 0);
    glVertexArrayAttribFormat(gl_scratch_vao, 0, 3, GL_FLOAT, GL_FALSE, 0);
    glVertexArrayVertexBuffer(gl_scratch_vao, 0, gl_scratch_vbo, 0, 12);
    glVertexArrayAttribBinding(gl_scratch_vao, 0, 0);
}

void GL_ShutdownScratchVBO(void)
{
    if (gl_scratch_vao) {
        glDeleteVertexArrays(1, &gl_scratch_vao);
        gl_scratch_vao = 0;
    }
    if (gl_scratch_vbo) {
        glDeleteBuffers(1, &gl_scratch_vbo);
        gl_scratch_vbo = 0;
    }
}

void GL_UploadScratch(const void *verts, int byte_size)
{
    if (byte_size <= 0 || !verts)
        return;

    if (byte_size > SCRATCH_VBO_SIZE) {
        ri.Con_Printf(PRINT_ALL,
                      "GL_UploadScratch: upload size %d exceeds scratch buffer (%d)\n",
                      byte_size, SCRATCH_VBO_SIZE);
        byte_size = SCRATCH_VBO_SIZE;
    }

    /* Orphan the old buffer and upload new data (driver will re-allocate) */
    glNamedBufferData(gl_scratch_vbo, (GLsizeiptr)byte_size,
                      verts, GL_STREAM_DRAW);
}
