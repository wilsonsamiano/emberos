/* What the people of toon.h wear, and who is who. */
#ifndef VW_TOONWEAR_H
#define VW_TOONWEAR_H

/* a cloth or metal colour, its shadow, its light, its ink */
static u32 sh(u32 c) { return blendc(darker(c, 0.72f), HEX(0x40286a), 0.20f); }
static u32 li(u32 c) { return blendc(c, HEX(0xfff2d0), 0.40f); }
static u32 nk(u32 c) { return blendc(darker(c, 0.34f), HEX(0x20102c), 0.45f); }
#define TGOLD HEX(0xe8b44c)
#define TSTEEL HEX(0xb4c2dc)

enum { TW_EDRIC = 100, TW_WARDEN, TW_CREDITOR };

static void toon_neck(const Toon *t) {
    line_col = t->skin2; line_w = 2.8f;
    if (t->man) {
        SHAPE(flat(t->skin), 164, 196, 166, 240, 158, 266, 120, 288, 120, 288, 200, 340, 290, 286, 290, 286, 250, 266, 243, 244, 244, 210);
        INSIDE(164, 196, 166, 240, 158, 266, 120, 288, 120, 288, 200, 340, 290, 286, 290, 286, 250, 266, 243, 244, 244, 210);
        FILL(flat(t->skin1), 150, 200, 164, 216, 190, 240, 206, 262, 212, 290, 230, 274, 252, 290, 262, 240, 250, 200);
        anywhere();
        LINE(t->skin2, 2.4f, 176, 240, 188, 266, 204, 284); LINE(t->skin2, 2, 226, 252, 230, 262, 226, 272); LINE(t->skin2, 2.2f, 160, 284, 184, 284, 204, 292); LINE(t->skin2, 2.2f, 216, 292, 236, 284, 256, 282);
    } else {
        SHAPE(flat(t->skin), 180, 200, 183, 236, 178, 262, 150, 280, 118, 292, 118, 292, 200, 380, 276, 290, 276, 290, 244, 278, 230, 262, 229, 236, 232, 206);
        INSIDE(180, 200, 183, 236, 178, 262, 150, 280, 118, 292, 118, 292, 200, 380, 276, 290, 276, 290, 244, 278, 230, 262, 229, 236, 232, 206);
        FILL(flat(t->skin1), 170, 196, 184, 214, 204, 234, 214, 256, 216, 272, 236, 266, 240, 200);
        anywhere();
        LINE(t->skin2, 2, 164, 286, 184, 284, 200, 291); LINE(t->skin2, 2, 214, 291, 230, 284, 248, 285); LINE(t->skin2, 1.7f, 192, 244, 198, 264, 204, 280);
    }
}
static const float TORSO_M[] = {150, 268, 120, 282, 84, 296, 58, 320, 44, 364, 40, 424, 40, 424, 360, 424, 360, 424, 358, 362, 344, 318, 316, 294, 282, 280, 256, 268, 256, 268, 206, 306};
static const float TORSO_W[] = {164, 276, 136, 288, 112, 302, 100, 330, 98, 372, 104, 424, 104, 424, 292, 424, 292, 424, 298, 370, 296, 328, 284, 300, 262, 288, 238, 276, 238, 276, 204, 316};
static const float *torso(const Toon *t, int *n) { *n = t->man ? N2(TORSO_M) : N2(TORSO_W); return t->man ? TORSO_M : TORSO_W; }
/* the body in one colour, its shadow on the far side, and the lines of a chest */
static void toon_torso(const Toon *t, u32 c) {
    int n;
    const float *q = torso(t, &n);
    line_col = nk(c); line_w = 3;
    shape_(q, n, fade(c, blendc(c, sh(c), 0.5f), 200, 280, 200, 430));
    inside_(q, n);
    if (t->man) {
        FILL(flat(sh(c)), 370, 280, 316, 296, 300, 330, 306, 372, 286, 424, 370, 430);
        FILL(thin(sh(c), 0.8f), 210, 300, 196, 340, 204, 376, 236, 392, 280, 386, 302, 360, 300, 400, 260, 424, 206, 420, 150, 416, 108, 396, 96, 360, 110, 384, 150, 394, 186, 380, 194, 340);
        FILL(thin(li(c), 0.30f), 66, 324, 86, 304, 118, 294, 138, 296, 104, 310, 80, 334, 70, 366);
        LINE(nk(c), 2.4f, 108, 330, 100, 362, 104, 398, 110, 424); LINE(nk(c), 2.4f, 304, 326, 310, 360, 304, 396, 300, 424);
    } else {
        FILL(flat(sh(c)), 304, 290, 272, 300, 262, 330, 272, 366, 258, 392, 250, 430, 310, 430);
        FILL(thin(sh(c), 0.8f), 204, 336, 212, 372, 236, 390, 262, 384, 270, 396, 240, 412, 214, 402, 200, 390, 180, 406, 148, 406, 126, 386, 150, 392, 180, 388, 198, 368);
        FILL(thin(li(c), 0.30f), 108, 328, 122, 306, 144, 296, 158, 298, 132, 312, 118, 338, 112, 366);
        LINE(nk(c), 2.2f, 134, 338, 128, 366, 134, 396, 130, 424); LINE(nk(c), 2.2f, 270, 336, 274, 364, 268, 394, 272, 424);
    }
    anywhere();
}
static void pauldron(float x, float y, float k, float in, u32 c, u32 rim) {     /* two plates over a shoulder */
    line_col = nk(c); line_w = 3;
    for (int i = 1; i >= 0; i--) {
        float dy = i * 24 * k, s = k * (1 - i * 0.10f);
#define S(a, b) x + in * (a) * s, y + dy + (b) * s
        float q[] = {S(-56, 22), S(-56, 22), S(-52, -12), S(-26, -36), S(8, -36), S(36, -16), S(44, 8), S(44, 8), S(20, 12), S(-14, 18), S(-40, 32)};
        shape_(q, N2(q), fade(li(c), c, x, y - 34 * s, x, y + 20 * s));
        inside_(q, N2(q));
        float d[] = {S(-60, 40), S(-42, 14), S(-10, 2), S(24, -2), S(50, -8), S(50, 40)};
        fill_(d, N2(d), flat(sh(c)));
        float g[] = {S(-36, -10), S(-20, -24), S(4, -27)};
        ink_(g, 3, 6 * s, 0.05f, 0.05f, thin(HEX(0xffffff), 0.85f));
        float r[] = {S(-52, 26), S(-40, 27), S(-14, 13), S(20, 7), S(42, 5)};
        ink_(r, 5, 6.5f * s, 1, 1, flat(rim));
        anywhere();
#undef S
    }
}
static void gem_at(float x, float y, float r, u32 c, u32 rim) {
    line_col = nk(rim); line_w = 2.2f;
    oval(x, y, r * 1.45f, r * 1.45f, flat(rim), 1); oval(x, y, r, r * 1.05f, fade(li(c), sh(c), x, y - r, x, y + r), 0); oval(x - r * 0.3f, y - r * 0.4f, r * 0.3f, r * 0.25f, flat(HEX(0xffffff)), 0);
}
/* a cloak hanging behind the shoulders */
static void toon_cloak(const Toon *t, u32 c) {
    line_col = nk(c); line_w = 3;
    if (t->man) SHAPE(fade(c, sh(c), 200, 270, 200, 420), 130, 262, 80, 282, 40, 316, 20, 372, 8, 424, 8, 424, 392, 424, 392, 424, 380, 366, 362, 312, 322, 280, 270, 262);
    else SHAPE(fade(c, sh(c), 200, 270, 200, 420), 156, 270, 112, 288, 82, 318, 70, 370, 62, 424, 62, 424, 338, 424, 338, 424, 328, 366, 314, 316, 286, 288, 244, 270);
}
/* a standing collar, open in front */
static void collar(const Toon *t, u32 c, u32 rim) {
    line_col = nk(c); line_w = 2.8f;
    if (t->man) {
        SHAPE(fade(c, sh(c), 140, 250, 190, 320), 158, 244, 142, 254, 126, 284, 126, 284, 160, 310, 200, 332, 200, 332, 186, 300, 168, 272);
        SHAPE(flat(sh(c)), 250, 246, 266, 256, 284, 282, 284, 282, 246, 308, 206, 332, 206, 332, 226, 300, 244, 272);
        LINE(rim, 4.5f, 158, 245, 168, 272, 186, 300, 201, 332); LINE(rim, 4.5f, 250, 247, 244, 272, 226, 300, 205, 332);
    } else {
        SHAPE(fade(c, sh(c), 150, 262, 190, 330), 174, 254, 158, 264, 142, 290, 142, 290, 170, 314, 202, 344, 202, 344, 192, 308, 180, 280);
        SHAPE(flat(sh(c)), 236, 256, 250, 264, 262, 288, 262, 288, 234, 314, 208, 344, 208, 344, 218, 308, 230, 280);
        LINE(rim, 4, 174, 255, 180, 280, 192, 308, 203, 344); LINE(rim, 4, 236, 257, 230, 280, 218, 308, 207, 344);
    }
}
static void strap(const Toon *t, u32 c) {
    int n;
    const float *q = torso(t, &n);
    inside_(q, n);
    if (t->man) { LINE(nk(c), 22, 84, 280, 160, 340, 250, 400, 290, 440); ink_((const float[]){84, 280, 160, 340, 250, 400, 290, 440}, 4, 17, 1, 1, flat(c)); LINE(li(c), 2, 90, 276, 166, 334, 256, 394); }
    else { LINE(nk(c), 17, 128, 284, 166, 340, 222, 392, 262, 440); ink_((const float[]){128, 284, 166, 340, 222, 392, 262, 440}, 4, 13, 1, 1, flat(c)); LINE(li(c), 2, 134, 282, 172, 336, 228, 388); }
    anywhere();
    line_col = nk(TGOLD); line_w = 2.2f;
    if (t->man) oval(196, 366, 10, 10, flat(TGOLD), 1); else oval(192, 366, 8, 8, flat(TGOLD), 1);
}
/* two who are not people any more. The Warden: a great horned helm, and embers behind it */
static void toon_warden(const Toon *t) {
    u32 st = HEX(0x7c86ac), bone = HEX(0xe6dcc0), fire = HEX(0xff8a3c);
    toon_cloak(t, HEX(0x7a2434)); toon_torso(t, st);
    line_col = nk(st); line_w = 3;
    LINE(TGOLD, 6, 104, 330, 150, 352, 204, 360, 262, 350, 306, 328); LINE(nk(st), 2.6f, 206, 362, 210, 390, 206, 424);
    for (int s = -1; s <= 1; s += 2) {                  /* spikes, then the plates over their roots */
        float cx = s < 0 ? 62 : 342;
        line_col = nk(bone);
        for (int i = 0; i < 3; i++) { float x = cx + s * (i * 24 - 22.0f), y = 296 + i * 14.0f; float q[] = {x - 11, y, x - 11, y, x - 5 + s * 6, y - 26, x + s * (10 + i * 8), y - 52 + i * 8, x + s * (10 + i * 8), y - 52 + i * 8, x + 9 + s * 4, y - 20, x + 13, y + 4, x + 13, y + 4}; shape_(q, N2(q), fade(bone, sh(bone), x - 10, y, x + 14, y)); }
        pauldron(cx, 326, s < 0 ? 1.28f : 1.18f, -s, st, TGOLD);
    }
    oval(206, 292, 62, 34, flat(HEX(0x1c1428)), 0); tn.dy = 40;
    line_col = nk(bone); line_w = 3;                    /* the horns */
    SHAPE(fade(sh(bone), HEX(0xfff6dc), 150, 150, 70, 40), 156, 128, 128, 142, 96, 132, 74, 104, 68, 66, 80, 22, 80, 22, 92, 60, 108, 86, 130, 98, 158, 96);
    SHAPE(fade(sh(bone), bone, 260, 150, 340, 40), 256, 96, 288, 96, 312, 80, 330, 52, 334, 18, 334, 18, 350, 60, 346, 100, 326, 130, 294, 142, 258, 130);
    LINE(sh(bone), 3, 142, 132, 138, 116, 144, 100); LINE(sh(bone), 3, 118, 138, 114, 116, 122, 96); LINE(sh(bone), 3, 94, 128, 96, 106, 108, 88); LINE(nk(bone), 2, 278, 98, 282, 118, 276, 136); LINE(nk(bone), 2, 302, 88, 310, 110, 304, 136);
    line_col = nk(st);
    SHAPE(fade(li(st), st, 160, 60, 200, 200), 148, 150, 146, 110, 162, 74, 204, 56, 242, 70, 262, 106, 262, 150, 254, 196, 238, 236, 214, 262, 214, 262, 186, 246, 160, 206);
    INSIDE(148, 150, 146, 110, 162, 74, 204, 56, 242, 70, 262, 106, 262, 150, 254, 196, 238, 236, 214, 262, 214, 262, 186, 246, 160, 206);
    FILL(flat(sh(st)), 232, 50, 240, 110, 234, 180, 216, 270, 280, 260, 280, 60); FILL(thin(HEX(0xffffff), 0.45f), 160, 112, 170, 84, 190, 72, 180, 96, 172, 124);
    FILL(flat(HEX(0x1c1428)), 160, 152, 160, 152, 190, 166, 216, 178, 238, 166, 258, 150, 258, 150, 254, 172, 236, 186, 224, 190, 220, 240, 212, 240, 208, 192, 186, 188, 166, 176);
    soft(188, 172, 26, 14, fire, 0.9f); soft(242, 170, 15, 12, fire, 0.9f);
    if (!t->shut) { FILL(flat(HEX(0xffe0a0)), 174, 168, 174, 168, 188, 171, 202, 179, 202, 179, 186, 179); FILL(flat(HEX(0xffe0a0)), 252, 166, 252, 166, 240, 170, 230, 178, 230, 178, 244, 177); }
    if (t->open) soft(216, 218, 9, 8 + t->open * 8.0f, fire, 0.8f);
    for (int i = 0; i < 3; i++) { float y = 204 + i * 11.0f; float a[] = {176 + i * 6.0f, y, 198, y + 5}, b[] = {230, y + 4, 244 - i * 4.0f, y}; ink_(a, 2, 4, 0.6f, 0.6f, flat(HEX(0x1c1428))); ink_(b, 2, 3.4f, 0.6f, 0.6f, flat(HEX(0x1c1428))); }
    anywhere();
    LINE(TGOLD, 7, 208, 58, 217, 100, 218, 176);
    line_col = nk(TGOLD); line_w = 2.6f;
    SHAPE(fade(li(TGOLD), sh(TGOLD), 150, 90, 262, 120), 144, 138, 144, 138, 142, 96, 142, 96, 160, 116, 172, 82, 172, 82, 188, 118, 214, 72, 214, 72, 230, 118, 246, 84, 246, 84, 252, 114, 266, 98, 266, 98, 263, 138, 263, 138, 240, 146, 212, 150, 176, 148);
    gem_at(214, 126, 7, HEX(0xe04a40), TGOLD); tn.dy = 0;
}
/* the Creditor: a very polite gentleman whose face is a mask */
static void toon_creditor(const Toon *t) {
    u32 co = HEX(0x3a3048), pale = HEX(0xf2ecea), grey = HEX(0xb0a6c0), ink = HEX(0x241a30), red = HEX(0x9c2840);
    toon_cloak(t, HEX(0x2a2236)); toon_torso(t, co);
    line_col = ink; line_w = 3;
    SHAPE(fade(pale, grey, 170, 240, 240, 300), 180, 210, 180, 268, 160, 292, 160, 292, 206, 330, 254, 292, 254, 292, 238, 268, 236, 210);
    SHAPE(fade(red, sh(red), 200, 290, 212, 424), 184, 294, 206, 302, 230, 294, 236, 310, 222, 322, 236, 380, 208, 412, 208, 412, 182, 380, 194, 322, 178, 310);
    LINE(nk(red), 2.2f, 200, 324, 196, 356, 200, 388); LINE(nk(red), 2.2f, 214, 324, 220, 356, 214, 388);
    collar(t, HEX(0x4c4060), HEX(0x8a7a9c));
    SHAPE(fade(co, sh(co), 80, 290, 170, 424), 148, 268, 110, 286, 120, 326, 120, 326, 136, 328, 130, 344, 130, 344, 160, 390, 190, 424, 190, 424, 178, 370, 164, 320); SHAPE(flat(sh(co)), 262, 268, 300, 286, 290, 326, 290, 326, 274, 328, 280, 344, 280, 344, 252, 390, 224, 424, 224, 424, 238, 370, 250, 320);
    line_col = HEX(0x5a4a6c); line_w = 2.8f;
    static const float F[] = {244, 92, 252, 122, 250, 146, 255, 168, 249, 194, 238, 222, 222, 246, 210, 250, 196, 246, 172, 222, 157, 192, 151, 158, 148, 120, 166, 84, 208, 70};
    shape_(F, N2(F), flat(pale)); inside_(F, N2(F));
    FILL(flat(blendc(pale, grey, 0.55f)), 262, 80, 262, 260, 206, 256, 226, 234, 238, 206, 244, 170, 238, 130, 240, 90); FILL(flat(blendc(pale, grey, 0.55f)), 140, 78, 262, 78, 258, 112, 206, 116, 168, 124, 150, 170);
    FILL(thin(grey, 0.7f), 154, 176, 172, 190, 186, 226, 170, 226, 150, 200);
    oval(188, 158, 19, t->shut ? 2.5f : 15, flat(ink), 0); oval(238, 157, 12, t->shut ? 2.5f : 14, flat(ink), 0);
    if (!t->shut) { soft(191, 158, 9, 9, HEX(0xa8d8ff), 0.9f); soft(240, 157, 7, 8, HEX(0xa8d8ff), 0.9f); oval(191, 158, 3.4f, 3.6f, flat(HEX(0xffffff)), 0); oval(240, 157, 2.7f, 3.3f, flat(HEX(0xffffff)), 0); }
    LINE(ink, 3.6f, 164, 136, 184, 126, 206, 134); LINE(ink, 3, 226, 133, 240, 125, 251, 133);
    LINE(HEX(0x5a4a6c), 2.4f, 232, 172, 239, 188, 230, 193);
    if (t->open) { float o = t->open * 3.4f; float q[] = {188, 208, 188, 208, 208, 214, 236, 206, 236, 206, 228, 216 + o, 210, 219 + o, 196, 215 + o}; fill_(q, N2(q), flat(ink)); } else LINE(ink, 3.2f, 184, 205, 200, 213, 220, 213, 240, 203);
    LINE(HEX(0x5a4a6c), 2, 238, 212, 230, 226, 234, 240); LINE(HEX(0x5a4a6c), 1.8f, 164, 122, 172, 108, 168, 98);     /* a crack or two */
    anywhere();
    u32 h = HEX(0x342a42);
    line_col = ink; line_w = 3;
    SHAPE(fade(li(h), h, 140, 20, 200, 40), 148, 98, 152, 60, 146, 10, 146, 10, 204, 2, 262, 10, 262, 10, 256, 60, 262, 98, 206, 108);
    INSIDE(148, 98, 152, 60, 146, 10, 146, 10, 204, 2, 262, 10, 262, 10, 256, 60, 262, 98, 206, 108);
    FILL(flat(sh(h)), 226, 0, 232, 50, 230, 110, 280, 110, 270, 0); FILL(flat(red), 140, 68, 206, 78, 270, 68, 270, 110, 140, 110); FILL(thin(HEX(0xffffff), 0.28f), 160, 20, 170, 18, 172, 60, 162, 60);
    anywhere();
    SHAPE(fade(li(h), h, 110, 80, 200, 110), 94, 92, 120, 82, 150, 90, 206, 96, 262, 88, 292, 80, 316, 90, 298, 108, 252, 116, 206, 118, 156, 118, 112, 110);
}
static void toon_wear(const Toon *t) {
    static const u32 A[NJOBS] = {0x3c62b0, 0xc03440, 0xf2ead8, 0x6a409c, 0x4a8a4c, 0xc02034};
    u32 a = t->who == N_STABLE ? HEX(0x8a5a34) : t->who == N_MAUD ? HEX(0xb8862c) : t->who == N_JOSS ? HEX(0x3e74a8) : t->who == TW_EDRIC ? HEX(0x3c8480) : HEX(A[t->k.job]);     /* not every stall in one green */
    int m = t->man;
    if (t->who == N_SMITH) {                            /* bare arms and a leather apron: a forge is hot */
        toon_torso(t, HEX(0xd8c8a8));
        line_col = nk(HEX(0x7a4a30)); line_w = 3;
        SHAPE(fade(HEX(0x8a5638), HEX(0x643c2a), 200, 320, 200, 424), 134, 330, 134, 330, 200, 338, 272, 328, 272, 328, 290, 372, 294, 424, 294, 424, 112, 424, 112, 424, 118, 370);
        LINE(HEX(0x5a3424), 10, 134, 332, 128, 300, 140, 272); LINE(HEX(0x5a3424), 10, 272, 330, 278, 302, 266, 274); LINE(HEX(0xc08a58), 2, 140, 340, 200, 347, 266, 338);
        gem_at(134, 334, 4, TGOLD, TGOLD); gem_at(272, 332, 4, TGOLD, TGOLD);
        collar(t, HEX(0xe8dabc), HEX(0xb8a480));
        return;
    }
    switch (t->k.job) {
    case J_VANGUARD:
        toon_torso(t, TSTEEL);
        line_col = nk(TSTEEL); line_w = 2.6f;
        if (m) { LINE(TGOLD, 6, 110, 312, 150, 330, 204, 338, 262, 328, 300, 310); LINE(nk(TSTEEL), 2.6f, 205, 340, 208, 380, 206, 424); FILL(thin(HEX(0xffffff), 0.75f), 128, 336, 160, 346, 176, 350, 150, 366, 128, 358); }
        else { LINE(TGOLD, 5, 124, 318, 160, 334, 204, 340, 246, 332, 276, 316); LINE(nk(TSTEEL), 2.4f, 204, 342, 206, 380, 204, 424); FILL(thin(HEX(0xffffff), 0.75f), 146, 342, 166, 350, 178, 354, 160, 368, 144, 360); }
        /* a collar of plate, and the shoulders */
        if (m) { SHAPE(fade(li(TSTEEL), sh(TSTEEL), 140, 270, 290, 300), 152, 252, 152, 252, 176, 274, 206, 282, 236, 274, 256, 252, 256, 252, 276, 276, 288, 298, 288, 298, 250, 318, 204, 324, 158, 316, 122, 298, 122, 298, 132, 276); LINE(TGOLD, 5, 152, 253, 176, 275, 206, 283, 236, 275, 256, 253); pauldron(66, 322, 1.18f, 1, TSTEEL, TGOLD); pauldron(338, 320, 1.05f, -1, TSTEEL, TGOLD); }
        else { SHAPE(fade(li(TSTEEL), sh(TSTEEL), 150, 270, 260, 300), 172, 252, 172, 252, 186, 270, 206, 276, 224, 270, 238, 253, 238, 253, 254, 276, 264, 296, 264, 296, 234, 314, 204, 320, 170, 314, 142, 298, 142, 298, 154, 276); LINE(TGOLD, 4.5f, 172, 253, 186, 271, 206, 277, 224, 271, 238, 254); pauldron(112, 326, 0.98f, 1, TSTEEL, TGOLD); pauldron(290, 324, 0.86f, -1, TSTEEL, TGOLD); }
        gem_at(204, m ? 306 : 302, 8, HEX(0x4a86e0), TGOLD);
        break;
    case J_DUELIST:
        toon_torso(t, HEX(0xf4ead4));
        line_col = nk(a); line_w = 3;
        if (m) { SHAPE(fade(a, sh(a), 80, 290, 140, 424), 140, 270, 96, 290, 58, 320, 44, 364, 40, 424, 40, 424, 166, 424, 166, 424, 172, 380, 160, 326); SHAPE(flat(sh(a)), 268, 272, 316, 294, 344, 318, 358, 362, 360, 424, 360, 424, 250, 424, 250, 424, 246, 380, 254, 326); LINE(TGOLD, 6, 140, 271, 160, 326, 172, 380, 166, 424); LINE(TGOLD, 6, 268, 273, 254, 326, 246, 380, 250, 424); LINE(nk(a), 2.4f, 104, 334, 98, 370, 104, 424); LINE(nk(a), 2.4f, 308, 330, 312, 370, 306, 424); }
        else { SHAPE(fade(a, sh(a), 110, 300, 150, 424), 156, 280, 128, 292, 108, 306, 98, 334, 98, 376, 104, 424, 104, 424, 172, 424, 172, 424, 176, 384, 166, 330); SHAPE(flat(sh(a)), 248, 280, 274, 294, 292, 314, 298, 356, 292, 424, 292, 424, 232, 424, 232, 424, 230, 384, 240, 330); LINE(TGOLD, 5, 156, 281, 166, 330, 176, 384, 172, 424); LINE(TGOLD, 5, 248, 281, 240, 330, 230, 384, 232, 424); }
        collar(t, a, TGOLD); strap(t, HEX(0x80523a));
        break;
    case J_MENDER:
        toon_torso(t, a);
        {   /* a stole of sea green over both shoulders */
            u32 g = HEX(0x6fb8b4);
            line_col = nk(g); line_w = 2.8f;
            if (m) { SHAPE(fade(g, sh(g), 130, 280, 170, 424), 136, 272, 104, 286, 104, 286, 132, 330, 146, 380, 144, 424, 144, 424, 188, 424, 188, 424, 190, 370, 176, 312, 156, 270); SHAPE(flat(sh(g)), 270, 272, 302, 286, 302, 286, 276, 330, 266, 380, 268, 424, 268, 424, 226, 424, 226, 424, 224, 370, 236, 312, 252, 270); LINE(TGOLD, 5, 156, 271, 176, 312, 190, 370, 188, 424); LINE(TGOLD, 5, 252, 271, 236, 312, 224, 370, 226, 424); }
            else { SHAPE(fade(g, sh(g), 140, 290, 170, 424), 156, 280, 132, 290, 132, 290, 150, 334, 158, 380, 156, 424, 156, 424, 188, 424, 188, 424, 190, 374, 184, 320, 172, 278); SHAPE(flat(sh(g)), 250, 281, 272, 291, 272, 291, 256, 334, 248, 380, 250, 424, 250, 424, 220, 424, 220, 424, 219, 374, 226, 320, 236, 278); LINE(TGOLD, 4.5f, 172, 279, 184, 320, 190, 374, 188, 424); LINE(TGOLD, 4.5f, 236, 279, 226, 320, 219, 374, 220, 424); }
        }
        gem_at(206, m ? 326 : 336, m ? 9 : 8, HEX(0x58d8c4), TGOLD);
        break;
    case J_KINDLER:
        toon_torso(t, a);
        line_col = nk(HEX(0xf08a34)); line_w = 2;
        if (m) { LINE(HEX(0xf0963c), 6, 206, 332, 208, 380, 206, 424); LINE(HEX(0xf0963c), 5, 112, 330, 140, 340, 176, 342); LINE(HEX(0xf0963c), 5, 236, 342, 270, 338, 300, 328); }
        else { LINE(HEX(0xf0963c), 5, 205, 344, 206, 380, 204, 424); LINE(HEX(0xf0963c), 4, 132, 334, 156, 344, 182, 346); LINE(HEX(0xf0963c), 4, 226, 346, 250, 342, 272, 332); }
        collar(t, HEX(0x4a3868), HEX(0xf0963c)); gem_at(204, m ? 336 : 346, 9, HEX(0xff8a30), TGOLD);
        break;
    case J_STRIDER:
        toon_torso(t, HEX(0xd8bc88)); collar(t, HEX(0xe6d2a8), HEX(0xa8824e));
        if (m) LINE(HEX(0x8a6238), 3, 192, 322, 206, 334, 194, 346, 208, 358, 196, 370, 206, 384); else LINE(HEX(0x8a6238), 2.6f, 196, 340, 206, 350, 197, 360, 207, 370, 199, 380);
        strap(t, HEX(0x7a4c34));
        /* the hood lies on the shoulders */
        line_col = nk(a); line_w = 3;
        if (m) { SHAPE(fade(a, sh(a), 80, 280, 180, 330), 150, 244, 120, 258, 84, 286, 56, 322, 50, 352, 50, 352, 92, 344, 140, 338, 192, 346, 192, 346, 186, 316, 166, 284); SHAPE(flat(sh(a)), 256, 246, 286, 260, 320, 286, 346, 318, 352, 348, 352, 348, 308, 342, 260, 336, 214, 344, 214, 344, 224, 314, 244, 284); LINE(li(a), 3, 92, 296, 74, 318, 66, 338); }
        else { SHAPE(fade(a, sh(a), 110, 280, 180, 340), 172, 252, 146, 266, 116, 290, 96, 324, 92, 352, 92, 352, 126, 346, 160, 344, 196, 354, 196, 354, 194, 320, 182, 288); SHAPE(flat(sh(a)), 238, 254, 262, 268, 286, 292, 302, 324, 304, 350, 304, 350, 276, 344, 244, 342, 212, 354, 212, 354, 216, 320, 228, 288); LINE(li(a), 3, 124, 298, 110, 320, 104, 338); }
        gem_at(204, m ? 344 : 352, 7, HEX(0x8ac850), TGOLD);
        break;
    default:                                            /* the Red Mage: black jacket, red breast, gold and a white cloth at the throat */
        toon_torso(t, HEX(0x463c52));
        line_col = nk(a); line_w = 2.8f;
        if (m) { SHAPE(fade(a, sh(a), 150, 300, 260, 424), 138, 292, 138, 292, 150, 340, 176, 384, 184, 424, 184, 424, 230, 424, 230, 424, 236, 384, 260, 340, 270, 292, 270, 292, 206, 322); LINE(TGOLD, 6, 138, 293, 150, 340, 176, 384, 184, 424); LINE(TGOLD, 6, 270, 293, 260, 340, 236, 384, 230, 424); }
        else { SHAPE(fade(a, sh(a), 150, 310, 250, 424), 154, 300, 154, 300, 160, 344, 182, 386, 184, 424, 184, 424, 222, 424, 222, 424, 226, 386, 246, 344, 252, 300, 252, 300, 204, 330); LINE(TGOLD, 5, 154, 301, 160, 344, 182, 386, 184, 424); LINE(TGOLD, 5, 252, 301, 246, 344, 226, 386, 222, 424); }
        for (int i = 0; i < 2; i++) { line_col = nk(TGOLD); line_w = 2; oval(207, 372 + i * 32.0f, 5, 5, flat(TGOLD), 1); }
        collar(t, a, TGOLD);
        line_col = HEX(0x8a7c98); line_w = 2.4f;        /* the cloth */
        if (m) { SHAPE(fade(HEX(0xffffff), HEX(0xd8cfe4), 206, 270, 206, 350), 176, 268, 206, 284, 238, 268, 246, 284, 226, 304, 236, 340, 222, 356, 206, 350, 190, 356, 178, 340, 188, 304, 166, 286); LINE(HEX(0xa89cb8), 2.2f, 200, 300, 198, 324, 196, 346); LINE(HEX(0xa89cb8), 2.2f, 212, 300, 216, 324, 218, 344); }
        else { SHAPE(fade(HEX(0xffffff), HEX(0xd8cfe4), 206, 270, 206, 350), 182, 270, 206, 284, 230, 270, 236, 284, 222, 304, 230, 336, 218, 350, 205, 345, 192, 350, 182, 336, 190, 304, 174, 286); LINE(HEX(0xa89cb8), 2, 201, 302, 199, 322, 197, 341); LINE(HEX(0xa89cb8), 2, 211, 302, 214, 322, 215, 340); }
        gem_at(206, 294, 7, HEX(0xe04058), TGOLD);
        if (m) { pauldron(64, 322, 1.10f, 1, a, TGOLD); pauldron(340, 320, 0.98f, -1, a, TGOLD); } else { pauldron(114, 326, 0.90f, 1, a, TGOLD); pauldron(288, 324, 0.80f, -1, a, TGOLD); }
    }
}
static int brimmed(const Toon *t) { return t->who != TW_EDRIC && (t->k.job == J_RED || t->k.job == J_KINDLER); }
static void toon_hat(const Toon *t) {
    u32 a = HEX(0xc02034);
    if (t->who == N_SMITH || t->who == TW_EDRIC) return;
    switch (t->k.job) {
    case J_RED:                                         /* wide, the brim turned up at the sides, the crown creased */
        line_col = nk(a); line_w = 3;
        SHAPE(fade(a, sh(a), 150, 40, 260, 80), 148, 92, 146, 60, 152, 24, 168, 8, 190, 12, 206, 20, 224, 10, 246, 12, 258, 32, 264, 64, 262, 92, 206, 104);
        INSIDE(148, 92, 146, 60, 152, 24, 168, 8, 190, 12, 206, 20, 224, 10, 246, 12, 258, 32, 264, 64, 262, 92, 206, 104);
        FILL(flat(sh(a)), 270, 0, 236, 14, 230, 50, 238, 100, 280, 100); FILL(thin(sh(a), 0.8f), 180, 8, 200, 34, 208, 58, 214, 34, 228, 6, 206, 14); FILL(thin(li(a), 0.6f), 156, 62, 160, 32, 172, 20, 170, 40, 166, 66);
        FILL(flat(HEX(0x34283a)), 140, 66, 200, 82, 270, 66, 270, 110, 140, 110); LINE(TGOLD, 4, 140, 67, 200, 83, 270, 67);
        anywhere();
        SHAPE(fade(a, sh(a), 120, 60, 280, 120), 58, 52, 58, 52, 66, 82, 104, 98, 150, 94, 206, 88, 254, 92, 304, 94, 336, 74, 340, 44, 340, 44, 352, 70, 344, 98, 306, 116, 250, 120, 200, 118, 148, 122, 92, 122, 54, 104, 46, 76);
        LINE(TGOLD, 4.5f, 58, 54, 47, 77, 55, 103, 92, 121, 148, 121, 200, 117, 250, 119, 306, 115, 343, 97, 351, 70, 340, 46);
        LINE(li(a), 3.5f, 74, 94, 104, 106, 150, 103, 200, 98);
        /* the plume, back over the near side */
        line_col = HEX(0x9a8cac); line_w = 2.4f;
        SHAPE(fade(HEX(0xffffff), HEX(0xdcd0ea), 100, 20, 80, 90), 166, 76, 140, 50, 112, 26, 76, 18, 44, 30, 22, 58, 14, 92, 14, 92, 30, 84, 28, 104, 28, 104, 46, 86, 50, 102, 50, 102, 66, 78, 76, 92, 76, 92, 92, 70, 104, 82, 104, 82, 116, 66, 140, 74, 160, 86);
        LINE(HEX(0xb4a6c8), 2.4f, 160, 80, 128, 54, 92, 42, 54, 52, 28, 82);
        gem_at(160, 80, 6, TGOLD, TGOLD);
        break;
    case J_KINDLER: {                                   /* tall, bent at the tip */
        u32 p = HEX(0x6a409c), o = HEX(0xf0963c);
        line_col = nk(p); line_w = 3;
        SHAPE(fade(p, sh(p), 140, 40, 260, 80), 146, 96, 152, 66, 158, 38, 146, 24, 116, 23, 92, 34, 92, 34, 112, 10, 160, 4, 200, 18, 232, 48, 256, 73, 264, 96, 206, 106);
        INSIDE(146, 96, 152, 66, 158, 38, 146, 24, 116, 23, 92, 34, 92, 34, 112, 10, 160, 4, 200, 18, 232, 48, 256, 73, 264, 96, 206, 106);
        FILL(flat(sh(p)), 190, 6, 214, 45, 224, 76, 230, 110, 280, 110, 270, 60, 220, 13); FILL(thin(sh(p), 0.8f), 156, 37, 176, 41, 200, 38, 178, 49, 158, 48); FILL(thin(li(p), 0.45f), 158, 79, 164, 55, 172, 57, 168, 82);
        FILL(flat(o), 138, 68, 200, 82, 272, 66, 272, 110, 138, 110);
        anywhere();
        SHAPE(fade(p, sh(p), 120, 70, 280, 120), 62, 98, 62, 98, 100, 82, 150, 88, 206, 92, 262, 88, 314, 80, 350, 94, 350, 94, 324, 112, 266, 120, 204, 122, 146, 124, 92, 116);
        LINE(o, 4, 63, 99, 92, 115, 146, 123, 204, 121, 266, 119, 324, 111, 349, 95); LINE(li(p), 3, 92, 94, 146, 98, 200, 101);
        gem_at(210, 84, 7, HEX(0xffc050), TGOLD);
        break; }
    case J_DUELIST:                                     /* a band across the brow, its ends flying */
        line_col = nk(a); line_w = 2.6f;
        SHAPE(fade(a, sh(a), 80, 110, 150, 130), 148, 108, 116, 118, 92, 140, 70, 144, 52, 136, 52, 136, 66, 160, 96, 162, 122, 144, 150, 126);
        SHAPE(flat(sh(a)), 148, 114, 126, 138, 112, 168, 92, 184, 92, 184, 118, 188, 136, 166, 152, 132);
        SHAPE(fade(a, sh(a), 150, 110, 262, 110), 146, 104, 172, 100, 206, 101, 236, 100, 257, 98, 257, 98, 258, 114, 258, 114, 236, 117, 206, 118, 174, 117, 146, 124, 146, 124);
        LINE(li(a), 2.6f, 154, 109, 180, 106, 214, 106); gem_at(228, 109, 5, TGOLD, TGOLD);
        break;
    case J_VANGUARD:                                    /* a winged circlet of steel; a helm would hide the face */
        line_col = nk(TSTEEL); line_w = 2.6f;
        SHAPE(fade(li(TSTEEL), sh(TSTEEL), 150, 90, 262, 120), 144, 108, 172, 96, 204, 97, 222, 82, 222, 82, 236, 97, 259, 96, 259, 96, 259, 109, 240, 111, 224, 124, 224, 124, 208, 112, 174, 112, 145, 124, 145, 124);
        for (int i = 2; i >= 0; i--) { float k = i * 13.0f; float q[] = {150 + k * 0.3f, 122 - k * 0.2f, 128 - k * 0.2f, 104 - k * 0.6f, 110 - k * 0.2f, 72 - k * 1.15f, 110 - k * 0.2f, 72 - k * 1.15f, 136 + k * 0.1f, 84 - k * 0.8f, 162 + k * 0.2f, 104 - k * 0.3f}; shape_(q, 6, fade(HEX(0xffffff), HEX(0xb8c4e0), 120, 60 - k, 156, 120)); }
        line_col = nk(TGOLD); line_w = 2.2f; oval(154, 114, 9, 9, flat(TGOLD), 1); gem_at(224, 103, 5.5f, HEX(0x4a86e0), TGOLD);
        break;
    case J_MENDER:                                      /* a thin circlet with a stone */
        LINE(nk(TGOLD), 7.5f, 146, 118, 176, 104, 212, 110, 236, 106, 259, 98); ink_((const float[]){146, 118, 176, 104, 212, 110, 236, 106, 259, 98}, 5, 4.6f, 1, 1, flat(TGOLD));
        gem_at(224, 109, 6, HEX(0x58d8c4), TGOLD);
        break;
    default:                                            /* a feather behind the ear */
        line_col = nk(HEX(0xd8483e)); line_w = 2.2f;
        SHAPE(fade(HEX(0xf07850), HEX(0xb83838), 120, 60, 150, 140), 152, 138, 128, 118, 112, 84, 108, 50, 108, 50, 130, 70, 146, 100, 156, 134);
        LINE(HEX(0x7a2430), 2, 152, 136, 134, 104, 114, 62);
        SHAPE(fade(HEX(0xffffff), HEX(0xd0c8dc), 110, 90, 150, 140), 150, 144, 122, 134, 100, 114, 90, 92, 90, 92, 116, 102, 138, 120, 154, 140);
    }
}
static void toon_person(Toon *t) {
    static const u32 CLOAK[NJOBS] = {0xd8483e, 0, 0, 0x35284e, 0x3c7040, 0xa01a2c};
    if (t->who == TW_WARDEN) { toon_warden(t); return; }
    if (t->who == TW_CREDITOR) { toon_creditor(t); return; }
    if (CLOAK[t->k.job] && t->who != N_SMITH && t->who != TW_EDRIC) toon_cloak(t, t->who == N_STABLE ? HEX(0x6a4428) : t->who == N_MAUD ? HEX(0x8a6424) : t->who == N_JOSS ? HEX(0x305880) : HEX(CLOAK[t->k.job]));
    float a = t->mood == TM_WARM ? 0.035f : t->mood == TM_GRIM ? -0.02f : 0.01f;
    float low = t->man ? 0 : 9;                          /* a shorter neck than the sheet's */
    tilted(a, 205, 260); tn.dy = low;
    toon_hair_back(t);
    tilted(0, 0, 0); tn.dy = 0;
    toon_neck(t);
    toon_wear(t);
    tilted(a, 205, 260); tn.dy = low;
    toon_face(t);
    toon_hair_front(t, brimmed(t));
    toon_brow(t, 188, t->man ? 143 : 139, t->man ? 21 : 19, 1); toon_brow(t, 239, t->man ? 142 : 138, t->man ? 13 : 11.5f, -1);
    toon_hat(t);
    tilted(0, 0, 0); tn.dy = 0;
}

