/* Brightguard: a small online role-playing game for Ember OS, computers and
 * Android tablets. One world is shared by up to six players on the same
 * network and hosted by one of their devices; there is no server to rent.
 *
 *   data.h   jobs, actions, items, monsters, quests
 *   story.h  the story: every scene, and what leads to it
 *   world.h  the three maps      sim.h     the shared world (host side)
 *   net.h    messages, sockets   client.h  the link, saves
 *   art.h    the land, icons     music.h   the tunes, all sounds
 *   craft.h  fish, picking, recipes          work.h  fishing and the bench as played
 *   figure.h paints a posed figure           hero.h, beast.h  who they are and how they move
 *   puppet.h paints them as needed           stage.h  fights: moves, blows, effects
 *   main.c   screens and controls
 *
 *   ember-brightguard             play
 *   ember-brightguard --serve     only host a world, with no window
 */
#define EG_IMPL
#include "eg.h"
#include "client.h"
#include "art.h"
#include "music.h"
#include <fcntl.h>
#include "tale.h"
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
    static const char *const t[][2] = {{"A", "the big button"}, {"B", "Stop"}, {"X", "Fly"}, {"Y", "Rest"}, {"L/R", "Aim"}, {"L", "Aim"}, {"R", "Aim"}, {"START", "Menu"}, {"SELECT", "Chat"}};
    static char o[500];
    size_t n = 0;
    if (!keys_on && !touch_on) return eg_hint(s);
    while (*s && n + 80 < sizeof o) {
        size_t w = strcspn(s, " .,"), i = 0;
        for (; w && i < LEN(k); i++) if (strlen(k[i][0]) == w && !strncmp(s, k[i][0], w) && (s[w] != 0 || i > 1)) break;
        if (w && i < LEN(k)) n += (size_t)snprintf(o + n, sizeof o - n, "%s", (touch_on ? t : k)[i][1]);
        else { if (w > 60) w = 60; memcpy(o + n, s, w); n += w; }
        s += w;
        if (*s) o[n++] = *s++;
    }
    o[n] = 0;
    return o;
}

/* ---------- touch and mouse ---------- */
static int tap_x = -1, tap_y, taps;          /* a tap waiting to be used, in screen units */
static struct { int on, kind; SDL_FingerID id; float x0, y0; } fing[8];
static int typing;                                      /* the keyboard writes text just now */
static char typed[128];
static int type_max = 120;
static void type_add(const char *s) { size_t n = strlen(typed); while (*s && (int)n < type_max) { if ((u8)*s >= 32 && (u8)*s < 127) typed[n++] = *s; s++; } typed[n] = 0; }
static int type_done;
enum { PB_RIDE = 20 };                                  /* the button that calls your vesperwing: no controller has it */
typedef struct { int b, x, y, r; const char *s; } Pad;
static const char *pad_says(int b, const char *s);     /* what a button does just now */
static int pads(Pad *p) {
    int w = eg.w, h = eg.h;
    Pad a[] = {{EB_A, w - 52, h - 112, 36, "A"}, {EB_B, w - 118, h - 62, 32, "B"}, {EB_X, w - 122, h - 146, 28, "X"}, {EB_Y, w - 46, h - 190, 26, "Rest"}, {EB_R, w - 36, 208, 26, "Aim"}, {EB_START, w - 40, 92, 26, "Menu"}, {EB_SELECT, w - 40, 150, 26, "Chat"}, {PB_RIDE, w - 104, 262, 24, "Ride"}};
    /* held upright: one bow of buttons around each thumb */
    Pad u[] = {{EB_A, w - 70, h - 150, 44, "A"}, {EB_B, w - 158, h - 84, 34, "B"}, {EB_X, w - 166, h - 182, 32, "X"}, {EB_Y, w - 58, h - 250, 30, "Rest"}, {EB_R, w - 138, h - 262, 28, "Aim"}, {EB_START, w - 230, h - 68, 27, "Menu"}, {EB_SELECT, w - 292, h - 68, 27, "Chat"}, {PB_RIDE, 42, h - 262, 28, "Ride"}};
    int n = LEN(a);
    memcpy(p, upright ? u : a, sizeof a);
    for (int i = 0; i < n; i++) p[i].s = pad_says(p[i].b, p[i].s);
    int k = 0;                                           /* those with nothing to do just now aren't there */
    for (int i = 0; i < n; i++) if (p[i].s && p[i].s[0]) p[k++] = p[i];
    return k;
}
static int stick_on;
static int menu_open(void);
static int quick_key = -1;                              /* one of the keys 3 to 0, or of the row on a touch screen */
static int quick_touch(float x, float y);
static int list_at = -9, list_moved;                     /* the frame a list was last on screen: a finger may push it, so it counts as a tap only when it lifts */
static float list_drag;
static int pad_ride;                                   /* it was pressed */

static int refit;                                       /* the device was turned, or the window has another size */
static int on_input(const SDL_Event *e) {
    if (e->type == SDL_WINDOWEVENT && e->window.event == SDL_WINDOWEVENT_SIZE_CHANGED) refit = 1;
    if (e->type == SDL_RENDER_TARGETS_RESET) refit = 1;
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
                for (int k = 0; k < n; k++) if (hypotf(x - p[k].x, y - p[k].y) < p[k].r + 8) { eg_touch_down |= 1u << p[k].b; fing[i].kind = 100 + p[k].b; if (p[k].b == PB_RIDE) pad_ride = 1; return 1; }
                if ((quick_key = quick_touch(x, y)) >= 0) { fing[i].kind = 99; return 1; }
                if (x < eg.w * 0.42f && (upright ? y > eg.h - 300 : y > eg.h * 0.4f)) { fing[i].kind = 1; return 1; }
            }
            if (eg.frame - list_at < 3) { fing[i].kind = 3; list_moved = 0; return 1; }
            fing[i].kind = 2;
            tap_x = (int)x; tap_y = (int)y; taps++;
            return 1;
        }
        while (i < 8 && !(fing[i].on && fing[i].id == e->tfinger.fingerId)) i++;
        if (i == 8) return 1;
        if (e->type == SDL_FINGERUP) {
            if (fing[i].kind == 3 && !list_moved) { tap_x = (int)fing[i].x0; tap_y = (int)fing[i].y0; taps++; }
            if (fing[i].kind >= 100) eg_touch_down &= ~(1u << (fing[i].kind - 100));
            if (fing[i].kind == 1) { eg_touch_x = eg_touch_y = 0; stick_on = 0; }
            fing[i].on = 0;
        } else if (fing[i].kind == 3) {
            if (list_moved || fabsf(y - fing[i].y0) > 14) { list_moved = 1; list_drag += y - fing[i].y0; fing[i].y0 = y; }
        } else if (fing[i].kind == 2) { turn_drag += (fing[i].x0 - x) / eg.w; fing[i].x0 = x;
        } else if (fing[i].kind == 1) {
            float dx = (x - fing[i].x0) / 46, dy = (y - fing[i].y0) / 46, l = hypotf(dx, dy);
            if (l > 1) { dx /= l; dy /= l; }
            eg_touch_x = l < 0.25f ? 0 : dx; eg_touch_y = l < 0.25f ? 0 : dy; stick_on = 1;
        }
        return 1;
    }
    if (e->type == SDL_MOUSEBUTTONDOWN && e->button.which != SDL_TOUCH_MOUSEID && e->button.button == SDL_BUTTON_LEFT) { tap_x = e->button.x; tap_y = e->button.y; taps++; return 1; }
    if (e->type == SDL_MOUSEMOTION && e->motion.which != SDL_TOUCH_MOUSEID && e->motion.state & SDL_BUTTON_LMASK) turn_drag -= (float)e->motion.xrel / eg.w;
    if (e->type == SDL_MOUSEMOTION) { static int shown; if (!shown && !touch_on) { shown = 1; SDL_ShowCursor(SDL_ENABLE); } return 1; }
    if (e->type == SDL_MOUSEWHEEL) { list_drag += e->wheel.y * 40; return 1; }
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
    if (e->type == SDL_KEYDOWN && !e->key.repeat && !menu_open() && ((e->key.keysym.sym >= SDLK_3 && e->key.keysym.sym <= SDLK_9) || e->key.keysym.sym == SDLK_0)) { quick_key = e->key.keysym.sym == SDLK_0 ? 7 : e->key.keysym.sym - SDLK_3; return 1; }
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
static int quiet_keys;                                  /* the buttons mean something else just now */
static SDL_Rect slab_at = {0, 540, 480, 0};               /* where the last list was: whoever talks stands on its edge */
static int sheet_up;                                    /* room to leave under it */
static void to_sheet(int *x, int *y, int *w, int h) {   /* held upright, windows rise from the bottom, where the thumbs are */
    if (upright) { *x = 8; *w = eg.w - 16; *y = eg.h - 10 - sheet_up - h; }
    slab_at = (SDL_Rect){*x, *y, *w, h};
}
static int choose(int x, int y, int w, int h, const char *title) {
    int lh = touch_on ? upright ? 42 : 36 : 28, foot = 0, ty = (lh - 28) / 2;
    if (upright) w = eg.w - 16;
    for (int i = 0; i < nrows; i++) if (rows[i].help) { int k = wrap(eg.f_small, rows[i].help, 0, 0, w - 28, INK, 0); if (k > foot) foot = k; }
    if (foot) foot += 12;
    if (upright) h = clampi(40 + foot + nrows * lh, 120, eg.h * 62 / 100); else if (touch_on) h = clampi(40 + foot + nrows * lh, h, eg.h - 34 - sheet_up - y > h ? eg.h - 34 - sheet_up - y : h);
    to_sheet(&x, &y, &w, h);
    list_at = eg.frame;
    int vis = (h - 38 - foot) / lh, got = -1;
    if (sel >= nrows) sel = nrows - 1;
    if (sel < 0) sel = 0;
    if (nrows) {
        if (eg_pressed(EB_DOWN)) { sel = (sel + 1) % nrows; snd_move(); }
        if (eg_pressed(EB_UP)) { sel = (sel + nrows - 1) % nrows; snd_move(); }
        if (nrows > vis) { if (eg_pressed(EB_R)) { sel = clampi(sel + vis, 0, nrows - 1); snd_move(); } if (eg_pressed(EB_L)) { sel = clampi(sel - vis, 0, nrows - 1); snd_move(); } }
    }
    while (fabsf(list_drag) >= lh) {                     /* pushed by a finger or a wheel: what is chosen stays in sight */
        int d = list_drag > 0 ? -1 : 1;
        list_drag += d * lh;
        if (top + d >= 0 && top + d + vis <= nrows) { top += d; sel = clampi(sel, top, top + vis - 1); }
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
        ry += ty;
        if (rows[i].icon) { SDL_Rect d = {tx - 4, ry - 1, 24, 24}; SDL_RenderCopy(eg.ren, icon_tex[rows[i].icon], NULL, &d); tx += 26; }
        eg_text(eg.f_small, rows[i].s, tx, ry + 1, rows[i].off ? FAINT : i == sel ? RGB(255, 255, 255) : INK, 0);
        if (rows[i].r[0]) eg_text(eg.f_small, rows[i].r, x + w - 16, ry + 1, rows[i].off ? FAINT : GOLD, 2);
    }
    if (top > 0) eg_text(eg.f_tiny, "\xe2\x96\xb2", x + w / 2, y + 26, GOLD, 1);
    if (top + vis < nrows) eg_text(eg.f_tiny, "\xe2\x96\xbc", x + w / 2, y + 32 + vis * lh, GOLD, 1);
    if (foot && nrows && rows[sel].help) { eg_rect(x + 10, y + h - foot - 2, w - 20, 1, RGB(110, 84, 74)); wrap(eg.f_small, rows[sel].help, x + 14, y + h - foot + 4, w - 28, SOFT, 1); }
    if (touch_on) { eg_rect(x + w - 46, y + 2, 44, 26, RGBA(150, 70, 60, 220)); eg_text(eg.f_small, "X", x + w - 24, y + 4, INK, 1); }
    if (touch_on && tapped(x + w - 60, y - 14, 66, 48)) got = -2;
    if (!quiet_keys && eg_ok() && nrows) got = sel;
    if (!quiet_keys && eg_back()) got = -2;
    if (tap_x >= 0) { if (!touch_on || (tap_x >= x && tap_x < x + w && tap_y >= y && tap_y < y + h)) tap_x = -1; else { tap_x = -1; got = -2; } }
    if (got >= 0 && rows[got].off) { snd_no(); got = -1; } else if (got >= 0) snd_ok(); else if (got == -2) snd_back();
    return got;
}

