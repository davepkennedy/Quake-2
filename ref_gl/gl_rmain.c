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
// r_main.c -- OpenGL 4.5 Core Profile main renderer
#include "gl_local.h"

void R_Clear (void);

viddef_t	vid;

refimport_t	ri;

model_t		*r_worldmodel;

float		gldepthmin, gldepthmax;

glconfig_t	gl_config;
glstate_t	gl_state;

image_t		*r_notexture;		/* use for bad textures */
image_t		*r_particletexture;	/* little dot for particles */

entity_t	*currententity;
model_t		*currentmodel;

cplane_t	frustum[4];

int			r_visframecount;	/* bumped when going to a new PVS */
int			r_framecount;		/* used for dlight push checking */

int			c_brush_polys, c_alias_polys;

float		v_blend[4];			/* final blending color */

void GL_Strings_f( void );

//
// view origin
//
vec3_t	vup;
vec3_t	vpn;
vec3_t	vright;
vec3_t	r_origin;

/* View matrix (set in R_SetupGL, used by brush model renderer) */
mat4_t	r_world_matrix;
mat4_t	r_2d_proj_matrix;
mat4_t	r_proj_matrix;		/* 3D projection matrix (saved for left-hand weapon flip) */

//
// screen size info
//
refdef_t	r_newrefdef;

int		r_viewcluster, r_viewcluster2, r_oldviewcluster, r_oldviewcluster2;

cvar_t	*r_norefresh;
cvar_t	*r_drawentities;
cvar_t	*r_drawworld;
cvar_t	*r_speeds;
cvar_t	*r_fullbright;
cvar_t	*r_novis;
cvar_t	*r_nocull;
cvar_t	*r_lerpmodels;
cvar_t	*r_lefthand;

cvar_t	*r_lightlevel;

cvar_t	*gl_nosubimage;

cvar_t	*gl_log;
cvar_t	*gl_bitdepth;
cvar_t	*gl_drawbuffer;
cvar_t  *gl_driver;
cvar_t	*gl_lightmap;
cvar_t	*gl_shadows;
cvar_t	*gl_mode;
cvar_t	*gl_dynamic;
cvar_t  *gl_monolightmap;
cvar_t	*gl_modulate;
cvar_t	*gl_nobind;
cvar_t	*gl_round_down;
cvar_t	*gl_picmip;
cvar_t	*gl_skymip;
cvar_t	*gl_showtris;
cvar_t	*gl_ztrick;
cvar_t	*gl_finish;
cvar_t	*gl_clear;
cvar_t	*gl_cull;
cvar_t	*gl_poly;
cvar_t	*gl_texsort;
cvar_t	*gl_polyblend;
cvar_t	*gl_flashblend;
cvar_t	*gl_playermip;
cvar_t  *gl_saturatelighting;
cvar_t	*gl_swapinterval;
cvar_t	*gl_texturemode;
cvar_t	*gl_texturealphamode;
cvar_t	*gl_texturesolidmode;
cvar_t	*gl_lockpvs;

cvar_t	*gl_3dlabs_broken;
cvar_t	*gl_allow_software;

cvar_t	*vid_fullscreen;
cvar_t	*vid_gamma;
cvar_t	*vid_ref;

/* Static scratch buffer for particles (1 point per particle) */
#define MAX_PARTICLES_SCRATCH 8192   /* generous upper bound */
typedef struct { float x, y, z;  float r, g, b, a; } particle_vert_t;
static particle_vert_t s_particle_verts[MAX_PARTICLES_SCRATCH];

/*
=================
R_CullBox

Returns true if the box is completely outside the frustum
=================
*/
qboolean R_CullBox (vec3_t mins, vec3_t maxs)
{
	int		i;

	if (r_nocull->value)
		return false;

	for (i = 0; i < 4; i++)
		if ( BOX_ON_PLANE_SIDE(mins, maxs, &frustum[i]) == 2 )
			return true;
	return false;
}

/*
=================
R_RotateForEntity

Builds a model matrix from entity origin and angles, uploads to u_model
uniform of the currently active shader.
=================
*/
void R_RotateForEntity (entity_t *e)
{
	mat4_t	model;
	GLint	loc;

	Mat4_Identity(model);
	Mat4_Translate(model, e->origin[0], e->origin[1], e->origin[2]);
	Mat4_RotateZ(model,  e->angles[1]);		/* yaw   */
	Mat4_RotateY(model, -e->angles[0]);		/* pitch */
	Mat4_RotateX(model, -e->angles[2]);		/* roll  */

	loc = glGetUniformLocation(gl_state.current_program, "u_model");
	if (loc >= 0)
		glUniformMatrix4fv(loc, 1, GL_FALSE, model);
}

/*
=============================================================

  SPRITE MODELS

=============================================================
*/

