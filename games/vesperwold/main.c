/* Vesperwold: a small online role-playing game for Ember OS, computers and
 * Android tablets. One world is shared by up to six players on the same
 * network and hosted by one of their devices; there is no server to rent.
 *
 *   data.h   jobs, actions, items, monsters, quests
 *   world.h  the three maps      sim.h     the shared world (host side)
 *   net.h    messages, sockets   client.h  the link, saves
 *   art.h    all pictures        music.h   the tunes
 *   main.c   screens and controls
 *
 *   ember-vesperwold             play
 *   ember-vesperwold --serve     only host a world, with no window
 */
#define EG_IMPL
#include "eg.h"
#include "client.h"
#include "art.h"
#include "music.h"
#ifdef VW_FONT
#include "font.h"                       /* the font inside the program, for builds that travel alone */
#endif

/* ---------- colours, windows ---------- */
#define INK RGB(244, 238, 226)
#define SOFT RGB(186, 178, 176)
#define FAINT RGB(126, 118, 128)
#define GOLD RGB(255, 200, 104)
#define WINBG RGBA(28, 22, 38, 232)
#define HPC RGB(226, 92, 84)
#define MPC RGB(92, 156, 232)
#define FOC RGB(255, 190, 84)
static const Col LOGC[6] = {RGB(206, 200, 200), RGB(255, 255, 255), RGB(255, 214, 120), RGB(255, 140, 120), RGB(188, 206, 226), RGB(130, 240, 226)};
static void window(int x, int y, int w, int h, const char *title) {
    eg_rect(x, y, w, h, WINBG);
    Col g = RGB(150, 118, 78), d = RGB(74, 58, 70);
    eg_rect(x, y, w, 2, g); eg_rect(x, y + h - 2, w, 2, d); eg_rect(x, y, 2, h, g); eg_rect(x + w - 2, y, 2, h, d);
    if (title) { eg_rect(x + 2, y + 2, w - 4, 26, RGBA(92, 64, 66, 210)); eg_text(eg.f_small, title, x + 12, y + 4, GOLD, 0); }
}
static void bar(int x, int y, int w, int h, float k, Col c) { eg_rect(x, y, w, h, RGBA(12, 8, 18, 200)); eg_rect(x + 1, y + 1, (int)((w - 2) * clampf(k, 0, 1)), h - 2, c); }
static void shade_text(TTF_Font *f, const char *s, int x, int y, Col c, int al) { eg_text(f, s, x + 1, y + 2, RGB(16, 10, 22), al); eg_text(f, s, x, y, c, al); }
/* text over several lines; returns the height */
static int wrap(TTF_Font *f, const char *s, int x, int y, int w, Col c, int draw) {
    char ln[200];
    int n = 0, h = 0, lh = TTF_FontLineSkip(f);
    while (*s) {
        int k = 0;
        while (s[k] && s[k] != ' ' && k < 60) k++;
        char t[200];
        ln[n] = 0;
        snprintf(t, sizeof t, "%s%s%.*s", ln, n ? " " : "", k, s);
        if (n && eg_text_w(f, t) > w) { if (draw) eg_text(f, ln, x, y + h, c, 0); h += lh; snprintf(ln, sizeof ln, "%.*s", k, s); } else snprintf(ln, sizeof ln, "%s", t);
        n = (int)strlen(ln);
        s += k; while (*s == ' ') s++;
    }
    if (n) { if (draw) eg_text(f, ln, x, y + h, c, 0); h += lh; }
    return h;
}

/* what the buttons are called: on the pad in use, or on a keyboard */
static int keys_on;
static const char *hint_text(const char *s) {
    static const char *const k[][2] = {{"A", "Enter"}, {"B", "Esc"}, {"X", "C"}, {"Y", "V"}, {"L/R", "Q/W"}, {"L", "Q"}, {"R", "W"}, {"START", "P"}, {"SELECT", "Tab"}};
    static char o[500];
    size_t n = 0;
    if (!keys_on) return eg_hint(s);
    while (*s && n + 80 < sizeof o) {
        size_t w = strcspn(s, " .,"), i = 0;
        for (; w && i < LEN(k); i++) if (strlen(k[i][0]) == w && !strncmp(s, k[i][0], w) && (s[w] != 0 || i > 1)) break;
        if (w && i < LEN(k)) n += (size_t)snprintf(o + n, sizeof o - n, "%s", k[i][1]);
        else { if (w > 60) w = 60; memcpy(o + n, s, w); n += w; }
        s += w;
        if (*s) o[n++] = *s++;
    }
    o[n] = 0;
    return o;
}

/* ---------- touch and mouse ---------- */
static int touch_on, tap_x = -1, tap_y, taps;          /* a tap waiting to be used, in screen units */
static struct { int on, kind; SDL_FingerID id; float x0, y0; } fing[8];
static int typing;                                      /* the keyboard writes text just now */
static char typed[128];
static int type_max = 120;
static void type_add(const char *s) { size_t n = strlen(typed); while (*s && (int)n < type_max) { if ((u8)*s >= 32 && (u8)*s < 127) typed[n++] = *s; s++; } typed[n] = 0; }
static int type_done;
typedef struct { int b, x, y, r; const char *s; } Pad;
static int pads(Pad *p) {
    int w = eg.w, h = eg.h;
    Pad a[] = {{EB_A, w - 52, h - 112, 36, "A"}, {EB_B, w - 118, h - 62, 32, "B"}, {EB_X, w - 122, h - 146, 28, "X"}, {EB_Y, w - 46, h - 190, 26, "Rest"}, {EB_R, w - 36, 208, 26, "Aim"}, {EB_START, w - 40, 92, 26, "Menu"}, {EB_SELECT, w - 40, 150, 26, "Chat"}};
    memcpy(p, a, sizeof a);
    return LEN(a);
}
static int stick_on;
static int menu_open(void);
static int on_input(const SDL_Event *e) {
    if (e->type == SDL_FINGERDOWN || e->type == SDL_FINGERMOTION || e->type == SDL_FINGERUP) {
        float x = e->tfinger.x * eg.w, y = e->tfinger.y * eg.h;
        int i = 0;
        if (e->type == SDL_FINGERDOWN) {
            touch_on = 1;
            while (i < 8 && fing[i].on) i++;
            if (i == 8) return 1;
            fing[i].on = 1; fing[i].id = e->tfinger.fingerId; fing[i].x0 = x; fing[i].y0 = y; fing[i].kind = 0;
            Pad p[10];
            int n = pads(p);
            if (!menu_open()) {
                for (int k = 0; k < n; k++) if (hypotf(x - p[k].x, y - p[k].y) < p[k].r + 8) { eg_touch_down |= 1u << p[k].b; fing[i].kind = 100 + p[k].b; return 1; }
                if (x < eg.w * 0.4f && y > eg.h * 0.4f) { fing[i].kind = 1; return 1; }
            }
            tap_x = (int)x; tap_y = (int)y; taps++;
            return 1;
        }
        while (i < 8 && !(fing[i].on && fing[i].id == e->tfinger.fingerId)) i++;
        if (i == 8) return 1;
        if (e->type == SDL_FINGERUP) {
            if (fing[i].kind >= 100) eg_touch_down &= ~(1u << (fing[i].kind - 100));
            if (fing[i].kind == 1) { eg_touch_x = eg_touch_y = 0; stick_on = 0; }
            fing[i].on = 0;
        } else if (fing[i].kind == 1) {
            float dx = (x - fing[i].x0) / 46, dy = (y - fing[i].y0) / 46, l = hypotf(dx, dy);
            if (l > 1) { dx /= l; dy /= l; }
            eg_touch_x = l < 0.25f ? 0 : dx; eg_touch_y = l < 0.25f ? 0 : dy; stick_on = 1;
        }
        return 1;
    }
    if (e->type == SDL_MOUSEBUTTONDOWN && e->button.which != SDL_TOUCH_MOUSEID && e->button.button == SDL_BUTTON_LEFT) { tap_x = e->button.x; tap_y = e->button.y; taps++; return 1; }
    if (e->type == SDL_MOUSEMOTION) { static int shown; if (!shown && !touch_on) { shown = 1; SDL_ShowCursor(SDL_ENABLE); } return 1; }
    if (e->type == SDL_CONTROLLERBUTTONDOWN) touch_on = keys_on = 0;
    if (e->type == SDL_KEYDOWN && e->key.keysym.sym != SDLK_AC_BACK) { touch_on = 0; keys_on = 1; }
    if (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_F11) { SDL_SetWindowFullscreen(eg.win, SDL_GetWindowFlags(eg.win) & SDL_WINDOW_FULLSCREEN_DESKTOP ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP); return 1; }
    if (typing) {
        if (e->type == SDL_TEXTINPUT) { type_add(e->text.text); return 1; }
        if (e->type == SDL_KEYDOWN) {
            SDL_Keycode k = e->key.keysym.sym;
            if (k == SDLK_BACKSPACE) { size_t n = strlen(typed); if (n) typed[n - 1] = 0; return 1; }
            if (k == SDLK_RETURN || k == SDLK_KP_ENTER) { type_done = 1; return 1; }
            if (k >= 32 && k < 127) return 1;
        }
    }
    if (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_AC_BACK) { eg_touch_down |= 1u << EB_B; return 1; }
    if (e->type == SDL_KEYUP && e->key.keysym.sym == SDLK_AC_BACK) { eg_touch_down &= ~(1u << EB_B); return 1; }
    return 0;
}
static int tapped(int x, int y, int w, int h) { if (tap_x < 0 || tap_x < x || tap_y < y || tap_x >= x + w || tap_y >= y + h) return 0; tap_x = -1; return 1; }

/* ---------- sounds ---------- */
static void snd_move(void) { eg_tone(620, 0.03f, EW_SQUARE, 0.06f, 0); }
static void snd_ok(void) { eg_tone(660, 0.05f, EW_TRI, 0.16f, 300); eg_tone_at(0.05f, 990, 0.08f, EW_TRI, 0.14f, 0); }
static void snd_back(void) { eg_tone(440, 0.07f, EW_TRI, 0.14f, -500); }
static void snd_no(void) { eg_tone(170, 0.12f, EW_SQUARE, 0.1f, 0); }

/* ---------- lists: every menu is one ---------- */
typedef struct { char s[72], r[28]; int off, icon; const char *help; } Row;
static Row rows[80];
static int nrows, sel, top;
static void rows_clear(void) { nrows = 0; }
static Row *row(const char *help, const char *f, ...) __attribute__((format(printf, 2, 3)));
static Row *row(const char *help, const char *f, ...) {
    Row *r = &rows[nrows < LEN(rows) - 1 ? nrows++ : nrows];
    memset(r, 0, sizeof *r);
    va_list a; va_start(a, f); vsnprintf(r->s, sizeof r->s, f, a); va_end(a);
    r->help = help;
    return r;
}
/* draws the rows and lets the player choose: the row chosen, -1 none yet, -2 back */
static int choose(int x, int y, int w, int h, const char *title) {
    int lh = 28, foot = 0;
    for (int i = 0; i < nrows; i++) if (rows[i].help) { int k = wrap(eg.f_small, rows[i].help, 0, 0, w - 28, INK, 0); if (k > foot) foot = k; }
    if (foot) foot += 12;
    int vis = (h - 38 - foot) / lh, got = -1;
    if (sel >= nrows) sel = nrows - 1;
    if (sel < 0) sel = 0;
    if (nrows) {
        if (eg_pressed(EB_DOWN)) { sel = (sel + 1) % nrows; snd_move(); }
        if (eg_pressed(EB_UP)) { sel = (sel + nrows - 1) % nrows; snd_move(); }
        if (nrows > vis) { if (eg_pressed(EB_R)) { sel = clampi(sel + vis, 0, nrows - 1); snd_move(); } if (eg_pressed(EB_L)) { sel = clampi(sel - vis, 0, nrows - 1); snd_move(); } }
    }
    if (sel < top) top = sel;
    if (sel >= top + vis) top = sel - vis + 1;
    if (top > nrows - vis) top = nrows - vis > 0 ? nrows - vis : 0;
    window(x, y, w, h, title);
    for (int i = top; i < nrows && i < top + vis; i++) {
        int ry = y + 34 + (i - top) * lh;
        if (tapped(x + 2, ry - 2, w - 4, lh)) { sel = i; got = i; }
        if (i == sel) { eg_rect(x + 6, ry - 2, w - 12, lh - 2, RGBA(214, 138, 74, 90)); eg_rect(x + 6, ry - 2, 3, lh - 2, GOLD); }
        int tx = x + 18;
        if (rows[i].icon) { SDL_Rect d = {tx - 4, ry - 1, 24, 24}; SDL_RenderCopy(eg.ren, icon_tex[rows[i].icon], NULL, &d); tx += 26; }
        eg_text(eg.f_small, rows[i].s, tx, ry + 1, rows[i].off ? FAINT : i == sel ? RGB(255, 255, 255) : INK, 0);
        if (rows[i].r[0]) eg_text(eg.f_small, rows[i].r, x + w - 16, ry + 1, rows[i].off ? FAINT : GOLD, 2);
    }
    if (top > 0) eg_text(eg.f_tiny, "\xe2\x96\xb2", x + w / 2, y + 26, GOLD, 1);
    if (top + vis < nrows) eg_text(eg.f_tiny, "\xe2\x96\xbc", x + w / 2, y + 32 + vis * lh, GOLD, 1);
    if (foot && nrows && rows[sel].help) { eg_rect(x + 10, y + h - foot - 2, w - 20, 1, RGB(110, 84, 74)); wrap(eg.f_small, rows[sel].help, x + 14, y + h - foot + 4, w - 28, SOFT, 1); }
    if (touch_on) { eg_rect(x + w - 34, y + 2, 32, 26, RGBA(150, 70, 60, 220)); eg_text(eg.f_small, "X", x + w - 18, y + 4, INK, 1); }
    if (touch_on && tapped(x + w - 44, y - 6, 50, 42)) got = -2;
    if (eg_ok() && nrows) got = sel;
    if (eg_back()) got = -2;
    if (tap_x >= 0) { if (!touch_on || (tap_x >= x && tap_x < x + w && tap_y >= y && tap_y < y + h)) tap_x = -1; else { tap_x = -1; got = -2; } }
    if (got >= 0 && rows[got].off) { snd_no(); got = -1; } else if (got >= 0) snd_ok(); else if (got == -2) snd_back();
    return got;
}