/* ---------- pictures in the world ---------- */
static SDL_Texture *big_tex;
static int big_k;
typedef struct { float x, y, gx, gy, t; char s[20]; Col c; int big; } Pop;
static Pop pops[32];
static int pop_at;
static void pop(int e, const char *s, Col c, int big) { View *v = &V[e]; pops[pop_at++ % LEN(pops)] = (Pop){v->x + (eg_rand() - 0.5f) * 14, v->y - (v->type == E_MOB ? fminf(TALL[v->kind], 60) : 36), v->x, v->y, 0, "", c, big}; snprintf(pops[(pop_at - 1) % LEN(pops)].s, sizeof pops[0].s, "%s", s); }
static float banner_t, screen_flash;
static u32 flash_col;
static char banner[64], banner2[64];
static float fight_t;
static int boss_t;
static float fight_len, win_t;                          /* how long this fight has gone on; a kill, soon to be a victory */
static int win_big;
static void line_off(void);
static void on_warp(float dx, float dy) {
    Puppet keep = my_ent >= 0 ? P[my_ent] : (Puppet){0};
    int up = my_ent >= 0 && V[my_ent].fly && !V[my_ent].perch && keep.high > 0 && !indoors(my_zone);
    int home = my_room();
    static int was;
    banner_t = 2.6f; snprintf(banner, sizeof banner, "%s", home >= 0 ? HOMES[home].name : ZONE_NAMES[my_zone]); banner2[0] = 0;
    static int high;                                    /* (we were up at a lamp) */
    if (home >= 0) my_dir = was != Z_ROOMS && !high; else if (was == Z_ROOMS) my_dir = 0;      /* in at the door, and out of it, or off the stairs */
    else for (int i = 0; i < ZN[was].nex; i++) {        /* by road or gate: looking the way it leads */
        const Exit *q = &ZN[was].ex[i];
        if (q->to != my_zone || hypotf(q->tx * TILE + 8 - my_x, q->ty * TILE + 8 - my_y) > 40) continue;
        int s = way_side(&ZN[was], q);
        my_dir = s < 0 ? 1 : (int[]){2, 3, 1, 0}[s];
    }
    int from = was;
    was = my_zone; high = my_ent >= 0 && V[my_ent].perch;
    for (int i = 0; i < MAXENT; i++) if (V[i].type == E_MOB) V[i].type = 0;
    stage_clear(); line_off();
    if (!up) { scene_off(); return; }
    /* flown over the border: on we go, as high as we were and looking the same way */
    V[my_ent].zone = (u8)my_zone; V[my_ent].x = my_x; V[my_ent].y = my_y;
    P[my_ent] = keep; P[my_ent].px += dx; P[my_ent].py += dy;
    if (vista[from].on && vista[my_zone].on) { dx = (vista[from].wx - vista[my_zone].wx) * TILE; dy = (vista[from].wy - vista[my_zone].wy) * TILE; }      /* the eye stays where it was in the world, and glides after us */
    bc.x += dx; bc.y += dy;
    if (bc.on && !snowy(my_zone) && !snowy(from)) vista_melt = 1;
}
static int mine_dead(void) { return my_ent >= 0 && V[my_ent].flags & EF_DEAD; }
static int row_v[80];
static void shadow(float x, float y, int w);
#include "work.h"
static void light_up(u32 c, float a) { flash_col = c; if (a > screen_flash) screen_flash = a; }
/* a blow, spell or cure reaches the one it was meant for */
static void touch_down(const Later *q) {
    int src = q->src, dst = q->dst, v = q->v, act = q->act, ev = q->ev;
    View *d = &V[dst], *s = &V[src];
    Puppet *p = &P[dst];
    char t[20];
    snprintf(t, sizeof t, "%d", v);
    if (!d->type || d->zone != my_zone) return;
    int mine = src == my_ent || dst == my_ent, party = d->type == E_PLAYER || d->type == E_COMP, mob = s->type == E_MOB;
    float vol = mine ? 1 : 0.45f, x = d->x, y = d->y, cy = y - chest(dst), way = src == dst ? 0 : atan2f(d->y - s->y, d->x - s->x), dir = way, pan = clampf((x - cam_x - VWw / 2.0f) / VWw, -0.5f, 0.5f), big = d->type == E_MOB ? clampf(MOBS[d->kind].radius / 11.0f, 0.9f, 1.9f) : 1;
    u32 white = PX(255, 255, 255);
    stand(x, y);
    if (bc.on) { float ax, ay, bx, by; cam_see(s->x, s->y, 0, &ax, &ay, NULL); cam_see(x, y, 0, &bx, &by, NULL); if (src != dst) dir = atan2f(by - ay, bx - ax); pan = clampf((bx - VWw / 2.0f) / VWw, -0.5f, 0.5f); }
    switch (ev) {
    case -2: if (P[dst].an < 0) start_move(dst, AN_DODGE); break;
    case EV_HIT: case EV_CRIT: case EV_LINK: case EV_BURST: {
        if (ev == EV_LINK && v < 4 && v > 0) {
            snprintf(banner, sizeof banner, "%s!", LINKS[v]); snprintf(banner2, sizeof banner2, "%s spells burst", ELEMS[v]); banner_t = 1.8f;
            fx(F_LINK, x, cy, 0.75f, 0, 34 * big, elem_col(v), 0); burst(x, cy, 34, 110, 0.8f, elem_col(v), white, 2); light_up(elem_col(v), 0.35f);
            sfx(SX_LINK, 0.9f, pan, 0); shake = 0.25f; break;
        }
        if (ev == EV_BURST && v < 4) { fx(F_LINK, x, cy, 0.6f, 0, 46 * big, elem_col(v), 0); fx(F_RING, x, y, 0.6f, 0, 90, elem_col(v), 0); burst(x, cy, 50, 150, 0.9f, elem_col(v), white, 2); light_up(elem_col(v), 0.55f); sfx(SX_BURST, 1, pan, 0); shake = 0.4f; st_stop = 0.09f; break; }
        int art = act >= 0 && ACTS[act].kind == K_ART, spell = act >= 0 && ACTS[act].kind == K_SPELL, special = mob && P[src].an == AN_ART1;
        pop(dst, t, party ? RGB(255, 120, 104) : ev == EV_HIT ? RGB(255, 255, 255) : ev == EV_CRIT ? RGB(255, 220, 110) : RGB(130, 245, 230), ev != EV_HIT);
        d->flash = ev == EV_HIT ? 0.07f : 0.11f;
        if (P[dst].an < 0 || P[dst].an == AN_HURT || P[dst].an == AN_DODGE) if (!p->was && !(d->flags & EF_CAST) && !(d->type == E_MOB && is_boss(d->kind) && !art)) { if (d->type == E_MOB && src < MAXENT) p->side = side_to(s->x - x, s->y - y); start_move(dst, AN_HURT); }
        float back = art ? 5 : 2;
        if (d->type == E_MOB) { d->x += cosf(way) * back / big; d->y += sinf(way) * back / big; }
        /* what it looks and sounds like depends on who struck, and with what */
        if (ev == EV_LINK || ev == EV_BURST) { fx(F_STAR, x, cy, 0.3f, eg_rand() * 3, 26 * big, white, 0); sfx(SX_CRUSH, 0.6f * vol, pan, 0); }
        else if (spell) { spray(x, cy, dir, 8, 90, 0.4f, elem_col(ACTS[act].elem), white); }
        else if (mob) {
            u32 c = s->kind == M_WISP ? PX(110, 200, 255) : s->kind == M_BONES ? PX(120, 250, 220) : s->kind == M_WARDEN || s->kind == M_KING ? PX(255, 160, 70) : s->kind == M_STONE ? PX(120, 236, 210) : s->kind == M_BELL ? PX(224, 140, 255) : s->kind >= M_FOX ? PX(150, 220, 255) : PX(255, 110, 80);
            if (is_boss(s->kind)) { fx(F_CRACK, x, y, 1.6f, 0, special ? 60 : 36, c, 0); fx(F_RING, x, y, 0.45f, 0, 52, c, 0); fx(F_STAR, x, cy, 0.26f, dir, 30, c, 0); shake = 0.3f; sfx(SX_CRUSH, vol, pan, 0); if (s->kind == M_KING) sfx(SX_QUAKE, 0.5f * vol, pan, 0); else if (s->kind == M_CREDITOR) sfx(SX_FROST, 0.8f * vol, pan, 0); else if (!special) sfx(SX_BELL, 0.35f, pan, 0); }
            else if (s->kind == M_WISP || s->kind == M_BONES || s->kind == M_BELL || s->kind == M_LAMPLESS) { fx(F_STAR, x, cy, 0.28f, eg_rand() * 3, special ? 30 : 20, c, 0); if (special) fx(F_RING, x, y, 0.5f, 0, 44, c, 0); sfx(special ? SX_FROST : SX_HURT, 0.7f * vol, pan, 0); }
            else if (s->kind == M_BAT || s->kind == M_HOPPER || s->kind == M_KITE || s->kind == M_CRAB || s->kind == M_FOX) { fx(F_CLAW, x, cy, 0.3f, dir, special ? 22 : 15, c, 0); sfx(SX_CUT, 0.6f * vol, pan, 0); }
            else { fx(F_STAR, x, cy, 0.24f, dir, special ? 30 : 20, c, 0); if (special) fx(F_RING, x, y, 0.4f, 0, 40, c, 0); sfx(SX_CRUSH, (special ? 0.9f : 0.6f) * vol, pan, 0); }
            spray(x, cy, dir, special ? 16 : 7, 110, 0.4f, PX(255, 170, 120), white);
            if (special) { shake = fmaxf(shake, 0.25f); if (party && dst == my_ent) light_up(PX(255, 60, 40), 0.3f); }
        } else if (!art) {                              /* a common blow */
            u32 c = s->kind == J_KINDLER ? PX(255, 150, 70) : s->kind == J_MENDER ? PX(130, 240, 220) : s->kind == J_DUELIST ? PX(255, 110, 120) : s->kind == J_RED ? PX(255, 150, 175) : PX(130, 180, 255);
            if (s->kind == J_STRIDER) { fx(F_STAB, x, cy, 0.2f, dir, 15, c, 0); sfx(SX_ARROW, 0.7f * vol, pan, 0); }
            else if (s->kind == J_RED) { fx(F_STAB, x, cy, 0.24f, dir, 26, c, 0); sfx(SX_PIERCE, 0.6f * vol, pan, 0); }
            else if (s->kind == J_VANGUARD || s->kind == J_DUELIST) { fx(F_SLASH, x, cy, 0.24f, dir, (s->kind == J_DUELIST ? 19 : 23) * big, c, 0); sfx(SX_CUT, 0.75f * vol, pan, 0); }
            else sfx(SX_HURT, 0.7f * vol, pan, 0);
            fx(F_STAR, x, cy, 0.18f, eg_rand() * 3, (ev == EV_CRIT ? 26 : 16) * big, c, 0);
            spray(x, cy, dir, ev == EV_CRIT ? 16 : 8, 120, 0.4f, PX(255, 230, 170), white);
            if (ev == EV_CRIT) sfx(SX_CRUSH, 0.6f * vol, pan, 0);
        }
        if (art || special || ev == EV_CRIT) { if (mine) st_stop = art ? 0.085f : 0.06f; shake = fmaxf(shake, mine ? 0.2f : 0.08f); }
        if (dst == my_ent) { eg_rumble(0.4f, 0.3f, 70); if (ev == EV_CRIT) shake = 0.25f; }
        if (mine) fight_t = 5;
        if (src < MAXENT && ((mob && is_great(s->kind)) || (d->type == E_MOB && is_great(d->kind)))) boss_t = 5;
        break; }
    case EV_MISS: pop(dst, "miss", RGB(190, 190, 200), 0); sfx(SX_MISS, 0.5f * vol, pan, 0); break;
    case EV_HEAL:
        if (v > 0) pop(dst, t, RGB(140, 240, 150), 0);
        for (int i = 0; i < 10; i++) spark(x + (eg_rand() - 0.5f) * 20, y - eg_rand() * 20, 0, -26 - eg_rand() * 20, 0.8f, PX(170, 255, 180), 1);
        if (act < 0 && src != dst) fx(F_BEAM, x, y, 0.7f, 0, 13, PX(140, 255, 170), 0);
        sfx(SX_HEAL, (src == dst ? 0.35f : 0.8f) * vol, pan, 0); break;
    case EV_FOUND:
        if (dst == my_ent && v >= 0 && v < NSIGHTS) { snprintf(banner, sizeof banner, "%s", SIGHTS[v].name); snprintf(banner2, sizeof banner2, "You found a hidden place"); banner_t = 3.2f; stinger(ST_LEVEL); }
        break;
    case EV_LEVEL:
        if (dst == my_ent) { snprintf(banner, sizeof banner, "Level %d", v); snprintf(banner2, sizeof banner2, "%s", JOBS[clampi(d->kind, 0, NJOBS - 1)].name); banner_t = 2.6f; stinger(ST_LEVEL); light_up(PX(255, 230, 150), 0.4f); }
        fx(F_BEAM, x, y, 1.5f, 0, 22, PX(255, 210, 110), 0); fx(F_RING, x, y, 0.9f, 0, 70, PX(255, 220, 120), 0); fx(F_RING, x, y, 0.9f, 0, 50, white, 0.2f); burst(x, y - 16, 50, 100, 1.1f, PX(255, 220, 120), white, 2);
        if (P[dst].an < 0) start_move(dst, AN_CHEER);
        break;
    case EV_DIE:
        if (d->type == E_MOB) { if (fight_t > 0 && !(mine_dead())) { win_t = 0.75f; win_big |= is_great(d->kind); } sfx(SX_DIE, 0.7f, pan, 0); burst(x, cy, 16, 60, 0.6f, PX(220, 200, 240), PX(120, 90, 150), 2); fx(F_PUFF, x, y, 0.9f, 0, 16 * big, PX(150, 130, 190), 0.35f); if (d->kind == M_WARDEN) { for (int i = 0; i < 5; i++) fx(F_LINK, x + (eg_rand() - 0.5f) * 50, cy + (eg_rand() - 0.5f) * 50, 0.6f, 0, 26, PX(255, 170, 90), i * 0.16f); shake = 0.8f; st_stop = 0.2f; light_up(white, 0.7f); } }
        else { sfx(SX_FALL, vol, pan, 0); fx(F_RING, x, y, 0.5f, 0, 34, PX(255, 110, 90), 0); }
        if (dst == my_ent) { eg_rumble(1, 1, 400); light_up(PX(255, 40, 30), 0.5f); stinger(ST_LOST); fight_t = 0; }
        break;
    case EV_READY: if (dst == my_ent) { sfx(SX_READY, 0.8f, 0, 0); fx(F_RING, x, y, 0.5f, 0, 30, PX(255, 200, 90), 0); } break;
    case EV_FX: {
        if (act < 0 || act >= NACTS) break;
        const Act *A = &ACTS[act];
        u32 ec = elem_col(A->elem);
        switch (act) {
        case A_BASH: fx(F_STAR, x, cy, 0.34f, 0.3f, 38 * big, PX(130, 180, 255), 0); fx(F_RING, x, cy, 0.35f, 0, 46 * big, PX(150, 200, 255), 0); sfx(SX_CLANG, vol, pan, 0); break;
        case A_RALLY: fx(F_SLASH, x, cy, 0.36f, dir, 40 * big, PX(255, 190, 80), 0)->seed |= 1; fx(F_RING, x, y, 0.4f, 0, 48, PX(255, 200, 100), 0); sfx(SX_CUT, vol, pan, 0); sfx(SX_CLANG, 0.4f * vol, pan, 0); break;
        case A_BREAK: fx(F_CRACK, x, y, 2.2f, 0, 60 * big, 0, 0); fx(F_STAR, x, y - 6, 0.3f, 0, 42 * big, PX(255, 160, 60), 0); fx(F_RING, x, y, 0.55f, 0, 84, PX(255, 200, 120), 0); fx(F_PUFF, x, y, 0.8f, 0, 34, PX(170, 140, 110), 0); burst(x, y, 30, 130, 0.7f, PX(190, 160, 130), PX(120, 96, 84), 2); sfx(SX_QUAKE, vol, pan, 0); shake = 0.45f; break;
        case A_FANG: fx(F_SLASH, x, cy, 0.3f, dir - 0.7f, 28 * big, PX(255, 90, 110), 0)->seed |= 1; fx(F_SLASH, x, cy, 0.3f, dir + 0.7f, 28 * big, PX(255, 90, 110), 0.07f)->seed &= ~1u; sfx(SX_CUT, vol, pan, 0); sfx(SX_CUT, vol, pan, 0.07f); break;
        case A_HEEL: fx(F_STAB, x, cy - 6, 0.3f, 1.57f, 30, PX(255, 150, 90), 0); fx(F_CRACK, x, y, 1.4f, 0, 36, 0, 0); fx(F_RING, x, y, 0.45f, 0, 60, PX(255, 170, 110), 0); sfx(SX_CRUSH, vol, pan, 0); shake = 0.3f; break;
        case A_WALTZ: for (int i = 0; i < 6; i++) { fx(F_SLASH, x + (eg_rand() - 0.5f) * 10, cy + (eg_rand() - 0.5f) * 10, 0.3f, dir + i * 1.05f, (22 + i * 4) * big, i & 1 ? PX(255, 60, 90) : PX(255, 150, 170), i * 0.05f); sfx(SX_CUT, 0.7f * vol, pan, i * 0.05f); } fx(F_LINK, x, cy, 0.5f, 0, 32 * big, PX(255, 80, 110), 0.3f); for (int i = 0; i < 26; i++) spark(x + (eg_rand() - 0.5f) * 40, cy + (eg_rand() - 0.5f) * 30, (eg_rand() - 0.5f) * 70, -20 - eg_rand() * 40, 1.1f, i & 1 ? PX(255, 90, 110) : PX(255, 170, 180), 2); break;
        case A_THRUST: fx(F_STAB, x, cy, 0.3f, dir, 34, PX(120, 240, 210), 0); fx(F_RING, x, cy, 0.3f, 0, 30, PX(150, 255, 220), 0); sfx(SX_PIERCE, vol, pan, 0); break;
        case A_TAP: fx(F_STAB, x, cy, 0.3f, dir, 28, PX(250, 230, 110), 0); fx(F_STAR, x, cy, 0.35f, 0.4f, 32, PX(255, 240, 120), 0); sfx(SX_PIERCE, 0.7f * vol, pan, 0); sfx(SX_STORM, 0.35f * vol, pan, 0); break;
        case A_LONG: fx(F_STAB, x, cy, 0.36f, dir, 46, PX(255, 210, 110), 0); fx(F_RING, x, cy, 0.35f, 0, 36, PX(255, 220, 140), 0); sfx(SX_PIERCE, vol, pan, 0); break;
        case A_PIN: fx(F_STAB, x, cy, 0.3f, dir, 30, PX(120, 230, 160), 0); fx(F_RING, x, y, 0.6f, 0, 32, PX(120, 230, 160), 0); sfx(SX_ARROW, vol, pan, 0); break;
        case A_STAR: fx(F_RAIN, x, y, 1.0f, 0, 34 * big, PX(170, 190, 255), 0); for (int i = 0; i < 6; i++) sfx(SX_ARROW, 0.6f * vol, pan, 0.18f + i * 0.09f); break;
        case A_LUNGE: fx(F_STAB, x, cy, 0.34f, dir, 44, PX(255, 90, 120), 0); fx(F_STAB, x, cy, 0.24f, dir, 30, white, 0.03f); fx(F_RING, x, cy, 0.32f, 0, 32, PX(255, 160, 180), 0); sfx(SX_PIERCE, vol, pan, 0); break;
        case A_THORNS: fx(F_SLASH, x, cy, 0.32f, dir + 0.8f, 32 * big, PX(255, 70, 110), 0)->seed |= 1; fx(F_SLASH, x, cy, 0.32f, dir - 0.8f, 32 * big, PX(255, 200, 210), 0.02f)->seed &= ~1u; fx(F_STAR, x, cy, 0.3f, 0.6f, 34 * big, PX(255, 120, 150), 0.04f); sfx(SX_CUT, vol, pan, 0); sfx(SX_PIERCE, 0.6f * vol, pan, 0.03f); break;
        case A_ROSE:
            for (int i = 0; i < 9; i++) { fx(F_STAB, x + (eg_rand() - 0.5f) * 26 * big, cy + (eg_rand() - 0.5f) * 26 * big, 0.26f, dir + (eg_rand() - 0.5f) * 0.5f, 26 + i * 2, i & 1 ? PX(255, 80, 110) : PX(255, 210, 220), i * 0.035f); if (i % 2 == 0) sfx(SX_PIERCE, 0.6f * vol, pan, i * 0.035f); }
            fx(F_LINK, x, cy, 0.6f, 0, 36 * big, PX(255, 90, 130), 0.3f); fx(F_RING, x, y, 0.5f, 0, 70, PX(255, 110, 140), 0.3f);
            for (int i = 0; i < 34; i++) spark(x + (eg_rand() - 0.5f) * 50, cy - eg_rand() * 26, (eg_rand() - 0.5f) * 60, -10 - eg_rand() * 40, 1.5f, i & 1 ? PX(230, 40, 80) : PX(255, 150, 170), i % 3 ? 2 : 1);
            shake = 0.3f; break;
        default:
            if (A->kind == K_SPELL) {
                float k = act == A_EMBER2 || act == A_FROST2 ? 1.45f : 1;
                if (A->fx == FX_DMG && A->elem == EL_FIRE) { fx(F_FLAMES, x, y + 2, 0.95f, 0, 15 * big * k, ec, 0); fx(F_RING, x, y, 0.4f, 0, 46 * k, PX(255, 140, 60), 0); fx(F_FLASH, x, cy, 0.3f, 0, 60 * k, PX(255, 150, 60), 0); sfx(SX_FIRE, vol, pan, 0); light_up(PX(255, 120, 40), 0.18f * k); }
                else if (A->fx == FX_DMG && A->elem == EL_FROST) { fx(F_ICE, x, y + 3, 0.95f, 0, 15 * big * k, ec, 0); fx(F_RING, x, y, 0.4f, 0, 46 * k, ec, 0); burst(x, cy, 20, 90, 0.8f, ec, white, 1); sfx(SX_FROST, vol, pan, 0); }
                else if (A->fx == FX_DMG && A->elem == EL_STORM) { fx(F_BOLT, x, y - 4, 0.55f, 0, 18 * big * k, ec, 0); fx(F_CRACK, x, y, 1.1f, 0, 26, 0, 0); burst(x, y - 6, 26, 130, 0.5f, ec, white, 1); sfx(SX_STORM, vol, pan, 0); light_up(PX(230, 230, 255), 0.4f); shake = 0.2f; }
                else if (A->fx == FX_THIN) { for (int i = 0; i < 26; i++) { float a = i * 0.7f; spark(x + cosf(a) * 26, cy + sinf(a) * 18, -cosf(a) * 46, -sinf(a) * 30, 0.8f, i & 1 ? PX(255, 246, 190) : PX(200, 220, 255), 1); } fx(F_LINK, x, cy, 0.5f, 0, 22 * big, PX(255, 240, 180), 0); sfx(SX_WARD, 0.7f * vol, pan, 0); }
                else if (A->fx == FX_DULL) { fx(F_SLASH, x, cy, 0.5f, 1.57f, 26 * big, PX(130, 120, 200), 0); for (int i = 0; i < 2; i++) fx(F_RING, x, cy, 0.6f, 0, 34 * big, PX(150, 130, 220), i * 0.16f); sfx(SX_MIRE, vol, pan, 0); }
                else if (A->fx == FX_SLEEP) { fx(F_BEAM, x, y, 1.2f, 0, 18 * big, PX(150, 140, 240), 0); for (int i = 0; i < 20; i++) spark(x + (eg_rand() - 0.5f) * 44, cy - 20 - eg_rand() * 20, (eg_rand() - 0.5f) * 10, 16, 1.4f, i & 1 ? PX(190, 180, 255) : PX(255, 240, 200), 1); sfx(SX_FROST, 0.5f * vol, pan, 0); }
                else if (A->fx == FX_SLOW) { for (int i = 0; i < 3; i++) fx(F_RING, x, y, 0.7f, 0, 40, PX(120, 130, 220), i * 0.14f); sfx(SX_MIRE, vol, pan, 0); }
                else {
                    u32 c = A->fx == FX_WARD ? PX(120, 200, 255) : A->fx == FX_RAISE ? PX(255, 220, 130) : A->fx == FX_KEEN ? PX(255, 150, 70) : A->fx == FX_HASTE ? PX(255, 236, 120) : A->fx == FX_CLEAR ? PX(120, 170, 255) : PX(130, 255, 170);
                    for (int i = 0; i < MAXENT; i++) if (A->target == TG_PARTY ? (V[i].type == E_PLAYER || V[i].type == E_COMP) && V[i].zone == my_zone : i == dst) { stand(V[i].x, V[i].y); fx(F_BEAM, V[i].x, V[i].y, A->fx == FX_RAISE ? 1.6f : 1.0f, 0, 17, c, 0); fx(F_RING, V[i].x, V[i].y, 0.6f, 0, 40, c, 0); burst(V[i].x, V[i].y - 12, 16, 40, 1.0f, c, white, 1); }
                    sfx(A->fx == FX_WARD || A->fx == FX_KEEN || A->fx == FX_HASTE || A->fx == FX_CLEAR ? SX_WARD : SX_CURE, vol, pan, 0);
                }
            } else {
                u32 c = act == A_TAUNT ? PX(255, 90, 70) : act == A_BRACE ? PX(140, 180, 255) : act == A_QUICK ? PX(255, 230, 110) : act == A_AIM ? PX(140, 240, 170) : act == A_CHAIN ? PX(255, 90, 130) : PX(200, 170, 255);
                stand(s->x, s->y); fx(F_BEAM, s->x, s->y, 0.7f, 0, 14, c, 0); fx(F_RING, s->x, s->y, 0.5f, 0, act == A_TAUNT ? 80 : 40, c, 0); burst(s->x, s->y - 14, 14, 50, 0.6f, c, white, 1); sfx(SX_CHEER, 0.8f * vol, pan, 0);
                if (act == A_TAUNT && dst != src) fx(F_STAR, x, cy - 12, 0.4f, 0, 18, c, 0.1f);
            }
        }
        break; }
    case EV_XP: break;
    case EV_MOUNT:
        burst(x, y - 4, 16, 60, 0.6f, PX(222, 200, 160), PX(255, 226, 150), 1);
        if (v) sfx(SX_CALL, 0.7f * vol, pan, 0);
        if (v == 2) { sfx(SX_WARD, 0.6f * vol, pan, 0.1f); burst(x, y - 8, 26, 90, 0.9f, PX(255, 240, 190), PX(170, 225, 255), 1); }
        sfx(SX_HOOF, 0.6f * vol, pan, 0); sfx(SX_HOOF, 0.45f * vol, pan, 0.13f);
        break;
    case EV_PICK: case EV_MAKE: case EV_CATCH:
        if (P[dst].an < 0) start_move(dst, AN_CHEER);
        burst(x, y - 10, ev == EV_PICK ? 10 : 24, 50, 0.7f, ev == EV_CATCH ? PX(190, 226, 255) : ev == EV_PICK ? PX(190, 240, 150) : PX(255, 214, 120), white, 1);
        if (ev == EV_CATCH && dst == my_ent) { on_catch(clampi(v, 1, NITEMS - 1), q->act2); break; }
        if (ev == EV_MAKE && q->act2) { fx(F_BEAM, x, y, 0.9f, 0, 16, PX(255, 214, 120), 0); sfx(SX_WARD, 0.8f * vol, pan, 0); }
        sfx(ev == EV_MAKE ? SX_READY : SX_PLOP, 0.7f * vol, pan, 0); if (ev == EV_PICK) sfx(SX_HEAL, 0.4f * vol, pan, 0.05f);
        break;
    }
    stand_off();
}
static void glow(float x, float y, float r, u32 c, int a) {
    SDL_FRect d = {lx(x - r), ly(y - r), r * 2 * ln.k, r * 2 * ln.k};
    if (ln.k <= 0 || d.x > VWw || d.y > VWh || d.x + d.w < 0 || d.y + d.h < 0) return;
    SDL_SetTextureColorMod(glow_tex, (u8)cr(c), (u8)cg(c), (u8)cb(c)); SDL_SetTextureAlphaMod(glow_tex, (u8)a);
    SDL_RenderCopyF(eg.ren, glow_tex, NULL, &d);
}
typedef struct { float y; int kind, i; } Drawn;           /* kind 0 prop, 1 living, 2 townsperson, 3 a piece of cliff, 4 what grows on top, 5 a small plant, 6 something to pick up, 11 a small thing in the air, 12 to 14 a light; the rest are named where they are drawn */
static int drawn_cmp(const void *a, const void *b) { float d = ((const Drawn *)a)->y - ((const Drawn *)b)->y; return d < 0 ? -1 : d > 0; }
/* a living one, its feet at x, y; returns nothing drawn while it isn't painted yet */
static void draw_cel(const Cel *c, float x, float y, int flash, u32 tint, float alpha) {
    if (!c || alpha <= 0) return;
    float k = c->px1;
    SDL_FRect d = bc.on ? (SDL_FRect){lx(x) - c->ax * k * ln.k, ly(y) - c->ay * k * ln.k, c->w * k * ln.k, c->h * k * ln.k} : (SDL_FRect){floorf(x) - cam_x - c->ax * k, floorf(y) - cam_y - c->ay * k, c->w * k, c->h * k};
    if (ln.k <= 0 || d.x > VWw || d.y > VWh || d.x + d.w < 0 || d.y + d.h < 0) return;
    SDL_SetTextureAlphaMod(c->t, (u8)(255 * alpha)); SDL_SetTextureColorMod(c->t, (u8)cr(tint), (u8)cg(tint), (u8)cb(tint));
    SDL_RenderCopyF(eg.ren, smooth(c->t), NULL, &d);
    if (flash) { SDL_SetTextureBlendMode(c->t, SDL_BLENDMODE_ADD); SDL_SetTextureColorMod(c->t, 255, 235, 215); SDL_RenderCopyF(eg.ren, c->t, NULL, &d); SDL_SetTextureBlendMode(c->t, SDL_BLENDMODE_BLEND); }
    SDL_SetTextureColorMod(c->t, 255, 255, 255); SDL_SetTextureAlphaMod(c->t, 255);
}
/* something that stands about, as large as the lens has it now */
static SDL_Texture *prop_at(int kind, int var, float *w, float *h) {
    *w = prop_w[kind]; *h = prop_h[kind];
    float g = grown(kind);
    *w *= g; *h *= g;
    return smooth(prop_pic(my_zone, kind, var));
}
/* what of it hides those behind it: we look in under the leaves */
static float trunk_w(int kind, float w) { if (my_ent >= 0 && P[my_ent].high > 12 && tree_no(kind) >= 0) return w * 0.45f; return kind == PR_TREE ? 12 : kind == PR_WILLOW ? 60 : kind == PR_PINE ? 34 : w * 0.5f; }
/* up among the crowns, one that brushes past the camera would be all there is to see */
static float brushes(int kind, float dp) { return my_ent >= 0 && P[my_ent].high > 0 && tree_no(kind) >= 0 ? 1 - clampf(P[my_ent].high / 40, 0, 1) * (1 - clampf((dp - 130) / 90, 0, 1)) : 1; }
static void shadow(float x, float y, int w) {
    if (bc.on) { float k = ln.k; SDL_FRect d = {lx(x) - w * 0.5f * k, ly(y) - w * 0.13f * k, w * k, w * 0.26f * k}; if (k > 0) SDL_RenderCopyF(eg.ren, shadow_tex, NULL, &d); return; }
    SDL_Rect d = {(int)x - w / 2 - cam_x, (int)y - w / 5 - cam_y + 1, w, w * 2 / 5}; SDL_RenderCopy(eg.ren, shadow_tex, NULL, &d);
}
/* the colour of the light: day, dusk, night, or under the ground */
static u32 light_now(float *night) {
    if (halls(my_zone)) { *night = 0.8f; return hall_look(my_zone)->light; }
    int home = my_zone == Z_ROOMS;
    float t = daytime;                                   /* 0 midnight, 0.5 noon */
    static const struct { float t; u32 c; float n; } K[] = {{0, PX(86, 94, 160), 1}, {0.2f, PX(90, 98, 164), 1}, {0.27f, PX(236, 190, 178), 0.35f}, {0.34f, PX(255, 250, 240), 0}, {0.66f, PX(255, 252, 244), 0}, {0.74f, PX(255, 196, 150), 0.35f}, {0.82f, PX(120, 106, 170), 0.9f}, {1.01f, PX(86, 94, 160), 1}};
    int i = 0;
    while (i < LEN(K) - 2 && t >= K[i + 1].t) i++;
    float k = (t - K[i].t) / (K[i + 1].t - K[i].t);
    *night = K[i].n + (K[i + 1].n - K[i].n) * k;
    if (home) { float n = *night; *night = 0.45f + 0.4f * n; return mix(PX(255, 246, 232), PX(212, 178, 150), n); }      /* lamps and the fire: never dark in there */
    return mix(K[i].c, K[i + 1].c, k);
}
/* where it stands */
static void drawn_at(const Zone *z, const Drawn *d, float *x, float *y) {
    int i = d->i;
    switch (d->kind) {
    case 0: *x = z->pr[i].x; *y = z->pr[i].y; if (is_house(z->pr[i].kind)) *y += 2 - home_of(z->pr[i].kind)->D / 2.0f; break;
    case 1: *x = V[i].x + P[i].hx; *y = V[i].y + P[i].hy; break;
    case 2: *x = NPCS[i].x * TILE + 8; *y = NPCS[i].y * TILE + 12; break;
    case 3: *x = edges[my_zone][i].x * TILE + 8; *y = edges[my_zone][i].y * TILE + 8; break;
    case 4: *x = crowns[my_zone][i].x; *y = crowns[my_zone][i].y; break;
    case 5: *x = i % z->w * TILE + 8; *y = i / z->w * TILE + 8; break;
    case 6: *x = PICKS[i].x; *y = PICKS[i].y; break;
    case 7: *x = STALLS[i][0] * TILE + 8; *y = STALLS[i][1] * TILE + 12; break;
    case 12: *x = z->pr[i].x; *y = z->pr[i].y + 6; break;      /* (in front of its house) */
    case 13: *x = V[i].x + P[i].hx; *y = V[i].y + P[i].hy; break;
    case 14: *x = STALLS[i][0] * TILE + 8; *y = STALLS[i][1] * TILE + 12; break;
    case 11: *x = flies[i].x; *y = flies[i].y; break;
    case 8: if (rise.top) { int l = 1 << (i >> 24); *x = ((i & 4095) - 64 + l / 2.0f) * TILE; *y = ((i >> 12 & 4095) - 64 + l / 2.0f) * TILE; break; }
            *x = tops[my_zone][i].x * TILE + tops[my_zone][i].n * 8; *y = tops[my_zone][i].y * TILE + 8; break;
    case 15: { int o = i >> 20, k = (i & 0xfffff) - ZN[o].npr; *x = (vista[o].wx - vista[my_zone].wx) * TILE + (k < 0 ? ZN[o].pr[k + ZN[o].npr].x : crowns[o][k].x); *y = (vista[o].wy - vista[my_zone].wy) * TILE + (k < 0 ? ZN[o].pr[k + ZN[o].npr].y : crowns[o][k].y); break; }
    case 16: { int o = i >> 24; float h = (1 << (i >> 20 & 15)) / 2.0f; *x = (vista[o].wx - vista[my_zone].wx - RISE_OUT + ((i & 1023) + h) * VS) * TILE; *y = (vista[o].wy - vista[my_zone].wy - RISE_OUT + ((i >> 10 & 1023) + h) * VS) * TILE; break; }
    default: *x = ((i & 4095) - 500) * 72; *y = ((i >> 12) - 500) * 72;
    }
}
/* in the picture it stands quite beside what reaches from left to right: then only the distance counts */
static int beside(float x, float y, float left, float right) { float sx, sy, k = cam_see(x, y, 0, &sx, &sy, NULL); return k > 0 && (sx + 75 * k < left || sx - 75 * k > right); }
/* A house is too large to have one distance: what is behind it has to go before it in the list, and what is in front of it after. */
static void sort_houses(const Zone *z, Drawn *dr, int n) {
    static Drawn late[MAXPROPS + MAXENT + NNPCS + NSTALLS + 4096];
    int todo[24], m = 0;
    for (int i = 0; i < n && m < LEN(todo); i++) if (dr[i].kind == 0 && is_house(z->pr[dr[i].i].kind)) todo[m++] = dr[i].i;
    for (int q = 0; q < m; q++) {
        Plot pl = plot_of(&z->pr[todo[q]]);
        Drawn me_ = {0};
        int at = 0, lo, hi, k, l = 0;
        float x, y;
        while (at < n && !(dr[at].kind == 0 && dr[at].i == todo[q])) at++;
        if (at == n) continue;
        me_ = dr[at];
        float far1 = -1e9f, near1 = 1e9f, sx, sy, mid;  /* (what is wholly behind or before it lies right already, and the sheets of the haze lie in between) */
        if (haze + mist > 0 && cam_see((pl.x0 + pl.x1) / 2, (pl.y0 + pl.y1) / 2, 0, &sx, &sy, &mid) > 0) { float half = (fabsf(bc.s) * (pl.x1 - pl.x0) + fabsf(bc.c) * (pl.y1 - pl.y0)) / 2 * bc.cp + 30; far1 = -mid - half; near1 = -mid + half; }
        float left = 1e9f, right = -1e9f;
        for (int i = 0; i < 8 && far1 > -1e9f; i++) {
            if (cam_see(i & 1 ? pl.x0 : pl.x1, i & 2 ? pl.y0 : pl.y1, i & 4 ? 150 : 0, &sx, &sy, NULL) <= 0) { left = -1e9f; right = 1e9f; break; }
            left = fminf(left, sx); right = fmaxf(right, sx);
        }
#define BEFORE_(i) (dr[i].y < far1 || (dr[i].y <= near1 && (far1 > -1e9f && beside(x, y, left, right) ? dr[i].y < me_.y : before_house(&pl, x, y))))
        for (lo = 0; lo < at; lo++) { drawn_at(z, &dr[lo], &x, &y); if (!BEFORE_(lo)) break; }
        for (hi = n - 1; hi > at; hi--) { drawn_at(z, &dr[hi], &x, &y); if (BEFORE_(hi)) break; }
        k = lo;
        for (int i = lo; i <= hi; i++) if (i != at) { drawn_at(z, &dr[i], &x, &y); if (BEFORE_(i)) dr[k++] = dr[i]; else late[l++] = dr[i]; }
#undef BEFORE_
        dr[k++] = me_;
        memcpy(dr + k, late, sizeof(Drawn) * (size_t)l);
    }
}
/* near a border that can be flown across one goes through a cloud, thickest where the lands change: 0 to 1. In third-person
 * the next land already lies there to be seen, so only the way up to the snow, which stands above the clouds, has one. */
