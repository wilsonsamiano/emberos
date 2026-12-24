/* The windows for trading face to face and for bazaars. What may change hands,
 * and how nothing gets lost on the way, is in deal.h. */
#ifndef VW_MARKET_H
#define VW_MARKET_H

/* the player standing closest, near enough to trade; -1 when there is none */
static int player_here(float reach) {
    int best = -1;
    if (mine()->fly) return -1;
    for (int i = 0; i < FIRSTMOB; i++) if (i != my_ent && V[i].type == E_PLAYER && V[i].zone == my_zone && !(V[i].flags & EF_DEAD) && !V[i].fly && vdist(&V[i]) < reach) { reach = vdist(&V[i]); best = i; }
    return best;
}
/* A greets them in town and at an open bazaar; elsewhere A is for monsters */
static int greet_here(void) { int p = player_here(34); return p >= 0 && fight_t <= 0 && !engaged() && (my_zone == Z_TOWN || V[p].shop) ? p : -1; }
static int greeted = -1;                                /* whose window is open */
static void ask_who(int type, int op, int who) { ask(type, op, who); }
static void greet(int who) { greeted = who; menu_from = 0; open_menu(MN_GREET); snd_ok(); }

/* ---------- a number, one digit at a time ---------- */
enum { NB_OFFER, NB_MARKS, NB_WARE, NB_PRICE, NB_BUY };
static struct { int val, max, digits, at, what, back; char title[60]; } NB;
static void number(int what, int val, int max, int back, const char *title) {
    open_menu(MN_NUMBER);
    NB.what = what; NB.max = max; NB.val = clampi(val, 0, max); NB.back = back; NB.digits = 1;
    for (int k = max; k >= 10; k /= 10) NB.digits++;
    NB.at = NB.digits - 1;
    snprintf(NB.title, sizeof NB.title, "%s", title);
}
static int ten(int n) { int k = 1; while (n-- > 0) k *= 10; return k; }
/* 1 done, -1 given up */
static int number_screen(void) {
    int cw = 48, w = 380, h = 232, x = eg.w / 2 - w / 2, y = 110, got = 0;
    to_sheet(&x, &y, &w, h);
    list_at = eg.frame;
    window(x, y, w, h, NB.title);
    int x0 = x + w / 2 - NB.digits * cw / 2, turn = eg_pressed(EB_UP) - eg_pressed(EB_DOWN);
    for (int i = 0; i < NB.digits; i++) {
        int k = ten(NB.digits - 1 - i), cx = x0 + i * cw;
        if (tapped(cx, y + 34, cw, 44)) { NB.at = i; turn = 1; }
        if (tapped(cx, y + 112, cw, 44)) { NB.at = i; turn = -1; }
        eg_rect(cx + 3, y + 76, cw - 6, 38, i == NB.at ? RGB(214, 138, 74) : RGBA(12, 8, 18, 220));
        char d[4]; snprintf(d, sizeof d, "%d", NB.val / k % 10);
        eg_text(eg.f_med, d, cx + cw / 2, y + 80, NB.val >= k || k == 1 ? INK : FAINT, 1);
        eg_text(eg.f_small, "\xe2\x96\xb2", cx + cw / 2, y + 48, i == NB.at ? GOLD : FAINT, 1); eg_text(eg.f_small, "\xe2\x96\xbc", cx + cw / 2, y + 120, i == NB.at ? GOLD : FAINT, 1);
    }
    if (turn) { NB.val = clampi(NB.val + turn * ten(NB.digits - 1 - NB.at), 0, NB.max); snd_move(); }
    if (eg_pressed(EB_LEFT)) { NB.at = (NB.at + NB.digits - 1) % NB.digits; snd_move(); }
    if (eg_pressed(EB_RIGHT)) { NB.at = (NB.at + 1) % NB.digits; snd_move(); }
    char s[40]; snprintf(s, sizeof s, "Up to %d", NB.max); eg_text(eg.f_tiny, s, x + w / 2, y + 150, SOFT, 1);
    static const char *const lab[] = {"Most", "Done"};
    for (int i = 0; i < 2; i++) {
        int bx = x + 16 + i * (w - 24) / 2, bw = (w - 40) / 2;
        eg_rect(bx, y + 176, bw, 42, i ? RGB(150, 92, 52) : RGBA(70, 56, 80, 230));
        eg_text(eg.f_small, touch_on ? lab[i] : hint_text(i ? "A  Done" : "X  Most"), bx + bw / 2, y + 186, INK, 1);
        if (tapped(bx, y + 176, bw, 42)) { if (i) got = 1; else { NB.val = NB.max; snd_move(); } }
    }
    if (eg_pressed(EB_X)) { NB.val = NB.max; snd_move(); }
    if (touch_on) { eg_rect(x + w - 46, y + 2, 44, 26, RGBA(150, 70, 60, 220)); eg_text(eg.f_small, "X", x + w - 24, y + 4, INK, 1); if (tapped(x + w - 60, y - 14, 66, 44)) got = -1; }
    if (eg_ok()) got = 1;
    if (eg_back()) got = -1;
    tap_x = -1;
    if (got > 0) snd_ok(); else if (got < 0) snd_back();
    return got;
}

