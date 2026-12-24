/* Fishing and the workbench as they are played: the line and the tug of war
 * with what is on it, what lies about to be picked up, the bench where three
 * good strokes make better work, and the log of what you have caught. */
#ifndef VW_WORK_H
#define VW_WORK_H

/* ---------- the line ---------- */
enum { FS_NONE, FS_WAIT, FS_BITE, FS_FIGHT, FS_SHOW };
static struct { int st, k, w, run, news; float t, line, near_, left, bend, click; } fs;     /* line: how tight, 1 snaps; near_: 1 is on the shore; left: how long it goes on like this */
static void line_off(void) { fs.st = 0; }
static int has_rod(void) { return me.bag[I_ROD2] ? 2 : me.bag[I_ROD1] ? 1 : 0; }
static int water_here(void) { if (mine()->fly) return 0; int d; float x, y; return cast_spot(&ZN[my_zone], my_x, my_y, my_dir, &d, &x, &y); }
static int pick_here(void) {
    if (mine()->fly) return -1;
    int b = -1;
    float bd = 26;
    for (int i = 0; i < npicks; i++) if (PICKS[i].zone == my_zone && picks_up[i / 8] >> (i % 8) & 1) { float d = hypotf(PICKS[i].x - my_x, PICKS[i].y - my_y); if (d < bd) { bd = d; b = i; } }
    return b;
}
static void cast_out(void) {
    int d;
    float x, y;
    if (!cast_spot(&ZN[my_zone], my_x, my_y, my_dir, &d, &x, &y)) return;
    my_dir = d; my_moving = 0;
    ask(C_FISH, 0, d);
    sfx(SX_MISS, 0.8f, 0, 0); sfx(SX_PLOP, 0.7f, 0, 0.35f);
}
/* the host's word: a line is out, something bit, or it is over */
static void on_fish(int st, int k, int w) {
    if (st == 1) { memset(&fs, 0, sizeof fs); fs.st = FS_WAIT; fs.k = k; }
    else if (st == 2) { fs.st = FS_BITE; fs.t = 0; fs.k = k; fs.w = w; sfx(SX_SPLASH, 0.8f, 0, 0); sfx(SX_READY, 0.9f, 0, 0.05f); eg_rumble(0.6f, 0.5f, 160); }
    else if (fs.st && fs.st != FS_SHOW) { if (fs.st >= FS_BITE) add_log(LC_SYS, "It got away."); fs.st = FS_NONE; }
}
static void on_catch(int item, int news) { fs.st = FS_SHOW; fs.t = 0; fs.k = item; fs.news = news; sfx(SX_SPLASH, 1, 0, 0); stinger(news == 2 || ITEMS[item].price >= 60 ? ST_TRIUMPH : ST_WIN); }
static void lose_fish(const char *why, int sound) { add_log(LC_BAD, why); sfx(sound, 0.9f, 0, 0); ask(C_FISH, 2, 0); fs.st = FS_NONE; }
/* 1 while the line has the buttons */
static int fish_input(float dt) {
    if (!fs.st) return 0;
    fs.t += dt;
    if (fs.st == FS_SHOW) { if (fs.t > 4 || (fs.t > 0.6f && (eg_ok() || eg_back() || tap_x >= 0))) { fs.st = FS_NONE; tap_x = -1; } return fs.st != FS_NONE; }
    my_moving = 0;
    if (follow) {                                       /* the camera comes round to look over the shoulder, at the float */
        static const float D[4][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
        float vx, vy;
        cam_turn(D[my_dir & 3][0], D[my_dir & 3][1], &vx, &vy);
        float a = wrap_pi(atan2f(vx, -vy) - 0.6f);
        turn_in = clampf(a * 1.5f, -1, 1);
    }
    if (mine_dead() || !has_rod()) { fs.st = FS_NONE; return 0; }
    int hit = eg_ok() || tap_x >= 0, hold = eg_held(EB_A) || (touch_on && fing[0].on);
    tap_x = -1;
    if (eg_back()) { ask(C_FISH, 2, 0); fs.st = FS_NONE; snd_back(); return 1; }
    if (fs.st == FS_WAIT) {
        if (hit || (fs.t > 0.5f && hypotf(eg.ax, eg.ay) > 0.6f)) { ask(C_FISH, 2, 0); fs.st = FS_NONE; snd_back(); }     /* taken in, or walked off */
        return 1;
    }
    if (fs.st == FS_BITE) {
        if (hit) { fs.st = FS_FIGHT; fs.t = 0; fs.line = 0.25f; fs.near_ = 0.32f; fs.run = 0; fs.left = 0.9f; sfx(SX_SWING, 0.8f, 0, 0); }
        else if (fs.t > 1.8f) lose_fish("Too late. It has let go.", SX_PLOP);
        return 1;
    }
    /* the fight: it pulls and it tires, in turns. Reel while it is tired, give line while it pulls */
    float pull = fs.k < NFISH ? FISH[fs.k].pull : 0.3f, good = 1 + 0.025f * trade_lvl(me.trade[TR_FISH]) + (has_rod() == 2 ? 0.3f : 0);
    if ((fs.left -= dt) <= 0) { fs.run = !fs.run && fs.k < NFISH; fs.left = fs.run ? 0.6f + 0.5f * pull * (0.5f + eg_rand()) : 1.0f + 1.2f * eg_rand(); if (fs.run) { sfx(SX_SPLASH, 0.6f, 0, 0); eg_rumble(0.4f, 0.2f, 120); } }
    if (hold) {
        fs.line += (fs.run ? 1.15f * pull : 0.20f) / good * dt; fs.near_ += (fs.run ? 0.01f : 0.21f / (0.55f + 0.5f * pull) * good) * dt;
        if ((fs.click -= dt) <= 0) { fs.click = fs.run ? 0.16f : 0.07f; sfx(SX_REEL, 0.7f, 0, 0); }
    } else { fs.line -= 0.85f * dt; fs.near_ -= (fs.run ? 0.10f * pull : 0.025f) * dt; }
    fs.line = clampf(fs.line, 0, 1.01f);
    fs.bend += (fs.line - fs.bend) * fminf(1, dt * 8);
    if (fs.line >= 1) { eg_rumble(0.8f, 0.8f, 150); lose_fish("The line snaps. Let go of the button while it pulls.", SX_SNAP); }
    else if (fs.near_ <= 0) lose_fish("It got away. Reel while it rests.", SX_PLOP);
    else if (fs.near_ >= 1) { ask(C_FISH, 1, 0); fs.st = FS_NONE; }
    return 1;
}
/* rod's end to float, for anyone who is fishing; called with the lens on whoever holds it */
static void draw_line(int i, float t, float phase, int seen) {
    const View *v = &V[i];
    int d, own = i == my_ent;
    float bx, by, dx, dy;
    Look k = {(u8)v->skin, (u8)v->hair, (u8)v->style, (u8)v->kind};
    if (!cast_spot(&ZN[my_zone], v->x, v->y, own ? my_dir : v->dir, &d, &bx, &by)) return;
    const Move *m = &COMMON[AN_FISH];
    rod_tip(&k, m->len * move_frame(m, phase) / m->frames, (float)seen, &dx, &dy);
    float x0 = lx(v->x + dx), y0 = ly(v->y - dy), tug = own && fs.st == FS_FIGHT;
    if (tug) { bx += (v->x - bx) * 0.55f * clampf(fs.near_, 0, 1); by += (v->y - by) * 0.55f * clampf(fs.near_, 0, 1); bx += (fs.run ? 7 : 2) * sinf(t * (fs.run ? 9 : 3)); }
    lens_at(bx, by);
    if (ln.k <= 0) return;
    float dip = own && fs.st == FS_BITE ? 2.5f + sinf(t * 22) : tug ? 2 : 0.8f * sinf(t * 2 + i), x1 = lx(bx), y1 = ly(by - 2 + dip), sag = (tug ? 1 - fs.bend : 1) * 10 * fmaxf(1, ln.k);
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND);
    SDL_Color c = tug && fs.line > 0.75f ? (SDL_Color){255, 130, 100, 255} : (SDL_Color){240, 238, 230, 220};
    SDL_SetRenderDrawColor(eg.ren, c.r, c.g, c.b, c.a);
    SDL_FPoint q[13];
    for (int n = 0; n <= 12; n++) { float u = n / 12.0f; q[n] = (SDL_FPoint){x0 + (x1 - x0) * u, y0 + (y1 - y0) * u + sag * 4 * u * (1 - u)}; }
    SDL_RenderDrawLinesF(eg.ren, q, 13);
    vmode(SDL_BLENDMODE_BLEND);
    for (int n = 0; n < 2; n++) { float u = fmodf(t * (tug || dip > 1.5f ? 1.6f : 0.5f) + n * 0.5f, 1); vring(bx, by, 2 + 9 * u, 1, 0.45f, PX(226, 244, 255), 0.55f * (1 - u)); }
    vsend();
    if (!tug) { lrect(bx - 1.5f, by - 4 + dip, 3, 2, RGB(232, 74, 62)); lrect(bx - 1.5f, by - 2 + dip, 3, 1.5f, RGB(250, 246, 236)); }
    if ((tug && fs.run) || (own && fs.st == FS_BITE)) { stand(bx, by); if (eg_rand() < 0.5f) spark(bx + (eg_rand() - 0.5f) * 8, by - 2, (eg_rand() - 0.5f) * 50, -30 - eg_rand() * 30, 0.5f, PX(220, 240, 255), 1); stand_off(); }
}
/* something to pick up: its picture, small, with a glint now and then */
static void draw_pick(int i, float t, u32 lc) {
    const Pick *p = &PICKS[i];
    SDL_Texture *tx = icon_tex[p->item];
    float s = 13, g = fmodf(t * 0.7f + i * 0.37f, 1);
    lens_at(p->x, p->y);
    if (!tx || ln.k <= 0) return;
    shadow(p->x, p->y, 12);
    SDL_FRect d = {lx(p->x - s / 2), ly(p->y - s + 1), s * ln.k, s * ln.k};
    SDL_SetTextureColorMod(tx, (u8)cr(lc), (u8)cg(lc), (u8)cb(lc));
    SDL_RenderCopyF(eg.ren, tx, NULL, &d);
    SDL_SetTextureColorMod(tx, 255, 255, 255);
    if (g < 0.35f) { float r = 3.4f * sinf(g / 0.35f * 3.1416f), x = p->x + 3 - (float)(i % 3) * 3, y = p->y - 9 + (float)(i % 2) * 3; lrect(x - r, y - 0.4f, r * 2, 0.8f, RGB(255, 252, 220)); lrect(x - 0.4f, y - r, 0.8f, r * 2, RGB(255, 252, 220)); }
}
static void draw_fishing(float t) {
    int cx = eg.w / 2, y = upright ? eg.h - 482 : touch_on ? eg.h - 176 : eg.h - 108, w = 300;
    char b[90];
    if (!fs.st) return;
    if (fs.st == FS_WAIT) return;
    lens_at(my_x, my_y);
    if (fs.st == FS_BITE) {
        shade_text(eg.f_big, "!", clampi((int)(lx(my_x) * 2), 40, eg.w - 40), (int)(ly(my_y - 52) * 2) - 30 + (int)(5 * sinf(t * 20)), RGB(255, 220, 110), 1);
        shade_text(eg.f_med, touch_on ? "Tap now!" : hint_text("A  Now!"), cx, y - 8, GOLD, 1);
        return;
    }
    if (fs.st == FS_FIGHT) {
        window(cx - w / 2, y - 10, w, 84, NULL);
        eg_text(eg.f_small, fs.run ? "It pulls! Let go" : touch_on ? "Hold to reel it in" : hint_text("Hold A to reel it in"), cx, y - 6, fs.run ? RGB(255, 130, 100) : INK, 1);
        int bx = cx - w / 2 + 62, bw = w - 78;
        eg_text(eg.f_tiny, "Line", cx - w / 2 + 12, y + 20, SOFT, 0);
        bar(bx, y + 22, bw, 12, fs.line, fs.line > 0.75f ? RGB(255, 96, 76) : fs.line > 0.5f ? RGB(255, 196, 90) : RGB(130, 214, 140));
        eg_rect(bx + bw * 3 / 4, y + 20, 2, 16, INK);
        eg_text(eg.f_tiny, "Shore", cx - w / 2 + 12, y + 45, SOFT, 0);
        bar(bx, y + 50, bw, 6, fs.near_, RGB(92, 156, 232));
        SDL_Rect d = {bx + (int)(clampf(fs.near_, 0, 1) * (bw - 20)) - 4, y + 40 + (int)(fs.run ? 3 * sinf(t * 30) : 0), 28, 28};
        SDL_SetTextureColorMod(icon_tex[I_DACE], 40, 50, 80); SDL_RenderCopy(eg.ren, icon_tex[I_DACE], NULL, &d); SDL_SetTextureColorMod(icon_tex[I_DACE], 255, 255, 255);      /* only its shadow: you don't know yet */
        return;
    }
    int fish = -1;
    for (int i = 0; i < NFISH; i++) if (FISH[i].item == fs.k) fish = i;
    float k = glide(fs.t / 0.25f);
    window(cx - 150, 92, 300, 150, NULL);
    SDL_Rect d = {cx - (int)(48 * k), 146 - (int)(48 * k), (int)(96 * k), (int)(96 * k)};
    SDL_RenderCopy(eg.ren, icon_tex[fs.k], NULL, &d);
    eg_text(eg.f_med, ITEMS[fs.k].name, cx, 186, GOLD, 1);
    if (fish >= 0) { snprintf(b, sizeof b, "%d.%d lb%s", fs.w / 10, fs.w % 10, fs.news == 2 ? "   New in your log!" : fs.news == 1 ? "   Your heaviest yet!" : ""); eg_text(eg.f_small, b, cx, 214, INK, 1); }
    else eg_text(eg.f_small, ITEMS[fs.k].about, cx, 214, INK, 1);
}

