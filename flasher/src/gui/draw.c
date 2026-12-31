/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "draw.h"
#include <SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SDL_Renderer *R;
static char font_path[1024];
static float S = 1, OX, OY;
static SDL_Texture *logo;
static int logo_w, logo_h;

/* fonts by pixel size */
#define NFONTS 24
static struct { int px; TTF_Font *f; } fonts[NFONTS];

/* rendered text, white, tinted when drawn */
#define NTEXT 512
static struct { char *s; int px; SDL_Texture *t; int w, h; unsigned used; } texts[NTEXT];
static unsigned frame_no;

int d_init(SDL_Renderer *r, const char *font, const char *logo_png) {
    R = r;
    snprintf(font_path, sizeof font_path, "%s", font);
    if (TTF_Init()) return -1;
    TTF_Font *t = TTF_OpenFont(font_path, 12);
    if (!t) return -1;
    TTF_CloseFont(t);
    SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_BLEND);
    if (logo_png) {
        SDL_Surface *s = SDL_LoadBMP(logo_png);
        if (s) {
            logo = SDL_CreateTextureFromSurface(R, s);
            logo_w = s->w;
            logo_h = s->h;
            SDL_FreeSurface(s);
            if (logo) SDL_SetTextureScaleMode(logo, SDL_ScaleModeBest);
        }
    }
    return 0;
}

static void clear_text(void) {
    for (int i = 0; i < NTEXT; i++) {
        if (texts[i].t) SDL_DestroyTexture(texts[i].t);
        free(texts[i].s);
        memset(&texts[i], 0, sizeof texts[i]);
    }
}

static void clear_fonts(void) {
    for (int i = 0; i < NFONTS; i++) {
        if (fonts[i].f) TTF_CloseFont(fonts[i].f);
        fonts[i].f = NULL;
        fonts[i].px = 0;
    }
}

void d_quit(void) {
    clear_text();
    clear_fonts();
    if (logo) SDL_DestroyTexture(logo);
    TTF_Quit();
}

void d_frame(void) {
    int ow, oh;
    SDL_GetRendererOutputSize(R, &ow, &oh);
    float s = fminf(ow / PAGE_W, oh / PAGE_H);
    if (s <= 0) s = 1;
    if (fabsf(s - S) > 0.001f) { clear_text(); clear_fonts(); }
    S = s;
    OX = (ow - PAGE_W * S) / 2;
    OY = (oh - PAGE_H * S) / 2;
    frame_no++;
}

void d_to_page(int wx, int wy, float *px, float *py) {
    /* mouse positions are in window points; the renderer may have more pixels */
    int ow, oh, ww, wh;
    SDL_GetRendererOutputSize(R, &ow, &oh);
    SDL_Window *w = SDL_RenderGetWindow(R);
    SDL_GetWindowSize(w, &ww, &wh);
    float kx = ww ? (float)ow / ww : 1, ky = wh ? (float)oh / wh : 1;
    *px = (wx * kx - OX) / S;
    *py = (wy * ky - OY) / S;
}

void d_pointer(float *px, float *py) {
    int x, y;
    SDL_GetMouseState(&x, &y);
    d_to_page(x, y, px, py);
}

void d_clip(float x, float y, float w, float h) {
    int x0 = (int)floorf(OX + x * S), y0 = (int)floorf(OY + y * S);
    SDL_Rect c = {x0, y0, (int)ceilf(OX + (x + w) * S) - x0, (int)ceilf(OY + (y + h) * S) - y0};
    SDL_RenderSetClipRect(R, &c);
}

void d_clip_off(void) { SDL_RenderSetClipRect(R, NULL); }

Col d_mix(Col a, Col b, float t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return (Col){(Uint8)(a.r + (b.r - a.r) * t), (Uint8)(a.g + (b.g - a.g) * t), (Uint8)(a.b + (b.b - a.b) * t),
                 (Uint8)(a.a + (b.a - a.a) * t)};
}

Col d_alpha(Col c, Uint8 a) { c.a = (Uint8)(c.a * a / 255); return c; }

/* ---------- shapes, as triangles with a one-pixel soft edge ---------- */

typedef struct { float x, y; } P;
#define MAXP 256

static SDL_Vertex V[MAXP * 12];
static int nv;

static SDL_Color sc(Col c) { return (SDL_Color){c.r, c.g, c.b, c.a}; }

