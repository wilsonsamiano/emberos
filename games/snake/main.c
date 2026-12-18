/* Snake for Ember OS: steer a growing snake around a grid, eat, don't bite
 * yourself. Two ways to play (walls end the game, or no walls: the snake comes
 * out the other side), nine starting speeds that keep rising as you eat, a
 * bonus treat now and then, three colour themes and a best score per way to
 * play, kept in $HOME/.config/ember-games/snake.sav. */
#define EG_IMPL
#include "eg.h"

typedef struct { const char *name; Col bg, panel, field, grid, edge, body, head, food, bonus, text, dim, accent; } Theme;
static const Theme THEMES[] = {
    {"Ember", RGB(18, 16, 20), RGB(30, 27, 34), RGB(26, 23, 30), RGB(34, 31, 39), RGB(64, 58, 70), RGB(255, 122, 48), RGB(255, 186, 73),
     RGB(232, 70, 42), RGB(255, 214, 120), RGB(240, 234, 228), RGB(165, 156, 150), RGB(255, 122, 48)},
    {"Pocket LCD", RGB(52, 64, 44), RGB(66, 80, 56), RGB(160, 178, 112), RGB(150, 168, 104), RGB(40, 52, 32), RGB(40, 52, 32), RGB(24, 32, 20),
     RGB(40, 52, 32), RGB(24, 32, 20), RGB(214, 226, 172), RGB(150, 168, 120), RGB(196, 214, 140)},
    {"Midnight", RGB(12, 16, 32), RGB(22, 28, 52), RGB(18, 24, 44), RGB(24, 31, 56), RGB(52, 64, 104), RGB(110, 168, 255), RGB(190, 220, 255),
     RGB(255, 110, 160), RGB(255, 220, 120), RGB(230, 236, 255), RGB(140, 150, 190), RGB(110, 168, 255)},
};
#define NTHEMES 3

enum { MODE_WALLS, MODE_WRAP, NMODES };
static const char *MODE_NAMES[NMODES] = {"Walls", "No walls"};

typedef struct {
    int version, theme, mode, level;
    int best[NMODES];
} Save;
static Save sv = {1, 0, MODE_WALLS, 3, {0, 0}};

/* the grid: the same size on every screen, so a score means the same everywhere */
#define COLS 30
#define ROWS 21
#define CELL 17
#define MAXLEN (COLS * ROWS)

enum { DIR_UP, DIR_RIGHT, DIR_DOWN, DIR_LEFT };
static const int DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};

static int sx[MAXLEN], sy[MAXLEN];      /* the snake, head first */
static int len, grow, dir, queue[3], nqueue;
static int food_x = -1, food_y = -1, bonus_x = -1, bonus_y, eaten, score, new_best, won;
static float bonus_left, tick_left, tick_len, t_now, over_at, eat_flash;

enum { SCR_MENU, SCR_PLAY, SCR_PAUSE, SCR_OVER };
static int screen = SCR_MENU, menu_sel, pause_sel;
#define T (&THEMES[sv.theme % NTHEMES])

/* seconds per step: level 1 is gentle, 9 is quick; every treat speeds it up a little */
static float base_tick(void) { return 0.20f - (sv.level - 1) * 0.0165f; }
static void set_speed(void) {
    tick_len = base_tick() * powf(0.985f, (float)eaten);
    if (tick_len < 0.045f) tick_len = 0.045f;
}

static int on_snake(int x, int y, int from) {
    for (int i = from; i < len; i++) if (sx[i] == x && sy[i] == y) return 1;
    return 0;
}

/* a free cell (not the snake, the food or the bonus), picked fairly; 0 when
   there is none left */
static int free_cell(int *ox, int *oy) {
    int nfree = 0;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++)
            if (!on_snake(x, y, 0) && !(x == food_x && y == food_y) && !(x == bonus_x && y == bonus_y)) nfree++;
    if (nfree <= 0) return 0;
    int k = eg_randi(nfree);
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            if (on_snake(x, y, 0) || (x == food_x && y == food_y) || (x == bonus_x && y == bonus_y)) continue;
            if (k-- == 0) { *ox = x; *oy = y; return 1; }
        }
    return 0;
}

