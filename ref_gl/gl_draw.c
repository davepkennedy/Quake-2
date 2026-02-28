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
** gl_draw.c - OpenGL 4.5 Core Profile 2D rendering
**
** All Draw_* functions use the persistent-mapped 2D ring buffer (gl_vbo.c)
** together with the sh_draw2d shader.  Textures are bound with
** glBindTextureUnit(0, ...).  State is batched: we only flush when the
** bound texture or u_has_texture flag changes.
**
** sh_draw2d vertex layout (draw2d_vert_t, 32 bytes):
**   attrib 0: vec2 pos   (screen space, matched to ortho proj)
**   attrib 1: vec2 uv
**   attrib 2: vec4 color
*/

#include "gl_local.h"

image_t		*draw_chars;		/* conchars atlas */

extern qboolean	scrap_dirty;
void Scrap_Upload (void);

/* Scratch GL texture for cinematic frames */
static GLuint	s_cine_tex  = 0;

/* Batching state - flush when either of these changes */
static int		s_cur_texnum  = -1;
static float	s_cur_has_tex = -1.0f;

/* ================================================================
   Internal helpers
   ================================================================ */

/*
** GL_Invalidate2DBatch
**
** Clears the cached 2D texture/state so the next Set2D call unconditionally
** rebinds.  Must be called after any 3D rendering pass that may have rebound
** texture unit 0, so that the first HUD draw of the new frame re-establishes
** the correct texture.
*/
void GL_Invalidate2DBatch(void)
{
	s_cur_texnum  = -1;
	s_cur_has_tex = -1.0f;
}

/*
** Set2D
**
** Flush pending vertices, then bind a new texture and set u_has_texture.
** Call before the first quad of a new texture/state combination.
*/
static void Set2D(int texnum, float has_texture)
{
	if (texnum != s_cur_texnum || has_texture != s_cur_has_tex)
	{
		GL_Flush2D();
		s_cur_texnum  = texnum;
		s_cur_has_tex = has_texture;

		if (has_texture > 0.5f && texnum > 0)
			glBindTextureUnit(0, (GLuint)texnum);

		if (sh_draw2d.u_has_texture >= 0)
			glUniform1f(sh_draw2d.u_has_texture, has_texture);
	}
}

/*
** Push2DQuad
**
** Append 6 vertices (2 triangles) into the 2D ring buffer.
** Caller must call Set2D() first to flush on state change.
*/
static void Push2DQuad(
	float x0, float y0, float x1, float y1,
	float s0, float t0, float s1, float t1,
	float r,  float g,  float b,  float a)
{
	draw2d_vert_t *v = GL_Reserve2D(6);
	if (!v) return;

	/* triangle 1: TL, TR, BR */
	v[0].x=x0; v[0].y=y0; v[0].s=s0; v[0].t=t0; v[0].r=r; v[0].g=g; v[0].b=b; v[0].a=a;
	v[1].x=x1; v[1].y=y0; v[1].s=s1; v[1].t=t0; v[1].r=r; v[1].g=g; v[1].b=b; v[1].a=a;
	v[2].x=x1; v[2].y=y1; v[2].s=s1; v[2].t=t1; v[2].r=r; v[2].g=g; v[2].b=b; v[2].a=a;
	/* triangle 2: TL, BR, BL */
	v[3]=v[0];
	v[4]=v[2];
	v[5].x=x0; v[5].y=y1; v[5].s=s0; v[5].t=t1; v[5].r=r; v[5].g=g; v[5].b=b; v[5].a=a;
}

/* ================================================================
   Public API
   ================================================================ */

/*
===============
Draw_InitLocal
===============
*/
void Draw_InitLocal (void)
{
	draw_chars = GL_FindImage ("pics/conchars.pcx", it_pic);

	/* Reset batch state */
	s_cur_texnum  = -1;
	s_cur_has_tex = -1.0f;
}

/*
=============
Draw_FindPic
=============
*/
image_t *Draw_FindPic (char *name)
{
	image_t	*gl;
	char	fullname[MAX_QPATH];

	if (name[0] != '/' && name[0] != '\\')
	{
		Com_sprintf (fullname, sizeof(fullname), "pics/%s.pcx", name);
		gl = GL_FindImage (fullname, it_pic);
	}
	else
		gl = GL_FindImage (name+1, it_pic);

	return gl;
}

/*
=============
Draw_GetPicSize
=============
*/
void Draw_GetPicSize (int *w, int *h, char *pic)
{
	image_t *gl;

	gl = Draw_FindPic (pic);
	if (!gl)
	{
		*w = *h = -1;
		return;
	}
	*w = gl->width;
	*h = gl->height;
}

/*
================
Draw_Char

Draws one 8*8 graphics character from the conchars atlas.
Character 32 (space) and chars with y <= -8 are silently skipped.
================
*/
void Draw_Char (int x, int y, int num)
{
	int		row, col;
	float	frow, fcol, size;

	num &= 255;

	if ( (num&127) == 32 )
		return;		/* space */

	if (y <= -8)
		return;		/* totally off screen */

	row  = num >> 4;
	col  = num & 15;
	frow = row  * 0.0625f;
	fcol = col  * 0.0625f;
	size =        0.0625f;

	GL_UseShader(&sh_draw2d);
	Set2D(draw_chars->texnum, 1.0f);
	Push2DQuad((float)x,     (float)y,
	           (float)(x+8), (float)(y+8),
	           fcol,        frow,
	           fcol + size, frow + size,
	           1, 1, 1, 1);
}

