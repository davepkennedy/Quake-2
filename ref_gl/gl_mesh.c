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
** gl_mesh.c - OpenGL 4.5 Core Profile MD2 alias model rendering
**
** GL_BuildAliasVBOs  (called once from Mod_LoadAliasModel):
**   Walks ofs_glcmds, flattens GL_TRIANGLE_STRIP/FAN to GL_TRIANGLES.
**   Uploads per-flat-vertex UVs into alias_uv_vbo.
**   Stores flat vertex count in alias_num_indices.
**
** GL_DrawAliasFrameLerp:
**   CPU-lerps model vertices (GL_LerpVerts, unchanged).
**   Expands to flat alias_pos_t array (vec3 pos + float light), one entry
**   per flat triangle vertex.  Uploads to scratch VBO.  Configures scratch
**   VAO with pos+light from VBO0 and UVs from alias_uv_vbo on VBO binding 1.
**   Calls glDrawArrays(GL_TRIANGLES).
**
** R_DrawAliasModel:
**   Handles lighting, entity transform, skin selection, blend state.
**   Uses sh_alias for normal draws, sh_beam for power-suit shells.
**   Left-hand weapon is mirrored by negating row 0 of the projection matrix
**   and re-uploading the per-frame UBO.
*/

#include "gl_local.h"
#include <stdlib.h>   /* malloc, free */

/*
=============================================================

  NORMAL / SHADING TABLES

=============================================================
*/

#define NUMVERTEXNORMALS	162

float	r_avertexnormals[NUMVERTEXNORMALS][3] = {
#include "anorms.h"
};

typedef float vec4_t[4];

static	vec4_t	s_lerped[MAX_VERTS];	/* CPU-lerped model vertices (padded for SIMD) */

vec3_t	shadevector;
float	shadelight[3];

/* precalculated dot products for quantized angles */
#define SHADEDOT_QUANT 16
float	r_avertexnormal_dots[SHADEDOT_QUANT][256] =
#include "anormtab.h"
;

float	*shadedots = r_avertexnormal_dots[0];

/* Upper bound on flat triangle vertices for any MD2 model.
   MD2 max is 4096 triangles, so 4096*3 = 12288 flat verts. */
#define ALIAS_MAX_FLAT	12288

/* Static buffers to avoid large stack allocations in hot path */
static alias_pos_t	s_alias_pos[ALIAS_MAX_FLAT];  /* draw-time expanded positions */
static alias_pos_t	s_tmp_pos[MAX_VERTS];          /* one strip/fan of positions */
static alias_uv_t	s_tmp_uv[MAX_VERTS];           /* one strip/fan of UVs (load time) */


/*
=============================================================

  GL_LerpVerts  (unchanged from original)

=============================================================
*/
void GL_LerpVerts( int nverts, dtrivertx_t *v, dtrivertx_t *ov, dtrivertx_t *verts, float *lerp, float move[3], float frontv[3], float backv[3] )
{
	int i;

	if ( currententity->flags & ( RF_SHELL_RED | RF_SHELL_GREEN | RF_SHELL_BLUE | RF_SHELL_DOUBLE | RF_SHELL_HALF_DAM) )
	{
		for (i=0 ; i < nverts; i++, v++, ov++, lerp+=4 )
		{
			float *normal = r_avertexnormals[verts[i].lightnormalindex];

			lerp[0] = move[0] + ov->v[0]*backv[0] + v->v[0]*frontv[0] + normal[0] * POWERSUIT_SCALE;
			lerp[1] = move[1] + ov->v[1]*backv[1] + v->v[1]*frontv[1] + normal[1] * POWERSUIT_SCALE;
			lerp[2] = move[2] + ov->v[2]*backv[2] + v->v[2]*frontv[2] + normal[2] * POWERSUIT_SCALE;
		}
	}
	else
	{
		for (i=0 ; i < nverts; i++, v++, ov++, lerp+=4)
		{
			lerp[0] = move[0] + ov->v[0]*backv[0] + v->v[0]*frontv[0];
			lerp[1] = move[1] + ov->v[1]*backv[1] + v->v[1]*frontv[1];
			lerp[2] = move[2] + ov->v[2]*backv[2] + v->v[2]*frontv[2];
		}
	}
}


