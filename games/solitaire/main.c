/* Felt Solitaire for Ember OS: Klondike, draw 1 or 3, daily deal, undo,
 * hints, auto-finish, and the deal saved when you leave.
 * Based on Wilson Samiano's Felt Solitaire. */
#define EG_IMPL
#include "eg.h"
#include <time.h>

/* a card: rank 1..13 | suit << 4 | 0x80 when face up; 0 = none */
#define RANK(c) ((c) & 15)
#define SUIT(c) (((c) >> 4) & 3)
#define UP(c) ((c) & 0x80)
#define RED(c) (SUIT(c) == 1 || SUIT(c) == 2)        /* hearts, diamonds */
static const char *SUIT_S[4] = {"\xE2\x99\xA0", "\xE2\x99\xA5", "\xE2\x99\xA6", "\xE2\x99\xA3"};   /* spades hearts diamonds clubs */
static const char *RANK_S[14] = {"", "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};

typedef struct {
    unsigned char stock[52], waste[52], found[4][13], tab[7][32];
    int nstock, nwaste, nfound[4], ntab[7];
    int moves;
    int recycles;
} State;

typedef struct {
    int version, draw3, daily_mode;
    unsigned seed;
    State st;
    int in_game, won;
    float elapsed;
    int played, wins, best_secs, streak, best_streak;
    int daily_day, daily_done;
} Save;
static Save sv = {.version = 2};
#define S (sv.st)

#define UNDO_MAX 300
static State undo_buf[UNDO_MAX];
static int nundo;

/* slots: 0 stock, 1 waste, 2..5 foundations, 6..12 tableau */
enum { SL_STOCK, SL_WASTE, SL_F0, SL_T0 = 6, SL_N = 13 };
static int cur = SL_T0, depth;        /* depth: how many cards from the top are selected (tableau) */
static int held_from = -1, held_n;   /* cards picked up */
static int hint_from = -1, hint_to = -1;
static float hint_until, t_now, won_at, msg_until;
static char msg[80];
static int screen;                    /* 0 game, 1 menu, 2 stats */
static int menu_sel;

/* geometry */
static int CW, CH, GAP, X0, TOPY, TABY;
static void layout(void) {
    GAP = 10;
    CW = (eg.w - GAP * 8) / 7;
    if (CW > 88) CW = 88;
    CH = CW * 7 / 5;
    X0 = (eg.w - (CW * 7 + GAP * 6)) / 2;
    TOPY = 10;
    TABY = TOPY + CH + 14;
}
static int col_x(int c) { return X0 + c * (CW + GAP); }

/* ---------- dealing ---------- */
static unsigned rng;
static unsigned rnext(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

static void deal(unsigned seed) {
    memset(&S, 0, sizeof S);
    unsigned char d[52];
    for (int s = 0; s < 4; s++) for (int r = 1; r <= 13; r++) d[s * 13 + r - 1] = (unsigned char)(r | s << 4);
    rng = seed ? seed : 1;
    for (int i = 51; i > 0; i--) { int j = rnext() % (i + 1); unsigned char t = d[i]; d[i] = d[j]; d[j] = t; }
    int k = 0;
    for (int c = 0; c < 7; c++)
        for (int r = 0; r <= c; r++) S.tab[c][S.ntab[c]++] = d[k++] | (r == c ? 0x80 : 0);
    while (k < 52) S.stock[S.nstock++] = d[k++];
    sv.seed = seed;
    sv.in_game = 1; sv.won = 0; sv.elapsed = 0;
    nundo = 0; held_from = -1; cur = SL_T0; depth = 1;
    sv.played++;
    eg_save(&sv, sizeof sv);
}

static int today(void) { time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm); return (tm.tm_year + 1900) * 10000 + (tm.tm_mon + 1) * 100 + tm.tm_mday; }
static void new_deal(int daily) {
    sv.daily_mode = daily;
    if (daily) { sv.daily_day = today(); deal((unsigned)today() * 2654435761u); }
    else deal((unsigned)time(NULL) * 2654435761u ^ (unsigned)SDL_GetTicks());
    eg_tone(300, 0.08f, EW_NOISE, 0.15f, 0);
    for (int i = 0; i < 6; i++) eg_tone_at(i * 0.04f, 1800 + i * 100, 0.03f, EW_NOISE, 0.08f, 0);
}

/* ---------- rules ---------- */
static void push_undo(void) {
    if (nundo == UNDO_MAX) { memmove(undo_buf, undo_buf + 1, sizeof(State) * (UNDO_MAX - 1)); nundo--; }
    undo_buf[nundo++] = S;
}

static int can_found(unsigned char c, int f) {
    int n = S.nfound[f];
    if (!n) return RANK(c) == 1;
    unsigned char top = S.found[f][n - 1];
    return SUIT(top) == SUIT(c) && RANK(c) == RANK(top) + 1;
}
static int can_tab(unsigned char c, int t) {
    int n = S.ntab[t];
    if (!n) return RANK(c) == 13;
    unsigned char top = S.tab[t][n - 1];
    return UP(top) && RED(top) != RED(c) && RANK(c) == RANK(top) - 1;
}
/* the cards a slot would give: up to n from its top; returns how many it can */
static int movable(int slot) {
    if (slot == SL_WASTE) return S.nwaste ? 1 : 0;
    if (slot >= SL_F0 && slot < SL_T0) return S.nfound[slot - SL_F0] ? 1 : 0;
    if (slot >= SL_T0) {
        int t = slot - SL_T0, n = 0;
        for (int i = S.ntab[t] - 1; i >= 0 && UP(S.tab[t][i]); i--) n++;
        return n;
    }
    return 0;
}
static unsigned char card_at(int slot, int from_top) {        /* from_top 1 = top card */
    if (slot == SL_WASTE) return S.nwaste ? S.waste[S.nwaste - 1] : 0;
    if (slot >= SL_F0 && slot < SL_T0) { int f = slot - SL_F0; return S.nfound[f] ? S.found[f][S.nfound[f] - 1] : 0; }
    if (slot >= SL_T0) { int t = slot - SL_T0; return S.ntab[t] >= from_top ? S.tab[t][S.ntab[t] - from_top] : 0; }
    return 0;
}
static int legal(int from, int n, int to) {
    if (from == to || to == SL_STOCK || to == SL_WASTE) return 0;
    unsigned char c = card_at(from, n);
    if (!c) return 0;
    if (to >= SL_F0 && to < SL_T0) return n == 1 && can_found(c, to - SL_F0);
    return can_tab(c, to - SL_T0);
}
static void flip_tops(void) {
    for (int t = 0; t < 7; t++)
        if (S.ntab[t] && !UP(S.tab[t][S.ntab[t] - 1])) {
            S.tab[t][S.ntab[t] - 1] |= 0x80;
            eg_tone(900, 0.04f, EW_TRI, 0.15f, 600);
        }
}
static int is_won(void) { return S.nfound[0] + S.nfound[1] + S.nfound[2] + S.nfound[3] == 52; }
static void check_won(void);

static void do_move(int from, int n, int to) {
    push_undo();
    unsigned char cards[32];
    for (int i = 0; i < n; i++) cards[i] = card_at(from, n - i);
    if (from == SL_WASTE) S.nwaste--;
    else if (from >= SL_F0 && from < SL_T0) S.nfound[from - SL_F0]--;
    else S.ntab[from - SL_T0] -= n;
    if (to >= SL_F0 && to < SL_T0) { int f = to - SL_F0; S.found[f][S.nfound[f]++] = cards[0] | 0x80; }
    else { int t = to - SL_T0; for (int i = 0; i < n; i++) S.tab[t][S.ntab[t]++] = cards[i] | 0x80; }
    S.moves++;
    flip_tops();
    if (to >= SL_F0 && to < SL_T0) { eg_tone(700 + RANK(cards[0]) * 40, 0.08f, EW_TRI, 0.3f, 300); eg_rumble(0.28f, 0.38f, 40); }
    else eg_tone(420, 0.05f, EW_NOISE, 0.12f, 0);
    check_won();
    eg_save(&sv, sizeof sv);
}

static void draw_stock(void) {
    if (!S.nstock && !S.nwaste) return;
    push_undo();
    if (!S.nstock) {
        while (S.nwaste) S.stock[S.nstock++] = S.waste[--S.nwaste] & 0x7f;
        S.recycles++;
        eg_tone(200, 0.12f, EW_NOISE, 0.15f, 0);
    } else {
        int n = sv.draw3 ? 3 : 1;
        for (int i = 0; i < n && S.nstock; i++) S.waste[S.nwaste++] = S.stock[--S.nstock] | 0x80;
        eg_tone(1400, 0.04f, EW_NOISE, 0.12f, 0);
    }
    S.moves++;
    eg_save(&sv, sizeof sv);
}

/* the best single move for a card stack: foundation first, then a tableau
   column (not moving a king from an empty column to another empty one) */
static int best_target(int from, int n) {
    if (n == 1) for (int f = 0; f < 4; f++) if (legal(from, 1, SL_F0 + f)) return SL_F0 + f;
    for (int t = 0; t < 7; t++) {
        int to = SL_T0 + t;
        if (!legal(from, n, to)) continue;
        if (!S.ntab[t] && from >= SL_T0 && S.ntab[from - SL_T0] == n) continue;
        return to;
    }
    return -1;
}

/* a hint: a useful move, or the stock */
static int find_hint(int *hf, int *hn, int *ht) {
    /* to the foundation */
    for (int s = SL_WASTE; s < SL_N; s++) {
        if (s >= SL_F0 && s < SL_T0) continue;
        if (!movable(s)) continue;
        for (int f = 0; f < 4; f++) if (legal(s, 1, SL_F0 + f)) { *hf = s; *hn = 1; *ht = SL_F0 + f; return 1; }
    }
    /* uncover a face-down card, or bring a king to an empty column */
    for (int t = 0; t < 7; t++) {
        int s = SL_T0 + t, n = movable(s);
        if (!n) continue;
        if (n == S.ntab[t] && RANK(card_at(s, n)) == 13) continue;     /* already at the bottom */
        int to = best_target(s, n);
        if (to >= SL_T0) { *hf = s; *hn = n; *ht = to; return 1; }
    }
    if (S.nwaste) { int to = best_target(SL_WASTE, 1); if (to >= 0) { *hf = SL_WASTE; *hn = 1; *ht = to; return 1; } }
    if (S.nstock || S.nwaste) { *hf = SL_STOCK; *hn = 0; *ht = SL_STOCK; return 1; }
    return 0;
}

/* everything face up and nothing left to draw: it can finish itself */
static int can_autofinish(void) {
    if (S.nstock || S.nwaste > 0) return 0;
    for (int t = 0; t < 7; t++) for (int i = 0; i < S.ntab[t]; i++) if (!UP(S.tab[t][i])) return 0;
    return !is_won();
}
static int autofinishing;
static float auto_next;

static void check_won(void) {
    if (is_won() && !sv.won) {
        sv.won = 1;
        won_at = t_now;
        sv.wins++;
        sv.streak++;
        if (sv.streak > sv.best_streak) sv.best_streak = sv.streak;
        if (!sv.best_secs || (int)sv.elapsed < sv.best_secs) sv.best_secs = (int)sv.elapsed;
        if (sv.daily_mode) sv.daily_done = sv.daily_day;
        float n[6] = {523, 659, 784, 1047, 1319, 1568};
        for (int k = 0; k < 6; k++) eg_tone_at(k * 0.12f, n[k], 0.4f, EW_TRI, 0.3f, 0);
        eg_rumble(0.70f, 0.60f, 260);
        eg_save(&sv, sizeof sv);
    }
}

/* ---------- drawing ---------- */
static const Col FELT = RGB(22, 86, 52), FELT_LINE = RGB(40, 118, 76);
/* the Ember OS flame for the card backs (installed with the launcher) */
static SDL_Texture *flame_tex(void) {
    static SDL_Texture *t;
    static int tried;
    if (!tried) {
        tried = 1;
        const char *p[] = {getenv("EG_FLAME"), "/usr/share/ember/icons/brand-mark.png", NULL};
        for (int i = 0; !t && i < 3; i++) if (p[i]) t = IMG_LoadTexture(eg.ren, p[i]);
    }
    return t;
}

static void draw_card(int x, int y, unsigned char c, int sel, int lifted) {
    if (lifted) { eg_round(x + 4, y + 6, CW, CH, 8, RGBA(0, 0, 0, 90)); }
    else eg_round(x + 1, y + 2, CW, CH, 8, RGBA(0, 0, 0, 60));
    if (!UP(c)) {
        eg_round(x, y, CW, CH, 8, RGB(240, 234, 228));
        eg_round(x + 3, y + 3, CW - 6, CH - 6, 6, C_ORANGE);
        eg_round(x + 7, y + 7, CW - 14, CH - 14, 5, RGB(220, 92, 34));
        /* a diamond lattice (kept inside the card), and the Ember flame */
        SDL_Rect clip = {x + 7, y + 7, CW - 14, CH - 14};
        SDL_RenderSetClipRect(eg.ren, &clip);
        for (int k = -CH; k < CW; k += 12) {
            Col lc = RGBA(255, 170, 100, 80);
            eg_line((float)(x + k), (float)y, (float)(x + k + CH), (float)(y + CH), 1.2f, lc);
            eg_line((float)(x + k + CH), (float)y, (float)(x + k), (float)(y + CH), 1.2f, lc);
        }
        SDL_RenderSetClipRect(eg.ren, NULL);
        SDL_Texture *ft = flame_tex();
        if (ft) {
            int fh = CH / 2, fw = fh * 200 / 240;
            SDL_Rect r = {x + (CW - fw) / 2, y + (CH - fh) / 2, fw, fh};
            SDL_RenderCopy(eg.ren, ft, NULL, &r);
        }
    } else {
        eg_round(x, y, CW, CH, 8, RGB(250, 247, 242));
        Col ink = RED(c) ? RGB(200, 40, 40) : RGB(28, 26, 30);
        char b[16];
        snprintf(b, sizeof b, "%s", RANK_S[RANK(c)]);
        eg_text(eg.f_med, b, x + 6, y + 3, ink, 0);
        eg_text(eg.f_small, SUIT_S[SUIT(c)], x + 7 + eg_text_w(eg.f_med, b) + 2, y + 7, ink, 0);
        eg_text(eg.f_big, SUIT_S[SUIT(c)], x + CW / 2, y + CH / 2 - 14, ink, 1);
    }
    if (sel) eg_frame_round(x - 3, y - 3, CW + 6, CH + 6, 10, 3, C_GOLD);
}
static void draw_empty(int x, int y, const char *mark, int sel) {
    eg_frame_round(x, y, CW, CH, 8, 2, FELT_LINE);
    if (mark) eg_text(eg.f_big, mark, x + CW / 2, y + CH / 2 - 24, FELT_LINE, 1);
    if (sel) eg_frame_round(x - 3, y - 3, CW + 6, CH + 6, 10, 3, C_GOLD);
}

/* tableau offsets: shrink so the tallest column fits above the footer */
static void tab_offsets(int t, int *down_off, int *up_off) {
    int nd = 0, nu = 0;
    for (int i = 0; i < S.ntab[t]; i++) { if (UP(S.tab[t][i])) nu++; else nd++; }
    *down_off = 10; *up_off = 26;
    int room = eg.h - 40 - TABY - CH;
    while (nd * *down_off + (nu > 0 ? nu - 1 : 0) * *up_off > room && *up_off > 12) (*up_off)--;
    while (nd * *down_off + (nu > 0 ? nu - 1 : 0) * *up_off > room && *down_off > 4) (*down_off)--;
}
static int tab_card_y(int t, int i) {
    int d, u, y = TABY;
    tab_offsets(t, &d, &u);
    for (int k = 0; k < i; k++) y += UP(S.tab[t][k]) ? u : d;
    return y;
}
static void slot_pos(int slot, int *x, int *y) {
    if (slot == SL_STOCK) { *x = col_x(0); *y = TOPY; }
    else if (slot == SL_WASTE) { *x = col_x(1); *y = TOPY; }
    else if (slot < SL_T0) { *x = col_x(3 + slot - SL_F0); *y = TOPY; }
    else { int t = slot - SL_T0; *x = col_x(t); *y = S.ntab[t] ? tab_card_y(t, S.ntab[t] - 1) : TABY; }
}

static void draw_table(void) {
    eg_clear(FELT);
    /* a soft vignette */
    for (int i = 0; i < 6; i++) eg_frame_round(-i * 6, -i * 6, eg.w + i * 12, eg.h + i * 12, 40, 6, RGBA(0, 0, 0, 18));
    int hold = held_from >= 0;
    /* stock */
    if (S.nstock) draw_card(col_x(0), TOPY, S.stock[S.nstock - 1] & 0x7f, cur == SL_STOCK && !hold, 0);
    else draw_empty(col_x(0), TOPY, S.nwaste ? "\xE2\x86\xBA" : NULL, cur == SL_STOCK && !hold);
    /* waste: up to three fanned */
    int nw = S.nwaste < (sv.draw3 ? 3 : 1) ? S.nwaste : (sv.draw3 ? 3 : 1);
    if (!S.nwaste) draw_empty(col_x(1), TOPY, NULL, cur == SL_WASTE && !hold);
    for (int i = 0; i < nw; i++) {
        int idx = S.nwaste - nw + i, top = idx == S.nwaste - 1;
        if (top && held_from == SL_WASTE) continue;
        draw_card(col_x(1) + i * 14, TOPY, S.waste[idx], top && cur == SL_WASTE && !hold, 0);
    }
    /* foundations */
    for (int f = 0; f < 4; f++) {
        int x = col_x(3 + f), s = SL_F0 + f, n = S.nfound[f] - (held_from == s ? 1 : 0);
        if (n > 0) draw_card(x, TOPY, S.found[f][n - 1], cur == s, 0);
        else draw_empty(x, TOPY, "A", cur == s);
        if (n <= 0 && cur == s) { }
    }
    /* tableau */
    for (int t = 0; t < 7; t++) {
        int s = SL_T0 + t, n = S.ntab[t] - (held_from == s ? held_n : 0);
        if (!S.ntab[t] || n <= 0) draw_empty(col_x(t), TABY, "K", cur == s && (!S.ntab[t] || hold));
        for (int i = 0; i < n; i++) {
            int sel = !hold && cur == s && i >= S.ntab[t] - depth;
            draw_card(col_x(t), tab_card_y(t, i), S.tab[t][i], sel && i == S.ntab[t] - depth, 0);
            if (sel && i > S.ntab[t] - depth) eg_frame_round(col_x(t) - 3, tab_card_y(t, i) - 3, CW + 6, CH + 6, 10, 3, C_GOLD);
        }
        if (hold && cur == s && n > 0) {
            int y = tab_card_y(t, n - 1);
            eg_frame_round(col_x(t) - 3, y - 3, CW + 6, CH + 6, 10, 3, legal(held_from, held_n, s) ? C_GOLD : RGB(200, 60, 60));
        }
    }
    /* hint arrows */
    if (hint_from >= 0 && t_now < hint_until) {
        int fx, fy, tx, ty;
        slot_pos(hint_from, &fx, &fy); slot_pos(hint_to, &tx, &ty);
        Col c = RGBA(255, 220, 120, (Uint8)(150 + 100 * sinf(t_now * 8)));
        eg_frame_round(fx - 5, fy - 5, CW + 10, CH + 10, 12, 4, c);
        if (hint_to != hint_from) { eg_frame_round(tx - 5, ty - 5, CW + 10, CH + 10, 12, 4, c); eg_line(fx + CW / 2, fy + CH / 2, tx + CW / 2, ty + CH / 2, 4, c); }
    }
    /* the held cards, lifted above the slot under the cursor */
    if (hold) {
        int x, y;
        slot_pos(cur, &x, &y);
        if (cur >= SL_T0 && S.ntab[cur - SL_T0] - (held_from == cur ? held_n : 0) > 0) y += 28;
        y -= 14 + (int)(3 * sinf(t_now * 6));
        x += 8;
        for (int i = 0; i < held_n; i++) draw_card(x, y + i * 26, card_at(held_from, held_n - i), 0, 1);
    }
}

static void draw_hud(void) {
    char b[80];
    int secs = (int)sv.elapsed;
    snprintf(b, sizeof b, "%s%s   %d moves   %d:%02d", sv.daily_mode ? "Daily deal   " : "", sv.draw3 ? "Draw 3" : "Draw 1", S.moves, secs / 60, secs % 60);
    eg_rect(0, eg.h - 34, eg.w, 34, RGBA(0, 0, 0, 120));
    const char *hint = held_from >= 0 ? "A  put down     B  cancel" : "A  pick up     Y  auto     X  undo     L  hint     START  menu";
    eg_text(eg.f_small, eg_hint(hint), 14, eg.h - 27, RGB(220, 230, 222), 0);
    /* moves and time in the free spot between the waste and the foundations */
    (void)b;
    int sx = col_x(2) + CW / 2 + 7, sy = TOPY + 10;
    char l1[32], l2[32];
    snprintf(l1, sizeof l1, "%d", S.moves);
    snprintf(l2, sizeof l2, "%d:%02d", secs / 60, secs % 60);
    eg_text(eg.f_small, sv.daily_mode ? "Daily" : sv.draw3 ? "Draw 3" : "Draw 1", sx, sy, RGB(170, 210, 186), 1);
    eg_text(eg.f_med, l1, sx, sy + 24, C_CREAM, 1);
    eg_text(eg.f_small, "moves", sx, sy + 52, RGB(170, 210, 186), 1);
    eg_text(eg.f_small, l2, sx, sy + 76, C_CREAM, 1);
    if (msg[0] && t_now < msg_until) {
        int w = eg_text_w(eg.f_med, msg) + 40;
        eg_round((eg.w - w) / 2, eg.h - 90, w, 44, 14, RGBA(0, 0, 0, 170));
        eg_text(eg.f_med, msg, eg.w / 2, eg.h - 82, C_CREAM, 1);
    }
}
static void say(const char *m) { snprintf(msg, sizeof msg, "%s", m); msg_until = t_now + 1.8f; }

/* the classic win: cards bounce off the bottom of the screen */
typedef struct { float x, y, vx, vy; unsigned char c; } Bouncer;
static Bouncer bnc[52];
static int nbnc;
static float bnc_next;
static void draw_win(void) {
    if (nbnc < 52 && t_now >= bnc_next) {
        int f = nbnc % 4;
        Bouncer *b = &bnc[nbnc];
        b->c = (unsigned char)((13 - nbnc / 4) | f << 4 | 0x80);
        b->x = (float)col_x(3 + f); b->y = (float)TOPY;
        b->vx = (eg_rand() < 0.5f ? -1 : 1) * (120 + eg_rand() * 160);
        b->vy = -eg_rand() * 200;
        nbnc++;
        bnc_next = t_now + 0.18f;
    }
    for (int i = 0; i < nbnc; i++) {
        Bouncer *b = &bnc[i];
        b->vy += 900 * eg.dt; b->x += b->vx * eg.dt; b->y += b->vy * eg.dt;
        if (b->y + CH > eg.h) { b->y = (float)(eg.h - CH); b->vy *= -0.72f; }
        if (b->x > -CW && b->x < eg.w) draw_card((int)b->x, (int)b->y, b->c, 0, 0);
    }
    int w = 360;
    eg_round((eg.w - w) / 2, 150, w, 120, 18, RGBA(0, 0, 0, 170));
    eg_text(eg.f_big, "You won!", eg.w / 2, 164, C_GOLD, 1);
    char b[64];
    snprintf(b, sizeof b, "%d moves in %d:%02d", S.moves, (int)sv.elapsed / 60, (int)sv.elapsed % 60);
    eg_text(eg.f_small, b, eg.w / 2, 216, C_CREAM, 1);
    eg_text(eg.f_small, eg_hint("A  new deal     START  menu"), eg.w / 2, 240, RGB(200, 214, 204), 1);
}

/* ---------- menu ---------- */
enum { MN_RESUME, MN_NEW, MN_DAILY, MN_RESTART, MN_DRAW, MN_STATS, MN_N };
static void draw_menu(void) {
    eg_rect(0, 0, eg.w, eg.h, RGBA(0, 0, 0, 160));
    const char *items[MN_N] = {"Resume", "New deal", "Daily deal", "Restart this deal", "Draw", "Statistics"};
    int w = 380, rh = 46, h = MN_N * rh + 70, x = (eg.w - w) / 2, y = (eg.h - 34 - h) / 2;
    eg_round(x, y, w, h, 18, RGB(20, 50, 34));
    eg_text(eg.f_med, "Felt Solitaire", eg.w / 2, y + 14, C_GOLD, 1);
    for (int i = 0; i < MN_N; i++) {
        int yy = y + 56 + i * rh, sel = i == menu_sel;
        if (sel) eg_round(x + 14, yy, w - 28, rh - 6, 10, C_GOLD);
        Col tc = sel ? RGB(20, 30, 24) : C_CREAM;
        eg_text(eg.f_med, items[i], x + 32, yy + 7, tc, 0);
        if (i == MN_DRAW) eg_text(eg.f_med, sv.draw3 ? "< 3 cards >" : "< 1 card >", x + w - 32, yy + 7, sel ? tc : C_DIM, 2);
        if (i == MN_DAILY && sv.daily_done == today()) eg_text(eg.f_small, "solved today", x + w - 32, yy + 11, sel ? tc : C_DIM, 2);
    }
    eg_footer(menu_sel == MN_DRAW ? "LEFT/RIGHT  change     B  back" : "A  select     B  back     SELECT+START  quit");
}
static void draw_stats(void) {
    eg_rect(0, 0, eg.w, eg.h, RGBA(0, 0, 0, 170));
    int w = 400, h = 270, x = (eg.w - w) / 2, y = 70;
    eg_round(x, y, w, h, 18, RGB(20, 50, 34));
    eg_text(eg.f_med, "Statistics", eg.w / 2, y + 14, C_GOLD, 1);
    char b[64];
    const char *k[5] = {"Games played", "Games won", "Win rate", "Best time", "Best streak"};
    for (int i = 0; i < 5; i++) {
        int yy = y + 62 + i * 38;
        eg_text(eg.f_med, k[i], x + 30, yy, C_CREAM, 0);
        if (i == 0) snprintf(b, sizeof b, "%d", sv.played);
        if (i == 1) snprintf(b, sizeof b, "%d", sv.wins);
        if (i == 2) snprintf(b, sizeof b, "%d%%", sv.played ? sv.wins * 100 / sv.played : 0);
        if (i == 3) { if (sv.best_secs) snprintf(b, sizeof b, "%d:%02d", sv.best_secs / 60, sv.best_secs % 60); else snprintf(b, sizeof b, "-"); }
        if (i == 4) snprintf(b, sizeof b, "%d", sv.best_streak);
        eg_text(eg.f_med, b, x + w - 30, yy, C_GOLD, 2);
    }
    eg_footer("B  back");
}

/* ---------- input ---------- */
static void move_cursor(int dx, int dy) {
    if (dy < 0) {
        if (cur >= SL_T0) {
            int t = cur - SL_T0, m = movable(cur);
            if (held_from < 0 && depth < m) { depth++; return; }       /* select more of the column */
            cur = t <= 1 ? t : t == 2 ? SL_WASTE : SL_F0 + (t - 3);
        }
    } else if (dy > 0) {
        if (cur >= SL_T0) { if (held_from < 0 && depth > 1) depth--; return; }
        int col = cur == SL_STOCK ? 0 : cur == SL_WASTE ? 1 : 3 + cur - SL_F0;
        cur = SL_T0 + col;
        depth = 1;
    } else if (dx) {
        if (cur >= SL_T0) { cur = SL_T0 + (cur - SL_T0 + 7 + dx) % 7; depth = 1; }
        else {
            static const int order[6] = {SL_STOCK, SL_WASTE, SL_F0, SL_F0 + 1, SL_F0 + 2, SL_F0 + 3};
            int k = 0;
            for (int i = 0; i < 6; i++) if (order[i] == cur) k = i;
            cur = order[(k + 6 + dx) % 6];
        }
    }
    if (cur >= SL_T0) { int m = movable(cur); if (depth > m) depth = m > 0 ? m : 1; }
    eg_tone(1200, 0.015f, EW_SQUARE, 0.05f, 0);
}

static void action_a(void) {
    if (held_from >= 0) {
        if (cur == held_from) { held_from = -1; return; }
        if (legal(held_from, held_n, cur)) { do_move(held_from, held_n, cur); held_from = -1; depth = 1; }
        else { eg_tone(120, 0.1f, EW_SQUARE, 0.2f, 0); eg_rumble(0.45f, 0.30f, 75); say("That card can't go there"); }
        return;
    }
    if (cur == SL_STOCK) { draw_stock(); return; }
    int n = cur >= SL_T0 ? depth : 1;
    if (movable(cur) < n || n < 1) { eg_tone(120, 0.08f, EW_SQUARE, 0.15f, 0); return; }
    held_from = cur; held_n = n;
    eg_tone(800, 0.04f, EW_NOISE, 0.1f, 0);
}

static void action_auto(void) {
    if (held_from >= 0) return;
    if (cur == SL_STOCK) { draw_stock(); return; }
    int n = cur >= SL_T0 ? depth : 1;
    if (movable(cur) < n) return;
    int to = best_target(cur, n);
    if (to >= 0) { do_move(cur, n, to); depth = 1; }
    else { eg_tone(120, 0.08f, EW_SQUARE, 0.15f, 0); eg_rumble(0.40f, 0.28f, 70); say("No move for that card"); }
}

int main(void) {
    if (!eg_init("solitaire", "Felt Solitaire")) return 1;
    layout();
    Save ld;
    if (eg_load(&ld, sizeof ld) && ld.version == 2) sv = ld;
    if (!sv.in_game || sv.won) new_deal(0);
    if (getenv("EG_SOL_ALMOST")) {                  /* testing: a game a few moves from the end */
        memset(&S, 0, sizeof S);
        for (int f = 0; f < 4; f++) for (int r = 1; r <= 10; r++) S.found[f][S.nfound[f]++] = (unsigned char)(r | f << 4 | 0x80);
        for (int f = 0; f < 4; f++) for (int r = 13; r >= 11; r--) S.tab[f][S.ntab[f]++] = (unsigned char)(r | f << 4 | 0x80);
        sv.won = 0;
    }
    while (eg_frame()) {
        t_now += eg.dt;
        if (screen == 0 && !sv.won) sv.elapsed += eg.dt;
        if (screen == 0) {
            if (sv.won) {
                if (eg_ok()) { nbnc = 0; new_deal(0); }
                if (eg_pressed(EB_START)) { screen = 1; menu_sel = MN_NEW; }
            } else if (autofinishing) {
                if (t_now >= auto_next) {
                    int done = 0;
                    for (int s = SL_T0; s < SL_N && !done; s++)
                        for (int f = 0; f < 4 && !done; f++)
                            if (movable(s) && legal(s, 1, SL_F0 + f)) { do_move(s, 1, SL_F0 + f); done = 1; }
                    if (!done || sv.won) autofinishing = 0;
                    auto_next = t_now + 0.07f;
                }
            } else {
                if (eg_pressed(EB_LEFT)) move_cursor(-1, 0);
                if (eg_pressed(EB_RIGHT)) move_cursor(1, 0);
                if (eg_pressed(EB_UP)) move_cursor(0, -1);
                if (eg_pressed(EB_DOWN)) move_cursor(0, 1);
                if (eg_ok()) action_a();
                if (eg_back()) held_from = -1;
                if (eg_pressed(EB_Y)) action_auto();
                if (eg_pressed(EB_R)) { held_from = -1; draw_stock(); }
                if (eg_pressed(EB_X) && held_from < 0) {
                    if (nundo) { S = undo_buf[--nundo]; eg_tone(500, 0.06f, EW_TRI, 0.2f, -900); depth = 1; eg_save(&sv, sizeof sv); }
                    else say("Nothing to undo");
                }
                if (eg_pressed(EB_L)) {
                    int hf, hn, ht;
                    if (find_hint(&hf, &hn, &ht)) { hint_from = hf; hint_to = ht; hint_until = t_now + 1.6f; }
                    else say("No moves left. Try a new deal.");
                }
                if (eg_pressed(EB_START)) { screen = 1; menu_sel = 0; held_from = -1; }
                if (can_autofinish()) { autofinishing = 1; auto_next = t_now + 0.3f; say("Finishing..."); }
            }
        } else if (screen == 1) {
            if (eg_pressed(EB_UP)) menu_sel = (menu_sel + MN_N - 1) % MN_N;
            if (eg_pressed(EB_DOWN)) menu_sel = (menu_sel + 1) % MN_N;
            if (menu_sel == MN_DRAW && (eg_pressed(EB_LEFT) || eg_pressed(EB_RIGHT))) { sv.draw3 = !sv.draw3; eg_save(&sv, sizeof sv); }
            if (eg_back() || eg_pressed(EB_START)) screen = 0;
            else if (eg_ok()) {
                if (menu_sel == MN_RESUME) screen = 0;
                if (menu_sel == MN_NEW) { if (!sv.won && S.moves) sv.streak = 0; nbnc = 0; new_deal(0); screen = 0; }
                if (menu_sel == MN_DAILY) { if (!sv.won && S.moves) sv.streak = 0; nbnc = 0; new_deal(1); screen = 0; say("Today's deal: the same for everyone"); }
                if (menu_sel == MN_RESTART) { unsigned s = sv.seed; int dm = sv.daily_mode; sv.played--; deal(s); sv.daily_mode = dm; nbnc = 0; screen = 0; }
                if (menu_sel == MN_DRAW) { sv.draw3 = !sv.draw3; eg_save(&sv, sizeof sv); }
                if (menu_sel == MN_STATS) screen = 2;
            }
        } else if (screen == 2) {
            if (eg_back() || eg_ok()) screen = 1;
        }

        draw_table();
        if (sv.won) draw_win();
        draw_hud();
        if (screen == 1) draw_menu();
        if (screen == 2) draw_stats();
        eg_present();
    }
    eg_save(&sv, sizeof sv);
    eg_quit();
    return 0;
}