static float border_cloud(void) {
    float a = 0;
    if (my_ent < 0 || !V[my_ent].fly || P[my_ent].high <= 0 || V[my_ent].perch || indoors(my_zone)) return 0;
    for (int k = 0; k < 4; k++) if (border_way(&ZN[my_zone], k) && !(bc.on && !snowy(my_zone) && !snowy(border_way(&ZN[my_zone], k)->to))) a = fmaxf(a, clampf(1 - (border_dist(&ZN[my_zone], k, my_x, my_y) - BORDER_IN - 4) / 130, 0, 1));
    return glide(a) * clampf(P[my_ent].high / (bc.on ? HIGH_BEHIND : HIGH_ABOVE), 0, 1);
}
/* what gives light: kind 12 something that stands there, 13 one of the living, 14 a bird at the stable */
static int gives_light(const Zone *z, int kind, int i, float night) {
    int late = (int)(night * 150) > 4;
    if (kind == 13) { const View *e = &V[i]; return late && e->type && ((e->type == E_MOB && (e->kind == M_WISP || e->kind == M_BELL || e->kind == M_CRAB) && !(e->flags & EF_DEAD)) || (i < FIRSTMOB && e->ride && e->zone == my_zone)); }
    if (kind == 14) return late && my_zone == Z_TOWN;
    const Prop *p = &z->pr[i];
    switch (p->kind) {
    case PR_BEACON: case PR_TORCH: case PR_HEARTH: case PR_CANDLE: return 1;
    case PR_TABLE: return (p->var & 3) == 2;
    case PR_LAMP: case PR_WAYSTONE: case PR_TENT: case PR_MILL: case PR_LIGHT: return late;
    case PR_HOUSE: case PR_SHOP: case PR_INN: return late && !(bc.on && eye_y < p->y);
    case PR_MENHIR: return late && (p->var & 3) == 3;
    default: return 0;
    }
}
static void draw_light(const Zone *z, int kind, int i, float t, float night) {
    int la = (int)(night * 150);
    if (kind == 14) { lens_at(STALLS[i][0] * TILE + 8, STALLS[i][1] * TILE + 12); glow(STALLS[i][0] * TILE + 8, STALLS[i][1] * TILE - 34, 40, COATC[STALLS[i][2]][5] | 0xff000000u, la * 3 / 4); return; }
    if (kind == 13) {
        const View *e = &V[i];
        if (e->type == E_MOB) { lens_at(e->x, e->y); glow(e->x, e->y - 24, 38, e->kind == M_WISP ? PX(90, 180, 255) : e->kind == M_BELL ? PX(200, 120, 255) : PX(255, 200, 100), la); return; }
        float a = P[i].side * 0.785398f, x = e->x + sinf(a) * 14, y = e->y + cosf(a) * 6;      /* the lantern a bird wears */
        y -= lens_on(i, x, y);
        glow(x, y - 50, (bc.on ? 30 : 58) + 2 * sinf(t * 3 + i), COATC[(e->ride - 1) % NCOATS][5] | 0xff000000u, bc.on ? la / 3 : la);
        return;
    }
    Prop own = z->pr[i];
    const Prop *p = &own;
    float fl = 1 + 0.03f * sinf(t * 2.2f + i);
    if (bc.on && tower_kind(p->kind)) own.y -= (int)TOWER_R;
    lens_at(p->x, p->y);
    if (bc.on && ln.k <= 0) return;
    if (bc.on) ln.k *= grown(p->kind);
    switch (p->kind) {
    case PR_LAMP: glow(p->x, p->y - 32, 46 * fl, PX(255, 190, 100), la); break;
    case PR_HOUSE: case PR_SHOP: case PR_INN: { int o = p->kind == PR_INN ? 33 : 30; for (int f = 0; f < (bc.on ? 2 : 1); f++) { glow(p->x - o, p->y - 33 - f * 55, 34, PX(255, 180, 90), la * 3 / 4); glow(p->x + o, p->y - 33 - f * 55, 34, PX(255, 180, 90), la * 3 / 4); } break; }
    case PR_WAYSTONE: glow(p->x, p->y - 18, 34 * fl, PX(90, 220, 220), la); break;
    case PR_TENT: case PR_MILL: glow(p->x, p->y - 18, 44, PX(255, 180, 90), la * 3 / 4); break;
    case PR_LIGHT: { float w = 0.5f + 0.5f * sinf(t * 1.1f); glow(p->x - 6, p->y - 211, 60 + 70 * w * w * w, PX(255, 230, 160), la); break; }
    case PR_MENHIR: glow(p->x, p->y - 22, 26 * fl, PX(90, 220, 190), la * 2 / 3); break;
    case PR_HEARTH: glow(p->x, p->y - (bc.on ? 14 : 24), (bc.on ? 58 : 70) + 3 * sinf(t * 9 + i) + 2 * sinf(t * 5.3f), PX(255, 150, 70), 70 + la / 2);
        if (!bc.on) for (int k = 0; k < 5; k++) { int h = 3 + (int)(6 * (0.5f + 0.5f * sinf(t * 10 + k * 2.3f + i))); lrect(p->x - 9 + k * 4, p->y - 20 - h, 2, h, k & 1 ? RGB(255, 226, 150) : RGB(255, 160, 70)); }
        break;
    case PR_CANDLE: glow(p->x, p->y - (bc.on ? 48 : 40), 34 * fl, PX(255, 196, 110), 50 + la / 2); break;
    case PR_TABLE: glow(p->x - 10, p->y - (bc.on ? 28 : 34), 26 * fl, PX(255, 196, 110), 40 + la / 2); break;
    case PR_BEACON: {
        int lv = my_zone == Z_FELL ? 3 : beacon_level(realm.sparks), up = bc.on ? 208 : 296;     /* seen from below, over the wall of the lamp room */
        int white = my_zone == Z_TOWN && me.story >= CHAPTER_TWO;       /* (since the last of the old hours) */
        int here = bc.on && mine()->perch && hypotf(p->x - my_x, p->y - my_y) < 80;
        if (here) { lens_up(p->x, p->y, PERCH_HIGH + 12); up = 0; }      /* we stand beside it */
        glow(p->x, p->y - (here ? 6 : bc.on ? 213 : 310), (here ? 30 : 60 + lv * 10) * (1 + 0.06f * sinf(t * 7)), white ? PX(206, 226, 255) : PX(255, 170, 80), 120 + (int)(night * 100));
        if (bc.on && bc.dist * bc.sp > 390 && !here) break;       /* from up there its roof hides the flame */
        for (int k = 0; k < 3 + lv; k++) { float a = t * 3 + k * 1.7f; int h = 6 + (int)(7 * (0.5f + 0.5f * sinf(a * 2.1f))); lrect(p->x - 9 + (int)(8 + 8 * sinf(a)), p->y - up - h, 4, h, white ? k & 1 ? RGB(255, 255, 255) : RGB(190, 214, 255) : k & 1 ? RGB(255, 236, 160) : RGB(255, 150, 60)); }
        break;
    }
    case PR_TORCH:
        if (abs(p->x - (int)my_x) > 280 || abs(p->y - (int)my_y) > (bc.on ? 280 : 200) || (SCENE && ln.k > bc.f / (bc.dist + 14))) return;
        for (int k = 0; k < 3; k++) { int h = 3 + (int)(3 * (0.5f + 0.5f * sinf(t * 11 + k * 2 + i))); lrect(p->x - 3 + k * 2, p->y - 19 - h, 2, h, k == 1 ? RGB(255, 236, 160) : RGB(255, 150, 60)); }
        glow(p->x, p->y - 22, 56 + 3 * sinf(t * 9 + i), PX(255, 160, 80), 100);
    }
}
/* the trees on the slopes stand where the slope is */
static float crown_h(const Crown *q) { float h = rise.top ? rise_px(q->x, q->y) : cliff_h(my_zone); return h > CLIFF ? CLIFF + (h - CLIFF) * (1 - rise_low) : h; }
/* the slopes that can be seen: in large pieces a long way off, in small ones close by and at the edges */
static int rise_list(Drawn *dr, int room) {
    int n = 0;
    float up = my_ent >= 0 ? clampf(P[my_ent].high / HIGH_BEHIND, 0, 1) : 0, sx, sy, dp;
    rise_low = 0.62f * up; vista_up = clampf((up - 0.1f) / 0.6f, 0, 1);
    for (int j = 0; j < rise.bh; j++) for (int i = 0; i < rise.bw; i++) {
        int f = rise.full[j * rise.bw + i], x = i * 8 - RISE_OUT, y = j * 8 - RISE_OUT;
        if (!f) continue;
        float cx = (x + 4) * TILE, cy = (y + 4) * TILE;
        if (fabsf(cx - my_x) > LAND_ALL || fabsf(cy - my_y) > LAND_ALL) continue;
        float dx = cx - bc.x, dy = cy - bc.y, d = bc.dist - (-dx * bc.s + dy * bc.c) * bc.cp;
        if (d < -90 || d > LAND_ALL || fabsf(dx * bc.c + dy * bc.s) > fmaxf(0, d + 90) * (VWw / 2.0f + fabsf(bc.sx)) / bc.f + 130) continue;
        int l = d > 1900 ? 3 : d > 850 ? 2 : 1;
        if (f == 1) l = d > 900;
        for (int q = 1 << l, b = 0; b < 8; b += q) for (int a = 0; a < 8; a += q) {
            int all = 1, whole = 0;
            if (f == 1) for (int k = 0; k < q * q; k++) { int o = rock_at(x + a + k % q, y + b + k / q); all &= o; whole |= o; }
            if (!all && !whole) continue;
            for (int k = 0; k < (all ? 1 : 4); k++) {   /* at the rim tile by tile */
                int s = all ? l : 0, X = x + a + (all ? 0 : k & 1), Y = y + b + (all ? 0 : k >> 1);
                if ((!all && !rock_at(X, Y)) || n >= room) continue;
                cam_see((X + (1 << s) / 2.0f) * TILE, (Y + (1 << s) / 2.0f) * TILE, 0, &sx, &sy, &dp);
                if (dp < 24) continue;
                if (vista_up >= 1 && vista_other(X + (1 << s) / 2, Y + (1 << s) / 2) >= 0) continue;      /* there the next land begins */
                dr[n++] = (Drawn){-dp - 6, 8, s << 24 | (Y + 64) << 12 | (X + 64)};
            }
        }
    }
    return n;
}
/* the lands about us, and our own mountains where they are too far off for small pieces */
static int vista_list(Drawn *dr, int room) {
    int n = 0;
    const Vista *w = &vista[my_zone];
    if (!w->on || !rise.top) return 0;
    for (int zone = 0; zone < NZONES; zone++) {
        const Vista *v = &vista[zone];
        int own = zone == my_zone;
        if (!v->on || (!own && (vista_up <= 0 || snowy(my_zone)))) continue;
        if (own && snowy(zone)) continue;
        int melt = own && vista_melt > 0;
        float ox = (v->wx - w->wx - RISE_OUT) * TILE, oy = (v->wy - w->wy - RISE_OUT) * TILE, sx, sy, dp;
        for (int j = 0; j < v->gh - 1; j += 16) for (int i = 0; i < v->gw - 1; i += 16) {
            const float S = VS * TILE;
            float dx = ox + (i + 8) * S - bc.x, dy = oy + (j + 8) * S - bc.y, d = bc.dist - (-dx * bc.s + dy * bc.c) * bc.cp;
            if (d < -370 || (own && !melt && d < LAND_ALL - 800) || fabsf(dx * bc.c + dy * bc.s) > fmaxf(0, d + 370) * (VWw / 2.0f + fabsf(bc.sx)) / bc.f + 380) continue;
            int l = d < 650 ? 0 : d < 1500 ? 1 : d < 3400 ? 2 : d < 8000 ? 3 : 4, q = 1 << l;
            for (int b = j; b < j + 16 && b < v->gh - 1; b += q) for (int a = i; a < i + 16 && a < v->gw - 1; a += q) {
                int hi = 0, not = 0, all = 0;
                for (int y = b; y < b + q && y < v->gh - 1; y++) for (int x = a; x < a + q && x < v->gw - 1; x++) { const short *h = &v->top[y * v->gw + x]; hi |= h[0] | h[1] | h[v->gw] | h[v->gw + 1]; not += v->not[y * v->gw + x]; all++; }
                if (n >= room || (own && !hi && !melt) || (not * 2 > all && (!own || vista_up >= 1))) continue;
                if (!own && !hi && (a * VS < RISE_OUT || b * VS < RISE_OUT || a * VS >= v->w - RISE_OUT || b * VS >= v->h - RISE_OUT) && zone != Z_SHORE) continue;
                if (cam_see(ox + (a + q / 2.0f) * S, oy + (b + q / 2.0f) * S, 0, &sx, &sy, &dp) <= 0 || (own && !melt && dp < LAND_ALL - 340)) continue;
                dr[n++] = (Drawn){-dp - (hi ? 7 : 30000), 16, VISTA_NO(zone, l, a, b)};      /* flat ground hides nothing: it goes before all that stands on it */
            }
        }
        if (own) continue;
        ox += RISE_OUT * TILE; oy += RISE_OUT * TILE;   /* what stands there: near enough to be seen it must not spring up when we fly across */
        if (my_x < ox - LAND_ALL || my_y < oy - LAND_ALL || my_x > ox + ZN[zone].w * TILE + LAND_ALL || my_y > oy + ZN[zone].h * TILE + LAND_ALL) continue;
        for (int i = 0; i < ZN[zone].npr + ncrowns[zone] && n < room; i++) {
            int up = i >= ZN[zone].npr;
            const Crown *q = up ? &crowns[zone][i - ZN[zone].npr] : NULL;
            const Prop *p = up ? NULL : &ZN[zone].pr[i];
            float x = ox + (up ? q->x : p->x), y = oy + (up ? q->y : p->y);
            if (fabsf(x - my_x) > LAND_ALL || fabsf(y - my_y) > LAND_ALL) continue;
            int kind = up ? q->kind : p->kind;
            if (sight(kind) < LAND_ALL) continue;
            float k = cam_see(x, y, 0, &sx, &sy, &dp);
            if (k > 0 && dp > 60 && dp < LAND_ALL && sx > -90 * k && sx < VWw + 90 * k) dr[n++] = (Drawn){-dp, 15, zone << 20 | i};
        }
    }
    return n;
}
static void draw_beyond(int no, float dp, u32 lc) {
    int zone = no >> 20, i = (no & 0xfffff) - ZN[zone].npr;
    const Vista *v = &vista[zone];
    float ox = (v->wx - vista[my_zone].wx) * TILE, oy = (v->wy - vista[my_zone].wy) * TILE;
    Prop p = {0};
    if (i >= 0) { p.kind = crowns[zone][i].kind; p.var = crowns[zone][i].var; p.x = crowns[zone][i].x; p.y = crowns[zone][i].y; } else p = ZN[zone].pr[i + ZN[zone].npr];
    float base = i >= 0 || snowy(zone) ? vista_at(v, p.x, p.y) - 1 : 0;
    p.x += ox; p.y += oy;
    if (is_house(p.kind)) { gsend(); draw_house(&p, dp, lc); gsend(); return; }
    lens_up(p.x, p.y, base);
    draw_thing(p.kind, p.var, p.x, tower_kind(p.kind) ? p.y - TOWER_R : p.y, base, lc, vista_up, dp);
}
/* what one sees over the edge of a high land, from above: nothing but mist, drifting */
static void draw_depths(u32 lc, float t) {
    for (int y = 0; y < VWh; y += 4) { u32 c = mix(PX(112, 146, 190), PX(142, 174, 212), (float)y / VWh); eg_rect(0, y, VWw, 4, RGB((u8)(cr(c) * cr(lc) / 255), (u8)(cg(c) * cg(lc) / 255), (u8)(cb(c) * cb(lc) / 255))); }
    SDL_Texture *puff = puff_tex();
    if (puff) for (int i = 0; i < 14; i++) {
        float x = fmodf(i * 251 + t * (6 + i % 3) - cam_x * 0.45f + 90000, VWw + 420) - 300, y = fmodf(i * 173 - cam_y * 0.45f + 90000, VWh + 260) - 180;
        SDL_FRect d = {x, y, 300 + i % 3 * 50, 170};
        SDL_SetTextureColorMod(puff, (u8)cr(lc), (u8)cg(lc), (u8)cb(lc)); SDL_SetTextureAlphaMod(puff, 150);
        SDL_RenderCopyF(eg.ren, puff, NULL, &d);
    }
}
/* in the houses only the room we are in counts */
static int elsewhere(float x, float y) { return my_zone == Z_ROOMS && room_at((int)x / TILE, (int)y / TILE) != my_room(); }
/* what stands against the wall that we look in through isn't drawn, as that wall isn't */
static int back_on(const Prop *p) {
    int k = my_room();
    if (k < 0 || !is_furniture(p->kind)) return 0;
    const Room *r = &ROOMS[k];
    return (eye_y < r->y * TILE + 24 && p->y < (r->y + 3) * TILE) || (p->kind != PR_TABLE && ((eye_x < r->x * TILE + 8 && p->x < (r->x + 2) * TILE) || (eye_x > (r->x + r->w) * TILE - 8 && p->x > (r->x + r->w - 2) * TILE)));
}
/* The haze of the air: laid on in thin sheets from the far to the near, between the things that are drawn, each from the horizon
 * down to where the ground is as far off as the sheet. So it thickens evenly with the distance, whatever stands there. */
enum { ROW = 56, SHEETS = 33 };                         /* one to each row of things */
static u32 haze_col;
static float haze_at(float d) { float k = clampf((d - HAZE_FROM) / (HAZE_FULL - HAZE_FROM), 0, 1); return k * k * (3 - 2 * k) * haze; }
#define MIST_HIGH 280.0f
static float mist_at(float d) { float k = clampf((d - MIST_FROM) / (HAZE_FULL - MIST_FROM), 0, 1); return k * (2 - k) * 0.95f * mist; }
static float sheet_at(int i) { return MIST_FROM + ROW * i; }
static float hidden(float d) { return 1 - (1 - haze_at(d)) * (1 - mist_at(d)); }
/* What stands in a row gets the haze of the row's far edge, and would jump as it goes over to the next row. So it is painted that
 * much darker first that it comes out as it should for where it really stands. sheet: the nearest that is still to come. */
