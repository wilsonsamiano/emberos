/* The people of the story as they stand about: whole figures from their painted
 * turnaround sheets (folk/, cut by folk/cut.py). They never walk or fight, so
 * unlike the heroes (doll.h) they stay in one piece, and only breathe. */
#ifndef VW_STAND_H
#define VW_STAND_H
#include "hero.h"

typedef struct { short x, y, w, h; float mid; } StandView;       /* where it is on the sheet, and the spot between its feet */
typedef struct { StandView v[5]; int man; const u32 *px; int w, h; } Stand;     /* front, half right, side, half away, back */
static Stand *STANDS[NNPCS];                            /* filled once, before anything is painted */

static void stand_still(Easel *e, const Stand *s, float t, float facing) {
    Pose p = REST_POSE;
    Frame R, H, T, D;
    int flip;
    easel_clear(e, FIGSCALE * (s->man ? 1.08f : 1));
    e->fine = 1;
    e->part = 3;
    hero_frames(&p, facing, &R, &H, &T, &D);
    const StandView *v = &s->v[doll_view(&R, &flip)];
    Doll d = {.w = s->w, .h = s->h, .unit = 6, .px = s->px};
    DollPiece q = {.x = v->x, .y = v->y, .w = v->w, .h = v->h, .j = {{v->mid, v->h - 10}}};
    Look k = {1, 1, 0, 0};                              /* in the colours they were painted in */
    V3 up = v3(0, cosf(TILT), sinf(TILT)), foot = vmad(R.o, up, -hips(&p));
    float breath = 0.30f * sinf(6.2831853f * t / COMMON[AN_IDLE].len);
    Pin n[3][NETM];
    for (int j = 0; j < 3; j++) for (int i = 0; i < 2; i++) {        /* the chest rises; hips and feet stay */
        float x = (float)(i * q.w), y = j == 0 ? 0 : j == 1 ? q.h * 0.46f : q.h, X = (x - q.j[0][0]) / d.unit;
        n[j][i] = (Pin){vmad(v3(foot.x + (flip ? -X : X), foot.y, foot.z), up, (q.j[0][1] - y) / d.unit + (j == 0 ? breath : 0)), x, y};
    }
    doll_net(e, &d, &q, &k, n, 2, 3);
    finish(e);
}
#endif