static void new_game(void) {
    len = 4; grow = 0; dir = DIR_RIGHT; nqueue = 0;
    for (int i = 0; i < len; i++) { sx[i] = COLS / 2 - 4 - i; sy[i] = ROWS / 2; }
    score = eaten = new_best = won = 0;
    bonus_x = -1; bonus_left = 0; eat_flash = 0;
    set_speed();
    tick_left = tick_len;
    food_x = food_y = -1;
    free_cell(&food_x, &food_y);
    screen = SCR_PLAY;
    fprintf(stderr, "snake: new game, %s, level %d\n", MODE_NAMES[sv.mode], sv.level);
}

static void game_over(int filled) {
    screen = SCR_OVER;
    over_at = t_now;
    won = filled;
    if (score > sv.best[sv.mode]) { sv.best[sv.mode] = score; new_best = 1; }
    eg_save(&sv, sizeof sv);
    fprintf(stderr, "snake: game over, score %d, length %d%s\n", score, len, new_best ? " (new best)" : "");
    if (filled) {
        float n[5] = {523, 659, 784, 1047, 1319};
        for (int k = 0; k < 5; k++) eg_tone_at(k * 0.1f, n[k], 0.3f, EW_TRI, 0.3f, 0);
        eg_rumble(0.6f, 0.6f, 300);
    } else {
        eg_tone(220, 0.35f, EW_SQUARE, 0.22f, -300);
        eg_tone_at(0.12f, 110, 0.4f, EW_NOISE, 0.12f, 0);
        eg_rumble(0.85f, 0.5f, 260);
    }
}

/* a turn is kept until its step comes (a few can wait), so quick turns aren't lost */
static void turn_to(int d) {
    int last = nqueue ? queue[nqueue - 1] : dir;
    if (d == last || d == (last + 2) % 4 || nqueue >= 3) return;   /* no turning back on yourself */
    queue[nqueue++] = d;
}

static void step(void) {
    if (nqueue) { dir = queue[0]; memmove(queue, queue + 1, sizeof(int) * (size_t)--nqueue); }
    int nx = sx[0] + DX[dir], ny = sy[0] + DY[dir];
    if (sv.mode == MODE_WRAP) { nx = (nx + COLS) % COLS; ny = (ny + ROWS) % ROWS; }
    else if (nx < 0 || ny < 0 || nx >= COLS || ny >= ROWS) { game_over(0); return; }
    /* the tail moves out of the way this step, unless the snake is growing */
    for (int i = 0; i < len - (grow ? 0 : 1); i++)
        if (sx[i] == nx && sy[i] == ny) { game_over(0); return; }
    if (grow > 0) { if (len < MAXLEN) len++; grow--; }
    memmove(sx + 1, sx, sizeof(int) * (size_t)(len - 1));
    memmove(sy + 1, sy, sizeof(int) * (size_t)(len - 1));
    sx[0] = nx; sy[0] = ny;
    if (nx == food_x && ny == food_y) {
        eaten++;
        score += sv.level;
        grow += 1;
        eat_flash = 0.15f;
        set_speed();
        eg_tone(880, 0.05f, EW_SQUARE, 0.18f, 600);
        eg_rumble(0.15f, 0.3f, 30);
        if (len + grow >= MAXLEN) { game_over(1); return; }          /* it fills the board: a win */
        food_x = food_y = -1;
        if (!free_cell(&food_x, &food_y)) { game_over(1); return; }
        /* now and then a bonus treat, for a short while */
        if (bonus_x < 0 && eaten % 5 == 0) {
            int bx, by;
            if (free_cell(&bx, &by)) { bonus_x = bx; bonus_y = by; bonus_left = 6.0f; }
        }
    } else if (nx == bonus_x && ny == bonus_y) {
        int pts = sv.level * (2 + (int)(bonus_left * 1.5f));
        score += pts;
        grow += 2;
        bonus_x = -1;
        eat_flash = 0.25f;
        float n[3] = {784, 988, 1319};
        for (int k = 0; k < 3; k++) eg_tone_at(k * 0.05f, n[k], 0.08f, EW_SQUARE, 0.16f, 0);
        eg_rumble(0.3f, 0.5f, 70);
        fprintf(stderr, "snake: bonus, %d points\n", pts);
        if (len + grow >= MAXLEN) game_over(1);
    }
}

