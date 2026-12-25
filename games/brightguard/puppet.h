/* Everyone's pictures, painted while the game runs. Each is one moment of
 * one move of one figure seen from one side ("cel"). Other threads paint
 * them, those on screen first and those likely next after that; the ones not
 * seen for longest make room. */
#ifndef VW_PUPPET_H
#define VW_PUPPET_H
#include "eg.h"
#include "beast.h"
#include "stand.h"

enum { CE_NONE, CE_WAIT, CE_PAINT, CE_WET, CE_READY };
typedef struct { u32 key, want; int state, next, w, h, ax, ay; float go, lift, px1; u32 *px; SDL_Texture *t; } Cel;       /* px1: how much of the world one of its pixels is */
#define NCELS 1600
#define CELBYTES (56 << 20)
static Cel cels[NCELS];
static int cel_head[2048];                              /* cel + 1 */
static size_t cel_bytes;
static SDL_mutex *cel_mx;
static SDL_cond *cel_cv;
static SDL_Thread *cel_th[4];
static int cel_nth, cel_stop;
static Easel *cel_easel;                                /* the main thread's own */
static u32 cel_tick = 1000;

/* who (17 bits), move (4), picture (5), side (3) */
#define WHO_STEED(coat) (64u | (u32)(coat))
#define WHO_STAND(npc) (1024u | (u32)(npc))             /* one of the story's people, see stand.h */
#define WHO_HOME (7u << 13)                              /* at home, with nothing in their hands */
static int who_rides(u32 who) { return (who >> 13 & 7) == 7 ? 0 : (int)(who >> 13 & 7); }      /* the coat of its vesperwing, from 1 */
#define WHO_ARMED (1u << 16)                              /* with the blade out, though they run */
#define WHO_MOB(kind) (kind)
static u32 who_look(int skin, int hair, int style, int job) { return 1u << 12 | (u32)(skin % 5) << 9 | (u32)(hair % 6) << 6 | (u32)(style & 7) << 3 | (u32)job; }
static u32 cel_key(u32 who, int an, int f, int side) { return who << 12 | (u32)an << 8 | (u32)f << 3 | (u32)(side & 7); }
static int is_steed(u32 who) { return who >= 64 && who < 1024; }
static int is_stand(u32 who) { return who >= 1024 && who < 1u << 12; }
static const Move *who_move(u32 who, int an) { if (is_stand(who)) return &COMMON[AN_IDLE]; if (who_rides(who) || is_steed(who)) return &RIDE[ride_go(an)]; if (who >> 12) return an == AN_WALK && (who >> 3 & 7) >= 3 ? &STRIDE : move_of(who & 7, an); return BMOVES[an].len > 0 ? &BMOVES[an] : &BMOVES[an == AN_HIT2 || (an >= AN_ART2 && an <= AN_ART3) ? AN_HIT1 : AN_IDLE]; }
static int who_an(u32 who, int an) { if (is_stand(who)) return AN_IDLE; if (who_rides(who) || is_steed(who)) return an == AN_WALK || an == AN_FLY ? an : AN_IDLE; return who >> 12 || BMOVES[an].len > 0 ? an : an == AN_HIT2 || an == AN_ART2 || an == AN_ART3 ? AN_HIT1 : AN_IDLE; }