/* ---------- pictures in the world ---------- */
static SDL_Texture *world_tex, *big_tex;
static int VWw, big_k, cam_x, cam_y;
typedef struct { float x, y, vx, vy, t, life; u8 r, g, b, size; } Spark;
static Spark sparks[260];
static int spark_at;
static void spark(float x, float y, float vx, float vy, float life, u32 c, int size) { sparks[spark_at++ % LEN(sparks)] = (Spark){x, y, vx, vy, 0, life, (u8)cr(c), (u8)cg(c), (u8)cb(c), (u8)size}; }
static void burst(float x, float y, int n, float sp, float life, u32 c, u32 c2, int size) { for (int i = 0; i < n; i++) { float a = eg_rand() * 6.283f, v = sp * (0.3f + eg_rand()); spark(x, y, cosf(a) * v, sinf(a) * v * 0.8f - 12, life * (0.6f + eg_rand() * 0.6f), i & 1 ? c : c2, size); } }
typedef struct { float x, y, t; char s[20]; Col c; int big; } Pop;
static Pop pops[32];
static int pop_at;
static void pop(int e, const char *s, Col c, int big) { View *v = &V[e]; pops[pop_at++ % LEN(pops)] = (Pop){v->x + (eg_rand() - 0.5f) * 14, v->y - 34, 0, "", c, big}; snprintf(pops[(pop_at - 1) % LEN(pops)].s, sizeof pops[0].s, "%s", s); }
typedef struct { float x, y, tx, ty, t; int act; } Shot;
static Shot shots[12];
static int shot_at;
static float banner_t, shake;
static char banner[64], banner2[64];
static float fight_t;
static int boss_t;
static u32 elem_col(int e) { return e == EL_FIRE ? PX(255, 130, 50) : e == EL_FROST ? PX(140, 220, 255) : e == EL_STORM ? PX(250, 240, 120) : PX(190, 255, 200); }
static void on_warp(void) { banner_t = 2.6f; snprintf(banner, sizeof banner, "%s", ZONE_NAMES[my_zone]); banner2[0] = 0; for (int i = 0; i < MAXENT; i++) if (V[i].type == E_MOB) V[i].type = 0; memset(sparks, 0, sizeof sparks); }
static void on_event(int ev, int src, int dst, int v, int w) {
    (void)w;
    View *d = &V[dst], *s = &V[src];
    char t[20];
    snprintf(t, sizeof t, "%d", v);
    int mine = src == my_ent || dst == my_ent, party = d->type == E_PLAYER || d->type == E_COMP;
    float vol = mine ? 1 : 0.45f;
    if (!d->type) return;
    switch (ev) {
    case EV_HIT: case EV_CRIT: case EV_LINK: case EV_BURST:
        if (ev == EV_LINK && v < 4 && v > 0) { snprintf(banner, sizeof banner, "%s!", LINKS[v]); snprintf(banner2, sizeof banner2, "%s spells burst", ELEMS[v]); banner_t = 1.8f; burst(d->x, d->y - 14, 34, 90, 0.7f, elem_col(v), PX(255, 255, 255), 2); for (int k = 0; k < 4; k++) eg_tone_at(k * 0.05f, 520 + 180.0f * k, 0.25f, EW_TRI, 0.16f, 0); shake = 0.2f; break; }
        if (ev == EV_BURST && v < 4) { burst(d->x, d->y - 14, 44, 120, 0.8f, elem_col(v), PX(255, 255, 255), 2); eg_tone(180, 0.5f, EW_NOISE, 0.2f, 0); eg_tone(90, 0.5f, EW_SINE, 0.4f, -40); shake = 0.3f; break; }
        pop(dst, t, party ? RGB(255, 120, 104) : ev == EV_HIT ? RGB(255, 255, 255) : ev == EV_CRIT ? RGB(255, 220, 110) : RGB(130, 245, 230), ev != EV_HIT);
        d->flash = 0.14f;
        burst(d->x, d->y - 12, 4, 50, 0.25f, PX(255, 240, 200), PX(255, 200, 120), 1);
        eg_tone(party ? 150 : 230, 0.07f, EW_NOISE, 0.16f * vol, 0); eg_tone(party ? 130 : 200, 0.08f, EW_SQUARE, 0.1f * vol, -600);
        if (dst == my_ent) { eg_rumble(0.4f, 0.3f, 70); if (ev == EV_CRIT) shake = 0.2f; }
        if (dst == my_ent || src == my_ent) fight_t = 5;
        if (src < MAXENT && ((s->type == E_MOB && s->kind == M_WARDEN) || (d->type == E_MOB && d->kind == M_WARDEN) || (d->type == E_MOB && d->kind == M_THORNBACK))) boss_t = 5;
        break;
    case EV_MISS: pop(dst, "miss", RGB(190, 190, 200), 0); eg_tone(500, 0.06f, EW_NOISE, 0.04f * vol, 0); break;
    case EV_HEAL: if (v > 0) pop(dst, t, RGB(140, 240, 150), 0); for (int i = 0; i < 10; i++) spark(d->x + (eg_rand() - 0.5f) * 16, d->y - eg_rand() * 20, 0, -26 - eg_rand() * 20, 0.8f, PX(170, 255, 180), 1); eg_tone(700, 0.18f, EW_SINE, 0.16f * vol, 500); break;
    case EV_LEVEL: if (dst == my_ent) { snprintf(banner, sizeof banner, "Level %d", v); snprintf(banner2, sizeof banner2, "%s", JOBS[clampi(d->kind, 0, NJOBS - 1)].name); banner_t = 2.6f; } burst(d->x, d->y - 16, 50, 100, 1.1f, PX(255, 220, 120), PX(255, 255, 255), 2); for (int k = 0; k < 5; k++) { static const float n[5] = {523, 659, 784, 1047, 1319}; eg_tone_at(k * 0.09f, n[k], 0.3f, EW_TRI, 0.2f, 0); } break;
    case EV_DIE: burst(d->x, d->y - 10, 22, 60, 0.6f, PX(220, 200, 240), PX(120, 90, 150), 2); eg_tone(party ? 300 : 180, 0.4f, EW_SAW, 0.12f, -300); if (dst == my_ent) { eg_rumble(1, 1, 400); music(MU_NONE); } break;
    case EV_READY: if (dst == my_ent) { eg_tone(880, 0.07f, EW_SINE, 0.16f, 0); eg_tone_at(0.08f, 1320, 0.12f, EW_SINE, 0.16f, 0); } break;
    case EV_FX: {
        if (v >= NACTS) break;
        const Act *A = &ACTS[v];
        if (A->kind != K_ABIL && dst != src && hypotf(d->x - s->x, d->y - s->y) > 40) shots[shot_at++ % LEN(shots)] = (Shot){s->x, s->y - 16, d->x, d->y - 14, 0, v};
        u32 c = A->elem ? elem_col(A->elem) : PX(255, 235, 190);
        if (A->kind == K_ART) { for (int i = 0; i < 16; i++) { float a = -2.4f + i * 0.2f; spark(d->x + cosf(a) * 14, d->y - 14 + sinf(a) * 14, cosf(a) * 30, sinf(a) * 30, 0.3f, PX(255, 255, 255), 2); } eg_tone(420, 0.16f, EW_SAW, 0.12f, 1500); }
        else if (A->kind == K_SPELL) { burst(d->x, d->y - 14, 26, 70, 0.6f, c, PX(255, 255, 255), 2); if (A->elem == EL_FIRE) eg_tone(120, 0.4f, EW_NOISE, 0.2f, 0); else if (A->elem == EL_FROST) { eg_tone(1500, 0.25f, EW_TRI, 0.1f, -1500); eg_tone(2100, 0.2f, EW_SINE, 0.1f, -1000); } else if (A->elem == EL_STORM) { eg_tone(90, 0.3f, EW_SAW, 0.25f, 300); eg_tone(60, 0.3f, EW_NOISE, 0.2f, 0); } }
        else { burst(d->x, d->y - 14, 14, 40, 0.5f, PX(255, 190, 90), PX(255, 240, 200), 1); eg_tone(330, 0.2f, EW_SQUARE, 0.1f, 200); }
        break; }
    case EV_XP: break;
    }
}
static void glow(float x, float y, float r, u32 c, int a) {
    SDL_Rect d = {(int)(x - r) - cam_x, (int)(y - r) - cam_y, (int)(r * 2), (int)(r * 2)};
    if (d.x > VWw || d.y > 240 || d.x + d.w < 0 || d.y + d.h < 0) return;
    SDL_SetTextureColorMod(glow_tex, (u8)cr(c), (u8)cg(c), (u8)cb(c)); SDL_SetTextureAlphaMod(glow_tex, (u8)a);
    SDL_RenderCopy(eg.ren, glow_tex, NULL, &d);
}
static int target = -1, ally = -1;
typedef struct { float y; int kind, i; } Drawn;           /* kind 0 prop, 1 living, 2 townsperson */
static int drawn_cmp(const void *a, const void *b) { float d = ((const Drawn *)a)->y - ((const Drawn *)b)->y; return d < 0 ? -1 : d > 0; }
static void draw_person(int skin, int hair, int style, int job, float x, float y, int dir, int f, int dead, int flash, int alpha) {
    SDL_Texture *t = person_sheet(skin, hair, style, job);
    if (!t) return;
    int r = dir == 0 ? 0 : dir == 1 ? 1 : 2;
    SDL_Rect s = {f * PW, r * PH, PW, PH}, d = {(int)x - PW / 2 - cam_x, (int)y - PH + 3 - cam_y, PW, PH};
    SDL_SetTextureAlphaMod(t, (u8)alpha);
    if (dead) d.y += 10;
    if (flash) SDL_SetTextureColorMod(t, 255, 120, 110);
    SDL_RenderCopyEx(eg.ren, t, &s, &d, dead ? 90 : 0, NULL, dir == 2 ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    SDL_SetTextureColorMod(t, 255, 255, 255); SDL_SetTextureAlphaMod(t, 255);
}
static void shadow(float x, float y, int w) { SDL_Rect d = {(int)x - w / 2 - cam_x, (int)y - w / 5 - cam_y + 1, w, w * 2 / 5}; SDL_RenderCopy(eg.ren, shadow_tex, NULL, &d); }
/* the colour of the light: day, dusk, night, or under the ground */
static u32 light_now(float *night) {
    if (my_zone == Z_TOLL) { *night = 0.8f; return PX(122, 114, 156); }
    float t = daytime;                                   /* 0 midnight, 0.5 noon */
    static const struct { float t; u32 c; float n; } K[] = {{0, PX(86, 94, 160), 1}, {0.2f, PX(90, 98, 164), 1}, {0.27f, PX(236, 190, 178), 0.35f}, {0.34f, PX(255, 250, 240), 0}, {0.66f, PX(255, 252, 244), 0}, {0.74f, PX(255, 196, 150), 0.35f}, {0.82f, PX(120, 106, 170), 0.9f}, {1.01f, PX(86, 94, 160), 1}};
    int i = 0;
    while (i < LEN(K) - 2 && t >= K[i + 1].t) i++;
    float k = (t - K[i].t) / (K[i + 1].t - K[i].t);
    *night = K[i].n + (K[i + 1].n - K[i].n) * k;
    return mix(K[i].c, K[i + 1].c, k);
}
static void draw_world(float t) {
    const Zone *z = &ZN[my_zone];
    SDL_Texture *g = ground(my_zone);
    cam_x = clampi((int)roundf(my_x) - VWw / 2, 0, z->w * TILE - VWw); cam_y = clampi((int)roundf(my_y) - 126, 0, z->h * TILE - 240);
    if (shake > 0) { cam_x += eg_randi(5) - 2; cam_y += eg_randi(3) - 1; shake -= eg.dt; }
    SDL_SetRenderTarget(eg.ren, world_tex);
    eg_clear(RGB(16, 12, 24));
    SDL_Rect s = {cam_x, cam_y, VWw, 240}, d = {0, 0, VWw, 240};
    if (g) SDL_RenderCopy(eg.ren, g, &s, &d);
    /* light on the water */
    for (int y = cam_y / TILE; y <= (cam_y + 240) / TILE; y++) for (int x = cam_x / TILE; x <= (cam_x + VWw) / TILE; x++) if (tile_at(z, x, y) == T_WATER && x < z->w && y < z->h) {
        u32 h = whash((u32)x, (u32)y, 3);
        float a = sinf(t * 1.6f + (h & 63) * 0.1f + x * 0.6f);
        if (h % 3 == 0 && a > 0.1f) { int w = 3 + (int)(a * 5); eg_rect(x * TILE + (int)(h >> 8 & 7) - cam_x, y * TILE + (int)(h >> 12 & 11) - cam_y, w, 1, my_zone == Z_TOLL ? RGBA(110, 170, 190, 110) : RGBA(214, 240, 248, 150)); }
    }
    float night;
    u32 lc = light_now(&night);
    static Drawn dr[MAXPROPS + MAXENT + NNPCS];
    int n = 0;
    for (int i = 0; i < z->npr; i++) { const Prop *p = &z->pr[i]; int w = prop_w[p->kind], h = prop_h[p->kind]; if (p->x + w / 2 < cam_x || p->x - w / 2 > cam_x + VWw || p->y + 4 < cam_y || p->y - h > cam_y + 240) continue; dr[n++] = (Drawn){p->kind == PR_FLOWER ? p->y - 6.0f : p->y, 0, i}; }
    for (int i = 0; i < MAXENT; i++) if (V[i].type && V[i].zone == my_zone) { if (i == my_ent) { V[i].x = my_x; V[i].y = my_y; } dr[n++] = (Drawn){V[i].y - (V[i].flags & EF_DEAD ? 8 : 0), 1, i}; }
    for (int i = 0; i < NNPCS; i++) if (NPCS[i].zone == my_zone) dr[n++] = (Drawn){NPCS[i].y * TILE + 12.0f, 2, i};
    qsort(dr, (size_t)n, sizeof *dr, drawn_cmp);
    if (target >= 0 && V[target].type) {                 /* a ring under the target */
        View *e = &V[target];
        int r = e->type == E_MOB ? MOBS[e->kind].radius + 6 : 12;
        Col c = e->type == E_MOB ? (V[my_ent >= 0 ? my_ent : 0].flags & EF_ENGAGED ? RGB(255, 96, 70) : RGB(255, 214, 110)) : RGB(130, 230, 160);
        for (int k = 0; k < 24; k++) { float a = k * 0.2618f + t; if (k % 6 < 4) eg_rect((int)(e->x + cosf(a) * r) - cam_x, (int)(e->y + sinf(a) * r * 0.42f) - cam_y, 2, 1, c); }
    }
    for (int k = 0; k < n; k++) {
        if (dr[k].kind == 0) {
            const Prop *p = &z->pr[dr[k].i];
            SDL_Texture *tx = prop_tex[p->kind][p->var & 3];
            int w = prop_w[p->kind], h = prop_h[p->kind], sway = 0;
            if (p->kind == PR_REED) sway = sinf(t * 1.4f + p->x * 0.1f) > 0.5f;
            if (p->kind == PR_TREE || p->kind == PR_PINE || p->kind == PR_WILLOW || p->kind == PR_BUSH || p->kind == PR_STONE) shadow(p->x, p->y, p->kind == PR_BUSH || p->kind == PR_STONE ? 26 : 36);
            SDL_Rect q = {p->x - w / 2 + sway - cam_x, p->y - h + 3 - cam_y, w, h};
            /* trees fade when they stand in front of us */
            int fade = (p->kind == PR_TREE || p->kind == PR_PINE || p->kind == PR_WILLOW || p->kind == PR_HOUSE || p->kind == PR_INN || p->kind == PR_SHOP || p->kind == PR_BEACON) && p->y > my_y && my_y > p->y - h + 12 && fabsf(p->x - my_x) < w / 2 - 2;
            SDL_SetTextureAlphaMod(tx, fade ? 130 : 255);
            SDL_RenderCopy(eg.ren, tx, NULL, &q);
        } else if (dr[k].kind == 2) {
            const Npc *p = &NPCS[dr[k].i];
            float x = p->x * TILE + 8, y = p->y * TILE + 12;
            int dir = 0;
            if (hypotf(my_x - x, my_y - y) < 60) dir = fabsf(my_x - x) > fabsf(my_y - y) ? (my_x < x ? 2 : 3) : my_y < y ? 1 : 0;
            shadow(x, y, 18);
            draw_person(p->skin, p->hair, p->style, p->look_job, x, y, dir, F_STAND, 0, 0, 255);
        } else {
            View *e = &V[dr[k].i];
            int mine = dr[k].i == my_ent, mv = mine ? my_moving : (e->flags & EF_MOVE) != 0, dir = mine && mv ? my_dir : e->dir;
            if (mine && !mv && !(e->flags & EF_ENGAGED)) dir = my_dir;
            if (e->type == E_MOB) {
                const Mob *m = &MOBS[e->kind];
                int f = e->flags & EF_SWING ? 3 : mv || e->kind == M_WISP || e->kind == M_BAT ? 1 + ((int)(t * 6 + dr[k].i) & 1) : (e->flags & EF_CAST) ? ((int)(t * 12) & 1 ? 3 : 0) : 0, big = e->kind == M_WARDEN ? 1 : 0;
                float bob = e->kind == M_WISP || e->kind == M_BAT ? sinf(t * 3 + dr[k].i) * 2 - 2 : 0;
                int px = 0;
                if (e->target < MAXENT && e->target != 255 && V[e->target].type) px = V[e->target].x < e->x; else px = dir == 2 || (dir != 3 && (dr[k].i & 1));
                SDL_Rect sr = {f * MW, 0, MW, MH}, q = {(int)e->x - MW / 2 - big * 8 - cam_x, (int)(e->y + bob) - 61 - big * 16 - cam_y, MW + big * 16, MH + big * 16};
                SDL_Texture *tx = mob_tex[e->kind];
                shadow(e->x, e->y, m->radius * 2 + 8);
                if (e->flash > 0) SDL_SetTextureColorMod(tx, 255, 130, 120);
                else if (e->buffs & 1 << B_SLOW) SDL_SetTextureColorMod(tx, 170, 200, 255);
                SDL_SetTextureAlphaMod(tx, e->flags & EF_DEAD ? 110 : 255);
                SDL_RenderCopyEx(eg.ren, tx, &sr, &q, 0, NULL, px ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
                SDL_SetTextureColorMod(tx, 255, 255, 255); SDL_SetTextureAlphaMod(tx, 255);
                if (e->flags & EF_CAST && e->kind == M_WARDEN) for (int a = 0; a < 40; a++) { float an = a * 0.157f; eg_rect((int)(e->x + cosf(an) * 92) - cam_x, (int)(e->y + sinf(an) * 92) - cam_y, 2, 2, (int)(t * 10) & 1 ? RGB(255, 110, 70) : RGB(255, 200, 110)); }
            } else {
                int f = e->flags & EF_DEAD ? F_STAND : e->flags & EF_REST ? F_KNEEL : e->flags & EF_CAST ? F_CAST : e->flags & EF_SWING ? F_SWING : mv ? 1 + ((int)(t * 7) & 1) : F_STAND;
                if (e->flags & EF_CAST && eg_rand() < 0.4f) { int a = mine && cast_act < NACTS ? cast_act : A_MEND; spark(e->x + (eg_rand() - 0.5f) * 22, e->y - 2, 0, -40, 0.5f, elem_col(ACTS[a].elem), 1); }
                if (e->buffs & (1 << B_BRACE | 1 << B_WARD | 1 << B_HASTE) && eg_rand() < 0.08f) spark(e->x + (eg_rand() - 0.5f) * 18, e->y - eg_rand() * 24, 0, -14, 0.6f, e->buffs & 1 << B_WARD ? PX(170, 230, 255) : PX(255, 210, 120), 1);
                shadow(e->x, e->y, 18);
                draw_person(e->skin, e->hair, e->style, e->kind, e->x, e->y, dir, f, (e->flags & EF_DEAD) != 0, e->flash > 0, 255);
            }
        }
    }
    /* night falls over it all, then the lights */
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_MOD);
    SDL_SetRenderDrawColor(eg.ren, (u8)cr(lc), (u8)cg(lc), (u8)cb(lc), 255);
    SDL_RenderFillRect(eg.ren, &d);
    int la = (int)(night * 150);
    if (la > 4) {
        for (int i = 0; i < z->npr; i++) {
            const Prop *p = &z->pr[i];
            float fl = 1 + 0.05f * sinf(t * 9 + i);
            if (p->kind == PR_LAMP) glow(p->x, p->y - 32, 46 * fl, PX(255, 190, 100), la);
            else if (p->kind == PR_HOUSE || p->kind == PR_SHOP || p->kind == PR_INN) { int o = prop_w[p->kind] / 2 - 18; glow(p->x - o, p->y - 14, 26, PX(255, 180, 90), la * 3 / 4); glow(p->x + o, p->y - 14, 26, PX(255, 180, 90), la * 3 / 4); }
            else if (p->kind == PR_WAYSTONE) glow(p->x, p->y - 18, 34 * fl, PX(90, 220, 220), la);
        }
        if (my_zone == Z_TOLL) glow(my_x, my_y - 12, 70, PX(190, 150, 110), 80);
        for (int i = 0; i < MAXENT; i++) if (V[i].type == E_MOB && V[i].kind == M_WISP && !(V[i].flags & EF_DEAD)) glow(V[i].x, V[i].y - 24, 38, PX(90, 180, 255), la);
    }
    for (int i = 0; i < z->npr; i++) {
        const Prop *p = &z->pr[i];
        if (p->kind == PR_BEACON) {
            int lv = beacon_level(realm.sparks);
            float fl = 1 + 0.06f * sinf(t * 7);
            glow(p->x, p->y - 92, (50 + lv * 9) * fl, PX(255, 170, 80), 120 + (int)(night * 100));
            for (int k = 0; k < 3 + lv; k++) { float a = t * 3 + k * 1.7f; int h = 3 + (int)(4 * (0.5f + 0.5f * sinf(a * 2.1f))); eg_rect(p->x - 6 + (int)(6 + 5 * sinf(a)) - cam_x, p->y - 88 - h - cam_y, 3, h, k & 1 ? RGB(255, 236, 160) : RGB(255, 150, 60)); }
        } else if (p->kind == PR_TORCH) {
            if (abs(p->x - (int)my_x) > 280 || abs(p->y - (int)my_y) > 200) continue;
            for (int k = 0; k < 3; k++) { int h = 3 + (int)(3 * (0.5f + 0.5f * sinf(t * 11 + k * 2 + i))); eg_rect(p->x - 3 + k * 2 - cam_x, p->y - 19 - h - cam_y, 2, h, k == 1 ? RGB(255, 236, 160) : RGB(255, 150, 60)); }
            glow(p->x, p->y - 22, 56 + 3 * sinf(t * 9 + i), PX(255, 160, 80), 130);
        }
    }
    for (int i = 0; i < LEN(shots); i++) if (shots[i].act || shots[i].tx) {
        Shot *h = &shots[i];
        h->t += eg.dt * 3.2f;
        if (h->t >= 1) { memset(h, 0, sizeof *h); continue; }
        float x = h->x + (h->tx - h->x) * h->t, y = h->y + (h->ty - h->y) * h->t - sinf(h->t * 3.14f) * 10;
        u32 c = ACTS[h->act].elem ? elem_col(ACTS[h->act].elem) : PX(250, 240, 220);
        spark(x, y, 0, 0, 0.25f, c, 2);
        glow(x, y, 14, c, 200);
    }
    for (int i = 0; i < LEN(sparks); i++) if (sparks[i].life > 0) {
        Spark *p = &sparks[i];
        p->t += eg.dt;
        if (p->t >= p->life) { p->life = 0; continue; }
        p->x += p->vx * eg.dt; p->y += p->vy * eg.dt; p->vy += 40 * eg.dt;
        eg_rect((int)p->x - cam_x, (int)p->y - cam_y, p->size, p->size, RGBA(p->r, p->g, p->b, (u8)(255 * (1 - p->t / p->life))));
    }
    if (big_tex) { SDL_SetRenderTarget(eg.ren, big_tex); SDL_RenderCopy(eg.ren, world_tex, NULL, NULL); }
    eg_to_screen();
    SDL_RenderCopy(eg.ren, big_tex ? big_tex : world_tex, NULL, NULL);
}
/* names, numbers and marks over heads, drawn sharp on the screen itself */
static void draw_over(float t) {
    for (int i = 0; i < MAXENT; i++) if (V[i].type && V[i].zone == my_zone) {
        View *e = &V[i];
        int x = ((int)e->x - cam_x) * 2, h = e->type == E_MOB ? (e->kind == M_WARDEN ? 76 : e->kind == M_THORNBACK ? 44 : e->kind == M_BONES ? 44 : 34) : e->flags & EF_DEAD ? 20 : 40, y = ((int)e->y - h - cam_y) * 2;
        if (e->flags & EF_DEAD && e->type == E_MOB) continue;
        if (e->type != E_MOB && i != my_ent) shade_text(eg.f_small, e->name, x, y - 14, e->type == E_COMP ? RGB(180, 226, 190) : RGB(170, 210, 255), 1);
        if (e->type == E_MOB && (i == target || e->target != 255 || e->part < 1)) {
            if (i != target) bar(x - 24, y, 48, 6, e->part, HPC);
            if (e->target != 255) { int by = y - 8 - (int)(2 * sinf(t * 8)); shade_text(eg.f_small, "!", x, by - 14, RGB(255, 120, 90), 1); }
        }
    }
    for (int i = 0; i < NNPCS; i++) if (NPCS[i].zone == my_zone) {
        int x = (NPCS[i].x * TILE + 8 - cam_x) * 2, y = (NPCS[i].y * TILE + 12 - 42 - cam_y) * 2;
        shade_text(eg.f_small, NPCS[i].name, x, y - 12, RGB(255, 224, 160), 1);
        if (i == N_CAPTAIN) for (int q = 0; q < NQUESTS; q++) {
            int offer = me.q[q] == Q_NONE && (q == 0 || me.q[q - 1] == Q_DONE) && me.lvl[me.job] >= QUESTS[q].lvl;
            if (me.q[q] == Q_READY || offer) { shade_text(eg.f_med, me.q[q] == Q_READY ? "?" : "!", x, y - 38 + (int)(3 * sinf(t * 4)), GOLD, 1); break; }
        }
    }
    for (int i = 0; i < LEN(pops); i++) if (pops[i].s[0]) {
        Pop *p = &pops[i];
        p->t += eg.dt;
        if (p->t > 1.0f) { p->s[0] = 0; continue; }
        float k = p->t < 0.15f ? p->t / 0.15f : 1;
        shade_text(p->big ? eg.f_med : eg.f_small, p->s, (int)(p->x - cam_x) * 2, (int)((p->y - cam_y) * 2 - 16 * k - p->t * 16), p->c, 1);
    }
}

/* ---------- what the player is doing ---------- */
enum { MN_NONE, MN_ACT, MN_ALLY, MN_MAIN, MN_BAG, MN_STATUS, MN_TASKS, MN_CHAT, MN_TYPE, MN_MAP, MN_BUY, MN_SELL, MN_SHOP, MN_INN, MN_TAM, MN_SUB, MN_CAPTAIN, MN_WREN, MN_WARP, MN_FRIENDS, MN_DEAD, MN_HELP, MN_QUIT, MN_JOBS };
static int menu, menu_from, pick_act = -1, last_act = -1, shop_npc;
static int row_v[80];
static int menu_open(void);
static void open_menu(int m) { menu = m; sel = top = 0; typing = 0; if (m == MN_TYPE) { typing = 1; typed[0] = 0; type_max = 100; } }
static View *mine(void) { static View none; return my_ent >= 0 && V[my_ent].type ? &V[my_ent] : &none; }
static int engaged(void) { return (mine()->flags & EF_ENGAGED) != 0; }
static float vdist(const View *e) { return hypotf(e->x - my_x, e->y - my_y); }
static void next_target(int step) {
    int best = -1;
    float here = target >= 0 && V[target].type == E_MOB ? vdist(&V[target]) + target * 0.001f : -1, bd = 1e9f, nd = 1e9f;
    int nearest = -1;
    for (int i = FIRSTMOB; i < MAXENT; i++) if (V[i].type == E_MOB && !(V[i].flags & EF_DEAD) && V[i].zone == my_zone && fabsf(V[i].x - cam_x - VWw / 2) < VWw / 2 + 8 && fabsf(V[i].y - cam_y - 120) < 128) {
        float d = vdist(&V[i]) + i * 0.001f;
        if (d < nd) { nd = d; nearest = i; }
        float k = step > 0 ? d - here : here - d;
        if (i != target && k > 0 && k < bd) { bd = k; best = i; }
    }
    target = here < 0 || best < 0 ? nearest : best;
    if (target >= 0) snd_move();
    if (engaged() && target >= 0) ask(C_ENGAGE, target, 0);
}
static int npc_here(void) { for (int i = 0; i < NNPCS; i++) if (NPCS[i].zone == my_zone && hypotf(my_x - NPCS[i].x * TILE - 8, my_y - NPCS[i].y * TILE - 12) < 30) return i; return -1; }
static int waystone_here(void) { const Zone *z = &ZN[my_zone]; for (int i = 0; i < z->npr; i++) if (z->pr[i].kind == PR_WAYSTONE && hypotf(my_x - z->pr[i].x, my_y - z->pr[i].y) < 30) return i; return -1; }
static void talk(int n) { static const u8 m[NNPCS] = {MN_CAPTAIN, MN_SHOP, MN_SHOP, MN_INN, MN_TAM, MN_WREN}; shop_npc = n; open_menu(m[n]); snd_ok(); }
static void do_act(int a) {
    const Act *A = &ACTS[a];
    last_act = a;
    if (A->target == TG_ALLY || A->target == TG_FALLEN) { pick_act = a; open_menu(MN_ALLY); return; }
    if (A->target == TG_ENEMY && target < 0) next_target(1);
    ask(C_ACT, a, A->target == TG_ENEMY ? (target >= 0 ? target : 255) : my_ent);
    if (A->target == TG_ENEMY && target >= 0 && !engaged() && A->kind == K_ART) ask(C_ENGAGE, target, 0);
}
static void play_input(void) {
    View *m = mine();
    float dx = eg.ax, dy = eg.ay;
    int dead = m->flags & EF_DEAD;
    if (dead && !menu) open_menu(MN_DEAD);
    if (!dead && menu == MN_DEAD) menu = MN_NONE;
    if (target >= 0 && (!V[target].type || V[target].zone != my_zone || (V[target].type == E_MOB && V[target].flags & EF_DEAD))) target = -1;
    if (m->flags & EF_ENGAGED && m->target >= FIRSTMOB && m->target < MAXENT && target < 0) target = m->target;
    my_moving = 0;
    if (menu || dead || my_ent < 0) { if (menu && menu != MN_ACT && menu != MN_ALLY) return; dx = dy = 0; }
    /* walking; in a fight, step up to the target by ourselves when no direction is held */
    float l = hypotf(dx, dy), speed = 78;
    if (m->buffs & 1 << B_STUN) l = 0;
    if (l > 0.3f) { dx /= l; dy /= l; }
    else if (engaged() && target >= FIRSTMOB && m->kind != J_MENDER && m->kind != J_KINDLER && !(m->flags & EF_CAST) && !dead) {
        View *e = &V[target];
        float d = vdist(e), want = JOBS[m->kind].range + MOBS[e->kind].radius - 6;
        if (d > want) { dx = (e->x - my_x) / d; dy = (e->y - my_y) / d; l = 1; } else l = 0;
    } else l = 0;
    if (l > 0.3f && !dead) {
        float ox = my_x, oy = my_y;
        slide_move(&ZN[my_zone], &my_x, &my_y, dx * speed * eg.dt, dy * speed * eg.dt);
        my_moving = 1;
        my_dir = fabsf(dx) > fabsf(dy) * 0.9f ? (dx < 0 ? 2 : 3) : dy < 0 ? 1 : 0;
        (void)ox; (void)oy;
    }
    if (menu) return;
    if (tap_x >= 0) {                                    /* a tap on someone */
        float wx = tap_x / 2.0f + cam_x, wy = tap_y / 2.0f + cam_y;
        tap_x = -1;
        int hit = -1;
        float bd = 26;
        for (int i = FIRSTMOB; i < MAXENT; i++) if (V[i].type == E_MOB && !(V[i].flags & EF_DEAD) && V[i].zone == my_zone) { float d = hypotf(wx - V[i].x, wy - V[i].y + 12); if (d < bd) { bd = d; hit = i; } }
        for (int i = 0; i < NNPCS; i++) if (NPCS[i].zone == my_zone && hypotf(wx - NPCS[i].x * TILE - 8, wy - NPCS[i].y * TILE + 4) < 20 && npc_here() == i) { talk(i); return; }
        if (hit >= 0) { if (hit == target) { if (!engaged()) { ask(C_ENGAGE, target, 0); snd_ok(); } else open_menu(MN_ACT); } else { target = hit; snd_move(); if (engaged()) ask(C_ENGAGE, target, 0); } }
        return;
    }
    if (eg_pressed(EB_R)) next_target(1);
    if (eg_pressed(EB_L)) next_target(-1);
    if (eg_ok()) {
        int n = npc_here(), w = waystone_here();
        if (!engaged() && n >= 0) talk(n);
        else if (!engaged() && w >= 0 && fight_t <= 0) { open_menu(MN_WARP); snd_ok(); }
        else if (!engaged() && target >= FIRSTMOB) { ask(C_ENGAGE, target, 0); snd_ok(); }
        else if (!engaged() && target < 0) { next_target(1); if (target < 0) { open_menu(MN_ACT); snd_ok(); } }
        else { open_menu(MN_ACT); snd_ok(); }
    } else if (eg_back()) { if (engaged()) { ask(C_ENGAGE, 255, 0); snd_back(); } else if (target >= 0) { target = -1; snd_back(); } }
    else if (eg_pressed(EB_X)) { if (last_act >= 0 && job_knows(me.job, me.lvl[me.job], me.sub, sub_lvl(&me), last_act)) do_act(last_act); else { open_menu(MN_ACT); snd_ok(); } }
    else if (eg_pressed(EB_Y)) ask(C_REST, 0, 0);
    else if (eg_pressed(EB_R2)) { open_menu(MN_MAP); snd_ok(); }
    else if (eg_pressed(EB_L2)) { open_menu(MN_BAG); snd_ok(); }
}
static const char *con_text(int lvl) { int d = lvl - me.lvl[me.job]; return d <= -5 ? "Too easy" : d <= -3 ? "Easy" : d <= -1 ? "Fair" : d == 0 ? "An even match" : d <= 2 ? "Tough" : d <= 4 ? "Very tough" : "Deadly"; }
static Col con_col(int lvl) { int d = lvl - me.lvl[me.job]; return d <= -5 ? FAINT : d <= -1 ? RGB(150, 226, 150) : d == 0 ? INK : d <= 2 ? RGB(255, 206, 110) : RGB(255, 120, 96); }

static void draw_hud(void) {
    /* the party, top left */
    int y = 8;
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < FIRSTMOB; i++) {
        View *e = &V[i];
        if (!e->type || (pass == 0) != (i == my_ent)) continue;
        int big = pass == 0, w = big ? 190 : 150, h = big ? 50 : 30, away = e->zone != my_zone;
        eg_rect(6, y, w, h, RGBA(28, 22, 38, 176));
        char b[60];
        snprintf(b, sizeof b, "%s", e->name);
        eg_text(eg.f_small, b, 12, y + 1, e->flags & EF_DEAD ? RGB(255, 110, 96) : away ? FAINT : INK, 0);
        snprintf(b, sizeof b, "%s %d", JOBS[e->kind].abbr, e->lvl);
        eg_text(eg.f_small, b, w, y + 1, GOLD, 2);
        if (big) {
            bar(12, y + 23, 116, 10, e->hp / (e->mhp > 0 ? e->mhp : 1), HPC); snprintf(b, sizeof b, "%d", (int)e->hp); eg_text(eg.f_small, b, w, y + 17, INK, 2);
            if (e->mmp > 0) { bar(12, y + 34, 74, 6, e->mp / e->mmp, MPC); snprintf(b, sizeof b, "%d", (int)e->mp); eg_text(eg.f_tiny, b, 90, y + 30, RGB(150, 196, 250), 0); }
            bar(12, y + 41, 116, 6, e->focus / 300, e->focus >= 100 ? FOC : RGB(190, 146, 96)); eg_rect(12 + 38, y + 41, 1, 6, INK); eg_rect(12 + 77, y + 41, 1, 6, INK);
            snprintf(b, sizeof b, "%d", (int)e->focus); eg_text(eg.f_small, b, w, y + 32, e->focus >= 100 ? FOC : FAINT, 2);
        } else { bar(12, y + 20, 90, 7, away ? 0 : e->hp / (e->mhp > 0 ? e->mhp : 1), HPC); if (e->mmp > 0) bar(104, y + 20, 42, 7, away ? 0 : e->mp / e->mmp, MPC); else bar(104, y + 20, 42, 7, away ? 0 : e->focus / 300, FOC); }
        y += h + 3;
    }
    /* the target, top middle */
    if (target >= 0 && V[target].type == E_MOB) {
        View *e = &V[target];
        int w = 270, x = eg.w / 2 - w / 2 + 40;
        eg_rect(x, 8, w, e->link ? 64 : 46, RGBA(28, 22, 38, 190));
        char b[80];
        snprintf(b, sizeof b, "%s", MOBS[e->kind].name);
        eg_text(eg.f_small, b, x + 8, 9, INK, 0);
        if (e->kind != M_WARDEN) eg_text(eg.f_tiny, con_text(e->lvl), x + w - 8, 13, con_col(e->lvl), 2); else eg_text(eg.f_tiny, "Bring friends", x + w - 8, 13, RGB(255, 120, 96), 2);
        bar(x + 8, 32, w - 16, 12, e->part, HPC);
        if (e->link >> 4) { snprintf(b, sizeof b, "%s spells burst!", ELEMS[clampi(e->link >> 4, 0, 4)]); eg_text(eg.f_small, b, x + w / 2, 47, LOGC[LC_LINK], 1); }
        else if (e->link) { int p = clampi(e->link, 1, 3); snprintf(b, sizeof b, "%s open: %s links", PROPS[p], PROPS[p % 3 + 1]); eg_text(eg.f_small, b, x + w / 2, 47, LOGC[LC_LINK], 1); }
    }
    /* where and when, top right */
    int others = 0;
    for (int i = 0; i < FIRSTMOB; i++) others += V[i].type == E_PLAYER && i != my_ent;
    char b[80];
    int mins = (int)(daytime * 1440);
    snprintf(b, sizeof b, "%d:%02d", mins / 60, mins % 60 / 10 * 10);
    shade_text(eg.f_small, b, eg.w - 10, 6, SOFT, 2);
    if (L.mode == L_AWAY) snprintf(b, sizeof b, "%.20s's world", L.host); else if (W.open) snprintf(b, sizeof b, others ? "%d playing" : "Open to others", others + 1); else b[0] = 0;
    if (b[0]) shade_text(eg.f_tiny, b, eg.w - 10, 28, RGB(150, 214, 180), 2);
    if (chain_n > 0 && chain_s > 0) { snprintf(b, sizeof b, "Chain %d  %ds", chain_n, chain_s); shade_text(eg.f_tiny, b, eg.w - 10, 44, GOLD, 2); }
    /* what was said and done, bottom left */
    int lines = 0, lw = touch_on ? 360 : 440, ly = eg.h - 32, x0 = touch_on ? eg.w / 2 - 190 : 8;
    for (int i = nlogs - 1; i >= 0 && lines < 5; i--) {
        double age = now_s - logs[i].at;
        if (age > 14) break;
        int h = wrap(eg.f_small, logs[i].s, 0, 0, lw, INK, 0);
        ly -= h; lines++;
        eg_rect(x0 - 4, ly, lw + 8, h, RGBA(22, 16, 30, 150));
        wrap(eg.f_small, logs[i].s, x0, ly, lw, LOGC[logs[i].col], 1);
    }
    /* experience along the bottom, and what the buttons do here */
    int lv = me.lvl[me.job];
    eg_rect(0, eg.h - 28, eg.w, 28, RGBA(28, 22, 38, 214));
    bar(0, eg.h - 30, eg.w, 4, lv >= MAXLVL ? 1 : (float)me.xp[me.job] / xp_need(lv), RGB(196, 150, 240));
    const char *hint;
    int n = npc_here();
    char hb[120];
    if (engaged()) hint = "A  Actions     X  Repeat     L/R  Target     B  Stop fighting";
    else if (n >= 0) { snprintf(hb, sizeof hb, "A  Talk to %s     START  Menu     SELECT  Chat", NPCS[n].name); hint = hb; }
    else if (waystone_here() >= 0) hint = "A  Waystone     Y  Rest     START  Menu     SELECT  Chat";
    else if (target >= 0) hint = "A  Fight     L/R  Target     B  Let go     Y  Rest";
    else hint = "L/R  Target     Y  Rest     START  Menu     SELECT  Chat";
    if (!touch_on) eg_text(eg.f_small, hint_text(hint), 12, eg.h - 24, SOFT, 0);
    snprintf(b, sizeof b, "%u marks", me.marks);
    eg_text(eg.f_small, b, eg.w - 10, eg.h - 24, GOLD, 2);
    /* casting */
    if (cast_act < NACTS) { int w = 200, x = eg.w / 2 - w / 2; eg_rect(x - 6, 330, w + 12, 34, RGBA(28, 22, 38, 210)); eg_text(eg.f_small, ACTS[cast_act].name, eg.w / 2, 330, INK, 1); bar(x, 351, w, 8, cast_pct / 100.0f, MPC); }
    if (L.retry_until) { window(eg.w / 2 - 170, 200, 340, 60, NULL); eg_text(eg.f_small, "Lost the host. Finding the world again...", eg.w / 2, 220, INK, 1); }
    if (banner_t > 0) {
        banner_t -= eg.dt;
        float k = clampf(banner_t * 2, 0, 1);
        Col c = GOLD, c2 = INK;
        c.a = (u8)(((int)(k * 8)) * 31); c2.a = c.a;
        if (c.a > 0) { eg_text(eg.f_big, banner, eg.w / 2 + 2, 98 + 3, RGBA(16, 10, 22, c.a), 1); eg_text(eg.f_big, banner, eg.w / 2, 98, c, 1); if (banner2[0]) eg_text(eg.f_med, banner2, eg.w / 2, 146, c2, 1); }
    }
    if (touch_on && !menu) {
        Pad p[10];
        int np = pads(p);
        for (int i = 0; i < np; i++) { int on = eg_touch_down >> p[i].b & 1; eg_circle(p[i].x, p[i].y, p[i].r, on ? RGBA(255, 190, 100, 190) : RGBA(30, 22, 40, 140)); eg_ring(p[i].x, p[i].y, p[i].r, 2, RGBA(255, 220, 160, 150)); eg_text(p[i].r > 30 ? eg.f_med : eg.f_tiny, p[i].s, p[i].x, p[i].y - (p[i].r > 30 ? 15 : 8), INK, 1); }
        for (int i = 0; i < 8; i++) if (fing[i].on && fing[i].kind == 1) { eg_ring(fing[i].x0, fing[i].y0, 50, 3, RGBA(255, 220, 160, 120)); eg_circle(fing[i].x0 + eg_touch_x * 40, fing[i].y0 + eg_touch_y * 40, 22, RGBA(255, 220, 160, 130)); }
    }
}