/* ---------- drawing ---------- */
static int fx0, fy0;                    /* the field's top left corner on screen */

static void cell_rect(int x, int y, int inset, int r, Col c) {
    eg_round(fx0 + x * CELL + inset, fy0 + y * CELL + inset, CELL - 2 * inset, CELL - 2 * inset, r, c);
}

static Col mix(Col a, Col b, float k) {
    return RGBA((Uint8)(a.r + (b.r - a.r) * k), (Uint8)(a.g + (b.g - a.g) * k), (Uint8)(a.b + (b.b - a.b) * k), a.a);
}

static void draw_field(void) {
    int fw = COLS * CELL, fh = ROWS * CELL;
    fx0 = (eg.w - fw) / 2;
    fy0 = 52;
    /* the wall: solid in Walls, dashed when the snake passes through */
    if (sv.mode == MODE_WALLS) eg_round(fx0 - 6, fy0 - 6, fw + 12, fh + 12, 8, T->edge);
    else
        for (int i = 0; i < (fw + fh) * 2 / 24; i++) {
            int d = i * 24, x, y, w = 12, h = 4;
            if (d < fw) { x = fx0 + d; y = fy0 - 6; }
            else if (d < fw + fh) { x = fx0 + fw + 2; y = fy0 + d - fw; w = 4; h = 12; }
            else if (d < 2 * fw + fh) { x = fx0 + fw - (d - fw - fh) - 12; y = fy0 + fh + 2; }
            else { x = fx0 - 6; y = fy0 + fh - (d - 2 * fw - fh) - 12; w = 4; h = 12; }
            eg_rect(x, y, w, h, T->edge);
        }
    eg_rect(fx0, fy0, fw, fh, T->field);
    for (int y = 0; y < ROWS; y++)          /* a faint checker, to judge distances */
        for (int x = (y & 1); x < COLS; x += 2) eg_rect(fx0 + x * CELL, fy0 + y * CELL, CELL, CELL, T->grid);
}

static void draw_snake(int dead) {
    for (int i = len - 1; i >= 0; i--) {
        Col c = i == 0 ? T->head : mix(T->body, T->head, i < 6 ? (6 - i) / 12.0f : 0);
        if (dead && fmodf(t_now - over_at, 0.3f) < 0.15f && t_now - over_at < 1.2f) c = T->dim;
        cell_rect(sx[i], sy[i], 1, 4, c);
        /* fill the gap to the next piece so the body reads as one */
        if (i + 1 < len) {
            int ddx = sx[i + 1] - sx[i], ddy = sy[i + 1] - sy[i];
            if (abs(ddx) + abs(ddy) == 1) {
                int px = fx0 + sx[i] * CELL, py = fy0 + sy[i] * CELL;
                if (ddx) eg_rect(px + (ddx > 0 ? CELL - 4 : -3), py + 3, 7, CELL - 6, c);
                else eg_rect(px + 3, py + (ddy > 0 ? CELL - 4 : -3), CELL - 6, 7, c);
            }
        }
    }
    /* eyes on the head, looking where it's going */
    int hx = fx0 + sx[0] * CELL + CELL / 2, hy = fy0 + sy[0] * CELL + CELL / 2;
    int ex = DX[dir] * 3, ey = DY[dir] * 3, px = -DY[dir] * 4, py = DX[dir] * 4;
    Col eye = sv.theme == 1 ? T->field : T->bg;
    eg_rect(hx + ex + px - 1, hy + ey + py - 1, 3, 3, eye);
    eg_rect(hx + ex - px - 1, hy + ey - py - 1, 3, 3, eye);
}

