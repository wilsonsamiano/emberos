/* The people of Brightguard: their bodies, clothes, weapons and moves, as
 * figure.h paints them. */
#ifndef VW_HERO_H
#define VW_HERO_H
#include "figure.h"
#include "steed.h"

enum { AN_IDLE, AN_WALK, AN_READY, AN_HIT1, AN_HIT2, AN_ART1, AN_ART2, AN_ART3, AN_CAST, AN_LOOSE, AN_CHEER, AN_HURT, AN_DODGE, AN_FALL, AN_REST, AN_FISH, NANIMS, AN_FLY = AN_FISH };     /* (sixteen fit in a cel's key; nobody fishes from the saddle) */
/* a pose: where hands and feet are and how the body leans. Hands are measured
   from between the shoulders, feet from the ground under the hips; forward,
   up and right are plus. */
typedef struct {
    float pel[3], pit, yaw, lean, side, twist, hp, hy, hr[3], hl[3], fr[3], fl[3], wr[3], wl[3], cape, draw, face, trail, go, ar, al;      /* ar, al: the toes of the right and the left foot, down is plus */
} Pose;
#define NPOSE ((int)(sizeof(Pose) / sizeof(float)))
#define KN(f, n) {#f, (int)(offsetof(Pose, f) / sizeof(float)), n}
#include <stddef.h>
static const Knob KNOBS[] = {KN(pel, 3), KN(pit, 1), KN(yaw, 1), KN(lean, 1), KN(side, 1), KN(twist, 1), KN(hp, 1), KN(hy, 1), KN(hr, 3), KN(hl, 3), KN(fr, 3), KN(fl, 3), KN(wr, 3), KN(wl, 3), KN(cape, 1), KN(draw, 1), KN(face, 1), KN(trail, 1), KN(go, 1)};
static const Pose REST_POSE = {.hr = {6.6f, -11, 1.5f}, .hl = {-6.6f, -11, 1.5f}, .fr = {2.5f, 0, 0}, .fl = {-2.5f, 0, 0}, .wr = {0.1f, -0.75f, 0.65f}, .wl = {-0.1f, -0.75f, 0.65f}};