/* ---------- typing without a keyboard ---------- */
static const char *const KEYROWS[] = {"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm,.?", "-!:"};
static int key_x, key_y, key_up = 1;
/* 1 when done, -1 when given up */
static int type_screen(const char *title, const char *help) {
    int w = 560, x = eg.w / 2 - w / 2, y = 84, cw = 52, ch = 46;
    window(x, y, w, 356, title);
    eg_rect(x + 14, y + 36, w - 28, 34, RGBA(12, 8, 18, 220));
    char show[140];
    snprintf(show, sizeof show, "%s%s", typed, eg.frame / 30 % 2 ? "_" : "");
    int tw = eg_text_w(eg.f_med, typed);
    SDL_Rect clip = {x + 16, y + 36, w - 32, 34};
    SDL_RenderSetClipRect(eg.ren, &clip);
    eg_text(eg.f_med, show, x + 22 - (tw > w - 70 ? tw - (w - 70) : 0), y + 38, INK, 0);
    SDL_RenderSetClipRect(eg.ren, NULL);
    int press = 0;
    for (int r = 0; r < 5; r++) for (int c = 0; c < 10; c++) {
        int kx = x + 20 + c * cw, ky = y + 80 + r * ch, kw = cw - 4, code = 0;
        const char *lab = NULL;
        static char one[2];
        if (r < 4) code = KEYROWS[r][c];
        else if (c < 3) code = KEYROWS[4][c];
        else if (c == 3) { code = ' '; lab = "space"; kw = cw * 2 - 4; } else if (c == 4) continue;
        else if (c == 5) { code = 1; lab = "Aa"; } else if (c == 6) { code = 2; lab = "erase"; kw = cw * 2 - 4; } else if (c == 7) continue;
        else if (c == 8) { code = 3; lab = "Done"; kw = cw * 2 - 4; } else continue;
        if (code >= 'a' && code <= 'z' && key_up) code -= 32;
        if (!lab) { one[0] = (char)code; one[1] = 0; lab = one; }
        int on = key_y == r && key_x == c;
        eg_rect(kx, ky, kw, ch - 4, on ? RGB(214, 138, 74) : RGBA(70, 56, 80, 230));
        eg_text(strlen(lab) > 1 ? eg.f_small : eg.f_med, lab, kx + kw / 2, ky + (strlen(lab) > 1 ? 9 : 5), INK, 1);
        if (tapped(kx, ky, kw, ch - 4)) { key_x = c; key_y = r; press = code; }
        else if (on && eg_ok()) press = code;
    }
    if (eg_pressed(EB_UP)) key_y = (key_y + 4) % 5;
    if (eg_pressed(EB_DOWN)) key_y = (key_y + 1) % 5;
    if (eg_pressed(EB_LEFT)) { key_x = (key_x + 9) % 10; if (key_y == 4 && (key_x == 4 || key_x == 7 || key_x == 9)) key_x--; }
    if (eg_pressed(EB_RIGHT)) { key_x = (key_x + 1) % 10; if (key_y == 4 && (key_x == 4 || key_x == 7)) key_x++; if (key_y == 4 && key_x == 9) key_x = 0; }
    if (key_y == 4 && (key_x == 4 || key_x == 7 || key_x == 9)) key_x--;
    if (eg_pressed(EB_Y)) press = ' ';
    if (eg_pressed(EB_X)) press = 2;
    if (eg_pressed(EB_L) || eg_pressed(EB_R)) press = 1;
    if (press == 1) key_up = !key_up;
    else if (press == 2) { size_t n = strlen(typed); if (n) typed[n - 1] = 0; else snd_no(); }
    else if (press >= 32) { char s[2] = {(char)press, 0}; type_add(s); snd_move(); if (key_up && press != ' ') key_up = 0; }
    eg_text(eg.f_tiny, hint_text(help), eg.w / 2, y + 326, SOFT, 1);
    if (press == 3 || eg_pressed(EB_START) || type_done) { type_done = 0; snd_ok(); return 1; }
    if (eg_back()) { snd_back(); return -1; }
    if (touch_on && tapped(x + w - 44, y - 6, 50, 42)) return -1;
    tap_x = -1;
    return 0;
}