/*
=================
R_DrawSpriteModel

Renders a sprite model as a view-aligned billboard quad using
the scratch VBO + sh_alias shader.
=================
*/
void R_DrawSpriteModel (entity_t *e)
{
	float	alpha = 1.0f;
	vec3_t	corners[4];
	dsprframe_t	*frame;
	float		*up, *right;
	dsprite_t	*psprite;
	mat4_t		identity;

	/* Sprite vertex: {vec3 pos, vec2 uv, float light} = 24 bytes */
	struct { float x, y, z;  float s, t;  float light; } verts[6];

	psprite = (dsprite_t *)currentmodel->extradata;
	e->frame %= psprite->numframes;
	frame = &psprite->frames[e->frame];

	up    = vup;
	right = vright;

	if (e->flags & RF_TRANSLUCENT)
		alpha = e->alpha;

	/* Compute 4 world-space corners (BL, TL, TR, BR) */
	VectorMA(e->origin, -frame->origin_y, up, corners[0]);
	VectorMA(corners[0], -frame->origin_x, right, corners[0]);

	VectorMA(e->origin, frame->height - frame->origin_y, up, corners[1]);
	VectorMA(corners[1], -frame->origin_x, right, corners[1]);

	VectorMA(e->origin, frame->height - frame->origin_y, up, corners[2]);
	VectorMA(corners[2], frame->width - frame->origin_x, right, corners[2]);

	VectorMA(e->origin, -frame->origin_y, up, corners[3]);
	VectorMA(corners[3], frame->width - frame->origin_x, right, corners[3]);

	/* Triangle 1: BL(0,1), TL(0,0), TR(1,0) */
	verts[0].x=corners[0][0]; verts[0].y=corners[0][1]; verts[0].z=corners[0][2];
	verts[0].s=0; verts[0].t=1; verts[0].light=1.0f;

	verts[1].x=corners[1][0]; verts[1].y=corners[1][1]; verts[1].z=corners[1][2];
	verts[1].s=0; verts[1].t=0; verts[1].light=1.0f;

	verts[2].x=corners[2][0]; verts[2].y=corners[2][1]; verts[2].z=corners[2][2];
	verts[2].s=1; verts[2].t=0; verts[2].light=1.0f;

	/* Triangle 2: BL, TR, BR(1,1) */
	verts[3] = verts[0];
	verts[4] = verts[2];
	verts[5].x=corners[3][0]; verts[5].y=corners[3][1]; verts[5].z=corners[3][2];
	verts[5].s=1; verts[5].t=1; verts[5].light=1.0f;

	GL_UploadScratch(verts, (int)sizeof(verts));

	/* Configure scratch VAO: {vec3 pos, vec2 uv, float light} stride=24 */
	glVertexArrayAttribFormat(gl_scratch_vao, 0, 3, GL_FLOAT, GL_FALSE, 0);
	glVertexArrayVertexBuffer(gl_scratch_vao, 0, gl_scratch_vbo, 0, 24);
	glVertexArrayAttribBinding(gl_scratch_vao, 0, 0);
	glEnableVertexArrayAttrib(gl_scratch_vao, 0);

	glVertexArrayAttribFormat(gl_scratch_vao, 1, 2, GL_FLOAT, GL_FALSE, 12);
	glVertexArrayVertexBuffer(gl_scratch_vao, 1, gl_scratch_vbo, 0, 24);
	glVertexArrayAttribBinding(gl_scratch_vao, 1, 0);
	glEnableVertexArrayAttrib(gl_scratch_vao, 1);

	glVertexArrayAttribFormat(gl_scratch_vao, 2, 1, GL_FLOAT, GL_FALSE, 20);
	glVertexArrayVertexBuffer(gl_scratch_vao, 2, gl_scratch_vbo, 0, 24);
	glVertexArrayAttribBinding(gl_scratch_vao, 2, 0);
	glEnableVertexArrayAttrib(gl_scratch_vao, 2);

	GL_UseShader(&sh_alias);

	/* Sprite is already in world space — identity model matrix */
	Mat4_Identity(identity);
	if (sh_alias.u_model >= 0)
		glUniformMatrix4fv(sh_alias.u_model, 1, GL_FALSE, identity);
	if (sh_alias.u_shadecolor >= 0)
		glUniform3f(sh_alias.u_shadecolor, 1.0f, 1.0f, 1.0f);
	if (sh_alias.u_alpha >= 0)
		glUniform1f(sh_alias.u_alpha, alpha);

	glBindTextureUnit(0, currentmodel->skins[e->frame]->texnum);

	if (alpha != 1.0f) glEnable(GL_BLEND);

	glBindVertexArray(gl_scratch_vao);
	glDrawArrays(GL_TRIANGLES, 0, 6);

	if (alpha != 1.0f) glDisable(GL_BLEND);
}

//==================================================================================

/*
=============
R_DrawNullModel

Renders an octahedron placeholder for entities with no model.
Uses the scratch VBO + sh_beam shader.
=============
*/
void R_DrawNullModel (void)
{
	vec3_t	shadelight;
	int		i;
	float	verts[8 * 3 * 3];  /* 8 triangles, 3 verts, xyz */
	int		vi = 0;
	mat4_t	model;

	if ( currententity->flags & RF_FULLBRIGHT )
		shadelight[0] = shadelight[1] = shadelight[2] = 1.0f;
	else
		R_LightPoint(currententity->origin, shadelight);

	/* Bottom pyramid: 4 triangles fanning from (0,0,-16) */
	for (i = 0; i < 4; i++) {
		verts[vi++] = 0.0f;
		verts[vi++] = 0.0f;
		verts[vi++] = -16.0f;
		verts[vi++] = 16.0f * (float)cos(i       * M_PI / 2.0);
		verts[vi++] = 16.0f * (float)sin(i       * M_PI / 2.0);
		verts[vi++] = 0.0f;
		verts[vi++] = 16.0f * (float)cos((i + 1) * M_PI / 2.0);
		verts[vi++] = 16.0f * (float)sin((i + 1) * M_PI / 2.0);
		verts[vi++] = 0.0f;
	}

	/* Top pyramid: 4 triangles fanning from (0,0,16), reverse winding */
	for (i = 4; i > 0; i--) {
		verts[vi++] = 0.0f;
		verts[vi++] = 0.0f;
		verts[vi++] = 16.0f;
		verts[vi++] = 16.0f * (float)cos(i       * M_PI / 2.0);
		verts[vi++] = 16.0f * (float)sin(i       * M_PI / 2.0);
		verts[vi++] = 0.0f;
		verts[vi++] = 16.0f * (float)cos((i - 1) * M_PI / 2.0);
		verts[vi++] = 16.0f * (float)sin((i - 1) * M_PI / 2.0);
		verts[vi++] = 0.0f;
	}

	GL_UploadScratch(verts, vi * (int)sizeof(float));

	/* Configure scratch VAO: just vec3 pos, stride 12 */
	glVertexArrayAttribFormat(gl_scratch_vao, 0, 3, GL_FLOAT, GL_FALSE, 0);
	glVertexArrayVertexBuffer(gl_scratch_vao, 0, gl_scratch_vbo, 0, 12);
	glVertexArrayAttribBinding(gl_scratch_vao, 0, 0);
	glEnableVertexArrayAttrib(gl_scratch_vao, 0);
	glDisableVertexArrayAttrib(gl_scratch_vao, 1);
	glDisableVertexArrayAttrib(gl_scratch_vao, 2);

	GL_UseShader(&sh_beam);

	/* Translate to entity origin */
	Mat4_Identity(model);
	Mat4_Translate(model,
		currententity->origin[0],
		currententity->origin[1],
		currententity->origin[2]);
	if (sh_beam.u_model >= 0)
		glUniformMatrix4fv(sh_beam.u_model, 1, GL_FALSE, model);
	if (sh_beam.u_color >= 0)
		glUniform4f(sh_beam.u_color,
			shadelight[0], shadelight[1], shadelight[2], 1.0f);

	glBindVertexArray(gl_scratch_vao);
	glDrawArrays(GL_TRIANGLES, 0, vi / 3);
}