/*
=============================================================

  GL_BuildAliasVBOs

  Called once from Mod_LoadAliasModel.  Walks ofs_glcmds and converts all
  GL_TRIANGLE_STRIP and GL_TRIANGLE_FAN runs to flat GL_TRIANGLES.

  Builds:
    mod->alias_uv_vbo     - per-flat-vertex UV pairs (alias_uv_t, static)
    mod->alias_num_indices - total flat vertex count (== triangle count * 3)
    mod->alias_ibo         - not used (zero)

=============================================================
*/
void GL_BuildAliasVBOs (model_t *mod)
{
	dmdl_t     *paliashdr = (dmdl_t *)mod->extradata;
	int        *order;
	int         count, n, i;
	int         total_verts = 0;
	alias_uv_t *uvbuf, *dst;

	mod->alias_uv_vbo      = 0;
	mod->alias_ibo         = 0;
	mod->alias_num_indices = 0;

	/* --- First pass: count flat vertices --- */
	order = (int *)((byte *)paliashdr + paliashdr->ofs_glcmds);
	while ((count = *order++) != 0)
	{
		n = (count < 0) ? -count : count;
		if (n >= 3)
			total_verts += (n - 2) * 3;
		order += n * 3;
	}

	if (total_verts <= 0 || total_verts > ALIAS_MAX_FLAT)
	{
		ri.Con_Printf(PRINT_ALL, "GL_BuildAliasVBOs: %s bad vertex count %d\n",
		              mod->name, total_verts);
		return;
	}

	uvbuf = (alias_uv_t *)malloc(total_verts * sizeof(alias_uv_t));
	if (!uvbuf)
	{
		ri.Con_Printf(PRINT_ALL, "GL_BuildAliasVBOs: out of memory\n");
		return;
	}

	/* --- Second pass: expand strips/fans to flat triangles --- */
	order = (int *)((byte *)paliashdr + paliashdr->ofs_glcmds);
	dst   = uvbuf;

	while ((count = *order++) != 0)
	{
		qboolean is_fan;

		if (count < 0) { is_fan = true;  n = -count; }
		else           { is_fan = false; n =  count; }

		/* Read UVs for this run (each entry is s, t, vert_index) */
		for (i = 0; i < n; i++)
		{
			s_tmp_uv[i].s = ((float *)order)[0];
			s_tmp_uv[i].t = ((float *)order)[1];
			order += 3;
		}

		/* Emit triangles preserving winding */
		if (is_fan)
		{
			/* fan: (0,1,2), (0,2,3), ... */
			for (i = 0; i < n - 2; i++)
			{
				*dst++ = s_tmp_uv[0];
				*dst++ = s_tmp_uv[i + 1];
				*dst++ = s_tmp_uv[i + 2];
			}
		}
		else
		{
			/* strip: swap first two verts on odd triangles to preserve winding */
			for (i = 0; i < n - 2; i++)
			{
				if (i & 1)
				{
					*dst++ = s_tmp_uv[i + 1];
					*dst++ = s_tmp_uv[i];
					*dst++ = s_tmp_uv[i + 2];
				}
				else
				{
					*dst++ = s_tmp_uv[i];
					*dst++ = s_tmp_uv[i + 1];
					*dst++ = s_tmp_uv[i + 2];
				}
			}
		}
	}

	glCreateBuffers(1, &mod->alias_uv_vbo);
	glNamedBufferData(mod->alias_uv_vbo,
	                  (GLsizeiptr)(total_verts * (int)sizeof(alias_uv_t)),
	                  uvbuf,
	                  GL_STATIC_DRAW);

	free(uvbuf);

	mod->alias_num_indices = total_verts;
}