static u32 unhazed(u32 lc, int sheet, const Zone *z, const Drawn *q) {
    float x, y, sx, sy, d, got = hidden(sheet_at(sheet + 1)), is;
    drawn_at(z, q, &x, &y);
    if (cam_see(x, y, 0, &sx, &sy, &d) <= 0 || (is = hidden(d)) >= got) return lc;
    int kind = q->kind == 0 ? z->pr[q->i].kind : q->kind == 4 ? crowns[my_zone][q->i].kind : -1, var = q->kind == 0 ? z->pr[q->i].var : q->kind == 4 ? crowns[my_zone][q->i].var : 0, snow = snowy(my_zone);
    if (q->kind == 15) { int o = q->i >> 20, k = (q->i & 0xfffff) - ZN[o].npr; kind = k < 0 ? ZN[o].pr[k + ZN[o].npr].kind : crowns[o][k].kind; var = k < 0 ? ZN[o].pr[k + ZN[o].npr].var : crowns[o][k].var; }
    int no = kind >= 0 ? afar_no(kind) : -1;
    u32 own = no >= 0 ? afar_mean(no, var) : kind >= 0 ? PX(160, 140, 105) : q->kind == 3 ? PX(105, 86, 64) : q->kind != 8 && q->kind != 16 ? PX(110, 90, 75) : snow ? PX(205, 215, 228) : PX(95, 105, 78);
    int slope = (q->kind == 8 || q->kind == 16) && !snow;
    if (slope) {                                        /* woods below, then rock, then snow */
        int o = q->kind == 16 ? q->i >> 24 : my_zone;
        float h = q->kind == 8 ? rise_px(x, y) : vista_raw(&vista[o], x - (vista[o].wx - vista[my_zone].wx) * TILE, y - (vista[o].wy - vista[my_zone].wy) * TILE);
        own = mix(mix(PX(60, 98, 62), PX(112, 106, 104), clampf((h - 170) / 90, 0, 1)), PX(208, 216, 230), clampf((h - 330) / 110, 0, 1));
    }
    float k = (got - is) / fmaxf(0.02f, 1 - got);
#define LESS_(c) (int)(c(lc) * clampf(1 - (c(haze_col) / fmaxf(8, c(own) * c(lc) / 255.0f) - 1) * k, 0.25f, 1))
    if (slope) return mix(PX(0, 0, 0), lc, (LESS_(cr) + LESS_(cg) + LESS_(cb)) / (float)(cr(lc) + cg(lc) + cb(lc) + 1));      /* (the colours are mixed in a piece: no tint) */
    return PX(LESS_(cr), LESS_(cg), LESS_(cb));
#undef LESS_
}
static void mist_sheet(int i) {                         /* from the ground up, thinner and thinner */
    float d = sheet_at(i + 1), a = 1 - (1 - mist_at(d)) / (1 - mist_at(d - ROW)), k = bc.f / sheet_at(i);
    d = sheet_at(i);
    float y = bc.sy + (bc.dist - d) / bc.cp * bc.sp * k, up = MIST_HIGH * bc.cp * k;
    static const int N[12] = {0, 1, 2, 2, 1, 3, 2, 3, 4, 4, 3, 5};
    SDL_Vertex p[6];
    for (int j = 0; j < 6; j++) { p[j].position = (SDL_FPoint){j & 1 ? VWw : 0, y - up * (j < 2 ? 0 : j < 4 ? 0.4f : 1)}; p[j].tex_coord = (SDL_FPoint){0, 0}; p[j].color = (SDL_Color){(u8)cr(haze_col), (u8)cg(haze_col), (u8)cb(haze_col), j < 4 ? (u8)(clampf(a, 0, 1) * 255 + 0.5f) : 0}; }
    if (a > 0.003f) SDL_RenderGeometry(eg.ren, NULL, p, 6, N, 12);
}
static void haze_sheet(int i) {
    if (mist > 0) mist_sheet(i);
    if (haze <= 0) return;
    float d = sheet_at(i + 1), a = 1 - (1 - haze_at(d)) / fmaxf(0.001f, 1 - haze_at(d - ROW)), hy = horizon();
    d = sheet_at(i);
    float rz = (bc.dist - d) / bc.cp, y = bc.sy + rz * bc.sp * bc.f / d;      /* the line of the ground that lies d off */
    if (a > 0.003f && y > hy) eg_rect(0, (int)hy, VWw, (int)ceilf(y) - (int)hy, RGBA((u8)cr(haze_col), (u8)cg(haze_col), (u8)cb(haze_col), (u8)(clampf(a, 0, 1) * 255 + 0.5f)));
}
/* over the horizon it thins out into the sky */
static void haze_sky(u32 lc) {
    const int up = 74, hy = (int)horizon();
    lc = mix(lc, PX(255, 255, 255), 0.15f); haze_col = PX(216, 232, 243); haze_col = PX(cr(haze_col) * cr(lc) / 255, cg(haze_col) * cg(lc) / 255, cb(haze_col) * cb(lc) / 255);
    if (haze > 0) for (int y = 0; y < up; y++) { float k = clampf(1.1f - 1.1f * y / up, 0, 1); eg_rect(0, hy - 1 - y, VWw, 1, RGBA((u8)cr(haze_col), (u8)cg(haze_col), (u8)cb(haze_col), (u8)(255 * haze * k * k * (3 - 2 * k)))); }
}
static void draw_world(float t) {
    const Zone *z = &ZN[my_zone];
    cam_x = clampi((int)roundf(my_x) - VWw / 2, 0, z->w * TILE - VWw); cam_y = clampi((int)roundf(my_y) - 126 - (int)down_by() * 3 / 4 - (my_ent >= 0 && !bc.on ? (int)(P[my_ent].high * (V[my_ent].perch ? 0.95f : 0.6f)) : 0), 0, z->h * TILE - VWh);
    int room = my_room();
    if (room >= 0) {                                    /* a room that fits on the screen stands still in the middle of it */
        const Room *r = &ROOMS[room];
        int x0 = r->x * TILE - 12, x1 = (r->x + r->w) * TILE + 12, y0 = r->y * TILE - WALL_UP - 10, y1 = (r->y + r->h + 2) * TILE + 6;
        cam_x = x1 - x0 <= VWw ? (x0 + x1 - VWw) / 2 : clampi((int)roundf(my_x) - VWw / 2, x0, x1 - VWw);
        cam_y = y1 - y0 <= VWh ? (y0 + y1 - VWh) / 2 : clampi((int)roundf(my_y) - 126 - (int)down_by() * 3 / 4, y0, y1 - VWh);
    }
    if (shake > 0) { if (bc.on) { bc.sy += eg_randi(5) - 2; bc.x += eg_randi(3) - 1; } else { cam_x += eg_randi(5) - 2; cam_y += eg_randi(3) - 1; } shake -= eg.dt; }
    if (bc.on) ground_tick(my_zone, my_x, my_y, my_zone == Z_ROOMS ? 300 : 190, my_zone == Z_ROOMS ? 260 : 190); else ground_tick(my_zone, cam_x + VWw / 2.0f, cam_y + VWh / 2.0f, VWw / 2.0f + 8, VWh / 2.0f + 8);
    lens_at(my_x, my_y);
    if (bc.on) afar_make(snowy(my_zone));
    SDL_SetRenderTarget(eg.ren, world_tex);
    eg_clear(RGB(16, 12, 24));
    SDL_RenderSetScale(eg.ren, FS, FS);                 /* the land in its own large pixels, the living in finer ones */
    float night;
    weather_tick(eg.dt);
    u32 lc = weather_light(light_now(&night)), living = mix(lc, PX(255, 255, 255), indoors(my_zone) ? 0.62f : 0.45f);     /* the light on the land, and on those we want to see */
    haze = bc.on && !indoors(my_zone) && my_ent >= 0 && V[my_ent].fly + (P[my_ent].high > 0) && !V[my_ent].perch ? clampf((P[my_ent].high / HIGH_BEHIND - 0.15f) / 0.7f, 0, 1) : 0;
    mist = bc.on && !indoors(my_zone) && !halls(my_zone) && my_ent >= 0 ? 1 - haze * haze * haze : 0;
    if (bc.on) { if (halls(my_zone)) lc = mix(lc, hall_look(my_zone)->sheen, 0.35f * glide(follow ? 1 : sc_in)); draw_far(lc, night); lc = dimmed(lc); if (haze + mist > 0) haze_sky(lc); draw_apron(lc); draw_ways(z, lc); draw_ceiling(lc); eye_set(); draw_vault(lc); draw_way(lc); draw_round(lc); }
    else { if (snowy(my_zone)) draw_depths(lc, t); ground_flat(cam_x, cam_y, VWw, VWh, lc); }
    if (!bc.on) { draw_faces(my_zone, lc); draw_round_flat(lc); }
    ground_life(z, t, night);
    static Drawn dr[MAXPROPS + MAXENT + NNPCS + NSTALLS + 4096];
    int n = 0;
    if (bc.on) {                                        /* from the far to the near */
        float sx, sy, dp, x, y, far_d = 340 * reach;
        eye_set(); cut_tick(eg.dt);
        int v, bx = (int)(bc.x / TILE), by = (int)(bc.y / TILE), rr = (int)(far_d / TILE);
        for (int ty = by - rr; ty <= by + rr; ty++) for (int tx = bx - rr; tx <= bx + rr; tx++) if (decor_at(z, tx, ty, &v, &x, &y) >= 0 && cam_see(x, y, 0, &sx, &sy, &dp) > 0 && dp > 40 && dp < far_d && sx > -20 && sx < VWw + 20 && sy < 270 && n < LEN(dr)) dr[n++] = (Drawn){dp > 130 ? -(floorf(dp / 24) * 24 + 12) : -dp, 5, ty * z->w + tx};      /* a little way off they go out in rows, which is much lighter */
        NEARBY(NR_PROP, my_x, my_y, LAND_ALL, i) { const Prop *p = &z->pr[i]; if (is_house(p->kind)) { if (house_seen(p, &dp)) dr[n++] = (Drawn){-dp, 0, i}; continue; } if (my_zone == Z_ROOMS && (elsewhere(p->x, p->y) || back_on(p))) continue; float k = cam_see(p->x, p->y - mid_of(p->kind), 0, &sx, &sy, &dp); if (k > 0 && dp > 60 && dp < sight(p->kind) && sx > -90 * k && sx < VWw + 90 * k) dr[n++] = (Drawn){-dp, 0, i}; }
        for (int i = 0; i < MAXENT; i++) if (V[i].type && V[i].zone == my_zone) { if (i == my_ent) { V[i].x = my_x; V[i].y = my_y; } if (cam_see(V[i].x + P[i].hx, V[i].y + P[i].hy, P[i].high, &sx, &sy, &dp) > 0 && dp < (haze + mist > 0 ? HAZE_FULL : 1500)) { float cx, cy, own = dp; if (V[i].perch && perch_mid(my_zone, V[i].x, V[i].y, &cx, &cy) >= 0) { cam_see(cx, cy, 0, &sx, &sy, &dp); dp += clampf((own - dp) / 1000, -1, 1) - 6; } dr[n++] = (Drawn){-dp - (V[i].flags & EF_DEAD ? 8 : 0), 1, i}; } }
        for (int i = 0; i < NNPCS; i++) if (NPCS[i].zone == my_zone && cam_see(NPCS[i].x * TILE + 8, NPCS[i].y * TILE + 12, 0, &sx, &sy, &dp) > 0 && dp < (haze + mist > 0 ? HAZE_FULL : 700)) dr[n++] = (Drawn){-dp, 2, i};
        for (int i = 0; i < NSTALLS; i++) if (my_zone == Z_TOWN && cam_see(STALLS[i][0] * TILE + 8, STALLS[i][1] * TILE + 12, 0, &sx, &sy, &dp) > 0 && dp < (haze + mist > 0 ? HAZE_FULL : 700)) dr[n++] = (Drawn){-dp, 7, i};
        NEARBY(NR_EDGE, my_x, my_y, ROCK_FAR, i) if (n < LEN(dr) && !edges[my_zone][i].drop && !(my_zone == Z_ROOMS && (is_round(room) || elsewhere(edges[my_zone][i].x * TILE, edges[my_zone][i].y * TILE))) && edge_seen(&edges[my_zone][i], &dp)) dr[n++] = (Drawn){-dp, 3, i};
        NEARBY(NR_CROWN, my_x, my_y, LAND_ALL, i) if (n < LEN(dr)) { const Crown *q = &crowns[my_zone][i]; float ch = crown_h(q), k = cam_see(q->x, q->y, ch, &sx, &sy, &dp); if (k > 0 && ch < 250 && dp < LAND_ALL && sx > -90 * k && sx < VWw + 90 * k && dp > 70 && uncut(dp) > 0.02f) dr[n++] = (Drawn){-dp + 14, 4, i}; }
        if (cut > 0.02f) NEARBY(NR_TOP, my_x, my_y, 400, i) for (int o = 0; o < tops[my_zone][i].n; o++) {
            int tx = tops[my_zone][i].x + o, ty = tops[my_zone][i].y;
            if (cam_see(tx * TILE + 8, ty * TILE + 8, 0, &sx, &sy, &dp) <= 0 || dp < hero_d - 34 || dp > hero_d + 30) continue;
            for (int s = 0; s < 4 && n < LEN(dr); s++) if (cut_face(z, tx, ty, s, &dp) > 0.02f) dr[n++] = (Drawn){-dp, 10, ty << 12 | tx << 2 | s};
        }
        if (rise.top) { n += rise_list(dr + n, (int)LEN(dr) - n); n += vista_list(dr + n, (int)LEN(dr) - n); }
        else if (bc.dist * bc.sp > cliff_h(my_zone) + 2 && !indoors(my_zone)) for (int i = 0; i < ntops[my_zone] && n < LEN(dr); i++) { const Top *q = &tops[my_zone][i]; float k = cam_see(q->x * TILE + q->n * 8, q->y * TILE + 8, cliff_h(my_zone), &sx, &sy, &dp); if (k > 0 && dp < ROCK_FAR && sx > -36 * k && sx < VWw + 36 * k && sy < VWh + 36 * k) dr[n++] = (Drawn){-dp - 6, 8, i}; }
    } else {
        NEARBY(NR_PROP, cam_x + VWw / 2, cam_y + VWh / 2, VWw / 2 + VWh / 2 + 260, i) { const Prop *p = &z->pr[i]; int w = (int)(prop_w[p->kind] * grown(p->kind)), h = (int)(prop_h[p->kind] * grown(p->kind)); if (p->x + w / 2 < cam_x || p->x - w / 2 > cam_x + VWw || p->y + 4 < cam_y || p->y - h > cam_y + VWh) continue; dr[n++] = (Drawn){p->kind == PR_FLOWER ? p->y - 6.0f : p->y, 0, i}; }
        for (int i = 0; i < MAXENT; i++) if (V[i].type && V[i].zone == my_zone) { if (i == my_ent) { V[i].x = my_x; V[i].y = my_y; } dr[n++] = (Drawn){V[i].y - (V[i].flags & EF_DEAD ? 8 : 0) + (P[i].high > 12 ? 400 : 0), 1, i}; }
        for (int i = 0; i < NNPCS; i++) if (NPCS[i].zone == my_zone) dr[n++] = (Drawn){NPCS[i].y * TILE + 12.0f, 2, i};
        for (int i = 0; i < NSTALLS; i++) if (my_zone == Z_TOWN) dr[n++] = (Drawn){STALLS[i][1] * TILE + 12.0f, 7, i};
    }
    if (!bc.on) for (int ty = cam_y / TILE; ty <= (cam_y + VWh + 10) / TILE; ty++) for (int tx = cam_x / TILE - 1; tx <= (cam_x + VWw) / TILE + 1; tx++) {      /* from above the small plants lie under everything else */
        int v, kd; float x, y;
        if ((kd = decor_at(z, tx, ty, &v, &x, &y)) >= 0) draw_decor(kd, v, x, y, t, wx_wind, lc, 1);
    }
    for (int i = 0; i < npicks && n < LEN(dr); i++) if (PICKS[i].zone == my_zone && picks_up[i / 8] >> (i % 8) & 1) {
        float sx, sy, dp;
        if (!bc.on) { if (abs(PICKS[i].x - cam_x - VWw / 2) < VWw / 2 + 12 && abs(PICKS[i].y - cam_y - VWh / 2) < VWh / 2 + 20) dr[n++] = (Drawn){PICKS[i].y, 6, i}; }
        else if (cam_see(PICKS[i].x, PICKS[i].y, 0, &sx, &sy, &dp) > 0 && dp > 60 && dp < (haze + mist > 0 ? HAZE_FULL : 520)) dr[n++] = (Drawn){-dp, 6, i};
    }
    /* the lights, each right after what carries it, so that what stands in front hides them */
    static Drawn lights[MAXPROPS + MAXENT + NSTALLS];
    int nlights = 0;
    for (int k = 0; k < n; k++) {
        int kind = dr[k].kind == 0 ? 12 : dr[k].kind == 1 ? 13 : dr[k].kind == 7 ? 14 : 0;
        if (kind && nlights < LEN(lights) && gives_light(z, kind, dr[k].i, night)) lights[nlights++] = (Drawn){dr[k].y + 3, kind, dr[k].i};
    }
    if (bc.on) for (int k = 0; k < nlights && n < LEN(dr); k++) dr[n++] = lights[k];
    flies_now(z, t, night);
    for (int i = 0; i < nflies && n < LEN(dr); i++) {
        float sx, sy, dp;
        if (!bc.on) dr[n++] = (Drawn){flies[i].y, 11, i};
        else if (cam_see(flies[i].x, flies[i].y, flies[i].h, &sx, &sy, &dp) > 0 && sx > -20 && sx < VWw + 20 && sy > -20 && sy < VWh + 20) dr[n++] = (Drawn){-dp, 11, i};
    }
    if (bc.on && !indoors(my_zone)) for (int k = 0; k < n; k++) if (-dr[k].y > SOLID_FAR + 40) {      /* a long way off things go out in rows, each row's cliffs first and then its trees: that is much lighter */
        int w = dr[k].kind;
        if (w == 12) { float d = 3 - dr[k].y; dr[k].y = -(floorf(d / 56) * 56 + 28) + 1.005f + (56 - fmodf(d, 56)) * 0.01f; }      /* a light goes with its lamp, or it would go out behind it now and then */
        if (w == 15 || w == 16) dr[k].y = -(floorf(-dr[k].y / 56) * 56 + 28) + (w == 16 ? -3 + (dr[k].i >> 24) * 0.05f : 1 + (56 - fmodf(-dr[k].y, 56)) * 0.01f);
        if (w == 0 || w == 3 || w == 4 || w == 8 || w == 9) dr[k].y = -(floorf(-dr[k].y / 56) * 56 + 28) + (w == 8 ? -2 : w == 3 ? -1 : w == 0 && afar_no(z->pr[dr[k].i].kind) < 0 ? 0 : 1 + (56 - fmodf(-dr[k].y, 56)) * 0.01f);
    }
    if (haze >= 1) {                                    /* what the haze hides altogether needn't be drawn */
        int m = 0;
        for (int k = 0; k < n; k++) { float d = -dr[k].y; if (d > 29000) d -= 30000; if (d < HAZE_FULL + (dr[k].kind == 16 || dr[k].kind == 8 ? 260 : 60)) dr[m++] = dr[k]; }
        n = m;
    }
    qsort(dr, (size_t)n, sizeof *dr, drawn_cmp);
    if (bc.on) sort_houses(z, dr, n);
    if (target >= 0 && V[target].type && !(V[target].type == E_MOB && V[target].flags & EF_DEAD)) {                 /* a ring under the target */
        View *e = &V[target];
        int r = e->type == E_MOB ? MOBS[e->kind].radius + 6 : 12;
        Col c = e->type == E_MOB ? (V[my_ent >= 0 ? my_ent : 0].flags & EF_ENGAGED ? RGB(255, 96, 70) : RGB(255, 214, 110)) : RGB(130, 230, 160);
        if (bc.on) { vmode(SDL_BLENDMODE_BLEND); ground_ring(e->x, e->y, r, 1.6f, PX(c.r, c.g, c.b), 0.55f + 0.2f * sinf(t * 5)); vsend(); }
        else for (int k = 0; k < 24; k++) { float a = k * 0.2618f + t; if (k % 6 < 4) eg_rect((int)(e->x + cosf(a) * r) - cam_x, (int)(e->y + sinf(a) * r * 0.42f) - cam_y, 2, 1, c); }
    }
    vista_melt = fmaxf(0, vista_melt - eg.dt / 1.6f);
    draw_fx(1);
    int sheet = haze + mist > 0 ? SHEETS - 1 : -1;
    static float beyond[LEN(dr) + 1];                   /* the farthest of what is still to come: round a house the list isn't in order */
    beyond[n] = 0;
    for (int k = n - 1; k >= 0; k--) beyond[k] = fmaxf(beyond[k + 1], -dr[k].y);
    const u32 lit_all = lc, lit_living = living;
    for (int k = 0; k < n; k++) {
        if (sheet >= 0 && beyond[k] < sheet_at(sheet)) { gsend(); while (sheet >= 0 && beyond[k] < sheet_at(sheet)) haze_sheet(sheet--); }
        lc = lit_all; living = lit_living;
        if (sheet >= 0 && -dr[k].y < 29000 && dr[k].kind < 17 && dr[k].kind != 5) { if (dr[k].kind == 1 || dr[k].kind == 2 || dr[k].kind == 6 || dr[k].kind == 7) living = unhazed(lit_living, sheet, z, &dr[k]); else lc = unhazed(lit_all, sheet, z, &dr[k]); }
        if (dr[k].kind == 3) { float d = -dr[k].y; if (d > 540) edge_seen(&edges[my_zone][dr[k].i], &d); draw_edge(my_zone, &edges[my_zone][dr[k].i], d, lc, 0); continue; }
        if (dr[k].kind == 10) { Edge e = {(short)(dr[k].i >> 2 & 1023), (short)(dr[k].i >> 12), (u8)(dr[k].i & 3), 0}; float d; draw_edge(my_zone, &e, -dr[k].y, lc, cut_face(z, e.x, e.y, e.side, &d)); continue; }
        if (dr[k].kind == 8 && rise.top) { int c = dr[k].i, l = 1 << (c >> 24), rx = (c & 4095) - 64, ry = (c >> 12 & 4095) - 64; float d; cam_see((rx + l / 2.0f) * TILE, (ry + l / 2.0f) * TILE, 0, &(float){0}, &(float){0}, &d); draw_rise(rx, ry, l, d, lc); continue; }
        if (dr[k].kind == 8) { draw_top(my_zone, &tops[my_zone][dr[k].i], -dr[k].y, lc); continue; }
        if (dr[k].kind == 16) { draw_vista(dr[k].i, lc); continue; }
        if (dr[k].kind == 15) { draw_beyond(dr[k].i, -dr[k].y, lc); continue; }
        if (dr[k].kind != 0 && dr[k].kind != 4 && dr[k].kind != 5 && dr[k].kind != 9) gsend();
        if (dr[k].kind == 5) {
            int v, kd; float x, y;
            if ((kd = decor_at(z, dr[k].i % z->w, dr[k].i / z->w, &v, &x, &y)) >= 0) { lens_at(x, y); draw_decor(kd, v, x, y, t, wx_wind, lc, clampf((340 * reach + dr[k].y) / 90, 0, 1)); }
            continue;
        }
        if (dr[k].kind == 7) {                          /* those at the stable, waiting to go out */
            int i = dr[k].i, side = STALLS[i][3];
            float x = STALLS[i][0] * TILE + 8, y = STALLS[i][1] * TILE + 12;
            lens_at(x, y);
            if (bc.on) { float vx, vy; cam_turn(sinf(side * 0.785398f), cosf(side * 0.785398f), &vx, &vy); side = (int)lroundf(atan2f(vx, vy) / 0.785398f) & 7; }
            shadow(x, y, 40);
            draw_cel(cel_show(WHO_STEED(STALLS[i][2]), AN_IDLE, t + i * 1.1f, side, NULL), x, y, 0, living, bc.on && !tale.on ? clampf((-dr[k].y - 84) / 60, 0.12f, 1) : 1);
            continue;
        }
        if (dr[k].kind >= 12) { draw_light(z, dr[k].kind, dr[k].i, t, night); continue; }
        if (dr[k].kind == 11) { draw_fly(&flies[dr[k].i], night); continue; }
        if (dr[k].kind == 6) { draw_pick(dr[k].i, t, living); continue; }
        if (dr[k].kind == 4) {
            const Crown *q = &crowns[my_zone][dr[k].i];
            float dp = 14 - dr[k].y;
            float ch = crown_h(q);
            lens_up(q->x, q->y, ch - 4);
            draw_thing(q->kind, q->var, q->x, q->y, ch - 1, lc, uncut(dp) * brushes(q->kind, dp) * (1 - 0.95f * covers(ln.sx, trunk_w(q->kind, prop_w[q->kind]) * ln.k, dp - 24)), dp);
            continue;
        }
        if (dr[k].kind == 0) {
            const Prop *p = &z->pr[dr[k].i];
            SDL_Texture *tx;
            int sway = 0;
            float w, h;
            lens_at(p->x, p->y); tx = prop_at(p->kind, p->var, &w, &h);
            if (p->kind == PR_REED) sway = sinf(t * 1.4f + p->x * 0.1f) > 0.5f;
            int sh = p->kind == PR_TREE || p->kind == PR_PINE || p->kind == PR_WILLOW || p->kind == PR_BUSH || p->kind == PR_STONE || p->kind == PR_MENHIR;
            if (sh && !bc.on) shadow(p->x, p->y, p->kind == PR_BUSH || p->kind == PR_STONE || p->kind == PR_MENHIR ? 26 : 36);
            SDL_Rect q = {(int)(p->x - w / 2) + sway - cam_x, (int)(p->y - h) + 3 - cam_y, (int)w, (int)h};
            if (bc.on) {                                /* what stands in the camera's way is left out, what is far off pales */
                if (is_house(p->kind)) { draw_house(p, -dr[k].y, lc); gsend(); continue; }
                float dp = -dr[k].y, crown = tree_no(p->kind) >= 0, a = clampf((dp - (crown ? 80 : 66)) / (crown ? 80 : 40), 0, 1) * brushes(p->kind, dp), sx = lx(p->x), far_off = clampf((dp - 260) / 640, 0, 0.6f);
                int tower = p->kind == PR_BEACON || p->kind == PR_LIGHT || p->kind == PR_MILL;
                if (tower) { float cx, cy; so_open = mine()->perch && perch_mid(my_zone, my_x, my_y, &cx, &cy) >= 0 && fabsf(cx - p->x) < 9; a = so_open ? 1 : fminf(1 - 0.8f * between(p->x, p->y - TOWER_R, 60), follow && P[my_ent].high < 60 ? clampf((hypotf(p->x - eye_x, p->y - TOWER_R - eye_y) - TOWER_R - 24) / 90, 0, 1) : 1); }      /* solid, unless it stands right between us, or we would look at it from within its wall */
                else if (follow) { if (h > 14) a = fminf(a, 1 - (h > 30 ? 0.94f : 0.65f) * covers(sx, trunk_w(p->kind, w) * ln.k, dp)); } else if (h > 14 && dp < bc.dist + (h > 30 ? 14 : 0) && fabsf(sx - VWw / 2.0f - bc.sx) < (h > 30 ? 150 : 100)) a = fminf(a, h > 30 ? 0.2f : 0.4f);
                if (follow && P[my_ent].high < 20 && crown && dp < hero_d) {      /* its leaves between us and the hero */
                    float leaves = ly(p->y) - h * (p->kind == PR_TREE ? 0.42f : 0.20f) * ln.k * bc.cp, head = bc.sy - 36 * bc.f / hero_d;
                    a *= 1 - 0.86f * covers(sx, w * 0.42f * ln.k, dp) * clampf((leaves - head + 8) / 10, 0, 1);
                }
                if (dp < SOLID_FAR && (sh || p->kind == PR_LAMP || p->kind == PR_WAYSTONE || p->kind == PR_WELL || p->kind == PR_PILLAR || p->kind == PR_POST || p->kind == PR_COLUMN)) { gsend(); SDL_SetTextureAlphaMod(shadow_tex, (u8)(255 * a * clampf((SOLID_FAR - dp) / 160, 0, 1))); shadow(p->x, p->y, sh ? p->kind == PR_BUSH || p->kind == PR_STONE || p->kind == PR_MENHIR ? 30 : 84 : (int)(w * 0.9f)); SDL_SetTextureAlphaMod(shadow_tex, 255); }
                u32 pc = mix(lc, halls(my_zone) ? hall_look(my_zone)->deep : lc, my_zone == Z_ROOMS ? 0 : far_off);
                draw_thing(p->kind, p->var, p->x, tower ? p->y - TOWER_R : p->y, 0, pc, a, dp); so_open = 0;
                continue;
            }
            /* trees fade when they stand in front of us */
            int fade = (my_ent < 0 || P[my_ent].high < 12) && (p->kind == PR_TREE || p->kind == PR_PINE || p->kind == PR_WILLOW || p->kind == PR_HOUSE || p->kind == PR_INN || p->kind == PR_SHOP || p->kind == PR_BEACON || p->kind == PR_TENT || p->kind == PR_MILL || p->kind == PR_LIGHT) && p->y > my_y && my_y > p->y - h + 12 && fabsf(p->x - my_x) < w / 2 - 2;
            if (!fade && target >= 0 && V[target].type && p->y > V[target].y && V[target].y > p->y - h + 12 && fabsf(p->x - V[target].x) < w / 2 && (p->kind == PR_TREE || p->kind == PR_PINE || p->kind == PR_WILLOW)) fade = 1;
            SDL_SetTextureAlphaMod(tx, fade ? 90 : 255); SDL_SetTextureColorMod(tx, (u8)cr(lc), (u8)cg(lc), (u8)cb(lc));
            SDL_RenderCopy(eg.ren, tx, NULL, &q);
        } else if (dr[k].kind == 2) {
            const Npc *p = &NPCS[dr[k].i];
            float x = p->x * TILE + 8, y = p->y * TILE + 12;
            int side = hypotf(my_x - x, my_y - y) < 60 ? side_to(my_x - x, my_y - y) : (p->x * 7 + p->y) % 3 == 0 ? 7 : (p->x + p->y) % 3 == 0 ? 1 : 0;
            lens_at(x, y);
            if (bc.on) { float vx, vy; cam_turn(sinf(side * 0.785398f), cosf(side * 0.785398f), &vx, &vy); side = (int)lroundf(atan2f(vx, vy) / 0.785398f) & 7; }
            shadow(x, y, 20);
            draw_cel(cel_show(STANDS[dr[k].i] ? WHO_STAND(dr[k].i) : who_look(p->skin, p->hair, p->style, p->look_job) | (my_zone == Z_ROOMS ? WHO_HOME : 0), AN_IDLE, t + dr[k].i * 0.7f, side, NULL), x, y, 0, living, bc.on && !tale.on ? clampf((-dr[k].y - 84) / 60, 0.12f, 1) : 1);
        } else {
            int i = dr[k].i;
            View *e = &V[i];
            Puppet *p = &P[i];
            if (!p->type) continue;
            float mt, a = p->fade, lift = 0, go = 0, X = e->x, Y = e->y;
            if (bc.on) { X += p->hx; Y += p->hy; }
            lens_at(X, Y); stand(X, Y);
            int an = puppet_move(i, &mt);
            u32 tint = e->type == E_MOB && (e->kind == M_WISP || e->kind == M_BELL) ? PX(255, 255, 255) : living;
            Cel *c = cel_show(view_who(e) | (an == AN_WALK ? armed_who(i) : 0), an, mt, p->vs, &p->last);
            if (c) { go = c->go; lift = c->lift; }
            if (follow && i != my_ent) a *= clampf((-dr[k].y - 84) / 60, 0.12f, 1);
            if (e->type == E_MOB && p->was) { float u = (float)(st_now - p->dead_at); a *= clampf(1.7f - u, 0, 1); if (a > 0 && a < 1 && eg_rand() < 0.5f) spark(e->x + (eg_rand() - 0.5f) * MOBS[e->kind].radius * 2, e->y - eg_rand() * 12, 0, -34, 0.7f, eg_rand() < 0.5f ? PX(200, 180, 240) : PX(140, 110, 190), 1); }
            if (e->buffs & 1 << B_SLOW && e->type == E_MOB) tint = mix(tint, PX(130, 170, 255), 0.6f);
            if (e->type == E_MOB && !(e->flags & EF_DEAD)) {
                if (e->buffs & 1 << B_SLEEP) { tint = mix(tint, PX(150, 140, 220), 0.55f); if (eg_rand() < 0.05f) spark(e->x + 6, e->y - chest(i) * 1.6f, 7, -14, 1.3f, PX(220, 215, 255), 2); }
                if (e->buffs & 1 << B_THIN && eg_rand() < 0.06f) spark(e->x + (eg_rand() - 0.5f) * 26, e->y - eg_rand() * 28, (eg_rand() - 0.5f) * 20, -8, 0.8f, PX(255, 246, 190), 1);
            }
            if (e->type != E_MOB) {
                if (e->flags & EF_CAST) { int ca = i == my_ent && cast_act < NACTS ? cast_act : e->kind == J_KINDLER ? A_EMBER : A_MEND; u32 col = elem_col(ACTS[ca].elem); draw_circle(e->x, e->y, t, 21, col, 0.75f); if (eg_rand() < 0.5f) spark(e->x + (eg_rand() - 0.5f) * 34, e->y + (eg_rand() - 0.5f) * 10, 0, -46, 0.6f, col, 1); }
                if (e->buffs & (1 << B_BRACE | 1 << B_WARD | 1 << B_HASTE | 1 << B_KEEN | 1 << B_RENEW | 1 << B_CLEAR | 1 << B_CHAIN) && eg_rand() < 0.08f) spark(e->x + (eg_rand() - 0.5f) * 18, e->y - eg_rand() * 24, 0, -14, 0.6f, e->buffs & 1 << B_CHAIN ? PX(255, 100, 140) : e->buffs & 1 << B_KEEN && eg_rand() < 0.5f ? PX(255, 130, 50) : e->buffs & 1 << B_RENEW && eg_rand() < 0.5f ? PX(140, 255, 170) : e->buffs & 1 << B_CLEAR && eg_rand() < 0.5f ? PX(120, 170, 255) : e->buffs & 1 << B_WARD ? PX(170, 230, 255) : PX(255, 210, 120), 1);
            } else if (e->flags & EF_CAST) {            /* it is about to do something bad */
                float r = is_boss(e->kind) ? 92 : MOBS[e->kind].radius + 12;
                vmode(SDL_BLENDMODE_ADD); if (bc.on && is_boss(e->kind)) { ground_ring(e->x, e->y, r, 7, (int)(t * 10) & 1 ? PX(255, 90, 50) : PX(255, 190, 90), 0.9f); vdisc(X, Y, r, 0.45f, PX(255, 60, 30), 0.35f + 0.15f * sinf(t * 18)); vsend(); }
                else { vring(e->x, e->y, r, 5, is_boss(e->kind) ? 1 : 0.45f, (int)(t * 10) & 1 ? PX(255, 90, 50) : PX(255, 190, 90), 0.9f); vdisc(e->x, e->y, r, is_boss(e->kind) ? 1 : 0.45f, PX(255, 60, 30), 0.35f + 0.15f * sinf(t * 18)); vsend(); }
            }
            float sd = side_dir(p->vs), up = bc.on ? p->hop : 0;
            SDL_SetTextureAlphaMod(shadow_tex, (u8)(255 * a));
            if (p->high > 0 && !e->perch) SDL_SetTextureAlphaMod(shadow_tex, (u8)(150 * a));
            if (!e->perch) shadow(X + cosf(sd) * go, Y + sinf(sd) * go * (bc.on ? 0.35f : 0.6f), (e->type == E_MOB ? MOBS[e->kind].radius * 2 + 10 : e->ride ? 42 : 20) - (int)((lift + up) * 0.5f + fminf(p->high * 0.12f, 12)));
            SDL_SetTextureAlphaMod(shadow_tex, 255);
            if (p->high > 0) up = lens_on(i, X, Y);
            draw_cel(c, X, Y - up, e->flash > 0 && !p->was, tint, a);
            float cx, cy; int lamp = bc.on && e->perch ? perch_mid(my_zone, e->x, e->y, &cx, &cy) : -1;
            if (lamp == NHOUSES + 2 && (e->x - cx) * bc.s - (e->y - cy) * bc.c > 0) { so_open = 2; draw_solid(PR_LIGHT, 0, cx, cy, 0, lc, 0.45f); gsend(); so_open = 0; }      /* behind the lamp room one is seen through its glass */
            if (an == AN_FISH && V[i].flags & EF_FISH) draw_line(i, t, mt, p->vs);
        }
    }
    lc = lit_all; living = lit_living;
    gsend(); while (sheet >= 0) haze_sheet(sheet--);
    gsend(); stand_off(); lens_at(my_x, my_y);
    if (!bc.on) for (int k = 0; k < nlights; k++) draw_light(z, lights[k].kind, lights[k].i, t, night);      /* from above they shine over everything */
    if (halls(my_zone) && my_y > (ZN[my_zone].h - 26) * TILE) {       /* the light that falls in at the gate */
        int dark = daytime < 0.25f || daytime > 0.8f;
        for (int k = 0; k < 2; k++) { float x = (ZN[my_zone].ex[0].x + 5) * TILE, y = (ZN[my_zone].h - 1 - k * 4) * TILE; lens_at(x, y); if (!bc.on || (ln.k > 0 && (x - my_x) * bc.s - (y - my_y) * bc.c > 0)) glow(x, y, 130 - k * 30, dark ? PX(120, 150, 230) : PX(255, 236, 190), dark ? 45 : 65); }
    }
    if (halls(my_zone) && night * 150 > 4) { lens_at(my_x, my_y); glow(my_x, my_y - 12, 70, PX(190, 150, 110), 80); }
    air_life(t, night);
    /* the light of blows and spells on what is around */
    for (int i = 0; i < LEN(fxs); i++) if (fxs[i].life > 0 && st_now >= fxs[i].at && !fx_low(fxs[i].kind) && fxs[i].kind != F_PUFF && fxs[i].kind != F_SPIRIT) { lens_at(fxs[i].gx, fxs[i].gy); vmode(SDL_BLENDMODE_ADD); vdisc(fxs[i].x, fxs[i].y, fxs[i].size * 1.6f + 24, 0.8f, fxs[i].c, 0.20f * clampf(1 - (float)(st_now - fxs[i].at) / fxs[i].life, 0, 1)); vsend(); }
    draw_shots();
    draw_fx(0);
    for (int i = 0; i < LEN(sparks); i++) if (sparks[i].life > 0) {
        Spark *p = &sparks[i];
        p->t += eg.dt;
        if (p->t >= p->life) { p->life = 0; continue; }
        p->x += p->vx * eg.dt; p->y += p->vy * eg.dt; p->vy += p->fall * eg.dt;
        lens_at(p->gx, p->gy);
        lrect(p->x, p->y, p->size, p->size, RGBA(p->r, p->g, p->b, (u8)(255 * (1 - p->t / p->life))));
    }
    float cloud = border_cloud();
    if (cloud > 0.01f) { u32 q = mix(PX(236, 242, 250), PX(cr(lc) * 236 / 255, cg(lc) * 242 / 255, cb(lc) * 250 / 255), 0.8f); eg_rect(0, 0, VWw, VWh, RGBA((u8)cr(q), (u8)cg(q), (u8)cb(q), (u8)(250 * cloud))); }
    if (screen_flash > 0) { SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_ADD); SDL_SetRenderDrawColor(eg.ren, (u8)(cr(flash_col) * screen_flash * 0.5f), (u8)(cg(flash_col) * screen_flash * 0.5f), (u8)(cb(flash_col) * screen_flash * 0.5f), 255); SDL_RenderFillRect(eg.ren, NULL); screen_flash -= eg.dt * 2.2f; }
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND);
    draw_swirl();
    SDL_RenderSetScale(eg.ren, 1, 1);
    lens_at(my_x, my_y);
    if (big_tex) { SDL_SetRenderTarget(eg.ren, big_tex); SDL_RenderCopy(eg.ren, world_tex, NULL, NULL); }
    eg_to_screen();
    SDL_RenderCopy(eg.ren, big_tex ? big_tex : world_tex, NULL, NULL);
}
static int best_lvl(void) { int b = 0; for (int j = 0; j < NJOBS; j++) if (me.lvl[j] > b) b = me.lvl[j]; return b; }
/* names, numbers and marks over heads, drawn sharp on the screen itself */
/* 2: they wait for something we have for them; 1: they would like something done; else 0 */
static int errand_ends(int i) { return ERRANDS[i].kind == EK_CARRY ? ERRANDS[i].what : ERRANDS[i].who; }
static int errand_ready(int i) { const Errand *a = &ERRANDS[i]; return a->kind == EK_CARRY ? me.er[i] == ER_ON : a->kind == EK_BRING ? me.er[i] == ER_ON && me.bag[a->what] >= a->need : me.er[i] == ER_READY; }
static int errand_offer(int i) { return me.er[i] == ER_NONE && me.story >= ERRANDS[i].from; }
static int errand_mark(int npc) {
    int m = 0;
    for (int i = 0; i < NERRANDS; i++) { if (errand_ends(i) == npc && errand_ready(i)) return 2; if (ERRANDS[i].who == npc && errand_offer(i) && me.lvl[me.job] >= ERRANDS[i].lvl) m = 1; }
    return m;
}
static void draw_over(float t) {
    if (swirl >= 0 && swirl < 2) return;
    for (int i = 0; i < MAXENT; i++) if (V[i].type && V[i].zone == my_zone) {
        View *e = &V[i];
        int h = e->type == E_MOB ? (int)TALL[e->kind] : e->flags & EF_DEAD ? 20 : e->ride ? 68 : 46;
        h += (int)lens_on(i, e->x, e->y);
        if (ln.k <= 0 || (bc.on && ln.k < 0.7f)) continue;
        int x = (int)(lx(floorf(e->x)) * 2), y = (int)(ly(floorf(e->y) - h) * 2);
        if (e->flags & EF_DEAD && e->type == E_MOB) continue;
        if (e->type != E_MOB && i != my_ent) shade_text(eg.f_small, e->name, x, y - 14, e->type == E_COMP ? RGB(180, 226, 190) : RGB(170, 210, 255), 1);
        if (e->shop && e->type == E_PLAYER && i != my_ent) { int bw = eg_text_w(eg.f_tiny, "Bazaar") + 14; eg_rect(x - bw / 2, y - 37, bw, 20, RGB(110, 62, 34)); eg_rect(x - bw / 2 + 2, y - 35, bw - 4, 16, RGB(250, 226, 170)); eg_text(eg.f_tiny, "Bazaar", x, y - 36, RGB(80, 40, 24), 1); }
        if (e->type == E_MOB && (i == target || e->target != 255 || e->part < 1)) {
            if (i != target) bar(x - 24, y, 48, 6, e->part, HPC);
            if (bc.on && i == target) {                 /* an arrow over the one you are fighting */
                int by = (int)(ly(e->y - h * 0.86f - P[i].hop) * 2) - 12 + (int)(3 * sinf(t * 6));
                for (int k = 0; k < 7; k++) { eg_rect(x + (int)(P[i].hx * ln.k * 2) - 8 + k, by - 14 + k * 2, 17 - k * 2, 2, RGB(60, 24, 20)); if (k < 6) eg_rect(x + (int)(P[i].hx * ln.k * 2) - 6 + k, by - 13 + k * 2, 13 - k * 2, 2, k < 2 ? RGB(255, 226, 150) : RGB(250, 150, 70)); }
            } else if (e->target != 255) { int by = y - 8 - (int)(2 * sinf(t * 8)); shade_text(eg.f_small, "!", x, by - 14, RGB(255, 120, 90), 1); }
        }
    }
    for (int i = 0; i < NNPCS && !SCENE; i++) if (NPCS[i].zone == my_zone && !elsewhere(NPCS[i].x * TILE, NPCS[i].y * TILE)) {
        lens_at(NPCS[i].x * TILE + 8, NPCS[i].y * TILE + 12);
        if (ln.k < 0.9f) continue;
        int x = (int)(lx(NPCS[i].x * TILE + 8) * 2), y = (int)(ly(NPCS[i].y * TILE + 12 - 46) * 2);
        shade_text(eg.f_small, NPCS[i].name, x, y - 12, RGB(255, 224, 160), 1);
        if (i == N_INNIS && me.ride && !me.wings && best_lvl() >= SKY_LVL) shade_text(eg.f_med, "!", x, y - 38 + (int)(3 * sinf(t * 4)), GOLD, 1);
        if (i == N_STABLE && !me.ride && best_lvl() >= STABLE_LVL) shade_text(eg.f_med, "!", x, y - 38 + (int)(3 * sinf(t * 4)), GOLD, 1);
        if (errand_mark(i)) shade_text(eg.f_med, errand_mark(i) == 2 ? "?" : "!", x, y - 38 + (int)(3 * sinf(t * 4)), GOLD, 1);
        if (i == N_CAPTAIN) for (int q = 0; q < NQUESTS; q++) {
            int offer = me.q[q] == Q_NONE && (q == 0 || me.q[q - 1] == Q_DONE) && me.lvl[me.job] >= QUESTS[q].lvl;
            if (me.q[q] == Q_READY || offer) { shade_text(eg.f_med, me.q[q] == Q_READY ? "?" : "!", x, y - 38 + (int)(3 * sinf(t * 4)), GOLD, 1); break; }
        }
    }
    if (!SCENE && !mine()->fly) for (int k = 0; k < NDOORS; k++) if (ROOMS[k].zone == my_zone) {      /* whose door this is */
        float X = ROOMS[k].hx * TILE + 8, Y = ROOMS[k].hy * TILE + 8;
        if (hypotf(my_x - X, my_y - Y) > 100) continue;
        lens_at(X, Y);
        if (ln.k > 0) shade_text(eg.f_small, HOMES[k].name, (int)(lx(X) * 2), (int)(ly(Y - 62) * 2), RGB(214, 236, 255), 1);
    }
    if (!SCENE && my_zone == Z_ROOMS && my_room() >= 0) for (int i = 0; i < 2; i++) {      /* where these stairs go */
        const Room *r = &ROOMS[my_room()];
        if ((i ? r->down : r->up) < 0) continue;
        float X = (i ? r->dx : r->ux) * TILE + 8, Y = (i ? r->dy : r->uy) * TILE + 8;
        if (bc.on && (X - my_x) * bc.s - (Y - my_y) * bc.c < 0) continue;      /* behind our back */
        lens_at(X, Y);
        if (ln.k > 0) shade_text(eg.f_small, i ? "Down" : r->up == PERCH ? "To the lamp" : "Up", (int)(lx(X) * 2), (int)(ly(Y - (i ? 44 : r->up == PERCH ? 78 : 62)) * 2), RGB(214, 236, 255), 1);
    }
    if (my_zone == Z_CAVES) for (int i = 0; i < ZN[my_zone].npr; i++) if (ZN[my_zone].pr[i].kind == PR_STAIRWELL) ZN[my_zone].pr[i].var = tide_out(daytime) ? 0 : 3;      /* the stair fills with the tide */
    if (!SCENE && !mine()->fly) for (int i = 0; i < ZN[my_zone].nex; i++) {      /* where this road or gate goes */
        const Exit *q = &ZN[my_zone].ex[i];
        float X = (q->x + q->w * 0.5f) * TILE, Y = (q->y + q->h * 0.5f) * TILE;
        if (hypotf(my_x - X, my_y - Y) > 230) continue;
        lens_at(X, Y);
        if (bc.on && (X - my_x) * bc.s - (Y - my_y) * bc.c < 0) continue;      /* behind our back */
        if (ln.k > 0) { char s[64]; const char *nm = ZONE_NAMES[q->to]; int the = !strncmp(nm, "The ", 4); if (q->to == my_zone) snprintf(s, sizeof s, "%s%s", q->ty > q->y ? "Up" : "Down", !q->key ? "" : q->key == KEY_TIDE ? tide_out(daytime) ? "" : ", under water" : me.bag[q->key] ? "" : ", locked"); else snprintf(s, sizeof s, "To %s%s", the ? "the " : "", nm + (the ? 4 : 0)); int hw = eg_text_w(eg.f_small, s) / 2; shade_text(eg.f_small, s, clampi((int)(lx(X) * 2), hw + 8, eg.w - hw - 8), clampi((int)(ly(Y - 62) * 2), 70, eg.h - 110), RGB(214, 236, 255), 1); }
    }
    float gx, gy;
    if (!SCENE && goal_here(&gx, &gy)) {                /* where the story goes on */
        const Beat *b = &STORY[me.story];
        lens_at(gx, gy);
        if (ln.k > 0.35f && (b->how == BT_TALK || b->how == BT_PLACE || b->zone != my_zone || my_zone == Z_ROOMS)) goal_mark((int)(lx(gx) * 2), (int)(ly(gy - (my_zone == Z_ROOMS && b->zone != my_zone ? 8 : 56)) * 2) - 26 + (int)(4 * sinf(t * 3)));
    }
    for (int i = 0; i < LEN(pops); i++) if (pops[i].s[0]) {
        Pop *p = &pops[i];
        p->t += eg.dt;
        if (p->t > 1.0f) { p->s[0] = 0; continue; }
        float k = p->t < 0.15f ? p->t / 0.15f : 1;
        lens_at(p->gx, p->gy);
        shade_text(p->big ? bc.on ? eg.f_big : eg.f_med : bc.on ? eg.f_med : eg.f_small, p->s, (int)(lx(p->x) * 2), (int)(ly(p->y) * 2 - 16 * k - p->t * 16), p->c, 1);
    }
}