/* ---------- the menus ---------- */
static void item_help(int it, char *o, size_t n) {
    const Item *I = &ITEMS[it];
    if (I->kind == IK_WEAPON) snprintf(o, n, "+%d attack%s. %s", I->a, I->b ? " and more magic" : "", I->about);
    else if (I->kind == IK_ARMOUR) snprintf(o, n, "+%d defence, +%d HP. %s", I->a, I->b, I->about);
    else snprintf(o, n, "%s", I->about);
}
static char help_buf[80][120];
static void list_items(int mode) {                       /* 0 bag, 1 buy from this shop, 2 sell */
    rows_clear();
    for (int it = 1; it < NITEMS; it++) {
        const Item *I = &ITEMS[it];
        int worn = me.weap[me.job] == it || me.arm == it || me.charm == it;
        if (mode == 1) {
            int here = shop_npc == N_SMITH ? I->kind == IK_WEAPON && I->jobs & JB(me.job) : (I->kind == IK_ARMOUR && it != I_MANTLE) || it == I_COPPER || I->kind == IK_USE;
            if (!here) continue;
        } else if (!me.bag[it]) continue;
        int k = nrows;
        if (k >= LEN(rows) - 1) break;
        item_help(it, help_buf[k], sizeof help_buf[k]);
        Row *r = row(help_buf[k], "%s", I->name);
        r->icon = it; row_v[k] = it;
        if (mode == 1) { snprintf(r->r, sizeof r->r, "Lv%d  %d", I->lvl, I->price); r->off = me.marks < (u32)I->price; }
        else if (mode == 2) snprintf(r->r, sizeof r->r, "x%d  %d", me.bag[it], I->kind == IK_MAT ? I->price : I->price / 3);
        else { if (worn) snprintf(r->r, sizeof r->r, "worn"); else if (me.bag[it] > 1 || I->kind >= IK_USE) snprintf(r->r, sizeof r->r, "x%d", me.bag[it]); r->off = I->kind != IK_USE && I->kind != IK_MAT && !(I->jobs & JB(me.job)); }
    }
}
static void draw_map(void) {
    static SDL_Texture *mt[NZONES];
    const Zone *z = &ZN[my_zone];
    if (!mt[my_zone]) {
        u32 *b = malloc(sizeof(u32) * (size_t)(z->w * z->h));
        if (!b) return;
        for (int i = 0; i < z->w * z->h; i++) { static const u32 c[] = {PX(146, 166, 108), PX(214, 184, 134), PX(96, 142, 172), PX(196, 182, 172), PX(92, 82, 92), PX(150, 138, 156), PX(150, 106, 74), PX(182, 182, 112), PX(126, 122, 88)}; b[i] = c[z->t[i]]; }
        for (int i = 0; i < z->npr; i++) if (z->pr[i].kind <= PR_PINE || z->pr[i].kind == PR_WILLOW) b[z->pr[i].y / TILE * z->w + z->pr[i].x / TILE] = PX(96, 130, 84);
        mt[my_zone] = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, z->w, z->h);
        SDL_UpdateTexture(mt[my_zone], NULL, b, z->w * 4); SDL_SetTextureScaleMode(mt[my_zone], SDL_ScaleModeNearest);
        free(b);
    }
    int k = clampi(360 / z->h, 1, 8);
    if (z->w * k > eg.w - 60) k = (eg.w - 60) / z->w;
    int w = z->w * k, h = z->h * k, x = eg.w / 2 - w / 2, y = 56;
    window(x - 10, y - 32, w + 20, h + 66, ZONE_NAMES[my_zone]);
    SDL_Rect d = {x, y, w, h};
    SDL_RenderCopy(eg.ren, mt[my_zone], NULL, &d);