/*
=============
GL_DrawAliasFrameLerp

Expands CPU-lerped vertices to flat GL_TRIANGLES order matching the UV VBO
built at load time, uploads to the scratch VBO, configures the scratch VAO,
and calls glDrawArrays.
=============
*/
static void GL_DrawAliasFrameLerp (dmdl_t *paliashdr, float backlerp)
{
	daliasframe_t	*frame, *oldframe;
	dtrivertx_t		*v, *ov, *verts;
	int				*order;
	float			 frontlerp;
	vec3_t			 move, delta, vectors[3];
	vec3_t			 frontv, backv;
	int				 i, count, n;
	qboolean		 is_fan, is_shell;
	float			 light[MAX_VERTS];   /* per-model-vertex light scalar */
	alias_pos_t		*dst;
	int				 total;

	frame = (daliasframe_t *)((byte *)paliashdr + paliashdr->ofs_frames
		+ currententity->frame * paliashdr->framesize);
	verts = v = frame->verts;

	oldframe = (daliasframe_t *)((byte *)paliashdr + paliashdr->ofs_frames
		+ currententity->oldframe * paliashdr->framesize);
	ov = oldframe->verts;

	frontlerp = 1.0f - backlerp;

	/* Delta translation between frames */
	VectorSubtract(currententity->oldorigin, currententity->origin, delta);
	AngleVectors(currententity->angles, vectors[0], vectors[1], vectors[2]);

	move[0] =  DotProduct(delta, vectors[0]);   /* forward */
	move[1] = -DotProduct(delta, vectors[1]);   /* left    */
	move[2] =  DotProduct(delta, vectors[2]);   /* up      */

	VectorAdd(move, oldframe->translate, move);

	for (i = 0; i < 3; i++)
	{
		move[i]   = backlerp  * move[i]              + frontlerp * frame->translate[i];
		frontv[i] = frontlerp * frame->scale[i];
		backv[i]  = backlerp  * oldframe->scale[i];
	}

	GL_LerpVerts(paliashdr->num_xyz, v, ov, verts, s_lerped[0], move, frontv, backv);

	is_shell = (currententity->flags & (RF_SHELL_RED | RF_SHELL_GREEN | RF_SHELL_BLUE |
	                                    RF_SHELL_DOUBLE | RF_SHELL_HALF_DAM)) != 0;

	/* Build per-model-vertex light table */
	for (i = 0; i < paliashdr->num_xyz; i++)
		light[i] = shadedots[verts[i].lightnormalindex];

	/* --- Expand glcmds to flat GL_TRIANGLES in s_alias_pos --- */
	order = (int *)((byte *)paliashdr + paliashdr->ofs_glcmds);
	dst   = s_alias_pos;
	total = 0;

	while ((count = *order++) != 0)
	{
		if (count < 0) { is_fan = true;  n = -count; }
		else           { is_fan = false; n =  count;  }

		/* Collect this strip/fan into temp array */
		for (i = 0; i < n; i++)
		{
			int vi = order[2];
			s_tmp_pos[i].x     = s_lerped[vi][0];
			s_tmp_pos[i].y     = s_lerped[vi][1];
			s_tmp_pos[i].z     = s_lerped[vi][2];
			s_tmp_pos[i].light = light[vi];
			order += 3;
		}

		/* Emit triangles matching winding from GL_BuildAliasVBOs */
		if (is_fan)
		{
			for (i = 0; i < n - 2; i++)
			{
				*dst++ = s_tmp_pos[0];
				*dst++ = s_tmp_pos[i + 1];
				*dst++ = s_tmp_pos[i + 2];
			}
		}
		else
		{
			for (i = 0; i < n - 2; i++)
			{
				if (i & 1)
				{
					*dst++ = s_tmp_pos[i + 1];
					*dst++ = s_tmp_pos[i];
					*dst++ = s_tmp_pos[i + 2];
				}
				else
				{
					*dst++ = s_tmp_pos[i];
					*dst++ = s_tmp_pos[i + 1];
					*dst++ = s_tmp_pos[i + 2];
				}
			}
		}
		total += (n - 2) * 3;
	}

	/* One-shot diagnostic: verify per-vertex light values */
	{
		static int s_lerp_diag_done = 0;
		if (!s_lerp_diag_done && total > 0)
		{
			s_lerp_diag_done = 1;
			ri.Con_Printf(PRINT_ALL,
			    "GL_DrawAliasFrameLerp: total=%d "
			    "v[0].light=%.3f pos=(%.1f,%.1f,%.1f)\n",
			    total,
			    s_alias_pos[0].light,
			    s_alias_pos[0].x, s_alias_pos[0].y, s_alias_pos[0].z);
		}
	}

	/* Upload positions to scratch VBO */
	GL_UploadScratch(s_alias_pos, total * (int)sizeof(alias_pos_t));

	/* --- Configure scratch VAO for alias model layout ---
	**
	** Binding 0: scratch VBO, stride = sizeof(alias_pos_t) = 16
	**   attrib 0: vec3  pos   at offset  0
	**   attrib 2: float light at offset 12
	**
	** Binding 1: alias_uv_vbo, stride = sizeof(alias_uv_t) = 8
	**   attrib 1: vec2 uv at offset 0
	*/

	/* Binding 0 — dynamic positions */
	glVertexArrayVertexBuffer(gl_scratch_vao, 0, gl_scratch_vbo, 0,
	                          (GLsizei)sizeof(alias_pos_t));

	glEnableVertexArrayAttrib(gl_scratch_vao, 0);
	glVertexArrayAttribFormat(gl_scratch_vao, 0, 3, GL_FLOAT, GL_FALSE, 0);
	glVertexArrayAttribBinding(gl_scratch_vao, 0, 0);

	if (!is_shell)
	{
		/* Attrib 2: float light (sh_alias uses a_light at location 2) */
		glEnableVertexArrayAttrib(gl_scratch_vao, 2);
		glVertexArrayAttribFormat(gl_scratch_vao, 2, 1, GL_FLOAT, GL_FALSE, 12);
		glVertexArrayAttribBinding(gl_scratch_vao, 2, 0);

		/* Binding 1 — static UV from model */
		glVertexArrayVertexBuffer(gl_scratch_vao, 1, currentmodel->alias_uv_vbo, 0,
		                          (GLsizei)sizeof(alias_uv_t));
		glEnableVertexArrayAttrib(gl_scratch_vao, 1);
		glVertexArrayAttribFormat(gl_scratch_vao, 1, 2, GL_FLOAT, GL_FALSE, 0);
		glVertexArrayAttribBinding(gl_scratch_vao, 1, 1);
	}

	glBindVertexArray(gl_scratch_vao);
	glDrawArrays(GL_TRIANGLES, 0, total);

	/* Disable attribs 1 and 2 so they don't bleed into subsequent draws */
	glDisableVertexArrayAttrib(gl_scratch_vao, 1);
	glDisableVertexArrayAttrib(gl_scratch_vao, 2);
}


