#ifndef __GL_MATH_H__
#define __GL_MATH_H__

#include <math.h>
#include <string.h>

/* Column-major 4x4 float matrix, compatible with GLSL mat4 layout */
typedef float mat4_t[16];

/* mat4[col*4 + row] */

static inline void Mat4_Identity(mat4_t m) {
    memset(m, 0, sizeof(mat4_t));
    m[0]=m[5]=m[10]=m[15]=1.0f;
}

static inline void Mat4_Copy(mat4_t dst, const mat4_t src) {
    memcpy(dst, src, sizeof(mat4_t));
}

/* dst = a * b  (both column-major) */
static inline void Mat4_Multiply(mat4_t dst, const mat4_t a, const mat4_t b) {
    /* implement standard 4x4 matrix multiply */
    /* dst[c*4+r] = sum_k a[k*4+r]*b[c*4+k] */
    int r,c,k;
    mat4_t tmp;
    for(c=0;c<4;c++) for(r=0;r<4;r++) {
        float s=0.0f;
        for(k=0;k<4;k++) s += a[k*4+r]*b[c*4+k];
        tmp[c*4+r]=s;
    }
    memcpy(dst, tmp, sizeof(mat4_t));
}

/* Frustum projection matrix (right-handed, maps z to [-1,1]) */
static inline void Mat4_Frustum(mat4_t m, float l, float r, float b, float t, float n, float f) {
    memset(m, 0, sizeof(mat4_t));
    m[0]  =  2.0f*n/(r-l);
    m[5]  =  2.0f*n/(t-b);
    m[8]  =  (r+l)/(r-l);
    m[9]  =  (t+b)/(t-b);
    m[10] = -(f+n)/(f-n);
    m[11] = -1.0f;
    m[14] = -2.0f*f*n/(f-n);
}

/* Orthographic projection */
static inline void Mat4_Ortho(mat4_t m, float l, float r, float b, float t, float n, float f) {
    memset(m, 0, sizeof(mat4_t));
    m[0]  =  2.0f/(r-l);
    m[5]  =  2.0f/(t-b);
    m[10] = -2.0f/(f-n);
    m[12] = -(r+l)/(r-l);
    m[13] = -(t+b)/(t-b);
    m[14] = -(f+n)/(f-n);
    m[15] =  1.0f;
}

/* In-place translate */
static inline void Mat4_Translate(mat4_t m, float x, float y, float z) {
    m[12] += m[0]*x + m[4]*y + m[8]*z;
    m[13] += m[1]*x + m[5]*y + m[9]*z;
    m[14] += m[2]*x + m[6]*y + m[10]*z;
    m[15] += m[3]*x + m[7]*y + m[11]*z;
}

/* Rotation around X axis (angle in degrees) */
static inline void Mat4_RotateX(mat4_t m, float deg) {
    float r = deg * (float)(3.14159265358979323846 / 180.0);
    float c = cosf(r), s = sinf(r);
    mat4_t rot; Mat4_Identity(rot);
    rot[5]=c; rot[9]=-s; rot[6]=s; rot[10]=c;
    { mat4_t tmp; Mat4_Multiply(tmp, m, rot); Mat4_Copy(m, tmp); }
}

/* Rotation around Y axis */
static inline void Mat4_RotateY(mat4_t m, float deg) {
    float r = deg * (float)(3.14159265358979323846 / 180.0);
    float c = cosf(r), s = sinf(r);
    mat4_t rot; Mat4_Identity(rot);
    rot[0]=c; rot[8]=s; rot[2]=-s; rot[10]=c;
    { mat4_t tmp; Mat4_Multiply(tmp, m, rot); Mat4_Copy(m, tmp); }
}

/* Rotation around Z axis */
static inline void Mat4_RotateZ(mat4_t m, float deg) {
    float r = deg * (float)(3.14159265358979323846 / 180.0);
    float c = cosf(r), s = sinf(r);
    mat4_t rot; Mat4_Identity(rot);
    rot[0]=c; rot[4]=-s; rot[1]=s; rot[5]=c;
    { mat4_t tmp; Mat4_Multiply(tmp, m, rot); Mat4_Copy(m, tmp); }
}

static inline void Mat4_Scale(mat4_t m, float x, float y, float z) {
    mat4_t s; Mat4_Identity(s);
    s[0]=x; s[5]=y; s[10]=z;
    { mat4_t tmp; Mat4_Multiply(tmp, m, s); Mat4_Copy(m, tmp); }
}

/* Rotation around an arbitrary axis (angle in degrees, axis need not be unit length) */
static inline void Mat4_RotateAxis(mat4_t m, float deg, float ax, float ay, float az) {
    float r = deg * (float)(3.14159265358979323846 / 180.0);
    float c = cosf(r), s = sinf(r), ic = 1.0f - c;
    float len = sqrtf(ax*ax + ay*ay + az*az);
    mat4_t rot;
    float nx, ny, nz;
    if (len < 1e-6f) return;
    nx = ax/len; ny = ay/len; nz = az/len;
    Mat4_Identity(rot);
    rot[0]  = c + nx*nx*ic;
    rot[1]  = ny*nx*ic + nz*s;
    rot[2]  = nz*nx*ic - ny*s;
    rot[4]  = nx*ny*ic - nz*s;
    rot[5]  = c + ny*ny*ic;
    rot[6]  = nz*ny*ic + nx*s;
    rot[8]  = nx*nz*ic + ny*s;
    rot[9]  = ny*nz*ic - nx*s;
    rot[10] = c + nz*nz*ic;
    { mat4_t tmp; Mat4_Multiply(tmp, m, rot); Mat4_Copy(m, tmp); }
}

#endif /* __GL_MATH_H__ */