#define AT(px, py) x + (int)((px) * k / TILE), y + (int)((py) * k / TILE)
    for (int i = 0; i < z->npr; i++) { int kd = z->pr[i].kind, X = x + z->pr[i].x * k / TILE, Y = y + z->pr[i].y * k / TILE; if (kd == PR_WAYSTONE) { eg_rect(X - 4, Y - 5, 8, 10, RGB(20, 30, 50)); eg_rect(X - 3, Y - 4, 6, 8, RGB(120, 240, 230)); } if (kd == PR_HOUSE || kd == PR_INN || kd == PR_SHOP) eg_rect(X - 2 * k, Y - 2 * k, 5 * k, 3 * k, RGB(170, 92, 74)); if (kd == PR_BEACON) eg_circle(X, Y - 5, 6, RGB(255, 190, 90)); }
    for (int i = 0; i < z->nex; i++) { int X = x + z->ex[i].x * k + z->ex[i].w * k / 2, Y = y + z->ex[i].y * k + z->ex[i].h * k / 2; eg_circle(X, Y, 6, RGB(255, 236, 170)); eg_text(eg.f_tiny, ZONE_NAMES[z->ex[i].to], clampi(X, x + 60, x + w - 70), Y + (Y > y + h - 30 ? -22 : 8), RGB(30, 20, 34), 1); }
    for (int i = 0; i < NNPCS; i++) if (NPCS[i].zone == my_zone) { eg_circle(x + NPCS[i].x * k + k / 2, y + NPCS[i].y * k + k / 2, 4, RGB(255, 214, 110)); eg_text(eg.f_tiny, NPCS[i].role, x + NPCS[i].x * k, y + NPCS[i].y * k + 5, RGB(30, 20, 34), 1); }
    for (int i = 0; i < FIRSTMOB; i++) if (V[i].type && V[i].zone == my_zone) { Col c = i == my_ent ? RGB(255, 80, 60) : V[i].type == E_PLAYER ? RGB(70, 120, 255) : RGB(90, 190, 110); eg_circle(x + V[i].x * k / TILE, y + V[i].y * k / TILE, 6, RGB(255, 255, 255)); eg_circle(x + V[i].x * k / TILE, y + V[i].y * k / TILE, 4, c); }
