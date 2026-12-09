/* Tic Tac Toe for Ember OS: against the computer (Easy, Medium, Hard - Hard
 * never loses) or two players on one device. Five colour themes, scores kept.
 * Based on Wilson Samiano's tic-tac-toe (MIT). */
#define EG_IMPL
#include "eg.h"

typedef struct { const char *name; Col bg, panel, grid, x, o, accent, text, dim; } Theme;
static const Theme THEMES[] = {
    {"Ember", RGB(18, 16, 20), RGB(30, 27, 34), RGB(64, 58, 70), RGB(255, 122, 48), RGB(255, 186, 73), RGB(255, 122, 48), RGB(240, 234, 228), RGB(165, 156, 150)},
    {"Midnight", RGB(12, 16, 32), RGB(22, 28, 52), RGB(52, 64, 104), RGB(110, 168, 255), RGB(255, 110, 160), RGB(110, 168, 255), RGB(230, 236, 255), RGB(140, 150, 190)},
    {"Light", RGB(244, 240, 233), RGB(255, 255, 255), RGB(200, 192, 182), RGB(214, 76, 40), RGB(36, 110, 200), RGB(214, 76, 40), RGB(40, 34, 30), RGB(120, 110, 100)},
    {"Neon", RGB(8, 6, 16), RGB(20, 14, 34), RGB(60, 40, 100), RGB(0, 255, 200), RGB(255, 60, 220), RGB(0, 255, 200), RGB(240, 240, 255), RGB(150, 140, 190)},
    {"Sunset", RGB(36, 16, 34), RGB(56, 26, 50), RGB(110, 56, 90), RGB(255, 140, 80), RGB(255, 210, 110), RGB(255, 110, 90), RGB(255, 236, 220), RGB(200, 160, 170)},
    {"Camo", RGB(30, 34, 24), RGB(44, 50, 34), RGB(84, 92, 62), RGB(210, 196, 120), RGB(150, 190, 110), RGB(210, 196, 120), RGB(236, 232, 210), RGB(160, 160, 130)},
};
#define NTHEMES 6

enum { MODE_AI, MODE_2P };
enum { DIFF_EASY, DIFF_MEDIUM, DIFF_HARD };
enum { START_YOU, START_AI, START_TURNS };
typedef struct {
    int version, theme, mode, diff, start;
    int score[2][3][3];         /* [mode][difficulty or 0][x wins, draws, o wins] */
} Save;
static Save sv = {1, 0, MODE_AI, DIFF_MEDIUM, START_YOU, {{{0}}}};

enum { SCR_MENU, SCR_GAME, SCR_PAUSE };
static int screen = SCR_MENU, menu_sel;
static int board[9];            /* 0 empty, 1 X, 2 O */
static float placed_at[9];      /* time each piece was placed (for the draw-in) */
static int turn, cur = 4, winner, win_line = -1, over, ai_starts_next, game_no;
static float t_now, over_at, ai_move_at = -1, cur_x, cur_y;
static int pause_sel;