typedef struct { const char *m; float len, hit; u8 frames, loop; } Move;    /* length, the moment it lands, pictures painted of it */
/* each job stands ready in its own way; its moves start and end there */
static const char *const STANCE[NJOBS] = {
    "0 pel=0,-2.4,0 yaw=.45 lean=.16 twist=-.1 hy=-.35 fr=3.2,0,-5 fl=-2.4,0,4.6 hl=-4.2,-5,7 hr=6.6,-6,1 wr=.15,.75,.65 cape=.12",
    "0 pel=0,-3,0 yaw=-.4 lean=.3 hy=.35 hp=-.15 fr=2.6,0,5 fl=-3.4,0,-5.4 hr=4.6,-5.5,8.4 wr=-.35,.5,.8 hl=-6.4,-6.4,2 wl=-.25,.35,.9 cape=.2",
    "0 pel=0,-1.6,0 yaw=.4 lean=.1 hy=-.35 fr=3,0,-4 fl=-2.6,0,4 hr=5,-7.5,3.5 hl=-2.4,-3.6,6.6 wr=-.52,.78,.35 cape=.08",
    "0 pel=0,-1.8,0 yaw=-.4 lean=.14 hy=.35 fr=2.6,0,4.2 fl=-3,0,-4.4 hr=4.4,-3.4,7.6 wr=-.05,.72,.7 hl=-6.6,-7,1.2 cape=.14",
    "0 pel=0,-2,0 yaw=.95 lean=.06 hy=-.85 fr=3.2,0,-4.4 fl=-2.8,0,4.8 hl=-8,-3.6,6.4 wl=0,1,0 hr=1.6,-6,6 wr=-.6,0,.75 cape=.1",
    "0 pel=0,-2.6,0 yaw=-.36 lean=.2 hy=.34 hp=-.1 fr=5.2,0,4.2 fl=-5.2,0,-4.6 hr=6.2,-7.2,7.6 wr=.12,.7,.7 hl=-5.4,-6.6,6.2 wl=0,1,0 cape=.18",
};
#define BACK " ; "
static const Move MOVES[NJOBS][NANIMS] = {
    [J_VANGUARD] = {
        [AN_HIT1] = {"0 ; .13 twist=.75 lean=-.06 hr=7,5.5,-4.5 wr=.35,.5,-.8 hl=-4,-4.5,7.6 go=-1.5 pel=0,-1.6,-1 cape=.05; ^.21 trail=1 twist=-.7 lean=.42 hr=-1,-4.6,10.6 wr=-.55,-.12,.85 go=7 pel=0,-4,2 hl=-7.6,-6,1 cape=.6 face=1; .29 twist=-.95 hr=-6,-9.5,6 wr=-.85,-.45,-.1 trail=.4; .37 trail=0 face=0", 0.52f, 0.20f, 11, 0},
        [AN_HIT2] = {"0 ; .13 twist=-.85 hr=-6,-7,5 wr=-.8,-.3,-.45 lean=.2 go=-1 hl=-7,-6,3; ^.21 trail=1 twist=.75 lean=.2 hr=7.5,0,8.5 wr=.7,.4,.6 go=7 pel=0,-2,1.5 cape=.6 face=1; .29 twist=1 hr=8.6,5.5,0 wr=.5,.75,-.45 trail=.4; .37 trail=0 face=0", 0.52f, 0.20f, 11, 0},
        /* the shield, with the whole body behind it */
        [AN_ART1] = {"0 ; .16 twist=-.7 lean=.05 hl=-6.6,-6,1 pel=0,-4.4,-2 go=-4 cape=.05 hr=7,-8,-2; ^.27 twist=.95 lean=.5 hl=-1.2,-2.4,11.6 go=13 pel=0,-2.4,3 cape=1 face=1 hr=7.4,-8,-5 wr=.3,-.3,-.9; .40 hl=-1.4,-3,10.8 go=12; .5 face=0", 0.66f, 0.27f, 13, 0},
        /* a great wheel of the blade from behind */
        [AN_ART2] = {"0 ; .2 twist=1.15 lean=-.12 hr=6,7.5,-6 wr=.1,.2,-1 pel=0,-3.6,-2 go=-4 hl=-5,-3,7 cape=.05; ^.31 trail=1 twist=-.6 lean=.55 hr=1,-1,11 wr=-.2,.35,.9 go=12 pel=0,-5.4,3 face=1 cape=1; .37 twist=-1.1 hr=-5,-9,8.4 wr=-.8,-.55,.2; .5 trail=0; .56 face=0", 0.74f, 0.30f, 14, 0},
        /* up, and down with everything */
        [AN_ART3] = {"0 ; .14 pel=0,-6,0 lean=.4 hr=5,-7,5 go=0; .32 pel=0,13,1 fr=3,4,-4 fl=-2.6,6,3 lean=-.3 twist=.2 hr=2.4,8.4,-3 hl=-2.4,8,-3 wr=0,.35,-.95 go=8 cape=.9 face=1; ^.46 trail=1 pel=0,-6.4,2 fr=3.6,0,-6 fl=-3,0,6 lean=.75 twist=-.1 hr=1.4,-6,11 hl=-1.4,-6.6,10.6 wr=0,-.42,.9 go=15 cape=1; .54 trail=0; .72 face=0", 0.95f, 0.45f, 18, 0},
    },
    [J_DUELIST] = {
        [AN_HIT1] = {"0 ; .09 twist=.7 hr=6.6,3,-3 wr=.5,.5,-.7 go=-1; ^.15 trail=1 twist=-.65 hr=-2.4,-5,10 wr=-.8,-.2,.5 go=9 pel=0,-4.4,2 lean=.5 face=1 cape=.8; .22 hr=-6,-8,5 wr=-.8,-.3,-.4 trail=.4; .28 trail=0 face=0", 0.40f, 0.145f, 9, 0},
        [AN_HIT2] = {"0 ; .09 twist=-.7 hl=-6.6,3,-3 wl=-.5,.5,-.7 go=-1; ^.15 trail=-1 twist=.65 hl=2.4,-5,10 wl=.8,-.2,.5 go=9 pel=0,-4.4,2 lean=.5 face=1 cape=.8; .22 hl=6,-8,5 wl=.8,-.3,-.4 trail=-.4; .28 trail=0 face=0", 0.40f, 0.145f, 9, 0},
        /* both blades, crossed */
        [AN_ART1] = {"0 ; .14 pel=0,-5,-2 lean=.35 hr=7.4,5,-3 wr=.6,.55,-.6 hl=-7.4,5,-3 wl=-.6,.55,-.6 go=-4 cape=.05; ^.22 trail=2 lean=.55 pel=0,-4,3 hr=-4.6,-6,9 wr=-.8,-.35,.45 hl=4.6,-4.6,9.6 wl=.8,-.35,.45 go=13 face=1 cape=1; .34 hr=7.6,-3,7 wr=.85,.2,.5 hl=-7.6,-3,7 wl=-.85,.2,.5 trail=2; .42 trail=0 face=0", 0.60f, 0.21f, 13, 0},
        /* over the top, heel first */
        [AN_ART2] = {"0 ; .12 pel=0,-6,0 lean=.4; .27 pel=0,13,0 pit=-.5 fr=2,13,8 fl=-2.6,4,-3 lean=-.3 hr=7,-3,-3 hl=-7,-3,-3 go=6 cape=1 face=1; ^.38 pel=0,3,0 pit=.35 fr=1.4,5,13 fl=-2.6,0,-3 lean=.4 go=12; .46 pel=0,-5.4,0 pit=0 fr=2.6,0,6 fl=-3.4,0,-5 go=11; .56 face=0", 0.74f, 0.37f, 15, 0},
        /* a turning storm of blades */
        [AN_ART3] = {"0 ; .12 pel=0,-5,0 yaw=-1.2 hr=7,-1,0 wr=1,.1,0 hl=-7,-1,0 wl=-1,.1,0 go=-2; .30 yaw=2.9 pel=0,-2,0 trail=2 go=8 cape=1 face=1 lean=.1; .48 yaw=7.6 pel=0,3,0 fr=2,2,1 fl=-2,1,-1 go=12 hr=7.6,3,0 hl=-7.6,-4,0; ^.62 yaw=12.2 pel=0,-5.4,2 fr=2.6,0,5 fl=-3.4,0,-5.4 lean=.5 hr=-3,-5,10 wr=-.7,-.2,.7 hl=3,-6,10 wl=.7,-.2,.7 go=14; .72 trail=0; .82 yaw=12.166 face=0; .83 yaw=12.166", 0.96f, 0.60f, 20, 0},
    },
    [J_MENDER] = {
        [AN_HIT1] = {"0 ; .14 twist=.7 hr=6,4,-3 hl=0,5.6,3 wr=-.1,.75,-.6 go=-1 lean=-.05; ^.23 trail=1 twist=-.45 hr=1.4,-5,8 hl=-3,-6.6,4.6 wr=-.1,.06,1 lean=.42 go=6 pel=0,-3.4,1.4 cape=.5 face=1; .33 trail=0; .4 face=0", 0.56f, 0.22f, 11, 0},
        [AN_HIT2] = {"0 ; .14 twist=-.6 hr=-1,-6,7 hl=-5.4,-8,0 wr=-.6,.3,.5 go=-1; ^.23 trail=1 twist=.6 hr=5.6,-3,7 hl=-1,-6,6 wr=.75,.25,.6 lean=.3 go=6 pel=0,-3,1.4 cape=.5 face=1; .33 trail=0; .4 face=0", 0.56f, 0.22f, 11, 0},
        [AN_ART1] = {"0 ; .16 twist=.95 hr=4,-6,-5 hl=-2,-5,4 wr=-.1,.05,1 pel=0,-4,-2 go=-4; ^.25 twist=-.5 hr=2,-4,10.6 hl=-1.4,-5,5.4 wr=0,.04,1 lean=.5 pel=0,-4,3 go=13 cape=1 face=1 trail=3; .37 trail=0; .46 face=0", 0.64f, 0.245f, 12, 0},
    },
    [J_KINDLER] = {
        [AN_HIT1] = {"0 ; .13 twist=.5 hr=6.6,4,-2 wr=.2,.9,-.4 go=-1; ^.22 trail=1 twist=-.4 hr=1,-3.6,10.6 wr=-.3,-.1,.95 lean=.38 go=6 pel=0,-3.4,1.4 cape=.5 face=1; .32 trail=0; .4 face=0", 0.56f, 0.21f, 11, 0},
        [AN_HIT2] = {"0 ; .13 twist=-.6 hr=-4,-4,6.6 wr=-.8,.3,.3 go=-1; ^.22 trail=1 twist=.6 hr=7.6,-2,7 wr=.8,.2,.55 lean=.3 go=6 pel=0,-3,1.4 cape=.5 face=1; .32 trail=0; .4 face=0", 0.56f, 0.21f, 11, 0},
        [AN_ART1] = {"0 ; .16 twist=.8 hr=5,-4,-4 wr=0,.2,1 hl=-4,-3,8 pel=0,-4,-2 go=-4; ^.25 twist=-.5 hr=1.6,-3,11.4 wr=-.05,.05,1 hl=-7,-4,-3 lean=.5 pel=0,-4,3 go=13 cape=1 face=1 trail=3; .37 trail=0; .46 face=0", 0.64f, 0.245f, 12, 0},
    },
    [J_STRIDER] = {
        [AN_HIT1] = {"0 ; .12 hl=-7.6,-1,8.6 hr=-1.4,-1.6,8; .32 hr=3.4,-.6,2.4 draw=1 lean=-.05 hp=.05; .36 ; ^.38 draw=0 hr=6,0,-1.6; .46", 0.62f, 0.38f, 13, 0},
        [AN_HIT2] = {"0 ; .12 hl=-7.6,-1,8.6 hr=-1.4,-1.6,8; .32 hr=3.4,-.6,2.4 draw=1 lean=-.05 hp=.05; .36 ; ^.38 draw=0 hr=6,0,-1.6; .46", 0.62f, 0.38f, 13, 0},
        /* knee down, a long draw */
        [AN_ART1] = {"0 ; .18 pel=0,-8.4,0 fr=3,0,-7 fl=-2.8,0,5 hl=-7.6,0,8.8 hr=-1,-1,8 lean=-.05; .42 hr=4,0,1.2 draw=1.15 face=2; .5 face=1; ^.53 draw=0 hr=7.6,1,-4 cape=.8 lean=-.16; .64 face=0", 0.84f, 0.53f, 16, 0},
        /* low and quick */
        [AN_ART2] = {"0 ; .12 pel=0,-5.4,0 lean=.3 side=.2 hl=-7,-4,9 hr=-1,-4,8; .27 hr=3.8,-3.4,2 draw=1; ^.31 draw=0 hr=7,-2,-3 face=1 cape=.5; .42 face=0", 0.58f, 0.31f, 12, 0},
        /* straight up into the sky */
        [AN_ART3] = {"0 ; .2 lean=-.5 hp=-.4 hl=-6,8,5 hr=0,3,5 wl=0,.3,-1 pel=0,-3,-1; .46 hr=4,-1,0 draw=1.15; .54 face=1; ^.57 draw=0 hr=7,-4,-3 cape=.8; .74 face=0", 0.98f, 0.57f, 18, 0},
    },
    [J_RED] = {
        /* the point, and the whole arm behind it */
        [AN_HIT1] = {"0 ; .11 pel=0,-3.4,-1.6 hr=5.6,-3,1 wr=.68,.1,.72 go=-2 lean=0 cape=.05; ^.19 trail=3 hr=10.4,-1.6,9 wr=.70,.02,.71 pel=0,-5.4,3 fr=3,0,9.6 fl=-2.8,0,-6.4 hl=-8,-1,-5 lean=.3 go=9 face=1 cape=.9; .27 ; .32 trail=0 face=0", 0.46f, 0.18f, 10, 0},
        [AN_HIT2] = {"0 ; .11 twist=.5 hr=5,3.6,2 wr=.1,.85,-.5 go=-1; ^.19 trail=1 twist=-.55 hr=1.4,-5.4,9.4 wr=-.35,-.25,.9 go=8 pel=0,-4.4,2 lean=.34 face=1 cape=.7; .26 hr=-3.4,-7.6,6 wr=-.8,-.35,.35 trail=.4; .33 trail=0 face=0", 0.46f, 0.18f, 10, 0},
        /* one long step */
        [AN_ART1] = {"0 ; .18 pel=0,-6,-3 lean=.2 hr=4.4,-4,-2 wr=.68,.12,.72 fr=3,0,3 fl=-2.8,0,-7 go=-5 cape=.05 face=2; ^.27 trail=3 hr=11,-1,9.6 wr=.71,0,.7 pel=0,-7,4 fr=3,0,12 fl=-2.8,0,-8.6 hl=-8.6,1,-5.6 lean=.42 go=17 face=1 cape=1.1; .42 go=16; .5 trail=0 face=0", 0.66f, 0.26f, 13, 0},
        /* down one way, up the other */
        [AN_ART2] = {"0 ; .13 twist=.7 hr=6.4,5,-1 wr=.2,.8,-.6 go=-2 pel=0,-2,-1; ^.21 trail=1 twist=-.8 hr=-2.4,-7,8 wr=-.75,-.4,.5 go=8 pel=0,-5,2 lean=.4 face=1 cape=.8; .28 trail=.4 hr=-5,-7.4,5 wr=-.9,-.2,.1; ^.38 trail=1 twist=.7 hr=8.4,3.6,6 wr=.7,.6,.35 go=12 pel=0,-1.4,2 lean=.1 cape=1; .46 trail=.4 hr=8,6,1 wr=.4,.9,-.2; .54 trail=0 face=0", 0.70f, 0.36f, 14, 0},
        /* a flurry, and the one that counts */
        [AN_ART3] = {"0 ; .12 pel=0,-5,-2 hr=5,-3,1 wr=.68,.1,.72 go=-3 cape=.05 face=1; ^.18 trail=3 hr=10.4,1.4,8.6 wr=.7,.15,.7 go=7; .23 hr=6,-3,3 wr=.7,-.05,.7; ^.28 hr=10.6,-4.4,8.8 wr=.7,-.2,.7 go=8 ; .33 hr=6,0,3 wr=.68,.1,.72; ^.38 hr=10.6,.6,8.8 wr=.76,.05,.66 go=9; .43 hr=6,-3,3; ^.48 hr=10.6,-2.4,8.8 wr=.66,-.1,.74 go=10; .58 trail=0 hr=3.4,1,-1 wr=.6,.35,.72 pel=0,-7,-2 lean=.1 go=5 cape=.2; ^.67 trail=3 hr=11.4,-1,10 wr=.71,0,.7 pel=0,-7,4 fr=3,0,12 fl=-2.8,0,-8.6 hl=-8.6,2,-5.6 lean=.44 go=20 cape=1.2; .82 ; .88 trail=0 face=0", 1.04f, 0.66f, 21, 0},
    },
};
/* the moves everyone shares; what differs is in hero_pose */
static const Move COMMON[NANIMS] = {
    [AN_IDLE] = {NULL, 3.0f, 0, 12, 1}, [AN_WALK] = {NULL, 0.69f, 0, 16, 1}, [AN_READY] = {NULL, 1.1f, 0, 8, 1}, [AN_CAST] = {NULL, 0.8f, 0, 8, 1},
    [AN_LOOSE] = {"0 ; .06 pel=0,-3,-1 lean=-.1; ^.15 trail=0 lean=.4 pel=0,-2,2 go=3 cape=1 face=1; .34 ; .42 face=0", 0.56f, 0.13f, 10, 0},
    [AN_CHEER] = {"0 ; .12 pel=0,-4,0 lean=.25; ^.24 pel=0,2,0 lean=-.14 hr=7,9.6,2 wr=.12,1,.05 hl=-7.4,-5,2 fr=3,0,0 fl=-3,0,0 yaw=0 hy=0 face=1 cape=1; .32 pel=0,0,0; .58 ; .62 face=0", 0.80f, 0.24f, 13, 0},
    [AN_HURT] = {"0 lean=-.42 hp=-.5 hr=7.6,-2,1 hl=-7.6,-2,2 go=-5 pel=0,-2.6,-2 face=2 cape=-.3 twist=.4; .1 go=-6; .2 lean=-.2", 0.32f, 0, 6, 0},
    [AN_DODGE] = {"0 ; .09 pel=-1,1,-2 lean=-.1 side=-.45 go=-7 fr=2,2,1 cape=.7; .2 pel=-1,-3.6,-1 go=-7", 0.36f, 0, 7, 0},
    [AN_FALL] = {"0 lean=-.4 hp=-.5 pel=0,-2,-1 hr=8,0,1 hl=-8,0,1 face=2 go=-3; .22 pel=0,-8.6,0 lean=.55 hp=.5 pit=0 fr=2.6,0,-6 fl=-2.6,0,-6 hr=5,-9,6 hl=-5,-9,6 go=-4; .34 ; ^.6 pel=0,-14.6,-3 pit=1.42 lean=.1 fr=3.4,0,-10 fl=-3,0,-9 hr=8,1,2 hl=-7,3,3 hy=.7 hp=0 cape=0; .7", 0.70f, 0, 12, 0},
    [AN_REST] = {NULL, 2.6f, 0, 6, 1}, [AN_FISH] = {NULL, 1.6f, 0, 8, 1},
};
static const Move STRIDE = {NULL, 0.745f, 0, 16, 1};         /* a man's: longer steps, and fewer of them */
static const Move *move_of(int job, int an) { const Move *m = &MOVES[job][an]; return m->len > 0 ? m : &COMMON[an]; }
static void run_text(const char *s, float t, const Pose *base, Pose *p) { read_motion(s, KNOBS, LEN(KNOBS), (const float *)base, NPOSE, t, (float *)p); }
static void hero_pose(int job, int man, int an, float t, Pose *p) {
    Pose ready, b = REST_POSE;
    const Move *m = man && an == AN_WALK ? &STRIDE : move_of(job, an);
    float w = 6.2831853f * t / m->len;
    run_text(STANCE[job], 0, &REST_POSE, &ready);
    *p = REST_POSE;
    switch (an) {
    case AN_IDLE:
        p->pel[1] = -0.35f + 0.35f * sinf(w); p->hr[1] += 0.4f * sinf(w - 0.6f); p->hl[1] += 0.4f * sinf(w - 0.6f); p->lean = 0.02f * sinf(w); p->cape = 0.06f + 0.05f * sinf(w - 1);
        if (job == J_MENDER || job == J_KINDLER) { p->hr[0] = 7.2f; p->hr[1] = -7 + 0.35f * sinf(w); p->hr[2] = 4.4f; p->wr[0] = 0.04f; p->wr[1] = 1; p->wr[2] = 0.05f; }
        if (job == J_VANGUARD) { p->hl[0] = -6.6f; p->hl[1] = -8.6f; p->hl[2] = 3.4f; }
        if (job == J_DUELIST) { p->wr[2] = -0.7f; p->wl[2] = -0.7f; }
        if (job == J_RED) { p->wr[0] = 0.25f; p->wr[1] = -0.8f; p->wr[2] = 0.4f; p->hl[0] = -5.6f; p->hl[1] = -9; p->hl[2] = 2.4f; }
        if (job == J_STRIDER) { p->wl[1] = 0.94f; p->wl[2] = 0.35f; p->hl[1] = -9.4f; p->hl[2] = 3; }
        if (man) {                                      /* at ease: the weight on one leg, the other foot a little out and forward, and a slow breath */
            float br = sinf(w); p->lean = -0.03f + 0.014f * br; p->hp = 0.03f; p->pel[1] = -0.5f + 0.16f * br; p->pel[0] = -0.7f + 0.12f * sinf(w + 1); p->side = -0.035f; p->hy = 0.06f * sinf(w - 0.8f);
            p->fr[0] += 0.7f; p->fr[2] = 2.2f; p->fl[2] = -0.6f; p->hr[2] += 0.6f; if (job != J_VANGUARD && job != J_RED && job != J_STRIDER) p->hl[1] += 0.3f;
        }
        if (t > m->len * 0.86f && t < m->len * 0.94f) p->face = 2;
        break;
    case AN_WALK: {
        float u = t / m->len, c = cosf(w), up2 = cosf(2 * w - 4 * 3.1415927f * FOOT_DOWN / 2), s = c;      /* c: 1 as the right foot lands, -1 as the left one does */
        run_leg(u, p->fr, &p->ar); run_leg(u + 0.5f, p->fl, &p->al);
        p->fr[0] = 2.0f; p->fl[0] = -2.0f;
        p->pel[1] = -0.6f - 0.65f * up2; p->pel[0] = 0.5f * sinf(w);           /* lowest over the foot that carries, highest between two steps */
        p->lean = man ? 0.29f : 0.27f; p->twist = (man ? 0.20f : 0.17f) * c; p->hy = -0.4f * p->twist; p->hp = -0.14f; p->side = 0.035f * sinf(w);
        /* each arm goes with the other side's leg, and its shoulder too (the twist): the whole arm comes forward and the hand rises in front, then the elbow goes back past the body */
        for (int k = 0; k < 2; k++) { float *h = k ? p->hl : p->hr, sg = k ? -1 : 1, a = -c * sg; h[0] = sg * ((man ? 6.8f : 5.6f) - 1.2f * fmaxf(0, a)); h[1] = -12.4f + 1.5f * a + 2.5f * a * a; h[2] = 3.4f + 5.8f * a; }
        p->cape = 0.60f + 0.10f * cosf(2 * w - 1);
        if (job == J_MENDER || job == J_KINDLER) { p->hr[0] = 6.4f; p->hr[1] = -8.6f; p->hr[2] = 4.6f - 2.6f * s; p->wr[0] = 0; p->wr[1] = 1; p->wr[2] = 0.34f; }
        if (job == J_VANGUARD) { p->wr[2] = -0.55f; p->wr[1] = -0.7f; p->hl[0] = -6.0f; p->hl[1] = -8.8f; p->hl[2] = 4.4f + 2.8f * s; }
        if (job == J_DUELIST) { p->wr[2] = p->wl[2] = -0.9f; p->wr[1] = p->wl[1] = -0.35f; p->lean = 0.33f; }
        if (job == J_RED) { p->wr[0] = 0.2f; p->wr[1] = -0.55f; p->wr[2] = -0.75f; }
        if (job == J_STRIDER) { p->wl[1] = 0.7f; p->wl[2] = 0.7f; }
        break; }
    case AN_READY:
        *p = ready;
        p->pel[1] += 0.55f * sinf(w); p->hr[1] += 0.7f * sinf(w - 0.7f); p->hl[1] += 0.55f * sinf(w - 0.9f); p->cape += 0.06f * sinf(w - 1.2f);
        if (job == J_DUELIST) { p->pel[1] += 0.6f * fabsf(sinf(w)); p->hr[2] += 0.8f * sinf(w); }
        break;
    case AN_CAST: {
        *p = ready;
        float s = sinf(w);
        p->yaw = 0; p->hy = 0; p->cape = 0.55f + 0.2f * s; p->face = 2; p->lean = -0.05f; p->pel[1] = -1 + 0.5f * s; p->fr[2] = -2.4f; p->fl[2] = 2.4f;
        if (job == J_KINDLER) { p->hr[0] = 5.4f; p->hr[1] = 4.6f + s; p->hr[2] = 5; p->wr[0] = -0.1f; p->wr[1] = 1; p->wr[2] = 0.2f; p->hl[0] = -5; p->hl[1] = -1.4f - s; p->hl[2] = 7.4f; }
        else if (job == J_RED) {                        /* the blade before the face, the spell in the other hand */
            p->hr[0] = 4.2f; p->hr[1] = -4.6f + 0.4f * s; p->hr[2] = 7; p->wr[0] = 0.10f; p->wr[1] = 1; p->wr[2] = 0.12f; p->hl[0] = -6.8f; p->hl[1] = 2.6f + 1.2f * s; p->hl[2] = 6.4f;
        }
        else { p->hr[0] = 3.4f; p->hr[1] = -2.4f + 0.7f * s; p->hr[2] = 7; p->hl[0] = -2.6f; p->hl[1] = -4 + 0.7f * s; p->hl[2] = 7; p->wr[0] = -0.08f; p->wr[1] = 1; p->wr[2] = 0.1f; }
        break; }
    case AN_FISH: {                                     /* a foot forward, both hands on the rod */
        float s = sinf(w);
        p->pel[1] = -1.2f + 0.3f * s; p->fr[0] = 2.8f; p->fr[2] = 3.4f; p->fl[0] = -2.8f; p->fl[2] = -3; p->lean = -0.04f - 0.03f * s; p->cape = 0.10f + 0.05f * s; p->hp = 0.08f;
        p->hr[0] = 3.6f; p->hr[1] = -6.4f + 0.5f * s; p->hr[2] = 7.6f; p->hl[0] = -1.2f; p->hl[1] = -8.2f + 0.5f * s; p->hl[2] = 5.4f; p->wr[0] = 0.40f; p->wr[1] = 0.78f + 0.05f * s; p->wr[2] = 0.58f; p->wl[1] = 1; p->wl[2] = 0;
        break; }
    case AN_REST: {
        float s = sinf(w);
        p->pel[1] = -9.2f + 0.3f * s; p->fr[0] = 3.2f; p->fr[2] = -6; p->fl[0] = -3; p->fl[2] = 4.8f; p->lean = 0.26f + 0.02f * s; p->hp = 0.24f; p->face = 2;
        p->hr[0] = 6.4f; p->hr[1] = -9; p->hr[2] = 4.6f; p->hl[0] = -4; p->hl[1] = -9.6f; p->hl[2] = 6.4f; p->wr[0] = 0.1f; p->wr[1] = job == J_MENDER || job == J_KINDLER || job == J_VANGUARD ? (job == J_VANGUARD ? -1 : 1) : -0.3f; p->wr[2] = job == J_DUELIST ? 1 : 0.1f; p->wl[1] = 0.9f; p->wl[2] = 0.4f;
        break; }
    default: {
        b = ready;
        b.trail = 0;
        run_text(m->m, t, &b, p);
        if (an == AN_LOOSE) {                           /* the spell leaves */
            float k = clampf(t / 0.15f, 0, 1); k *= k;
            float hr1[3] = {2.6f, -1.4f, 10.4f}, wr1[3] = {-0.05f, job == J_MENDER ? 0.9f : 0.25f, job == J_MENDER ? 0.4f : 1};
            if (job == J_MENDER) { hr1[1] = 5.4f; hr1[2] = 6; }
            float bk = t > 0.36f ? (t - 0.36f) / 0.2f : 0;
            for (int i = 0; i < 3; i++) { p->hr[i] = (i == 1 ? 4 : ready.hr[i]) * (1 - k) + hr1[i] * k; p->wr[i] = (i == 1) * (1 - k) + wr1[i] * k; p->hr[i] += (ready.hr[i] - p->hr[i]) * bk; p->wr[i] += (ready.wr[i] - p->wr[i]) * bk; }
            p->hl[0] = -7.4f; p->hl[1] = 1 - 6 * bk; p->hl[2] = 5 * k * (1 - bk);
        }
        /* and back to the stance over the last part */
        if (!m->loop && an != AN_FALL) {
            float t0 = m->len - 0.14f, k = clampf((t - t0) / 0.14f, 0, 1);
            k = k * k * (3 - 2 * k);
            float *a = (float *)p; const float *r = (const float *)&ready;
            float keep = p->yaw;
            for (int i = 0; i < NPOSE; i++) a[i] += (r[i] - a[i]) * k;
            if (job == J_DUELIST && an == AN_ART3 && t > 0.6f) p->yaw = keep;
        }
        break; }
    }
    if (man) {                                          /* a wider stand, planted lower in a fight, and arms that hang clear of a broad back */
        float wide = an == AN_IDLE ? 0.9f : an == AN_WALK ? 0.4f : 1.1f;
        p->fr[0] += wide; p->fl[0] -= wide;
        if (an == AN_IDLE || an == AN_WALK) { p->hr[0] += 1.5f; p->hl[0] -= 1.5f; }
        else if (an != AN_FALL && an != AN_REST && an != AN_FISH && p->pel[1] < 2) p->pel[1] -= 0.7f;
    }
}

