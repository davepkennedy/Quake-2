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
** gl_rsurf.c - OpenGL 4.5 Core Profile BSP surface rendering
**
** All world/brush-model surfaces are drawn from the static world VBO
** (built by GL_BuildWorldVBO in gl_vbo.c) using sh_world or sh_world_alpha.
**
** Lightmaps are stored in s_lm_tex[0..MAX_LIGHTMAPS-1]:
**   slot 0:     dynamic lightmap atlas (patched at render time for dlights)
**   slots 1..N: static lightmaps packed at map-load time
*/

#include <assert.h>
#include "gl_local.h"

static vec3_t	modelorg;		/* relative to viewpoint */

msurface_t	*r_alpha_surfaces;

#define DYNAMIC_LIGHT_WIDTH  128
#define DYNAMIC_LIGHT_HEIGHT 128

#define LIGHTMAP_BYTES 4

#define	BLOCK_WIDTH		128
#define	BLOCK_HEIGHT	128

#define	MAX_LIGHTMAPS	128

int		c_visible_lightmaps;
int		c_visible_textures;

#define GL_LIGHTMAP_FORMAT GL_RGBA

typedef struct
{
	int				current_lightmap_texture;
	int				allocated[BLOCK_WIDTH];
	byte			lightmap_buffer[4*BLOCK_WIDTH*BLOCK_HEIGHT];
} gllightmapstate_t;

static gllightmapstate_t gl_lms;

/* Actual GL texture objects for all lightmap slots */
static GLuint s_lm_tex[MAX_LIGHTMAPS];

static void		LM_InitBlock( void );
static void		LM_UploadBlock( qboolean dynamic );
static qboolean	LM_AllocBlock (int w, int h, int *x, int *y);

extern void R_SetCacheState( msurface_t *surf );
extern void R_BuildLightMap (msurface_t *surf, byte *dest, int stride);

/*
=============================================================

	BRUSH MODELS

=============================================================
*/

/*
===============
R_TextureAnimation

Returns the proper texture for a given time and base texture
===============
*/
image_t *R_TextureAnimation (mtexinfo_t *tex)
{
	int		c;

	if (!tex->next)
		return tex->image;

	c = currententity->frame % tex->numframes;
	while (c)
	{
		tex = tex->next;
		c--;
	}

	return tex->image;
}

/*
=============================================================

  Dynamic lightmap update

=============================================================
*/

/*
** GL_UpdateDynamicLightmap
**
** Checks if the surface needs a lightmap rebuild due to dynamic lights
** or changed light styles.  If so, rebuilds the lightmap and patches
** the appropriate texture.
**
** Returns the GL texture object ID to bind to texture unit 1.
*/
static GLuint GL_UpdateDynamicLightmap (msurface_t *surf)
{
	int      map;
	int      lmslot = surf->lightmaptexturenum;
	qboolean is_dynamic = false;

	for (map = 0; map < MAXLIGHTMAPS && surf->styles[map] != 255; map++)
	{
		if (r_newrefdef.lightstyles[surf->styles[map]].white != surf->cached_light[map])
			goto dynamic;
	}

	if (surf->dlightframe == r_framecount)
	{
dynamic:
		if (gl_dynamic->value)
		{
			if (!(surf->texinfo->flags & (SURF_SKY|SURF_TRANS33|SURF_TRANS66|SURF_WARP)))
			{
				is_dynamic = true;
			}
		}
	}

	if (is_dynamic)
	{
		unsigned temp[128*128];
		int      smax, tmax;

		smax = (surf->extents[0]>>4)+1;
		tmax = (surf->extents[1]>>4)+1;

		R_BuildLightMap (surf, (void *)temp, smax*4);

		if ((surf->styles[map] >= 32 || surf->styles[map] == 0)
				&& (surf->dlightframe != r_framecount))
		{
			/* Bake the change into the static lightmap texture */
			R_SetCacheState (surf);
			glTextureSubImage2D (s_lm_tex[surf->lightmaptexturenum], 0,
			                     surf->light_s, surf->light_t,
			                     smax, tmax,
			                     GL_LIGHTMAP_FORMAT, GL_UNSIGNED_BYTE, temp);
			lmslot = surf->lightmaptexturenum;
		}
		else
		{
			/* Use the dynamic slot (0) for this frame */
			glTextureSubImage2D (s_lm_tex[0], 0,
			                     surf->light_s, surf->light_t,
			                     smax, tmax,
			                     GL_LIGHTMAP_FORMAT, GL_UNSIGNED_BYTE, temp);
			lmslot = 0;
		}
	}

	return s_lm_tex[lmslot];
}