/* ---------- what the player is doing ---------- */
static int bench;                                       /* the trade whose bench we stand at */
enum { MN_NONE, MN_ACT, MN_ALLY, MN_MAIN, MN_BAG, MN_STATUS, MN_TASKS, MN_CHAT, MN_TYPE, MN_MAP, MN_BUY, MN_SELL, MN_SHOP, MN_INN, MN_TAM, MN_CAPTAIN, MN_WREN, MN_WARP, MN_FRIENDS, MN_DEAD, MN_HELP, MN_QUIT, MN_JOBS, MN_SLOTS, MN_PICK, MN_STORY, MN_LOG, MN_BENCH, MN_STABLE, MN_COAT, MN_STEED, MN_SAY, MN_FOLK, MN_TOUR, MN_PLACES, MN_BEATS, MN_FOES, MN_GREET, MN_ASKED, MN_DEALS, MN_TRADE, MN_OFFER, MN_NUMBER, MN_WARES, MN_ADDWARE, MN_WARE, MN_LOOK, MN_TAKE, MN_SUPPORT };
static int act_page, slot_pick, menu, menu_from, pick_act = -1, last_act = -1, shop_npc;
static int menu_open(void);
/* phones and tablets: the picture turns with the device, or stays as the player likes it (GameActivity.java) */
#ifdef __ANDROID__
#include <jni.h>
enum { CAN_TURN = 1 };
#else
enum { CAN_TURN = 0 };
#endif
static int turn_how;
static const char *const TURNS[] = {"Turns with you", "Upright", "Flat"};
static void set_turn(void) {
#ifdef __ANDROID__
    JNIEnv *e = SDL_AndroidGetJNIEnv();
    jobject a = SDL_AndroidGetActivity();
    if (!e || !a) return;
    jclass c = (*e)->GetObjectClass(e, a);
    jmethodID m = (*e)->GetMethodID(e, c, "turn", "(I)V");
    if (m) (*e)->CallVoidMethod(e, a, m, (jint)turn_how); else (*e)->ExceptionClear(e);
    (*e)->DeleteLocalRef(e, c); (*e)->DeleteLocalRef(e, a);
#endif
}
static void save_options(void) { char t[80]; snprintf(t, sizeof t, "music %d\nscenes %d\nbehind %d\nturn %d\n", mu_on, scenes, behind, turn_how); write_file("options.txt", t); }
static void load_options(void) { char t[100]; int a = 1, b = 1, c = 0, d = 0; if (read_file("options.txt", t, sizeof t) && sscanf(t, "music %d scenes %d behind %d turn %d", &a, &b, &c, &d) >= 2) { turn_how = d > 0 && d < LEN(TURNS) ? d : 0; mu_on = a >= 0 && a < NVOLUMES ? a : 1; scenes = b != 0; behind = c != 0; } }
static int coat_pick;
static void stable_ask(const char *name) { Msg m; m_begin(&m, C_STABLE); w8(&m, coat_pick); wstr(&m, name); m_send(&m, to_host()); L.sent = now_s; }
static void open_menu(int m) { menu = m; sel = top = 0; typing = 0; if (m == MN_STEED) { typing = 1; snprintf(typed, sizeof typed, "%s", me.ride ? me.steed : COATS[coat_pick].name); type_max = 12; } if (m == MN_TYPE) { typing = 1; typed[0] = 0; type_max = 100; } }
static View *mine(void) { static View none; return my_ent >= 0 && V[my_ent].type ? &V[my_ent] : &none; }
static int engaged(void) { return (mine()->flags & EF_ENGAGED) != 0; }
static float vdist(const View *e) { return hypotf(e->nx - my_x, e->ny - my_y); }
static int in_view(const View *e) { float sx, sy, dp; return cam_see(e->x, e->y, 0, &sx, &sy, &dp) > 0 && dp < bc.dist + 260 && sx > -8 && sx < VWw + 8; }
static void next_target(int step) {
    if (mine()->fly) return;
    int best = -1;
    float here = target >= 0 && V[target].type == E_MOB ? vdist(&V[target]) + target * 0.001f : -1, bd = 1e9f, nd = 1e9f;
    int nearest = -1;
    for (int i = FIRSTMOB; i < MAXENT; i++) if (V[i].type == E_MOB && !(V[i].flags & EF_DEAD) && V[i].zone == my_zone && (bc.on ? in_view(&V[i]) : fabsf(V[i].x - cam_x - VWw / 2) < VWw / 2 + 8 && fabsf(V[i].y - cam_y - VWh / 2) < VWh / 2 + 8)) {
        float d = vdist(&V[i]) + i * 0.001f;
        if (d < nd) { nd = d; nearest = i; }
        float k = step > 0 ? d - here : here - d;
        if (i != target && k > 0 && k < bd) { bd = k; best = i; }
    }
    target = here < 0 || best < 0 ? nearest : best;
    if (target >= 0) snd_move();
    if (engaged() && target >= 0) ask(C_ENGAGE, target, 0);
}
static int npc_here(void) { if (mine()->fly) return -1; for (int i = 0; i < NNPCS; i++) if (NPCS[i].zone == my_zone && hypotf(my_x - NPCS[i].x * TILE - 8, my_y - NPCS[i].y * TILE - 12) < (my_zone == Z_ROOMS ? 42 : 30)) return i; return -1; }
static int waystone_here(void) { const Zone *z = &ZN[my_zone]; if (mine()->fly) return -1; for (int i = 0; i < z->npr; i++) if (z->pr[i].kind == PR_WAYSTONE && hypotf(my_x - z->pr[i].x, my_y - z->pr[i].y) < 30) return i; return -1; }
static const char *said_line;
static int guest = -1;                                  /* whoever we are talking to stands beside the window */
static double guest_t;
static void sayings(void) {                             /* Aldith has nothing to sell */
    static const char *const s[] = {"Aldith: \"Stay by the light a while. It's only a light, but it's company.\"", "Aldith: \"We say everyone's name of an evening. Yours is on the list now.\"", "Aldith: \"Take the high road slowly. The ice is older than the road.\"", "Aldith: \"Have you eaten?\""};
    static int k;
    said_line = s[me.story >= NBEATS && k++ % 2 == 0 ? 3 : k++ % 3] + 8;
}
static const u8 TALK[NNPCS] = {MN_CAPTAIN, MN_SHOP, MN_SHOP, MN_INN, MN_TAM, MN_WREN, MN_STABLE, MN_SHOP, MN_SHOP, MN_NONE, MN_SHOP};
static void talk(int n) {
    guest = n; guest_t = now_s;
    if (tale_talk(n)) { snd_ok(); return; }
    shop_npc = n; snd_ok();
    if (n == N_ALDITH) { sayings(); open_menu(MN_SAY); return; }
    open_menu(is_folk(n) || errand_mark(n) == 2 ? MN_FOLK : TALK[n]);
}
/* someone at home: a word, what they'd like done or are waiting for, and what they sell */
static int folk_shop(int n) { return n == N_NELL || n == N_SELA || n == N_BRAN; }
static const char *folk_thanks;                         /* what they said when it was done, until we leave them */
static void run_folk(int x, int y, int w) {
    enum { BUY = 100, SELL, OTHER };
    static int who;
    static char what[NERRANDS][400];
    int n = shop_npc, low = 0;
    if (n != who) { who = n; folk_thanks = NULL; }
    rows_clear();
    const char *says = folk_thanks ? folk_thanks : is_folk(n) ? folk_says(n, me.story) : "";
    if (says[0]) { row_v[nrows] = -1; row(says, "Listen"); }
    for (int i = 0; i < NERRANDS; i++) {
        const Errand *a = &ERRANDS[i];
        int mine_ = a->who == n, ends = errand_ends(i) == n;
        if (ends && errand_ready(i)) { row_v[nrows] = i; snprintf(what[i], sizeof what[i], "%s. For this: %d marks%s%s.", a->title, a->marks, a->item ? " and " : "", a->item ? ITEMS[a->item].name : ""); Row *r = row(what[i], "%s", a->kind == EK_CARRY ? "This is for you" : a->kind == EK_BRING ? "Here you are" : "It's done"); snprintf(r->r, sizeof r->r, "Finish"); }
        else if (mine_ && (me.er[i] == ER_ON || me.er[i] == ER_READY)) { row_v[nrows] = -1; snprintf(what[i], sizeof what[i], "%s", a->ask); Row *r = row(what[i], "%s", a->title); if (a->kind == EK_CARRY) snprintf(r->r, sizeof r->r, "On the way"); else snprintf(r->r, sizeof r->r, "%d of %d", a->kind == EK_BRING ? me.bag[a->what] : me.ern[i], a->need); }
        else if (mine_ && errand_offer(i)) { low = me.lvl[me.job] < a->lvl; row_v[nrows] = i; if (low) snprintf(what[i], sizeof what[i], "Come back at level %d.", a->lvl); else snprintf(what[i], sizeof what[i], "%s", a->ask); Row *r = row(what[i], "%s", a->title); snprintf(r->r, sizeof r->r, low ? "" : "Take it"); r->off = low; }
    }
    if (folk_shop(n)) { row_v[nrows] = BUY; row(n == N_NELL ? "Bread, stew, and whatever else keeps you going." : n == N_SELA ? "Draughts and herbs, made this morning." : "Whatever a boat might need, or whoever comes off it.", "Buy"); row_v[nrows] = SELL; row("Sell what you don't need.", "Sell"); }
    if (TALK[n]) { row_v[nrows] = OTHER; row(NULL, "Something else"); }
    row_v[nrows] = -2; row(NULL, "Goodbye");
    int c = choose(x, y, w, 290, NPCS[n].name), v = c >= 0 ? row_v[c] : 0;
    if (c == -2 || (c >= 0 && v == -2)) { folk_thanks = NULL; menu = MN_NONE; }
    else if (c >= 0 && v == BUY) open_menu(MN_BUY);
    else if (c >= 0 && v == SELL) open_menu(MN_SELL);
    else if (c >= 0 && v == OTHER) open_menu(TALK[n]);
    else if (c >= 0 && v >= 0) { if (me.er[v] != ER_NONE) folk_thanks = ERRANDS[v].thanks; ask(C_ERRAND, v, 0); open_menu(MN_FOLK); snd_ok(); }
}
static void do_act(int a) {
    const Act *A = &ACTS[a];
    last_act = a;
    if (A->target == TG_ALLY || A->target == TG_FALLEN) { pick_act = a; open_menu(MN_ALLY); return; }
    if (A->target == TG_ENEMY && target < 0) next_target(1);
    ask(C_ACT, a, A->target == TG_ENEMY ? (target >= 0 ? target : 255) : my_ent);
    if (A->target == TG_ENEMY && target >= 0 && !engaged() && A->kind == K_ART) ask(C_ENGAGE, target, 0);
}
static int greet_here(void);
static void greet(int who);
/* The quick skills: hold L2 or R2 for four each on A, B, X and Y. A short press
   of L2 or R2 alone still opens the bag or the map. On a keyboard 3 to 0 are
   the eight; on a touch screen the row of buttons is. */
static const u8 QB[4] = {EB_A, EB_B, EB_X, EB_Y};
static const char *const QN[4] = {"A", "B", "X", "Y"};
static int quick_side = -1, quick_used;
static float quick_held;
static int quick_slot_at(int k, int *x, int *y, int *w, int *h) {       /* the touch screen's row */
    int cell = clampi((eg.w - 164) / NQUICK, 40, 70), at = eg.w / 2 - 4 * cell - 10;     /* clear of the B button */
    if (at > eg.w - 156 - NQUICK * cell) at = eg.w - 156 - NQUICK * cell;
    *w = cell - 4; *h = 40; *x = at + k * cell; *y = eg.h - 74;
    if (upright) { *w = 113; *h = 38; *x = 8 + k % 4 * 117; *y = eg.h - 382 + k / 4 * 42; }
    return me.quick[k] > 0;
}
static int quick_touch(float x, float y) { for (int k = 0; k < NQUICK; k++) { int X, Y, w, h; if (quick_slot_at(k, &X, &Y, &w, &h) && x >= X && x < X + w + 4 && y >= Y - 4 && y < Y + h + 4) return k; } return -1; }
static void quick_do(int k) {
    int a = me.quick[k] - 1;
    if (a < 0) { add_log(LC_SYS, "Nothing on that button yet: open Actions, hold L2 or R2 on a skill, and press the button."); snd_no(); }
    else if (!knows(&me, a)) { add_log(LC_SYS, "You have to learn that first."); snd_no(); }
    else { do_act(a); snd_ok(); }
}
/* 1 while the triggers have the buttons */
static int quick_input(void) {
    static const u8 tr[2] = {EB_L2, EB_R2};
    if (quick_key >= 0) { int k = quick_key; quick_key = -1; quick_do(k); return 1; }
    if (quick_side < 0) { for (int s = 0; s < 2; s++) if (eg_pressed(tr[s])) { quick_side = s; quick_used = 0; quick_held = 0; } if (quick_side < 0) return 0; }
    quick_held += eg.dt;
    if (!eg_held(tr[quick_side])) {
        if (!quick_used && quick_held < 0.35f) { open_menu(quick_side ? MN_MAP : MN_BAG); snd_ok(); }
        quick_side = -1;
        return 1;
    }
    for (int b = 0; b < 4; b++) if (eg_pressed(QB[b])) { quick_used = 1; quick_do(quick_side * 4 + b); }
    return 1;
}
/* coming down: first to the nearest ground that carries, then the host is asked */
static float land_x, land_y, land_t;
static int land_then;                                   /* and out of the saddle too */
static void land_now(int then) {
    float x = my_x, y = my_y;
    if (mine()->perch) { ask(C_RIDE, 3, 0); return; }
    if (landing || !mine()->fly) return;
    if (!find_ground(&ZN[my_zone], &x, &y)) { add_log(LC_BAD, "No ground near enough to come down on."); snd_no(); return; }
    landing = 1; land_x = x; land_y = y; land_t = 0; land_then = then;
}
/* in the air: steer, turn the view, come down */
static void fly_input(void) {
    if (follow) turn_in = eg.rx + eg_held(EB_R) - eg_held(EB_L);
    if (tap_x >= 0) tap_x = -1;
    if (mine()->perch) { if (eg_pressed(EB_X)) ask(C_RIDE, 3, 0); return; }
    if (eg_pressed(EB_X)) land_now(0); else if (eg_pressed(EB_Y)) land_now(1);
}
static int land_tick(void) {
    static float asked;
    if (!mine()->fly) { landing = 0; return 0; }
    if (!landing) return 0;
    float dx = land_x - my_x, dy = land_y - my_y, l = hypotf(dx, dy), s = FLY_SPEED * 0.7f * eg.dt;
    if (l > 0.5f) { if (s > l) s = l; my_x += dx / l * s; my_y += dy / l * s; my_moving = 1; land_t = 0; asked = 0.25f; return 1; }
    my_moving = 0; land_t += eg.dt;
    if ((asked -= eg.dt) < 0) { asked = 0.4f; ask(C_RIDE, land_then ? 0 : 3, 0); }      /* (once it knows where we are) */
    if (land_t > 3) landing = 0;
    return 1;
}
/* flown up against the wilds: say where the way does go on */
static void border_say(void) {
    static double said = -99;
    static const char *const SIDE[4] = {"west", "east", "north", "south"};
    const Zone *z = &ZN[my_zone];
    int at = 0, n = 0;
    char s[160];
    for (int k = 0; k < 4; k++) if (border_dist(z, k, my_x, my_y) < BORDER_AT) at |= border_way(z, k) ? 2 : 1;
    if (at != 1 || now_s - said < 12) return;
    said = now_s; s[0] = 0;
    for (int k = 0; k < 4; k++) { const Exit *q = border_way(z, k); if (q && !indoors(q->to)) snprintf(s + strlen(s), sizeof s - strlen(s), "%s%s to the %s", n++ ? ", " : "", ZONE_NAMES[q->to], SIDE[k]); }
    char t[220]; snprintf(t, sizeof t, "Only wilds lie that way. From here you can fly on to %s.", s);
    add_log(LC_SYS, t);
}
static void play_input(void) {
    View *m = mine();
    float dx = eg.ax, dy = eg.ay;
    int dead = m->flags & EF_DEAD;
    if (dead && !menu) open_menu(MN_DEAD);
    if (!dead && menu == MN_DEAD) menu = MN_NONE;
    if (target >= 0 && (!V[target].type || V[target].zone != my_zone || (V[target].type == E_MOB && V[target].flags & EF_DEAD))) target = -1;
    if (m->flags & EF_ENGAGED && m->target >= FIRSTMOB && m->target < MAXENT && target < 0) target = m->target;
    my_moving = 0; turn_in = walk_vx = 0;
    if (!menu && fish_input(eg.dt)) return;
    if (land_tick()) return;
    if (menu || dead || my_ent < 0) { if (menu && menu != MN_ACT && menu != MN_ALLY) return; dx = dy = 0; }
    /* walking; in a fight, step up to the target by ourselves when no direction is held */
    float l = hypotf(dx, dy), speed = m->perch ? 78 : m->fly ? FLY_SPEED : m->ride ? RIDE_SPEED : 78;
    if (m->buffs & 1 << B_STUN) l = 0;
    if (l > 0.3f) { dx /= l; dy /= l; walk_vx = dx; if (bc.on) { float vx = dx, vy = dy; cam_unturn(vx, vy, &dx, &dy); } }
    else if (engaged() && target >= FIRSTMOB && m->kind != J_MENDER && m->kind != J_KINDLER && !(m->flags & EF_CAST) && !dead) {
        View *e = &V[target];
        float d = vdist(e), want = JOBS[m->kind].range + MOBS[e->kind].radius - 6;
        if (d > want) { dx = (e->nx - my_x) / d; dy = (e->ny - my_y) / d; l = 1; } else l = 0;
    } else l = 0;
    if (l > 0.3f && !dead) {
        float ox = my_x, oy = my_y;
        if (m->perch) perch_move(my_zone, &my_x, &my_y, dx * speed * eg.dt, dy * speed * eg.dt); else (m->fly ? air_move : slide_move)(&ZN[my_zone], &my_x, &my_y, dx * speed * eg.dt, dy * speed * eg.dt);
        my_moving = 1;
        my_dir = fabsf(dx) > fabsf(dy) * 0.9f ? (dx < 0 ? 2 : 3) : dy < 0 ? 1 : 0;
        for (int i = 0; i < ZN[my_zone].nex; i++) {      /* a barred stair: up to its edge and no further. (There the world looks who has the key) */
            const Exit *q = &ZN[my_zone].ex[i];
            if (q->key && my_x >= q->x * TILE && my_x < (q->x + q->w) * TILE && my_y >= q->y * TILE && my_y < (q->y + q->h) * TILE - 10) { my_x = ox; my_y = oy; }
        }
        if (m->fly && !m->perch) border_say();
    }
    if (menu) { quick_side = quick_key = -1; return; }
    if (pad_ride) { pad_ride = 0; if (me.ride && !m->ride && !indoors(my_zone)) ask(C_RIDE, 1, 0); return; }
    if (m->fly) { fly_input(); return; }
    if (quick_input()) return;
    if (tap_x >= 0) {                                    /* a tap on someone */
        float tap_at_x = (float)tap_x, tap_at_y = (float)tap_y, wx = tap_x / 2.0f + cam_x, wy = tap_y / 2.0f + cam_y;
        tap_x = -1;
        int hit = -1;
        float bd = 26;
        for (int i = FIRSTMOB; i < MAXENT; i++) if (V[i].type == E_MOB && !(V[i].flags & EF_DEAD) && V[i].zone == my_zone) { lens_at(V[i].x, V[i].y); float d = bc.on ? hypotf(tap_at_x / 2 - lx(V[i].x), tap_at_y / 2 - ly(V[i].y - 12)) / fmaxf(ln.k, 0.3f) : hypotf(wx - V[i].x, wy - V[i].y + 12); if (d < bd) { bd = d; hit = i; } }
        for (int i = 0; i < NNPCS; i++) if (NPCS[i].zone == my_zone && npc_here() == i && (lens_at(NPCS[i].x * TILE + 8, NPCS[i].y * TILE + 12), hypotf(tap_at_x / 2 - lx(NPCS[i].x * TILE + 8), tap_at_y / 2 - ly(NPCS[i].y * TILE - 4)) < 20 * fmaxf(ln.k, 1))) { talk(i); return; }
        for (int i = 0; i < FIRSTMOB && hit < 0 && !engaged(); i++) if (i != my_ent && V[i].type == E_PLAYER && V[i].zone == my_zone && !V[i].fly && vdist(&V[i]) < DEAL_REACH - 6 && (lens_at(V[i].x, V[i].y), hypotf(tap_at_x / 2 - lx(V[i].x), tap_at_y / 2 - ly(V[i].y - 16)) < 18 * fmaxf(ln.k, 1))) { greet(i); return; }
        if (hit >= 0) { if (hit == target) { if (!engaged()) { ask(C_ENGAGE, target, 0); snd_ok(); } else open_menu(MN_ACT); } else { target = hit; snd_move(); if (engaged()) ask(C_ENGAGE, target, 0); } }
        return;
    }
    if (follow) {                                       /* a touch of L or R picks a target, held they turn the camera */
        static float held[2];
        turn_in = eg.rx;
        for (int k = 0; k < 2; k++) {
            int b = k ? EB_R : EB_L;
            if (eg_held(b)) { held[k] += eg.dt; if (held[k] > 0.2f) turn_in += k ? 1 : -1; }
            else { if (held[k] > 0 && held[k] <= 0.2f) next_target(k ? 1 : -1); held[k] = 0; }
        }
    } else {
        if (eg_pressed(EB_R)) next_target(1);
        if (eg_pressed(EB_L)) next_target(-1);
    }
    if (eg_ok()) {
        int n = npc_here(), w = waystone_here(), g = pick_here();
        if (!engaged() && n >= 0) talk(n);
        else if (!engaged() && w >= 0 && fight_t <= 0) { open_menu(MN_WARP); snd_ok(); }
        else if (!engaged() && g >= 0 && (target < 0 || vdist(&V[target]) > 90)) ask(C_PICK, g & 255, g >> 8);
        else if (target < 0 && greet_here() >= 0) greet(greet_here());
        else if (!engaged() && target < 0 && has_rod() && fight_t <= 0 && water_here()) cast_out();
        else if (!engaged() && target >= FIRSTMOB) { ask(C_ENGAGE, target, 0); snd_ok(); }
        else if (!engaged() && target < 0) { next_target(1); if (target < 0) { open_menu(MN_ACT); snd_ok(); } }
        else { open_menu(MN_ACT); snd_ok(); }
    } else if (eg_back()) { if (engaged()) { ask(C_ENGAGE, 255, 0); snd_back(); } else if (target >= 0) { target = -1; snd_back(); } }
    else if (eg_pressed(EB_X) && m->ride) { if (me.wings && !indoors(my_zone)) ask(C_RIDE, 2, 0); }
    else if (eg_pressed(EB_X)) { if (last_act >= 0 && knows(&me, last_act)) do_act(last_act); else { open_menu(MN_ACT); snd_ok(); } }
    else {                                              /* Y rests; held, it calls your vesperwing; in the saddle it gets you down */
        static float y_held = -1;
        if (eg_pressed(EB_Y)) { if (m->ride) { ask(C_RIDE, 0, 0); y_held = -1; } else if (!me.ride || engaged() || indoors(my_zone)) ask(C_REST, 0, 0); else y_held = 0; }
        else if (y_held >= 0 && (y_held += eg.dt) > 0.35f) { ask(C_RIDE, 1, 0); y_held = -1; }
        else if (y_held >= 0 && !eg_held(EB_Y)) { ask(C_REST, 0, 0); y_held = -1; }
    }
}
/* on a touch screen the buttons say what they do here */
static const char *pad_says(int b, const char *s) {
    if (!playing || my_ent < 0) return b == PB_RIDE ? NULL : s;
    View *m = mine();
    int n = npc_here(), fight = engaged();
    switch (b) {
    case EB_A: return fs.st ? "Reel" : fight ? "Act" : m->fly ? "" : n >= 0 ? "Talk" : waystone_here() >= 0 ? "Travel" : pick_here() >= 0 && target < 0 ? "Pick" : target < 0 && greet_here() >= 0 ? "Greet" : target >= 0 ? "Fight" : has_rod() && fight_t <= 0 && water_here() ? "Fish" : "Act";
    case EB_B: return fs.st || fight ? "Stop" : "Back";
    case EB_X: return m->perch ? "Down" : m->fly ? "Land" : m->ride ? me.wings && !indoors(my_zone) ? "Fly" : "" : "Again";
    case EB_Y: return m->ride ? "Down" : "Rest";
    case PB_RIDE: return me.ride && !m->ride && !fight && !indoors(my_zone) ? "Ride" : NULL;
    default: return s;
    }
}
static const char *con_text(int lvl) { int d = lvl - me.lvl[me.job]; return d <= -5 ? "Too easy" : d <= -3 ? "Easy" : d <= -1 ? "Fair" : d == 0 ? "An even match" : d <= 2 ? "Tough" : d <= 4 ? "Very tough" : "Deadly"; }
static Col con_col(int lvl) { int d = lvl - me.lvl[me.job]; return d <= -5 ? FAINT : d <= -1 ? RGB(150, 226, 150) : d == 0 ? INK : d <= 2 ? RGB(255, 206, 110) : RGB(255, 120, 96); }