static const int LINES[8][3] = {{0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {0, 3, 6}, {1, 4, 7}, {2, 5, 8}, {0, 4, 8}, {2, 4, 6}};
#define T (&THEMES[sv.theme % NTHEMES])

static int line_winner(const int *b, int *which) {
    for (int i = 0; i < 8; i++) {
        int a = b[LINES[i][0]];
        if (a && a == b[LINES[i][1]] && a == b[LINES[i][2]]) { if (which) *which = i; return a; }
    }
    for (int i = 0; i < 9; i++) if (!b[i]) return 0;
    return 3;                                   /* full: a draw */
}

/* minimax with depth, so it wins quickly and loses slowly */
static int minimax(int *b, int me, int who, int depth) {
    int w = line_winner(b, NULL);
    if (w == me) return 10 - depth;
    if (w == 3) return 0;
    if (w) return depth - 10;
    int best = who == me ? -100 : 100;
    for (int i = 0; i < 9; i++) {
        if (b[i]) continue;
        b[i] = who;
        int s = minimax(b, me, 3 - who, depth + 1);
        b[i] = 0;
        if (who == me ? s > best : s < best) best = s;
    }
    return best;
}

static int best_move(int me) {
    int b[9], best = -1, bs = -1000, ties[9], nt = 0;
    memcpy(b, board, sizeof b);
    for (int i = 0; i < 9; i++) {
        if (b[i]) continue;
        b[i] = me;
        int s = minimax(b, me, 3 - me, 0);
        b[i] = 0;
        if (s > bs) { bs = s; nt = 0; }
        if (s == bs) ties[nt++] = i;
    }
    if (nt) best = ties[eg_randi(nt)];
    return best;
}

static int finishing_move(int who) {     /* a move that completes a line for who */
    for (int i = 0; i < 9; i++) {
        if (board[i]) continue;
        board[i] = who;
        int w = line_winner(board, NULL);
        board[i] = 0;
        if (w == who) return i;
    }
    return -1;
}

static int ai_move(int me) {
    int free_[9], nf = 0;
    for (int i = 0; i < 9; i++) if (!board[i]) free_[nf++] = i;
    if (!nf) return -1;
    float r = eg_rand();
    if (sv.diff == DIFF_HARD) return best_move(me);
    if (sv.diff == DIFF_MEDIUM) {
        int m = finishing_move(me);
        if (m < 0) m = finishing_move(3 - me);
        if (m >= 0 && r < 0.9f) return m;
        if (r < 0.45f) return best_move(me);
        return free_[eg_randi(nf)];
    }
    /* easy: takes an obvious win now and then */
    int m = finishing_move(me);
    if (m >= 0 && r < 0.5f) return m;
    return free_[eg_randi(nf)];
}


/* who the computer is this game: X when it started (set before new_game) */
static int ai_piece = 2;

static void new_game(void) {
    memset(board, 0, sizeof board);
    winner = 0; win_line = -1; over = 0; cur = 4;
    game_no++;
    turn = 1;                                   /* X always moves first */
    if (sv.mode == MODE_AI && sv.start == START_TURNS) ai_starts_next = !ai_starts_next;
    ai_move_at = sv.mode == MODE_AI && ai_piece == 1 ? t_now + 0.6f : -1;
    screen = SCR_GAME;
    fprintf(stderr, "tictactoe: new game, %s, computer plays %d, difficulty %d\n", sv.mode == MODE_AI ? "vs computer" : "2 players", ai_piece, sv.diff);
}


static void score_add(int w) {
    int (*s)[3] = sv.score[sv.mode];
    int d = sv.mode == MODE_AI ? sv.diff : 0;
    if (w == 3) s[d][1]++;
    else if (sv.mode == MODE_AI) s[d][w == ai_piece ? 2 : 0]++;      /* you, draws, computer */
    else s[d][w == 1 ? 0 : 2]++;                                      /* X, draws, O */
    eg_save(&sv, sizeof sv);
}

static void place(int i) {
    if (board[i] || over) return;
    board[i] = turn;
    placed_at[i] = t_now;
    fprintf(stderr, "tictactoe: %d placed at %d (mode %d, computer %d, t %.2f)\n", turn, i, sv.mode, ai_piece, t_now);
    eg_tone(turn == 1 ? 520 : 660, 0.09f, EW_TRI, 0.35f, -400);
    eg_rumble(0.25f, 0.35f, 35);
    int which = -1, w = line_winner(board, &which);
    if (w) {
        over = 1; winner = w; win_line = w == 3 ? -1 : which; over_at = t_now;
        score_add(w);
        if (w == 3) { eg_rumble(0.35f, 0.35f, 120); eg_tone_at(0.1f, 330, 0.25f, EW_TRI, 0.3f, 0); eg_tone_at(0.3f, 294, 0.35f, EW_TRI, 0.3f, 0); }
        else if (sv.mode == MODE_AI && w == ai_piece) { eg_rumble(0.80f, 0.45f, 220); eg_tone_at(0.1f, 392, 0.2f, EW_SQUARE, 0.2f, 0); eg_tone_at(0.3f, 330, 0.2f, EW_SQUARE, 0.2f, 0); eg_tone_at(0.5f, 262, 0.45f, EW_SQUARE, 0.2f, -60); }
        else { eg_rumble(0.65f, 0.55f, 200); float n[4] = {523, 659, 784, 1047}; for (int k = 0; k < 4; k++) eg_tone_at(0.08f + k * 0.11f, n[k], 0.3f, EW_TRI, 0.32f, 0); }
        return;
    }
    turn = 3 - turn;
    if (sv.mode == MODE_AI && turn == ai_piece) ai_move_at = t_now + 0.45f + eg_rand() * 0.35f;
}

/* ---------- drawing ---------- */
static void draw_x(float cx, float cy, float r, float prog, Col c, float th) {
    float p1 = prog < 0.5f ? prog * 2 : 1, p2 = prog < 0.5f ? 0 : (prog - 0.5f) * 2;
    Col glow = c; glow.a = 60;
    eg_line(cx - r, cy - r, cx - r + 2 * r * p1, cy - r + 2 * r * p1, th * 2.2f, glow);
    eg_line(cx - r, cy - r, cx - r + 2 * r * p1, cy - r + 2 * r * p1, th, c);
    if (p2 > 0) {
        eg_line(cx + r, cy - r, cx + r - 2 * r * p2, cy - r + 2 * r * p2, th * 2.2f, glow);
        eg_line(cx + r, cy - r, cx + r - 2 * r * p2, cy - r + 2 * r * p2, th, c);
    }
}
static void draw_o(float cx, float cy, float r, float prog, Col c, float th) {
    Col glow = c; glow.a = 60;
    if (prog >= 1) { eg_ring(cx, cy, r, th * 2.2f, glow); eg_ring(cx, cy, r, th, c); return; }
    int segs = (int)(48 * prog);
    for (int i = 0; i < segs; i++) {
        float a1 = -1.5708f + i * 6.2831853f / 48, a2 = a1 + 6.2831853f / 48;
        eg_line(cx + cosf(a1) * r, cy + sinf(a1) * r, cx + cosf(a2) * r, cy + sinf(a2) * r, th, c);
    }
}

static void draw_board(void) {
    int size = 330, x0 = (eg.w - size) / 2, y0 = 76, cs = size / 3;
    eg_round(x0 - 14, y0 - 14, size + 28, size + 28, 22, T->panel);
    for (int k = 1; k < 3; k++) {
        eg_line(x0 + k * cs, y0 + 8, x0 + k * cs, y0 + size - 8, 5, T->grid);
        eg_line(x0 + 8, y0 + k * cs, x0 + size - 8, y0 + k * cs, 5, T->grid);
    }
    /* cursor: glides to the selected cell */
    float tx = x0 + (cur % 3) * cs, ty = y0 + (cur / 3) * cs;
    float k = 1 - expf(-eg.dt * 20);
    cur_x += (tx - cur_x) * k; cur_y += (ty - cur_y) * k;
    int my_turn = !over && !(sv.mode == MODE_AI && turn == ai_piece);
    if (my_turn) {
        Col cc = turn == 1 ? T->x : T->o;
        cc.a = (Uint8)(150 + 80 * sinf(t_now * 5));
        eg_frame_round((int)cur_x + 6, (int)cur_y + 6, cs - 12, cs - 12, 14, 4, cc);
        if (!board[cur]) {                       /* a faint preview of the piece */
            Col ghost = turn == 1 ? T->x : T->o;
            ghost.a = 50;
            if (turn == 1) draw_x(tx + cs / 2.0f, ty + cs / 2.0f, cs * 0.26f, 1, ghost, 10);
            else draw_o(tx + cs / 2.0f, ty + cs / 2.0f, cs * 0.28f, 1, ghost, 10);
        }
    }
    for (int i = 0; i < 9; i++) {
        if (!board[i]) continue;
        float cx = x0 + (i % 3) * cs + cs / 2.0f, cy = y0 + (i / 3) * cs + cs / 2.0f;
        float prog = (t_now - placed_at[i]) / 0.22f;
        if (prog > 1) prog = 1;
        int in_line = win_line >= 0 && (LINES[win_line][0] == i || LINES[win_line][1] == i || LINES[win_line][2] == i);
        float th = in_line ? 13 + 2 * sinf(t_now * 8) : 11;
        if (board[i] == 1) draw_x(cx, cy, cs * 0.26f, prog, T->x, th);
        else draw_o(cx, cy, cs * 0.28f, prog, T->o, th);
    }
    if (win_line >= 0) {                         /* the winning line sweeps across */
        int a = LINES[win_line][0], b = LINES[win_line][2];
        float ax = x0 + (a % 3) * cs + cs / 2.0f, ay = y0 + (a / 3) * cs + cs / 2.0f;
        float bx = x0 + (b % 3) * cs + cs / 2.0f, by = y0 + (b / 3) * cs + cs / 2.0f;
        float p = (t_now - over_at) / 0.35f;
        if (p > 1) p = 1;
        float dx = (bx - ax) * 0.18f, dy = (by - ay) * 0.18f;
        ax -= dx; ay -= dy; bx += dx; by += dy;
        Col c = T->text; c.a = 220;
        eg_line(ax, ay, ax + (bx - ax) * p, ay + (by - ay) * p, 8, c);
    }
}

static void draw_scores(void) {
    int d = sv.mode == MODE_AI ? sv.diff : 0;
    int *s = sv.score[sv.mode][d];
    const char *l0 = sv.mode == MODE_AI ? "You" : "X", *l2 = sv.mode == MODE_AI ? "Computer" : "O";
    Col c0 = sv.mode == MODE_AI ? (ai_piece == 1 ? T->o : T->x) : T->x, c2 = sv.mode == MODE_AI ? (ai_piece == 1 ? T->x : T->o) : T->o;
    char b[32];
    int cx = eg.w / 2;
    snprintf(b, sizeof b, "%d", s[0]); eg_text(eg.f_med, b, cx - 150, 14, c0, 1); eg_text(eg.f_small, l0, cx - 150, 44, T->dim, 1);
    snprintf(b, sizeof b, "%d", s[1]); eg_text(eg.f_med, b, cx, 14, T->text, 1); eg_text(eg.f_small, "Draws", cx, 44, T->dim, 1);
    snprintf(b, sizeof b, "%d", s[2]); eg_text(eg.f_med, b, cx + 150, 14, c2, 1); eg_text(eg.f_small, l2, cx + 150, 44, T->dim, 1);
}

static void draw_status(void) {
    char b[80];
    int y = 420;
    if (over) {
        if (winner == 3) snprintf(b, sizeof b, "It's a draw");
        else if (sv.mode == MODE_AI) snprintf(b, sizeof b, "%s", winner == ai_piece ? "The computer wins" : "You win!");
        else snprintf(b, sizeof b, "%s wins!", winner == 1 ? "X" : "O");
        eg_text(eg.f_med, b, eg.w / 2, y - 6, winner == 3 ? T->text : winner == 1 ? T->x : T->o, 1);
    } else if (sv.mode == MODE_AI) {
        eg_text(eg.f_small, turn == ai_piece ? "The computer is thinking..." : "Your move", eg.w / 2, y, T->dim, 1);
    } else {
        snprintf(b, sizeof b, "%s to move", turn == 1 ? "X" : "O");
        eg_text(eg.f_small, b, eg.w / 2, y, turn == 1 ? T->x : T->o, 1);
    }
}

static const char *DIFF_NAMES[3] = {"Easy", "Medium", "Hard"};
static const char *START_NAMES[3] = {"You", "Computer", "Take turns"};
enum { MI_AI, MI_2P, MI_DIFF, MI_START, MI_THEME, MI_RESET, MI_N };

static void draw_logo(int cx, int y) {
    float t = t_now;
    draw_x(cx - 70, y + 34, 26, 1, T->x, 10 + sinf(t * 3) * 1.5f);
    draw_o(cx + 70, y + 34, 29, 1, T->o, 10 + cosf(t * 3) * 1.5f);
    eg_text(eg.f_big, "Tic Tac Toe", cx, y + 76, T->text, 1);
}

static void draw_menu(void) {
    draw_logo(eg.w / 2, 26);
    const char *names[MI_N] = {"1 Player - vs Computer", "2 Players - pass the device", "Difficulty", "Who starts", "Theme", "Reset scores"};
    int y0 = 166, rh = 44;
    for (int i = 0; i < MI_N; i++) {
        int y = y0 + i * rh, sel = i == menu_sel;
        if (sel) eg_round(eg.w / 2 - 230, y, 460, rh - 6, 12, T->accent);
        else eg_round(eg.w / 2 - 230, y, 460, rh - 6, 12, T->panel);
        Col tc = sel ? T->bg : T->text;
        eg_text(eg.f_med, names[i], eg.w / 2 - 210, y + 6, tc, 0);
        char v[40] = "";
        if (i == MI_DIFF) snprintf(v, sizeof v, "< %s >", DIFF_NAMES[sv.diff]);
        if (i == MI_START) snprintf(v, sizeof v, "< %s >", START_NAMES[sv.start]);
        if (i == MI_THEME) snprintf(v, sizeof v, "< %s >", T->name);
        if (v[0]) eg_text(eg.f_med, v, eg.w / 2 + 210, y + 6, sel ? T->bg : T->dim, 2);
    }
    int it = menu_sel;
    eg_footer(it == MI_DIFF || it == MI_START || it == MI_THEME ? "LEFT/RIGHT  change     A  play vs computer" : "A  select     SELECT+START  quit");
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
    eg_footer("A  select     B  resume");
}

static void menu_change(int d) {
    if (menu_sel == MI_DIFF) sv.diff = (sv.diff + 3 + d) % 3;
    if (menu_sel == MI_START) sv.start = (sv.start + 3 + d) % 3;
    if (menu_sel == MI_THEME) sv.theme = (sv.theme + NTHEMES + d) % NTHEMES;
    eg_tone(440, 0.05f, EW_SQUARE, 0.15f, 0);
    eg_save(&sv, sizeof sv);
}

int main(void) {
    if (!eg_init("tictactoe", "Tic Tac Toe")) return 1;
    Save ld;
    if (eg_load(&ld, sizeof ld) && ld.version == 1) sv = ld;
    while (eg_frame()) {
        t_now += eg.dt;
        if (screen == SCR_MENU) {
            if (eg_pressed(EB_UP)) { menu_sel = (menu_sel + MI_N - 1) % MI_N; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (eg_pressed(EB_DOWN)) { menu_sel = (menu_sel + 1) % MI_N; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (eg_pressed(EB_LEFT)) menu_change(-1);
            if (eg_pressed(EB_RIGHT)) menu_change(1);
            if (eg_ok()) {
                if (menu_sel == MI_2P) { sv.mode = MODE_2P; ai_piece = 0; new_game(); }
                else if (menu_sel == MI_RESET) {
                    memset(sv.score, 0, sizeof sv.score);
                    eg_save(&sv, sizeof sv);
                    eg_tone(300, 0.15f, EW_TRI, 0.3f, -300);
                } else if (menu_sel == MI_AI || menu_sel == MI_DIFF || menu_sel == MI_START) {
                    sv.mode = MODE_AI;
                    int ai_first = sv.start == START_AI || (sv.start == START_TURNS && ai_starts_next);
                    ai_piece = ai_first ? 1 : 2;          /* whoever starts plays X */
                    new_game();
                } else menu_change(1);
                eg_save(&sv, sizeof sv);
            }
        } else if (screen == SCR_GAME) {
            int human = !over && !(sv.mode == MODE_AI && turn == ai_piece);
            if (human) {
                if (eg_pressed(EB_LEFT) && cur % 3 > 0) cur--;
                if (eg_pressed(EB_RIGHT) && cur % 3 < 2) cur++;
                if (eg_pressed(EB_UP) && cur > 2) cur -= 3;
                if (eg_pressed(EB_DOWN) && cur < 6) cur += 3;
                if (eg_ok()) {
                    if (board[cur]) eg_tone(140, 0.08f, EW_SQUARE, 0.2f, 0);
                    else place(cur);
                }
            }
            if (sv.mode == MODE_AI && !over && turn == ai_piece && ai_move_at >= 0 && t_now >= ai_move_at) {
                ai_move_at = -1;
                int m = ai_move(ai_piece);
                fprintf(stderr, "tictactoe: computer takes %d\n", m);
                if (m >= 0) { cur = m; place(m); }
            }
            if (over && t_now - over_at > 0.6f && eg_ok()) {
                if (sv.mode == MODE_AI) {
                    int ai_first = sv.start == START_AI || (sv.start == START_TURNS && ai_starts_next);
                    ai_piece = ai_first ? 1 : 2;
                }
                new_game();
            }
            if (eg_back() || eg_pressed(EB_START)) { screen = SCR_PAUSE; pause_sel = 0; }
            /* the computer moves first when it plays X */
            if (sv.mode == MODE_AI && !over && turn == ai_piece && ai_move_at < 0) ai_move_at = t_now + 0.5f;
        } else if (screen == SCR_PAUSE) {
            if (eg_pressed(EB_UP)) pause_sel = (pause_sel + 2) % 3;
            if (eg_pressed(EB_DOWN)) pause_sel = (pause_sel + 1) % 3;
            if (eg_back() || eg_pressed(EB_START)) screen = SCR_GAME;
            else if (eg_ok()) {
                if (pause_sel == 0) screen = SCR_GAME;
                else if (pause_sel == 1) new_game();
                else screen = SCR_MENU;
            }
        }

        eg_clear(T->bg);
        if (screen == SCR_MENU) draw_menu();
        else {
            draw_scores();
            draw_board();
            draw_status();
            if (screen == SCR_PAUSE) draw_pause();
            else eg_footer(over ? "A  play again     B  pause" : "A  place     B  pause");
        }
        eg_present();
    }
    eg_save(&sv, sizeof sv);
    eg_quit();
    return 0;
}
