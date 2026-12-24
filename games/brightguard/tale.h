/* The story's scenes as a player sees them: the camera moves in on whoever
 * speaks, a close-up of them stands beside their words, and nothing else is
 * on the screen. story.h has the words, sim.h decides what comes next. */
#ifndef VW_TALE_H
#define VW_TALE_H
#include "life.h"
#include "toon.h"
#include "faces.h"
#include "dolls.h"

static struct {
    int on, beat, line, again, pick, sel, said;         /* again: only watched once more; said: letters shown */
    float t, line_t, dark, hold, out;                   /* hold: until the world is told again that we are busy; out: the way back, 0 to 1 */
    int speaking;                                       /* the letters are still coming */
    int left, right;                                    /* who stands there: a speaker + 1 */
} tale;
static float tale_calm, tale_goal_t;                    /* how long nothing has threatened, and since the goal is new */
static int tale_sent = -1;
static double tale_sent_at;

/* ---------- close-ups ---------- */
/* Everyone who talks is drawn once when the talk begins; what moves in a face,
 * the eyes and the mouth, is kept beside it as small pictures laid over it. */
#define BUSTS 8
static float toonscale = 1;                             /* finer than the screen shows it, so finer on a large one */
enum { FX0 = 138, FY0 = 120, FW = 136, FH = 134 };      /* the part of the sheet with the face on it */
static struct { int who, w, h, left; float scale; Toon toon; Look k; SDL_Texture *t, *face[4]; } busts[BUSTS];     /* faces: eyes shut, mouth a little open, wide open, and shut with it */
static void bust_free(int i) {
    if (busts[i].t) SDL_DestroyTexture(busts[i].t);
    for (int j = 0; j < 4; j++) if (busts[i].face[j]) SDL_DestroyTexture(busts[i].face[j]);
    memset(&busts[i], 0, sizeof busts[i]);
}
static void busts_drop(void) { for (int i = 0; i < BUSTS; i++) bust_free(i); }
static SDL_Texture *bust_tex(const u32 *px, int pitch, int w, int h) {
    SDL_Texture *t = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!t) return NULL;
    SDL_UpdateTexture(t, NULL, px, pitch * 4); SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
    return t;
}
enum { SP_DRAFT = SP_CREDITOR + 1 };                    /* someone still being made up */
static Look draft_look;
static Look look_of(int who) { return who == SP_DRAFT ? draft_look : who < NNPCS ? (Look){NPCS[who].skin, NPCS[who].hair, NPCS[who].style, NPCS[who].look_job} : (Look){me.skin, me.hair, me.style, me.job}; }
static int mood_of(int who) {                           /* what kind of face they have by nature */
    static const u8 M[NNPCS] = {[N_CAPTAIN] = TM_GRIM, [N_SMITH] = TM_GRIM, [N_PEDLAR] = TM_WARM, [N_INN] = TM_WARM, [N_TAM] = TM_WARM, [N_STABLE] = TM_WARM, [N_MAUD] = TM_WARM, [N_JOSS] = TM_WARM};
    return who < NNPCS ? M[who] : TM_PLAIN;
}
static void bust_make(int who) {
    int i = 0;
    Look k = look_of(who);
    while (i < BUSTS && busts[i].who) { if (busts[i].who == who + 1) { if (!memcmp(&busts[i].k, &k, sizeof k)) return; bust_free(i); break; } i++; }
    if (i == BUSTS) bust_free(i = 0);
    Toon t = toon_of(k, who < NNPCS ? who : who == SP_YOU || who == SP_DRAFT ? SP_YOU : who == SP_WARDEN ? TW_WARDEN : who == SP_CREDITOR ? TW_CREDITOR : TW_EDRIC);
    t.mood = mood_of(who);
    busts[i].who = who + 1; busts[i].k = k;
    if ((busts[i].t = face_of(who == SP_YOU || who == SP_DRAFT || (is_folk(who) && !has_face(who)) ? -1 : who, &k, &busts[i].w, &busts[i].h))) return;     /* a painting; left stays 0: nothing in it moves */
    int ow, oh;
    if (!SDL_GetRendererOutputSize(eg.ren, &ow, &oh)) toonscale = clampf(oh / 480.0f, 1, 1.9f);
    busts[i].scale = toonscale; busts[i].toon = t; busts[i].left = 4;
    const u32 *px = toon_draw(&t, toonscale, NULL, &busts[i].w, &busts[i].h);
    if (px) busts[i].t = bust_tex(px, busts[i].w, busts[i].w, busts[i].h);
}
static SDL_Rect face_part(float k) { return (SDL_Rect){(int)(FX0 * k), (int)(FY0 * k), (int)(FW * k), (int)(FH * k)}; }
/* the faces that move, one a frame, so nobody waits for them */
static void busts_tick(void) {
    for (int i = 0; i < BUSTS; i++) if (busts[i].t && busts[i].left > 0) {
        int j = busts[i].left--, w, h;
        Toon *t = &busts[i].toon;
        SDL_Rect r = face_part(busts[i].scale);
        t->shut = j == 1 || j == 4; t->open = j == 2 || j == 4 ? 1 : j == 3 ? 2 : 0;
        const u32 *px = toon_draw(t, busts[i].scale, &r, &w, &h);
        if (px) busts[i].face[j - 1] = bust_tex(px + r.y * w + r.x, w, r.w, r.h);
        return;
    }
}
/* x: the middle; tall: the height on the screen; left: they look to the left; talks: the lips move */
static void bust_draw(int who, float x, int bottom, float tall, int left, int lit, int talks, float t) {
    for (int i = 0; i < BUSTS; i++) if (busts[i].who == who && busts[i].t) {
        float k = tall / busts[i].h, w = busts[i].w * k, breath = 1.2f * sinf(t * 1.9f + who), lean = lit ? 1 : 0.96f;
        int blink = fmodf(t + who * 1.7f, 4.3f) < 0.13f, a = 0;
        u8 c = lit ? 255 : 128;
        if (talks) { static const u8 M[8] = {1, 2, 0, 1, 2, 1, 0, 2}; a = M[(int)(t * 9) & 7]; }
        w *= lean; k *= lean;
        SDL_FRect d = {x - w / 2, bottom - tall * lean + 3 + breath, w, tall * lean};
        SDL_Rect was, cut = {0, 0, eg.w, bottom};       /* nothing below the edge they stand behind */
        SDL_bool had = SDL_RenderIsClipEnabled(eg.ren);
        SDL_RenderGetClipRect(eg.ren, &was); SDL_RenderSetClipRect(eg.ren, &cut);
        SDL_Texture *f = blink ? busts[i].face[a ? 3 : 0] : a ? busts[i].face[a] : NULL;
        for (int j = 0; j < 2; j++) {
            SDL_Texture *p = j ? f : busts[i].t;
            if (!p) continue;
            SDL_FRect q = d;
            if (j) { SDL_Rect r = face_part(busts[i].scale); q = (SDL_FRect){left ? d.x + w - (r.x + r.w) * k : d.x + r.x * k, d.y + r.y * k, r.w * k, r.h * k}; }
            SDL_SetTextureColorMod(p, c, c, lit ? 255 : 150); SDL_SetTextureAlphaMod(p, 255);
            SDL_RenderCopyExF(eg.ren, p, NULL, &q, 0, NULL, left ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
        }
        SDL_RenderSetClipRect(eg.ren, had ? &was : NULL);
    }
}

/* ---------- the course of a scene ---------- */
static const Line *tale_line(void) { return &STORY[tale.beat].scene[tale.line]; }
static int tale_skips(const Line *l) { int p = tale.pick ? tale.pick : me.story_pick; return (l->fx & LF_A && p != 1) || (l->fx & LF_B && p != 2); }
static void tale_bell(void) {
    static const float f[6] = {98, 196, 233, 294, 392, 523}, v[6] = {0.26f, 0.20f, 0.15f, 0.10f, 0.08f, 0.05f};
    for (int i = 0; i < 6; i++) eg_tone(f[i], 3.4f - i * 0.45f, EW_SINE, v[i], 0);
}
static void tale_enter(void) {                          /* a new line */
    const Line *l = tale_line();
    tale.line_t = 0; tale.said = 0; tale.sel = 0;
    if (l->who == SP_YOU) tale.right = l->who + 1; else if (l->who != SP_TELL) tale.left = l->who + 1;
    if (l->fx & LF_BELL) tale_bell();
}
static void tale_start(int beat, int again) {
    if (tale.on || beat < 0 || beat >= NBEATS) return;
    memset(&tale, 0, sizeof tale);
    tale.on = 1; tale.beat = beat; tale.again = again;
}
static void tale_stop(void) { if (tale.on) { tale.on = 0; busts_drop(); if (!behind) scene_off(); } }
static void tale_end(void) {
    if (tale.out > 0) return;
    tale.out = 0.001f;
    if (!tale.again) { ask(C_STORY, tale.beat, tale.pick); tale_sent = tale.beat; tale_sent_at = now_s; }
}
static void tale_next(void) {
    do tale.line++; while (tale_line()->s && tale_skips(tale_line()));
    if (tale_line()->s) tale_enter(); else { tale.line--; tale_end(); }
}
/* START: past everything but a question */
static void tale_skip(void) {
    while (tale_line()->s && !(tale_line()->fx & LF_ASK && !tale.pick)) tale.line++;
    if (tale_line()->s) tale_enter(); else { tale.line = 0; tale_end(); }
}
/* has the next scene's time come? talking starts its own */
static int tale_ready(void) {
    if (me.story >= NBEATS || (tale_sent == me.story && now_s - tale_sent_at < 5)) return 0;
    const Beat *b = &STORY[me.story];
    float x, y;
    beat_spot(b, &x, &y);
    if (b->zone != my_zone || b->how == BT_TALK) return 0;
    if (mine()->fly) return 0;
    return b->how == BT_NOW || (b->how == BT_PLACE ? hypotf(my_x - x, my_y - y) < 34 : me.story_n >= b->need);
}
static void tale_watch(float dt, int busy) {            /* busy: a menu is open, or we lie on the ground */
    int chased = busy || my_ent < 0 || V[my_ent].flags & EF_ENGAGED;
    for (int i = FIRSTMOB; i < MAXENT && !chased; i++) chased = V[i].type == E_MOB && V[i].zone == my_zone && !(V[i].flags & EF_DEAD) && V[i].target < FIRSTMOB && hypotf(V[i].x - my_x, V[i].y - my_y) < 160;
    tale_calm = chased ? 0 : tale_calm + dt;
    static int was = -1;
    if (was != me.story) { was = me.story; tale_goal_t = 0; }
    tale_goal_t += dt;
    if (!tale.on && tale_ready() && tale_calm > (STORY[me.story].how == BT_KILL ? 3.2f : 0.7f)) tale_start(me.story, 0);
}
static int tale_talk(int npc) { if (me.story < NBEATS && STORY[me.story].how == BT_TALK && STORY[me.story].what == npc && !(tale_sent == me.story && now_s - tale_sent_at < 5)) { tale_start(me.story, 0); return 1; } return 0; }

static int tale_box(void) { return upright ? eg.h - 284 : 316; }       /* where the words begin */
/* the picture behind it: over our shoulder at whoever speaks, or slowly round us */
static void tale_cam(float dt) {
#if SDL_VERSION_ATLEAST(2, 0, 18)
    static int seen = -1;
    float fx = my_x, fy = my_y, yaw = bc.yaw + 0.05f * dt, dist = 150;
    int who = tale.left - 1, cut = !bc.on || tale.t < 0.45f;
    if (who < 0 && STORY[tale.beat].how == BT_TALK) who = STORY[tale.beat].what;
    if (tale.again) who = -1;
    if (who >= 0 && who < NNPCS && NPCS[who].zone == my_zone) {
        float nx = NPCS[who].x * TILE + 8, ny = NPCS[who].y * TILE + 12;
        if (hypotf(nx - my_x, ny - my_y) < 190) {
            yaw = ahead_yaw(nx - my_x, ny - my_y) + 1.15f + 0.12f * sinf(tale.t * 0.18f); fx = (nx * 1.2f + my_x * 0.8f) / 2; fy = (ny * 1.2f + my_y * 0.8f) / 2; dist = 118 + hypotf(nx - my_x, ny - my_y) * 0.4f;
        }
    }
    if (cut || seen != who) { if (cut) { bc.on = follow = 1; bc.yaw = yaw; bc.x = fx; bc.y = fy; bc.dist = dist + 24; } seen = who; }
    bc.yaw += wrap_pi(yaw - bc.yaw) * fminf(1, dt * 1.6f); bc.x += (fx - bc.x) * fminf(1, dt * 2); bc.y += (fy - bc.y) * fminf(1, dt * 2); bc.dist += (dist - bc.dist) * fminf(1, dt * 0.8f);
    bc.pitch = 0.27f; bc.sx = 0; cam_sy = 128; bc.sy = upright ? tale_box() * 0.36f : 128;
    if (tale_line()->fx & LF_BELL && tale.line_t < 1.4f) { bc.sy += 2.5f * (1.4f - tale.line_t) * sinf(tale.line_t * 60); bc.sx = 1.5f * (1.4f - tale.line_t) * sinf(tale.line_t * 47); }
    cam_set();
#else
    (void)dt;
#endif
}
static int tale_mood(void) { static const u8 m[] = {[MO_PLAIN] = MU_TOWN, [MO_STILL] = MU_NIGHT, [MO_DEEP] = MU_TOLL, [MO_BRIGHT] = MU_TITLE}; return m[STORY[tale.beat].mood]; }

/* ---------- words ---------- */
/* several lines of text, of which only the first so many letters are written yet; returns how many there are */
static int tale_text(TTF_Font *f, const char *s, int x, int y, int w, Col c, int show) {
    char ln[200];
    int n = 0, at = 0, lh = TTF_FontLineSkip(f);
    ln[0] = 0;
    for (;;) {
        int k = 0;
        while (s[k] && s[k] != ' ') k++;
        char t[260];
        snprintf(t, sizeof t, "%s%s%.*s", ln, n ? " " : "", k, s);
        if (!k || (n && eg_text_w(f, t) > w)) {
            if (show > at) { ln[clampi(show - at, 0, n)] = 0; eg_text(f, ln, x + 1, y + 1, RGB(10, 6, 16), 0); eg_text(f, ln, x, y, c, 0); }
            at += n; y += lh; snprintf(ln, sizeof ln, "%.*s", k, s);
        } else snprintf(ln, sizeof ln, "%.199s", t);
        if (!k) return at;
        n = (int)strlen(ln);
        s += k; while (*s == ' ') s++;
    }
}
static const char *tale_name(int who) { return who < NNPCS ? NPCS[who].name : who == SP_YOU ? me.name : who == SP_EDRIC ? "Edric" : who == SP_WARDEN ? "The Toll Warden" : who == SP_CREDITOR ? "The Creditor" : ""; }
static void tale_draw(float dt, int ok, int skip, int tx, int ty) {      /* ok, skip: pressed; tx, ty: a tap, or -1 */
    const Line *l = tale_line();
    tale.t += dt;
    if (tale.t > 0.3f && tale.t - dt <= 0.3f) {          /* it is black now: paint everyone who speaks */
        for (const Line *k = STORY[tale.beat].scene; k->s; k++) if (k->who != SP_TELL) bust_make(k->who);
        tale_enter();
    }
    if (!tale.again && (tale.hold -= dt) < 0) { tale.hold = 2; ask(C_STORY, 255, 0); }
    busts_tick();
    float want = l->fx & LF_DARK ? 0.62f : 0.12f;
    tale.dark += (want - tale.dark) * fminf(1, dt * 2.2f);
    eg_rect(0, 0, eg.w, eg.h, RGBA(8, 6, 22, (u8)(255 * tale.dark)));
    if (l->fx & LF_LIGHT) eg_rect(0, 0, eg.w, eg.h, RGBA(255, 240, 200, (u8)(120 * fmaxf(0, 1 - tale.line_t / 1.6f))));
    int box = tale_box(), open = tale.t > 0.4f;
    if (open) {
        float in = glide(fminf(1, (tale.t - 0.4f) * 2.5f));
        if (upright) for (int k = 0; k < 2; k++) {       /* both fill the picture: whoever speaks stands in front */
            int you = l->who == SP_YOU, right = k == you;
            float T = fminf(500, box - 50);
            if (!right && tale.left) bust_draw(tale.left, eg.w * (tale.right ? 0.33f : 0.42f) - 60 * (1 - in), box, T, 0, l->who + 1 == tale.left, l->who + 1 == tale.left && tale.speaking, now_s);
            if (right && tale.right) bust_draw(tale.right, eg.w * 0.68f + 60 * (1 - in), box, T, 1, you, you && tale.speaking && !(l->fx & LF_ASK), now_s + 1);
        } else {
        if (tale.left) bust_draw(tale.left, eg.w * 0.22f - 60 * (1 - in), box, 292, 0, l->who + 1 == tale.left, l->who + 1 == tale.left && tale.speaking, now_s);
        if (tale.right) bust_draw(tale.right, eg.w * 0.78f + 60 * (1 - in), box, 292, 1, l->who == SP_YOU, l->who == SP_YOU && tale.speaking && !(l->fx & LF_ASK), now_s + 1);
        }
    }
    eg_rect(0, 0, eg.w, 34, RGB(10, 8, 16)); eg_rect(0, box, eg.w, eg.h - box, RGB(18, 14, 28)); eg_rect(0, box, eg.w, 2, RGB(150, 118, 78));
    eg_text(eg.f_small, STORY[tale.beat].title, 16, 7, RGB(190, 160, 120), 0);
    if (touch_on) { eg_text(eg.f_small, "Skip", eg.w - 16, 7, RGB(190, 160, 120), 2); if (tx > eg.w - 90 && ty < 52) { skip = 1; tx = -1; } }
    if (open && tale.out <= 0) {
        char s[400];
        int n = 0;
        for (const char *p = l->s; *p && n < 380; p++) if (*p == '@') n += snprintf(s + n, sizeof s - (size_t)n, "%s", me.name); else s[n++] = *p;
        s[n] = 0;
        tale.line_t += dt;
        int M = upright ? 20 : 30;
        if (l->fx & LF_ASK) {
            char *b = strchr(s, '|');
            if (b) *b++ = 0; else b = s;
            const char *o[2] = {s, b};
            if (eg_pressed(EB_LEFT) || eg_pressed(EB_UP)) tale.sel = 0;
            if (eg_pressed(EB_RIGHT) || eg_pressed(EB_DOWN)) tale.sel = 1;
            int go = ok && tx < 0;
            for (int i = 0; i < 2; i++) {
                int w = eg.w / 2 - 60, x = 40 + i * (w + 40), y = box + 36;
                if (upright) { w = eg.w - 40; x = 20; y = box + 36 + i * 76; }
                if (tx >= x && tx < x + w && ty >= y && ty < y + 48) { tale.sel = i; go = 1; }
                eg_rect(x, y, w, 48, tale.sel == i ? RGB(156, 92, 56) : RGB(52, 42, 60)); eg_text(eg.f_med, o[i], x + w / 2, y + 11, tale.sel == i ? RGB(255, 246, 226) : RGB(200, 190, 184), 1);
            }
            if (go && tale.line_t > 0.4f) { tale.pick = tale.sel + 1; tale_next(); }
        } else {
            int y = box + 12;
            if (l->who != SP_TELL) { eg_text(eg.f_med, tale_name(l->who), M, y - 2, RGB(255, 200, 104), 0); y += 28; }
            tale.said = (int)(tale.line_t * 52);
            TTF_Font *f = eg.f_med;
            { int n1 = 0, w = 0; for (const char *p = s; *p; ) { char o[80]; int k = 0; while (p[k] && p[k] != ' ' && k < 60) k++; snprintf(o, sizeof o, "%.*s ", k, p); int a = eg_text_w(f, o); if (w + a > eg.w - 2 * M) { n1++; w = 0; } w += a; p += k; while (*p == ' ') p++; } if (y + (n1 + 1) * TTF_FontLineSkip(f) > eg.h - 4) f = eg.f_small; }
            int all = tale_text(f, s, M, y, eg.w - 2 * M, l->who == SP_TELL ? RGB(206, 200, 220) : RGB(244, 238, 226), tale.said / 2 * 2);
            int done = tale.said >= all;
            tale.speaking = !done;
            if (done && (int)(now_s * 2) & 1) eg_rect(eg.w - 30, eg.h - 24, 10, 10, RGB(255, 200, 104));
            if (ok || tx >= 0) { if (done) tale_next(); else tale.line_t = 9; }
            if (skip && tale.out <= 0) tale_skip();
        }
    }
    /* from the world into black, and out of it, both ways */
    float a = tale.t < 0.3f ? tale.t / 0.3f : tale.t < 0.45f ? 1 : fmaxf(0, 1 - (tale.t - 0.45f) / 0.4f);
    if (tale.out > 0) { tale.out += dt / 0.35f; a = fmaxf(a, fminf(1, tale.out)); }
    if (a > 0) eg_rect(0, 0, eg.w, eg.h, RGBA(6, 4, 12, (u8)(255 * a)));
    if (tale.out >= 1) { tale_stop(); tale_calm = 0; }
}
/* the zone to leave by for the next scene, and the place in this one to go to */
/* where the story goes on, for whoever is in this land: the place itself, the door of the house it is in, or the way to the
 * next land. room: the room its place is in, or -1 */
static int goal_in(int zone, float *x, float *y, int *room) {
    if (me.story < 1 || me.story >= NBEATS) return 0;
    const Beat *b = &STORY[me.story];
    int goal = b->zone, from[NZONES], q[NZONES], n = 0;
    beat_spot(b, x, y); *room = -1;
    if (goal == Z_ROOMS) { *room = room_at((int)*x / TILE, (int)*y / TILE); if (*room < 0) return 0; const Room *r = &ROOMS[*room]; goal = r->zone; *x = r->hx * TILE + 8; *y = r->hy * TILE + 12; }
    if (goal == zone) return 1;
    memset(from, -1, sizeof from); from[q[n++] = goal] = goal;      /* the shortest way there: outward from the goal until we are reached */
    for (int h = 0; h < n && from[zone] < 0; h++) for (int k = 0; k < NZONES; k++) if (from[k] < 0) for (int i = 0; i < ZN[k].nex; i++) if (ZN[k].ex[i].to == q[h]) { from[k] = q[h]; q[n++] = k; break; }
    for (int i = 0; i < ZN[zone].nex; i++) if (ZN[zone].ex[i].to == from[zone]) { const Exit *e = &ZN[zone].ex[i]; *x = (e->x + e->w * 0.5f) * TILE; *y = (e->y + e->h * 0.5f) * TILE; return 1; }
    return 0;
}
static int goal_here(float *x, float *y) {
    int in = my_room(), room;
    if (!goal_in(in >= 0 ? ROOMS[in].zone : my_zone, x, y, &room)) return 0;
    if (in < 0) return 1;
    if (room == in) beat_spot(&STORY[me.story], x, y); else room_exit(in, x, y);
    return 1;
}
static void gem(int x, int y, int r, Col c) { for (int k = -r; k <= r; k++) eg_rect(x - (r - abs(k)), y + k, 2 * (r - abs(k)) + 1, 1, c); }
static void goal_mark(int x, int y) { gem(x, y, 8, RGB(40, 24, 30)); gem(x, y, 6, RGB(255, 214, 110)); gem(x - 1, y - 1, 3, RGB(255, 250, 220)); }
#endif