/*
=============================================================

  GL_RenderSurface — opaque world/brush geometry

=============================================================
*/

/*
** GL_RenderSurface
**
** Renders one opaque BSP surface from the world VBO.
** Caller must: bind gl_world_vao, activate sh_world, set u_model.
*/
static int s_surf_error_reported = 0;
static int s_surf_call_count     = 0; /* total calls to GL_RenderSurface */
static int s_world_diag_done     = 0; /* one-shot traversal diagnostic flag */

static void GL_RenderSurface (msurface_t *surf)
{
	image_t *image;
	GLuint   lm_tex;
	float    scroll = 0.0f;

	s_surf_call_count++;

	if (surf->vbo_vertex_count == 0)
		return;

	c_brush_polys++;

	image  = R_TextureAnimation (surf->texinfo);
	lm_tex = GL_UpdateDynamicLightmap (surf);

	if (surf->texinfo->flags & SURF_FLOWING)
	{
		scroll = -64.0f * ((r_newrefdef.time / 40.0f)
		                  - (int)(r_newrefdef.time / 40.0f));
		if (scroll == 0.0f) scroll = -64.0f;
	}

	glBindTextureUnit (0, (GLuint)image->texnum);
	glBindTextureUnit (1, lm_tex);

	if (sh_world.u_scroll >= 0)
		glUniform1f (sh_world.u_scroll, scroll);

	glDrawArrays (GL_TRIANGLES, surf->vbo_first_vertex, surf->vbo_vertex_count);

	/* One-shot GL error report to help diagnose world rendering issues */
	if (!s_surf_error_reported)
	{
		GLenum err = glGetError();
		if (err != GL_NO_ERROR)
		{
			ri.Con_Printf (PRINT_ALL,
			    "GL_RenderSurface: first error 0x%x after draw "
			    "(vao=%u tex=%d lm=%u first=%d count=%d)\n",
			    err, gl_world_vao, image->texnum, lm_tex,
			    surf->vbo_first_vertex, surf->vbo_vertex_count);
			s_surf_error_reported = 1;
		}
		else
		{
			ri.Con_Printf (PRINT_ALL,
			    "GL_RenderSurface: first surface OK "
			    "(vao=%u tex=%d lm=%u first=%d count=%d)\n",
			    gl_world_vao, image->texnum, lm_tex,
			    surf->vbo_first_vertex, surf->vbo_vertex_count);
			s_surf_error_reported = 1;
		}
	}
}

/*
=============================================================

  Alpha / water surfaces

=============================================================
*/

