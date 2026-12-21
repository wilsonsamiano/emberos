/* ---------- Controllers: who plays as whom, Switch-style. Four player cards;
   A on any controller joins as the next player, B leaves (ember-padd does
   that while /run/ember-pads-join exists and lists the players in
   /run/ember-pads). A again from someone who has joined goes on, as START
   does. Y pairs a new controller right here: Bluetooth searches,
   and the first controller found in pairing mode is paired by itself.
   Before a game for two or more it opens by itself ("Who's playing?") when
   other controllers are connected, and START starts the game.

   Included into main.c after the apps. ---------- */

typedef struct { int player; char id[64], name[64], kind[16]; } PadInfo;
static PadInfo pinfo[8];
static int npinfo;
static int pads_ret = SCR_SETTINGS, pads_game_sys = -1, pads_pairing;
static char pads_game_rom[PATH_LEN];
static Uint32 pads_next_read, pads_pair_until, pads_pair_poll;
static int pads_skip_once;                 /* the game asked for is starting now: don't ask again */
static int pads_join_on;
static int pads_tv;                        /* opened as the TV's welcome (tv.h) */

static void pads_read(void) {
    npinfo = 0;
    FILE *f = fopen(RP("/run/ember-pads"), "r");
    if (!f) return;
    char line[256];
    while (npinfo < 8 && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\n")] = 0;
        char *fld[4] = {line, NULL, NULL, NULL};
        for (int k = 1; k < 4; k++) { char *b = strchr(fld[k - 1], '|'); if (!b) break; *b = 0; fld[k] = b + 1; }
        if (!fld[3]) continue;
        PadInfo *p = &pinfo[npinfo++];
        p->player = atoi(fld[0]);
        snprintf(p->id, sizeof p->id, "%s", fld[1]);
        snprintf(p->name, sizeof p->name, "%s", fld[2]);
        snprintf(p->kind, sizeof p->kind, "%s", fld[3]);
    }
    fclose(f);
}

/* other controllers connected, and how many would play */
static int pads_others(void) { int n = 0; for (int i = 0; i < npinfo; i++) n += strcmp(pinfo[i].kind, "builtin") != 0; return n; }
static int pads_players(void) { int n = 0; for (int i = 0; i < npinfo; i++) n += pinfo[i].player > 0; return n; }

static const char *pad_kind_name(const char *k) {
    return !strcmp(k, "builtin") ? "Built-in" : !strcmp(k, "xbox") ? "Xbox" : !strcmp(k, "playstation") ? "PlayStation"
         : !strcmp(k, "nintendo") ? "Nintendo" : "Controller";
}
static const Col PLAYER_COL[4] = {{235, 80, 80, 255}, {70, 150, 255, 255}, {245, 200, 60, 255}, {80, 200, 120, 255}};

static void pads_open(int sys, const char *rom) {
    pads_ret = G.screen == SCR_POWER ? SCR_HOME : G.screen;
    pads_game_sys = sys;
    snprintf(pads_game_rom, sizeof pads_game_rom, "%s", rom ? rom : "");
    pads_pairing = 0;
    unlink(RP("/run/ember-pads-picked"));
    write_int_file(RP("/run/ember-pads-join"), 1);
    pads_join_on = 1;
    pads_next_read = 0;
    G.screen = SCR_PADS;
}

static void pads_close(void) {
    unlink(RP("/run/ember-pads-join"));
    pads_join_on = 0;
    pads_pairing = 0;
    pads_tv = 0;
    G.screen = pads_ret;
}

static void pads_tick(void) {
    if (G.screen != SCR_PADS) {
        if (pads_join_on) { unlink(RP("/run/ember-pads-join")); pads_join_on = 0; }
        return;
    }
    Uint32 t = SDL_GetTicks();
    if (t >= pads_next_read) { pads_read(); pads_next_read = t + 300; }
    if (!pads_pairing || DESKTOP) return;
    bt_reap();
    if (t >= pads_pair_until) { pads_pairing = 0; return; }
    if (t < pads_pair_poll || G.bt_pid > 0) return;
    pads_pair_poll = t + 2000;
    bt_refresh(1);
    if (!G.bt_on) return;
    /* the first controller in pairing mode that isn't paired yet */
    for (int i = 0; i < G.nbts; i++)
        if (!G.bts[i].paired && !strcmp(G.bts[i].kind, "pad")) {
            char busy[96];
            snprintf(busy, sizeof busy, "Pairing %s...", G.bts[i].name);
            bt_background("pair", G.bts[i].mac, busy);
            break;
        }
}

static void pads_pair_start(void) {
    if (DESKTOP) { toast("Pair controllers in your computer's Bluetooth settings"); return; }
    if (!G.bt_avail) bt_refresh(0);
    if (!G.bt_on) bt_background("on", NULL, "Turning on Bluetooth...");
    char *argv[] = {G.bt_cmd, "scan", NULL};
    run_quiet(argv);
    pads_pairing = 1;
    pads_pair_until = SDL_GetTicks() + 30000;
    pads_pair_poll = SDL_GetTicks() + 2500;
}