/*
=============
R_DrawEntitiesOnList
=============
*/
void R_DrawEntitiesOnList (void)
{
	int		i;

	if (!r_drawentities->value)
		return;

	/* Draw non-transparent first */
	for (i = 0; i < r_newrefdef.num_entities; i++) {
		currententity = &r_newrefdef.entities[i];
		if (currententity->flags & RF_TRANSLUCENT)
			continue;

		if ( currententity->flags & RF_BEAM ) {
			R_DrawBeam( currententity );
		} else {
			currentmodel = currententity->model;
			if (!currentmodel) {
				R_DrawNullModel();
				continue;
			}
			switch (currentmodel->type) {
			case mod_alias:
				R_DrawAliasModel (currententity);
				break;
			case mod_brush:
				R_DrawBrushModel (currententity);
				break;
			case mod_sprite:
				R_DrawSpriteModel (currententity);
				break;
			default:
				ri.Sys_Error (ERR_DROP, "Bad modeltype");
				break;
			}
		}
	}

	/* Draw transparent entities (no z writes) */
	qglDepthMask (0);
	for (i = 0; i < r_newrefdef.num_entities; i++) {
		currententity = &r_newrefdef.entities[i];
		if (!(currententity->flags & RF_TRANSLUCENT))
			continue;

		if ( currententity->flags & RF_BEAM ) {
			R_DrawBeam( currententity );
		} else {
			currentmodel = currententity->model;
			if (!currentmodel) {
				R_DrawNullModel();
				continue;
			}
			switch (currentmodel->type) {
			case mod_alias:
				R_DrawAliasModel (currententity);
				break;
			case mod_brush:
				R_DrawBrushModel (currententity);
				break;
			case mod_sprite:
				R_DrawSpriteModel (currententity);
				break;
			default:
				ri.Sys_Error (ERR_DROP, "Bad modeltype");
				break;
			}
		}
	}
	qglDepthMask (1);
}

/*
** GL_DrawParticles
**
** Renders particles as view-aligned triangles using the scratch VBO
** and sh_particle shader.  Each particle is one triangle.
*/
void GL_DrawParticles( int num_particles, const particle_t particles[],
					   const unsigned colortable[768] )
{
	const particle_t	*p;
	particle_vert_t		*pv;
	int					i;
	mat4_t				identity;

	if (num_particles <= 0)
		return;

	if (num_particles > MAX_PARTICLES_SCRATCH)
		num_particles = MAX_PARTICLES_SCRATCH;

	pv = s_particle_verts;
	for (p = particles, i = 0; i < num_particles; i++, p++) {
		unsigned  col32;
		byte     *col;

		col32 = colortable[p->color];
		col   = (byte *)&col32;

		pv->x = p->origin[0];  pv->y = p->origin[1];  pv->z = p->origin[2];
		pv->r = col[0] / 255.0f;
		pv->g = col[1] / 255.0f;
		pv->b = col[2] / 255.0f;
		pv->a = p->alpha;
		pv++;
	}

	GL_UploadScratch(s_particle_verts, num_particles * (int)sizeof(particle_vert_t));

	/* Configure scratch VAO: {vec3 pos, vec4 color} stride=28 */
	glVertexArrayAttribFormat(gl_scratch_vao, 0, 3, GL_FLOAT, GL_FALSE, 0);
	glVertexArrayVertexBuffer(gl_scratch_vao, 0, gl_scratch_vbo, 0, 28);
	glVertexArrayAttribBinding(gl_scratch_vao, 0, 0);
	glEnableVertexArrayAttrib(gl_scratch_vao, 0);

	glVertexArrayAttribFormat(gl_scratch_vao, 1, 4, GL_FLOAT, GL_FALSE, 12);
	glVertexArrayVertexBuffer(gl_scratch_vao, 1, gl_scratch_vbo, 0, 28);
	glVertexArrayAttribBinding(gl_scratch_vao, 1, 0);
	glEnableVertexArrayAttrib(gl_scratch_vao, 1);

	glDisableVertexArrayAttrib(gl_scratch_vao, 2);

	GL_UseShader(&sh_particle);

	Mat4_Identity(identity);
	if (sh_particle.u_model >= 0)
		glUniformMatrix4fv(sh_particle.u_model, 1, GL_FALSE, identity);

	qglDepthMask(GL_FALSE);
	glEnable(GL_BLEND);
	glEnable(GL_PROGRAM_POINT_SIZE);

	glBindVertexArray(gl_scratch_vao);
	glDrawArrays(GL_POINTS, 0, num_particles);

	glDisable(GL_PROGRAM_POINT_SIZE);
	glDisable(GL_BLEND);
	qglDepthMask(GL_TRUE);
}

/*
===============
R_DrawParticles
===============
*/
void R_DrawParticles (void)
{
	GL_DrawParticles(r_newrefdef.num_particles, r_newrefdef.particles,
	                 d_8to24table);
}

/*
============
R_PolyBlend

Draws a full-screen color blend using the 2D ring buffer.
============
*/
void R_PolyBlend (void)
{
	mat4_t			proj;
	draw2d_vert_t	*v;
	float			r, g, b, a;
	float			x1, y1;

	if (!gl_polyblend->value)
		return;
	if (!v_blend[3])
		return;

	/* Switch to 2D ortho so we can use the ring buffer */
	glViewport(0, 0, (GLsizei)vid.width, (GLsizei)vid.height);
	Mat4_Ortho(proj, 0, (float)vid.width, (float)vid.height, 0,
	           -99999.0f, 99999.0f);
	GL_UpdatePerFrameUBO2D(proj, r_newrefdef.time, 1.0f);

	glEnable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);

	GL_UseShader(&sh_draw2d);
	if (sh_draw2d.u_has_texture >= 0)
		glUniform1f(sh_draw2d.u_has_texture, 0.0f);

	r  = v_blend[0];  g  = v_blend[1];
	b  = v_blend[2];  a  = v_blend[3];
	x1 = (float)vid.width;
	y1 = (float)vid.height;

	v = GL_Reserve2D(6);
	if (v) {
		v[0].x=0;  v[0].y=0;  v[0].s=0; v[0].t=0; v[0].r=r; v[0].g=g; v[0].b=b; v[0].a=a;
		v[1].x=x1; v[1].y=0;  v[1].s=1; v[1].t=0; v[1].r=r; v[1].g=g; v[1].b=b; v[1].a=a;
		v[2].x=x1; v[2].y=y1; v[2].s=1; v[2].t=1; v[2].r=r; v[2].g=g; v[2].b=b; v[2].a=a;
		v[3]=v[0];
		v[4]=v[2];
		v[5].x=0;  v[5].y=y1; v[5].s=0; v[5].t=1; v[5].r=r; v[5].g=g; v[5].b=b; v[5].a=a;
	}
	GL_Flush2D();

	glDisable(GL_BLEND);
}