/* what is on the quick buttons: both sides small in a fight, the held one large */
static void quick_box(int k, int x, int y, int w, int h, const char *key) {
    int a = me.quick[k] - 1;
    View *m = mine();
    eg_rect(x, y, w, h, RGBA(28, 22, 38, 214));
    if (key) eg_text(eg.f_small, key, x + 8, y + h / 2 - 11, GOLD, 0);
    if (a < 0) { eg_text(eg.f_tiny, "empty", x + (key ? 28 : 6), y + h / 2 - 8, FAINT, 0); return; }
    const Act *A = &ACTS[a];
    int no = !knows(&me, a) || rec[a] || (A->kind == K_ART ? m->focus < 100 : m->mp < A->mp);
    u32 ec = A->kind == K_ART ? PX(255, 200, 110) : A->elem ? elem_col(A->elem) : PX(200, 180, 240);
    eg_rect(x, y, 3, h, no ? RGB(90, 80, 96) : RGB(ec >> 16 & 255, ec >> 8 & 255, ec & 255));
    if (key) {
        eg_text(eg.f_small, A->name, x + 28, y + h / 2 - 11, no ? FAINT : INK, 0);
        char b[20] = "";
        if (rec[a]) snprintf(b, sizeof b, "%ds", rec[a]); else if (A->mp) snprintf(b, sizeof b, "%d", A->mp);
        if (b[0]) eg_text(eg.f_small, b, x + w - 8, y + h / 2 - 11, no ? FAINT : MPC, 2);
    } else {
        char n[24];
        snprintf(n, sizeof n, "%s", A->name);
        char *s = strchr(n, ' ');
        if (w > 100) s = NULL;                          /* room for the whole name */
        if (s) *s++ = 0;
        if (rec[a]) { char b[8]; snprintf(b, sizeof b, "%ds", rec[a]); eg_text(eg.f_small, b, x + w / 2, y + 9, FAINT, 1); }
        else { eg_text(eg.f_tiny, n, x + w / 2 + 1, y + (s ? 3 : 12), no ? FAINT : INK, 1); if (s) eg_text(eg.f_tiny, s, x + w / 2 + 1, y + 20, no ? FAINT : INK, 1); }
    }
}
static void draw_quick(void) {
    if (menu) return;
    if (touch_on) { for (int k = 0; k < NQUICK; k++) { int x, y, w, h; if (quick_slot_at(k, &x, &y, &w, &h)) quick_box(k, x, y, w, h, NULL); } return; }
    if (quick_side < 0 || quick_held < 0.08f) return;
    int w = 208, h = 34, x = eg.w / 2 - w - 3, y = eg.h - 36 - 2 * (h + 4) - 24;
    eg_rect(x - 8, y - 26, w * 2 + 22, 2 * (h + 4) + 30, RGBA(16, 10, 22, 170));
    eg_text(eg.f_tiny, quick_side ? "R2 and..." : "L2 and...", eg.w / 2, y - 20, GOLD, 1);
    for (int b = 0; b < 4; b++) quick_box(quick_side * 4 + b, x + b % 2 * (w + 6), y + b / 2 * (h + 4), w, h, QN[b]);
}

/* footfalls and dust, and the beat of wings */
static void ride_on(float dt) {
    static float beat;
    if (!mine()->ride || !my_moving) { beat = 0.1f; return; }
    if ((beat -= dt) > 0) return;
    static int odd;
    odd = !odd;
    if (mine()->fly) { beat = RIDE[GO_FLY].len; sfx(SX_WHOOSH, 0.16f, 0, 0); return; }
    beat = RIDE[GO_RUN].len / 2; sfx(SX_HOOF, odd ? 0.24f : 0.19f, 0, 0);
    int g = tile_at(&ZN[my_zone], (int)my_x / TILE, (int)my_y / TILE);
    for (int i = 0; i < 3; i++) spark(my_x + (eg_rand() - 0.5f) * 20, my_y + eg_rand() * 3, (eg_rand() - 0.5f) * 30, -12 - eg_rand() * 14, 0.45f, g == T_PATH ? PX(222, 196, 150) : g == T_COBBLE || g == T_BRIDGE ? PX(200, 196, 200) : PX(150, 180, 100), 2);
}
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
    if (meal) { char f[20]; SDL_Rect d = {8, y, 20, 20}; SDL_RenderCopy(eg.ren, icon_tex[meal], NULL, &d); snprintf(f, sizeof f, "%d min", meal_min); shade_text(eg.f_tiny, f, 32, y + 2, SOFT, 0); }
    /* the target, top middle */
    if (target >= 0 && V[target].type == E_MOB) {
        View *e = &V[target];
        int w = 270, x = eg.w / 2 - w / 2 + 40, Y = 0;
        if (upright) { w = eg.w - 210; x = 204; Y = 26; }
        eg_rect(x, Y + 8, w, e->link ? 64 : 46, RGBA(28, 22, 38, 190));
        char b[80];
        snprintf(b, sizeof b, "%s", MOBS[e->kind].name);
        eg_text(eg.f_small, b, x + 8, Y + 9, INK, 0);
        if (!is_boss(e->kind)) eg_text(eg.f_tiny, con_text(e->lvl), x + w - 8, Y + 13, con_col(e->lvl), 2); else eg_text(eg.f_tiny, 16 + eg_text_w(eg.f_small, b) + eg_text_w(eg.f_tiny, "Bring friends") < w ? "Bring friends" : "Group", x + w - 8, Y + 13, RGB(255, 120, 96), 2);
        bar(x + 8, Y + 32, w - 16, 12, e->part, HPC);
        if (e->link >> 4) { snprintf(b, sizeof b, "%s spells burst!", ELEMS[clampi(e->link >> 4, 0, 4)]); eg_text(eg.f_small, b, x + w / 2, Y + 47, LOGC[LC_LINK], 1); }
        else if (e->link) { int p = clampi(e->link, 1, 3); snprintf(b, sizeof b, "%s open: %s links", PROPS[p], PROPS[p % 3 + 1]); eg_text(eg.f_small, b, x + w / 2, Y + 47, LOGC[LC_LINK], 1); }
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
    if (chain_n > 0 && chain_s > 0) { snprintf(b, sizeof b, "Chain %d  %ds", chain_n, chain_s); shade_text(eg.f_tiny, b, eg.w - 10, upright ? 102 : 44, GOLD, 2); }
    /* the next step of the story, under it: at length while it is new, and when nothing else is going on */
    if (me.story > 0 && me.story < NBEATS && !engaged() && !menu && target < 0) {
        const Beat *s = &STORY[me.story];
        if (s->need > 1) snprintf(b, sizeof b, "%s: %d of %d", s->goal, me.story_n, s->need); else snprintf(b, sizeof b, "%s", s->goal);
        int gw = eg_text_w(eg.f_small, b);
        if (upright) {                                  /* beside the party, in as many lines as it takes */
            int gh = wrap(eg.f_small, b, 0, 0, eg.w - 240, INK, 0);
            eg_rect(204, 34, eg.w - 210, gh + 6, RGBA(28, 22, 38, 150)); gem(216, 47, 5, GOLD);
            wrap(eg.f_small, b, 228, 36, eg.w - 240, tale_goal_t < 8 && (int)(tale_goal_t * 3) & 1 ? GOLD : INK, 1);
        } else {
        gem(eg.w - (touch_on ? 80 : 20) - gw, 73, 5, GOLD);
        shade_text(eg.f_small, b, eg.w - (touch_on ? 70 : 10), 62, tale_goal_t < 8 && (int)(tale_goal_t * 3) & 1 ? GOLD : INK, 2);
        }
    }
    /* what was said and done, bottom left */
    int lines = 0, lw = touch_on ? 360 : 440, ly = eg.h - (touch_on && !menu ? 78 : 32), x0 = touch_on ? eg.w / 2 - 190 : 8;
    if (upright) { lw = eg.w - 16; x0 = 8; if (touch_on && !menu) ly = eg.h - 390; }
    for (int i = nlogs - 1; i >= 0 && lines < (SCENE ? 3 : 5); i--) {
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
    if (fs.st && fs.st != FS_SHOW) hint = fs.st == FS_WAIT ? "Wait for the float to go under     B  Stop" : "A  Reel     B  Cut the line";
    else if (engaged()) hint = "A  Actions     L2/R2  Quick skills     X  Repeat     B  Stop";
    else if (mine()->perch) hint = follow ? "X  Go down     L/R  Turn     START  Menu" : "X  Go down     START  Menu";
    else if (mine()->fly) hint = landing ? "Coming down" : follow ? "X  Land     Y  Land and get down     L/R  Turn     START  Menu" : "X  Land     Y  Land and get down     START  Menu";
    else if (n >= 0) { snprintf(hb, sizeof hb, "A  Talk to %s     START  Menu     SELECT  Chat", NPCS[n].name); hint = hb; }
    else if (waystone_here() >= 0) hint = "A  Waystone     Y  Rest     START  Menu     SELECT  Chat";
    else if (pick_here() >= 0) { snprintf(hb, sizeof hb, "A  Pick up %s     Y  Rest     START  Menu", ITEMS[PICKS[pick_here()].item].name); hint = hb; }
    else if (target < 0 && greet_here() >= 0) { snprintf(hb, sizeof hb, "A  Greet %s     Y  Rest     START  Menu     SELECT  Chat", V[greet_here()].name); hint = hb; }
    else if (target >= 0) hint = "A  Fight     L/R  Target     B  Let go     Y  Rest";
    else if (fs.st == FS_NONE && water_here()) hint = has_rod() ? "A  Fish     L/R  Target     Y  Rest     START  Menu" : "Pell sells fishing rods     Y  Rest     START  Menu";
    else if (mine()->ride) { snprintf(hb, sizeof hb, me.wings && !indoors(my_zone) ? "X  Fly     Y  Get down     START  Menu     SELECT  Chat" : "Y  Get down     START  Menu     SELECT  Chat"); hint = hb; }
    else if (me.ride && !indoors(my_zone)) { snprintf(hb, sizeof hb, "Y  Rest, hold: call %s     L/R  Target     START  Menu", me.steed); hint = hb; }
    else hint = follow ? "L/R  Target, hold to turn     Y  Rest     START  Menu" : "L/R  Target     Y  Rest     START  Menu     SELECT  Chat";
    if (!touch_on && upright) { eg_rect(0, eg.h - 62, eg.w, 34, RGBA(28, 22, 38, 214)); wrap(eg.f_tiny, hint_text(hint), 12, eg.h - 60, eg.w - 24, SOFT, 1); }
    else if (!touch_on) eg_text(eg.f_small, hint_text(hint), 12, eg.h - 24, SOFT, 0);
    snprintf(b, sizeof b, "%u marks", me.marks);
    if (touch_on && fs.st == FS_WAIT) shade_text(eg.f_small, "Wait for the float to go under", eg.w / 2, upright ? eg.h - 412 : eg.h - 26, SOFT, 1);
    if (touch_on || upright || eg_text_w(eg.f_small, hint_text(hint)) + eg_text_w(eg.f_small, b) < eg.w - 40) eg_text(eg.f_small, b, eg.w - 10, eg.h - 24, GOLD, 2);
    draw_quick();
    /* casting */
    if (cast_act < NACTS) { int w = 200, x = eg.w / 2 - w / 2, Y = upright ? eg.h - 426 : 330; eg_rect(x - 6, Y, w + 12, 34, RGBA(28, 22, 38, 210)); eg_text(eg.f_small, ACTS[cast_act].name, eg.w / 2, Y, INK, 1); bar(x, Y + 21, w, 8, cast_pct / 100.0f, MPC); }
    if (L.retry_until) { window(eg.w / 2 - 170, 200, 340, 60, NULL); eg_text(eg.f_small, "Lost the host. Finding the world again...", eg.w / 2, 220, INK, 1); }
    if (banner_t > 0) {
        banner_t -= eg.dt;
        float k = clampf(banner_t * 2, 0, 1);
        Col c = GOLD, c2 = INK;
        c.a = (u8)(((int)(k * 8)) * 31); c2.a = c.a;
        int Y = upright ? 190 : 98;
        TTF_Font *bf = eg_text_w(eg.f_big, banner) > eg.w - 12 ? eg.f_med : eg.f_big;
        if (c.a > 0) { eg_text(bf, banner, eg.w / 2 + 2, Y + 3, RGBA(16, 10, 22, c.a), 1); eg_text(bf, banner, eg.w / 2, Y, c, 1); if (banner2[0]) eg_text(eg.f_med, banner2, eg.w / 2, Y + 48, c2, 1); }
    }
    if (touch_on && !menu) {
        Pad p[10];
        int np = pads(p);
        for (int i = 0; i < np; i++) { int on = eg_touch_down >> p[i].b & 1; eg_circle(p[i].x, p[i].y, p[i].r, on ? RGBA(255, 190, 100, 190) : RGBA(30, 22, 40, 140)); eg_ring(p[i].x, p[i].y, p[i].r, 2, RGBA(255, 220, 160, 150)); eg_text(p[i].r > 30 && !p[i].s[1] ? eg.f_med : eg.f_tiny, p[i].s, p[i].x, p[i].y - (p[i].r > 30 && !p[i].s[1] ? 15 : 8), INK, 1); }
        if (!stick_on) { int X = upright ? 96 : 92, Y = eg.h - (upright ? 150 : 128); eg_ring(X, Y, 50, 2, RGBA(255, 220, 160, 70)); eg_circle(X, Y, 20, RGBA(255, 220, 160, 50)); }
        for (int i = 0; i < 8; i++) if (fing[i].on && fing[i].kind == 1) { eg_ring(fing[i].x0, fing[i].y0, 50, 3, RGBA(255, 220, 160, 120)); eg_circle(fing[i].x0 + eg_touch_x * 40, fing[i].y0 + eg_touch_y * 40, 22, RGBA(255, 220, 160, 130)); }
    }
}

/* ---------- typing without a keyboard ---------- */
static const char *const KEYROWS[] = {"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm,.?", "-!:"};
static int key_x, key_y, key_up = 1;
/* 1 when done, -1 when given up */
static int type_screen(const char *title, const char *help) {
    int w = 560, x = eg.w / 2 - w / 2, y = 84, cw = 52, ch = 46, H = 356;
    if (upright) { cw = 43; ch = 60; H = 426; }
    to_sheet(&x, &y, &w, H);
    window(x, y, w, H, title);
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
        eg_text(strlen(lab) > 1 ? eg.f_small : eg.f_med, lab, kx + kw / 2, ky + (ch - 46) / 2 + (strlen(lab) > 1 ? 9 : 5), INK, 1);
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
    if (!touch_on) eg_text(eg.f_tiny, hint_text(help), eg.w / 2, y + H - 30, SOFT, 1);
    if (press == 3 || eg_pressed(EB_START) || type_done) { type_done = 0; snd_ok(); return 1; }
    if (eg_back()) { snd_back(); return -1; }
    if (touch_on) { eg_rect(x + w - 46, y + 2, 44, 26, RGBA(150, 70, 60, 220)); eg_text(eg.f_small, "X", x + w - 24, y + 4, INK, 1); }
    if (touch_on && tapped(x + w - 60, y - 14, 66, 48)) return -1;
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
            int here = in_shop(it) && (shop_npc == N_SMITH ? I->kind == IK_WEAPON && I->jobs & JB(me.job) : shop_npc == N_NELL || shop_npc == N_SELA ? I->kind == IK_USE : I->kind != IK_WEAPON);
            if (!here) continue;
        } else if (!me.bag[it]) continue;
        int k = nrows;
        if (k >= LEN(rows) - 1) break;
        item_help(it, help_buf[k], sizeof help_buf[k]);
        Row *r = row(help_buf[k], "%s", I->name);
        r->icon = it; row_v[k] = it;
        if (mode == 1) { snprintf(r->r, sizeof r->r, "Lv%d  %d", I->lvl, I->price); r->off = me.marks < (u32)I->price; }
        else if (mode == 2) snprintf(r->r, sizeof r->r, "x%d  %d", me.bag[it], sells_for(it));
        else { if (worn) snprintf(r->r, sizeof r->r, "worn"); else if (me.bag[it] > 1 || I->kind >= IK_USE) snprintf(r->r, sizeof r->r, "x%d", me.bag[it]); r->off = I->kind < IK_USE && !(I->jobs & JB(me.job)); }
    }
}
static void draw_map(void) {
    static SDL_Texture *mt[NZONES];
    int home = my_room(), mz = home >= 0 ? ROOMS[home].zone : my_zone, goal_room;      /* in a house: the land it stands in */
    const Zone *z = &ZN[mz];
    if (!mt[mz]) {
        u32 *b = malloc(sizeof(u32) * (size_t)(z->w * z->h));
        if (!b) return;
        for (int i = 0; i < z->w * z->h; i++) { static const u32 c[] = {PX(146, 166, 108), PX(214, 184, 134), PX(96, 142, 172), PX(196, 182, 172), PX(92, 82, 92), PX(150, 138, 156), PX(150, 106, 74), PX(182, 182, 112), PX(126, 122, 88), PX(228, 206, 156), PX(176, 214, 232), PX(112, 146, 190), [T_FLOOR] = PX(176, 132, 92), [T_RUG] = PX(96, 112, 160)}; b[i] = snowy(mz) && (z->t[i] == T_GRASS || z->t[i] == T_MEADOW) ? PX(238, 242, 250) : c[z->t[i]]; }
        for (int i = 0; i < z->npr; i++) if (z->pr[i].kind <= PR_PINE || z->pr[i].kind == PR_WILLOW) b[z->pr[i].y / TILE * z->w + z->pr[i].x / TILE] = PX(96, 130, 84);
        for (int i = 0; i < z->npr; i++) if (is_house(z->pr[i].kind)) { const Home *o = home_of(z->pr[i].kind); for (int Y = (z->pr[i].y - o->D) / TILE; Y <= z->pr[i].y / TILE; Y++) for (int X = (z->pr[i].x - o->W) / TILE; X <= (z->pr[i].x + o->W) / TILE; X++) if (X >= 0 && Y >= 0 && X < z->w && Y < z->h) b[Y * z->w + X] = PX(176, 92, 72); }
        mt[mz] = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, z->w, z->h);
        SDL_UpdateTexture(mt[mz], NULL, b, z->w * 4); SDL_SetTextureScaleMode(mt[mz], SDL_ScaleModeLinear);
        free(b);
    }
    float k = fminf(upright ? 8 : fminf(360.0f / z->h, 8), (float)(eg.w - (upright ? 30 : 60)) / z->w);      /* pixels to a tile */
    if (upright) k = fminf(k, (eg.h - 170.0f) / z->h);
    int w = (int)(z->w * k), h = (int)(z->h * k), x = eg.w / 2 - w / 2, y = upright ? (eg.h - h) / 2 : 56;
    window(x - 10, y - 32, w + 20, h + 66, ZONE_NAMES[mz]);
    SDL_Rect d = {x, y, w, h};
    SDL_RenderCopy(eg.ren, mt[mz], NULL, &d);
#define AT(px, py) x + (int)((px) * k / TILE), y + (int)((py) * k / TILE)
    for (int i = 0; i < z->npr; i++) { int kd = z->pr[i].kind, X = x + (int)(z->pr[i].x * k / TILE), Y = y + (int)(z->pr[i].y * k / TILE); if (kd == PR_WAYSTONE) { eg_rect(X - 4, Y - 5, 8, 10, RGB(20, 30, 50)); eg_rect(X - 3, Y - 4, 6, 8, RGB(120, 240, 230)); } if (kd == PR_MENHIR && k > 1) eg_rect(X - 1, Y - 2, 2, 4, RGB(110, 100, 124)); if (kd == PR_HOUSE || kd == PR_INN || kd == PR_SHOP || kd == PR_TENT || kd == PR_MILL || kd == PR_LIGHT) { int bw = kd == PR_INN ? 13 : is_house(kd) ? 9 : kd == PR_TENT ? 5 : 4, bh = kd == PR_INN ? 7 : is_house(kd) ? 5 : 3; eg_rect(X - bw * k / 2, Y - (bh - 1) * k, bw * k, bh * k, RGB(170, 92, 74)); } if (kd == PR_BEACON) eg_circle(X, Y - 5, 6, RGB(255, 190, 90)); }
    for (int i = 0; i < z->nex; i++) { int X = x + (int)((z->ex[i].x + z->ex[i].w / 2.0f) * k), Y = y + (int)((z->ex[i].y + z->ex[i].h / 2.0f) * k); eg_circle(X, Y, 6, RGB(255, 236, 170)); eg_text(eg.f_tiny, z->ex[i].to == mz ? "Stairs" : ZONE_NAMES[z->ex[i].to], clampi(X, x + 60, x + w - 70), Y + (Y > y + h - 30 ? -22 : 8), RGB(30, 20, 34), 1); }
    for (int i = 0; i < NNPCS; i++) if (NPCS[i].zone == mz) { eg_circle(x + NPCS[i].x * k + k / 2, y + NPCS[i].y * k + k / 2, 4, RGB(255, 214, 110)); eg_text(eg.f_tiny, NPCS[i].role, x + NPCS[i].x * k, y + NPCS[i].y * k + 5, RGB(30, 20, 34), 1); }
    for (int i = 0; i < FIRSTMOB; i++) if (V[i].type && V[i].zone == mz) { Col c = i == my_ent ? RGB(255, 80, 60) : V[i].type == E_PLAYER ? RGB(70, 120, 255) : RGB(90, 190, 110); eg_circle(x + V[i].x * k / TILE, y + V[i].y * k / TILE, 6, RGB(255, 255, 255)); eg_circle(x + V[i].x * k / TILE, y + V[i].y * k / TILE, 4, c); }