/* ---------- who is who ---------- */
static Toon toon_of(Look k, int who) {
    static const u32 IRIS[6] = {0x4a7cc0, 0x4f9a50, 0x3f86d0, 0x3fa078, 0x8a62c0, 0x7a8ca8};
    u32 h = (u32)(k.skin * 7 + k.hair * 31 + k.style * 101 + 5) * 2654435761u;
    if (who == TW_EDRIC) k = (Look){0, 2, 5, J_KINDLER};         /* the captain's brother, as he was that night */
    Toon t = {.k = k, .who = who, .man = is_man(&k), .old = who == N_TAM || who == N_MAUD || who == N_ALDITH};
    u32 s = HEX(HSKIN[k.skin % 5]), r = HEX(HHAIR[k.hair % 6]);
    t.skin = s; t.skin1 = blendc(darker(s, 0.86f), HEX(0xc04a4a), k.skin > 2 ? 0.16f : 0.22f); t.skin2 = blendc(darker(s, 0.42f), HEX(0x5a1c2c), 0.45f);
    t.blush = blendc(s, HEX(0xe84a50), 0.55f); t.lip = blendc(s, HEX(0xd0304c), k.skin > 2 ? 0.48f : 0.58f);
    t.hair = r; t.hair1 = blendc(darker(r, 0.72f), HEX(0x4a2466), 0.18f); t.hair2 = blendc(r, HEX(0xfff4d8), 0.55f); t.hairink = blendc(darker(r, 0.30f), HEX(0x1c1028), 0.45f);
    t.iris = HEX(IRIS[(k.hair + hairdo(&k)) % 6]);
    if (k.skin >= 3) t.iris = blendc(t.iris, HEX(0x8a5020), 0.55f);
#define VARY(b, by) (1 + (((h >> (b) & 15) / 7.5f) - 1) * (by))
    t.eye = VARY(8, 0.04f); t.jaw = VARY(4, 0.05f) + (t.man && bearded(&k) ? 0.03f : 0); t.brow = VARY(16, 1.2f) - 1;
#undef VARY
    if (who == TW_EDRIC) {                              /* a ghost: every colour gone over to moonlight */
        u32 *c[] = {&t.skin, &t.skin1, &t.blush, &t.lip, &t.hair, &t.hair1, &t.hair2, &t.iris};
        for (int i = 0; i < LEN(c); i++) *c[i] = blendc(*c[i], i >= 4 && i < 7 ? HEX(0x9cc8f4) : HEX(0xa8dcec), i >= 4 && i < 7 ? 0.72f : 0.55f);
    }
    return t;
}
#endif