//=======================================================================

int SignbitsForPlane (cplane_t *out)
{
	int	bits, j;

	bits = 0;
	for (j = 0; j < 3; j++) {
		if (out->normal[j] < 0)
			bits |= 1 << j;
	}
	return bits;
}


void R_SetFrustum (void)
{
	int		i;

	/* Rotate VPN to build the 4 frustum planes */
	RotatePointAroundVector( frustum[0].normal, vup, vpn, -(90-r_newrefdef.fov_x / 2 ) );
	RotatePointAroundVector( frustum[1].normal, vup, vpn, 90-r_newrefdef.fov_x / 2 );
	RotatePointAroundVector( frustum[2].normal, vright, vpn, 90-r_newrefdef.fov_y / 2 );
	RotatePointAroundVector( frustum[3].normal, vright, vpn, -( 90 - r_newrefdef.fov_y / 2 ) );

	for (i = 0; i < 4; i++) {
		frustum[i].type     = PLANE_ANYZ;
		frustum[i].dist     = DotProduct(r_origin, frustum[i].normal);
		frustum[i].signbits = SignbitsForPlane(&frustum[i]);
	}
}

//=======================================================================

/*
===============
R_SetupFrame
===============
*/
void R_SetupFrame (void)
{
	int		i;
	mleaf_t	*leaf;

	r_framecount++;

	/* Build the transformation matrix for the given view angles */
	VectorCopy(r_newrefdef.vieworg, r_origin);
	AngleVectors(r_newrefdef.viewangles, vpn, vright, vup);

	/* Current viewcluster */
	if ( !( r_newrefdef.rdflags & RDF_NOWORLDMODEL ) ) {
		r_oldviewcluster  = r_viewcluster;
		r_oldviewcluster2 = r_viewcluster2;
		leaf = Mod_PointInLeaf(r_origin, r_worldmodel);
		r_viewcluster = r_viewcluster2 = leaf->cluster;

		/* Check above and below so crossing solid water doesn't draw wrong */
		if (!leaf->contents) {
			vec3_t	temp;
			VectorCopy(r_origin, temp);
			temp[2] -= 16;
			leaf = Mod_PointInLeaf(temp, r_worldmodel);
			if ( !(leaf->contents & CONTENTS_SOLID) &&
				(leaf->cluster != r_viewcluster2) )
				r_viewcluster2 = leaf->cluster;
		} else {
			vec3_t	temp;
			VectorCopy(r_origin, temp);
			temp[2] += 16;
			leaf = Mod_PointInLeaf(temp, r_worldmodel);
			if ( !(leaf->contents & CONTENTS_SOLID) &&
				(leaf->cluster != r_viewcluster2) )
				r_viewcluster2 = leaf->cluster;
		}
	}

	for (i = 0; i < 4; i++)
		v_blend[i] = r_newrefdef.blend[i];

	c_brush_polys = 0;
	c_alias_polys = 0;

	/* Clear the portion of the screen that the NOWORLDMODEL defines */
	if ( r_newrefdef.rdflags & RDF_NOWORLDMODEL ) {
		qglEnable( GL_SCISSOR_TEST );
		qglClearColor( 0.3f, 0.3f, 0.3f, 1.0f );
		qglScissor( r_newrefdef.x,
		            vid.height - r_newrefdef.height - r_newrefdef.y,
		            r_newrefdef.width, r_newrefdef.height );
		qglClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
		qglClearColor( 1, 0, 0.5f, 0.5f );
		qglDisable( GL_SCISSOR_TEST );
	}
}

/*
=============
R_SetupGL

Builds the projection and view matrices from the current refdef, then
uploads them to the per-frame UBO.
=============
*/
void R_SetupGL (void)
{
	int		x, x2, y2, y, w, h;
	float	screenaspect;
	mat4_t	proj, view;
	double	ymax, ymin, xmin, xmax, fovy_rad;

	/* Viewport */
	x  = (int)floor((double)r_newrefdef.x);
	x2 = (int)ceil ((double)(r_newrefdef.x + r_newrefdef.width));
	y  = (int)floor((double)(vid.height - r_newrefdef.y));
	y2 = (int)ceil ((double)(vid.height  - (r_newrefdef.y + r_newrefdef.height)));
	w  = x2 - x;
	h  = y  - y2;
	qglViewport(x, y2, w, h);

	/* Projection matrix (matches original MYgluPerspective) */
	screenaspect = (float)r_newrefdef.width / (float)r_newrefdef.height;
	fovy_rad     = r_newrefdef.fov_y * M_PI / 360.0;
	ymax         =  4.0 * tan(fovy_rad);
	ymin         = -ymax;
	xmin         =  ymin * screenaspect;
	xmax         =  ymax * screenaspect;
	/* Stereo eye shift */
	xmin += -(2.0 * gl_state.camera_separation) / 4.0;
	xmax += -(2.0 * gl_state.camera_separation) / 4.0;
	Mat4_Frustum(proj, (float)xmin, (float)xmax,
	                   (float)ymin, (float)ymax, 4.0f, 4096.0f);

	/* View matrix: replicates original glRotatef / glTranslatef sequence */
	Mat4_Identity(view);
	Mat4_RotateX(view, -90.0f);                             /* put Z up    */
	Mat4_RotateZ(view,  90.0f);                             /* Y forward   */
	Mat4_RotateX(view, -r_newrefdef.viewangles[2]);         /* -roll       */
	Mat4_RotateY(view, -r_newrefdef.viewangles[0]);         /* -pitch      */
	Mat4_RotateZ(view, -r_newrefdef.viewangles[1]);         /* -yaw        */
	Mat4_Translate(view,
		-r_newrefdef.vieworg[0],
		-r_newrefdef.vieworg[1],
		-r_newrefdef.vieworg[2]);

	Mat4_Copy(r_world_matrix, view);
	Mat4_Copy(r_proj_matrix,  proj);

	GL_UpdatePerFrameUBO(proj, view, r_origin,
	                     r_newrefdef.time, gl_modulate->value);

	/* Drawing state */
	if (gl_cull->value)
		qglEnable(GL_CULL_FACE);
	else
		qglDisable(GL_CULL_FACE);

	glDisable(GL_BLEND);
	glEnable(GL_DEPTH_TEST);
}