static void tri(P a, Col ca, P b, Col cb, P c, Col cc) {
    if (nv + 3 > (int)(sizeof V / sizeof V[0])) return;
    V[nv++] = (SDL_Vertex){{a.x, a.y}, sc(ca), {0, 0}};
    V[nv++] = (SDL_Vertex){{b.x, b.y}, sc(cb), {0, 0}};
    V[nv++] = (SDL_Vertex){{c.x, c.y}, sc(cc), {0, 0}};
}

static void flush(void) {
    if (nv) SDL_RenderGeometry(R, NULL, V, nv, NULL, 0);
    nv = 0;
}

/* a quad strip between two outlines (closed or open) */
static void strip(const P *a, Col ca, const P *b, Col cb, int n, int closed) {
    int m = closed ? n : n - 1;
    for (int i = 0; i < m; i++) {
        int j = (i + 1) % n;
        tri(a[i], ca, a[j], ca, b[i], cb);
        tri(a[j], ca, b[j], cb, b[i], cb);
    }
}

/* outline of a rounded box in window pixels, clockwise */
static int round_pts(float x, float y, float w, float h, float rad, P *out) {
    x = x * S + OX; y = y * S + OY; w *= S; h *= S; rad *= S;
    if (rad > w / 2) rad = w / 2;
    if (rad > h / 2) rad = h / 2;
    if (rad < 0) rad = 0;
    int seg = rad < 1 ? 1 : (int)fminf(fmaxf(rad / 2, 4), 16);
    float cx[4] = {x + w - rad, x + w - rad, x + rad, x + rad};
    float cy[4] = {y + rad, y + h - rad, y + h - rad, y + rad};
    int n = 0;
    for (int k = 0; k < 4; k++)
        for (int i = 0; i <= seg; i++) {
            float a = (float)(-M_PI / 2 + k * M_PI / 2 + (M_PI / 2) * i / seg);
            P q = {cx[k] + cosf(a) * rad, cy[k] + sinf(a) * rad};
            /* skip repeated points (where corners meet on a circle): they have no direction */
            if (n && fabsf(q.x - out[n - 1].x) < 0.05f && fabsf(q.y - out[n - 1].y) < 0.05f) continue;
            out[n++] = q;
        }
    if (n > 1 && fabsf(out[0].x - out[n - 1].x) < 0.05f && fabsf(out[0].y - out[n - 1].y) < 0.05f) n--;
    return n;
}

/* moves every point of a closed outline outwards by d pixels */
static void grow(const P *in, P *out, int n, float d) {
    for (int i = 0; i < n; i++) {
        P a = in[(i + n - 1) % n], b = in[i], c = in[(i + 1) % n];
        float n1x = b.y - a.y, n1y = a.x - b.x, n2x = c.y - b.y, n2y = b.x - c.x;
        float l1 = sqrtf(n1x * n1x + n1y * n1y), l2 = sqrtf(n2x * n2x + n2y * n2y);
        if (l1 > 0) { n1x /= l1; n1y /= l1; }
        if (l2 > 0) { n2x /= l2; n2y /= l2; }
        float nx = n1x + n2x, ny = n1y + n2y, l = sqrtf(nx * nx + ny * ny);
        if (l < 1e-4f) { nx = n1x; ny = n1y; l = 1; }
        /* clockwise on screen (y down): (dy, -dx) points out */
        out[i] = (P){b.x + nx / l * d, b.y + ny / l * d};
    }
}

static void fill_pts(const P *p, int n, Col c) {
    P mid = {0, 0};
    for (int i = 0; i < n; i++) { mid.x += p[i].x; mid.y += p[i].y; }
    mid.x /= n; mid.y /= n;
    for (int i = 0; i < n; i++) tri(mid, c, p[i], c, p[(i + 1) % n], c);
    static P f[MAXP];
    grow(p, f, n, 1.0f);
    strip(p, c, f, d_alpha(c, 0), n, 1);
    flush();
}

void d_round(float x, float y, float w, float h, float rad, Col c) {
    static P p[MAXP];
    int n = round_pts(x, y, w, h, rad, p);
    fill_pts(p, n, c);
}

