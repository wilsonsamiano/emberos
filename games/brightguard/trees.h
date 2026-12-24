/* Trees, several times as tall as the people under them: a trunk with roots
 * and limbs, and leaves in clumps that catch the light from the upper left.
 * These are the pictures for the map from above; those to walk among are
 * solid (solid.h). */
#ifndef VW_TREES_H
#define VW_TREES_H

static u32 leaf_tone(const u32 *t, float l) { return t[clampi((int)(l * 6), 0, 5)]; }
static void leaf_tones(u32 *t, u32 c) { static const float f[6] = {0.42f, 0.60f, 0.80f, 1.0f, 1.18f, 1.36f}; for (int i = 0; i < 6; i++) t[i] = i < 3 ? mix(mul(c, f[i]), PX(38, 52, 84), 0.26f - i * 0.10f) : i > 3 ? mix(mul(c, f[i]), PX(255, 246, 170), (i - 3) * 0.11f) : c; }
/* a clump of leaves: ragged at the edge, lit as a ball is, and as its place in the crown is */
static void clump(float cx, float cy, float rx, float ry, const u32 *t, float base, u32 s) {
    for (int y = (int)(cy - ry * 1.2f); y <= (int)(cy + ry * 1.2f); y++) for (int x = (int)(cx - rx * 1.2f); x <= (int)(cx + rx * 1.2f); x++) {
        float u = (x + 0.5f - cx) / rx, v = (y + 0.5f - cy) / ry, d = u * u + v * v;
        u32 h = whash((u32)(x + 400) / 2, (u32)(y + 400) / 2, s), g = whash((u32)(x + 400) / 3, (u32)(y + 401) / 3, s + 9);
        if (d > 0.74f + (h % 100) * 0.0034f) continue;
        float l = base - u * 0.20f - v * 0.30f + ((int)(g % 100) - 50) * 0.0030f + (h % 9 == 0 ? 0.13f : h % 9 == 1 ? -0.12f : 0);
        pset(x, y, leaf_tone(t, l));
    }
}
static void bark(float x0, float y0, float x1, float y1, float w0, float w1, Ramp r) {
    int n = (int)(hypotf(x1 - x0, y1 - y0) * 1.5f) + 1;
    for (int i = 0; i <= n; i++) {
        float q = (float)i / n, x = x0 + (x1 - x0) * q, y = y0 + (y1 - y0) * q, w = w0 + (w1 - w0) * q;
        for (int k = 0; k <= (int)w; k++) { float u = w > 1 ? k / w : 0.5f; int X = (int)(x - w / 2 + k); u32 c = r.c[u < 0.22f ? 3 : u < 0.58f ? 2 : u < 0.84f ? 1 : 0]; if (whash((u32)X, (u32)y / 5, 31) % 4 == 0) c = mul(c, 0.84f); pset(X, (int)y, c); }
    }
}
/* z: how large, 1 beside the people of the walking view */
static void big_tree(int kind, int v, float z) {
    u32 s = 900 + (u32)v * 37, t[6];
    if (kind == PR_PINE) {
        int W = (int)(112 * z), H = (int)((v & 1 ? 236 : 260) * z);
        cv_new(W, H);
        float cx = W / 2.0f, top = 6 * z, foot = H - 4.0f, low = H - 44 * z;
        bark(cx, foot, cx, top + 30 * z, 13 * z, 2, ramp(PX(112, 78, 60)));
        for (int k = -1; k <= 1; k += 2) bark(cx + k * 9 * z, foot + 1, cx + k * 2 * z, foot - 12 * z, 5 * z, 3 * z, ramp(PX(98, 68, 54)));
        leaf_tones(t, v & 1 ? PX(52, 116, 90) : PX(66, 126, 80));
        int rows = 13;
        for (int i = 0; i < rows; i++) {                /* boughs, the lowest first, each hanging over the one below */
            float q = (float)i / (rows - 1), y = low - (low - top - 8 * z) * q, r = (52 * powf(1 - q, 0.82f) + 5) * z * (0.90f + (whash((u32)i, s, 2) % 20) * 0.01f), th = (17 - 7 * q) * z;
            for (int x = (int)(cx - r); x <= (int)(cx + r); x++) {
                float u = (x + 0.5f - cx) / r, drop = fabsf(u) * fabsf(u) * 10 * z, fringe = (whash((u32)(x + 300) / 2, (u32)i, s) % 100) * 0.075f * z, edge = th * (1 - 0.55f * fabsf(u));
                for (int yy = (int)(y - edge + drop); yy < (int)(y + drop + fringe); yy++) {
                    float w = (yy - (y - edge + drop)) / (edge + fringe + 0.1f), l = 0.70f - u * 0.20f - w * 0.42f + ((int)(whash((u32)(x + 300) / 2, (u32)yy / 2, s + 3) % 100) - 50) * 0.0034f;
                    pset(x, yy, leaf_tone(t, l));
                }
            }
        }
        for (int i = 0; i < (int)(26 * z); i++) { int w = 1 + i / 6; for (int x = -w; x <= w; x++) pset((int)cx + x, (int)(top - 4 * z) + i, leaf_tone(t, x < 0 ? 0.8f : 0.45f)); }
        outline(); return;
    }
    if (kind == PR_WILLOW) {
        int W = (int)(178 * z), H = (int)(168 * z);
        cv_new(W, H);
        float cx = W / 2.0f, foot = H - 4.0f;
        Ramp w = ramp(PX(122, 96, 74));
        leaf_tones(t, PX(134, 170, 90));
        for (int i = 0; i < 9; i++) { float a = i * 0.7f; clump(cx + sinf(a * 2.1f + v) * 50 * z, (50 + 10 * cosf(a * 3)) * z, 30 * z, 22 * z, t, 0.26f, s + (u32)i); }
        bark(cx - 2 * z, foot, cx + 3 * z, 60 * z, 17 * z, 11 * z, w);
        bark(cx + 2 * z, 84 * z, cx - 34 * z, 44 * z, 8 * z, 4 * z, w); bark(cx + 4 * z, 78 * z, cx + 38 * z, 40 * z, 8 * z, 4 * z, w);
        for (int k = -1; k <= 1; k += 2) bark(cx + k * 13 * z, foot + 1, cx + k * 4 * z, foot - 14 * z, 6 * z, 4 * z, w);
        for (int i = 0; i < 16; i++) { float a = i * 2.4f, r = sqrtf((i + 0.5f) / 16); clump(cx + cosf(a) * r * 58 * z, (40 + sinf(a) * r * 24) * z, 25 * z, 17 * z, t, 0.60f - sinf(a) * r * 0.16f - cosf(a) * r * 0.10f, s + 20 + (u32)i); }
        for (int i = 0; i < 40; i++) {                  /* the long hanging twigs, open in the middle */
            float u = (i + 0.5f) / 40 * 2 - 1, x = cx + u * 84 * z, y = (48 - 14 * (1 - u * u)) * z, l = (54 + (whash((u32)i, s, 7) % 46) * (0.5f + 0.5f * fabsf(u))) * z * (fabsf(u) < 0.22f ? 0.45f : 1);
            for (int j = 0; j < (int)l; j++) { float q = j / l; int X = (int)(x + sinf(q * 2 + i) * 2 * z); u32 c = leaf_tone(t, 0.62f - u * 0.18f - q * 0.22f + ((j + i) % 5 < 2 ? 0.14f : -0.08f)); pset(X, (int)y + j, c); if ((j + i) % 4 < 3) pset(X + ((j / 4 + i) & 1 ? 1 : -1), (int)y + j, c); if (z > 0.8f && q < 0.8f) pset(X + 2, (int)y + j, leaf_tone(t, 0.34f - q * 0.2f)); }
        }
        outline(); return;
    }
    static const u32 LEAF[4] = {PX(88, 150, 66), PX(70, 138, 78), PX(124, 158, 58), PX(212, 142, 54)};
    int W = (int)(172 * z), H = (int)((v & 1 ? 196 : 212) * z);
    cv_new(W, H);
    float cx = W / 2.0f, foot = H - 4.0f, rx = 72 * z, ry = 56 * z, cy = 66 * z;
    Ramp w = ramp(PX(126, 88, 62));
    leaf_tones(t, LEAF[v]);
    for (int i = 0; i < 12; i++) { float a = i * 0.5236f + 0.3f; clump(cx + cosf(a) * rx * 0.62f, cy + sinf(a) * ry * 0.55f + 10 * z, 25 * z, 21 * z, t, 0.20f, s + (u32)i); }      /* the far side, in the shade */
    float lean = (v - 1.5f) * 3 * z;
    bark(cx + lean, foot, cx, cy + 6 * z, 19 * z, 11 * z, w);
    for (int k = -1; k <= 1; k++) bark(cx + lean + k * 15 * z, foot + (k ? 1 : 0), cx + lean + k * 4 * z, foot - 18 * z, 7 * z, 5 * z, w);
    bark(cx, cy + 40 * z, cx - 42 * z, cy + 2 * z, 9 * z, 4 * z, w); bark(cx + 1 * z, cy + 34 * z, cx + 44 * z, cy - 2 * z, 9 * z, 4 * z, w); bark(cx - 20 * z, cy + 22 * z, cx - 28 * z, cy - 10 * z, 5 * z, 3 * z, w);
    static const float o[26][3] = {{-0.55f, 0.52f, 0.30f}, {0.50f, 0.56f, 0.30f}, {-0.86f, 0.22f, 0.28f}, {0.86f, 0.24f, 0.28f}, {-0.18f, 0.66f, 0.26f}, {0.20f, 0.60f, 0.25f}, {-0.62f, 0.12f, 0.33f}, {0.62f, 0.10f, 0.33f}, {-0.30f, 0.26f, 0.31f}, {0.30f, 0.28f, 0.31f}, {-0.92f, -0.16f, 0.25f}, {0.90f, -0.14f, 0.25f}, {0, 0.02f, 0.34f}, {-0.70f, -0.36f, 0.30f}, {0.70f, -0.34f, 0.30f}, {-0.36f, -0.22f, 0.34f}, {0.38f, -0.20f, 0.33f}, {-0.46f, -0.62f, 0.28f}, {0.48f, -0.60f, 0.28f}, {0.02f, -0.46f, 0.35f}, {-0.16f, -0.82f, 0.25f}, {0.20f, -0.80f, 0.25f}, {-0.58f, -0.12f, 0.24f}, {0.10f, -0.20f, 0.26f}, {-0.24f, -0.58f, 0.24f}, {0.44f, 0.02f, 0.22f}};
    for (int i = 0; i < 26; i++) {
        u32 h = whash((u32)i, s, 5);
        float x = o[i][0] + ((int)(h % 20) - 10) * 0.008f, y = o[i][1] + ((int)(h >> 6 & 15) - 8) * 0.008f, r = o[i][2] * (0.94f + (h >> 12 & 15) * 0.01f);
        clump(cx + x * rx, cy + y * ry, r * rx * 1.1f, r * rx * 0.96f, t, 0.57f - x * 0.13f - y * 0.24f, s + 40 + (u32)i);
    }
    outline();
}
#endif