static void draw_food(void) {
    float p = 1 + 0.12f * sinf(t_now * 6);
    float cx = fx0 + food_x * CELL + CELL / 2.0f, cy = fy0 + food_y * CELL + CELL / 2.0f;
    if (sv.theme == 1) {                    /* the LCD theme stays square, like a pixel */
        int s = (int)(11 * p);
        eg_rect((int)cx - s / 2, (int)cy - s / 2, s, s, T->food);
    } else {
        Col g = T->food; g.a = 70;
        eg_circle(cx, cy, CELL * 0.55f * p, g);
        eg_circle(cx, cy, CELL * 0.34f * p, T->food);
    }
    if (bonus_x >= 0) {
        float bx = fx0 + bonus_x * CELL + CELL / 2.0f, by = fy0 + bonus_y * CELL + CELL / 2.0f;
        int blink = bonus_left < 2 && fmodf(t_now, 0.25f) < 0.12f;
        if (!blink) {
            /* a four-point star */
            float r = CELL * 0.62f, q = CELL * 0.2f;
            eg_line(bx - r, by, bx + r, by, q, T->bonus);
            eg_line(bx, by - r, bx, by + r, q, T->bonus);
            eg_circle(bx, by, q * 1.3f, T->bonus);
        }
    }
}

static void draw_hud(void) {
    char b[48];
    snprintf(b, sizeof b, "%d", score);
    eg_text(eg.f_med, b, fx0, 12, T->text, 0);
    eg_text(eg.f_small, "Score", fx0 + eg_text_w(eg.f_med, b) + 10, 18, T->dim, 0);
    snprintf(b, sizeof b, "Best %d", sv.best[sv.mode]);
    eg_text(eg.f_small, b, fx0 + COLS * CELL, 18, T->dim, 2);
    snprintf(b, sizeof b, "%s  \xC2\xB7  Speed %d", MODE_NAMES[sv.mode], sv.level);
    eg_text(eg.f_small, b, eg.w / 2, 18, T->dim, 1);
    if (bonus_x >= 0) {                     /* how long the bonus stays */
        int bw = (int)(120 * bonus_left / 6.0f);
        eg_rect(eg.w / 2 - 60, 42, bw, 3, T->bonus);
    }
}

enum { MI_PLAY, MI_MODE, MI_LEVEL, MI_THEME, MI_RESET, MI_N };

static void draw_logo(int cx, int y) {
    /* a little snake winding under the title */
    static const int path[][2] = {{0, 0}, {1, 0}, {2, 0}, {3, 0}, {3, 1}, {4, 1}, {5, 1}, {6, 1}, {6, 0}, {7, 0}, {8, 0}, {9, 0}};
    int n = 12, s = 16, x0 = cx - n * s / 2 + 20;
    int shown = (int)(t_now * 8) % (n + 8);
    for (int i = 0; i < n && i < shown; i++) {
        Col c = i == n - 1 || i == shown - 1 ? T->head : T->body;
        eg_round(x0 + path[i][0] * s, y + 70 + path[i][1] * s, s - 2, s - 2, 4, c);
    }
    eg_circle(x0 + 11 * s + 7, y + 70 + 7, 6, T->food);
    eg_text(eg.f_huge, "Snake", cx, y - 6, T->text, 1);
}