void d_round_border(float x, float y, float w, float h, float rad, float bw, Col c) {
    static P o[MAXP], i[MAXP], fo[MAXP], fi[MAXP];
    int n = round_pts(x, y, w, h, rad, o);
    int m = round_pts(x + bw, y + bw, w - 2 * bw, h - 2 * bw, rad - bw, i);
    if (m != n) {  /* inner corners too small to round: shrink the outline instead */
        grow(o, i, n, -bw * S);
    }
    strip(o, c, i, c, n, 1);
    grow(o, fo, n, 1.0f);
    grow(i, fi, n, -1.0f);
    strip(o, c, fo, d_alpha(c, 0), n, 1);
    strip(i, c, fi, d_alpha(c, 0), n, 1);
    flush();
}

void d_glow(float x, float y, float w, float h, float rad, float spread, Col c) {
    static P p[MAXP], q[MAXP];
    int n = round_pts(x, y, w, h, rad, p);
    grow(p, q, n, spread * S);
    strip(p, c, q, d_alpha(c, 0), n, 1);
    flush();
}

void d_rect(float x, float y, float w, float h, Col c) {
    SDL_SetRenderDrawColor(R, c.r, c.g, c.b, c.a);
    SDL_FRect r = {x * S + OX, y * S + OY, w * S, h * S};
    SDL_RenderFillRectF(R, &r);
}

void d_circle(float cx, float cy, float r, Col c) { d_round(cx - r, cy - r, 2 * r, 2 * r, r, c); }

void d_arc(float cx, float cy, float r, float thick, float a0, float a1, Col c) {
    static P o[MAXP], i[MAXP], fo[MAXP], fi[MAXP];
    int n = (int)fminf(fmaxf(fabsf(a1 - a0) * r * S / 3, 4), MAXP - 1);
    cx = cx * S + OX; cy = cy * S + OY; r *= S; thick *= S;
    for (int k = 0; k <= n; k++) {
        float a = a0 + (a1 - a0) * k / n;
        float sx = sinf(a), sy = -cosf(a);
        o[k] = (P){cx + sx * (r + thick / 2), cy + sy * (r + thick / 2)};
        i[k] = (P){cx + sx * (r - thick / 2), cy + sy * (r - thick / 2)};
        fo[k] = (P){cx + sx * (r + thick / 2 + 1), cy + sy * (r + thick / 2 + 1)};
        fi[k] = (P){cx + sx * (r - thick / 2 - 1), cy + sy * (r - thick / 2 - 1)};
    }
    strip(o, c, i, c, n + 1, 0);
    strip(o, c, fo, d_alpha(c, 0), n + 1, 0);
    strip(i, c, fi, d_alpha(c, 0), n + 1, 0);
    flush();
}

void d_line(float x0, float y0, float x1, float y1, float thick, Col c) {
    x0 = x0 * S + OX; y0 = y0 * S + OY; x1 = x1 * S + OX; y1 = y1 * S + OY; thick *= S;
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 1e-3f) return;
    float nx = -dy / l, ny = dx / l, h = thick / 2;
    P a[2] = {{x0 + nx * h, y0 + ny * h}, {x1 + nx * h, y1 + ny * h}};
    P b[2] = {{x0 - nx * h, y0 - ny * h}, {x1 - nx * h, y1 - ny * h}};
    P fa[2] = {{a[0].x + nx, a[0].y + ny}, {a[1].x + nx, a[1].y + ny}};
    P fb[2] = {{b[0].x - nx, b[0].y - ny}, {b[1].x - nx, b[1].y - ny}};
    strip(a, c, b, c, 2, 0);
    strip(a, c, fa, d_alpha(c, 0), 2, 0);
    strip(b, c, fb, d_alpha(c, 0), 2, 0);
    flush();
}

void d_logo(float x, float y, float h) {
    if (!logo || !logo_h) return;
    float w = h * logo_w / logo_h;
    SDL_FRect r = {x * S + OX, y * S + OY, w * S, h * S};
    SDL_RenderCopyF(R, logo, NULL, &r);
}

/* ---------- text ---------- */

static TTF_Font *font_px(int px) {
    if (px < 4) px = 4;
    int free_slot = -1;
    for (int i = 0; i < NFONTS; i++) {
        if (fonts[i].f && fonts[i].px == px) return fonts[i].f;
        if (!fonts[i].f && free_slot < 0) free_slot = i;
    }
    if (free_slot < 0) { clear_text(); clear_fonts(); free_slot = 0; }
    fonts[free_slot].f = TTF_OpenFont(font_path, px);
    fonts[free_slot].px = px;
    return fonts[free_slot].f;
}