/*
** R_CullAliasModel  (unchanged — no deprecated GL)
*/
static qboolean R_CullAliasModel( vec3_t bbox[8], entity_t *e )
{
	int i;
	vec3_t		mins, maxs;
	dmdl_t		*paliashdr;
	vec3_t		vectors[3];
	vec3_t		thismins, oldmins, thismaxs, oldmaxs;
	daliasframe_t *pframe, *poldframe;
	vec3_t angles;

	paliashdr = (dmdl_t *)currentmodel->extradata;

	if ( ( e->frame >= paliashdr->num_frames ) || ( e->frame < 0 ) )
	{
		ri.Con_Printf (PRINT_ALL, "R_CullAliasModel %s: no such frame %d\n",
			currentmodel->name, e->frame);
		e->frame = 0;
	}
	if ( ( e->oldframe >= paliashdr->num_frames ) || ( e->oldframe < 0 ) )
	{
		ri.Con_Printf (PRINT_ALL, "R_CullAliasModel %s: no such oldframe %d\n",
			currentmodel->name, e->oldframe);
		e->oldframe = 0;
	}

	pframe = ( daliasframe_t * ) ( ( byte * ) paliashdr +
		                              paliashdr->ofs_frames +
									  e->frame * paliashdr->framesize);

	poldframe = ( daliasframe_t * ) ( ( byte * ) paliashdr +
		                              paliashdr->ofs_frames +
									  e->oldframe * paliashdr->framesize);

	/*
	** compute axially aligned mins and maxs
	*/
	if ( pframe == poldframe )
	{
		for ( i = 0; i < 3; i++ )
		{
			mins[i] = pframe->translate[i];
			maxs[i] = mins[i] + pframe->scale[i]*255;
		}
	}
	else
	{
		for ( i = 0; i < 3; i++ )
		{
			thismins[i] = pframe->translate[i];
			thismaxs[i] = thismins[i] + pframe->scale[i]*255;

			oldmins[i]  = poldframe->translate[i];
			oldmaxs[i]  = oldmins[i] + poldframe->scale[i]*255;

			if ( thismins[i] < oldmins[i] )
				mins[i] = thismins[i];
			else
				mins[i] = oldmins[i];

			if ( thismaxs[i] > oldmaxs[i] )
				maxs[i] = thismaxs[i];
			else
				maxs[i] = oldmaxs[i];
		}
	}

	/*
	** compute a full bounding box
	*/
	for ( i = 0; i < 8; i++ )
	{
		vec3_t   tmp;

		if ( i & 1 )
			tmp[0] = mins[0];
		else
			tmp[0] = maxs[0];

		if ( i & 2 )
			tmp[1] = mins[1];
		else
			tmp[1] = maxs[1];

		if ( i & 4 )
			tmp[2] = mins[2];
		else
			tmp[2] = maxs[2];

		VectorCopy( tmp, bbox[i] );
	}

	/*
	** rotate the bounding box
	*/
	VectorCopy( e->angles, angles );
	angles[YAW] = -angles[YAW];
	AngleVectors( angles, vectors[0], vectors[1], vectors[2] );

	for ( i = 0; i < 8; i++ )
	{
		vec3_t tmp;

		VectorCopy( bbox[i], tmp );

		bbox[i][0] = DotProduct( vectors[0], tmp );
		bbox[i][1] = -DotProduct( vectors[1], tmp );
		bbox[i][2] = DotProduct( vectors[2], tmp );

		VectorAdd( e->origin, bbox[i], bbox[i] );
	}

	{
		int p, f, aggregatemask = ~0;

		for ( p = 0; p < 8; p++ )
		{
			int mask = 0;

			for ( f = 0; f < 4; f++ )
			{
				float dp = DotProduct( frustum[f].normal, bbox[p] );

				if ( ( dp - frustum[f].dist ) < 0 )
				{
					mask |= ( 1 << f );
				}
			}

			aggregatemask &= mask;
		}

		if ( aggregatemask )
		{
			return true;
		}

		return false;
	}
}