/*
** GL_RenderAlphaSurface
**
** Renders one alpha or water surface from the world VBO.
** Caller must: bind gl_world_vao, activate sh_world_alpha, set u_model.
*/
static void GL_RenderAlphaSurface (msurface_t *surf)
{
	image_t *image;
	float    alpha  = 1.0f;
	float    warp   = 0.0f;
	float    scroll = 0.0f;

	if (surf->vbo_vertex_count == 0)
		return;

	c_brush_polys++;

	image = surf->texinfo->image;	/* no frame animation on alpha surfs */

	if (surf->texinfo->flags & SURF_TRANS33)
		alpha = 0.33f;
	else if (surf->texinfo->flags & SURF_TRANS66)
		alpha = 0.66f;

	if (surf->flags & SURF_DRAWTURB)
		warp = 1.0f;

	if (surf->texinfo->flags & SURF_FLOWING)
	{
		scroll = -64.0f * ((r_newrefdef.time / 40.0f)
		                  - (int)(r_newrefdef.time / 40.0f));
		if (scroll == 0.0f) scroll = -64.0f;
	}

	glBindTextureUnit (0, (GLuint)image->texnum);

	if (sh_world_alpha.u_warp   >= 0) glUniform1f (sh_world_alpha.u_warp,   warp);
	if (sh_world_alpha.u_alpha  >= 0) glUniform1f (sh_world_alpha.u_alpha,  alpha);
	if (sh_world_alpha.u_scroll >= 0) glUniform1f (sh_world_alpha.u_scroll, scroll);

	glDrawArrays (GL_TRIANGLES, surf->vbo_first_vertex, surf->vbo_vertex_count);
}

/*
================
R_DrawAlphaSurfaces

Draw water surfaces and windows.
The BSP tree is walked front to back, so unwinding the chain
of alpha_surfaces will draw back to front, giving proper ordering.
================
*/
void R_DrawAlphaSurfaces (void)
{
	msurface_t	*s;
	mat4_t		identity;
	GLint		loc;

	if (!r_alpha_surfaces)
		return;

	/* Alpha surfaces are in world space — use identity model matrix */
	Mat4_Identity (identity);
	GL_UseShader (&sh_world_alpha);
	loc = glGetUniformLocation (sh_world_alpha.prog, "u_model");
	if (loc >= 0)
		glUniformMatrix4fv (loc, 1, GL_FALSE, identity);

	glBindVertexArray (gl_world_vao);
	glEnable (GL_BLEND);
	glDepthMask (GL_FALSE);
	glDisable (GL_CULL_FACE);   /* water/glass visible from both sides */

	for (s = r_alpha_surfaces; s; s = s->texturechain)
		GL_RenderAlphaSurface (s);

	if (gl_cull->value)
		glEnable (GL_CULL_FACE);
	glDepthMask (GL_TRUE);
	glDisable (GL_BLEND);

	r_alpha_surfaces = NULL;
}

/*
=================
R_DrawInlineBModel
=================
*/
void R_DrawInlineBModel (void)
{
	int			i, k;
	cplane_t	*pplane;
	float		dot;
	msurface_t	*psurf;
	dlight_t	*lt;
	qboolean	is_translucent;

	/* Calculate dynamic lighting for bmodel */
	if (!gl_flashblend->value)
	{
		lt = r_newrefdef.dlights;
		for (k = 0; k < r_newrefdef.num_dlights; k++, lt++)
			R_MarkLights (lt, 1<<k, currentmodel->nodes + currentmodel->firstnode);
	}

	psurf = &currentmodel->surfaces[currentmodel->firstmodelsurface];
	is_translucent = (currententity->flags & RF_TRANSLUCENT) != 0;

	if (is_translucent)
	{
		glEnable (GL_BLEND);
		glDepthMask (GL_FALSE);
	}

	glBindVertexArray (gl_world_vao);

	for (i = 0; i < currentmodel->nummodelsurfaces; i++, psurf++)
	{
		pplane = psurf->plane;
		dot = DotProduct (modelorg, pplane->normal) - pplane->dist;

		if (((psurf->flags & SURF_PLANEBACK) && (dot < -BACKFACE_EPSILON)) ||
		    (!(psurf->flags & SURF_PLANEBACK) && (dot > BACKFACE_EPSILON)))
		{
			if (psurf->texinfo->flags & SURF_SKY)
			{
				R_AddSkySurface (psurf);
			}
			else if ((psurf->texinfo->flags & (SURF_TRANS33|SURF_TRANS66)) ||
			         (psurf->flags & SURF_DRAWTURB))
			{
				psurf->texturechain = r_alpha_surfaces;
				r_alpha_surfaces = psurf;
			}
			else
			{
				GL_RenderSurface (psurf);
			}
		}
	}

	if (is_translucent)
	{
		glDepthMask (GL_TRUE);
		glDisable (GL_BLEND);
	}
}