/*
=============
Draw_StretchPic
=============
*/
void Draw_StretchPic (int x, int y, int w, int h, char *pic)
{
	image_t *gl;

	gl = Draw_FindPic (pic);
	if (!gl)
	{
		ri.Con_Printf (PRINT_ALL, "Can't find pic: %s\n", pic);
		return;
	}

	if (scrap_dirty)
		Scrap_Upload ();

	GL_UseShader(&sh_draw2d);
	Set2D(gl->texnum, 1.0f);
	Push2DQuad((float)x,     (float)y,
	           (float)(x+w), (float)(y+h),
	           gl->sl, gl->tl, gl->sh, gl->th,
	           1, 1, 1, 1);
}

/*
=============
Draw_Pic
=============
*/
void Draw_Pic (int x, int y, char *pic)
{
	image_t *gl;

	gl = Draw_FindPic (pic);
	if (!gl)
	{
		ri.Con_Printf (PRINT_ALL, "Can't find pic: %s\n", pic);
		return;
	}
	if (scrap_dirty)
		Scrap_Upload ();

	GL_UseShader(&sh_draw2d);
	Set2D(gl->texnum, 1.0f);
	Push2DQuad((float)x,            (float)y,
	           (float)(x+gl->width),(float)(y+gl->height),
	           gl->sl, gl->tl, gl->sh, gl->th,
	           1, 1, 1, 1);
}

/*
=============
Draw_TileClear

This repeats a 64*64 tile graphic to fill the screen around a sized down
refresh window.
=============
*/
void Draw_TileClear (int x, int y, int w, int h, char *pic)
{
	image_t	*image;

	image = Draw_FindPic (pic);
	if (!image)
	{
		ri.Con_Printf (PRINT_ALL, "Can't find pic: %s\n", pic);
		return;
	}

	GL_UseShader(&sh_draw2d);
	Set2D(image->texnum, 1.0f);
	Push2DQuad((float)x,     (float)y,
	           (float)(x+w), (float)(y+h),
	           x/64.0f,        y/64.0f,
	           (float)(x+w)/64.0f, (float)(y+h)/64.0f,
	           1, 1, 1, 1);
}

/*
=============
Draw_Fill

Fills a box of pixels with a single colour from the game palette.
=============
*/
void Draw_Fill (int x, int y, int w, int h, int c)
{
	union
	{
		unsigned	c;
		byte		v[4];
	} color;

	if ( (unsigned)c > 255)
		ri.Sys_Error (ERR_FATAL, "Draw_Fill: bad color");

	color.c = d_8to24table[c];

	GL_UseShader(&sh_draw2d);
	Set2D(0, 0.0f);   /* no texture */
	Push2DQuad((float)x,     (float)y,
	           (float)(x+w), (float)(y+h),
	           0, 0, 1, 1,
	           color.v[0]/255.0f,
	           color.v[1]/255.0f,
	           color.v[2]/255.0f,
	           1.0f);
}

/*
================
Draw_FadeScreen
================
*/
void Draw_FadeScreen (void)
{
	GL_UseShader(&sh_draw2d);
	qglEnable(GL_BLEND);

	Set2D(0, 0.0f);   /* no texture */
	Push2DQuad(0,                 0,
	           (float)vid.width,  (float)vid.height,
	           0, 0, 1, 1,
	           0, 0, 0, 0.8f);
	GL_Flush2D();

	qglDisable(GL_BLEND);
}

/*
=============
Draw_StretchRaw

Draws a raw cinematic frame (palettised input, RGBA output).
=============
*/
extern unsigned	r_rawpalette[256];

void Draw_StretchRaw (int x, int y, int w, int h, int cols, int rows, byte *data)
{
	unsigned	image32[256*256];
	int			i, j, trows;
	byte		*source;
	int			frac, fracstep;
	float		hscale;
	int			row;
	float		t;

	if (rows <= 256)
	{
		hscale = 1;
		trows  = rows;
	}
	else
	{
		hscale = rows / 256.0f;
		trows  = 256;
	}
	t = rows * hscale / 256.0f;

	/* Expand 8-bit palettised frame to RGBA */
	{
		unsigned *dest;
		for (i = 0; i < trows; i++)
		{
			row      = (int)(i * hscale);
			if (row > rows)
				break;
			source   = data + cols * row;
			dest     = &image32[i * 256];
			fracstep = cols * 0x10000 / 256;
			frac     = fracstep >> 1;
			for (j = 0; j < 256; j++)
			{
				dest[j] = r_rawpalette[source[frac >> 16]];
				frac   += fracstep;
			}
		}
	}

	/* Create or reuse the cinematic texture */
	if (!s_cine_tex)
	{
		glCreateTextures(GL_TEXTURE_2D, 1, &s_cine_tex);
		glTextureStorage2D(s_cine_tex, 1, GL_RGBA8, 256, 256);
		glTextureParameteri(s_cine_tex, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTextureParameteri(s_cine_tex, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	}

	glTextureSubImage2D(s_cine_tex, 0,
	                    0, 0, 256, 256,
	                    GL_RGBA, GL_UNSIGNED_BYTE, image32);

	GL_UseShader(&sh_draw2d);
	Set2D((int)s_cine_tex, 1.0f);
	Push2DQuad((float)x,     (float)y,
	           (float)(x+w), (float)(y+h),
	           0,    0,
	           1.0f, t,
	           1, 1, 1, 1);
	GL_Flush2D();
}