/*
=================
R_DrawAliasModel
=================
*/
void R_DrawAliasModel (entity_t *e)
{
	int			i;
	dmdl_t		*paliashdr;
	float		an;
	vec3_t		bbox[8];
	image_t		*skin;
	float		alpha;
	qboolean	is_shell;
	mat4_t		flipped_proj;

	if ( !( e->flags & RF_WEAPONMODEL ) )
	{
		if ( R_CullAliasModel( bbox, e ) )
			return;
	}

	if ( e->flags & RF_WEAPONMODEL )
	{
		if ( r_lefthand->value == 2 )
			return;
	}

	paliashdr = (dmdl_t *)currentmodel->extradata;

	/* Skip models that failed VBO build (e.g. degenerate glcmds) */
	if (!currentmodel->alias_uv_vbo || !currentmodel->alias_num_indices)
		return;

	/*
	** Determine shell state early — used throughout
	*/
	is_shell = (e->flags & (RF_SHELL_HALF_DAM | RF_SHELL_GREEN | RF_SHELL_RED |
	                        RF_SHELL_BLUE | RF_SHELL_DOUBLE)) != 0;

	/*
	** ---- Lighting ----
	*/
	if (is_shell)
	{
		VectorClear(shadelight);

		if ( (e->flags & RF_SHELL_RED) &&
		     (e->flags & RF_SHELL_BLUE) &&
		     (e->flags & RF_SHELL_GREEN) )
		{
			for (i = 0; i < 3; i++)
				shadelight[i] = 1.0f;
		}
		else if ( e->flags & ( RF_SHELL_RED | RF_SHELL_BLUE | RF_SHELL_DOUBLE ) )
		{
			if ( e->flags & RF_SHELL_RED )
			{
				shadelight[0] = 1.0f;
				if ( e->flags & (RF_SHELL_BLUE | RF_SHELL_DOUBLE) )
					shadelight[2] = 1.0f;
			}
			else if ( e->flags & RF_SHELL_BLUE )
			{
				if ( e->flags & RF_SHELL_DOUBLE )
				{
					shadelight[1] = 1.0f;
					shadelight[2] = 1.0f;
				}
				else
				{
					shadelight[2] = 1.0f;
				}
			}
			else if ( e->flags & RF_SHELL_DOUBLE )
			{
				shadelight[0] = 0.9f;
				shadelight[1] = 0.7f;
			}
		}
		else if ( e->flags & ( RF_SHELL_HALF_DAM | RF_SHELL_GREEN ) )
		{
			if ( e->flags & RF_SHELL_HALF_DAM )
			{
				shadelight[0] = 0.56f;
				shadelight[1] = 0.59f;
				shadelight[2] = 0.45f;
			}
			if ( e->flags & RF_SHELL_GREEN )
			{
				shadelight[1] = 1.0f;
			}
		}
	}
	else if ( e->flags & RF_FULLBRIGHT )
	{
		for (i = 0; i < 3; i++)
			shadelight[i] = 1.0f;
	}
	else
	{
		R_LightPoint(e->origin, shadelight);

		/* Player lighting hack for server feedback */
		if ( e->flags & RF_WEAPONMODEL )
		{
			if (shadelight[0] > shadelight[1])
				r_lightlevel->value = (shadelight[0] > shadelight[2]) ?
				    150.0f * shadelight[0] : 150.0f * shadelight[2];
			else
				r_lightlevel->value = (shadelight[1] > shadelight[2]) ?
				    150.0f * shadelight[1] : 150.0f * shadelight[2];
		}

		if ( gl_monolightmap->string[0] != '0' )
		{
			float s = shadelight[0];
			if (s < shadelight[1]) s = shadelight[1];
			if (s < shadelight[2]) s = shadelight[2];
			shadelight[0] = shadelight[1] = shadelight[2] = s;
		}
	}

	if ( e->flags & RF_MINLIGHT )
	{
		for (i = 0; i < 3; i++)
			if (shadelight[i] > 0.1f) break;
		if (i == 3)
			shadelight[0] = shadelight[1] = shadelight[2] = 0.1f;
	}

	if ( e->flags & RF_GLOW )
	{
		float scale = 0.1f * (float)sin(r_newrefdef.time * 7.0);
		for (i = 0; i < 3; i++)
		{
			float mn = shadelight[i] * 0.8f;
			shadelight[i] += scale;
			if (shadelight[i] < mn)
				shadelight[i] = mn;
		}
	}

	/* IR goggles */
	if ( (r_newrefdef.rdflags & RDF_IRGOGGLES) && (e->flags & RF_IR_VISIBLE) )
	{
		shadelight[0] = 1.0f;
		shadelight[1] = 0.0f;
		shadelight[2] = 0.0f;
	}

	shadedots = r_avertexnormal_dots[
		((int)(e->angles[1] * (SHADEDOT_QUANT / 360.0f))) & (SHADEDOT_QUANT - 1)];

	an = e->angles[1] / 180.0f * (float)M_PI;
	shadevector[0] = (float)cos(-an);
	shadevector[1] = (float)sin(-an);
	shadevector[2] = 1.0f;
	VectorNormalize(shadevector);

	c_alias_polys += paliashdr->num_tris;

	/*
	** ---- Depth hack for view models ----
	*/
	if (e->flags & RF_DEPTHHACK)
		qglDepthRange(gldepthmin, gldepthmin + 0.3f * (gldepthmax - gldepthmin));

	/*
	** ---- Left-hand weapon: mirror projection matrix ----
	**
	** The original flipped X with glScalef(-1,1,1) on the projection stack.
	** In Core Profile we replicate this by negating row 0 of the projection
	** matrix (indices [0],[4],[8],[12] in column-major layout) and
	** re-uploading the per-frame UBO.
	*/
	if ( (e->flags & RF_WEAPONMODEL) && (r_lefthand->value == 1.0f) )
	{
		Mat4_Copy(flipped_proj, r_proj_matrix);
		flipped_proj[0]  = -flipped_proj[0];
		flipped_proj[4]  = -flipped_proj[4];
		flipped_proj[8]  = -flipped_proj[8];
		flipped_proj[12] = -flipped_proj[12];
		GL_UpdatePerFrameUBO(flipped_proj, r_world_matrix, r_origin,
		                     r_newrefdef.time, gl_modulate->value);
		qglCullFace(GL_BACK);
	}

	/*
	** ---- Alpha ----
	*/
	alpha = (e->flags & RF_TRANSLUCENT) ? e->alpha : 1.0f;

	if ((e->flags & RF_TRANSLUCENT) || is_shell)
		qglEnable(GL_BLEND);

	/*
	** ---- Validate frame indices ----
	*/
	if ((e->frame >= paliashdr->num_frames) || (e->frame < 0))
	{
		ri.Con_Printf(PRINT_ALL, "R_DrawAliasModel %s: no such frame %d\n",
			currentmodel->name, e->frame);
		e->frame = e->oldframe = 0;
	}
	if ((e->oldframe >= paliashdr->num_frames) || (e->oldframe < 0))
	{
		ri.Con_Printf(PRINT_ALL, "R_DrawAliasModel %s: no such oldframe %d\n",
			currentmodel->name, e->oldframe);
		e->frame = e->oldframe = 0;
	}

	if (!r_lerpmodels->value)
		e->backlerp = 0;

	/*
	** ---- Shader setup and entity transform ----
	**
	** Pitch is negated before R_RotateForEntity for Quake bug compatibility.
	*/
	e->angles[PITCH] = -e->angles[PITCH];

	if (is_shell)
	{
		/* Shells: solid color geometry, no texture — use sh_beam */
		GL_UseShader(&sh_beam);
		R_RotateForEntity(e);
		if (sh_beam.u_color >= 0)
			glUniform4f(sh_beam.u_color,
			            shadelight[0], shadelight[1], shadelight[2], alpha);
	}
	else
	{
		GL_UseShader(&sh_alias);
		R_RotateForEntity(e);

		/* Skin selection */
		if (e->skin)
		{
			skin = e->skin;
		}
		else
		{
			if (e->skinnum >= MAX_MD2SKINS)
				skin = currentmodel->skins[0];
			else
			{
				skin = currentmodel->skins[e->skinnum];
				if (!skin)
					skin = currentmodel->skins[0];
			}
		}
		if (!skin)
			skin = r_notexture;

		glBindTextureUnit(0, (GLuint)skin->texnum);

		if (sh_alias.u_shadecolor >= 0)
			glUniform3f(sh_alias.u_shadecolor,
			            shadelight[0], shadelight[1], shadelight[2]);
		if (sh_alias.u_alpha >= 0)
			glUniform1f(sh_alias.u_alpha, alpha);
	}

	/*
	** ---- Draw ----
	*/
	/* One-shot diagnostic: show lighting/texture state for first alias model draw */
	{
		static int s_alias_diag_done = 0;
		if (!s_alias_diag_done && !is_shell)
		{
			s_alias_diag_done = 1;
			ri.Con_Printf(PRINT_ALL,
			    "R_DrawAliasModel diag: shadelight=(%.2f,%.2f,%.2f) "
			    "texnum=%d uvvbo=%u model=%s\n",
			    shadelight[0], shadelight[1], shadelight[2],
			    skin ? skin->texnum : -1,
			    currentmodel->alias_uv_vbo,
			    currentmodel->name);
		}
	}
	GL_DrawAliasFrameLerp(paliashdr, e->backlerp);

	e->angles[PITCH] = -e->angles[PITCH];   /* restore pitch */

	/*
	** ---- Cleanup ----
	*/
	if ((e->flags & RF_TRANSLUCENT) || is_shell)
		qglDisable(GL_BLEND);

	/* Restore projection and cull face for left-hand weapon */
	if ( (e->flags & RF_WEAPONMODEL) && (r_lefthand->value == 1.0f) )
	{
		GL_UpdatePerFrameUBO(r_proj_matrix, r_world_matrix, r_origin,
		                     r_newrefdef.time, gl_modulate->value);
		qglCullFace(GL_FRONT);
	}

	if (e->flags & RF_DEPTHHACK)
		qglDepthRange(gldepthmin, gldepthmax);
}