static int px_of(float size) { return (int)lroundf(size * S); }

static int text_tex(const char *s, int px, SDL_Texture **t, int *w, int *h) {
    unsigned hsh = 2166136261u;
    for (const char *p = s; *p; p++) hsh = (hsh ^ (unsigned char)*p) * 16777619u;
    hsh = (hsh ^ (unsigned)px) * 16777619u;
    int slot = (int)(hsh % NTEXT), oldest = slot;
    for (int k = 0; k < 8; k++) {
        int i = (slot + k) % NTEXT;
        if (texts[i].s && texts[i].px == px && !strcmp(texts[i].s, s)) {
            texts[i].used = frame_no;
            *t = texts[i].t; *w = texts[i].w; *h = texts[i].h;
            return 0;
        }
        if (!texts[i].s) { oldest = i; break; }
        if (texts[i].used < texts[oldest].used) oldest = i;
    }
    TTF_Font *f = font_px(px);
    if (!f) return -1;
    SDL_Surface *sf = TTF_RenderUTF8_Blended(f, s, (SDL_Color){255, 255, 255, 255});
    if (!sf) return -1;
    SDL_Texture *tx = SDL_CreateTextureFromSurface(R, sf);
    int tw = sf->w, th = sf->h;
    SDL_FreeSurface(sf);
    if (!tx) return -1;
    if (texts[oldest].t) SDL_DestroyTexture(texts[oldest].t);
    free(texts[oldest].s);
    texts[oldest].s = strdup(s);
    texts[oldest].px = px;
    texts[oldest].t = tx;
    texts[oldest].w = tw;
    texts[oldest].h = th;
    texts[oldest].used = frame_no;
    *t = tx; *w = tw; *h = th;
    return 0;
}

float d_text_w(const char *s, float size) {
    if (!*s) return 0;
    TTF_Font *f = font_px(px_of(size));
    int w = 0, h = 0;
    if (f) TTF_SizeUTF8(f, s, &w, &h);
    return w / S;
}

float d_text(const char *s, float x, float y, float size, Col c, int align) {
    if (!s || !*s) return 0;
    SDL_Texture *t;
    int w, h;
    if (text_tex(s, px_of(size), &t, &w, &h)) return 0;
    float pw = w / S;
    if (align == AL_CENTER) x -= pw / 2;
    else if (align == AL_RIGHT) x -= pw;
    SDL_SetTextureColorMod(t, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(t, c.a);
    SDL_FRect r = {roundf(x * S + OX), roundf(y * S + OY), (float)w, (float)h};
    SDL_RenderCopyF(R, t, NULL, &r);
    return pw;
}

void d_fit(const char *s, float size, float w, char *out, size_t n) {
    snprintf(out, n, "%s", s);
    if (d_text_w(out, size) <= w) return;
    size_t l = strlen(out);
    while (l > 0) {
        l--;
        while (l > 0 && ((unsigned char)out[l] & 0xC0) == 0x80) l--;   /* whole UTF-8 characters */
        if (l + 4 > n) continue;
        memcpy(out + l, "...", 4);
        if (d_text_w(out, size) <= w) return;
    }
}

float d_text_wrap(const char *s, float x, float y, float w, float size, Col c, int align) {
    TTF_Font *f = font_px(px_of(size));
    float lh = f ? TTF_FontLineSkip(f) / S : size * 1.3f, yy = y;
    char line[1024];
    const char *p = s;
    while (*p) {
        /* take words while they fit */
        size_t best = 0, l = 0;
        const char *q = p;
        for (;;) {
            while (*q && *q != ' ' && *q != '\n') q++;
            l = (size_t)(q - p);
            if (l >= sizeof line) l = sizeof line - 1;
            memcpy(line, p, l);
            line[l] = 0;
            if (best && d_text_w(line, size) > w) break;
            best = l;
            if (!*q || *q == '\n') break;
            q++;
        }
        memcpy(line, p, best);
        line[best] = 0;
        d_text(line, align == AL_CENTER ? x + w / 2 : align == AL_RIGHT ? x + w : x, yy, size, c, align);
        yy += lh;
        p += best;
        if (*p == ' ' || *p == '\n') p++;
    }
    return yy - y;
}