/*
=================
R_DrawBrushModel
=================
*/
void R_DrawBrushModel (entity_t *e)
{
	vec3_t		mins, maxs;
	int			i;
	qboolean	rotated;

	if (currentmodel->nummodelsurfaces == 0)
		return;

	currententity = e;

	if (e->angles[0] || e->angles[1] || e->angles[2])
	{
		rotated = true;
		for (i = 0; i < 3; i++)
		{
			mins[i] = e->origin[i] - currentmodel->radius;
			maxs[i] = e->origin[i] + currentmodel->radius;
		}
	}
	else
	{
		rotated = false;
		VectorAdd (e->origin, currentmodel->mins, mins);
		VectorAdd (e->origin, currentmodel->maxs, maxs);
	}

	if (R_CullBox (mins, maxs))
		return;

	VectorSubtract (r_newrefdef.vieworg, e->origin, modelorg);
	if (rotated)
	{
		vec3_t	temp, forward, right, up;
		VectorCopy (modelorg, temp);
		AngleVectors (e->angles, forward, right, up);
		modelorg[0] =  DotProduct (temp, forward);
		modelorg[1] = -DotProduct (temp, right);
		modelorg[2] =  DotProduct (temp, up);
	}

	/* Quake bug compatibility: negate pitch/roll before R_RotateForEntity */
	e->angles[0] = -e->angles[0];
	e->angles[2] = -e->angles[2];

	GL_UseShader (&sh_world);
	R_RotateForEntity (e);

	e->angles[0] = -e->angles[0];
	e->angles[2] = -e->angles[2];

	R_DrawInlineBModel ();
}

/*
=============================================================

	WORLD MODEL

=============================================================
*/

/*
================
R_RecursiveWorldNode
================
*/
void R_RecursiveWorldNode (mnode_t *node)
{
	int			c, side, sidebit;
	cplane_t	*plane;
	msurface_t	*surf, **mark;
	mleaf_t		*pleaf;
	float		dot;

	if (node->contents == CONTENTS_SOLID)
		return;

	if (node->visframe != r_visframecount)
		return;

	if (R_CullBox (node->minmaxs, node->minmaxs+3))
		return;

	/* Leaf node: mark visible surfaces */
	if (node->contents != -1)
	{
		pleaf = (mleaf_t *)node;

		if (r_newrefdef.areabits)
		{
			if (!(r_newrefdef.areabits[pleaf->area>>3] & (1<<(pleaf->area&7))))
				return;
		}

		mark = pleaf->firstmarksurface;
		c    = pleaf->nummarksurfaces;

		while (c--)
		{
			(*mark)->visframe = r_framecount;
			mark++;
		}
		return;
	}

	/* Decision node */
	plane = node->plane;

	switch (plane->type)
	{
	case PLANE_X: dot = modelorg[0] - plane->dist; break;
	case PLANE_Y: dot = modelorg[1] - plane->dist; break;
	case PLANE_Z: dot = modelorg[2] - plane->dist; break;
	default:      dot = DotProduct (modelorg, plane->normal) - plane->dist; break;
	}

	side    = (dot >= 0) ? 0 : 1;
	sidebit = (dot >= 0) ? 0 : SURF_PLANEBACK;

	R_RecursiveWorldNode (node->children[side]);

	for (c = node->numsurfaces, surf = r_worldmodel->surfaces + node->firstsurface;
	     c; c--, surf++)
	{
		if (surf->visframe != r_framecount)
			continue;

		if (surf->texinfo->flags & SURF_SKY)
		{
			/* Sky is one-sided — respect the sidebit */
			if ((surf->flags & SURF_PLANEBACK) != sidebit)
				continue;
			R_AddSkySurface (surf);
		}
		else if ((surf->texinfo->flags & (SURF_TRANS33|SURF_TRANS66)) ||
		         (surf->flags & SURF_DRAWTURB))
		{
			/* Transparent/warp surfaces are visible from both sides —
			   skip the sidebit test so back-facing glass/windows render. */
			surf->texturechain = r_alpha_surfaces;
			r_alpha_surfaces = surf;
		}
		else
		{
			/* Opaque geometry: only draw from the correct side */
			if ((surf->flags & SURF_PLANEBACK) != sidebit)
				continue;
			GL_RenderSurface (surf);
		}
	}

	R_RecursiveWorldNode (node->children[!side]);
}