static void draw_pads(void) {
    draw_header(pads_game_sys >= 0 ? "Who's playing?" : pads_tv ? "Playing on the TV" : "Controllers");
    if (!DESKTOP && file_exists(RP("/run/ember-pads-picked"))) draw_text(G.f_small, "Everyone in? Press A again to go on.", SCREEN_W / 2, 58, C_TEXT, 1, SCREEN_W - 40);
    else draw_text(G.f_small, pads_tv ? "Press A on each controller to join, the handheld too. B leaves."
                                 : "Press A on each controller to join, in player order. B leaves.", SCREEN_W / 2, 58, C_DIM, 1, SCREEN_W - 40);
    int cw = (SCREEN_W - 32 - 3 * 10) / 4, ch = 220, y = 92;
    for (int p = 0; p < 4; p++) {
        int x = 16 + p * (cw + 10);
        const PadInfo *who = NULL;
        for (int i = 0; i < npinfo; i++) if (pinfo[i].player == p + 1) who = &pinfo[i];
        Col pc = PLAYER_COL[p];
        fill_round(x, y, cw, ch, 16, who ? C_PANEL : (Col){C_PANEL.r, C_PANEL.g, C_PANEL.b, 255});
        if (who) {
            fill_round(x, y, cw, 40, 16, pc);
            fill(x, y + 24, cw, 16, pc);
        } else {
            /* an empty slot: a frame in the player's colour */
            fill_round(x, y, cw, ch, 16, pc);
            fill_round(x + 3, y + 3, cw - 6, ch - 6, 14, C_BG);
        }
        char t[32];
        snprintf(t, sizeof t, "%s %d", tr("Player"), p + 1);
        draw_text(G.f_med, t, x + cw / 2, y + 7, who ? (Col){18, 16, 20, 255} : pc, 1, cw - 12);
        if (who) {
            draw_text(G.f_med, !strncasecmp(who->name, "8bitdo", 6) ? "8BitDo" : pad_kind_name(who->kind), x + cw / 2, y + 86, C_TEXT, 1, cw - 16);
            wrap_center = 1;
            draw_wrapped(G.f_small, who->name, x + 8, y + 124, cw - 16, 22, 0, 3, C_DIM);
            wrap_center = 0;
        } else {
            draw_text(G.f_small, "Press A", x + cw / 2, y + 100, C_DIM, 1, cw - 16);
            draw_text(G.f_small, "to join", x + cw / 2, y + 122, C_DIM, 1, cw - 16);
        }
    }
    /* what else is going on */
    char line[160];
    int others = pads_others();
    if (pads_pairing && G.bt_busy[0]) snprintf(line, sizeof line, "%s", G.bt_busy);
    else if (pads_pairing) snprintf(line, sizeof line, "%s", tr("Searching: put a controller in pairing mode now"));
    else if (!others) snprintf(line, sizeof line, "%s", tr("No other controllers yet: Y pairs a Bluetooth one, or plug one in"));
    else {
        int waiting = 0;
        for (int i = 0; i < npinfo; i++) waiting += pinfo[i].player == 0;
        if (waiting) snprintf(line, sizeof line, "%d %s", waiting, tr(waiting == 1 ? "controller not playing: press A on it to join" : "controllers not playing: press A on them to join"));
        else line[0] = 0;
    }
    if (line[0]) draw_text(G.f_small, line, SCREEN_W / 2, y + ch + 18, pads_pairing ? C_ACCENT2 : C_DIM, 1, SCREEN_W - 40);
    draw_footer(pads_game_sys >= 0 ? "START  play     Y  pair a controller     X  usual order     B  back"
                                   : "START  done     Y  pair a controller     X  usual order     B  back");
}

static void launch_net(int sys_idx, const char *rom, const Net *net);
static void pads_input(enum Action a) {
    if (a == A_MENU || (a == A_OK && !DESKTOP)) {   /* START, or A from someone who has joined: done (or play) */
        int sys = pads_game_sys;
        char rom[PATH_LEN];
        snprintf(rom, sizeof rom, "%s", pads_game_rom);
        pads_close();
        if (sys >= 0 && rom[0]) { pads_skip_once = 1; launch_net(sys, rom, NULL); }
        return;
    }
    if (a == A_X) { unlink(RP("/run/ember-pads-picked")); write_int_file(RP("/run/ember-pads-reset"), 1); pads_next_read = SDL_GetTicks() + 700;
                    toast("The usual order: the built-in first, then the others as they connected"); return; }
    if (a == A_Y) { pads_pair_start(); return; }
    if (a == A_BACK) { pads_close(); return; }
}