/* ---------- face to face ---------- */
static Good my_offer[NGOODS];                           /* what the last word to the host was */
static int my_noffer, pick_it, take_n = 1;
static u32 my_marks;
static void offer_send(void) { Msg m; m_begin(&m, C_TRADE); w8(&m, TO_OFFER); w32(&m, my_marks); w8(&m, my_noffer); for (int i = 0; i < my_noffer; i++) { w8(&m, my_offer[i].item); w8(&m, my_offer[i].n); } m_send(&m, to_host()); L.sent = now_s; }
static void offer_set(int it, int n) {
    int k = 0;
    while (k < my_noffer && my_offer[k].item != it) k++;
    if (n > 0 && k < NGOODS) { my_offer[k] = (Good){(u8)it, (u8)n}; if (k == my_noffer) my_noffer++; }
    else if (n <= 0 && k < my_noffer) { memmove(my_offer + k, my_offer + k + 1, sizeof(Good) * (size_t)(my_noffer - 1 - k)); my_noffer--; }
    offer_send();
}
static int offered(int it) { for (int i = 0; i < my_noffer; i++) if (my_offer[i].item == it) return my_offer[i].n; return 0; }
static int ware_of(int it) { for (int i = 0; i < NSHOP; i++) if (me.shop[i].n && me.shop[i].item == it) return i; return -1; }
static void ware_send(int it, int n, u32 price) { Msg m; m_begin(&m, C_SHOP); w8(&m, SO_PRICE); w8(&m, it); w8(&m, n); w32(&m, price); m_send(&m, to_host()); L.sent = now_s; }
static int ware_it, ware_n;                             /* being priced */
static u32 ware_p;
static void ware_edit(int it) { int k = ware_of(it); ware_it = it; ware_n = k >= 0 ? clampi(me.shop[k].n, 1, spare(&me, it)) : spare(&me, it); ware_p = k >= 0 ? me.shop[k].price : (u32)ITEMS[it].price; open_menu(MN_WARE); }
static int trade_menu(int m) { return m == MN_TRADE || m == MN_OFFER || (m == MN_NUMBER && NB.back == MN_TRADE); }
/* the window comes and goes with the trade, whoever opened or ended it */
static void market_tick(void) {
    static int was;
    if (TR.st == TR_OPEN && was != TR_OPEN) { my_noffer = 0; my_marks = 0; open_menu(MN_TRADE); snd_ok(); }
    if (TR.st != TR_OPEN && trade_menu(menu)) menu = MN_NONE;
    if (TR.st == TR_OPEN && !trade_menu(menu)) open_menu(MN_TRADE);     /* nobody can wander off and leave the other standing */
    if (TR.st == TR_ASKED) {
        if (now_s - TR.at > 30 || TR.who >= FIRSTMOB || V[TR.who].type != E_PLAYER) TR.st = TR_OFF;
        else if (!TR.told && !menu && !engaged() && fight_t <= 0) { TR.told = 1; greeted = TR.who; open_menu(MN_ASKED); snd_ok(); }
        if (menu == MN_ASKED && TR.st != TR_ASKED) menu = MN_NONE;
    } else if (menu == MN_ASKED) menu = MN_NONE;
    if (menu == MN_LOOK || menu == MN_TAKE || (menu == MN_NUMBER && NB.back == MN_TAKE)) { if (SH.who < 0 && now_s - SH_at > 1.5) { menu = MN_NONE; add_log(LC_SYS, "The bazaar is out of reach."); } }
    else if (SH.who >= 0) { ask(C_SHOP, SO_AWAY, 0); SH.who = -1; }
    was = TR.st;
}
static void look_at(int who) { greeted = who; SH.who = -1; SH.n = 0; SH_at = now_s; ask(C_SHOP, SO_LOOK, who); open_menu(MN_LOOK); }
/* what we could part with; the number beside it is what we have, or have offered or priced already */
static void list_spare(int selling) {
    rows_clear();
    for (int it = 1; it < NITEMS && nrows < LEN(rows) - 1; it++) {
        int n = spare(&me, it), k = ware_of(it);
        if (!n) continue;
        item_help(it, help_buf[nrows], sizeof help_buf[0]);
        row_v[nrows] = it;
        Row *r = row(help_buf[nrows], "%s", ITEMS[it].name);
        r->icon = it;
        if (selling && k >= 0) snprintf(r->r, sizeof r->r, "x%d  %u each", ware_left(&me, &me.shop[k]), me.shop[k].price); else if (!selling && offered(it)) snprintf(r->r, sizeof r->r, "%d of %d", offered(it), n); else snprintf(r->r, sizeof r->r, "x%d", n);
    }
    if (!nrows) { row_v[0] = 0; row("What you wear, the first tool of each job and gifts from the story stay with you.", "Nothing to spare")->off = 1; }
}
static void market_menu(int m, int x, int y, int w, int h) {
    static char hb[3][200];
    char b[120];
    int c;
    (void)y;
    switch (m) {
    case MN_GREET: case MN_ASKED: {
        View *e = &V[clampi(greeted, 0, FIRSTMOB - 1)];
        if (greeted < 0 || e->type != E_PLAYER) { menu = MN_NONE; break; }
        rows_clear();
        if (m == MN_ASKED) { row_v[nrows] = 1; row("You both choose what to give, and nothing changes hands until both agree.", "Trade"); row_v[nrows] = 0; row(NULL, "Not now"); }
        else { row_v[nrows] = 1; row("You both choose what to give, and nothing changes hands until both agree.", "Ask to trade"); if (e->shop) { row_v[nrows] = 2; row("See what they are selling, and for how much.", "Look at the bazaar"); } row_v[nrows] = 0; row(NULL, "Never mind"); }
        if (m == MN_ASKED) snprintf(b, sizeof b, "%s would like to trade", e->name); else snprintf(b, sizeof b, "%s", e->name);
        c = choose(x, 90, w, 220, b);
        if (c >= 0 && row_v[c] == 1) { ask_who(C_TRADE, TO_ASK, greeted); menu = MN_NONE; }
        else if (c >= 0 && row_v[c] == 2) look_at(greeted);
        else if (c >= 0 || c == -2) { if (m == MN_ASKED) { ask(C_TRADE, TO_LEAVE, 0); TR.st = TR_OFF; } menu = MN_NONE; }
        break; }
    case MN_DEALS: {
        int any = 0, wares = 0;
        rows_clear();
        for (int i = 0; i < FIRSTMOB && !touring; i++) if (i != my_ent && V[i].type == E_PLAYER && V[i].zone == my_zone && vdist(&V[i]) < DEAL_REACH - 6 && nrows < 10) {
            row_v[nrows] = 100 + i; row("You both choose what to give, and nothing changes hands until both agree.", "Trade with %s", V[i].name); any = 1;
            if (V[i].shop) { row_v[nrows] = 200 + i; row("See what they are selling, and for how much.", "%s's bazaar", V[i].name); }
        }
        if (!any) { row_v[nrows] = 0; row("Both of you have to be in the same world, standing next to each other.", "Nobody is next to you")->off = 1; }
        for (int i = 0; i < NSHOP; i++) wares += me.shop[i].n > 0;
        row_v[nrows] = 1; snprintf(row("Put prices on things in your bag. Other players near you can buy them while the game runs, also when you have put it down.", "Your bazaar")->r, sizeof rows[0].r, wares ? "%d of %d" : "closed", wares, NSHOP);
        for (int k = 0; k < NHELD; k++) if (me.held[k].a) {
            char g[100]; goods_text(me.held[k].give, me.held[k].ngive, me.held[k].pay, g, sizeof g);
            snprintf(hb[k], sizeof hb[k], "Cut off while it was being saved. Kept safe: %s. It is settled as soon as you and %s are in one world again.", g, me.held[k].with);
            row_v[nrows] = 0; row(hb[k], "Waiting for %s", me.held[k].with)->off = 1;
        }
        c = choose(x - 40, 60, w + 40, h, "Trade and bazaar");
        if (c >= 0 && row_v[c] >= 200) look_at(row_v[c] - 200); else if (c >= 0 && row_v[c] >= 100) { ask_who(C_TRADE, TO_ASK, row_v[c] - 100); menu = MN_NONE; } else if (c >= 0 && row_v[c] == 1) open_menu(MN_WARES); else if (c == -2) open_menu(MN_MAIN);
        break; }
    case MN_TRADE: {
        const char *who = V[clampi(TR.who, 0, FIRSTMOB - 1)].name;
        int wx = 12, wy = 40, ww = upright ? eg.w - 16 : (eg.w - 36) / 2, lh = 26, wh = 74 + NGOODS * lh;
        rows_clear();
        for (int i = 0; i < my_noffer; i++) { row_v[nrows] = my_offer[i].item; Row *r = row(NULL, "%s", ITEMS[my_offer[i].item].name); r->icon = my_offer[i].item; snprintf(r->r, sizeof r->r, "x%d", my_offer[i].n); }
        if (my_noffer < NGOODS) { row_v[nrows] = 200; row(NULL, "Add something"); }
        row_v[nrows] = 201; snprintf(row(NULL, "Marks")->r, sizeof rows[0].r, "%u", my_marks);
        int same = my_noffer == TR.n[0] && my_marks == TR.m[0] && !memcmp(my_offer, TR.g[0], sizeof(Good) * (size_t)my_noffer), fresh = now_s - TR.at < 1.2;      /* (a moment to see what has changed on their side) */
        row_v[nrows] = 202; Row *a = row(NULL, TR.yes[0] ? "You agreed" : "Agree"); a->off = !TR.yes[0] && (!same || fresh || (!TR.n[0] && !TR.m[0] && !TR.n[1] && !TR.m[1]));
        if (TR.yes[0]) snprintf(a->r, sizeof a->r, "waiting for %s", who);
        row_v[nrows] = 203; row(NULL, "Stop the trade");
        if (tap_x >= 0 && (int)eg.frame - (int)list_at <= 1 && (tap_x < slab_at.x || tap_x >= slab_at.x + slab_at.w || tap_y < slab_at.y - 14 || tap_y >= slab_at.y + slab_at.h)) tap_x = -1;     /* a tap beside the list is no way to end a trade */
        snprintf(b, sizeof b, "You give");
        c = choose(eg.w - 12 - ww, wy, ww, wh, b);
        if (upright) { wh = 44 + clampi(TR.n[1] + (TR.m[1] > 0), 3, NGOODS + 1) * lh; wy = slab_at.y - wh - 8; wx = 8; if (wy < 8) wy = 8; }
        snprintf(b, sizeof b, "%s gives", who);
        window(wx, wy, ww, wh, b);
        if (TR.yes[1]) eg_text(eg.f_small, "agreed", wx + ww - 14, wy + 4, GOLD, 2);
        for (int i = 0; i < TR.n[1]; i++) {
            int ry = wy + 34 + i * lh;
            char n[8]; snprintf(n, sizeof n, "x%d", TR.g[1][i].n);
            SDL_Rect d = {wx + 14, ry, 24, 24}; SDL_RenderCopy(eg.ren, icon_tex[TR.g[1][i].item], NULL, &d);
            eg_text(eg.f_small, ITEMS[TR.g[1][i].item].name, wx + 44, ry + 1, INK, 0); eg_text(eg.f_small, n, wx + ww - 16, ry + 1, GOLD, 2);
        }
        if (!TR.n[1] && !TR.m[1]) eg_text(eg.f_small, "Nothing yet", wx + 18, wy + 36, FAINT, 0);
        if (TR.m[1]) { char n[30]; snprintf(n, sizeof n, "%u marks", TR.m[1]); eg_text(eg.f_small, n, wx + 18, wy + 34 + TR.n[1] * lh, GOLD, 0); }
        if (c == -2 || (c >= 0 && row_v[c] == 203)) { ask(C_TRADE, TO_LEAVE, 0); trade_forget(); menu = MN_NONE; }
        else if (c >= 0 && row_v[c] == 200) open_menu(MN_OFFER);
        else if (c >= 0 && row_v[c] == 201) number(NB_MARKS, (int)my_marks, clampi((int)me.marks, 0, (int)PURSE), MN_TRADE, "How many marks?");
        else if (c >= 0 && row_v[c] == 202) { if (!TR.yes[0]) { Msg q; m_begin(&q, C_TRADE); w8(&q, TO_AGREE); w16(&q, TR.ver); m_send(&q, to_host()); L.sent = now_s; } }
        else if (c >= 0) { pick_it = row_v[c]; snprintf(b, sizeof b, "%s: how many? 0 takes it back", ITEMS[pick_it].name); number(NB_OFFER, offered(pick_it), spare(&me, pick_it), MN_TRADE, b); }
        break; }
    case MN_OFFER: case MN_ADDWARE:
        list_spare(m == MN_ADDWARE);
        c = choose(x - 30, 60, w + 30, h, m == MN_OFFER ? "What do you give?" : "What do you sell?");
        if (c >= 0) {
            pick_it = row_v[c];
            if (m == MN_ADDWARE) ware_edit(pick_it);
            else if (spare(&me, pick_it) == 1) { offer_set(pick_it, 1); open_menu(MN_TRADE); }
            else { snprintf(b, sizeof b, "%s: how many?", ITEMS[pick_it].name); number(NB_OFFER, offered(pick_it) ? offered(pick_it) : 1, spare(&me, pick_it), MN_TRADE, b); }
        } else if (c == -2) open_menu(m == MN_OFFER ? MN_TRADE : MN_WARES);
        break;
    case MN_WARES: {
        int n = 0;
        rows_clear();
        for (int i = 0; i < NSHOP; i++) if (me.shop[i].n) {
            const Ware *q = &me.shop[i];
            int l = ware_left(&me, q);
            row_v[nrows] = q->item; n++;
            Row *r = row(l ? "Change the price or the number, or take it out." : "You have none left to sell, or you are wearing it.", "%s", ITEMS[q->item].name);
            r->icon = q->item; if (l) snprintf(r->r, sizeof r->r, "x%d  %u each", l, q->price); else snprintf(r->r, sizeof r->r, "none left");
        }
        row_v[nrows] = 0; row("Whoever stands near you can buy while the game runs, also when you have put it down. If the device goes to sleep, the bazaar closes until you are back.", "Put something up")->off = n >= NSHOP;
        c = choose(x - 40, 60, w + 40, h, "Your bazaar");
        if (c >= 0) { if (row_v[c]) { if (spare(&me, row_v[c])) ware_edit(row_v[c]); else { ware_send(row_v[c], 0, 0); snd_ok(); } } else open_menu(MN_ADDWARE); } else if (c == -2) open_menu(MN_DEALS);
        break; }
    case MN_WARE: {
        int k = ware_of(ware_it), left = spare(&me, ware_it);
        if (!left) { open_menu(MN_WARES); break; }
        ware_n = clampi(ware_n, 1, left);
        rows_clear();
        if (in_shop(ware_it)) snprintf(hb[0], sizeof hb[0], "Shops pay %d for one, and sell it for %d.", sells_for(ware_it), ITEMS[ware_it].price); else snprintf(hb[0], sizeof hb[0], "Shops pay %d for one, and don't sell it.", sells_for(ware_it));
        snprintf(row(hb[0], "How many")->r, sizeof rows[0].r, left > 1 ? "< %d >" : "%d", ware_n);
        snprintf(row(hb[0], "Price for one")->r, sizeof rows[0].r, "%u marks", ware_p);
        snprintf(row(NULL, k >= 0 ? "Save" : "Put it up")->r, sizeof rows[0].r, "%s", "");
        if (k >= 0) row(NULL, "Take it out");
        int step = eg_pressed(EB_RIGHT) - eg_pressed(EB_LEFT);
        c = choose(x, 90, w, 220, ITEMS[ware_it].name);
        if (step && sel == 0) { ware_n = clampi(ware_n + step, 1, left); snd_move(); }
        if (step && sel == 1) { ware_p = (u32)clampi((int)ware_p + step, 1, (int)PURSE); snd_move(); }
        if (c == 0 && left > 1) number(NB_WARE, ware_n, left, MN_WARE, "How many?"); else if (c == 1) number(NB_PRICE, (int)ware_p, (int)PURSE, MN_WARE, "Marks for one");
        else if (c == 2) { if (ware_p < 1) ware_p = 1; ware_send(ware_it, ware_n, ware_p); open_menu(MN_WARES); }
        else if (c == 3) { ware_send(ware_it, 0, 0); open_menu(MN_WARES); }
        else if (c == -2) open_menu(MN_WARES);
        break; }
    case MN_LOOK: {
        rows_clear();
        for (int i = 0; i < SH.n; i++) { const Ware *q = &SH.w[i]; item_help(q->item, help_buf[nrows], sizeof help_buf[0]); row_v[nrows] = i; Row *r = row(help_buf[nrows], "%s", ITEMS[q->item].name); r->icon = q->item; snprintf(r->r, sizeof r->r, q->n > 1 ? "x%d  %u each" : "x%d  %u", q->n, q->price); r->off = me.marks < q->price; }
        if (!nrows) { row_v[0] = -1; row(NULL, SH.who < 0 ? "Looking..." : "Everything is sold")->off = 1; }
        snprintf(b, sizeof b, "%s's bazaar     %u marks", V[clampi(greeted, 0, FIRSTMOB - 1)].name, me.marks);
        c = choose(x - 50, 60, w + 50, h, b);
        if (c >= 0) { pick_it = SH.w[row_v[c]].item; take_n = 1; open_menu(MN_TAKE); } else if (c == -2) menu = MN_NONE;
        break; }
    case MN_TAKE: {
        const Ware *q = NULL;
        for (int i = 0; i < SH.n; i++) if (SH.w[i].item == pick_it) q = &SH.w[i];
        if (!q) { open_menu(MN_LOOK); break; }
        int most = clampi((int)(me.marks / q->price), 0, q->n), room = room_for(&me, pick_it);
        if (room < most) most = room;
        take_n = clampi(take_n, 1, most > 0 ? most : 1);
        rows_clear();
        item_help(pick_it, help_buf[0], sizeof help_buf[0]);
        snprintf(row(help_buf[0], "How many")->r, sizeof rows[0].r, most > 1 ? "< %d >" : "%d", take_n);
        Row *r = row(help_buf[0], "Buy"); snprintf(r->r, sizeof r->r, "%u marks", q->price * (u32)take_n); r->off = !most;
        row(help_buf[0], "Back");
        int step = eg_pressed(EB_RIGHT) - eg_pressed(EB_LEFT);
        c = choose(x, 90, w, 220, ITEMS[pick_it].name);
        if (step && sel == 0) { take_n = clampi(take_n + step, 1, most > 0 ? most : 1); snd_move(); }
        if (c == 0 && most > 1) number(NB_BUY, take_n, most, MN_TAKE, "How many?");
        else if (c == 1) { Msg p; m_begin(&p, C_SHOP); w8(&p, SO_BUY); w8(&p, greeted); w8(&p, pick_it); w8(&p, take_n); w32(&p, q->price); m_send(&p, to_host()); L.sent = now_s; open_menu(MN_LOOK); }
        else if (c == 2 || c == -2) open_menu(MN_LOOK);
        break; }
    case MN_NUMBER: {
        int back = NB.back, v;
        c = number_screen(); v = NB.val;
        if (!c) break;
        if (c > 0) switch (NB.what) {
        case NB_OFFER: offer_set(pick_it, v); break;
        case NB_MARKS: my_marks = (u32)v; offer_send(); break;
        case NB_WARE: ware_n = v > 0 ? v : 1; break;
        case NB_PRICE: ware_p = v > 0 ? (u32)v : 1; break;
        case NB_BUY: take_n = v > 0 ? v : 1; break;
        }
        open_menu(back);
        if (c > 0) sel = NB.what == NB_PRICE ? 2 : NB.what == NB_OFFER ? my_noffer - (my_noffer == NGOODS) : NB.what == NB_MARKS ? my_noffer + (my_noffer < NGOODS) + 1 : 1;     /* on to what comes next */
        break; }
    }
}
#endif