/*
=============
R_DrawWorld
=============
*/
void R_DrawWorld (void)
{
	entity_t	ent;
	mat4_t		identity;
	GLint		loc;

	if (!r_drawworld->value)
		return;

	if (r_newrefdef.rdflags & RDF_NOWORLDMODEL)
		return;

	currentmodel = r_worldmodel;

	VectorCopy (r_newrefdef.vieworg, modelorg);

	/* Auto-cycle world frame for texture animation */
	memset (&ent, 0, sizeof(ent));
	ent.frame = (int)(r_newrefdef.time*2);
	currententity = &ent;

	R_ClearSkyBox ();

	/* Bind world shader with identity model matrix */
	if (!gl_world_vao)
	{
		ri.Con_Printf (PRINT_ALL, "R_DrawWorld: gl_world_vao is 0, world VBO not built!\n");
		return;
	}
	if (!sh_world.prog)
	{
		ri.Con_Printf (PRINT_ALL, "R_DrawWorld: sh_world.prog is 0, world shader not compiled!\n");
		return;
	}

	GL_UseShader (&sh_world);
	Mat4_Identity (identity);
	loc = glGetUniformLocation (sh_world.prog, "u_model");
	if (loc >= 0)
		glUniformMatrix4fv (loc, 1, GL_FALSE, identity);

	glBindVertexArray (gl_world_vao);

	R_RecursiveWorldNode (r_worldmodel->nodes);

	R_DrawSkyBox ();
}


/*
===============
R_MarkLeaves

Mark the leaves and nodes that are in the PVS for the current
cluster
===============
*/
void R_MarkLeaves (void)
{
	byte	*vis;
	byte	fatvis[MAX_MAP_LEAFS/8];
	mnode_t	*node;
	int		i, c;
	mleaf_t	*leaf;
	int		cluster;

	if (r_oldviewcluster == r_viewcluster && r_oldviewcluster2 == r_viewcluster2
	        && !r_novis->value && r_viewcluster != -1)
		return;

	if (gl_lockpvs->value)
		return;

	r_visframecount++;
	r_oldviewcluster  = r_viewcluster;
	r_oldviewcluster2 = r_viewcluster2;

	if (r_novis->value || r_viewcluster == -1 || !r_worldmodel->vis)
	{
		for (i = 0; i < r_worldmodel->numleafs; i++)
			r_worldmodel->leafs[i].visframe = r_visframecount;
		for (i = 0; i < r_worldmodel->numnodes; i++)
			r_worldmodel->nodes[i].visframe = r_visframecount;
		return;
	}

	vis = Mod_ClusterPVS (r_viewcluster, r_worldmodel);
	if (r_viewcluster2 != r_viewcluster)
	{
		memcpy (fatvis, vis, (r_worldmodel->numleafs+7)/8);
		vis = Mod_ClusterPVS (r_viewcluster2, r_worldmodel);
		c = (r_worldmodel->numleafs+31)/32;
		for (i = 0; i < c; i++)
			((int *)fatvis)[i] |= ((int *)vis)[i];
		vis = fatvis;
	}

	for (i = 0, leaf = r_worldmodel->leafs; i < r_worldmodel->numleafs; i++, leaf++)
	{
		cluster = leaf->cluster;
		if (cluster == -1)
			continue;
		if (vis[cluster>>3] & (1<<(cluster&7)))
		{
			node = (mnode_t *)leaf;
			do
			{
				if (node->visframe == r_visframecount)
					break;
				node->visframe = r_visframecount;
				node = node->parent;
			} while (node);
		}
	}
}


