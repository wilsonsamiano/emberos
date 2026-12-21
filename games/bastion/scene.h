/* scene.h - the small 3D renderer of Bastion: flat-shaded models built from
 * boxes, cylinders, rings and crystals, projected here and handed to SDL as
 * triangles sorted back to front (no OpenGL code of its own, so it runs
 * wherever the other built-in games do). Colours are kept linear, as in the
 * three.js original, and lit by one sun and a sky light. */
#ifndef SCENE_H
#define SCENE_H
#include "eg.h"

#define PI 3.14159265f
typedef struct { float x, y, z; } V3;
typedef struct { float r, g, b; } Lin;                  /* a linear colour */
typedef struct { float m[9]; V3 t; } Xf;                /* rotation/scale (rows) and move */
typedef struct { Lin col, emi; int unlit; } Material;

static inline V3 v3(float x, float y, float z) { return (V3){x, y, z}; }
static inline V3 vadd(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 vsub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 vmul(V3 a, float k) { return v3(a.x * k, a.y * k, a.z * k); }
static inline float vdot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 vcross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline V3 vnorm(V3 a) { float l = sqrtf(vdot(a, a)); return l > 1e-9f ? vmul(a, 1 / l) : v3(0, 1, 0); }
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

static const Xf XF_ID = {{1, 0, 0, 0, 1, 0, 0, 0, 1}, {0, 0, 0}};
static inline V3 xf_dir(const Xf *a, V3 v) {
    return v3(a->m[0] * v.x + a->m[1] * v.y + a->m[2] * v.z, a->m[3] * v.x + a->m[4] * v.y + a->m[5] * v.z, a->m[6] * v.x + a->m[7] * v.y + a->m[8] * v.z);
}
static inline V3 xf_pt(const Xf *a, V3 v) { return vadd(xf_dir(a, v), a->t); }
static Xf xf_mul(Xf a, Xf b) {
    Xf r;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r.m[i * 3 + j] = a.m[i * 3] * b.m[j] + a.m[i * 3 + 1] * b.m[3 + j] + a.m[i * 3 + 2] * b.m[6 + j];
    r.t = xf_pt(&a, b.t);
    return r;
}
static Xf xf_move(float x, float y, float z) { Xf r = XF_ID; r.t = v3(x, y, z); return r; }
static Xf xf_scale(float x, float y, float z) { Xf r = XF_ID; r.m[0] = x; r.m[4] = y; r.m[8] = z; return r; }
/* as three.js: turned about z, then y, then x */
static Xf xf_rot(float x, float y, float z) {
    float cx = cosf(x), sx = sinf(x), cy = cosf(y), sy = sinf(y), cz = cosf(z), sz = sinf(z);
    Xf rx = {{1, 0, 0, 0, cx, -sx, 0, sx, cx}, {0, 0, 0}}, ry = {{cy, 0, sy, 0, 1, 0, -sy, 0, cy}, {0, 0, 0}}, rz = {{cz, -sz, 0, sz, cz, 0, 0, 0, 1}, {0, 0, 0}};
    return xf_mul(rx, xf_mul(ry, rz));
}

/* ---------- colours ---------- */
static Uint8 srgb_lut[1025];
static float to_lin(int c) { float v = c / 255.0f; return v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f); }
static Lin hexlin(unsigned h) { return (Lin){to_lin(h >> 16 & 255), to_lin(h >> 8 & 255), to_lin(h & 255)}; }
static Lin lmix(Lin a, Lin b, float t) { return (Lin){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
static Lin lmul(Lin a, float k) { return (Lin){a.r * k, a.g * k, a.b * k}; }
static inline Uint8 srgb1(float v) { return srgb_lut[v <= 0 ? 0 : v >= 1 ? 1024 : (int)(v * 1024 + 0.5f)]; }
static inline SDL_Color lin_out(Lin c, int a) { return (SDL_Color){srgb1(c.r), srgb1(c.g), srgb1(c.b), (Uint8)a}; }
static Col lin_col(Lin c) { return RGB(srgb1(c.r), srgb1(c.g), srgb1(c.b)); }

static const V3 SUN = {0.3989f, 0.8476f, 0.3490f};      /* (16, 34, 14), length 1 */
static Lin sky_ground;                                  /* the light from below: the background colour */
static Lin lit(const Material *m, V3 n) {
    if (m->unlit) return m->col;
    float s = vdot(n, SUN), h = n.y * 0.5f + 0.5f;
    s = s > 0 ? s * 0.60f : 0;
    const float k = 0.36f;
    return (Lin){m->col.r * (s + k * (sky_ground.r + (1 - sky_ground.r) * h)) + m->emi.r,
                 m->col.g * (s + k * (sky_ground.g + (1 - sky_ground.g) * h)) + m->emi.g,
                 m->col.b * (s + k * (sky_ground.b + (1 - sky_ground.b) * h)) + m->emi.b};
}

/* ---------- the camera ---------- */
typedef struct { V3 pos, right, up, fwd; float k, cx, cy; int ortho; } Camera;
static Camera cam;
static inline float cam_depth(V3 p) { return vdot(vsub(p, cam.pos), cam.fwd); }
static inline SDL_FPoint project(V3 p) {
    V3 d = vsub(p, cam.pos);
    float z = cam.ortho ? 1 : vdot(d, cam.fwd), k = cam.k / (z < 0.1f ? 0.1f : z);
    return (SDL_FPoint){cam.cx + vdot(d, cam.right) * k, cam.cy - vdot(d, cam.up) * k};
}
static void cam_look(V3 pos, V3 target) {
    cam.pos = pos;
    cam.fwd = vnorm(vsub(target, pos));
    cam.right = vnorm(vcross(cam.fwd, v3(0, 1, 0)));
    cam.up = vcross(cam.right, cam.fwd);
}

/* ---------- triangles on their way to SDL ---------- */
#define VB_MAX 24000
static SDL_Vertex vb[VB_MAX];
static int vb_n;
static SDL_BlendMode vb_mode = SDL_BLENDMODE_BLEND;
static void vb_flush(void) {
    if (vb_n) {
        SDL_SetRenderDrawBlendMode(eg.ren, vb_mode);
        SDL_RenderGeometry(eg.ren, NULL, vb, vb_n, NULL, 0);
    }
    vb_n = 0;
}
static void vb_blend(SDL_BlendMode m) { if (m != vb_mode) { vb_flush(); vb_mode = m; } }
static inline void tri2(SDL_FPoint a, SDL_FPoint b, SDL_FPoint c, SDL_Color ca, SDL_Color cb, SDL_Color cc) {
    if (vb_n + 3 > VB_MAX) vb_flush();
    SDL_Vertex *v = vb + vb_n;
    v[0] = (SDL_Vertex){a, ca, {0, 0}}; v[1] = (SDL_Vertex){b, cb, {0, 0}}; v[2] = (SDL_Vertex){c, cc, {0, 0}};
    vb_n += 3;
}
static void quad2(SDL_FPoint a, SDL_FPoint b, SDL_FPoint c, SDL_FPoint d, SDL_Color col) { tri2(a, b, c, col, col, col); tri2(a, c, d, col, col, col); }
/* a flat rectangle lying on the ground (x0..x1, z0..z1) at height y */
static void ground_quad(float x0, float z0, float x1, float z1, float y, SDL_Color c) {
    quad2(project(v3(x0, y, z0)), project(v3(x1, y, z0)), project(v3(x1, y, z1)), project(v3(x0, y, z1)), c);
}
/* a line between two points of the scene, w pixels wide */
static void line3(V3 a, V3 b, float w, SDL_Color c) {
    SDL_FPoint p = project(a), q = project(b);
    float dx = q.x - p.x, dy = q.y - p.y, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f) return;
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    quad2((SDL_FPoint){p.x + nx, p.y + ny}, (SDL_FPoint){q.x + nx, q.y + ny}, (SDL_FPoint){q.x - nx, q.y - ny}, (SDL_FPoint){p.x - nx, p.y - ny}, c);
}
/* a ring lying on the ground; r0 = 0 fills it */
static void ground_ring(float x, float z, float y, float r0, float r1, int n, SDL_Color c) {
    SDL_FPoint pi = {0, 0}, po = {0, 0};
    for (int i = 0; i <= n; i++) {
        float a = i * 2 * PI / n, ca = cosf(a), sa = sinf(a);
        SDL_FPoint o = project(v3(x + ca * r1, y, z + sa * r1)), in = project(v3(x + ca * r0, y, z + sa * r0));
        if (i) { if (r0 > 0) quad2(pi, po, o, in, c); else tri2(in, po, o, c, c, c); }
        pi = in; po = o;
    }
}
/* light: a soft disc added to what is there (on the screen, or flat on the ground) */
static void glow2(SDL_FPoint p, float r, Lin col, float a) {
    vb_blend(SDL_BLENDMODE_ADD);
    SDL_Color in = lin_out(col, (int)(255 * clampf(a, 0, 1))), mid = in, out = in;
    mid.a = (Uint8)(in.a * 0.30f); out.a = 0;
    SDL_FPoint pm = {0, 0}, po = {0, 0};
    for (int i = 0; i <= 14; i++) {
        float t = i * 2 * PI / 14, c = cosf(t), s = sinf(t);
        SDL_FPoint m = {p.x + c * r * 0.45f, p.y + s * r * 0.45f}, o = {p.x + c * r, p.y + s * r};
        if (i) { tri2(p, pm, m, in, mid, mid); tri2(pm, po, o, mid, out, out); tri2(pm, o, m, mid, out, mid); }
        pm = m; po = o;
    }
}
static void ground_glow(float x, float z, float y, float r, Lin col, float a) {
    vb_blend(SDL_BLENDMODE_ADD);
    SDL_Color in = lin_out(col, (int)(255 * a)), mid = in, out = in;
    mid.a = (Uint8)(in.a * 0.35f); out.a = 0;
    SDL_FPoint p = project(v3(x, y, z)), pm = {0, 0}, po = {0, 0};
    for (int i = 0; i <= 24; i++) {
        float t = i * 2 * PI / 24, c = cosf(t), s = sinf(t);
        SDL_FPoint m = project(v3(x + c * r * 0.45f, y, z + s * r * 0.45f)), o = project(v3(x + c * r, y, z + s * r));
        if (i) { tri2(p, pm, m, in, mid, mid); tri2(pm, po, o, mid, out, out); tri2(pm, o, m, mid, out, mid); }
        pm = m; po = o;
    }
    vb_blend(SDL_BLENDMODE_BLEND);
}
/* the shadow of something round (radius r) and h high, falling away from the sun */
static void shadow(float x, float z, float y, float r, float h, float top, int alpha) {
    SDL_FPoint p[14];
    float ox = -0.47f * h, oz = -0.41f * h, base = atan2f(oz, ox);
    for (int i = 0; i < 7; i++) {
        float a = base + PI / 2 + i * PI / 6, b = base - PI / 2 + i * PI / 6;
        p[i] = project(v3(x + cosf(a) * r, y, z + sinf(a) * r));
        p[7 + i] = project(v3(x + ox + cosf(b) * r * top, y, z + oz + sinf(b) * r * top));
    }
    SDL_Color c = {8, 8, 16, (Uint8)alpha};
    for (int i = 1; i < 13; i++) tri2(p[0], p[i], p[i + 1], c, c, c);
}

/* ---------- models ---------- */
enum { P_STILL, P_TURRET, P_SPIN, P_PARTS };            /* what a part does: nothing, aims, spins */
typedef struct { V3 v[3], n; short mat; Uint8 part, two_sided, skin; float key; } Tri;
typedef struct { Tri *t; int n, cap, still; } Mesh;     /* the first `still` triangles don't move, already sorted */

static Material mat_list[96];
static int mat_n;
static int mat_add(Lin c, float metal, Lin emi, float e) {
    mat_list[mat_n] = (Material){lmul(c, 1 - metal * 0.75f), lmul(emi, e), 0};
    return mat_n++;
}

static Mesh *mb;                /* the model being built, and how */
static Xf mb_x;
static int mb_mat, mb_part, mb_two, mb_skin;
/* centre: the outside of the face is away from it; or n given */
static void m_tri(V3 a, V3 b, V3 c, V3 out) {
    V3 n = vcross(vsub(b, a), vsub(c, a));
    if (vdot(n, n) < 1e-14f) return;
    a = xf_pt(&mb_x, a); b = xf_pt(&mb_x, b); c = xf_pt(&mb_x, c);
    out = xf_dir(&mb_x, out);
    n = vnorm(vcross(vsub(b, a), vsub(c, a)));
    if (vdot(n, out) < 0) n = vmul(n, -1);
    if (mb->n == mb->cap) {
        mb->cap = mb->cap ? mb->cap * 2 : 128;
        mb->t = realloc(mb->t, mb->cap * sizeof(Tri));
        if (!mb->t) { fprintf(stderr, "bastion: out of memory\n"); exit(1); }
    }
    mb->t[mb->n++] = (Tri){{a, b, c}, n, (short)mb_mat, (Uint8)mb_part, (Uint8)mb_two, (Uint8)mb_skin, 0};
}
static void m_quad(V3 a, V3 b, V3 c, V3 d, V3 out) { m_tri(a, b, c, out); m_tri(a, c, d, out); }
static void m_box(float w, float h, float d) {
    float x = w / 2, y = h / 2, z = d / 2;
    m_quad(v3(-x, y, -z), v3(x, y, -z), v3(x, y, z), v3(-x, y, z), v3(0, 1, 0));
    m_quad(v3(-x, -y, -z), v3(x, -y, -z), v3(x, -y, z), v3(-x, -y, z), v3(0, -1, 0));
    m_quad(v3(x, -y, -z), v3(x, y, -z), v3(x, y, z), v3(x, -y, z), v3(1, 0, 0));
    m_quad(v3(-x, -y, -z), v3(-x, y, -z), v3(-x, y, z), v3(-x, -y, z), v3(-1, 0, 0));
    m_quad(v3(-x, -y, z), v3(x, -y, z), v3(x, y, z), v3(-x, y, z), v3(0, 0, 1));
    m_quad(v3(-x, -y, -z), v3(x, -y, -z), v3(x, y, -z), v3(-x, y, -z), v3(0, 0, -1));
}
/* a turned shape: points (radius, height) going up the outside; `caps` closes the ends */
static void m_lathe(const float (*p)[2], int np, int n, int caps) {
    for (int i = 0; i < n; i++) {
        float a = i * 2 * PI / n, b = (i + 1) * 2 * PI / n, sa = sinf(a), ca = cosf(a), sb = sinf(b), cb = cosf(b), sm = sinf((a + b) / 2), cm = cosf((a + b) / 2);
        for (int k = 0; k + 1 < np; k++) {
            float r0 = p[k][0], y0 = p[k][1], r1 = p[k + 1][0], y1 = p[k + 1][1];
            m_quad(v3(sa * r0, y0, ca * r0), v3(sb * r0, y0, cb * r0), v3(sb * r1, y1, cb * r1), v3(sa * r1, y1, ca * r1), v3(sm * (y1 - y0), r0 - r1, cm * (y1 - y0)));
        }
        if (caps) {
            float r = p[np - 1][0], y = p[np - 1][1];
            m_tri(v3(0, y, 0), v3(sa * r, y, ca * r), v3(sb * r, y, cb * r), v3(0, 1, 0));
            r = p[0][0]; y = p[0][1];
            m_tri(v3(0, y, 0), v3(sa * r, y, ca * r), v3(sb * r, y, cb * r), v3(0, -1, 0));
        }
    }
}
static void m_cyl(float rt, float rb, float h, int n) { float p[2][2] = {{rb, -h / 2}, {rt, h / 2}}; m_lathe(p, 2, n, 1); }
static void m_cone(float r, float h, int n) { m_cyl(0, r, h, n); }
static void m_torus(float R, float r, int n) {          /* lying in x/y, as in three.js */
    for (int i = 0; i < n; i++) {
        float a = i * 2 * PI / n, b = (i + 1) * 2 * PI / n;
        for (int k = 0; k < 4; k++) {
            float u = k * PI / 2 + PI / 4, w = u + PI / 2, m = (u + w) / 2, am = (a + b) / 2;
            float r0 = R + cosf(u) * r, z0 = sinf(u) * r, r1 = R + cosf(w) * r, z1 = sinf(w) * r;
            m_quad(v3(cosf(a) * r0, sinf(a) * r0, z0), v3(cosf(b) * r0, sinf(b) * r0, z0), v3(cosf(b) * r1, sinf(b) * r1, z1), v3(cosf(a) * r1, sinf(a) * r1, z1),
                   v3(cosf(am) * cosf(m), sinf(am) * cosf(m), sinf(m)));
        }
    }
}
static void m_octa(float r) {
    for (int i = 0; i < 8; i++) {
        V3 a = v3(i & 1 ? r : -r, 0, 0), b = v3(0, i & 2 ? r : -r, 0), c = v3(0, 0, i & 4 ? r : -r);
        m_tri(a, b, c, vadd(a, vadd(b, c)));
    }
}
static void m_ico(float r, int fine) {
    static const signed char F[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
                                         {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    const float t = 1.618034f;
    const V3 P[12] = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    for (int i = 0; i < 20; i++) {
        V3 a = vmul(vnorm(P[F[i][0]]), r), b = vmul(vnorm(P[F[i][1]]), r), c = vmul(vnorm(P[F[i][2]]), r);
        if (!fine) { m_tri(a, b, c, vadd(a, vadd(b, c))); continue; }
        V3 ab = vmul(vnorm(vadd(a, b)), r), bc = vmul(vnorm(vadd(b, c)), r), ca = vmul(vnorm(vadd(c, a)), r);
        m_tri(a, ab, ca, a); m_tri(ab, b, bc, b); m_tri(ca, bc, c, c); m_tri(ab, bc, ca, vadd(ab, vadd(bc, ca)));
    }
}
static int tri_cmp(const void *a, const void *b) { float x = ((const Tri *)a)->key, y = ((const Tri *)b)->key; return x < y ? 1 : x > y ? -1 : 0; }
static void mesh_begin(Mesh *m) { memset(m, 0, sizeof *m); mb = m; mb_x = XF_ID; mb_part = mb_two = mb_skin = 0; }
/* still parts are sorted once: the camera never moves */
static void mesh_end(void) {
    Tri *o = malloc((mb->n ? mb->n : 1) * sizeof(Tri));
    if (!o) return;
    int n = 0;
    for (int i = 0; i < mb->n; i++) if (mb->t[i].part == P_STILL && (mb->t[i].two_sided || vdot(mb->t[i].n, cam.fwd) < 0.12f)) o[n++] = mb->t[i];
    mb->still = n;
    for (int i = 0; i < mb->n; i++) if (mb->t[i].part != P_STILL) o[n++] = mb->t[i];
    for (int i = 0; i < mb->still; i++) o[i].key = vdot(vadd(o[i].v[0], vadd(o[i].v[1], o[i].v[2])), cam.fwd);
    qsort(o, mb->still, sizeof(Tri), tri_cmp);
    free(mb->t);
    mb->t = o; mb->n = n; mb->cap = n;
}

typedef struct { float key; SDL_FPoint p[3]; SDL_Color c; } OutTri;
static OutTri out_t[2400];
static int out_cmp(const void *a, const void *b) { float x = ((const OutTri *)a)->key, y = ((const OutTri *)b)->key; return x < y ? 1 : x > y ? -1 : 0; }

/* draw a model: x[part] places each kind of part; skin: a material that takes
   over the body (a hit, or frozen), -1 for none; tint: all of it in one see-through colour */
static void mesh_draw(const Mesh *m, const Xf x[P_PARTS], int skin, const SDL_Color *tint) {
    vb_blend(SDL_BLENDMODE_BLEND);
    int n = 0;
    for (int i = 0; i < m->n; i++) {
        const Tri *t = &m->t[i];
        const Xf *w = &x[t->part];
        V3 a = xf_pt(w, t->v[0]), nn = t->part == P_STILL && m->still == m->n ? xf_dir(w, t->n) : vnorm(xf_dir(w, t->n));
        float face = vdot(nn, vsub(a, cam.ortho ? vsub(a, cam.fwd) : cam.pos));
        if (face > 0) { if (!t->two_sided) continue; nn = vmul(nn, -1); }
        V3 b = xf_pt(w, t->v[1]), c = xf_pt(w, t->v[2]);
        SDL_Color col = tint ? *tint : lin_out(lit(&mat_list[t->skin && skin >= 0 ? skin : t->mat], nn), 255);
        if (i < m->still) { tri2(project(a), project(b), project(c), col, col, col); continue; }
        if (n < 2400) out_t[n++] = (OutTri){cam_depth(vadd(a, vadd(b, c))), {project(a), project(b), project(c)}, col};
    }
    if (n) qsort(out_t, n, sizeof *out_t, out_cmp);
    for (int i = 0; i < n; i++) tri2(out_t[i].p[0], out_t[i].p[1], out_t[i].p[2], out_t[i].c, out_t[i].c, out_t[i].c);
}
static void mesh_draw1(const Mesh *m, Xf x, int skin, const SDL_Color *tint) { Xf p[P_PARTS] = {x, x, x}; mesh_draw(m, p, skin, tint); }
#endif