static void draw_menu(void) {
    draw_logo(eg.w / 2, 20);
    const char *names[MI_N] = {"Play", "Walls", "Starting speed", "Theme", "Reset best scores"};
    int y0 = 140, rh = 46;
    for (int i = 0; i < MI_N; i++) {
        int y = y0 + i * rh, sel = i == menu_sel;
        eg_round(eg.w / 2 - 230, y, 460, rh - 6, 12, sel ? T->accent : T->panel);
        Col tc = sel ? T->bg : T->text;
        eg_text(eg.f_med, names[i], eg.w / 2 - 210, y + 7, tc, 0);
        char v[48] = "";
        if (i == MI_MODE) snprintf(v, sizeof v, "< %s >", sv.mode == MODE_WALLS ? "On" : "Off");
        if (i == MI_LEVEL) snprintf(v, sizeof v, "< %d >", sv.level);
        if (i == MI_THEME) snprintf(v, sizeof v, "< %s >", T->name);
        if (i == MI_PLAY) snprintf(v, sizeof v, "Best %d", sv.best[sv.mode]);
        if (v[0]) eg_text(eg.f_med, v, eg.w / 2 + 210, y + 7, sel ? T->bg : T->dim, 2);
    }
    eg_text(eg.f_small, sv.mode == MODE_WALLS ? "Hitting a wall or yourself ends the game." : "No walls: leave one side, come back on the other.",
            eg.w / 2, y0 + MI_N * rh + 8, T->dim, 1);
    int it = menu_sel;
    eg_footer(it == MI_MODE || it == MI_LEVEL || it == MI_THEME ? "LEFT/RIGHT  change     A  play     SELECT+START  quit"
                                                                 : "A  select     SELECT+START  quit");
}

static void draw_pause(void) {
    eg_rect(0, 0, eg.w, eg.h, RGBA(0, 0, 0, 150));
    const char *items[3] = {"Resume", "New game", "Main menu"};
    int w = 300, h = 3 * 50 + 60, x = (eg.w - w) / 2, y = (eg.h - h) / 2;
    eg_round(x, y, w, h, 18, T->panel);
    eg_text(eg.f_med, "Paused", eg.w / 2, y + 14, T->accent, 1);
    for (int i = 0; i < 3; i++) {
        int yy = y + 54 + i * 50;
        if (i == pause_sel) eg_round(x + 16, yy, w - 32, 42, 10, T->accent);
        eg_text(eg.f_med, items[i], eg.w / 2, yy + 7, i == pause_sel ? T->bg : T->text, 1);
    }
    eg_footer("A  select     START  resume");
}

static void draw_over(void) {
    if (t_now - over_at < 0.8f) return;    /* let the snake blink first */
    eg_rect(0, 0, eg.w, eg.h, RGBA(0, 0, 0, 140));
    int w = 360, h = 210, x = (eg.w - w) / 2, y = (eg.h - h) / 2 - 10;
    eg_round(x, y, w, h, 18, T->panel);
    eg_text(eg.f_big, won ? "Board full!" : "Game over", eg.w / 2, y + 16, won ? T->bonus : T->accent, 1);
    char b[48];
    snprintf(b, sizeof b, "%d", score);
    eg_text(eg.f_huge, b, eg.w / 2, y + 66, T->text, 1);
    if (new_best && score > 0) eg_text(eg.f_med, "New best score!", eg.w / 2, y + 150, T->bonus, 1);
    else { snprintf(b, sizeof b, "Best %d  \xC2\xB7  length %d", sv.best[sv.mode], len); eg_text(eg.f_small, b, eg.w / 2, y + 156, T->dim, 1); }
}

static void menu_change(int d) {
    if (menu_sel == MI_MODE) sv.mode = (sv.mode + NMODES + d) % NMODES;
    else if (menu_sel == MI_LEVEL) { sv.level += d; if (sv.level < 1) sv.level = 1; if (sv.level > 9) sv.level = 9; }
    else if (menu_sel == MI_THEME) sv.theme = (sv.theme + NTHEMES + d) % NTHEMES;
    else return;
    eg_tone(440, 0.05f, EW_SQUARE, 0.15f, 0);
    eg_save(&sv, sizeof sv);
}