/*
=============================================================================

  LIGHTMAP ALLOCATION

=============================================================================
*/

static void LM_InitBlock( void )
{
	memset( gl_lms.allocated, 0, sizeof( gl_lms.allocated ) );
}

static void LM_UploadBlock( qboolean dynamic )
{
	int texture;
	int height = 0;
	int i;

	if (dynamic)
	{
		texture = 0;
		for (i = 0; i < BLOCK_WIDTH; i++)
		{
			if (gl_lms.allocated[i] > height)
				height = gl_lms.allocated[i];
		}
		if (height == 0) return;

		glTextureSubImage2D (s_lm_tex[texture], 0,
		                     0, 0, BLOCK_WIDTH, height,
		                     GL_LIGHTMAP_FORMAT, GL_UNSIGNED_BYTE,
		                     gl_lms.lightmap_buffer);
	}
	else
	{
		texture = gl_lms.current_lightmap_texture;

		glTextureSubImage2D (s_lm_tex[texture], 0,
		                     0, 0, BLOCK_WIDTH, BLOCK_HEIGHT,
		                     GL_LIGHTMAP_FORMAT, GL_UNSIGNED_BYTE,
		                     gl_lms.lightmap_buffer);

		if (++gl_lms.current_lightmap_texture == MAX_LIGHTMAPS)
			ri.Sys_Error (ERR_DROP, "LM_UploadBlock() - MAX_LIGHTMAPS exceeded\n");
	}
}

/* returns a texture number and the position inside it */
static qboolean LM_AllocBlock (int w, int h, int *x, int *y)
{
	int		i, j;
	int		best, best2;

	best = BLOCK_HEIGHT;

	for (i = 0; i < BLOCK_WIDTH-w; i++)
	{
		best2 = 0;

		for (j = 0; j < w; j++)
		{
			if (gl_lms.allocated[i+j] >= best)
				break;
			if (gl_lms.allocated[i+j] > best2)
				best2 = gl_lms.allocated[i+j];
		}
		if (j == w)
		{
			*x = i;
			*y = best = best2;
		}
	}

	if (best + h > BLOCK_HEIGHT)
		return false;

	for (i = 0; i < w; i++)
		gl_lms.allocated[*x + i] = best + h;

	return true;
}

/*
================
GL_BuildPolygonFromSurface
================
*/
void GL_BuildPolygonFromSurface(msurface_t *fa)
{
	int			i, lindex, lnumverts;
	medge_t		*pedges, *r_pedge;
	int			vertpage;
	float		*vec;
	float		s, t;
	glpoly_t	*poly;
	vec3_t		total;

	pedges    = currentmodel->edges;
	lnumverts = fa->numedges;
	vertpage  = 0;

	VectorClear (total);

	poly = Hunk_Alloc (sizeof(glpoly_t) + (lnumverts-4) * VERTEXSIZE*sizeof(float));
	poly->next   = fa->polys;
	poly->flags  = fa->flags;
	fa->polys    = poly;
	poly->numverts = lnumverts;

	for (i = 0; i < lnumverts; i++)
	{
		lindex = currentmodel->surfedges[fa->firstedge + i];

		if (lindex > 0)
		{
			r_pedge = &pedges[lindex];
			vec = currentmodel->vertexes[r_pedge->v[0]].position;
		}
		else
		{
			r_pedge = &pedges[-lindex];
			vec = currentmodel->vertexes[r_pedge->v[1]].position;
		}

		s = DotProduct (vec, fa->texinfo->vecs[0]) + fa->texinfo->vecs[0][3];
		s /= fa->texinfo->image->width;

		t = DotProduct (vec, fa->texinfo->vecs[1]) + fa->texinfo->vecs[1][3];
		t /= fa->texinfo->image->height;

		VectorAdd (total, vec, total);
		VectorCopy (vec, poly->verts[i]);
		poly->verts[i][3] = s;
		poly->verts[i][4] = t;

		/* lightmap texture coordinates */
		s = DotProduct (vec, fa->texinfo->vecs[0]) + fa->texinfo->vecs[0][3];
		s -= fa->texturemins[0];
		s += fa->light_s*16;
		s += 8;
		s /= BLOCK_WIDTH*16;

		t = DotProduct (vec, fa->texinfo->vecs[1]) + fa->texinfo->vecs[1][3];
		t -= fa->texturemins[1];
		t += fa->light_t*16;
		t += 8;
		t /= BLOCK_HEIGHT*16;

		poly->verts[i][5] = s;
		poly->verts[i][6] = t;
	}

	poly->numverts = lnumverts;
}