/*
=============
R_Clear
=============
*/
void R_Clear (void)
{
	if (gl_ztrick->value) {
		static int trickframe;

		if (gl_clear->value)
			qglClear(GL_COLOR_BUFFER_BIT);

		trickframe++;
		if (trickframe & 1) {
			gldepthmin = 0;
			gldepthmax = 0.49999f;
			qglDepthFunc(GL_LEQUAL);
		} else {
			gldepthmin = 1;
			gldepthmax = 0.5f;
			qglDepthFunc(GL_GEQUAL);
		}
	} else {
		if (gl_clear->value)
			qglClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		else
			qglClear(GL_DEPTH_BUFFER_BIT);
		gldepthmin = 0;
		gldepthmax = 1;
		qglDepthFunc(GL_LEQUAL);
	}

	qglDepthRange(gldepthmin, gldepthmax);
}

void R_Flash( void )
{
	R_PolyBlend ();
}

/*
================
R_RenderView

r_newrefdef must be set before the first call
================
*/
void R_RenderView (refdef_t *fd)
{
	if (r_norefresh->value)
		return;

	r_newrefdef = *fd;

	if (!r_worldmodel && !( r_newrefdef.rdflags & RDF_NOWORLDMODEL ) )
		ri.Sys_Error (ERR_DROP, "R_RenderView: NULL worldmodel");

	if (r_speeds->value) {
		c_brush_polys = 0;
		c_alias_polys = 0;
	}

	R_PushDlights();

	if (gl_finish->value)
		qglFinish();

	R_SetupFrame();
	R_SetFrustum();
	R_SetupGL();
	R_MarkLeaves();

	R_DrawWorld();
	R_DrawEntitiesOnList();
	R_RenderDlights();
	R_DrawParticles();
	R_DrawAlphaSurfaces();
	R_Flash();

	if (r_speeds->value) {
		ri.Con_Printf (PRINT_ALL, "%4i wpoly %4i epoly %i tex %i lmaps\n",
			c_brush_polys,
			c_alias_polys,
			c_visible_textures,
			c_visible_lightmaps);
	}
}

/*
============
R_SetGL2D

Sets up 2D orthographic rendering state and updates the per-frame UBO.
============
*/
void R_SetGL2D (void)
{
	mat4_t	proj;

	glViewport(0, 0, (GLsizei)vid.width, (GLsizei)vid.height);
	Mat4_Ortho(proj, 0, (float)vid.width, (float)vid.height, 0,
	           -99999.0f, 99999.0f);
	Mat4_Copy(r_2d_proj_matrix, proj);
	GL_UpdatePerFrameUBO2D(proj, 0.0f, 1.0f);

	glDisable(GL_DEPTH_TEST);
	qglDisable(GL_CULL_FACE);
	glDisable(GL_BLEND);
}

/*
====================
R_SetLightLevel
====================
*/
void R_SetLightLevel (void)
{
	vec3_t		shadelight;

	if (r_newrefdef.rdflags & RDF_NOWORLDMODEL)
		return;

	R_LightPoint(r_newrefdef.vieworg, shadelight);

	if (shadelight[0] > shadelight[1]) {
		if (shadelight[0] > shadelight[2])
			r_lightlevel->value = 150 * shadelight[0];
		else
			r_lightlevel->value = 150 * shadelight[2];
	} else {
		if (shadelight[1] > shadelight[2])
			r_lightlevel->value = 150 * shadelight[1];
		else
			r_lightlevel->value = 150 * shadelight[2];
	}
}

/*
@@@@@@@@@@@@@@@@@@@@@
R_RenderFrame
@@@@@@@@@@@@@@@@@@@@@
*/
void R_RenderFrame (refdef_t *fd)
{
	R_RenderView(fd);
	R_SetLightLevel();
	R_SetGL2D();
}

void R_Register( void )
{
	r_lefthand      = ri.Cvar_Get( "hand", "0", CVAR_USERINFO | CVAR_ARCHIVE );
	r_norefresh     = ri.Cvar_Get( "r_norefresh", "0", 0 );
	r_fullbright    = ri.Cvar_Get( "r_fullbright", "0", 0 );
	r_drawentities  = ri.Cvar_Get( "r_drawentities", "1", 0 );
	r_drawworld     = ri.Cvar_Get( "r_drawworld", "1", 0 );
	r_novis         = ri.Cvar_Get( "r_novis", "0", 0 );
	r_nocull        = ri.Cvar_Get( "r_nocull", "0", 0 );
	r_lerpmodels    = ri.Cvar_Get( "r_lerpmodels", "1", 0 );
	r_speeds        = ri.Cvar_Get( "r_speeds", "0", 0 );
	r_lightlevel    = ri.Cvar_Get( "r_lightlevel", "0", 0 );

	gl_nosubimage   = ri.Cvar_Get( "gl_nosubimage", "0", 0 );

	gl_modulate     = ri.Cvar_Get( "gl_modulate", "2", CVAR_ARCHIVE );
	gl_log          = ri.Cvar_Get( "gl_log", "0", 0 );
	gl_bitdepth     = ri.Cvar_Get( "gl_bitdepth", "0", 0 );
	gl_mode         = ri.Cvar_Get( "gl_mode", "3", CVAR_ARCHIVE );
	gl_lightmap     = ri.Cvar_Get( "gl_lightmap", "0", 0 );
	gl_shadows      = ri.Cvar_Get( "gl_shadows", "0", CVAR_ARCHIVE );
	gl_dynamic      = ri.Cvar_Get( "gl_dynamic", "1", 0 );
	gl_nobind       = ri.Cvar_Get( "gl_nobind", "0", 0 );
	gl_round_down   = ri.Cvar_Get( "gl_round_down", "1", 0 );
	gl_picmip       = ri.Cvar_Get( "gl_picmip", "0", 0 );
	gl_skymip       = ri.Cvar_Get( "gl_skymip", "0", 0 );
	gl_showtris     = ri.Cvar_Get( "gl_showtris", "0", 0 );
	gl_ztrick       = ri.Cvar_Get( "gl_ztrick", "0", 0 );
	gl_finish       = ri.Cvar_Get( "gl_finish", "0", CVAR_ARCHIVE );
	gl_clear        = ri.Cvar_Get( "gl_clear", "0", 0 );
	gl_cull         = ri.Cvar_Get( "gl_cull", "1", 0 );
	gl_poly         = ri.Cvar_Get( "gl_poly", "1", 0 );
	gl_texsort      = ri.Cvar_Get( "gl_texsort", "1", 0 );
	gl_polyblend    = ri.Cvar_Get( "gl_polyblend", "1", 0 );
	gl_flashblend   = ri.Cvar_Get( "gl_flashblend", "0", 0 );
	gl_playermip    = ri.Cvar_Get( "gl_playermip", "0", 0 );
	gl_monolightmap = ri.Cvar_Get( "gl_monolightmap", "0", 0 );
	gl_driver       = ri.Cvar_Get( "gl_driver", "opengl32", CVAR_ARCHIVE );

	/* GL_NEAREST for sharp pixel-art look; user can override with gl_texturemode */
	gl_texturemode      = ri.Cvar_Get( "gl_texturemode",
	                                   "GL_NEAREST_MIPMAP_NEAREST", CVAR_ARCHIVE );
	gl_texturealphamode = ri.Cvar_Get( "gl_texturealphamode", "default", CVAR_ARCHIVE );
	gl_texturesolidmode = ri.Cvar_Get( "gl_texturesolidmode", "default", CVAR_ARCHIVE );
	gl_lockpvs          = ri.Cvar_Get( "gl_lockpvs", "0", 0 );

	gl_drawbuffer   = ri.Cvar_Get( "gl_drawbuffer", "GL_BACK", 0 );
	gl_swapinterval = ri.Cvar_Get( "gl_swapinterval", "1", CVAR_ARCHIVE );

	gl_saturatelighting = ri.Cvar_Get( "gl_saturatelighting", "0", 0 );
	gl_3dlabs_broken    = ri.Cvar_Get( "gl_3dlabs_broken", "1", CVAR_ARCHIVE );
	gl_allow_software   = ri.Cvar_Get( "gl_allow_software", "0", 0 );

	vid_fullscreen  = ri.Cvar_Get( "vid_fullscreen", "0", CVAR_ARCHIVE );
	vid_gamma       = ri.Cvar_Get( "vid_gamma", "1.0", CVAR_ARCHIVE );
	vid_ref         = ri.Cvar_Get( "vid_ref", "soft", CVAR_ARCHIVE );

	ri.Cmd_AddCommand( "imagelist",  GL_ImageList_f );
	ri.Cmd_AddCommand( "screenshot", GL_ScreenShot_f );
	ri.Cmd_AddCommand( "modellist",  Mod_Modellist_f );
	ri.Cmd_AddCommand( "gl_strings", GL_Strings_f );
}