#undef AT
    for (int i = 0; i < NROOMS; i++) if (ROOMS[i].zone == mz && HOMES[i].who[0] != NOBODY && !is_folk(HOMES[i].who[0])) { int X = x + (int)((ROOMS[i].hx + 0.5f) * k), Y = y + (int)((ROOMS[i].hy + 1) * k); eg_circle(X, Y, 4, RGB(255, 214, 110)); eg_text(eg.f_tiny, NPCS[HOMES[i].who[0]].role, X, Y + 5 + (i > 0 && ROOMS[i - 1].hy == ROOMS[i].hy && !is_folk(HOMES[i - 1].who[0]) && ROOMS[i].hx - ROOMS[i - 1].hx < 30 ? 13 : 0), RGB(30, 20, 34), 1); }      /* the shops */
    if (home >= 0) { int X = x + (int)((ROOMS[home].hx + 0.5f) * k), Y = y + (int)((ROOMS[home].hy + 1) * k); eg_circle(X, Y, 6, RGB(255, 255, 255)); eg_circle(X, Y, 4, RGB(255, 80, 60)); }
    int got = 0;
    for (int i = 0; i < NSIGHTS; i++) {
        if (!(me.found >> i & 1)) continue;
        got++;
        if (SIGHTS[i].zone != mz) continue;
        int X = x + (int)((SIGHTS[i].x + 0.5f) * k), Y = y + (int)((SIGHTS[i].y + 0.5f) * k), hw = eg_text_w(eg.f_tiny, SIGHTS[i].name) / 2;
        eg_circle(X, Y, 4, RGB(255, 255, 255)); eg_text(eg.f_tiny, SIGHTS[i].name, clampi(X, x + hw + 4, x + w - hw - 4), Y + 5, RGB(30, 20, 34), 1);
    }
    float gx, gy;
    if (goal_in(mz, &gx, &gy, &goal_room)) goal_mark(x + (int)(gx * k / TILE), y + (int)(gy * k / TILE) - 12);
    char foot[80];
    snprintf(foot, sizeof foot, "%s     Hidden places: %d of %d", touch_on ? "Tap to close" : hint_text("B  Close"), got, NSIGHTS);
    eg_text(eg.f_small, foot, eg.w / 2, y + h + 8, SOFT, 1);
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
/* Innis is asked about the sky */
static int sky_ready(void) { return me.ride && !me.wings && best_lvl() >= SKY_LVL && me.bag[I_FEATHER] >= SKY_FEATHERS && me.bag[I_PEARL] >= SKY_PEARLS; }
static void sky_row(void) {
    static char b[160];
    if (me.wings) snprintf(b, sizeof b, "\"Ride out. %s. Then up.\"", touch_on ? "Press X" : "X");
    else if (!me.ride) snprintf(b, sizeof b, "\"Wings can. Get some. Hollis.\"");
    else if (best_lvl() < SKY_LVL) snprintf(b, sizeof b, "\"Up there? Not yet.\" (From level %d.)", SKY_LVL);
    else snprintf(b, sizeof b, "\"Wings can. Stable birds forget. Bring %d feathers of the hill kites, %d drift pearls. It'll remember.\"", SKY_FEATHERS, SKY_PEARLS);
    Row *r = row(b, "About the sky");
    r->off = !me.wings && !sky_ready();
    if (me.ride && !me.wings && best_lvl() >= SKY_LVL) snprintf(r->r, sizeof r->r, "%d/%d  %d/%d", me.bag[I_FEATHER], SKY_FEATHERS, me.bag[I_PEARL], SKY_PEARLS);
}
#include "support.h"
#include "market.h"
#include "tour.h"
#include "update.h"
static void run_menu(void) {
    int w = 360, x = eg.w - w - 12, y = 70, h = 330, c;
    char b[200];
    if (guest >= 0 && menu != MN_BENCH) {               /* their lips move for as long as it takes to say what is written there */
        bust_make(guest); busts_tick();
        if (upright) { static int edge; edge = menu ? slab_at.y : edge; bust_draw(guest + 1, eg.w / 2.0f, edge + 4, fminf(440, edge - 100), 0, 1, now_s - guest_t < 2.2, (float)now_s); }
        else bust_draw(guest + 1, (eg.w - 452) / 2.0f, eg.h - 28, 300, 0, 1, now_s - guest_t < 2.2, (float)now_s);
    }
    switch (menu) {
    case MN_ACT: {                                      /* one page of what is on the quick buttons and in the bag, then one a job */
        int page[NJOBS + 1], np = 0;
        page[np++] = -1;
        for (int k = 0; k < NJOBS; k++) { int j = (me.job + k) % NJOBS, n = 0; for (int a = 0; a < NACTS; a++) n += ACTS[a].job == j && knows(&me, a); if (n) page[np++] = j; }
        if (act_page >= np) act_page = 0;
        int side = eg_held(EB_L2) ? 0 : eg_held(EB_R2) ? 1 : -1, turn = side < 0 ? (eg_pressed(EB_RIGHT) || eg_pressed(EB_R)) - (eg_pressed(EB_LEFT) || eg_pressed(EB_L)) : 0;
        if (turn) { act_page = (act_page + turn + np) % np; sel = top = 0; snd_move(); }
        for (int k = 0; k < np; k++) if (tapped(slab_at.x + k * (slab_at.w / np), slab_at.y + slab_at.h, slab_at.w / np, touch_on ? 44 : 28)) { act_page = k; sel = top = 0; tap_x = -1; snd_move(); }
        rows_clear();
        for (int pass = 0; pass < 3; pass++) for (int a = 0; a < NACTS; a++) if (ACTS[a].kind == (pass == 0 ? K_ART : pass == 1 ? K_SPELL : K_ABIL) && knows(&me, a)) {
            int q = -1;
            for (int k = 0; k < NQUICK; k++) if (me.quick[k] == a + 1) q = k;
            if (page[act_page] < 0 ? q < 0 : ACTS[a].job != page[act_page]) continue;
            row_v[nrows] = a;
            Row *r = q >= 0 && touch_on ? row(ACTS[a].about, "%s  \xc2\xb7 %d", ACTS[a].name, q + 1) : q >= 0 ? row(ACTS[a].about, "%s  \xc2\xb7 %s %s", ACTS[a].name, q < 4 ? "L2" : "R2", QN[q % 4]) : row(ACTS[a].about, "%s", ACTS[a].name);
            View *m = mine();
            if (rec[a]) { snprintf(r->r, sizeof r->r, "%ds", rec[a]); r->off = 1; }
            else if (ACTS[a].kind == K_ART) { snprintf(r->r, sizeof r->r, "%s", PROPS[ACTS[a].prop]); r->off = m->focus < 100; }
            else if (ACTS[a].mp) { snprintf(r->r, sizeof r->r, "%d MP", ACTS[a].mp); r->off = m->mp < ACTS[a].mp; }
        }
        if (act_page == 0) for (int it = I_DRAUGHT; it <= I_TEA; it++) if (me.bag[it]) { row_v[nrows] = 100 + it; Row *r = row(ITEMS[it].about, "%s", ITEMS[it].name); snprintf(r->r, sizeof r->r, "x%d", me.bag[it]); }
        if (act_page == 0) { row_v[nrows] = 200; row("Choose what each of the eight buttons does.", "Change the buttons..."); }
        int X = eg.w - 332, Y = 84, W_ = 324, set = -1;
        if (side >= 0) for (int k = 0; k < 4; k++) if (eg_pressed(QB[k])) set = side * 4 + k;
        if (set >= 0 && nrows && sel < nrows && row_v[sel] < 100) { ask(C_SLOT, set, row_v[sel] + 1); snprintf(b, sizeof b, "%s is on %s + %s now.", ACTS[row_v[sel]].name, side ? "R2" : "L2", QN[set % 4]); add_log(LC_GOOD, b); snd_ok(); }
        snprintf(b, sizeof b, "%s", page[act_page] < 0 ? "Quick skills" : JOBS[page[act_page]].name);
        quiet_keys = side >= 0;
        sheet_up = touch_on ? upright ? 46 : 38 : upright ? 28 : 0;
        c = choose(X, Y, W_, 290, b);
        sheet_up = quiet_keys = 0;
        X = slab_at.x; W_ = slab_at.w; Y = slab_at.y + slab_at.h - 290;
        for (int k = 0; k < np; k++) {                  /* the pages, along the bottom */
            int tw = W_ / np, tx = X + k * tw;
            eg_rect(tx, Y + 292, tw - 2, touch_on ? 36 : 24, k == act_page ? RGBA(214, 138, 74, 230) : RGBA(28, 22, 38, 210));
            eg_text(eg.f_tiny, page[k] < 0 ? "Quick" : JOBS[page[k]].abbr, tx + tw / 2, Y + (touch_on ? 302 : 296), k == act_page ? RGB(255, 255, 255) : SOFT, 1);
        }
        if (!touch_on) shade_text(eg.f_tiny, side >= 0 ? "Press A, B, X or Y to put this skill there" : hint_text("L/R  Job     Hold L2 or R2  Set button"), X + W_ / 2, Y + 319, SOFT, 1);
        if (c >= 0) { int v = row_v[c]; menu = MN_NONE; if (v == 200) open_menu(MN_SLOTS); else if (v >= 100) ask(C_USE, v - 100, 0); else do_act(v); }
        else if (c == -2) menu = MN_NONE;
        break; }
    case MN_SLOTS:
        rows_clear();
        for (int k = 0; k < NQUICK; k++) { int a = me.quick[k] - 1; Row *r = row(a >= 0 ? ACTS[a].about : NULL, "%s", ""); if (touch_on) snprintf(r->s, sizeof r->s, "Button %d", k + 1); else snprintf(r->s, sizeof r->s, "%s + %s", k < 4 ? "L2" : "R2", QN[k % 4]); snprintf(r->r, sizeof r->r, "%s", a >= 0 ? ACTS[a].name : "empty"); }
        c = choose(eg.w - 372, 84, 364, 316, "Quick skills");
        if (c >= 0) { slot_pick = c; open_menu(MN_PICK); } else if (c == -2) open_menu(MN_ACT);
        break;
    case MN_PICK:
        rows_clear();
        for (int k = 0; k < NJOBS; k++) for (int a = 0; a < NACTS; a++) if (ACTS[a].job == (me.job + k) % NJOBS && knows(&me, a)) { row_v[nrows] = a + 1; Row *r = row(ACTS[a].about, "%s", ACTS[a].name); snprintf(r->r, sizeof r->r, "%s", JOBS[ACTS[a].job].name); }
        row_v[nrows] = 0; row(NULL, "Leave it empty");
        c = choose(eg.w - 372, 84, 364, 316, "Which skill goes there?");
        if (c >= 0) { int k = slot_pick; ask(C_SLOT, k, row_v[c]); open_menu(MN_SLOTS); sel = k; } else if (c == -2) { int k = slot_pick; open_menu(MN_SLOTS); sel = k; }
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
    case MN_GREET: case MN_ASKED: case MN_DEALS: case MN_TRADE: case MN_OFFER: case MN_NUMBER: case MN_WARES: case MN_ADDWARE: case MN_WARE: case MN_LOOK: case MN_TAKE: market_menu(menu, x, y, w, h); break;
    case MN_TOUR: case MN_PLACES: case MN_BEATS: case MN_FOES: tour_menu(menu); break;
    case MN_MAIN: {
        static const struct { const char *s; int m; } it[] = {{"Jump to", MN_TOUR}, {"Ride", -4}, {"Bag and gear", MN_BAG}, {"Character", MN_STATUS}, {"Story", MN_STORY}, {"Tasks", MN_TASKS}, {"Fishing and crafts", MN_LOG}, {"Map", MN_MAP}, {"Chat", MN_CHAT}, {"Trade and bazaar", MN_DEALS}, {"Play with others", MN_FRIENDS}, {"How to play", MN_HELP}, {"View", -3}, {"Battle view", -2}, {"Screen", -5}, {"Music volume", -1}, {"I'm stuck", -6}, {"Support the game", MN_SUPPORT}, {"Save and leave", MN_QUIT}};
        rows_clear();
        int down = mine()->ride, no = !me.ride || indoors(my_zone);
        for (int i = 0; i < LEN(it); i++) { if ((it[i].m == MN_TOUR || it[i].m == MN_FRIENDS) ? touring != (it[i].m == MN_TOUR) : (it[i].m == -4 && no) || (it[i].m == -5 && !CAN_TURN)) continue; row_v[nrows] = i; Row *r = row(it[i].m == -6 ? "Takes you back to Lanternrest, from anywhere." : NULL, "%s", it[i].s); if (it[i].m == -4) { if (down) snprintf(r->s, sizeof r->s, "Get down"); else snprintf(r->s, sizeof r->s, "Ride %s", me.steed); } else if (it[i].m == MN_QUIT && touring) snprintf(r->s, sizeof r->s, "Leave the test"); else if (it[i].m == -1) snprintf(r->r, sizeof r->r, "%s", VOLUME[mu_on]); else if (it[i].m == -2) snprintf(r->r, sizeof r->r, scenes ? "Close up" : "Map"); else if (it[i].m == -5) snprintf(r->r, sizeof r->r, "%s", TURNS[turn_how]); else if (it[i].m == -3) snprintf(r->r, sizeof r->r, behind ? "Third-person" : "Top-down"); }
        c = choose(x + 60, 8, w - 60, clampi(40 + nrows * 28, 0, eg.h - 42), "Menu");
        if (c >= 0) c = row_v[c];
        if (c >= 0) { if (it[c].m == -4) { menu = MN_NONE; if (mine()->fly) land_now(1); else ask(C_RIDE, !down, 0); } else if (it[c].m == -1) { mu_on = (mu_on + 1) % NVOLUMES; save_options(); } else if (it[c].m == -2) { scenes = !scenes; save_options(); } else if (it[c].m == -5) { turn_how = (turn_how + 1) % LEN(TURNS); save_options(); set_turn(); } else if (it[c].m == -3) { behind = !behind; save_options(); } else if (it[c].m == -6) { ask(C_RETURN, 0, 0); menu = MN_NONE; } else { menu_from = MN_MAIN; open_menu(it[c].m); } } else if (c == -2) menu = MN_NONE;
        break; }
    case MN_BAG:
        list_items(0);
        snprintf(b, sizeof b, "Bag     %u marks", me.marks);
        c = choose(x - 20, y, w + 20, h, b);
        if (c >= 0) { int it = row_v[c]; if (ITEMS[it].kind == IK_USE || ITEMS[it].kind == IK_FOOD) ask(C_USE, it, 0); else if (ITEMS[it].kind < IK_USE) ask(C_EQUIP, it, 0); } else if (c == -2) menu = MN_NONE;
        break;
    case MN_STATUS: {
        int SX = 40, SY = 60, SW = eg.w - 80, px = 60, py = 100, TX = 240, line = 24;
        if (upright) { to_sheet(&SX, &SY, &SW, 470); py = SY + 40; px = 14; TX = 176; }
        window(SX, SY, SW, upright ? 470 : 350, me.name);
        int TW = SX + SW - TX - 14, Q = SY + 38;
        figure_at(who_look(me.skin, me.hair, me.style, me.job), AN_READY, now_s, 0, px + 80, py + 160, 2);
        View *m = mine();
        snprintf(b, sizeof b, "Level %d %s", me.lvl[me.job], JOBS[me.job].name); eg_text(eg.f_med, b, TX, Q, GOLD, 0); Q += 32;
        { int n = 0; for (int a = 0; a < NACTS; a++) n += knows(&me, a); snprintf(b, sizeof b, "%d of %d skills, yours in every job", n, NACTS); Q += wrap(eg.f_small, b, TX, Q, TW, SOFT, 1) + 6; }
        snprintf(b, sizeof b, "HP %d     MP %d     Focus %d", (int)m->mhp, (int)m->mmp, (int)m->focus); Q += wrap(eg.f_small, b, TX, Q, TW, INK, 1) + 2;
        snprintf(b, sizeof b, "Experience %u of %d", me.xp[me.job], xp_need(me.lvl[me.job])); eg_text(eg.f_small, b, TX, Q, INK, 0); Q += line;
        snprintf(b, sizeof b, "%s,  %s%s%s", ITEMS[me.weap[me.job]].name, ITEMS[me.arm].name, me.charm ? ",  " : "", me.charm ? ITEMS[me.charm].name : ""); wrap(eg.f_small, b, TX, Q, TW, INK, 1);
        for (int j = 0; j < NJOBS; j++) { snprintf(b, sizeof b, "%s", JOBS[j].name); int X = upright ? 26 + (j % 2) * 226 : 64 + (j % 3) * 200, Y = upright ? SY + 306 + (j / 2) * 34 : 280 + (j / 3) * 28; eg_text(eg.f_small, b, X, Y, j == me.job ? GOLD : SOFT, 0); snprintf(b, sizeof b, "%d", me.lvl[j]); eg_text(eg.f_small, b, X + (upright ? 190 : 130), Y, INK, 2); }
        snprintf(b, sizeof b, "Played %u h %02u min", me.played / 3600, me.played / 60 % 60); eg_text(eg.f_small, b, upright ? 26 : 64, upright ? SY + 432 : 372, FAINT, 0);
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
        for (int i = 0; i < NERRANDS && !cap; i++) if (me.er[i] != ER_NONE) {
            const Errand *a = &ERRANDS[i];
            int k = nrows, ready = me.er[i] != ER_DONE && a->kind != EK_CARRY && errand_ready(i);
            snprintf(help_buf[k], sizeof help_buf[k], ready ? "Go and tell %s, %s." : me.er[i] == ER_DONE ? "Done for %s, %s." : "%s.", me.er[i] == ER_DONE || ready ? NPCS[a->who].name : a->goal, NPCS[a->who].role);
            Row *r = row(help_buf[k], "%s", a->title);
            row_v[k] = -1;
            if (me.er[i] == ER_ON && a->kind != EK_CARRY && !ready) snprintf(r->r, sizeof r->r, "%d of %d", a->kind == EK_BRING ? me.bag[a->what] : me.ern[i], a->need); else snprintf(r->r, sizeof r->r, "%s", me.er[i] == ER_DONE ? "Done" : ready ? "Report back" : "On the way");
        }
        if (!nrows) row(cap ? "\"Nothing for now. Lanternrest owes you more than it can pay.\"" : "Captain Ysolde, by the Beacon in Lanternrest, has work for you.", "%s", cap ? "Captain Ysolde" : "No tasks yet");
        c = choose(cap ? eg.w - 452 : eg.w / 2 - 270, 70, cap ? 440 : 540, 330, cap ? "Captain Ysolde" : "Tasks");
        if (c >= 0 && cap && nrows && (me.q[row_v[c]] == Q_NONE || me.q[row_v[c]] == Q_READY)) ask(C_QUEST, row_v[c], 0);
        else if (c == -2) { if (cap) menu = MN_NONE; else open_menu(MN_MAIN); }
        break; }
    case MN_LOG:
        list_log();
        c = choose(eg.w / 2 - 270, 70, 540, 330, "Fishing and crafts");
        if (c == -2) open_menu(MN_MAIN);
        break;
    case MN_BENCH:
        if (wk_run(eg.dt)) break;
        list_recipes(bench);
        snprintf(b, sizeof b, "%s, level %d", bench == TR_COOK ? "Orla's kitchen" : "Bram's workshop", trade_lvl(me.trade[bench]));
        c = choose(eg.w / 2 - 270, 70, 540, 340, b);
        if (c >= 0) wk_start(row_v[c]); else if (c == -2) menu = MN_NONE;
        break;
    case MN_STORY: {
        rows_clear();
        if (me.story < NBEATS) {
            const Beat *s = &STORY[me.story];
            snprintf(b, sizeof b, s->lvl > me.lvl[me.job] + 1 ? "Next: %s. Try it at about level %d." : "Next: %s.", s->goal, s->lvl);
        } else snprintf(b, sizeof b, "Chapter Three is still being written.");
        snprintf(help_buf[0], sizeof help_buf[0], "%s", b);
        Row *r = row(help_buf[0], "%s", me.story < NBEATS ? STORY[me.story].goal : "Read the page again, by the light");
        if (me.story < NBEATS && STORY[me.story].need > 1) snprintf(r->r, sizeof r->r, "%d of %d", me.story_n, STORY[me.story].need); else snprintf(r->r, sizeof r->r, "Next");
        for (int q = me.story - 1; q >= 0; q--) { row_v[nrows] = q; r = row("Watch this scene again.", "%s", STORY[q].title); snprintf(r->r, sizeof r->r, "Again"); }
        c = choose(eg.w / 2 - 270, 70, 540, 330, me.story < CHAPTER_TWO ? "Chapter One: The Letter" : "Chapter Two: The Second Light");
        if (c > 0) { menu = MN_NONE; tale_start(row_v[c], 1); } else if (c == -2) open_menu(MN_MAIN);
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
    case MN_FOLK: run_folk(x, y, w); break;
    case MN_SAY:
        rows_clear(); row(said_line, "Say goodbye");
        c = choose(x, y + 60, w, 190, NPCS[N_ALDITH].name);
        if (c >= 0 || c == -2) menu = MN_NONE;
        break;
    case MN_SHOP:
        rows_clear();
        row(shop_npc == N_SMITH ? "\"Sharp end goes in the monster. I can't put it simpler.\"" : shop_npc == N_MAUD ? "\"North is stones, east is the mill, south is the sea. Down here is tea.\"" : shop_npc == N_INNIS ? "\"Mm.\"" : shop_npc == N_JOSS ? "\"Buy something, or don't, only stay and listen, I've nine winters saved up.\"" : "\"Coats, rings, draughts! If it keeps you alive, I have it.\"", "Buy"); row("Monsters drop things worth marks here.", "Sell"); if (shop_npc == N_SMITH) row("\"Use the corner bench. Mind the good hammer.\"", "Make something"); if (shop_npc == N_INNIS) sky_row(); row(NULL, "Goodbye");
        c = choose(x, y, w, 230, NPCS[shop_npc].name);
        if (c == 0) open_menu(MN_BUY); else if (c == 1) open_menu(MN_SELL); else if (c == 2 && shop_npc == N_SMITH) { bench = TR_MAKE; open_menu(MN_BENCH); } else if (c == 2 && shop_npc == N_INNIS) { if (sky_ready()) { ask(C_SKY, 0, 0); menu = MN_NONE; } } else if (c >= 2 || c == -2) menu = MN_NONE;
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
        row("They'll wait by the fire.", "Send them all home"); row("\"The stove is hot and the knives are sharp. Wash up after.\"", "Use the kitchen");
        c = choose(x - 20, y, w + 20, 320, "Orla: who should come along?");
        if (c == NJOBS + 1) { bench = TR_COOK; open_menu(MN_BENCH); }
        else if (c >= 0 && c < NJOBS) ask(C_HIRE, c, 0); else if (c == NJOBS) ask(C_DISMISS, 0, 0); else if (c == -2) menu = MN_NONE;
        break;
    case MN_TAM:
        rows_clear();
        for (int j = 0; j < NJOBS; j++) { Row *r = row(JOBS[j].about, "%s", JOBS[j].name); snprintf(r->r, sizeof r->r, me.job == j ? "Lv %d  now" : "Lv %d", me.lvl[j]); }
        c = choose(x - 20, y, w + 20, 290, "Old Tam: change your job");
        if (c >= 0) { ask(C_JOB, c, 0); menu = MN_NONE; } else if (c == -2) menu = MN_NONE;
        break;
    case MN_STABLE: {
        rows_clear();
        int ready = best_lvl() >= STABLE_LVL && me.bag[I_HERB] >= STABLE_HERBS && me.marks >= STABLE_MARKS;
        if (me.ride) {
            snprintf(help_buf[0], sizeof help_buf[0], "\"Out on the road, hold %s and call. %s will hear you.\"", touch_on ? "Rest" : "Y", me.steed);
            Row *r = row(help_buf[0], "%s", mine()->ride ? "Get down" : "Ride out"); snprintf(r->r, sizeof r->r, "%s", me.steed);
            r = row("\"They moult in spring and in autumn, and whenever they feel like it.\"", "Another plumage"); snprintf(r->r, sizeof r->r, "%s", COATS[me.ride - 1].coat);
            row("\"It'll take a day or two to listen.\"", "Another name");
        } else {
            snprintf(help_buf[0], sizeof help_buf[0], best_lvl() < STABLE_LVL ? "\"Vesperwings. They don't carry just anyone. Come back at level %d.\"" : "\"One of them keeps looking at you. Bring %d Feverleaf and %d marks for the tack, and it's yours for good.\"", best_lvl() < STABLE_LVL ? STABLE_LVL : STABLE_HERBS, STABLE_MARKS);
            Row *r = row(help_buf[0], "Choose a vesperwing"); r->off = !ready;
            snprintf(r->r, sizeof r->r, best_lvl() < STABLE_LVL ? "Lv %d" : "Feverleaf %d of %d", best_lvl() < STABLE_LVL ? STABLE_LVL : me.bag[I_HERB], STABLE_HERBS);
            row("\"In the meadows of Goldenfen, where the grass goes yellow. Small, green, smells of rain.\"", "Where does Feverleaf grow?");
        }
        row(NULL, "Goodbye");
        c = choose(x - 40, y, w + 40, 260, "Hollis, at the stable");
        if (c == -2 || c == nrows - 1) menu = MN_NONE;
        else if (c == 0 && me.ride) { ask(C_RIDE, !mine()->ride, 0); menu = MN_NONE; }
        else if ((c == 0 && ready) || (c == 1 && me.ride)) { open_menu(MN_COAT); sel = me.ride ? me.ride - 1 : 0; }
        else if (c == 2 && me.ride) { coat_pick = me.ride - 1; open_menu(MN_STEED); }
        break; }
    case MN_COAT: {
        rows_clear();
        for (int k = 0; k < NCOATS; k++) { Row *r = row(COATS[k].about, "%s", COATS[k].coat); if (me.ride == k + 1) snprintf(r->r, sizeof r->r, "now"); }
        int px = 24, pw = x - 84;
        if (upright) { px = 8; pw = eg.w - 16; y = slab_at.y - 340; }
        window(px, y, pw, 330, NULL);
        figure_at(WHO_STEED(clampi(sel, 0, NCOATS - 1)), AN_WALK, now_s, (int)(now_s / 1.4) & 7, px + pw / 2, y + 270, 1.6f);
        c = choose(x - 40, y, w + 40, 260, me.ride ? "Which plumage?" : "Which one keeps looking at you?");
        if (c == -2) open_menu(MN_STABLE);
        else if (c >= 0) { coat_pick = c; if (me.ride) { stable_ask(me.steed); open_menu(MN_STABLE); } else open_menu(MN_STEED); }
        break; }
    case MN_STEED:
        c = type_screen("What will you call it?", "Y  space     X  erase     L  capitals     START  done     B  back");
        if (c == 1) { if (!name_ok(typed)) { snd_no(); break; } stable_ask(typed); if (me.ride) open_menu(MN_STABLE); else menu = MN_NONE; }
        else if (c) open_menu(me.ride ? MN_STABLE : MN_COAT);
        break;
    case MN_WREN: {
        int l = beacon_level(realm.sparks), nx = 60 * (l + 1) * (l + 2) / 2;
        int X = eg.w - 452, Y = 80, W_ = 440;
        to_sheet(&X, &Y, &W_, 320);
        window(X, Y, W_, 320, "Wren, keeper of the Beacon");
        X += 16; Y += 40;
        Y += wrap(eg.f_small, "\"Every monster you send home leaves a spark. I carry them up and feed the Beacon. The brighter it burns, the more you learn out there.\"", X, Y, 408, INK, 1) + 14;
        if (l < 9) snprintf(b, sizeof b, "Beacon level %d: %d%% more experience for everyone.", l, l * 2); else snprintf(b, sizeof b, "The Beacon is as bright as it can be: %d%% more experience for everyone.", l * 2);
        Y += wrap(eg.f_small, b, X, Y, 408, GOLD, 1) + 10;
        if (l < 9) { bar(X, Y, 408, 14, (float)realm.sparks / nx, FOC); Y += 20; snprintf(b, sizeof b, "%u of %d sparks to the next level", realm.sparks, nx); eg_text(eg.f_small, b, X, Y, SOFT, 0); Y += 26; }
        snprintf(b, sizeof b, "Toll Wardens defeated in this world: %u", realm.wardens); eg_text(eg.f_small, b, X, Y, SOFT, 0);
        if (eg_back() || eg_ok() || tap_x >= 0) { tap_x = -1; snd_back(); menu = MN_NONE; }
        break; }
    case MN_WARP: {
        rows_clear();
        static const char *const names[NZONES][4] = {{"Lanternrest"}, {"Goldenfen: town gate", "Goldenfen: the bridge", "Goldenfen: Tollhouse door"}, {"Sunken Tollhouse: entrance", "Sunken Tollhouse: Warden's hall"}, {"Harrowdown: Maud's camp", "Harrowdown: the circle", "Harrowdown: the mill", "Harrowdown: the Long Row"}, {"Saltlight Shore: the pier", "Saltlight Shore: the lighthouse", "Saltlight Shore: Pinewatch"}, {"Stillwick Fell: the swept road", "Stillwick: the second light", "Stillwick Fell: below the circle", "Stillwick Fell: the hearth"}, {0}, {"Harrow Quarry: entrance", "Harrow Quarry: the deep cut"}, {"Singing Caves: entrance"}};
        static const u8 need[NZONES][4] = {{1}, {1, 4, 8}, {8, 10}, {7, 11, 10, 11}, {10, 12, 12}, {11, 12, 14, 14}, {0}, {11, 14}, {12}};
        for (int z = 0; z < NZONES; z++) for (int k = 0; k < 4; k++) if (names[z][k]) { row_v[nrows] = z << 4 | k; Row *r = row("The stone hums. Put a hand on it and think of a place.", "%s", names[z][k]); r->off = me.lvl[me.job] < need[z][k]; if (r->off) snprintf(r->r, sizeof r->r, "Lv %d", need[z][k]); else if (z == Z_QUARRY && k == 1 && !me.bag[I_PITKEY]) { r->off = 1; snprintf(r->r, sizeof r->r, "Needs a key"); } }
        c = choose(x - 30, y, w + 30, 330, "Waystone");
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
        if (c >= 0 && row_v[c] == 0 && own) { if (W.open) { deals_stop(); for (int i = 1; i < LEN(W.c); i++) if (W.c[i].used) { send_char(&W.c[i]); sock_pump(W.c[i].fd, &W.c[i].in, &W.c[i].out); leave(&W.c[i]); } if (W.lst != BADSOCK) sock_close(W.lst); if (W.udp != BADSOCK) sock_close(W.udp); W.lst = W.udp = BADSOCK; W.open = 0; share_code = 0; } else if (!sim_open()) add_log(LC_BAD, "Couldn't open the world: another program is using the network port."); }
        else if (c >= 0 && row_v[c] == 2) { if (own && !W.open) sim_open(); ask(C_CODE, 0, 0); }
        else if (c == -2) open_menu(MN_MAIN);
        break; }
    case MN_DEAD:
        rows_clear();
        row("You lose a little experience, never a level.", "Return to Lanternrest"); row("A Mender's Raise can get you back on your feet here.", "Wait for help");
        c = choose(eg.w / 2 - 190, 130, 380, 170, "You are knocked out");
        if (c == 0) { ask(C_RETURN, 0, 0); menu = MN_NONE; }
        break;
    case MN_SUPPORT: if (support_page()) open_menu(MN_MAIN); break;
    case MN_HELP: {
        static const char *const touch[] = {"Walk with your left thumb anywhere on the left. Tap a person or a monster, or use the big button on the right: it always says what it does here.",
            "Fight: tap a monster, then Fight. You hit by yourself. Act opens your actions, Again repeats the last one, Stop lets go. The eight skills above the buttons are yours to choose: Act, then Change the buttons.",
            "Focus grows with every hit. At 100 you can use an Art; at 300 it hits hardest.",
            "Links: two party members' Arts link when the second follows within 8 seconds: Cut, then Crush, then Pierce, then Cut. The Link opens for Fire, Frost or Storm, and a spell of that element bursts.",
            "Rest gives HP and MP back, quickest in Lanternrest. A red \"!\" means a monster is after someone. Menu > View switches between top-down and third-person. In third-person, push the picture sideways to turn it.",
            "From level 5 Hollis at the stable has a vesperwing for you: Ride calls it, Down gets you off. From level 12 Innis on the Saltlight Shore can get it to fly again: then Fly takes you up and Land brings you back.",
            "Every house can be walked into, by its door, and has an upstairs. The towers too: up at their lamp you see the whole land. Orla at the inn finds you companions. Captain Ysolde has tasks. Old Tam changes your job. Every job has its own level, and what each has taught you stays.",
            "Fishing: buy a rod from Pell, stand by water, press Fish. When it bites tap at once, then hold to reel and let go while it pulls. Cook at the inn, craft at Bram's.",
            "Trading: tap a player next to you. You both choose what to give, and nothing changes hands until both agree. Menu > Trade and bazaar puts prices on your own things, for others near you to buy.",
            "Hold the device upright or flat, as you like: the game turns with it. To keep it one way, choose Menu > Screen."};
        static const char *const pads_[] = {"Fight: pick a monster with L or R, then A. You hit by yourself. A opens your actions, X repeats the last one, B stops. Hold L2 or R2 and press A, B, X or Y for eight quick skills of your choice.",
            "Focus grows with every hit. At 100 you can use an Art; at 300 it hits hardest.",
            "Links: two party members' Arts link when the second follows within 8 seconds: Cut, then Crush, then Pierce, then Cut. The Link opens for Fire, Frost or Storm, and a spell of that element bursts.",
            "Rest with Y to get HP and MP back. Lanternrest heals quickest. Red \"!\" means a monster is after someone. Menu > View switches between top-down and third-person. In third-person, hold L or R to turn it.",
            "From level 5 Hollis at the stable has a vesperwing for you, a bird taller than you are. Hold Y outdoors to call it, press Y to get down. Monsters leave riders alone, but a blow puts you back on your feet.",
            "From level 12 Innis on the Saltlight Shore can get it to fly again. Then X takes you up from the saddle, over water, cliffs and trees, and X again brings you down to the nearest ground.",
            "Every house can be walked into, by its door, and has an upstairs. The towers too: up at their lamp you see the whole land. Orla at the inn finds you companions. Captain Ysolde has tasks. Old Tam changes your job. Every job has its own level, and what each has taught you stays: use all of it at once, whatever you wear.",
            "Beat monsters of your level or above without a long break for a chain: more experience each time.",
            "Fishing: buy a rod from Pell, stand by water, press A. When it bites press A again, then hold A to reel and let go while it pulls. Cook at the inn, craft at Bram's.",
            "Trading: press A next to a player in town, or Menu > Trade and bazaar. There you can also put prices on your own things."};
        const char *const *t = touch_on ? touch : pads_;
        int nt = touch_on ? LEN(touch) - !CAN_TURN : LEN(pads_);
        int M = upright ? 10 : 20, Y = upright ? 20 : 8, H = eg.h - 2 * Y, all = 0;
        window(M, Y, eg.w - 2 * M, H, "How to play");
        for (int i = 0; i < nt; i++) all += wrap(eg.f_small, touch_on ? t[i] : hint_text(t[i]), 0, 0, eg.w - 2 * M - 36, INK, 0) + 6;
        TTF_Font *f = all > H - 44 ? eg.f_tiny : eg.f_small;
        Y += 36;
        for (int i = 0; i < nt; i++) Y += wrap(f, touch_on ? t[i] : hint_text(t[i]), M + 18, Y, eg.w - 2 * M - 36, i & 1 ? SOFT : INK, 1) + 6;
        if (eg_back() || eg_ok() || tap_x >= 0) { tap_x = -1; snd_back(); if (menu_from == MN_MAIN) open_menu(MN_MAIN); else menu = MN_NONE; menu_from = 0; }
        break; }
    }
}

/* ---------- the shape of the picture ---------- */
/* The short side is always 480 of our pixels: held flat the picture is as wide
 * as the screen, held upright as high as it. Called again when a device turns
 * or a window changes its shape. On a panel that eg.h turns, nothing changes. */
static SDL_Texture *target_tex(int w, int h, SDL_ScaleMode m) {
    SDL_Texture *t = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h);
    if (t) SDL_SetTextureScaleMode(t, m);
    return t;
}
static int fit_screen(void) {
    int ow = 0, oh = 0, was_w = eg.w, was_h = eg.h;
    const char *sz = getenv("EG_SIZE");
    SDL_GetRendererOutputSize(eg.ren, &ow, &oh);
    if (eg.script && sz) (void)sscanf(sz, "%dx%d", &ow, &oh);
    if (!eg.rot && ow > 0 && oh > 0) {
        if (oh * 10 > ow * 11) { eg.w = 480; eg.h = clampi(480 * oh / ow, 640, 1080) & ~1; }
        else { eg.h = 480; eg.w = clampi((ow * 480 / oh + 1) & ~1, 640, 960); }
        if (eg.w != was_w || eg.h != was_h) {
            if (eg.script) SDL_SetWindowSize(eg.win, eg.w, eg.h);
            SDL_RenderSetLogicalSize(eg.ren, eg.w, eg.h);
        }
    }
    upright = eg.h > eg.w; VWw = eg.w / 2; VWh = eg.h / 2;
    if (world_tex) SDL_DestroyTexture(world_tex);
    if (snap_tex) SDL_DestroyTexture(snap_tex);
    if (big_tex) SDL_DestroyTexture(big_tex);
    world_tex = target_tex(VWw * FS, VWh * FS, SDL_ScaleModeNearest);
    snap_tex = target_tex(VWw * FS, VWh * FS, SDL_ScaleModeLinear);
    big_tex = NULL;
    if (snap_tex) SDL_SetTextureBlendMode(snap_tex, SDL_BLENDMODE_BLEND);
    int s = ow < oh ? ow : oh;
    if (!eg.rot && s != 480 && !eg.script) {              /* other sizes: enlarge in whole steps, then smooth the rest */
        big_k = clampi((s + 479) / 480, 1, 3) * FS;
        big_tex = target_tex(VWw * big_k, VWh * big_k, SDL_ScaleModeLinear);
    }
    return world_tex != NULL;
}