/* paints a cel; the caller owns it meanwhile */
static void cel_paint(Easel *e, u32 key, Cel *o) {
    u32 who = key >> 12;
    int an = key >> 8 & 15, f = key >> 3 & 31, side = key & 7;
    const Move *m = who_move(who, an);
    float t = m->loop ? m->len * f / m->frames : m->len * f / (m->frames - 1);
    o->go = o->lift = 0;
    if (who >> 12) {
        Look k = {(u8)(who >> 9 & 7), (u8)(who >> 6 & 7), (u8)(who >> 3 & 7), (u8)(who & 7)};
        Pose p;
        e->bare = (who >> 13 & 7) == 7; e->armed = who >> 16 & 1;
        hero(e, &k, an, t, (float)side, who_rides(who));
        if (!who_rides(who)) {
        hero_pose(k.job, is_man(&k), an, t, &p);
        o->go = (p.go + p.pel[2]) * FIGSCALE; o->lift = p.pel[1] > 2 ? p.pel[1] : 0;
        }
    } else if (is_stand(who)) stand_still(e, STANDS[who & 1023], t, (float)side);
    else if (is_steed(who)) steed(e, (int)(who & 63), ride_go(an), t, (float)side);
    else {
        static const float reach[NMOBS] = {[M_HOPPER] = 9, [M_BEETLE] = 11, [M_BOAR] = 12, [M_WISP] = 11, [M_THORNBACK] = 13, [M_BAT] = 12, [M_BONES] = 8, [M_WARDEN] = 9, [M_RAM] = 13, [M_KITE] = 13, [M_STONE] = 9, [M_KING] = 10, [M_CRAB] = 8, [M_BELL] = 10, [M_FOX] = 14, [M_LAMPLESS] = 9, [M_CREDITOR] = 10, [M_DIGGER] = 8, [M_BAT2] = 12, [M_FOREMAN] = 9, [M_MASTER] = 9, [M_ECHO] = 8, [M_CORAL] = 9, [M_LANTERN] = 8};
        Act8 a = act_of(an, t);
        beast(e, (int)who, an, t, (float)side);
        o->go = fmaxf(0, fmaxf(a.blow, a.sp)) * reach[who];
    }
    int x0 = e->sw, y0 = e->sh, x1 = -1, y1 = -1;
    for (int y = 0; y < e->sh; y++) for (int x = 0; x < e->sw; x++) if (e->out[y * e->sw + x] >> 24) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    if (x1 < 0) { x0 = y0 = x1 = y1 = 0; }
    o->px1 = e->fine ? 1.0f / (FS * SS) : 1.0f / FS;
    o->w = x1 - x0 + 1; o->h = y1 - y0 + 1; o->ax = e->ax - x0; o->ay = e->ay - y0;
    o->px = malloc(sizeof(u32) * (size_t)(o->w * o->h));
    if (o->px) for (int y = 0; y < o->h; y++) memcpy(o->px + y * o->w, e->out + (y + y0) * e->sw + x0, sizeof(u32) * (size_t)o->w);
}
static int cel_next(void) {                             /* the most wanted one */
    int b = -1;
    for (int i = 0; i < NCELS; i++) if (cels[i].state == CE_WAIT && (b < 0 || cels[i].want > cels[b].want)) b = i;
    return b;
}
static int cel_worker(void *u) {
    (void)u;
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    Easel *e = easel_new();
    if (!e) return 0;
    SDL_LockMutex(cel_mx);
    while (!cel_stop) {
        int i = cel_next();
        if (i < 0) { SDL_CondWait(cel_cv, cel_mx); continue; }
        Cel c = cels[i];
        cels[i].state = CE_PAINT;
        SDL_UnlockMutex(cel_mx);
        cel_paint(e, c.key, &c);
        SDL_LockMutex(cel_mx);
        c.want = cels[i].want; c.next = cels[i].next; c.state = CE_WET;
        cels[i] = c;
    }
    SDL_UnlockMutex(cel_mx);
    return 0;
}
static void cel_unlink(int i) {
    int *p = &cel_head[(cels[i].key * 2654435761u) >> 21];
    while (*p && *p != i + 1) p = &cels[*p - 1].next;
    if (*p) *p = cels[i].next;
    if (cels[i].t) { SDL_DestroyTexture(cels[i].t); cel_bytes -= (size_t)(cels[i].w * cels[i].h) * 4; }
    free(cels[i].px);
    memset(&cels[i], 0, sizeof cels[i]);
}
static int cel_oldest(void) { int b = -1; for (int i = 0; i < NCELS; i++) if (cels[i].state != CE_NONE && cels[i].state != CE_PAINT && cels[i].want + 30 < cel_tick && (b < 0 || cels[i].want < cels[b].want)) b = i; return b; }
static void cel_hang(Cel *c) {                          /* from pixels to a texture */
    c->state = CE_READY;
    if (!c->px) return;
    c->t = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, c->w, c->h);
    if (c->t) { SDL_UpdateTexture(c->t, NULL, c->px, c->w * 4); SDL_SetTextureBlendMode(c->t, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(c->t, c->px1 * FS < 1 ? SDL_ScaleModeLinear : SDL_ScaleModeNearest); cel_bytes += (size_t)(c->w * c->h) * 4; }
    free(c->px); c->px = NULL;
}
/* asks for a cel. now: it is on screen; else it may be soon. NULL while it isn't painted */
static Cel *cel_get(u32 key, int now) {
    int *h = &cel_head[(key * 2654435761u) >> 21], i = *h - 1;
    while (i >= 0 && cels[i].key != key) i = cels[i].next - 1;
    if (i < 0) {
        static int from;
        int n = 0;
        while (n < NCELS && cels[from].state != CE_NONE) { from = (from + 1) % NCELS; n++; }
        if (n == NCELS) { int o = cel_oldest(); if (o < 0) return NULL; cel_unlink(o); from = o; h = &cel_head[(key * 2654435761u) >> 21]; }
        i = from;
        cels[i] = (Cel){.key = key, .state = CE_WAIT, .next = *h};
        *h = i + 1;
        SDL_CondSignal(cel_cv);
    }
    Cel *c = &cels[i];
    u32 w = cel_tick - (now ? 0 : 1);
    if (w > c->want) c->want = w;
    if (now && c->state == CE_WAIT && (!cel_nth || eg.script)) { cel_paint(cel_easel, key, c); c->state = CE_WET; }
    if (now && c->state == CE_WET) cel_hang(c);
    return c->state == CE_READY && c->t ? c : NULL;
}
static void cels_start(void) {
    cel_mx = SDL_CreateMutex(); cel_cv = SDL_CreateCond(); cel_easel = easel_new();
    int n = eg.script ? 0 : clampi(SDL_GetCPUCount() - 1, 1, 3);
    for (int i = 0; i < n; i++) if ((cel_th[cel_nth] = SDL_CreateThread(cel_worker, "painter", NULL)) != NULL) cel_nth++;
}
static void cels_stop(void) {
    SDL_LockMutex(cel_mx); cel_stop = 1; SDL_CondBroadcast(cel_cv); SDL_UnlockMutex(cel_mx);
    for (int i = 0; i < cel_nth; i++) SDL_WaitThread(cel_th[i], NULL);
    cel_nth = 0;
}
/* once a frame: hang what has dried, a few at a time, and make room */
static void cels_tick(void) {
    SDL_LockMutex(cel_mx);
    cel_tick++;
    int n = 0;
    for (int i = 0; i < NCELS && n < 6; i++) if (cels[i].state == CE_WET) { cel_hang(&cels[i]); n++; }
    while (cel_bytes > CELBYTES) { int o = cel_oldest(); if (o < 0) break; cel_unlink(o); }
    SDL_UnlockMutex(cel_mx);
}
static int move_frame(const Move *m, float t) { return m->loop ? (int)(fmodf(t, m->len) / m->len * m->frames) % m->frames : clampi((int)(t / m->len * (m->frames - 1) + 0.5f), 0, m->frames - 1); }
static void cels_warm(u32 who, int an, int side) { const Move *m = who_move(who, an); an = who_an(who, an); SDL_LockMutex(cel_mx); for (int f = 0; f < m->frames; f++) cel_get(cel_key(who, an, f, side), 0); SDL_UnlockMutex(cel_mx); }
/* the cel to show, or the closest one there is */
static Cel *cel_show(u32 who, int an, float t, int side, u32 *last) {
    an = who_an(who, an);
    const Move *m = who_move(who, an);
    int f = move_frame(m, t);
    SDL_LockMutex(cel_mx);
    Cel *c = cel_get(cel_key(who, an, f, side), 1);
    if (c && last) *last = c->key;
    for (int k = 1; !c && k < m->frames; k++) { int g = f - k; if (g < 0) { if (!m->loop) break; g += m->frames; } int i = cel_head[(cel_key(who, an, g, side) * 2654435761u) >> 21] - 1; while (i >= 0 && cels[i].key != cel_key(who, an, g, side)) i = cels[i].next - 1; if (i >= 0 && cels[i].state == CE_READY && cels[i].t) c = &cels[i]; }
    if (!c && last && *last && (*last >> 12 | WHO_ARMED) == (who | WHO_ARMED)) c = cel_get(*last, 1);
    if (!c) c = cel_get(cel_key(who, AN_IDLE, 0, side), 1);
    SDL_UnlockMutex(cel_mx);
    return c;
}
/* one figure anywhere on the screen, its feet at x, y */
static void figure_at(u32 who, int an, float t, int side, float x, float y, float scale) {
    Cel *c = cel_show(who, an, t, side, NULL);
    if (!c) return;
    scale *= c->px1 * FS;
    SDL_FRect d = {x - c->ax * scale, y - c->ay * scale, c->w * scale, c->h * scale};
    SDL_RenderCopyF(eg.ren, smooth(c->t), NULL, &d);
}
#endif