/* ---------- looks ---------- */
typedef struct { u8 skin, hair, style, job; } Look;       /* style: 0 to 2 a woman's hair, short, long or wild; 3 to 5 a man's; 6 and 7 a man's, short or long, with a beard */
static int is_man(const Look *k) { return k->style >= 3; }
static int hairdo(const Look *k) { return k->style % 3; }
static int bearded(const Look *k) { return k->style >= 6; }
static const u32 HSKIN[5] = {0xffdcbc, 0xf2c296, 0xd09868, 0x9e6a48, 0x6e4a38};
static const u32 HHAIR[6] = {0x3e3040, 0x8e5030, 0xf0c060, 0xd05432, 0x6484c4, 0xdcd8e6};
static void hero_mats(Easel *e, const Look *k) {
    static const u32 A[NJOBS] = {0x3c62b0, 0xc03440, 0xf2ead8, 0x6a409c, 0x4a8a4c, 0xc02034}, B[NJOBS] = {0x8a97b4, 0x3a3048, 0x6fb8b4, 0x35284e, 0xd2b27a, 0xf0e8de}, C[NJOBS] = {0xd8483e, 0xf4ead4, 0xd8b45c, 0xf08a34, 0x7a4c34, 0x34283a};
    Mat *m = e->mat;
    m[MT_SKIN] = matte(HSKIN[k->skin % 5]); m[MT_SKIN].soft = 1; m[MT_SKIN].c[0] = HEX(0x7a3a3e); m[MT_SKIN].c[1] = blendc(HSKIN[k->skin % 5], HEX(0x8a3c40), 0.5f);
    m[MT_HAIR] = matte(HHAIR[k->hair % 6]);
    m[MT_A] = matte(A[k->job]); m[MT_B] = matte(B[k->job]); m[MT_C] = matte(C[k->job]); m[MT_D] = matte(k->job == J_RED ? 0x40364a : 0x4c4058); m[MT_E] = matte(k->job == J_RED ? 0x776c80 : 0xe8dcc8);
    m[MT_STEEL] = metal(0xaebcd6); m[MT_GOLD] = metal(0xe4b04a); m[MT_LEATHER] = matte(0x80523a); m[MT_WOOD] = matte(0xa06c40); m[MT_WHITE] = matte(0xf6f2ea); m[MT_DARK] = matte(0x2c2438);
    m[MT_GLOW] = glowing(k->job == J_MENDER ? 0x7ff0dc : k->job == J_KINDLER ? 0xff9a3c : k->job == J_RED ? 0xffe4ea : 0xf4f8ff); m[MT_GLOW2] = glowing(k->job == J_DUELIST ? 0xffb0a0 : k->job == J_VANGUARD ? 0xbcd8ff : k->job == J_STRIDER ? 0xd8ffc0 : k->job == J_RED ? 0xff8aa4 : m[MT_GLOW].c[3]);
    m[MT_EYE] = glowing(0x2a1e38); for (int i = 0; i < TONES; i++) m[MT_EYE].c[i] = HEX(0x2a1e38);
    m[MT_MOUTH] = matte(0x9c3c44); for (int i = 0; i < TONES; i++) m[MT_MOUTH].c[i] = HEX(0x8c343c);
    for (int i = 1; i < 3; i++) m[MT_SKIN].c[i] = blendc(m[MT_SKIN].c[i], m[MT_SKIN].c[3], 0.25f);
    m[MT_GLOW].c[3] = k->job == J_KINDLER ? HEX(0xffa040) : m[MT_GLOW].c[3];
}
#include "visage.h"
static Visage visage_of(const Look *k, int mood, float gaze, float fine) {
    static const u32 IRIS[6] = {0x4a7cc0, 0x5c8a4c, 0x4a7ab8, 0x4c8c74, 0x7a6ab4, 0x9c6c30};
    u32 h = (u32)(k->skin * 7 + k->hair * 31 + k->style * 101 + 5) * 2654435761u;
#define VARY(b, by) (1 + (((h >> (b) & 15) / 7.5f) - 1) * (by))
    Visage v = {.man = is_man(k), .beard = bearded(k), .longb = bearded(k) && hairdo(k) == 1, .old = k->hair % 6 == 5 && is_man(k), .lips = !is_man(k) && hairdo(k) == 1, .mood = mood,
        .jaw = VARY(4, 0.07f), .nose = VARY(8, 0.09f), .wing = VARY(12, 0.14f), .brow = VARY(16, 1) - 1, .set = VARY(20, 0.04f), .tilt = VARY(24, 0.8f) - 0.6f * is_man(k), .mouth = VARY(28, 0.09f), .cheek = VARY(6, 1) - 1,
        .gaze = gaze, .fine = fine, .skin = HSKIN[k->skin % 5], .hair = HHAIR[k->hair % 6], .iris = HEX(IRIS[(k->hair + hairdo(k)) % 6])};
#undef VARY
    if (k->skin >= 3) v.iris = blendc(v.iris, HEX(0x6a4020), 0.6f);
    return v;
}
static int hair_skin(const void *arg, V3 q) {
    const Look *k = arg;
    float edge = 0.30f + 0.10f * sinf(q.x * 11 + hairdo(k) * 2) + (hairdo(k) == 2 ? 0.12f : 0);
    if (q.z > 0.04f && q.y < edge && fabsf(q.x) < 0.90f) return -1;
    if ((hairdo(k) != 1 || is_man(k)) && q.y < (is_man(k) ? -0.30f : -0.42f) + 0.1f * sinf(q.x * 9) && q.z > -0.75f) return -1;
    if (q.z > 0.1f && q.y < -0.3f) return -1;
    return MT_HAIR;
}
static int helm_skin(const void *arg, V3 q) {
    (void)arg;
    if (q.z > 0.10f && q.y < 0.34f && fabsf(q.x) < 0.70f + 0.1f * q.y) return -1;
    if (q.y < -0.50f) return -1;
    if (fabsf(q.x) < 0.11f && q.y > 0.32f) return MT_GOLD;
    if (q.z > 0.02f && q.y < 0.48f && q.y > 0.32f) return MT_GOLD;
    return MT_STEEL;
}
static int hood_skin(const void *arg, V3 q) { (void)arg; if (q.z > 0.0f && q.y < 0.46f && fabsf(q.x) < 0.84f - 0.25f * fmaxf(0, q.y)) return -1; if (q.y < -0.62f) return -1; return MT_A; }
static int chest_skin(const void *arg, V3 q) {
    const Look *k = arg;
    float ax = fabsf(q.x);
    switch (k->job) {
    case J_VANGUARD: if (q.y < -0.55f) return MT_LEATHER; if (q.z > 0 && ax < 0.07f) return MT_GOLD; if (q.z > 0 && fabsf(q.y - 0.55f + ax * 0.3f) < 0.09f) return MT_GOLD; return MT_STEEL;
    case J_DUELIST: if (q.z > 0 && ax < 0.42f - (0.5f - q.y) * 0.32f && q.y > -0.6f) return MT_C; if (q.z > 0 && ax < 0.50f - (0.5f - q.y) * 0.32f) return MT_GOLD; return MT_A;
    case J_MENDER: if (q.z > 0 && ax < 0.24f) return ax > 0.16f ? MT_GOLD : MT_B; if (q.y > 0.62f) return MT_GOLD; return MT_A;
    case J_KINDLER: if (q.z > 0 && ax < 0.09f) return MT_C; if (q.z > 0 && fabsf(ax - 0.42f) < 0.06f) return MT_GOLD; return MT_A;
    case J_RED: {                                       /* a black jacket, red down the front and edged with gold, a white cloth at the throat */
        float in = 0.20f + (q.y + 0.2f) * 0.22f;
        if (q.y > 0.80f) return MT_WHITE;
        if (q.z > 0 && ax < 0.20f && q.y > 0.34f - ax) return MT_WHITE;
        if (q.z > 0 && ax < in) return ax < 0.06f ? MT_GOLD : MT_A;
        if (q.z > 0 && ax < in + 0.09f) return MT_GOLD;
        return MT_D; }
    default: if (fabsf(q.y - 0.05f - q.x * 0.75f) < 0.13f) return MT_LEATHER; return q.y < -0.4f ? MT_B : MT_A;
    }
}
static int shield_skin(const void *arg, V3 q) {
    (void)arg;
    if (q.z < 0.0f) return -1;
    if (q.y < -0.15f && fabsf(q.x) > (q.y + 1.02f) * 1.05f) return -1;                /* it narrows to a point */
    float r = fmaxf(fabsf(q.x) / 0.80f, q.y > -0.15f ? fabsf(q.y) / 0.84f : fabsf(q.x) / fmaxf(0.05f, (q.y + 0.86f) * 1.0f));
    if (r > 1) return MT_GOLD;
    float d = hypotf(q.x, q.y - 0.18f);                 /* the Beacon's sun */
    if (d < 0.26f) return MT_GOLD;
    if (d < 0.50f && fabsf(sinf(atan2f(q.y - 0.18f, q.x) * 4)) > 0.8f) return MT_GOLD;
    return fabsf(q.x) < 0.04f ? MT_WHITE : MT_A;
}