/* ---------- the bench ---------- */
static struct { int on, r, n, hits, last; float t, pause; } wk;
static float wk_at(void) { return 0.5f + 0.5f * sinf(wk.t * (2.6f + 0.7f * (float)wk.n)); }
#define WK_HALF 0.085f                                   /* half the width of a good stroke */
static float wk_goal(int n) { return 0.3f + 0.4f * (float)(whash((u32)wk.r, (u32)n, 5) % 100) / 100; }
static int can_make(const Recipe *q) { if (trade_lvl(me.trade[q->trade]) < q->lvl) return 0; for (int i = 0; i < 3; i++) if (me.bag[q->mat[i].item] < q->mat[i].n) return 0; return 1; }
static void wk_start(int r) { memset(&wk, 0, sizeof wk); wk.on = 1; wk.r = r; wk.t = eg_rand() * 2; wk.pause = 0.4f; }
/* three strokes, each to land in the bright part; 1 while it goes on */
static int wk_run(float dt) {
    const Recipe *q = &RECIPES[wk.r];
    int w = 420, x = eg.w / 2 - w / 2, y = upright ? (eg.h - 210) / 2 : 110, cook = q->trade == TR_COOK;
    char b[90];
    if (!wk.on) return 0;
    snprintf(b, sizeof b, "%s", ITEMS[q->out].name);
    window(x, y, w, 210, b);
    SDL_Rect d = {eg.w / 2 - 36, y + 38, 72, 72};
    SDL_RenderCopy(eg.ren, icon_tex[q->out], NULL, &d);
    float g = wk_goal(wk.n < 3 ? wk.n : 2), at = wk_at();
    int bx = x + 24, bw = w - 48, by = y + 124;
    eg_rect(bx, by, bw, 22, RGBA(12, 8, 18, 220));
    eg_rect(bx + (int)((g - WK_HALF) * bw), by + 2, (int)(2 * WK_HALF * bw), 18, RGB(230, 160, 70));
    eg_rect(bx + (int)((g - WK_HALF / 3) * bw), by + 2, (int)(2 * WK_HALF / 3 * bw), 18, RGB(255, 226, 150));
    if (wk.n < 3) eg_rect(bx + (int)(at * bw) - 2, by - 4, 5, 30, INK);
    for (int i = 0; i < 3; i++) { int on = wk.last >> i & 1; eg_circle(eg.w / 2 - 28 + i * 28, by + 42, 8, i < wk.n ? on ? GOLD : RGB(120, 70, 66) : RGB(60, 50, 70)); }
    eg_text(eg.f_small, touch_on ? "Tap when the mark is in the gold" : hint_text(cook ? "A  Stir in the gold     B  Leave it" : "A  Strike in the gold     B  Leave it"), eg.w / 2, y + 182, SOFT, 1);
    if (wk.pause > 0) { wk.pause -= dt; tap_x = -1; if (wk.pause <= 0 && wk.n >= 3) { ask(C_MAKE, wk.r, wk.hits); wk.on = 0; } return 1; }
    wk.t += dt;
    if (eg_back()) { wk.on = 0; snd_back(); return 1; }
    if (eg_ok() || tap_x >= 0) {
        tap_x = -1;
        int hit = fabsf(at - g) < WK_HALF;
        if (hit) { wk.hits++; wk.last |= 1 << wk.n; }
        if (cook) { sfx(SX_FIRE, hit ? 0.35f : 0.12f, 0, 0); if (hit) sfx(SX_READY, 0.5f, 0, 0); } else sfx(hit ? SX_HAMMER : SX_CRUSH, 0.8f, 0, 0);
        wk.n++; wk.pause = wk.n < 3 ? 0.35f : 0.6f;
    }
    return 1;
}
static char work_help[80][150];
static void list_recipes(int trade) {
    rows_clear();
    int l = trade_lvl(me.trade[trade]);
    for (int i = 0; i < NRECIPES; i++) if (RECIPES[i].trade == trade) {
        const Recipe *q = &RECIPES[i];
        char *h = work_help[nrows];
        int n = 0;
        row_v[nrows] = i;
        for (int m = 0; m < 3; m++) if (q->mat[m].n) n += snprintf(h + n, sizeof work_help[0] - (size_t)n, "%s%s %d/%d", m ? ",  " : "", ITEMS[q->mat[m].item].name, me.bag[q->mat[m].item], q->mat[m].n);
        if (l < q->lvl) snprintf(h, sizeof work_help[0], "You need %s level %d for this.", TRADES[trade], q->lvl);
        else { const Item *I = &ITEMS[q->out]; if (I->kind == IK_WEAPON || I->kind == IK_ARMOUR) snprintf(h + n, sizeof work_help[0] - (size_t)n, ".  +%d %s, for level %d", I->a, I->kind == IK_WEAPON ? "attack" : "defence", I->lvl); else snprintf(h + n, sizeof work_help[0] - (size_t)n, ".  %.60s", I->about); }
        Row *r = row(h, q->n > 1 ? "%s x%d" : "%s", ITEMS[q->out].name, q->n);
        r->icon = q->out; r->off = !can_make(q);
        if (l < q->lvl) snprintf(r->r, sizeof r->r, "Lv %d", q->lvl); else if (me.bag[q->out]) snprintf(r->r, sizeof r->r, "have %d", me.bag[q->out]);
    }
}
/* trades, and every fish there is */
static void list_log(void) {
    static const char *const how[NTRADES] = {"Pell sells rods. Stand by water and press A.", "Orla lends you her kitchen at the inn.", "Bram lends you a corner of his workshop."};
    rows_clear();
    for (int i = 0; i < NTRADES; i++) {
        int l = trade_lvl(me.trade[i]);
        Row *r = row(how[i], "%s", TRADES[i]);
        if (l < TRADE_TOP) snprintf(r->r, sizeof r->r, "Level %d    %d/%d", l, me.trade[i] - trade_need(l), trade_need(l + 1) - trade_need(l)); else snprintf(r->r, sizeof r->r, "Level %d", l);
    }
    for (int i = 0; i < NFISH; i++) {
        char *h = work_help[nrows];
        if (trade_lvl(me.trade[TR_FISH]) < FISH[i].lvl) snprintf(h, sizeof work_help[0], "%s It bites from fishing level %d.", FISH[i].where, FISH[i].lvl); else snprintf(h, sizeof work_help[0], "%s %s", me.fish[i] ? ITEMS[FISH[i].item].about : "Not caught yet.", FISH[i].where);
        Row *r = row(h, "%s", me.fish[i] ? ITEMS[FISH[i].item].name : "? ? ?");
        if (me.fish[i]) { r->icon = FISH[i].item; snprintf(r->r, sizeof r->r, "%d.%d lb", me.fish[i] / 10, me.fish[i] % 10); } else r->off = 1;
    }
}
#endif