/*
==================
R_SetMode
==================
*/
qboolean R_SetMode (void)
{
	rserr_t		err;
	qboolean	fullscreen;

	if ( vid_fullscreen->modified && !gl_config.allow_cds ) {
		ri.Con_Printf( PRINT_ALL, "R_SetMode() - CDS not allowed with this driver\n" );
		ri.Cvar_SetValue( "vid_fullscreen", !vid_fullscreen->value );
		vid_fullscreen->modified = false;
	}

	fullscreen              = vid_fullscreen->value;
	vid_fullscreen->modified = false;
	gl_mode->modified        = false;

	if ( ( err = GLimp_SetMode( &vid.width, &vid.height,
	                             gl_mode->value, fullscreen ) ) == rserr_ok ) {
		gl_state.prev_mode = gl_mode->value;
	} else {
		if ( err == rserr_invalid_fullscreen ) {
			ri.Cvar_SetValue( "vid_fullscreen", 0 );
			vid_fullscreen->modified = false;
			ri.Con_Printf( PRINT_ALL,
			               "ref_gl::R_SetMode() - fullscreen unavailable in this mode\n" );
			if ( ( err = GLimp_SetMode( &vid.width, &vid.height,
			                             gl_mode->value, false ) ) == rserr_ok )
				return true;
		} else if ( err == rserr_invalid_mode ) {
			ri.Cvar_SetValue( "gl_mode", gl_state.prev_mode );
			gl_mode->modified = false;
			ri.Con_Printf( PRINT_ALL, "ref_gl::R_SetMode() - invalid mode\n" );
		}

		if ( ( err = GLimp_SetMode( &vid.width, &vid.height,
		                             gl_state.prev_mode, false ) ) != rserr_ok ) {
			ri.Con_Printf( PRINT_ALL,
			               "ref_gl::R_SetMode() - could not revert to safe mode\n" );
			return false;
		}
	}
	return true;
}

/*
===============
R_Init
===============
*/
int R_Init( void *hinstance, void *hWnd )
{
	char	renderer_buffer[1000];
	char	vendor_buffer[1000];
	int		err;
	int		j;
	extern float r_turbsin[256];

	for ( j = 0; j < 256; j++ )
		r_turbsin[j] *= 0.5f;

	ri.Con_Printf (PRINT_ALL, "ref_gl version: " REF_VERSION "\n");

	Draw_GetPalette();

	R_Register();

	/* Load opengl32.dll and resolve core GL 1.1 entry points */
	if ( !QGL_Init( gl_driver->string ) ) {
		QGL_Shutdown();
		ri.Con_Printf (PRINT_ALL, "ref_gl::R_Init() - could not load \"%s\"\n",
		               gl_driver->string);
		return -1;
	}

	/* Create window and GL 4.5 Core Profile context */
	if ( !GLimp_Init( hinstance, hWnd ) ) {
		QGL_Shutdown();
		return -1;
	}

	gl_state.prev_mode = 3;

	if ( !R_SetMode() ) {
		QGL_Shutdown();
		ri.Con_Printf (PRINT_ALL, "ref_gl::R_Init() - could not R_SetMode()\n");
		return -1;
	}

	ri.Vid_MenuInit();

	/* GL string queries (Core Profile: GL_EXTENSIONS via glGetStringi, not glGetString) */
	gl_config.vendor_string   = (const char *)qglGetString(GL_VENDOR);
	gl_config.renderer_string = (const char *)qglGetString(GL_RENDERER);
	gl_config.version_string  = (const char *)qglGetString(GL_VERSION);
	gl_config.extensions_string = "";   /* use glGetStringi in Core Profile */

	ri.Con_Printf(PRINT_ALL, "GL_VENDOR: %s\n",   gl_config.vendor_string);
	ri.Con_Printf(PRINT_ALL, "GL_RENDERER: %s\n", gl_config.renderer_string);
	ri.Con_Printf(PRINT_ALL, "GL_VERSION: %s\n",  gl_config.version_string);

	strncpy(renderer_buffer, gl_config.renderer_string,
	        sizeof(renderer_buffer) - 1);
	renderer_buffer[sizeof(renderer_buffer) - 1] = '\0';
	strlwr(renderer_buffer);

	strncpy(vendor_buffer, gl_config.vendor_string,
	        sizeof(vendor_buffer) - 1);
	vendor_buffer[sizeof(vendor_buffer) - 1] = '\0';
	strlwr(vendor_buffer);

	/* Renderer detection (used for a few driver quirks) */
	if ( strstr( renderer_buffer, "voodoo" ) ) {
		if ( !strstr( renderer_buffer, "rush" ) )
			gl_config.renderer = GL_RENDERER_VOODOO;
		else
			gl_config.renderer = GL_RENDERER_VOODOO_RUSH;
	} else if ( strstr( vendor_buffer, "sgi" ) ) {
		gl_config.renderer = GL_RENDERER_SGI;
	} else if ( strstr( renderer_buffer, "permedia" ) ) {
		gl_config.renderer = GL_RENDERER_PERMEDIA2;
	} else if ( strstr( renderer_buffer, "glint" ) ) {
		gl_config.renderer = GL_RENDERER_GLINT_MX;
	} else if ( strstr( renderer_buffer, "glzicd" ) ) {
		gl_config.renderer = GL_RENDERER_REALIZM;
	} else if ( strstr( renderer_buffer, "gdi" ) ) {
		gl_config.renderer = GL_RENDERER_MCD;
	} else if ( strstr( renderer_buffer, "pcx2" ) ) {
		gl_config.renderer = GL_RENDERER_PCX2;
	} else if ( strstr( renderer_buffer, "verite" ) ) {
		gl_config.renderer = GL_RENDERER_RENDITION;
	} else {
		gl_config.renderer = GL_RENDERER_OTHER;
	}

	gl_config.allow_cds = true;

	GL_SetDefaultState();

	/* Initialise shader programs, ring buffer, scratch VBO, textures, models */
	GL_InitShaders();
	GL_Init2DRingBuffer();
	GL_InitScratchVBO();

	GL_InitImages();
	Mod_Init();
	R_InitParticleTexture();
	Draw_InitLocal();

	err = qglGetError();
	if ( err != GL_NO_ERROR )
		ri.Con_Printf(PRINT_ALL, "glGetError() = 0x%x\n", err);

	return 0;
}