#undef AT
    eg_text(eg.f_small, hint_text("B  Close"), eg.w / 2, y + h + 8, SOFT, 1);
}
static int host_firewall(void) {                          /* Omarchy and others switch ufw on: say so before someone wonders */
#ifdef __linux__
    FILE *f = fopen("/etc/ufw/ufw.conf", "r");
    char l[80];
    int on = 0;
    if (f) { while (fgets(l, sizeof l, f)) if (!strncmp(l, "ENABLED=yes", 11)) on = 1; fclose(f); }
    return on;
#else
    return 0;
#endif
}
static void ip_text(char *o, size_t n) { u32 a = my_address(); if (a) snprintf(o, n, "%u.%u.%u.%u", a >> 24, a >> 16 & 255, a >> 8 & 255, a & 255); else snprintf(o, n, "no network"); }
static void run_menu(void) {
    int w = 360, x = eg.w - w - 12, y = 70, h = 330, c;
    char b[200];
    switch (menu) {
    case MN_ACT:
        rows_clear();
        for (int pass = 0; pass < 3; pass++) for (int a = 0; a < NACTS; a++) if (ACTS[a].kind == (pass == 0 ? K_ART : pass == 1 ? K_SPELL : K_ABIL) && job_knows(me.job, me.lvl[me.job], me.sub, sub_lvl(&me), a)) {
            row_v[nrows] = a;
            Row *r = row(ACTS[a].about, "%s", ACTS[a].name);
            View *m = mine();
            if (rec[a]) { snprintf(r->r, sizeof r->r, "%ds", rec[a]); r->off = 1; }
            else if (ACTS[a].kind == K_ART) { snprintf(r->r, sizeof r->r, "%s", PROPS[ACTS[a].prop]); r->off = m->focus < 100; }
            else if (ACTS[a].mp) { snprintf(r->r, sizeof r->r, "%d MP", ACTS[a].mp); r->off = m->mp < ACTS[a].mp; }
        }
        for (int it = I_DRAUGHT; it <= I_TEA; it++) if (me.bag[it]) { row_v[nrows] = 100 + it; Row *r = row(ITEMS[it].about, "%s", ITEMS[it].name); snprintf(r->r, sizeof r->r, "x%d", me.bag[it]); }
        c = choose(eg.w - 292, 84, 284, 316, "Actions");
        if (c >= 0) { int v = row_v[c]; menu = MN_NONE; if (v >= 100) ask(C_USE, v - 100, 0); else do_act(v); }
        else if (c == -2) menu = MN_NONE;
        break;
    case MN_ALLY: {
        rows_clear();
        int worst = 0;
        float low = 9;
        for (int i = 0; i < FIRSTMOB; i++) if (V[i].type && V[i].zone == my_zone && !!(V[i].flags & EF_DEAD) == (ACTS[pick_act].target == TG_FALLEN)) { float k = V[i].hp / (V[i].mhp > 0 ? V[i].mhp : 1); if (k < low) { low = k; worst = nrows; } row_v[nrows] = i; Row *r = row(NULL, "%s", V[i].name); snprintf(r->r, sizeof r->r, "%d/%d", (int)V[i].hp, (int)V[i].mhp); }
        if (!nrows) { add_log(LC_SYS, "Nobody here needs that."); menu = MN_NONE; break; }
        if (ally != pick_act) { ally = pick_act; sel = worst; }
        c = choose(eg.w - 292, 84, 284, 60 + nrows * 28, ACTS[pick_act].name);
        if (c >= 0) { ask(C_ACT, pick_act, row_v[c]); menu = MN_NONE; ally = -1; } else if (c == -2) { menu = MN_NONE; ally = -1; }
        break; }
    case MN_MAIN: {
        static const struct { const char *s; int m; } it[] = {{"Bag and gear", MN_BAG}, {"Character", MN_STATUS}, {"Tasks", MN_TASKS}, {"Map", MN_MAP}, {"Chat", MN_CHAT}, {"Play with others", MN_FRIENDS}, {"How to play", MN_HELP}, {"Music", -1}, {"Save and leave", MN_QUIT}};
        rows_clear();
        for (int i = 0; i < LEN(it); i++) { Row *r = row(NULL, "%s", it[i].s); if (it[i].m == -1) snprintf(r->r, sizeof r->r, mu_on ? "On" : "Off"); }
        c = choose(x + 60, 80, w - 60, 40 + nrows * 28, "Menu");
        if (c >= 0) { if (it[c].m == -1) mu_on = !mu_on; else { menu_from = MN_MAIN; open_menu(it[c].m); } } else if (c == -2) menu = MN_NONE;
        break; }
    case MN_BAG:
        list_items(0);
        snprintf(b, sizeof b, "Bag     %u marks", me.marks);
        c = choose(x - 20, y, w + 20, h, b);
        if (c >= 0) { int it = row_v[c]; if (ITEMS[it].kind == IK_USE) ask(C_USE, it, 0); else if (ITEMS[it].kind != IK_MAT) ask(C_EQUIP, it, 0); } else if (c == -2) menu = MN_NONE;
        break;
    case MN_STATUS: {
        window(40, 60, eg.w - 80, 350, me.name);
        int px = 60, py = 100;
        cam_x = cam_y = 0;
        SDL_Texture *t = person_sheet(me.skin, me.hair, me.style, me.job);
        SDL_Rect s = {0, 0, PW, PH}, d = {px, py, PW * 4, PH * 4};
        SDL_RenderCopy(eg.ren, t, &s, &d);
        View *m = mine();
        snprintf(b, sizeof b, "Level %d %s", me.lvl[me.job], JOBS[me.job].name); eg_text(eg.f_med, b, 240, 98, GOLD, 0);
        if (me.sub < NJOBS) { snprintf(b, sizeof b, "Support: level %d %s", sub_lvl(&me), JOBS[me.sub].name); eg_text(eg.f_small, b, 240, 130, SOFT, 0); } else eg_text(eg.f_small, me.support ? "No support job. Old Tam can set one." : "Support job: see the task Two Trades.", 240, 130, FAINT, 0);
        snprintf(b, sizeof b, "HP %d     MP %d     Focus %d", (int)m->mhp, (int)m->mmp, (int)m->focus); eg_text(eg.f_small, b, 240, 158, INK, 0);
        snprintf(b, sizeof b, "Experience %u of %d", me.xp[me.job], xp_need(me.lvl[me.job])); eg_text(eg.f_small, b, 240, 182, INK, 0);
        snprintf(b, sizeof b, "%s,  %s%s%s", ITEMS[me.weap[me.job]].name, ITEMS[me.arm].name, me.charm ? ",  " : "", me.charm ? ITEMS[me.charm].name : ""); eg_text(eg.f_small, b, 240, 206, INK, 0);
        for (int j = 0; j < NJOBS; j++) { snprintf(b, sizeof b, "%s", JOBS[j].name); int X = 64 + (j % 3) * 200, Y = 280 + (j / 3) * 28; eg_text(eg.f_small, b, X, Y, j == me.job ? GOLD : SOFT, 0); snprintf(b, sizeof b, "%d", me.lvl[j]); eg_text(eg.f_small, b, X + 130, Y, INK, 2); }
        snprintf(b, sizeof b, "Played %u h %02u min", me.played / 3600, me.played / 60 % 60); eg_text(eg.f_small, b, 64, 372, FAINT, 0);
        if (eg_back() || eg_ok() || tap_x >= 0) { tap_x = -1; snd_back(); open_menu(MN_MAIN); }
        break; }
    case MN_TASKS: case MN_CAPTAIN: {
        rows_clear();
        int cap = menu == MN_CAPTAIN;
        for (int q = 0; q < NQUESTS; q++) {
            int st = me.q[q], prev = q == 0 || me.q[q - 1] == Q_DONE;
            if (st == Q_NONE && (!cap || !prev)) continue;
            if (st == Q_DONE && cap) continue;
            int k = nrows;
            row_v[k] = q;
            int low = st == Q_NONE && me.lvl[me.job] < QUESTS[q].lvl;
            if (low) snprintf(help_buf[k], sizeof help_buf[k], "Come back at level %d. The road is no place to learn what you don't know yet.", QUESTS[q].lvl);
            else snprintf(help_buf[k], sizeof help_buf[k], "%s", "");
            Row *r = row(low ? help_buf[k] : st == Q_READY || st == Q_DONE ? QUESTS[q].thanks : QUESTS[q].ask, "%s", QUESTS[q].name);
            if (st == Q_ON) snprintf(r->r, sizeof r->r, "%d of %d", me.qn[q], QUESTS[q].need); else snprintf(r->r, sizeof r->r, "%s", st == Q_NONE ? low ? "" : "Take it" : st == Q_READY ? cap ? "Finish" : "Report back" : "Done");
            r->off = low;
        }
        if (!nrows) row(cap ? "\"Nothing for now. Lanternrest owes you more than it can pay.\"" : "Captain Ysolde, by the Beacon in Lanternrest, has work for you.", "%s", cap ? "Captain Ysolde" : "No tasks yet");
        c = choose(eg.w / 2 - 270, 70, 540, 330, cap ? "Captain Ysolde" : "Tasks");
        if (c >= 0 && cap && nrows && (me.q[row_v[c]] == Q_NONE || me.q[row_v[c]] == Q_READY)) ask(C_QUEST, row_v[c], 0);
        else if (c == -2) { if (cap) menu = MN_NONE; else open_menu(MN_MAIN); }
        break; }
    case MN_CHAT:
        rows_clear();
        row("Write anything with the on-screen keys, or a real keyboard.", "Write...");
        for (int i = 0; i < LEN(PHRASES); i++) row(NULL, "%s", PHRASES[i]);
        c = choose(x + 40, y, w - 40, h, "Say to everyone");
        if (c == 0) { open_menu(MN_TYPE); key_up = 1; } else if (c > 0) { ask_text(C_CHAT, PHRASES[c - 1]); menu = MN_NONE; } else if (c == -2) menu = MN_NONE;
        break;
    case MN_TYPE:
        c = type_screen("Say to everyone", "Y  space     X  erase     L  capitals     START  send     B  cancel");
        if (c == 1 && typed[0]) ask_text(C_CHAT, typed);
        if (c) { menu = MN_NONE; typing = 0; }
        break;
    case MN_MAP: draw_map(); if (eg_back() || eg_ok() || eg_pressed(EB_R2) || tap_x >= 0) { tap_x = -1; snd_back(); menu = MN_NONE; } break;
    case MN_SHOP:
        rows_clear();
        row(shop_npc == N_SMITH ? "\"Sharp end goes in the monster. I can't put it simpler.\"" : "\"Coats, rings, draughts! If it keeps you alive, I have it.\"", "Buy"); row("Monsters drop things worth marks here.", "Sell"); row(NULL, "Goodbye");
        c = choose(x, y, w, 220, NPCS[shop_npc].name);
        if (c == 0) open_menu(MN_BUY); else if (c == 1) open_menu(MN_SELL); else if (c == 2 || c == -2) menu = MN_NONE;
        break;
    case MN_BUY: case MN_SELL:
        list_items(menu == MN_BUY ? 1 : 2);
        snprintf(b, sizeof b, "%s     %u marks", menu == MN_BUY ? "Buy" : "Sell", me.marks);
        c = choose(x - 30, y, w + 30, h, b);
        if (c >= 0) ask(menu == MN_BUY ? C_BUY : C_SELL, row_v[c], 1); else if (c == -2) open_menu(MN_SHOP);
        break;
    case MN_INN:
        rows_clear();
        for (int j = 0; j < NJOBS; j++) { int in = 0; for (int i = 0; i < FIRSTMOB; i++) in |= V[i].type == E_COMP && !strcmp(V[i].name, COMP_NAMES[j]); Row *r = row(JOBS[j].about, "%s the %s", COMP_NAMES[j], JOBS[j].name); snprintf(r->r, sizeof r->r, in ? "with you" : ""); }
        row("They'll wait by the fire.", "Send them all home");
        c = choose(x - 20, y, w + 20, 290, "Orla: who should come along?");
        if (c >= 0 && c < NJOBS) ask(C_HIRE, c, 0); else if (c == NJOBS) ask(C_DISMISS, 0, 0); else if (c == -2) menu = MN_NONE;
        break;
    case MN_TAM: case MN_SUB:
        rows_clear();
        for (int j = 0; j < NJOBS; j++) { Row *r = row(JOBS[j].about, "%s", JOBS[j].name); snprintf(r->r, sizeof r->r, (menu == MN_TAM ? me.job : me.sub) == j ? "Lv %d  now" : "Lv %d", me.lvl[j]); r->off = menu == MN_SUB && me.job == j; }
        if (menu == MN_TAM) { Row *r = row(me.support ? "A second job at half its level, along with your main one." : "Captain Ysolde's task Two Trades opens this, at level 5.", "Support job..."); r->off = !me.support; }
        else row(NULL, "None");
        c = choose(x - 20, y, w + 20, 300, menu == MN_TAM ? "Old Tam: change your job" : "Support job");
        if (c >= 0 && c < NJOBS) { ask(menu == MN_TAM ? C_JOB : C_SUB, c, 0); last_act = -1; menu = MN_NONE; }
        else if (c == NJOBS) { if (menu == MN_TAM) open_menu(MN_SUB); else { ask(C_SUB, 255, 0); menu = MN_NONE; } }
        else if (c == -2) { if (menu == MN_SUB) open_menu(MN_TAM); else menu = MN_NONE; }
        break;
    case MN_WREN: {
        int l = beacon_level(realm.sparks), nx = 60 * (l + 1) * (l + 2) / 2;
        window(eg.w / 2 - 260, 80, 520, 290, "Wren, keeper of the Beacon");
        int Y = 120;
        Y += wrap(eg.f_small, "\"Every monster you send home leaves a spark. I carry them up and feed the Beacon. The brighter it burns, the more you learn out there.\"", eg.w / 2 - 240, Y, 480, INK, 1) + 14;
        if (l < 9) snprintf(b, sizeof b, "Beacon level %d: %d%% more experience for everyone.", l, l * 2); else snprintf(b, sizeof b, "The Beacon is as bright as it can be: %d%% more experience for everyone.", l * 2);
        eg_text(eg.f_small, b, eg.w / 2 - 240, Y, GOLD, 0); Y += 28;
        if (l < 9) { bar(eg.w / 2 - 240, Y, 480, 14, (float)realm.sparks / nx, FOC); Y += 20; snprintf(b, sizeof b, "%u of %d sparks to the next level", realm.sparks, nx); eg_text(eg.f_small, b, eg.w / 2 - 240, Y, SOFT, 0); Y += 26; }
        snprintf(b, sizeof b, "Toll Wardens defeated in this world: %u", realm.wardens); eg_text(eg.f_small, b, eg.w / 2 - 240, Y, SOFT, 0);
        if (eg_back() || eg_ok() || tap_x >= 0) { tap_x = -1; snd_back(); menu = MN_NONE; }
        break; }
    case MN_WARP: {
        rows_clear();
        static const char *const names[NZONES][3] = {{"Lanternrest", "", ""}, {"Goldenfen: town gate", "Goldenfen: the bridge", "Goldenfen: Tollhouse door"}, {"Sunken Tollhouse: entrance", "Sunken Tollhouse: Warden's hall", ""}};
        static const u8 need[NZONES][3] = {{1, 1, 1}, {1, 4, 8}, {8, 10, 10}};
        for (int z = 0; z < NZONES; z++) for (int k = 0; k < 3; k++) if (names[z][k][0]) { row_v[nrows] = z << 4 | k; Row *r = row("The stone hums. Put a hand on it and think of a place.", "%s", names[z][k]); r->off = me.lvl[me.job] < need[z][k]; if (r->off) snprintf(r->r, sizeof r->r, "Lv %d", need[z][k]); }
        c = choose(x - 30, y, w + 30, 270, "Waystone");
        if (c >= 0) { ask(C_WARP, row_v[c] >> 4, row_v[c] & 15); menu = MN_NONE; } else if (c == -2) menu = MN_NONE;
        break; }
    case MN_FRIENDS: {
        rows_clear();
        char ip[40];
        ip_text(ip, sizeof ip);
        int own = L.mode == L_OWN;
        row_v[nrows] = 0;
        Row *r = row(!own ? "You are in someone else's world. If they leave, it carries on: another player's device takes over." : host_firewall() ? "This computer's firewall is on. To let others in, run once in a terminal: sudo ufw allow 55440:55444/udp && sudo ufw allow 55441:55444/tcp" : "Others on the same Wi-Fi see your world on their first screen.", "%s", own ? "Let others join" : "Playing in another world");
        snprintf(r->r, sizeof r->r, "%s", own ? W.open ? "Yes" : "No" : L.host);
        if (own && W.open) { row_v[nrows] = 1; r = row("If your world doesn't show up on the other device, choose \"Type an address\" there and enter this.", "Address"); if (W.port == VW_TCP) snprintf(r->r, sizeof r->r, "%.24s", ip); else snprintf(r->r, sizeof r->r, "%.16s:%d", ip, W.port); }
        row_v[nrows] = 2;
        r = row(share_code ? "On your other device choose \"Bring a character here\", pick this world, and enter the code. It works once, for five minutes." : "Play this same character on another of your devices.", "Move to another device");
        if (share_code) snprintf(r->r, sizeof r->r, "Code %d", share_code);
        c = choose(eg.w / 2 - 270, 90, 540, 290, "Play with others");
        if (c >= 0 && row_v[c] == 0 && own) { if (W.open) { for (int i = 1; i < LEN(W.c); i++) if (W.c[i].used) { send_char(&W.c[i]); sock_pump(W.c[i].fd, &W.c[i].in, &W.c[i].out); leave(&W.c[i]); } if (W.lst != BADSOCK) sock_close(W.lst); if (W.udp != BADSOCK) sock_close(W.udp); W.lst = W.udp = BADSOCK; W.open = 0; share_code = 0; } else if (!sim_open()) add_log(LC_BAD, "Couldn't open the world: another program is using the network port."); }
        else if (c >= 0 && row_v[c] == 2) { if (own && !W.open) sim_open(); ask(C_CODE, 0, 0); }
        else if (c == -2) open_menu(MN_MAIN);
        break; }
    case MN_DEAD:
        rows_clear();
        row("You lose a little experience, never a level.", "Return to Lanternrest"); row("A Mender's Raise can bring you back where you lie.", "Wait for help");
        c = choose(eg.w / 2 - 190, 130, 380, 170, "You have fallen");
        if (c == 0) { ask(C_RETURN, 0, 0); menu = MN_NONE; }
        break;
    case MN_HELP: {
        window(30, 40, eg.w - 60, 390, "How to play");
        static const char *const t[] = {"Fight: pick a monster with L or R, then A. You hit by yourself. A opens your actions, X repeats the last one, B stops.",
            "Focus grows with every hit. At 100 you can use an Art; at 300 it hits hardest.",
            "Links: two party members' Arts link when the second follows within 8 seconds: Cut, then Crush, then Pierce, then Cut. A Link opens for Fire, Frost or Storm, and a spell of that element bursts.",
            "Rest with Y to get HP and MP back. Lanternrest heals quickest. Red \"!\" means a monster is after someone.",
            "Orla at the inn finds you companions. Captain Ysolde has tasks. Old Tam changes your job; every job keeps its own level.",
            "Kill monsters of your level or above without a long break for a chain: more experience each time."};
        int Y = 76;
        for (int i = 0; i < LEN(t); i++) Y += wrap(eg.f_small, hint_text(t[i]), 48, Y, eg.w - 96, i & 1 ? SOFT : INK, 1) + 6;
        if (eg_back() || eg_ok() || tap_x >= 0) { tap_x = -1; snd_back(); if (menu_from == MN_MAIN) open_menu(MN_MAIN); else menu = MN_NONE; menu_from = 0; }
        break; }
    }
}