#define FIGSCALE 0.86f
/* how high the hips are: legs of a grown person, bent as far as the pose says */
#define HIPS 21.5f
#define HEADSIZE 0.82f
#define THIGH (HIPS * 0.482f)
static float hips(const Pose *p) { return HIPS + p->pel[1] * (p->pel[1] < 0 ? HIPS / 17 : 1); }
static void hero_frames(const Pose *p, float facing, Frame *root, Frame *hip, Frame *tor, Frame *head) {
    *root = turned(standing(facing), 0, 0, 0);
    *root = moved(*root, 0, 0, p->go);
    Frame R = turned(*root, 0, 0, p->yaw);
    *hip = turned(moved(R, p->pel[0], hips(p), p->pel[2]), p->pit, 0, 0);
    *tor = turned(*hip, p->lean, p->side, p->twist);
    *head = turned(moved(*tor, 0, 14.6f, 0.4f), p->hp - p->lean * 0.55f, -p->side * 0.5f, p->hy - p->twist * 0.6f);
    *root = R; root->o = hip->o;
}
#include "doll.h"
/* where the hands ended up, for the trails */
typedef struct { V3 r0, r1, l0, l1; } Tips;
static const float WLEN[NJOBS] = {17, 11.5f, 21, 13, 0, 19}, WBACK[NJOBS] = {0, 0, 12, 5, 0, 0};
static void hero_tips(const Doll *d, int job, int man, const Pose *p, float facing, Tips *o) {
    if (d) { Bones b; doll_bones(d, p, man, 0, facing, &b); o->r0 = vmad(b.hand[0], b.w[0], WLEN[job] * 0.3f); o->r1 = vmad(b.hand[0], b.w[0], WLEN[job]); o->l0 = vmad(b.hand[1], b.w[1], WLEN[job] * 0.3f); o->l1 = vmad(b.hand[1], b.w[1], WLEN[job]); return; }
    Frame R, H, T, D;
    hero_frames(p, facing, &R, &H, &T, &D);
    V3 wr = vnorm(dirof(&T, v3(p->wr[0], p->wr[1], p->wr[2]))), wl = vnorm(dirof(&T, v3(p->wl[0], p->wl[1], p->wl[2])));
    V3 sh = at(&T, 5.4f, 11.8f, 0), hr = at(&T, p->hr[0], 11.8f + p->hr[1], p->hr[2]), hl = at(&T, p->hl[0], 11.8f + p->hl[1], p->hl[2]);
    bend(sh, &hr, 6.8f, 6.6f, v3(0, -1, 0)); sh = at(&T, -5.4f, 11.8f, 0); bend(sh, &hl, 6.8f, 6.6f, v3(0, -1, 0));
    o->r0 = vmad(hr, wr, WLEN[job] * 0.3f); o->r1 = vmad(hr, wr, WLEN[job]); o->l0 = vmad(hl, wl, WLEN[job] * 0.3f); o->l1 = vmad(hl, wl, WLEN[job]);
}
/* where the end of the rod is, in world pixels from the feet: to the right, and up */
#define ROD 30
static void rod_tip(const Look *k, float t, float facing, float *right, float *over) {
    Pose p;
    Frame R, H, T, D;
    float z = FIGSCALE * (k->style >= 3 ? 1.08f : 1);
    facing += facing == 2 ? -0.3f : facing == 6 ? 0.3f : facing == 3 ? -0.15f : facing == 5 ? 0.15f : 0;
    hero_pose(k->job, k->style >= 3, AN_FISH, t, &p);
    const Doll *d = doll_of(k);
    if (d) { Bones b; doll_bones(d, &p, k->style >= 3, 0, facing, &b); V3 q = vmad(b.hand[0], b.w[0], ROD); *right = q.x * z; *over = q.y * z; return; }
    hero_frames(&p, facing, &R, &H, &T, &D);
    V3 q = vmad(at(&T, p.hr[0], 11.8f + p.hr[1], p.hr[2]), vnorm(dirof(&T, v3(p.wr[0], p.wr[1], p.wr[2]))), ROD);
    *right = q.x * z; *over = q.y * z;
}
/* the sweep the blade has just made */
static void trail(Easel *e, const Doll *d, int job, int man, int an, float t, float facing, int left, float amount) {
    V3 a0 = {0, 0, 0}, a1 = {0, 0, 0};
    int n = 14;
    float back = 0.11f * clampf(amount, 0.4f, 1.2f);
    for (int i = 0; i <= n; i++) {
        Pose p;
        Tips o;
        float k = (float)i / n;
        hero_pose(job, man, an, fmaxf(0, t - back * k), &p);
        hero_tips(d, job, man, &p, facing, &o);
        V3 in = left ? o.l0 : o.r0, out = left ? o.l1 : o.r1;
        in = vlerp(in, out, 0.95f * k * k);             /* it thins toward its tail */
        out = vmad(out, vsub(out, in), 0.12f * (1 - k));
        in.z -= 0.6f; out.z -= 0.6f;
        if (i) flat4(e, a0, a1, out, in, k < 0.45f ? MT_GLOW : MT_GLOW2, 0.2f - k * 0.5f);
        a0 = in; a1 = out;
    }
}
static void cape(Easel *e, const Frame *T, const Frame *R, float flow, float t, float w0, float w1, float len, int mat, int trim) {
    V3 p[12][NETW];
    int W = 9, H = 7;
    V3 up = v3(0, cosf(TILT), sinf(TILT));
    for (int i = 0; i < W; i++) {
        float u = (float)i / (W - 1) * 2 - 1;
        V3 q = at(T, u * w0, 12.6f - fabsf(u) * 1.0f, -2.6f + fabsf(u) * 1.8f);
        for (int j = 0; j < H; j++) {
            float s = (float)j / (H - 1), f = clampf(flow, -0.2f, 1.1f), wave = sinf(u * 5.5f + t * 9 + s * 3) * (0.5f + f) * s * 1.3f;
            float a = f * 1.25f * (0.45f + 0.55f * s) + (s < 0.6f ? 0.34f : 0.16f);
            V3 d = vadd(vmul(up, -cosf(a)), vmul(R->f, -sinf(a)));
            if (j) q = vmad(q, d, len / (H - 1));
            p[j][i] = vmad(vmad(q, R->r, u * (w1 - w0) * s), R->f, wave - (1 - u * u) * 2.2f * (0.4f + s));
        }
    }
    cloth(e, p, W, H, 0, mat, trim, 1);
}
/* cloth round the legs: a robe, a coat's skirt, a tabard */
static void skirt(Easel *e, const Frame *H, V3 fr, V3 fl, float len, float w0, float d0, float w1, float t, float flow, int mat, int trim, int split) {
    V3 p[12][NETW];
    int W = 16, N = 7;
    V3 mid = vmul(vadd(fr, fl), 0.5f), hip = at(H, 0, 1.5f, 0), dn = vsub(mid, hip);
    float full = fmaxf(vlen(dn), 1), k = fminf(1, len / full);
    float sx = fabsf(vdot(vsub(fr, fl), H->r)), sz = fabsf(vdot(vsub(fr, fl), H->f));
    for (int j = 0; j < N; j++) {
        float s = (float)j / (N - 1), g = s * k;
        V3 c = vmad(vmad(hip, dn, g), H->f, -flow * 3.2f * s * s);
        for (int i = 0; i < W; i++) {
            float a = 6.2831853f * i / W, r = 1 + 0.10f * s * sinf(a * 5 + t * 7);
            float x = sinf(a) * (w0 + (w1 - w0) * s + sx * 0.30f * g) * r, z = cosf(a) * (d0 + (w1 * 0.85f - d0) * s + sz * 0.5f * g) * r;
            if (split && s > 0.1f && fabsf(sinf(a)) < 0.45f && cosf(a) > 0) x += (sinf(a) >= 0 ? 1 : -1) * s * 2.6f;
            p[j][i] = vmad(vmad(c, H->r, x), H->f, z);
        }
    }
    cloth(e, p, W, N, 1, mat, trim, 1);
}
static void arm(Easel *e, V3 s, V3 *h, V3 hint, int up, int low, int glove, float fat, int man, int cap) {
    V3 el = bend(s, h, 6.8f, 6.6f, hint);
    limb(e, s, el, 2.5f * fat, 2.0f * fat, up);
    limb(e, el, vlerp(el, *h, 0.84f), 2.05f * fat, 1.7f * fat, low);
    if (man) { ball(e, vmad(s, vsub(el, s), 0.06f), 2.5f * fat + (cap == up ? 0.35f : 0.75f), cap); limb(e, vlerp(s, el, 0.35f), vlerp(s, el, 0.70f), 2.35f * fat, 2.3f * fat, up); limb(e, vlerp(el, *h, 0.12f), vlerp(el, *h, 0.45f), 2.1f * fat, 1.95f * fat, low); }     /* shoulder, upper arm and forearm */
    ball(e, *h, man ? 2.45f : 1.95f, glove);
}
/* in the saddle: a run and standing still */
static const Move RIDE[3] = {{"", 2.4f, 0, 8, 1}, {"", 0.50f, 0, 14, 1}, {"", 0.80f, 0, 14, 1}};      /* standing, running, flying */
static int ride_go(int an) { return an == AN_WALK ? GO_RUN : an == AN_FLY ? GO_FLY : GO_STAND; }
static void ride_pose(int go, float t, Pose *p) {
    Gait g = gait_of(go, t, RIDE[go].len);
    *p = REST_POSE;
    p->pel[1] = SADDLE + g.y * 0.9f + (go == GO_RUN ? 0.5f * sinf(2 * g.w - 0.9f) : 0); p->pel[2] = -1.8f;
    p->lean = go == GO_FLY ? 0.62f : go ? 0.30f + 0.03f * cosf(2 * g.w) : 0.02f; p->hp = go == GO_FLY ? -0.22f : go ? -0.08f : 0;
    for (int s = 0; s < 2; s++) { float *f = s ? p->fl : p->fr, *h = s ? p->hl : p->hr, sg = s ? -1 : 1; f[0] = sg * 9.4f; f[1] = 22.5f + g.y * 0.9f; f[2] = go == GO_FLY ? -5.0f : 1.0f; h[0] = sg * 2.7f; h[1] = go ? -6.4f : -7.6f; h[2] = 8.6f; }
    p->cape = go == GO_FLY ? 0.95f + 0.1f * sinf(g.w) : go ? 0.72f + 0.1f * sinf(g.w) : 0.1f;
}
/* the blades that are worn at the hip while there is no fight; staves and bows stay in the hand */
static int put_away(const Easel *e, int job, int an) { return !e->armed && (job == J_RED || job == J_VANGUARD || job == J_DUELIST) && (an == AN_IDLE || an == AN_WALK || an == AN_FISH || an == AN_REST); }
static void hilt(Easel *e, int job, V3 h, V3 w, V3 g, V3 fore) {
    if (job == J_VANGUARD) {
        limb(e, vmad(h, w, -3.4f), vmad(h, w, 1.6f), 0.85f, 0.85f, MT_LEATHER); ball(e, vmad(h, w, -3.8f), 1.3f, MT_GOLD);
        limb(e, vmad(vmad(h, w, 2.0f), g, -3.8f), vmad(vmad(h, w, 2.0f), g, 3.8f), 0.95f, 0.95f, MT_GOLD);
    } else if (job == J_DUELIST) {
        limb(e, vmad(h, w, -2.6f), vmad(h, w, 1.2f), 0.75f, 0.75f, MT_DARK); limb(e, vmad(vmad(h, w, 1.5f), g, -2.0f), vmad(vmad(h, w, 1.5f), g, 2.0f), 0.8f, 0.8f, MT_GOLD);
    } else {
        limb(e, vmad(h, w, -3.0f), vmad(h, w, 1.4f), 0.75f, 0.75f, MT_DARK); ball(e, vmad(h, w, -3.4f), 1.15f, MT_GOLD);
        Frame q; q.o = vmad(h, w, 2.0f); q.u = w; q.r = g; q.f = vcross(q.r, q.u); egg(e, &q, 2.9f, 1.3f, 2.9f, MT_GOLD, NULL, NULL);
        limb(e, vmad(h, w, 2.0f), vadd(vmad(h, w, -2.4f), vmul(fore, 1.9f)), 0.5f, 0.5f, MT_GOLD);
    }
}
/* one of them in its sheath. F: which way the wearer looks; hip: where the belt holds it; s: -1 on the left, 1 on the right. on, off: how far the hilt and the sheath are brought before the body, for a body that is only a picture */
static void worn(Easel *e, int job, const Frame *F, V3 hip, int s, float on, float off) {
    V3 w = vnorm(dirof(F, v3(s * 0.20f, -0.66f, -0.72f))), g = vnorm(vcross(w, F->r)), h = vmad(hip, w, -3.2f), z = v3(0, 0, 1);
    float ln = WLEN[job] + 1, fat = job == J_VANGUARD ? 1.7f : job == J_DUELIST ? 1.35f : 1.2f;
    V3 a = vmad(vmad(h, w, 2.8f), z, off), b = vmad(vmad(h, w, ln), z, off);
    e->part = (u8)(s < 0 ? 26 : 27);
    if (job == J_DUELIST) { V3 m = vmad(a, w, 5), c = vmad(m, vnorm(vmad(w, g, 0.18f)), 6); limb(e, a, m, fat, fat, MT_LEATHER); limb(e, m, c, fat, 0.8f, MT_LEATHER); b = c; }
    else limb(e, a, b, fat, fat * 0.75f, MT_LEATHER);
    limb(e, a, vmad(a, w, 1.3f), fat + 0.25f, fat + 0.25f, MT_GOLD); limb(e, vmad(b, w, -1.6f), b, fat * 0.8f + 0.2f, fat * 0.55f + 0.2f, MT_GOLD);
    e->part = (u8)(s < 0 ? 28 : 29);
    hilt(e, job, vmad(h, z, on), w, g, F->f);
}
/* weapons, tools and the bird under the saddle: whatever the hands (hr, hl) hold, pointing along wr and wl. sr, sl: the shoulders */
static void held(Easel *e, const Doll *d, int job, int man, const Pose *p, int an, float t, float facing, int coat, const Frame *T, V3 hr, V3 hl, V3 wr, V3 wl, V3 sr, V3 sl, const V3 *foot) {
    V3 up = v3(0, cosf(TILT), sinf(TILT));
    int away = put_away(e, job, an);
    e->part = 16;
    V3 side = vnorm(vcross(wr, T->r));
    if (coat) {
        Frame q = standing(facing);
        for (int s = -1; s <= 1; s += 2) { V3 f = foot[s < 0]; limb(e, vmad(vmad(f, q.u, -2.4f), q.r, -1.8f), vmad(vmad(f, q.u, -2.4f), q.r, 1.8f), 0.8f, 0.8f, MT_GOLD); }     /* stirrups */
        bird(e, q, coat - 1, ride_go(an), t, RIDE[ride_go(an)].len, &hr, &hl);
    } else if (an == AN_FISH) {                                /* a rod, whatever the trade of arms */
        V3 a = vmad(hr, wr, -7), b = vmad(hr, wr, 6), c = vmad(hr, wr, 18), d = vmad(hr, wr, ROD);
        limb(e, a, b, 0.95f, 0.85f, MT_LEATHER); limb(e, b, c, 0.8f, 0.6f, MT_WOOD); limb(e, c, d, 0.6f, 0.4f, MT_WOOD); ball(e, a, 1.1f, MT_GOLD);
        e->part = 17; ball(e, vmad(vmad(hr, wr, -2.6f), side, -1.8f), 1.7f, MT_STEEL);
    } else switch (job) {
    case J_VANGUARD: {
        V3 g = vnorm(vcross(wr, vadd(T->r, vmul(T->f, 0.2f))));
        if (!away) { hilt(e, job, hr, wr, g, T->f); e->part = 17; blade(e, vmad(hr, wr, 2.6f), vmad(hr, wr, WLEN[job] + 2), g, 1.75f, 3.4f, MT_STEEL); }
        e->part = 18;                                   /* the shield, on the forearm */
        V3 out = vnorm(vadd(vsub(hl, at(T, 1.0f, 8, -3)), vmul(T->r, -1.2f)));
        Frame q; q.o = vmad(hl, out, 0.4f); q.f = out; q.u = vnorm(vsub(vadd(T->u, vmul(up, 0.4f)), vmul(out, vdot(vadd(T->u, vmul(up, 0.4f)), out)))); q.r = vcross(q.f, q.u); if (vdot(q.r, T->r) < 0) q.r = vmul(q.r, -1);
        egg(e, &q, 6.4f, 8.6f, 2.6f, MT_A, shield_skin, NULL); break; }
    case J_DUELIST:
        for (int s = 0; s < 2 && !away; s++) {
            V3 h = s ? hl : hr, w = s ? wl : wr, g = vnorm(vcross(w, T->r)), cu = vmad(w, g, 0.18f);
            e->part = (u8)(17 + s);
            hilt(e, job, h, w, g, T->f);
            V3 m = vmad(h, w, 7); blade(e, vmad(h, w, 1.8f), vmad(m, w, 0.6f), g, 1.5f, 0.1f, MT_STEEL); blade(e, m, vmad(m, vnorm(cu), 6.2f), g, 1.45f, 4.6f, MT_STEEL);
        }
        break;
    case J_RED: {                                       /* a thin blade behind a round guard */
        V3 g = vnorm(vcross(wr, vadd(T->r, vmul(T->f, 0.2f))));
        if (away) break;
        hilt(e, job, hr, wr, g, T->f);
        e->part = 17; blade(e, vmad(hr, wr, 2.6f), vmad(hr, wr, WLEN[job] + 2), g, 1.05f, 6.5f, MT_STEEL); break; }
    case J_MENDER: case J_KINDLER: {
        float ln = WLEN[job], bk = WBACK[job];
        V3 tip = vmad(hr, wr, ln), a = vmad(hr, wr, -bk);
        limb(e, a, tip, 0.9f, 0.95f, MT_WOOD); ball(e, a, 1.2f, MT_GOLD);
        e->part = 17;
        if (job == J_MENDER) {
            V3 g = vnorm(vcross(wr, v3(0, 0, 1)));      /* a ring of gold about a crystal */
            V3 c = vmad(tip, wr, 3.6f), o = {0, 0, 0};
            for (int i = 0; i <= 12; i++) { float a2 = -0.35f + i * (6.2832f - 0.0f) / 12; V3 q = vmad(vmad(c, wr, -cosf(a2) * 4.0f), g, sinf(a2) * 4.0f); if (i) limb(e, o, q, 0.85f, 0.85f, MT_GOLD); o = q; }
            e->part = 18; limb(e, vmad(c, wr, -1.4f), vmad(c, wr, 1.6f), 1.9f, 1.0f, MT_GLOW); limb(e, vmad(c, wr, 4.0f), vmad(c, wr, 6.6f), 0.9f, 0.3f, MT_GOLD);
        } else {
            for (int i = 0; i < 3; i++) { float a2 = i * 2.094f; V3 q = vadd(vmul(T->r, cosf(a2)), vmul(side, sinf(a2))); limb(e, tip, vmad(vmad(tip, wr, 3.0f), q, 2.3f), 0.8f, 0.7f, MT_WOOD); limb(e, vmad(vmad(tip, wr, 3.0f), q, 2.3f), vmad(vmad(tip, wr, 5.4f), q, 1.3f), 0.7f, 0.35f, MT_WOOD); }
            e->part = 18; ball(e, vmad(tip, wr, 3.0f), 2.1f, MT_GLOW);
            for (int i = 0; i < 3; i++) limb(e, vmad(tip, wr, 3.6f), vadd(vmad(tip, wr, 4), vadd(vmul(up, 3.4f + sinf(t * 17 + i * 2)), vmul(T->r, (i - 1) * 1.2f))), 1.2f, 0.2f, MT_GLOW);
        }
        break; }
    case J_STRIDER: {
        /* the bow bends, the string follows the right hand */
        V3 fw = vnorm(vsub(hl, vlerp(sl, sr, 0.5f)));
        if (p->draw > 0.02f) fw = vnorm(vsub(hl, hr));
        V3 u = vnorm(vsub(wl, vmul(fw, vdot(wl, fw))));
        float b = clampf(p->draw, 0, 1.2f);
        V3 t0 = vmad(vmad(hl, u, 11 - b * 1.6f), fw, -3.0f - b * 2.4f), t1 = vmad(vmad(hl, u, -11 + b * 1.6f), fw, -3.0f - b * 2.4f);
        V3 m0 = vmad(vmad(hl, u, 6), fw, 0.8f), m1 = vmad(vmad(hl, u, -6), fw, 0.8f);
        limb(e, hl, m0, 1.0f, 1.0f, MT_WOOD); limb(e, hl, m1, 1.0f, 1.0f, MT_WOOD); limb(e, m0, t0, 1.0f, 0.55f, MT_WOOD); limb(e, m1, t1, 1.0f, 0.55f, MT_WOOD);
        limb(e, vmad(hl, u, 1.9f), vmad(hl, u, -1.9f), 1.35f, 1.35f, MT_LEATHER); ball(e, t0, 0.95f, MT_GOLD); ball(e, t1, 0.95f, MT_GOLD);
        e->part = 17;
        V3 nock = b > 0.02f ? hr : vlerp(t0, t1, 0.5f);
        limb(e, t0, nock, 0.28f, 0.28f, MT_WHITE); limb(e, t1, nock, 0.28f, 0.28f, MT_WHITE);
        if (b > 0.02f) { V3 q = vmad(hl, fw, 4.6f); limb(e, hr, q, 0.42f, 0.42f, MT_WHITE); limb(e, q, vmad(q, fw, 2.4f), 1.1f, 0.15f, MT_STEEL); limb(e, hr, vmad(hr, fw, 2.6f), 1.1f, 0.6f, MT_C); }
        break; }
    }
    if (p->trail != 0 && job != J_STRIDER) {
        e->part = 30;
        if (p->trail == 3 || (p->trail > 2.05f)) { V3 tip = vmad(hr, wr, WLEN[job] + 6); for (int i = 0; i < 3; i++) limb(e, vmad(tip, wr, -3), vmad(vadd(vmad(tip, wr, -16), vmul(up, (i - 1) * 2.6f)), T->r, (i - 1) * 1.6f), i == 1 ? 1.1f : 0.6f, 0.1f, MT_GLOW); }
        else { if (p->trail > 0) trail(e, d, job, man, an, t, facing, 0, p->trail > 1.3f ? 1 : p->trail); if (p->trail < 0 || p->trail > 1.3f) trail(e, d, job, man, an, t, facing, 1, 1); }
    }
}
#include "dollpaint.h"
#include "film.h"
/* coat: 1 and up for one who rides, 0 on foot */
static void hero(Easel *e, const Look *k, int an, float t, float facing, int coat) {
    Pose p;
    int job = k->job;
    /* seen from the side, everyone turns a little toward us: faces show */
    facing += facing == 2 ? -0.3f : facing == 6 ? 0.3f : facing == 3 ? -0.15f : facing == 5 ? 0.15f : 0;
    if (coat) ride_pose(ride_go(an), t, &p); else hero_pose(job, is_man(k), an, t, &p);
    const Film *f = FILMS[job][is_man(k)];
    if (f && !coat && film_hero(e, f, k, &p, an, t, facing)) return;
    const Doll *d = doll_of(k);
    if (d) { doll_hero(e, d, k, &p, an, t, facing, coat); return; }
    easel_clear(e, FIGSCALE * (is_man(k) ? 1.08f : 1));
    hero_mats(e, k);
    Frame R, H, T, D;
    hero_frames(&p, facing, &R, &H, &T, &D);
    V3 up = v3(0, cosf(TILT), sinf(TILT));
    int man = is_man(k), caster = job == J_MENDER || job == J_KINDLER, robe = caster && !man, hd_ = hairdo(k);
    float broad = man ? 1.36f : 0.94f;                  /* across the shoulders */
    /* legs: feet are measured from the ground, and turn with the body when it does */
    Frame G = R;
    if (fabsf(p.pit) > 0.01f) { G = H; G.o = vmad(H.o, H.u, -hips(&p)); }
    else G.o = vmad(R.o, up, -hips(&p));
    if (an == AN_FALL && p.pit > 0) { G = R; G.o = vmad(R.o, up, -hips(&p)); }
    V3 foot[2];
    for (int s = 0; s < 2; s++) {
        const float *f = s ? p.fl : p.fr;
        float sg = s ? -1 : 1;
        e->part = (u8)(1 + s);
        V3 hip = at(&H, sg * (man ? 3.1f : 2.7f), 0, 0), an_ = at(&G, f[0] - p.pel[0] * 0, f[1] + 2.0f, f[2]);
        V3 kn = bend(hip, &an_, THIGH, THIGH, vmad(G.f, G.r, sg * 0.25f));
        int thigh = job == J_VANGUARD ? MT_D : job == J_DUELIST ? MT_B : job == J_STRIDER ? MT_B : job == J_RED ? MT_E : robe ? MT_A : MT_D, shin = job == J_VANGUARD ? MT_STEEL : robe ? MT_A : job == J_RED ? MT_C : MT_LEATHER;
        if (robe) e->part = 5;
        limb(e, hip, kn, robe ? 2.6f : man ? 4.0f : 3.1f, robe ? 2.0f : man ? 3.0f : 2.4f, thigh);
        limb(e, vlerp(kn, an_, 0.12f), robe ? vlerp(kn, an_, 0.7f) : an_, robe ? 2.0f : man ? 3.0f : 2.45f, man ? 2.15f : 1.9f, shin);
        if (job == J_VANGUARD) ball(e, vmad(kn, G.f, 0.7f), 2.3f, MT_STEEL);
        if (job == J_DUELIST || job == J_STRIDER || job == J_RED) { Frame c = G; c.o = vlerp(kn, an_, job == J_RED ? 0.12f : 0.25f); egg(e, &c, job == J_RED ? 3.3f : 2.8f, job == J_RED ? 1.4f : 1.0f, job == J_RED ? 3.2f : 2.8f, job == J_STRIDER ? MT_E : job == J_RED ? MT_C : MT_D, NULL, NULL); }
        Frame ft = G;
        float pt = coat ? -0.12f : an == AN_WALK ? (s ? p.al : p.ar) : f[1] > 1 ? 0.5f : 0;
        ft = turned(ft, pt, 0, 0);
        limb(e, vmad(an_, ft.u, -0.6f), vmad(vmad(an_, ft.f, 3.3f), ft.u, -1.0f), man ? 2.35f : 1.9f, man ? 1.9f : 1.55f, job == J_VANGUARD ? MT_STEEL : job == J_RED ? MT_C : MT_LEATHER);
        foot[s] = an_;
    }
    /* body */
    e->part = 3;
    { Frame q = moved(H, 0, 1.0f, 0); egg(e, &q, 4.3f, 3.4f, 3.4f, robe ? MT_A : job == J_VANGUARD ? MT_D : job == J_STRIDER ? MT_B : MT_B, NULL, NULL); }
    limb(e, at(&H, 0, 1.5f, 0), at(&T, 0, 7, 0), man ? 4.2f : 3.4f, man ? 5.4f : 3.7f, job == J_VANGUARD || job == J_RED ? MT_D : MT_A);
    { Frame q = moved(T, 0, 8.6f, 0.2f); egg(e, &q, (job == J_VANGUARD ? 5.9f : 5.2f) * broad, man ? 5.6f : 5.2f, (job == J_VANGUARD ? 4.5f : 3.9f) * (man ? 1.2f : 1), MT_A, chest_skin, k); }
    if (man) { V3 a = at(&T, -5.8f, 11.6f, -0.6f), b = at(&T, 5.8f, 11.6f, -0.6f), c = at(&T, 0, 13.4f, -0.4f); limb(e, a, c, 2.5f, 2.9f, job == J_VANGUARD ? MT_STEEL : job == J_RED ? MT_D : MT_A); limb(e, b, c, 2.5f, 2.9f, job == J_VANGUARD ? MT_STEEL : job == J_RED ? MT_D : MT_A); }      /* the shoulders slope up to a thick neck */
    { Frame q = moved(H, 0, 2.6f, 0); q = turned(q, p.lean * 0.3f, 0, 0); egg(e, &q, man ? 4.9f : 4.6f, 1.05f, man ? 4.2f : 3.9f, caster ? MT_GOLD : MT_LEATHER, NULL, NULL); e->part = 4; ball(e, at(&q, 0, 0, 3.7f), 1.15f, MT_GOLD); }
    e->part = 5;
    if (job == J_VANGUARD) skirt(e, &H, foot[0], foot[1], 8.2f, man ? 5.8f : 4.5f, man ? 5.0f : 3.8f, man ? 7.2f : 5.6f, t, p.cape, MT_A, MT_GOLD, 0);
    else if (job == J_DUELIST) skirt(e, &H, foot[0], foot[1], man ? 6.0f : 11.5f, man ? 5.7f : 4.4f, man ? 5.0f : 3.7f, man ? 7.2f : 6.4f, t, p.cape + 0.3f, MT_A, MT_GOLD, 1);
    else if (job == J_RED) skirt(e, &H, foot[0], foot[1], 5.4f, man ? 5.7f : 4.5f, man ? 5.0f : 3.8f, man ? 6.7f : 5.6f, t, p.cape * 0.5f, MT_D, MT_GOLD, 0);      /* a jacket, no longer than the hips */
    else if (job == J_STRIDER) skirt(e, &H, foot[0], foot[1], man ? 6.0f : 6.6f, man ? 5.8f : 4.5f, man ? 5.0f : 3.7f, man ? 7.0f : 5.8f, t, p.cape, MT_A, MT_E, 0);
    else if (man) skirt(e, &H, foot[0], foot[1], 7.6f, 5.8f, 5.2f, 7.2f, t, p.cape, MT_A, job == J_MENDER ? MT_GOLD : MT_C, 1);     /* a surcoat over trousers and boots */
    else skirt(e, &H, foot[0], foot[1], 40, 4.5f, 3.8f, 6.8f, t, p.cape, MT_A, job == J_MENDER ? MT_GOLD : MT_C, 0);
    if (robe && job == J_MENDER && p.pit < 0.6f) {      /* a long stole down the front */
        for (int s = -1; s <= 1; s += 2) { V3 a = at(&T, s * 2.1f, 11, 3.6f), b = at(&T, s * 2.2f, 4, 4.4f), c = vadd(vlerp(at(&H, s * 2.0f, 0, 0), foot[s < 0], 0.55f), vmul(H.f, 5.4f)); limb(e, a, b, 0.95f, 0.95f, MT_B); limb(e, b, c, 0.95f, 1.0f, MT_B); ball(e, c, 1.25f, MT_GOLD); }
    }
    /* what hangs down the back */
    e->part = 6;
    if (job == J_VANGUARD) cape(e, &T, &R, p.cape, t, 5.2f, 7.4f, 21, MT_C, MT_GOLD);
    if (job == J_KINDLER) cape(e, &T, &R, p.cape, t, 5.0f, 8.0f, 19, MT_B, MT_C);
    if (job == J_RED) cape(e, &T, &R, p.cape, t, man ? 6.4f : 5.0f, man ? 7.0f : 5.8f, 10.5f, MT_A, MT_GOLD);      /* short, so that it never passes for a gown */
    if (job == J_STRIDER) cape(e, &T, &R, p.cape, t, 4.6f, 6.8f, 17, MT_A, MT_E);
    if (job == J_STRIDER) {                             /* the quiver */
        e->part = 7;
        V3 a = at(&T, 3.2f, 4, -4.6f), b = at(&T, 5.4f, 14, -5.0f);
        limb(e, a, b, 1.8f, 2.1f, MT_LEATHER); ball(e, vlerp(a, b, 0.92f), 2.35f, MT_GOLD);
        for (int i = 0; i < 3; i++) { V3 q = vadd(b, vmul(T.r, (i - 1) * 1.3f)); limb(e, q, vmad(q, T.u, 4.4f), 0.45f, 0.95f, i == 1 ? MT_C : MT_WHITE); }
    }
    /* head: drawn as large as a child's would be, and brought down to size about the neck */
    limb(e, at(&T, 0, 12, 0), at(&T, 0, 15, 0.3f), man ? 3.3f : 1.9f, man ? 3.1f : 1.8f, MT_SKIN);
    Frame hd = turned(moved(D, 0, 7.0f, 0.2f), -0.17f, 0, 0);      /* chin up a little: we look down on them */
    e->part = 8;
    shrunk(e, at(&D, 0, 0.6f, 0), HEADSIZE);
    if (hd.f.z > -0.30f) { Visage v = visage_of(k, (int)(p.face + 0.5f), clampf(hd.r.z * 0.45f, -0.26f, 0.26f), 1.15f / e->k); visage(e, &hd, &v); }
    else {                                              /* from behind: a skull, a jaw, and the beard that shows past it */
        Frame q = moved(hd, 0, 0.6f, -0.2f); egg(e, &q, 5.35f, 5.7f, 5.6f, MT_SKIN, NULL, NULL);
        limb(e, at(&hd, -2.4f, -4.2f, 1.2f), at(&hd, 2.4f, -4.2f, 1.2f), man ? 2.5f : 1.8f, man ? 2.5f : 1.8f, bearded(k) ? MT_HAIR : MT_SKIN);
    }
    if (job != J_VANGUARD && job != J_STRIDER) for (int s = -1; s <= 1; s += 2) { Frame q = moved(hd, s * 5.5f, -1.5f, -0.5f); egg(e, &q, 0.9f, 1.8f, 1.2f, MT_SKIN, NULL, NULL); }
    e->part = 9;
    { Frame q = moved(hd, 0, 0.5f, -0.35f); if (job != J_VANGUARD) egg(e, &q, job == J_STRIDER ? 6.3f : 6.7f, job == J_STRIDER ? 6.4f : 6.8f, job == J_STRIDER ? 6.2f : 6.6f, MT_HAIR, hair_skin, k); }
    float sway = p.cape * 2.2f + 0.3f * sinf(t * 6);
    if (hd_ == 0 && job != J_VANGUARD) { for (int i = -2; i <= 2; i++) limb(e, at(&hd, i * 2.0f, 4.6f, 4.4f - abs(i) * 0.5f), at(&hd, i * 2.4f + 0.8f, 2.3f, 6.1f - abs(i) * 0.9f), 1.35f, 0.4f, MT_HAIR); }
    if (hd_ == 1 && man) {                              /* swept back, down to the shoulders */
        for (int i = -2; i <= 2; i++) { V3 a = at(&hd, i * 2.3f, 0.5f, -4.4f), b = vmad(vmad(a, up, -6.6f + abs(i) * 0.4f), R.f, -1.2f - sway * 0.9f); limb(e, a, b, 2.5f, 0.7f, MT_HAIR); }
        if (job != J_VANGUARD && job != J_STRIDER) for (int i = -2; i <= 2; i++) limb(e, at(&hd, i * 1.5f, 3.9f, 4.9f - abs(i) * 0.6f), at(&hd, i * 1.7f, 6.3f - abs(i) * 0.55f, -0.5f), 0.8f, 1.2f, MT_HAIR);
    } else if (hd_ == 1) {
        for (int s = -1; s <= 1; s += 2) limb(e, at(&hd, s * 5.7f, 0.5f, 0.4f), vmad(vmad(at(&hd, s * 6.0f, -3, -0.6f), up, -5), R.f, -sway * 0.6f), 1.5f, 0.9f, MT_HAIR);
        for (int i = -2; i <= 2; i++) { V3 a = at(&hd, i * 2.2f, -1, -4.6f), b = vmad(vmad(a, up, -9.5f), R.f, (job == J_STRIDER ? 1.2f : -1) - sway * 1.6f), c = vmad(vmad(b, up, -3.4f), R.f, -sway); limb(e, a, b, 2.5f, 2.0f, MT_HAIR); limb(e, b, c, 2.0f, 0.6f, MT_HAIR); }
        if (job != J_VANGUARD) for (int i = -1; i <= 1; i++) limb(e, at(&hd, i * 2.6f, 4.8f, 4.2f), at(&hd, i * 3.2f - 1, 2.5f, 6.0f - abs(i)), 1.4f, 0.5f, MT_HAIR);
    }
    if (hd_ == 2) {
        if (job == J_DUELIST || job == J_MENDER) for (int i = 0; i < 8; i++) { static const float q[8][3] = {{-3, 5, 3}, {0, 6, 3}, {3, 5, 3}, {-5, 4, -1}, {5, 4, -1}, {-2, 6, -2}, {2, 6, -2}, {0, 4, -5}}; limb(e, at(&hd, q[i][0], q[i][1], q[i][2]), vmad(at(&hd, q[i][0] * 1.75f, q[i][1] * 1.62f, q[i][2] * 1.5f), R.f, -sway * 0.5f), 2.0f, 0.35f, MT_HAIR); }
        for (int s = -1; s <= 1; s += 2) limb(e, at(&hd, s * 5.4f, 1.0f, man ? 0.6f : 2.2f), at(&hd, s * (man ? 5.6f : 6.6f), man ? -2.2f : -3.6f, man ? 1.6f : 2.8f), 1.3f, 0.3f, MT_HAIR);
    }
    e->part = 10;
    if (job == J_VANGUARD) {
        Frame q = moved(hd, 0, 0.5f, -0.2f);
        egg(e, &q, 6.9f, 7.1f, 6.9f, MT_STEEL, helm_skin, NULL);
        V3 a = at(&hd, 0, 7.0f, 1.0f);
        for (int i = 0; i < 5; i++) { V3 b = vmad(at(&hd, 0, 10.6f - i * 1.7f, -1.0f - i * 2.1f), R.f, -sway * (0.3f + i * 0.3f)); limb(e, a, b, 1.9f, 1.8f - i * 0.2f, MT_C); a = b; }
        for (int s = -1; s <= 1; s += 2) { Frame w = moved(hd, s * 6.4f, 1.6f, 0); limb(e, w.o, at(&w, s * 0.8f, 4.4f, -3.0f), 1.5f, 0.4f, MT_GOLD); }
    } else if (job == J_DUELIST) {
        Frame q = moved(hd, 0, 3.5f, -0.2f); q = turned(q, -0.12f, 0, 0);
        egg(e, &q, 7.0f, 1.25f, 6.9f, MT_GOLD, NULL, NULL);
        for (int s = 0; s < 2; s++) { V3 a = at(&hd, 1.2f - s * 2.4f, 2.0f, -6.6f), b = vmad(vmad(a, up, -3.2f + sway * 1.3f - s), R.f, -3 - sway * 1.6f), c = vmad(vmad(b, up, -3 + sway * 1.2f + sinf(t * 9 + s) * 0.9f), R.f, -2.4f - sway * 1.7f); limb(e, a, b, 0.8f, 1.05f, MT_GOLD); limb(e, b, c, 1.05f, 0.5f, MT_GOLD); }
    } else if (job == J_MENDER) {
        Frame q = moved(hd, 0, 3.7f, -0.1f); q = turned(q, -0.10f, 0, 0);
        egg(e, &q, 6.8f, 0.85f, 6.7f, MT_GOLD, NULL, NULL); ball(e, at(&q, 0, 0.4f, 6.8f), 1.35f, MT_GLOW);
        Frame w = moved(T, 0, 11.6f, -1.6f); egg(e, &w, 5.4f, 2.6f, 3.8f, MT_A, NULL, NULL);     /* the hood, down */
    } else if (job == J_KINDLER) {
        Frame q = moved(hd, 0, 4.4f, -0.8f); q = turned(q, -0.20f, 0.05f, 0);
        egg(e, &q, 10.6f, 1.25f, 9.6f, MT_A, NULL, NULL);
        V3 a = at(&q, 0, 0.6f, 0), b = at(&q, 0, 7.0f, -0.6f), c = vmad(at(&q, 1.0f, 12.2f, -3.6f), R.f, -sway * 0.6f), d = vmad(at(&q, 2.6f, 14.2f, -8.4f), R.f, -sway * 1.2f);
        limb(e, a, b, 6.9f, 4.6f, MT_A); limb(e, b, c, 4.6f, 2.5f, MT_A); limb(e, c, d, 2.5f, 0.7f, MT_A);
        Frame w = moved(q, 0, 1.9f, 0); egg(e, &w, 7.4f, 1.1f, 7.2f, MT_C, NULL, NULL); ball(e, at(&w, 0, 0.2f, 7.1f), 1.5f, MT_GOLD); ball(e, d, 1.2f, MT_GLOW);
    } else if (job == J_RED) {                          /* a wide hat, its brim rolled up at the sides, the crown creased, and a white plume */
        Frame q = moved(hd, 0, 4.2f, -0.4f); q = turned(q, 0.03f, 0.07f, 0);
        V3 n[12][NETW];
        for (int j = 0; j < 6; j++) for (int i = 0; i < 16; i++) {
            float a = 6.2831853f * i / 16, u = j / 5.0f, sd = sinf(a), rx = 5.8f + 7.6f * u, rz = 5.8f + 7.4f * u;
            n[j][i] = at(&q, sd * (rx - 1.7f * u * u * fabsf(sd)), 5.4f * u * u * powf(fabsf(sd), 2.4f) - 1.3f * u * u * (1 - fabsf(sd)), cosf(a) * rz);
        }
        cloth(e, n, 16, 6, 1, MT_A, MT_GOLD, 1);
        Frame c = moved(q, 0, 1.4f, 0); egg(e, &c, 6.3f, 2.4f, 6.3f, MT_A, NULL, NULL);
        {   /* the crown: straight sides, higher at the back, a dent along the top and a pinch in front */
            for (int j = 0; j < 7; j++) for (int i = 0; i < 16; i++) {
                float a = 6.2831853f * i / 16, u = j / 6.0f, sd = sinf(a), co = cosf(a), w = u < 0.7f ? 1 - 0.16f * u : 0.89f * sqrtf(fmaxf(0, 1 - (u - 0.7f) / 0.3f)), top = u < 0.7f ? u / 0.7f : 1;
                float pinch = co > 0.2f ? 1 - 0.30f * top * (co - 0.2f) * (1 - fabsf(sd)) : 1;
                n[6 - j][i] = at(&q, sd * 6.5f * w * (co > 0 ? 1 - 0.16f * co * top : 1), 7.6f * top + (u >= 0.7f ? (1 - w / 0.89f) * -2.2f + 0.5f * (w / 0.89f) : 0) - 1.1f * co * top, co * 6.6f * w * pinch);
            }
            cloth(e, n, 16, 7, 1, MT_A, MT_A, 0);
        }
        c = moved(q, 0, 1.5f, 0); egg(e, &c, 7.0f, 1.25f, 6.9f, MT_C, NULL, NULL); ball(e, at(&c, 0, 0.1f, 6.7f), 1.25f, MT_GOLD);
        e->part = 13;
        V3 o = at(&q, -6.4f, 2.2f, 1.6f);
        ball(e, o, 1.3f, MT_GOLD);
        for (int i = 1; i <= 6; i++) { float u = i / 6.0f; V3 b = vmad(at(&q, -7.2f - 1.6f * sinf(u * 2.6f), 2.2f + 9.0f * sinf(u * 2.0f), 1.6f - 14.5f * u), R.f, -sway * u); limb(e, o, b, 0.8f + 1.3f * sinf(u * 2.6f), 0.8f + 1.3f * sinf(fminf(1, u + 0.17f) * 2.75f), MT_WHITE); o = b; }
    } else {
        Frame q = moved(hd, 0, 0.9f, -0.7f);
        egg(e, &q, 7.7f, 7.7f, 7.5f, MT_A, hood_skin, NULL);
        limb(e, at(&q, 0, 4.6f, -4.4f), vmad(at(&q, 0, 1.2f, -10.4f), R.f, -sway), 3.4f, 0.8f, MT_A);
        V3 a = at(&hd, 6.0f, 5.0f, -0.6f); limb(e, a, vmad(at(&hd, 8.8f, 11.4f, -5.6f), R.f, -sway), 0.7f, 1.4f, MT_C); limb(e, vmad(a, hd.f, 1.2f), vmad(at(&hd, 7.6f, 9.0f, -5.0f), R.f, -sway), 0.6f, 1.1f, MT_WHITE);
    }
    unshrunk(e);
    /* arms and what they hold */
    V3 wr = vnorm(dirof(&T, v3(p.wr[0], p.wr[1], p.wr[2]))), wl = vnorm(dirof(&T, v3(p.wl[0], p.wl[1], p.wl[2])));
    V3 hr = at(&T, p.hr[0], 11.8f + p.hr[1], p.hr[2]), hl = at(&T, p.hl[0], 11.8f + p.hl[1], p.hl[2]);
    int cap = job == J_VANGUARD ? MT_STEEL : job == J_RED ? MT_D : MT_A, up_m = man && (job == J_DUELIST || job == J_STRIDER) ? MT_SKIN : cap, lo_m = job == J_VANGUARD ? MT_STEEL : job == J_DUELIST ? MT_A : job == J_STRIDER ? MT_LEATHER : MT_A, gl = job == J_VANGUARD ? MT_LEATHER : job == J_DUELIST ? MT_D : job == J_RED ? MT_A : MT_SKIN;
    float fat = (job == J_VANGUARD ? 1.12f : robe ? 1.12f : 1) * (man ? 1.36f : 0.95f), wide = man ? 8.1f : 5.3f;
    V3 sr = at(&T, wide, 11.4f, 0), sl = at(&T, -wide, 11.4f, 0);
    e->part = 11; arm(e, sr, &hr, vadd(vadd(vmul(T.u, -1), vmul(T.r, 0.35f)), vmul(T.f, -0.8f)), up_m, lo_m, gl, fat, man, cap);
    e->part = 12; arm(e, sl, &hl, vadd(vadd(vmul(T.u, -1), vmul(T.r, -0.35f)), vmul(T.f, -0.8f)), up_m, lo_m, gl, fat, man, cap);
    if (robe) { e->part = 13; V3 d = vnorm(vsub(hr, sr)); limb(e, vmad(hr, d, -3.6f), vmad(hr, d, -1.6f), 2.2f, 3.0f, MT_A); d = vnorm(vsub(hl, sl)); limb(e, vmad(hl, d, -3.6f), vmad(hl, d, -1.6f), 2.2f, 3.0f, MT_A); }
    if (job == J_DUELIST) { e->part = 13; ball(e, vlerp(sr, hr, 0.8f), 2.15f, MT_GOLD); ball(e, vlerp(sl, hl, 0.8f), 2.15f, MT_GOLD); }
    if (job == J_RED) {                                 /* the spell kept ready */
        e->part = 13;
        if (an == AN_CAST || an == AN_LOOSE) { e->part = 19; ball(e, vmad(vmad(hl, T.u, 2.6f), T.f, 1.2f), 1.7f + 0.4f * sinf(t * 16), MT_GLOW2); ball(e, vmad(vmad(hl, T.u, 2.6f), T.f, 1.2f), 1.0f, MT_GLOW); }
    }
    if (job == J_RED) for (int s = -1; s <= 1; s += 2) {           /* red caps on the shoulders, edged with gold */
        e->part = (u8)(14 + (s > 0));
        Frame q = turned(moved(T, s * (man ? 8.7f : 5.8f), man ? 12.3f : 11.9f, 0), 0, s * 0.35f, 0);
        egg(e, &q, man ? 3.6f : 2.7f, man ? 2.4f : 2.0f, man ? 3.7f : 2.9f, MT_A, NULL, NULL); q = moved(q, s * 0.5f, man ? -1.6f : -1.3f, 0); egg(e, &q, man ? 3.7f : 2.8f, 0.8f, man ? 3.8f : 3.0f, MT_GOLD, NULL, NULL);
    }
    if (job == J_VANGUARD) for (int s = -1; s <= 1; s += 2) {      /* shoulder plates */
        e->part = (u8)(14 + (s > 0));
        Frame q = turned(moved(T, s * (man ? 9.0f : 6.1f), 12.2f, 0), 0, s * 0.35f, 0);
        egg(e, &q, 3.7f, 2.9f, 3.9f, MT_STEEL, NULL, NULL); q = moved(q, s * 0.6f, -1.7f, 0); egg(e, &q, 3.7f, 1.2f, 3.9f, MT_GOLD, NULL, NULL);
    }
    if (!coat && put_away(e, job, an)) for (int s = -1; s <= (job == J_DUELIST); s += 2) worn(e, job, &R, at(&H, s * (man ? 5.6f : 4.6f), 2.4f, 0.6f), s, 0, 0);
    held(e, NULL, job, man, &p, an, t, facing, coat, &T, hr, hl, wr, wl, sr, sl, foot);
    finish(e);
}
#endif