/*
===============
R_Shutdown
===============
*/
void R_Shutdown (void)
{
	ri.Cmd_RemoveCommand ("modellist");
	ri.Cmd_RemoveCommand ("screenshot");
	ri.Cmd_RemoveCommand ("imagelist");
	ri.Cmd_RemoveCommand ("gl_strings");

	Mod_FreeAll();
	GL_ShutdownImages();

	GL_ShutdownScratchVBO();
	GL_Shutdown2DRingBuffer();
	GL_ShutdownShaders();

	GLimp_Shutdown();
	QGL_Shutdown();
}

/*
@@@@@@@@@@@@@@@@@@@@@
R_BeginFrame
@@@@@@@@@@@@@@@@@@@@@
*/
void R_BeginFrame( float camera_separation )
{
	gl_state.camera_separation = camera_separation;

	/* Signal a vid_ref restart if mode or fullscreen changed */
	if ( gl_mode->modified || vid_fullscreen->modified ) {
		cvar_t	*ref = ri.Cvar_Get("vid_ref", "gl", 0);
		ref->modified = true;
	}

	if ( gl_log->modified ) {
		GLimp_EnableLogging( gl_log->value );
		gl_log->modified = false;
	}

	if ( gl_log->value )
		GLimp_LogNewFrame();

	/* 3Dfx/Voodoo gamma override */
	if ( vid_gamma->modified ) {
		vid_gamma->modified = false;

		if ( gl_config.renderer & GL_RENDERER_VOODOO ) {
			char	envbuffer[1024];
			float	g;

			g = 2.00f * ( 0.8f - ( vid_gamma->value - 0.5f ) ) + 1.0f;
			Com_sprintf( envbuffer, sizeof(envbuffer), "SSTV2_GAMMA=%f", g );
			putenv( envbuffer );
			Com_sprintf( envbuffer, sizeof(envbuffer), "SST_GAMMA=%f", g );
			putenv( envbuffer );
		}
	}

	GLimp_BeginFrame( camera_separation );

	/* Enter 2D mode ready for UI rendering */
	R_SetGL2D();

	/* Draw buffer selection */
	if ( gl_drawbuffer->modified ) {
		gl_drawbuffer->modified = false;

		if ( gl_state.camera_separation == 0 || !gl_state.stereo_enabled ) {
			if ( Q_stricmp( gl_drawbuffer->string, "GL_FRONT" ) == 0 )
				qglDrawBuffer( GL_FRONT );
			else
				qglDrawBuffer( GL_BACK );
		}
	}

	/* Texture filter mode */
	if ( gl_texturemode->modified ) {
		GL_TextureMode( gl_texturemode->string );
		gl_texturemode->modified = false;
	}
	if ( gl_texturealphamode->modified ) {
		GL_TextureAlphaMode( gl_texturealphamode->string );
		gl_texturealphamode->modified = false;
	}
	if ( gl_texturesolidmode->modified ) {
		GL_TextureSolidMode( gl_texturesolidmode->string );
		gl_texturesolidmode->modified = false;
	}

	GL_UpdateSwapInterval();

	R_Clear();
}

/*
=============
R_SetPalette
=============
*/
unsigned r_rawpalette[256];

void R_SetPalette ( const unsigned char *palette)
{
	int		i;

	byte *rp = ( byte * ) r_rawpalette;

	if ( palette ) {
		for ( i = 0; i < 256; i++ ) {
			rp[i*4+0] = palette[i*3+0];
			rp[i*4+1] = palette[i*3+1];
			rp[i*4+2] = palette[i*3+2];
			rp[i*4+3] = 0xff;
		}
	} else {
		for ( i = 0; i < 256; i++ ) {
			rp[i*4+0] = d_8to24table[i] & 0xff;
			rp[i*4+1] = ( d_8to24table[i] >> 8  ) & 0xff;
			rp[i*4+2] = ( d_8to24table[i] >> 16 ) & 0xff;
			rp[i*4+3] = 0xff;
		}
	}

	qglClearColor (0, 0, 0, 0);
	qglClear (GL_COLOR_BUFFER_BIT);
	qglClearColor (1, 0, 0.5f, 0.5f);
}