/* ---------- before the world: characters and worlds ---------- */
enum { SC_TITLE, SC_NEW, SC_NAME, SC_WHERE, SC_ADDR, SC_CODE, SC_ERASE, SC_PLAY };
static int screen, fetching;
static Char draft;
static int menu_open(void) { return screen != SC_PLAY || menu != MN_NONE; }
static char host_name[32];
/* a world is named after its device, or after the player where the device has no name of its own */
static void name_device(void) { snprintf(device_name, sizeof device_name, "%.30s", host_name[0] && strcmp(host_name, "localhost") && strcmp(host_name, "emberos") ? host_name : me.name[0] ? me.name : "Ember"); }
static void go(int s) { screen = s; sel = top = 0; typing = s == SC_NAME || s == SC_ADDR || s == SC_CODE; typed[0] = 0; type_done = 0; type_max = s == SC_NAME ? 12 : s == SC_CODE ? 4 : 21; key_up = s == SC_NAME; key_x = 0; key_y = s == SC_NAME; }
/* the title's picture: the town at dusk, seen drifting by */
static void draw_backdrop(float t) {
    my_zone = Z_TOWN; float k = daytime;
    daytime = 0.755f; my_x = 384 + 70 * sinf(t * 0.07f); my_y = 316 + 30 * sinf(t * 0.05f); my_ent = -1; target = -1;
    memset(V, 0, sizeof V);
    draw_world(t);
    daytime = k;
    eg_rect(0, 0, eg.w, eg.h, RGBA(24, 14, 34, 90));
}
static void title_logo(int y) { eg_text(eg.f_huge, "Vesperwold", eg.w / 2 + 3, y + 4, RGB(30, 14, 36), 1); eg_text(eg.f_huge, "Vesperwold", eg.w / 2, y, RGB(255, 206, 128), 1); }
static void run_title(float t) {
    char b[80];
    int c;
    draw_backdrop(t);
    if (L.why[0] && screen != SC_PLAY) { window(20, eg.h - 62, eg.w - 40, 56, NULL); wrap(eg.f_small, L.why, 34, eg.h - 57, eg.w - 68, GOLD, 1); }
    if (L.mode == L_CONNECTING || (L.mode == L_AWAY && my_ent < 0)) {
        window(eg.w / 2 - 180, 200, 360, 80, NULL); eg_text(eg.f_small, "Joining...", eg.w / 2, 214, INK, 1); eg_text(eg.f_small, hint_text("B  Cancel"), eg.w / 2, 244, SOFT, 1);
        if (eg_back() || tap_x >= 0) { tap_x = -1; link_down(); }
        return;
    }
    switch (screen) {
    case SC_TITLE:
        title_logo(26);
        rows_clear();
        for (int i = 0; i < nchars; i++) { Row *r = row(NULL, "%s", chars[i].name); snprintf(r->r, sizeof r->r, "%s %d", JOBS[chars[i].job].name, chars[i].lvl[chars[i].job]); }
        row(NULL, "New character"); row(NULL, "Bring a character here"); if (nchars) row(NULL, "Delete a character"); row(NULL, "Quit");
        c = choose(eg.w / 2 - 190, 122, 380, clampi(48 + nrows * 28, 100, 292), "Who is playing?");
        if (c < 0) break;
        L.why[0] = 0;
        if (c < nchars) { me = chars[c]; saved_hash = 0; fetching = 0; go(SC_WHERE); }
        else if (c == nchars) { u32 r1 = (u32)(eg_rand() * 4294967000.0f), r2 = (u32)(eg_rand() * 4294967000.0f); FILE *f = fopen("/dev/urandom", "rb"); if (f) { if (fread(&r1, 4, 1, f) != 1 || fread(&r2, 4, 1, f) != 1) r1 ^= (u32)time(NULL); fclose(f); } r1 ^= (u32)time(NULL); r2 ^= (u32)SDL_GetPerformanceCounter(); char_new(&draft, "Hero", r1, r2); go(SC_NEW); }
        else if (c == nchars + 1) { fetching = 1; go(SC_WHERE); }
        else if (nchars && c == nchars + 2) go(SC_ERASE);
        else eg.running = 0;
        break;
    case SC_NEW: {
        rows_clear();
        static const char *const sn[] = {"Porcelain", "Sand", "Copper", "Umber", "Night"}, *const hn[] = {"Soot", "Chestnut", "Wheat", "Rust", "Slate blue", "Silver"}, *const st[] = {"Short", "Long", "Wild"};
        Row *r = row(JOBS[draft.job].about, "Job"); snprintf(r->r, sizeof r->r, "< %s >", JOBS[draft.job].name);
        r = row("Left and right change it.", "Skin"); snprintf(r->r, sizeof r->r, "< %s >", sn[draft.skin]);
        r = row("Left and right change it.", "Hair"); snprintf(r->r, sizeof r->r, "< %s >", hn[draft.hair]);
        r = row("Left and right change it.", "Hair style"); snprintf(r->r, sizeof r->r, "< %s >", st[draft.style]);
        row("You can change jobs later. Every job keeps its own level.", "Choose a name");
        int step = eg_pressed(EB_RIGHT) - eg_pressed(EB_LEFT);
        c = choose(eg.w / 2 - 80, 110, 400, 260, "New character");
        if (c >= 0 && c < 4) step = 1;
        if (step && sel < 4) { snd_move(); u8 *f[] = {&draft.job, &draft.skin, &draft.hair, &draft.style}; static const int m[] = {NJOBS, 5, 6, 3}; *f[sel] = (u8)((*f[sel] + step + m[sel]) % m[sel]); }
        window(eg.w / 2 - 320, 110, 224, 260, NULL);
        SDL_Rect s = {((int)(t * 5) % 4 == 1 ? F_STEP1 : (int)(t * 5) % 4 == 3 ? F_STEP2 : F_STAND) * PW, ((int)(t / 1.6f) % 3) * PH, PW, PH}, d = {eg.w / 2 - 308, 138, PW * 5, PH * 5};
        SDL_RenderCopy(eg.ren, person_sheet(draft.skin, draft.hair, draft.style, draft.job), &s, &d);
        if (c == 4) go(SC_NAME); else if (c == -2) go(SC_TITLE);
        break; }
    case SC_NAME:
        c = type_screen("What is your name?", "L  capitals     X  erase     START  done     B  back");
        if (c == 1) { while (typed[0] == ' ') memmove(typed, typed + 1, strlen(typed)); if (!name_ok(typed)) snprintf(L.why, sizeof L.why, "A name has 1 to 12 letters or numbers."); else { snprintf(draft.name, sizeof draft.name, "%.12s", typed); L.why[0] = 0; me = draft; saved_hash = 0; save_char(&me); load_chars(); fetching = 0; go(SC_WHERE); } }
        else if (c == -1) go(SC_NEW);
        break;
    case SC_WHERE: {
        find_tick(now_s);
        rows_clear();
        int base = 0;
        if (!fetching) { row("Only you and your companions. Works without a network.", "Play alone"); row("Friends on the same Wi-Fi can join. This device hosts the world while you play.", "Play, and let others join"); base = 2; }
        for (int i = 0; i < nfound; i++) { Row *r = row(found[i].same ? fetching ? "Your other device must be playing in this world, with a code from Menu > Play with others." : "Join this world with your own character." : "That device has a different version of Vesperwold. Update both to the same one.", "%s's world", found[i].name); snprintf(r->r, sizeof r->r, found[i].same ? "%d of %d" : "other version", found[i].players, found[i].max); r->off = !found[i].same || (!fetching && found[i].players >= found[i].max); }
        row("For a world that doesn't show up by itself: the host's Menu > Play with others shows its address.", "Type an address");
        c = choose(eg.w / 2 - 260, 60, 520, 330, fetching ? "Which world is your character in?" : "Where to?");
        eg_text(eg.f_tiny, nfound ? "" : "Looking for worlds on this network...", eg.w / 2, 396, SOFT, 1);
        if (c == -2) { go(SC_TITLE); break; }
        if (c < 0) break;
        L.why[0] = 0;
        if (!fetching && c < 2) start_own(c);
        else if (c - base < nfound) { if (fetching) { snprintf(L.where, sizeof L.where, "%s", found[c - base].addr); go(SC_CODE); } else start_away(found[c - base].addr); }
        else go(SC_ADDR);
        break; }
    case SC_ADDR:
        c = type_screen("The host's address", "Like 192.168.1.20     START  done     B  back");
        if (c == 1) { L.why[0] = 0; if (fetching) { snprintf(L.where, sizeof L.where, "%.30s", typed); go(SC_CODE); } else { snprintf(b, sizeof b, "%.30s", typed); go(SC_WHERE); start_away(b); } } else if (c == -1) go(SC_WHERE);
        break;
    case SC_CODE:
        c = type_screen("The four-digit code", "Shown on your other device     START  done     B  back");
        if (c == 1) { int code = atoi(typed); char at[40]; snprintf(at, sizeof at, "%s", L.where); L.why[0] = 0; go(SC_TITLE); start_away(at); L.fetch = code ? code : 1; } else if (c == -1) go(SC_WHERE);
        break;
    case SC_ERASE:
        rows_clear();
        for (int i = 0; i < nchars; i++) row("Press again to delete. The file stays in the saves folder with .deleted at the end.", "Delete %s", chars[i].name);
        { static int armed = -1; static double at; c = choose(eg.w / 2 - 230, 110, 460, 280, "Delete a character");
          if (c >= 0) { if (armed == c && now_s - at < 4) { erase_char(&chars[c]); load_chars(); armed = -1; go(SC_TITLE); } else { armed = c; at = now_s; snprintf(L.why, sizeof L.why, "Press again to delete %s.", chars[c].name); } } else if (c == -2) { L.why[0] = 0; go(SC_TITLE); } }
        break;
    }
}