/*
========================
GL_CreateSurfaceLightmap
========================
*/
void GL_CreateSurfaceLightmap (msurface_t *surf)
{
	int		smax, tmax;
	byte	*base;

	if (surf->flags & (SURF_DRAWSKY|SURF_DRAWTURB))
		return;

	smax = (surf->extents[0]>>4)+1;
	tmax = (surf->extents[1]>>4)+1;

	if (!LM_AllocBlock (smax, tmax, &surf->light_s, &surf->light_t))
	{
		LM_UploadBlock (false);
		LM_InitBlock ();
		if (!LM_AllocBlock (smax, tmax, &surf->light_s, &surf->light_t))
		{
			ri.Sys_Error (ERR_FATAL,
			    "Consecutive calls to LM_AllocBlock(%d,%d) failed\n", smax, tmax);
		}
	}

	surf->lightmaptexturenum = gl_lms.current_lightmap_texture;

	base = gl_lms.lightmap_buffer;
	base += (surf->light_t * BLOCK_WIDTH + surf->light_s) * LIGHTMAP_BYTES;

	R_SetCacheState (surf);
	R_BuildLightMap (surf, base, BLOCK_WIDTH*LIGHTMAP_BYTES);
}


/*
==================
GL_BeginBuildingLightmaps
==================
*/
void GL_BeginBuildingLightmaps (model_t *m)
{
	static lightstyle_t	lightstyles[MAX_LIGHTSTYLES];
	int				i;

	memset (gl_lms.allocated, 0, sizeof(gl_lms.allocated));

	r_framecount = 1;		/* no dlightcache */

	/*
	** Set up base lightstyles so lightmaps won't need regeneration
	** the first time they're seen.
	*/
	for (i = 0; i < MAX_LIGHTSTYLES; i++)
	{
		lightstyles[i].rgb[0] = 1;
		lightstyles[i].rgb[1] = 1;
		lightstyles[i].rgb[2] = 1;
		lightstyles[i].white  = 3;
	}
	r_newrefdef.lightstyles = lightstyles;

	/* Reset per-session diagnostics */
	s_surf_error_reported = 0;
	s_surf_call_count     = 0;
	s_world_diag_done     = 0;

	/* Free any previously allocated lightmap textures */
	if (s_lm_tex[0])
	{
		glDeleteTextures (MAX_LIGHTMAPS, s_lm_tex);
		memset (s_lm_tex, 0, sizeof(s_lm_tex));
	}

	/* Create all lightmap texture objects with immutable RGBA8 storage */
	glCreateTextures (GL_TEXTURE_2D, MAX_LIGHTMAPS, s_lm_tex);
	for (i = 0; i < MAX_LIGHTMAPS; i++)
	{
		glTextureStorage2D  (s_lm_tex[i], 1, GL_RGBA8, BLOCK_WIDTH, BLOCK_HEIGHT);
		glTextureParameteri (s_lm_tex[i], GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTextureParameteri (s_lm_tex[i], GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	}

	gl_state.lightmap_textures = TEXNUM_LIGHTMAPS;	/* keep for compat */
	gl_lms.current_lightmap_texture = 1;
}

/*
=======================
GL_EndBuildingLightmaps
=======================
*/
void GL_EndBuildingLightmaps (void)
{
	LM_UploadBlock (false);
}