/*
** R_DrawBeam
**
** Renders a beam entity as a cylinder of triangles using the scratch VBO
** and sh_beam shader.
*/
void R_DrawBeam( entity_t *e )
{
#define NUM_BEAM_SEGS 6

	int		i;
	float	r, g, b;

	vec3_t	perpvec;
	vec3_t	direction, normalized_direction;
	vec3_t	start_points[NUM_BEAM_SEGS], end_points[NUM_BEAM_SEGS];
	vec3_t	oldorigin, origin;

	/* 2 triangles per segment * 3 verts * 3 floats */
	float	verts[NUM_BEAM_SEGS * 2 * 3 * 3];
	int		vi = 0;
	mat4_t	identity;

	VectorCopy(e->oldorigin, oldorigin);
	VectorCopy(e->origin,    origin);

	VectorSubtract(oldorigin, origin, direction);
	VectorCopy(direction, normalized_direction);

	if ( VectorNormalize( normalized_direction ) == 0 )
		return;

	PerpendicularVector( perpvec, normalized_direction );
	VectorScale( perpvec, e->frame / 2, perpvec );

	for ( i = 0; i < NUM_BEAM_SEGS; i++ ) {
		RotatePointAroundVector( start_points[i], normalized_direction, perpvec,
		                         (360.0f / NUM_BEAM_SEGS) * i );
		VectorAdd( start_points[i], origin,    start_points[i] );
		VectorAdd( start_points[i], direction, end_points[i] );
	}

	r = ( ( d_8to24table[e->skinnum & 0xFF]       ) & 0xFF ) / 255.0f;
	g = ( ( d_8to24table[e->skinnum & 0xFF] >> 8  ) & 0xFF ) / 255.0f;
	b = ( ( d_8to24table[e->skinnum & 0xFF] >> 16 ) & 0xFF ) / 255.0f;

	/* Build GL_TRIANGLES equivalent of original GL_TRIANGLE_STRIP */
	for ( i = 0; i < NUM_BEAM_SEGS; i++ ) {
		int n = (i + 1) % NUM_BEAM_SEGS;

		/* Triangle 1: start[i], end[i], start[n] */
		verts[vi++]=start_points[i][0]; verts[vi++]=start_points[i][1]; verts[vi++]=start_points[i][2];
		verts[vi++]=end_points[i][0];   verts[vi++]=end_points[i][1];   verts[vi++]=end_points[i][2];
		verts[vi++]=start_points[n][0]; verts[vi++]=start_points[n][1]; verts[vi++]=start_points[n][2];

		/* Triangle 2: end[i], end[n], start[n] */
		verts[vi++]=end_points[i][0];   verts[vi++]=end_points[i][1];   verts[vi++]=end_points[i][2];
		verts[vi++]=end_points[n][0];   verts[vi++]=end_points[n][1];   verts[vi++]=end_points[n][2];
		verts[vi++]=start_points[n][0]; verts[vi++]=start_points[n][1]; verts[vi++]=start_points[n][2];
	}

	GL_UploadScratch(verts, vi * (int)sizeof(float));

	/* Configure scratch VAO: vec3 pos only, stride 12 */
	glVertexArrayAttribFormat(gl_scratch_vao, 0, 3, GL_FLOAT, GL_FALSE, 0);
	glVertexArrayVertexBuffer(gl_scratch_vao, 0, gl_scratch_vbo, 0, 12);
	glVertexArrayAttribBinding(gl_scratch_vao, 0, 0);
	glEnableVertexArrayAttrib(gl_scratch_vao, 0);
	glDisableVertexArrayAttrib(gl_scratch_vao, 1);
	glDisableVertexArrayAttrib(gl_scratch_vao, 2);

	GL_UseShader(&sh_beam);

	Mat4_Identity(identity);
	if (sh_beam.u_model >= 0)
		glUniformMatrix4fv(sh_beam.u_model, 1, GL_FALSE, identity);
	if (sh_beam.u_color >= 0)
		glUniform4f(sh_beam.u_color, r, g, b, e->alpha);

	glEnable(GL_BLEND);
	qglDepthMask(GL_FALSE);

	glBindVertexArray(gl_scratch_vao);
	glDrawArrays(GL_TRIANGLES, 0, vi / 3);

	glDisable(GL_BLEND);
	qglDepthMask(GL_TRUE);
}

//===================================================================


void	R_BeginRegistration (char *map);
struct model_s	*R_RegisterModel (char *name);
struct image_s	*R_RegisterSkin (char *name);
void R_SetSky (char *name, float rotate, vec3_t axis);
void	R_EndRegistration (void);

void	R_RenderFrame (refdef_t *fd);

struct image_s	*Draw_FindPic (char *name);

void	Draw_Pic (int x, int y, char *name);
void	Draw_Char (int x, int y, int c);
void	Draw_TileClear (int x, int y, int w, int h, char *name);
void	Draw_Fill (int x, int y, int w, int h, int c);
void	Draw_FadeScreen (void);

/*
@@@@@@@@@@@@@@@@@@@@@
GetRefAPI
@@@@@@@@@@@@@@@@@@@@@
*/
refexport_t GetRefAPI (refimport_t rimp )
{
	refexport_t	re;

	ri = rimp;

	re.api_version = API_VERSION;

	re.BeginRegistration = R_BeginRegistration;
	re.RegisterModel     = R_RegisterModel;
	re.RegisterSkin      = R_RegisterSkin;
	re.RegisterPic       = Draw_FindPic;
	re.SetSky            = R_SetSky;
	re.EndRegistration   = R_EndRegistration;

	re.RenderFrame = R_RenderFrame;

	re.DrawGetPicSize  = Draw_GetPicSize;
	re.DrawPic         = Draw_Pic;
	re.DrawStretchPic  = Draw_StretchPic;
	re.DrawChar        = Draw_Char;
	re.DrawTileClear   = Draw_TileClear;
	re.DrawFill        = Draw_Fill;
	re.DrawFadeScreen  = Draw_FadeScreen;

	re.DrawStretchRaw = Draw_StretchRaw;

	re.Init     = R_Init;
	re.Shutdown = R_Shutdown;

	re.CinematicSetPalette = R_SetPalette;
	re.BeginFrame = R_BeginFrame;
	re.EndFrame   = GLimp_EndFrame;

	re.AppActivate = GLimp_AppActivate;

	Swap_Init();

	return re;
}


#ifndef REF_HARD_LINKED
/* These stubs let q_shared.c and q_shwin.c link when ref_gl is a DLL */
void Sys_Error (char *error, ...)
{
	va_list		argptr;
	char		text[1024];

	va_start (argptr, error);
	vsprintf (text, error, argptr);
	va_end (argptr);

	ri.Sys_Error (ERR_FATAL, "%s", text);
}

void Com_Printf (char *fmt, ...)
{
	va_list		argptr;
	char		text[1024];

	va_start (argptr, fmt);
	vsprintf (text, fmt, argptr);
	va_end (argptr);

	ri.Con_Printf (PRINT_ALL, "%s", text);
}

#endif