/* a tablet may stop us at any time once we are out of sight: save first */
static int on_leave(void *u, SDL_Event *e) { (void)u; if (e->type == SDL_APP_WILLENTERBACKGROUND || e->type == SDL_APP_TERMINATING) { if (playing) { me.zone = (u8)my_zone; me.x = (int)my_x; me.y = (int)my_y; save_char(&me); } if (W.on) save_realm(); } return 1; }

static volatile sig_atomic_t stop_serving;
static void on_stop(int s) { (void)s; stop_serving = 1; }
static int serve(void) {
    signal(SIGINT, on_stop); signal(SIGTERM, on_stop);
    sim_start(device_name, 0, &realm, daytime);
    W.now = SDL_GetTicks() / 1000.0;
    if (!sim_open()) { fprintf(stderr, "vesperwold: port %d is in use\n", VW_TCP); return 1; }
    printf("Vesperwold: hosting \"%s\" on port %d. Ctrl+C stops it.\n", W.name, W.port); fflush(stdout);
    Uint32 last = SDL_GetTicks(), saved = last;
    while (!stop_serving) {
        SDL_Delay(nplayers() ? 10 : 50);
        Uint32 n = SDL_GetTicks();
        now_s = n / 1000.0;
        sim_update(now_s, (n - last) / 1000.0f);
        last = n;
        if (n - saved > 60000) { saved = n; save_realm(); }
    }
    save_realm(); sim_stop();
    return 0;
}

int main(int argc, char **argv) {
#ifdef __ANDROID__
    setenv("HOME", SDL_AndroidGetInternalStoragePath(), 1);
#endif
#ifdef _WIN32
    if (!getenv("HOME")) { static char h[600]; snprintf(h, sizeof h, "HOME=%s", getenv("APPDATA") ? getenv("APPDATA") : "."); _putenv(h); }
#endif
#ifdef VW_FONT
    eg_font_mem = vw_font; eg_font_mem_len = (int)sizeof vw_font;
#endif
#if defined(VW_APP) && !defined(__ANDROID__) && !defined(_WIN32)
    setenv("EG_WINDOWED", "1", 0);                      /* a computer app starts in a window; F11 fills the screen */
#elif defined(VW_APP) && defined(_WIN32)
    if (!getenv("EG_WINDOWED")) _putenv("EG_WINDOWED=1");
#endif
    setvbuf(stderr, NULL, _IOLBF, 1024);
    net_start();
    make_worlds();
    find_save_dir();
    L.fd = BADSOCK;
    char *hn = host_name;
    if (getenv("VESPERWOLD_NAME")) snprintf(host_name, sizeof host_name, "%s", getenv("VESPERWOLD_NAME")); else gethostname(host_name, sizeof host_name - 1);
    for (char *p = hn; *p; p++) if (*p == '.' || (u8)*p < 32) { *p = 0; break; }
    load_realm();
    if (argc > 1 && !strcmp(argv[1], "--serve")) { name_device(); return serve(); }
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0"); SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1"); SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight"); SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    if (!eg_init("vesperwold", "Vesperwold")) return 1;
    eg_hook = on_input;
    SDL_AddEventWatch(on_leave, NULL);
#ifdef __ANDROID__
    touch_on = 1;
#endif
#ifdef VW_APP
    keys_on = !touch_on && !eg.pads[0];
#endif
    VWw = eg.w / 2;
    world_tex = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, VWw, 240);
    if (!world_tex) { fprintf(stderr, "vesperwold: %s\n", SDL_GetError()); return 1; }
    SDL_SetTextureScaleMode(world_tex, SDL_ScaleModeNearest);
    int ow = 0, oh = 0;
    SDL_GetRendererOutputSize(eg.ren, &ow, &oh);
    if (!eg.rot && oh != 480 && !eg.script) {             /* other sizes: enlarge in whole steps, then smooth the rest */
        big_k = clampi((oh + 239) / 240, 2, 5);
        big_tex = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, VWw * big_k, 240 * big_k);
        if (big_tex) SDL_SetTextureScaleMode(big_tex, SDL_ScaleModeLinear);
    }
    make_art();
    load_chars();
    if (getenv("VESPERWOLD_CHAR")) for (int i = 0; i < nchars; i++) if (!strcmp(chars[i].name, getenv("VESPERWOLD_CHAR"))) {      /* for tests */
        me = chars[i]; name_device();
        now_s = SDL_GetTicks() / 1000.0;
        if (getenv("VESPERWOLD_JOIN")) start_away(getenv("VESPERWOLD_JOIN")); else start_own(1);
    }
    float t = 0;
    while (eg_frame()) {
        if (eg.script && !getenv("EG_REALTIME")) now_s += eg.dt; else now_s = SDL_GetTicks() / 1000.0;
        t += eg.dt;
        name_device();
        if (fight_t > 0) fight_t -= eg.dt;
        static float bt;
        if (boss_t) { bt = 5; boss_t = 0; }
        if (bt > 0) bt -= eg.dt;
        client_update(eg.dt);
        if (playing && screen != SC_PLAY && my_ent >= 0) { screen = SC_PLAY; menu = MN_NONE; typing = 0; target = -1; last_act = -1; nlogs = 0; if (me.played < 5) { add_log(LC_GOOD, "Welcome to Lanternrest. Captain Ysolde, to the east of the Beacon, has work for you."); add_log(LC_SYS, "Menu > How to play explains the fighting."); } }
        if (screen == SC_PLAY && !playing && !L.retry_until) go(SC_TITLE);
        if (screen == SC_PLAY) {
            int was = menu;
            if (!menu) { if (eg_pressed(EB_START) && !eg.down[EB_SELECT]) { open_menu(MN_MAIN); snd_ok(); } else if (eg_pressed(EB_SELECT) && !eg.down[EB_START]) { open_menu(MN_CHAT); snd_ok(); } }
            if (menu == was) play_input();
            float night;
            draw_world(t); draw_over(t); draw_hud();
            if (menu && menu == was) run_menu(); else if (menu) { /* opened just now: the same press must not choose in it */ }
            light_now(&night);
            music(mine()->flags & EF_DEAD ? MU_NONE : bt > 0 ? MU_BOSS : fight_t > 0 || engaged() ? MU_FIGHT : my_zone == Z_TOWN ? MU_TOWN : my_zone == Z_TOLL ? MU_TOLL : night > 0.6f ? MU_NIGHT : MU_FEN);
            if (menu == MN_QUIT) { menu = MN_NONE; leave_world(); go(SC_TITLE); }
        } else { run_title(t); music(MU_TOWN); }
        eg_present();
    }
    if (playing) leave_world();
    eg_quit();
    return 0;
}