/* ---------- before the world: characters and worlds ---------- */
enum { SC_TITLE, SC_NEW, SC_NAME, SC_WHERE, SC_ADDR, SC_CODE, SC_ERASE, SC_SUPPORT, SC_PLAY };
static int screen, fetching, upd_now;
static Char draft;
static int editing;                                    /* changing the looks of the one we have */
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
static void title_logo(int y) { eg_text(eg.f_huge, "Brightguard", eg.w / 2 + 3, y + 4, RGB(30, 14, 36), 1); eg_text(eg.f_huge, "Brightguard", eg.w / 2, y, RGB(255, 206, 128), 1); }
static void run_title(float t) {
    char b[80];
    int c;
    draw_backdrop(t);
    if (L.why[0] && screen != SC_PLAY) { int Y = upright ? 190 : eg.h - 62; window(20, Y, eg.w - 40, 56, NULL); wrap(eg.f_small, L.why, 34, Y + 5, eg.w - 68, GOLD, 1); }
    if (L.mode == L_CONNECTING || (L.mode == L_AWAY && my_ent < 0)) {
        window(eg.w / 2 - 180, 200, 360, 80, NULL); eg_text(eg.f_small, "Joining...", eg.w / 2, 214, INK, 1); eg_text(eg.f_small, touch_on ? "Tap to cancel" : hint_text("B  Cancel"), eg.w / 2, 244, SOFT, 1);
        if (eg_back() || tap_x >= 0) { tap_x = -1; link_down(); }
        return;
    }
    switch (screen) {
    case SC_TITLE:
        title_logo(upright ? 90 : 26);
        rows_clear();
        for (int i = 0; i < nchars; i++) { Row *r = row(NULL, "%s", chars[i].name); snprintf(r->r, sizeof r->r, "%s %d", JOBS[chars[i].job].name, chars[i].lvl[chars[i].job]); }
        row(NULL, "New character"); row(NULL, "Bring a character here"); if (nchars) row(NULL, "Delete a character"); row(NULL, "Try everything");
        int up = upd_can() ? nrows : -1, us = SDL_AtomicGet(&upd.state);
        if (up >= 0) {
            Row *r = row(us == UP_READY ? upd.news : us == UP_FAILED ? upd.why : NULL, us == UP_READY ? "Start the new version" : "Look for updates");
            if (us == UP_READY) snprintf(r->r, sizeof r->r, "%d", upd.build);
            else if (us == UP_GETTING) snprintf(r->r, sizeof r->r, "%d%%", clampi((int)(upd_have() * 100.0 / (upd.size + 1)), 0, 99));
            else if (us != UP_NONE) snprintf(r->r, sizeof r->r, "%s", us == UP_LOOKING ? "Looking..." : us == UP_SAME ? "Up to date" : "Not now");
        }
        row(NULL, "Support the game");
        row(NULL, "Quit");
        c = choose(eg.w / 2 - 190, 122, 380, clampi(48 + nrows * 28 + (up >= 0 && rows[up].help ? 62 : 0), 100, 292), "Who is playing?");
        if (c < 0) break;
        L.why[0] = 0;
        if (c < nchars) { me = chars[c]; saved_hash = 0; fetching = 0; go(SC_WHERE); }
        else if (c == nchars) { u32 r1 = (u32)(eg_rand() * 4294967000.0f), r2 = (u32)(eg_rand() * 4294967000.0f); FILE *f = fopen("/dev/urandom", "rb"); if (f) { if (fread(&r1, 4, 1, f) != 1 || fread(&r2, 4, 1, f) != 1) r1 ^= (u32)time(NULL); fclose(f); } r1 ^= (u32)time(NULL); r2 ^= (u32)SDL_GetPerformanceCounter(); char_new(&draft, "Hero", r1, r2); draft.style = eg_rand() < 0.5f ? 3 : 1; editing = 0; go(SC_NEW); }
        else if (c == nchars + 1) { fetching = 1; go(SC_WHERE); }
        else if (nchars && c == nchars + 2) go(SC_ERASE);
        else if (c == nrows - 1) eg.running = 0;
        else if (c == nrows - 2) go(SC_SUPPORT);
        else if (c == up) { if (us == UP_READY) upd_now = 1; else upd_start(); }
        else tour_start();
        break;
    case SC_NEW: {
        rows_clear();
        static const char *const sn[] = {"Porcelain", "Sand", "Copper", "Umber", "Night"}, *const hn[] = {"Soot", "Chestnut", "Wheat", "Rust", "Slate blue", "Silver"};
        int man = draft.style >= 3, first = editing;     /* (a job is changed in town, not here) */
        Row *r;
        if (!editing) { r = row(JOBS[draft.job].about, "Job"); snprintf(r->r, sizeof r->r, "< %s >", JOBS[draft.job].name); }
        r = row("Left and right change it.", "Body"); snprintf(r->r, sizeof r->r, "< %s >", man ? "Man" : "Woman");
        r = row("Left and right change it.", "Skin"); snprintf(r->r, sizeof r->r, "< %s >", sn[draft.skin]);
        r = row("Left and right change it.", "Hair"); snprintf(r->r, sizeof r->r, "< %s >", hn[draft.hair]);
        if (editing) row("Nothing else about your character changes.", "Done"); else row("You can change jobs later. Every job keeps its own level.", "Choose a name");
        int step = eg_pressed(EB_RIGHT) - eg_pressed(EB_LEFT);
        c = choose(eg.w / 2 - 80, 110, 400, 300, editing ? "Change your looks" : "New character");
        int at = sel + first, last = 4 - first;
        if (c >= 0 && c < last) step = 1;
        if (step && sel < last) {
            snd_move();
            if (at == 0) draft.job = (u8)((draft.job + step + NJOBS) % NJOBS);
            else if (at == 1) draft.style = (u8)(man ? draft.style % 3 : draft.style + 3);
            else if (at == 2) draft.skin = (u8)((draft.skin + step + 5) % 5);
            else draft.hair = (u8)((draft.hair + step + 6) % 6);
        }
        SDL_Rect pv = {eg.w / 2 - 320, 110, 224, 300};   /* what it looks like: beside the list, or over it */
        if (upright) { pv = (SDL_Rect){8, 60, eg.w - 16, slab_at.y - 68}; if (pv.h > 620) { pv.y += pv.h - 620; pv.h = 620; } }
        window(pv.x, pv.y, pv.w, pv.h, NULL);
        { /* turning about, then showing how it fights */
          static const u8 show[] = {AN_IDLE, AN_WALK, AN_READY, AN_HIT1, AN_READY, AN_ART1, AN_READY}; static const float len[] = {1.6f, 2.5f, 0.6f, 0.7f, 0.5f, 0.9f, 0.7f};
          float u = fmodf(t, 7.5f); int k = 0; while (k < LEN(show) - 1 && u > len[k]) u -= len[k++];
          const Move *m = move_of(draft.job, show[k]);
          int side = show[k] == AN_WALK ? (int)(u / 0.3125f) & 7 : show[k] == AN_IDLE ? 0 : 1;
          for (int j = 0; j < LEN(show); j++) cels_warm(who_look(draft.skin, draft.hair, draft.style, draft.job), show[j], show[j] == AN_IDLE ? 0 : 1);
          figure_at(who_look(draft.skin, draft.hair, draft.style, draft.job), show[k], m->loop ? u : fminf(u, m->len), side, upright ? pv.x + pv.w * 0.80f : eg.w / 2.0f - 208, pv.y + pv.h - (upright ? 24 : 10), upright ? 1.6f : 1);
          draft_look = (Look){draft.skin, draft.hair, draft.style, draft.job};     /* and up close */
          bust_make(SP_DRAFT); busts_tick(); if (upright) bust_draw(SP_DRAFT + 1, pv.x + pv.w * 0.36f, pv.y + pv.h - 4, fminf(pv.h - 16, 430), 0, 1, 0, t); else bust_draw(SP_DRAFT + 1, eg.w / 2.0f - 208, 296, 182, 0, 1, 0, t); }
        if (c == last) { if (editing) { me.skin = draft.skin; me.hair = draft.hair; me.style = draft.style; save_char(&me); load_chars(); go(SC_WHERE); } else go(SC_NAME); } else if (c == -2) go(editing ? SC_WHERE : SC_TITLE);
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
        for (int i = 0; i < nfound; i++) { Row *r = row(found[i].same ? fetching ? "Your other device must be playing in this world, with a code from Menu > Play with others." : "Join this world with your own character." : "That device has a different version of Brightguard. Update both to the same one.", "%s's world", found[i].name); snprintf(r->r, sizeof r->r, found[i].same ? "%d of %d" : "other version", found[i].players, found[i].max); r->off = !found[i].same || (!fetching && found[i].players >= found[i].max); }
        row("For a world that doesn't show up by itself: the host's Menu > Play with others shows its address.", "Type an address");
        if (!fetching) row("A man or a woman, skin, hair and beard.", "Change your looks");
        c = choose(eg.w / 2 - 260, 60, 520, 330, fetching ? "Which world is your character in?" : "Where to?");
        eg_text(eg.f_tiny, nfound ? "" : "Looking for worlds on this network...", eg.w / 2, upright ? slab_at.y - 22 : 396, SOFT, 1);
        if (c == -2) { go(SC_TITLE); break; }
        if (c < 0) break;
        L.why[0] = 0;
        if (!fetching && c < 2) start_own(c);
        else if (c - base < nfound) { if (fetching) { snprintf(L.where, sizeof L.where, "%s", found[c - base].addr); go(SC_CODE); } else start_away(found[c - base].addr); }
        else if (c - base == nfound) go(SC_ADDR);
        else { draft = me; editing = 1; go(SC_NEW); }
        break; }
    case SC_ADDR:
        c = type_screen("The host's address", "Like 192.168.1.20     START  done     B  back");
        if (c == 1) { L.why[0] = 0; if (fetching) { snprintf(L.where, sizeof L.where, "%.30s", typed); go(SC_CODE); } else { snprintf(b, sizeof b, "%.30s", typed); go(SC_WHERE); start_away(b); } } else if (c == -1) go(SC_WHERE);
        break;
    case SC_CODE:
        c = type_screen("The four-digit code", "Shown on your other device     START  done     B  back");
        if (c == 1) { int code = atoi(typed); char at[40]; snprintf(at, sizeof at, "%s", L.where); L.why[0] = 0; go(SC_TITLE); start_away(at); L.fetch = code ? code : 1; } else if (c == -1) go(SC_WHERE);
        break;
    case SC_SUPPORT: if (support_page()) go(SC_TITLE); break;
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
    if (!sim_open()) { fprintf(stderr, "brightguard: port %d is in use\n", VW_TCP); return 1; }
    printf("Brightguard: hosting \"%s\" on port %d. Ctrl+C stops it.\n", W.name, W.port); fflush(stdout);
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

/* An Ember handheld moves its picture between its own screen and the TV when a
 * cable goes in or out, and a program has to start again to follow. So save,
 * begin again on the other screen, and carry on in the same place with the
 * same companions. With others in our world that would send them away, so then
 * the player decides when. */
static int tv_state(void) {
#if defined(__linux__) && !defined(__ANDROID__)
    const char *p = getenv("BRIGHTGUARD_TV");
    FILE *f = fopen(p ? p : "/run/ember-hdmi", "r");
    int on = 0;
    if (!f) return 0;
    if (fscanf(f, "%d", &on) != 1) on = 0;
    fclose(f);
    return on == 1;
#else
    return 0;
#endif
}
static void tv_watch(char **argv) {
#if defined(__linux__) && !defined(__ANDROID__)
    static int was = -1, told;
    static double look, since;
    if (now_s < look) return;
    look = now_s + 0.5;
    int on = tv_state();
    if (was < 0) was = on;
    if (on == was) { since = 0; told = 0; return; }
    if (!since) { since = now_s; return; }
    if (now_s - since < 1.5) return;
    if (playing && L.mode == L_OWN && nplayers() > 1) { if (!told) { told = 1; add_log(LC_SYS, "Save and leave, then start again, to move the picture. Others are in your world."); } return; }
    char who[40] = "", comps[20] = "", at[80] = "";
    if (playing) {
        me.zone = (u8)my_zone; me.x = (int)my_x; me.y = (int)my_y;
        snprintf(who, sizeof who, "%s", me.name);
        if (L.mode == L_AWAY) snprintf(at, sizeof at, "%s", L.where);
        else for (int i = 0; i < FIRSTMOB; i++) if (W.e[i].type == E_COMP) snprintf(comps + strlen(comps), sizeof comps - strlen(comps), "%d", W.e[i].kind);
        leave_world();
    }
    fprintf(stderr, "brightguard: the picture moves to %s, starting again\n", on ? "the TV" : "the built-in screen");
    if (*who) setenv("BRIGHTGUARD_CHAR", who, 1); else unsetenv("BRIGHTGUARD_CHAR");
    if (*at) setenv("BRIGHTGUARD_JOIN", at, 1); else unsetenv("BRIGHTGUARD_JOIN");
    setenv("BRIGHTGUARD_COMPS", comps, 1);
    if (touring) setenv("BRIGHTGUARD_TOUR", "1", 1); else unsetenv("BRIGHTGUARD_TOUR");
    cels_stop();
    signal(SIGALRM, SIG_DFL);
    alarm(6);                                           /* should SDL get stuck closing, end; the launcher comes back */
    SDL_Quit();
    alarm(0);
    for (int i = 3; i < 256; i++) fcntl(i, F_SETFD, FD_CLOEXEC);
    execv("/proc/self/exe", argv);
    perror("brightguard: starting again");
    _exit(1);
#else
    (void)argv; (void)tv_state;
#endif
}

int main(int argc, char **argv) {
#ifdef __ANDROID__
    setenv("HOME", SDL_AndroidGetInternalStoragePath(), 1);
#endif
    if (argc > 1 && (!strcmp(argv[1], "--check") || !strcmp(argv[1], "--version"))) { printf("Brightguard %d\n", VW_BUILD); return 0; }
#ifdef _WIN32
    if (!getenv("HOME")) { static char h[600]; snprintf(h, sizeof h, "HOME=%s", getenv("APPDATA") ? getenv("APPDATA") : "."); _putenv(h); }
#endif
    upd_hand_over(argv);
#ifdef VW_FONT
    eg_font_mem = vw_font; eg_font_mem_len = (int)sizeof vw_font;
#endif
#if defined(VW_APP) && !defined(__ANDROID__) && !defined(_WIN32)
    if (!getenv("BRIGHTGUARD_EMBER")) setenv("EG_WINDOWED", "1", 0);                      /* a computer app starts in a window; F11 fills the screen */
#elif defined(VW_APP) && defined(_WIN32)
    if (!getenv("EG_WINDOWED")) _putenv("EG_WINDOWED=1");
#endif
    setvbuf(stderr, NULL, _IOLBF, 1024);
    net_start();
    make_worlds();
    find_save_dir();
    L.fd = BADSOCK;
    char *hn = host_name;
    if (getenv("BRIGHTGUARD_NAME")) snprintf(host_name, sizeof host_name, "%s", getenv("BRIGHTGUARD_NAME")); else gethostname(host_name, sizeof host_name - 1);
    for (char *p = hn; *p; p++) if (*p == '.' || (u8)*p < 32) { *p = 0; break; }
    load_realm();
    if (argc > 1 && !strcmp(argv[1], "--serve")) { name_device(); return serve(); }
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0"); SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1"); SDL_SetHint(SDL_HINT_ORIENTATIONS, "Portrait PortraitUpsideDown LandscapeLeft LandscapeRight"); SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    if (!eg_init("brightguard", "Brightguard")) return 1;
    eg_hook = on_input;
    SDL_AddEventWatch(on_leave, NULL);
#ifdef __ANDROID__
    touch_on = 1;
#endif
#ifdef VW_APP
    keys_on = !touch_on && !eg.pads[0] && !getenv("BRIGHTGUARD_EMBER");
#endif
    if (!fit_screen()) { fprintf(stderr, "brightguard: %s\n", SDL_GetError()); return 1; }
    music_start();
    make_art();
    for (int i = 0; i < NZONES; i++) { find_edges(i); find_tops(i); }
    vista_start();
    make_life();
    dolls_load();
    cels_start();
    load_options();
    set_turn();
    load_chars();
    const char *comps = getenv("BRIGHTGUARD_COMPS");      /* (moved over from the other screen: tv_watch) */
    if (getenv("BRIGHTGUARD_CHAR")) for (int i = 0; i < nchars; i++) if (!strcmp(chars[i].name, getenv("BRIGHTGUARD_CHAR"))) {      /* for tests */
        me = chars[i]; name_device();
        now_s = SDL_GetTicks() / 1000.0;
        if (getenv("BRIGHTGUARD_JOIN")) start_away(getenv("BRIGHTGUARD_JOIN")); else start_own(1);
    }
    if (getenv("BRIGHTGUARD_TOUR") || (argc > 1 && !strcmp(argv[1], "--tour"))) { name_device(); now_s = SDL_GetTicks() / 1000.0; tour_start(); }
    if (!eg.script || getenv("BRIGHTGUARD_UPDATE_URL")) upd_start();
    float t = 0, bt = 0;
    while (eg_frame()) {
        if (eg.script && !getenv("EG_REALTIME")) now_s += eg.dt; else now_s = SDL_GetTicks() / 1000.0;
        t += eg.dt;
        name_device();
        if (refit) { refit = 0; memset(fing, 0, sizeof fing); eg_touch_down = 0; eg_touch_x = eg_touch_y = 0; stick_on = 0; if (!fit_screen()) break; }     /* no thumb is where it was */
        if (fight_t > 0) fight_t -= eg.dt;
        if (boss_t) { bt = 5; boss_t = 0; }
        if (bt > 0) bt -= eg.dt;
        client_update(eg.dt);
        tour_tick(eg.dt);
        tv_watch(argv);
        upd_tick(eg.dt);
        if (upd_now) { cels_stop(); hands_home(); upd_restart(argv); }
        { static int told; if (!told && playing && screen == SC_PLAY && SDL_AtomicGet(&upd.state) == UP_READY) { told = 1; add_log(LC_SYS, "A new version of Brightguard is ready. It starts the next time you play."); } }
        if (comps && playing && my_ent >= 0 && L.mode == L_OWN) { for (; *comps; comps++) if (*comps >= '0' && *comps < '0' + NJOBS) hire(&W.c[0], *comps - '0'); comps = NULL; }
        cels_tick(); if (tale.on && (!playing || screen != SC_PLAY || mine_dead())) tale_stop();
        if (tale.on && tale.t > 0.3f && tale.out < 1) tale_cam(eg.dt); else if (playing) scene_tick(eg.dt, menu != MN_NONE); else if (bc.on || swirl >= 0) scene_off(); step_puppets(eg.dt); run_later();
        if (playing && screen != SC_PLAY && my_ent >= 0) { screen = SC_PLAY; menu = MN_NONE; typing = 0; target = -1; last_act = -1; nlogs = 0; if (me.played < 5) { add_log(LC_GOOD, "Welcome to Lanternrest. Captain Ysolde, to the east of the Beacon, has work for you."); add_log(LC_SYS, "Menu > How to play explains the fighting."); } }
        if (screen == SC_PLAY && !playing && !L.retry_until) go(SC_TITLE);
        if (screen == SC_PLAY) {
            int was = menu, told = tale.on;                /* (a press that opened a scene is not one in it) */
            if (!told) tale_watch(eg.dt, menu || mine_dead());
            if (tale.on) { my_moving = 0; turn_in = walk_vx = 0; }
            else if (!menu) { if (eg_pressed(EB_START) && !eg.down[EB_SELECT]) { open_menu(MN_MAIN); snd_ok(); } else if (eg_pressed(EB_SELECT) && !eg.down[EB_START]) { open_menu(MN_CHAT); snd_ok(); } }
            if (!tale.on && my_ent >= 0 && !mine_dead()) market_tick();
            if (menu == was && !tale.on) play_input();
            ride_on(eg.dt);
            float night;
            draw_world(t);
            if (tale.on) { tale_draw(eg.dt, told && (eg_ok() || eg_back()), told && eg_pressed(EB_START), told ? tap_x : -1, tap_y); tap_x = -1; }
            else { draw_over(t); draw_hud(); if (!menu) { draw_fishing(t); tour_draw(); } }
            if (!menu || tale.on) guest = -1;
            if (tale.on) { } else if (menu && menu == was) run_menu(); else if (menu) { /* opened just now: the same press must not choose in it */ }
            light_now(&night);
            /* the music follows the fight */
            int war = bt > 0 || fight_t > 0 || engaged();
            if (win_t > 0 && (win_t -= eg.dt) <= 0) {
                int more = 0;
                for (int i = FIRSTMOB; i < MAXENT; i++) if (V[i].type == E_MOB && V[i].zone == my_zone && !(V[i].flags & EF_DEAD) && V[i].target < FIRSTMOB) more = 1;
                if (!more && !mine_dead()) { if (win_big || fight_len > 5) { stinger(win_big ? ST_TRIUMPH : ST_WIN); if (my_ent >= 0 && P[my_ent].an < 0 && !my_moving) start_move(my_ent, AN_CHEER); } fight_t = bt = 0; war = 0; }
                win_big = 0;
            }
            fight_len = war ? fight_len + eg.dt : 0;
            int warden = 0;
            for (int i = FIRSTMOB; i < MAXENT; i++) if (V[i].type == E_MOB && is_boss(V[i].kind) && V[i].zone == my_zone && V[i].part < 0.5f) warden = 1;
            music_layers((fight_len > 7 || bt > 0 ? 2 : 0) | (warden ? 4 : 0) | (war && mine()->mhp > 0 && mine()->hp < mine()->mhp * 0.35f ? 8 : 0));
            mu_steady = tale.on;
            int land = my_room() >= 0 ? ROOMS[my_room()].zone : my_zone;
            if (!tale.on) world_sounds(halls(my_zone), night > 0.6f, eg.dt);
            music(mine_dead() ? MU_NONE : tale.on ? tale_mood() : mine()->fly && !mine()->perch ? MU_SKY : bt > 0 ? MU_BOSS : war ? MU_FIGHT : land == Z_TOWN ? MU_TOWN : halls(land) ? MU_TOLL : land == Z_FELL ? MU_FELL : night > 0.6f ? MU_NIGHT : land == Z_FEN ? MU_FEN : MU_DOWN);
            if (menu == MN_QUIT) { menu = MN_NONE; leave_world(); tour_end(); go(SC_TITLE); }
        } else { run_title(t); music(MU_TITLE); }
        eg_present();
    }
    if (playing) leave_world();
    cels_stop(); hands_home(); upd_end();
    upd.fine = 0; upd_tick(9);                          /* closed in good order: this version works */
    eg_quit();
    return 0;
}