int main(void) {
    if (!eg_init("snake", "Snake")) return 1;
    Save ld;
    if (eg_load(&ld, sizeof ld) && ld.version == 1) sv = ld;
    if (sv.level < 1 || sv.level > 9) sv.level = 3;
    if (sv.mode < 0 || sv.mode >= NMODES) sv.mode = MODE_WALLS;
    const char *seed = getenv("SNAKE_SEED");       /* testing: the same treats every run */
    if (seed) { eg_rng = (Uint32)strtoul(seed, NULL, 10) | 1u; }
    while (eg_frame()) {
        t_now += eg.dt;
        if (screen == SCR_MENU) {
            if (eg_pressed(EB_UP)) { menu_sel = (menu_sel + MI_N - 1) % MI_N; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (eg_pressed(EB_DOWN)) { menu_sel = (menu_sel + 1) % MI_N; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (eg_pressed(EB_LEFT)) menu_change(-1);
            if (eg_pressed(EB_RIGHT)) menu_change(1);
            if (eg_ok() || eg_pressed(EB_START)) {
                if (menu_sel == MI_RESET) {
                    memset(sv.best, 0, sizeof sv.best);
                    eg_save(&sv, sizeof sv);
                    eg_tone(300, 0.15f, EW_TRI, 0.3f, -300);
                } else if (menu_sel == MI_THEME && !eg_pressed(EB_START)) menu_change(1);
                else new_game();
            }
        } else if (screen == SCR_PLAY) {
            /* d-pad (or stick): every new press counts */
            if (eg.down[EB_UP] && !eg.was[EB_UP]) turn_to(DIR_UP);
            if (eg.down[EB_DOWN] && !eg.was[EB_DOWN]) turn_to(DIR_DOWN);
            if (eg.down[EB_LEFT] && !eg.was[EB_LEFT]) turn_to(DIR_LEFT);
            if (eg.down[EB_RIGHT] && !eg.was[EB_RIGHT]) turn_to(DIR_RIGHT);
            if (eg_pressed(EB_START) || eg_back()) { screen = SCR_PAUSE; pause_sel = 0; eg_tone(500, 0.05f, EW_TRI, 0.15f, 0); }
            else {
                if (bonus_x >= 0 && (bonus_left -= eg.dt) <= 0) bonus_x = -1;
                if (eat_flash > 0) eat_flash -= eg.dt;
                tick_left -= eg.dt;
                while (tick_left <= 0 && screen == SCR_PLAY) { step(); tick_left += tick_len; }
            }
        } else if (screen == SCR_PAUSE) {
            if (eg_pressed(EB_UP)) pause_sel = (pause_sel + 2) % 3;
            if (eg_pressed(EB_DOWN)) pause_sel = (pause_sel + 1) % 3;
            if (eg_back() || eg_pressed(EB_START)) screen = SCR_PLAY;
            else if (eg_ok()) {
                if (pause_sel == 0) screen = SCR_PLAY;
                else if (pause_sel == 1) new_game();
                else screen = SCR_MENU;
            }
            tick_left = tick_len;          /* a moment to get ready after resuming */
        } else if (screen == SCR_OVER) {
            if (t_now - over_at > 0.8f) {
                if (eg_ok() || eg_pressed(EB_START)) new_game();
                else if (eg_back()) screen = SCR_MENU;
            }
        }

        eg_clear(T->bg);
        if (screen == SCR_MENU) draw_menu();
        else {
            draw_field();
            draw_food();
            draw_snake(screen == SCR_OVER);
            if (eat_flash > 0) { Col f = T->head; f.a = (Uint8)(eat_flash * 300); eg_frame_round(fx0 - 6, fy0 - 6, COLS * CELL + 12, ROWS * CELL + 12, 8, 3, f); }
            draw_hud();
            if (screen == SCR_PAUSE) draw_pause();
            else if (screen == SCR_OVER) {
                draw_over();
                eg_footer(t_now - over_at > 0.8f ? "A  play again     B  menu" : "");
            } else eg_footer("D-PAD  steer     START  pause");
        }
        eg_present();
    }
    eg_save(&sv, sizeof sv);
    eg_quit();
    return 0;
}
