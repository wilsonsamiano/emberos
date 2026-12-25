/* "Try everything": a way to see the whole game in a sitting. It plays with a
 * ready-made character who has every job, every skill, a vesperwing and a full
 * bag, in a world nobody else can join, and the menu gets a first line, "Jump
 * to", that goes to any place, story part or monster and changes the job, the
 * level, the hour and the weather. "Next stop" walks through all of it in
 * order. Nothing is ever written: your own characters and your town are left
 * exactly as they were (see write_file). Everything here happens in the host,
 * which is this device, so the rules and the messages stay the same. */
#ifndef VW_TOUR_H
#define VW_TOUR_H

static struct { int stop, lvl, fit, safe, talk_to, ride, face, aim; double at; char card[2][200]; float card_t; Realm realm; float daytime; } tour;
static Conn *tour_c(void) { return &W.c[0]; }
static Ent *tour_e(void) { return &W.e[W.c[0].ent]; }

/* every job at one level, and what somebody that far along would be wearing */
static void tour_level(int l) {
    Conn *c = tour_c();
    Char *h = &c->c;
    l = clampi(l, 1, MAXLVL);
    tour.lvl = l;
    for (int j = 0; j < NJOBS; j++) {
        static const u8 best[NJOBS] = {I_SWORD4, I_KNIFE4, I_STAFF4, I_WAND4, I_BOW4, I_RAPIER4};
        h->lvl[j] = (u8)l; h->xp[j] = 0;
        h->weap[j] = l >= 13 ? best[j] : (u8)(START_WEAPON[j] + (l >= 10 ? 2 : l >= 5 ? 1 : 0));
    }
    h->arm = l >= 14 ? I_FURCOAT : l >= 12 ? I_CLOAK : l >= 8 ? I_RING_MAIL : l >= 3 ? I_PADDED : I_CLOTH;
    h->charm = l >= 12 ? I_CROWN : l >= 6 ? I_FANG : l >= 2 ? I_COPPER : 0;
    apply_char(c);
    c->changed = 1;
}
static void tour_heal(void) {
    for (int i = 0; i < FIRSTMOB; i++) if (W.e[i].type) { Ent *e = &W.e[i]; e->dead = 0; e->hp = e->mhp; e->mp = e->mmp; e->focus = 300; memset(e->rec, 0, sizeof e->rec); }
}
static void tour_job(int j) {
    Char *h = &tour_c()->c;
    h->job = (u8)j;
    memset(h->quick, 0, sizeof h->quick); memset(h->seen, 0, sizeof h->seen);
    learn(h);                                            /* its own skills first on the quick buttons */
    apply_char(tour_c()); tour_c()->changed = 1;
}
static int tour_friends(void) { int n = 0; for (int i = 0; i < FIRSTMOB; i++) n += W.e[i].type == E_COMP; return n; }
static void tour_hire(int on) {
    static const u8 who[] = {J_VANGUARD, J_MENDER, J_KINDLER, J_STRIDER};
    drop_comps(tour_c()->ent);
    for (int k = 0, n = 0; on && k < LEN(who) && n < 3; k++) if (who[k] != me.job) { hire(tour_c(), who[k]); n++; }
}

static int tour_hidden(int z, float x, float y) { for (int i = 0; i < ZN[z].npr; i++) { const Prop *p = &ZN[z].pr[i]; if ((p->kind == PR_TREE || p->kind == PR_PINE) && fabsf(p->x - x) < 40 && p->y > y && p->y < y + 110) return 1; } return 0; }
static int tour_clear(int z, float x, float y, float X, float Y) { for (int i = 1; i < 12; i++) if (!can_stand(&ZN[z], x + (X - x) * i / 12, y + (Y - y) * i / 12)) return 0; return 1; }      /* nothing between the two */
/* the nearest open ground to a place, a little way off when asked */
static void tour_stand(int z, float *x, float *y, float off) {
    int fight = off >= 40;
    for (int pass = 0; pass < 3; pass++)                 /* in the open and in plain sight of it, then the same but closer, then anywhere */
        for (float r = pass == 1 ? 24 : off; r < (pass == 1 ? off : off + 120); r += 6) for (int k = 0; k < 16; k++) {
            float a = 1.5708f + (k & 1 ? 1 : -1) * ((k + 1) / 2) * 0.3927f, X = *x + cosf(a) * r, Y = *y + sinf(a) * r;       /* from below first: that is the side people stand on */
            if (!can_land(&ZN[z], X, Y) || (pass < 2 && fight && !tour_clear(z, *x, *y, X, Y)) || (!pass && tour_hidden(z, X, Y))) continue;
            *x = X; *y = Y;
            return;
        }
}
static void tour_go(int z, float x, float y) {
    Conn *c = tour_c();
    Ent *e = tour_e();
    tour_heal(); fish_end(c); get_down(e);
    e->hurt_at = -99; e->engaged = 0;
    tour.talk_to = tour.face = tour.aim = -1; tour.ride = 0; tour.at = now_s;
    if (tale.on) tale_stop();
    target = -1; nlogs = 0; tour.card_t = 0;
    warp(c, z, x, y);
    for (int i = 0; i < FIRSTMOB; i++) if (W.e[i].type == E_COMP) { W.e[i].zone = (u8)z; W.e[i].x = x; W.e[i].y = y; W.e[i].engaged = 0; W.e[i].target = -1; }
}
static void tour_fit(int l) { if (tour.fit) tour_level(l); }

/* ---------- places ---------- */
typedef struct { const char *name; u8 zone, how, k, lvl; } Place;     /* how: 0 a waystone, 1 a person, 2 water to fish in, 3 one of SIGHTS, 4 one of ROOMS, just inside, 5 up at the lamp of that tower */
static const Place PLACES[] = {
    {"Lanternrest, by the waystone", Z_TOWN, 0, 0, 1}, {"Captain Ysolde, who has work", Z_TOWN, 1, N_CAPTAIN, 1}, {"Bram's smithy and workbench", Z_ROOMS, 1, N_SMITH, 5},
    {"Pell's store: rods, food, bottles", Z_ROOMS, 1, N_PEDLAR, 5}, {"The inn: friends for hire", Z_ROOMS, 1, N_INN, 5}, {"The stable: vesperwings", Z_TOWN, 1, N_STABLE, 8},
    {"Goldenfen, the town gate", Z_FEN, 0, 0, 2}, {"Goldenfen, the bridge", Z_FEN, 0, 1, 6}, {"Goldenfen, fishing water", Z_FEN, 2, 1, 6}, {"Goldenfen, the Tollhouse door", Z_FEN, 0, 2, 8},
    {"Sunken Tollhouse, the entrance", Z_TOLL, 0, 0, 9}, {"Sunken Tollhouse, near the Warden", Z_TOLL, 0, 1, 11},
    {"Harrow Quarry, the entrance", Z_QUARRY, 0, 0, 13}, {"Harrow Quarry, the deep cut", Z_QUARRY, 0, 1, 15}, {"The Singing Caves", Z_CAVES, 0, 0, 14}, {"The Singing Caves, below", Z_CAVES, 0, 1, 15},
    {"Harrowdown, Maud's camp", Z_DOWN, 1, N_MAUD, 10}, {"Harrowdown, the stone circle", Z_DOWN, 0, 1, 12}, {"Harrowdown, the mill", Z_DOWN, 0, 2, 11},
    {"Saltlight Shore, the pier", Z_SHORE, 0, 0, 13}, {"Saltlight Shore, sea fishing", Z_SHORE, 2, 0, 13}, {"Saltlight Shore, Innis's lighthouse", Z_SHORE, 1, N_INNIS, 13},
    {"Stillwick Fell, the swept road", Z_FELL, 0, 0, 13}, {"Stillwick Fell, the second light", Z_FELL, 1, N_ALDITH, 14}, {"Stillwick Fell, below the circle", Z_FELL, 0, 2, 14},
    {"Hidden: the Ferryman's House", Z_FEN, 3, 0, 4}, {"Hidden: the Woodcutters' Camp", Z_FEN, 3, 1, 7}, {"Hidden: Orchard Farm", Z_DOWN, 3, 3, 9}, {"Hidden: the Long Row", Z_DOWN, 3, 4, 11},
    {"Hidden: the wreck", Z_SHORE, 3, 6, 12}, {"Hidden: Pinewatch", Z_SHORE, 3, 7, 12}, {"Hidden: the hearth in the snow", Z_FELL, 3, 10, 14},
    {"At home: Tarrant's Bakery", Z_ROOMS, 1, N_NELL, 1}, {"At home: the healer", Z_ROOMS, 1, N_SELA, 1}, {"At home: Old Tam", Z_ROOMS, 1, N_TAM, 5}, {"At home: the ferryman", Z_ROOMS, 1, N_OSRIC, 4}, {"At home: Orchard Farm", Z_ROOMS, 1, N_TILDA, 9},
    {"At home: Pinewatch", Z_ROOMS, 1, N_THEA, 12}, {"At home: the harbour house", Z_ROOMS, 1, N_BRAN, 12}, {"At home: Hob's Kitchen", Z_ROOMS, 1, N_HOB, 14}, {"At home: Joss's Store", Z_ROOMS, 1, N_JOSS, 14},
    {"Inside the Beacon", Z_ROOMS, 4, NHOUSES, 1}, {"Up at the lamp of the Beacon", Z_TOWN, 5, NHOUSES, 1}, {"Inside the windmill", Z_ROOMS, 4, NHOUSES + 1, 11}, {"Up at the lamp of the lighthouse", Z_SHORE, 5, NHOUSES + 2, 13}, {"The inn, upstairs", Z_ROOMS, 4, ROOM_UP + 8, 5},
};
static void tour_place(int p) {
    const Place *P_ = &PLACES[p];
    const Zone *z = &ZN[P_->zone];
    float x = 0, y = 0;
    int face_ = -1;
    if (P_->how == 1) { x = NPCS[P_->k].x * TILE + 8; y = NPCS[P_->k].y * TILE + 12; tour_stand(P_->zone, &x, &y, 18); face_ = 1; }
    else if (P_->how == 4) { x = (ROOMS[P_->k].x + ROOMS[P_->k].w / 2) * TILE + 8; y = (ROOMS[P_->k].y + ROOMS[P_->k].h - 3) * TILE + 8; }
    else if (P_->how == 5) { int to; const Room *r = &ROOMS[ROOMS[P_->k].up]; door_way(Z_ROOMS, r->ux, r->uy, &to, &x, &y); }
    else if (P_->how == 3) { x = SIGHTS[P_->k].x * TILE + 8; y = SIGHTS[P_->k].y * TILE + 8; tour_stand(P_->zone, &x, &y, 14); }
    else {
        for (int i = 0, k = P_->k; i < z->npr; i++) if (z->pr[i].kind == PR_WAYSTONE && k-- == 0) { x = z->pr[i].x; y = z->pr[i].y; tour_stand(P_->zone, &x, &y, 14); break; }
        if (P_->how == 2) {                             /* the closest bank with water in front of it */
            float best = 1e9f, X = x, Y = y;
            for (int ty = 0; ty < z->h; ty++) for (int tx = 0; tx < z->w; tx++) {
                float px = tx * TILE + 8, py = ty * TILE + 8, d = hypotf(px - X, py - Y), bx, by;
                if (d >= best || !can_land(z, px, py)) continue;
                for (int k = 0; k < 4; k++) { int way = k; if (cast_spot(z, px, py, k, &way, &bx, &by)) { best = d; x = px; y = py; face_ = way; break; } }
            }
        }
    }
    tour_fit(P_->lvl);
    tour_go(P_->zone, x, y);
    if (P_->how == 5) warp_to(tour_c(), P_->zone, x, y, 1);
    tour.face = face_;
}

/* ---------- the story ---------- */
static void tour_beat(int b) {
    Conn *c = tour_c();
    if (b >= NBEATS) { c->c.story = NBEATS; c->c.story_n = 0; c->changed = 1; return; }
    const Beat *B = &STORY[b];
    float x, y;
    c->c.story = (u8)b; c->c.story_n = B->how == BT_KILL ? (u8)(B->need - 1) : 0;       /* one monster left to beat, not five */
    if (!c->c.story_pick) c->c.story_pick = 1;
    beat_spot(B, &x, &y);
    int z = B->zone, mob = -1;
    if (B->how == BT_NOW) { x = TOWN_X * TILE; y = TOWN_Y * TILE; }
    if (B->how == BT_KILL) {
        mob = group_call(B->what, z, x, y);
        if (mob >= 0) { x = W.e[mob].x; y = W.e[mob].y; }
        tour_stand(z, &x, &y, is_boss(B->what) ? 64 : 56);
    } else tour_stand(z, &x, &y, B->how == BT_TALK ? 18 : 0);
    tour_fit(B->lvl);
    if (B->how == BT_KILL && is_boss(B->what) && !tour_friends()) tour_hire(1);
    tour_go(z, x, y);
    me.story = c->c.story; me.story_n = c->c.story_n; me.story_pick = c->c.story_pick;       /* (or the scene we came from would start once more) */
    tale_sent = -1;
    if (B->how == BT_TALK) tour.talk_to = B->what;
    if (B->how == BT_KILL) tour.aim = mob;
}

/* ---------- monsters ---------- */
static void tour_fight(int kind) {
    int m = group_call(kind, -1, 0, 0);
    if (m < 0) return;
    float x = W.e[m].x, y = W.e[m].y;
    tour_stand(W.e[m].zone, &x, &y, is_great(kind) ? 64 : 56);
    tour_fit(MOBS[kind].l0);
    if (is_boss(kind) && !tour_friends()) tour_hire(1);
    tour_go(W.e[m].zone, x, y);
    tour.aim = m;
}

/* ---------- one after the other ---------- */
enum { TS_PLACE, TS_BEAT, TS_FIGHT, TS_FLY };
static const struct { const char *name, *what; u8 kind, a; float hour; signed char wx; } STOPS[] = {
    {"Lanternrest", "Walk around the town. START, then View, switches between top-down and third-person.", TS_PLACE, 0, 0.5f, 0},
    {"The Letter", "Where the story begins.", TS_BEAT, 1, 0.5f, 0},
    {"A first fight", "Press A for the actions. Quick skills: L2 or R2 held, the keys 3 to 0, or a tap.", TS_FIGHT, M_BEETLE, 0.5f, 0},
    {"Old Thornback", "The strongest thing in the fen. Watch what each skill looks like.", TS_FIGHT, M_THORNBACK, 0.74f, 0},
    {"The smithy", "Talk to Bram: buying, selling and the workbench.", TS_PLACE, 2, 0.5f, 0},
    {"Fishing", "Face the water and press A. When the float goes under, press A again.", TS_PLACE, 8, 0.27f, 3},
    {"The inn", "Friends for hire. They come along and fight beside you.", TS_PLACE, 4, 0.74f, 2},
    {"The Toll Warden", "The end of chapter one: a great fight, then the scene after it.", TS_BEAT, 11, 0.5f, 0},
    {"Harrowdown", "The high downs. Ride north to the stone circle; Y gets down.", TS_FLY, 12, 0.5f, 1},
    {"The Harrow Giant", "The great fight of the downs.", TS_FIGHT, M_KING, 0.74f, 0},
    {"Saltlight Shore", "X takes off. Fly out over the sea; X again lands.", TS_FLY, 15, 0.74f, 0},
    {"The second light", "Stillwick Fell in the snow. The keeper has something to say.", TS_BEAT, 16, 0.93f, 0},
    {"The Creditor", "The end of chapter two: the hardest fight there is.", TS_BEAT, 23, 0.5f, 1},
    {"Eleven Cups", "How chapter two ends.", TS_BEAT, 24, 0.74f, 0},
    {"Home by night", "Lanternrest after dark, in the rain. That was everything: Jump to goes anywhere from here.", TS_PLACE, 0, 0.93f, 2},
};
static void tour_time(float h) { W.daytime = daytime = h; send_realm(); }
static void tour_card(const char *a, const char *b) { snprintf(tour.card[0], sizeof tour.card[0], "%s", a); snprintf(tour.card[1], sizeof tour.card[1], "%s", b); tour.card_t = 12; }
static void tour_stop(int s) {
    char a[100];
    tour.stop = s;
    tour_time(STOPS[s].hour); wx_force = STOPS[s].wx;
    if (STOPS[s].kind == TS_BEAT) tour_beat(STOPS[s].a);
    else if (STOPS[s].kind == TS_FIGHT) tour_fight(STOPS[s].a);
    else { tour_place(STOPS[s].a); if (STOPS[s].kind == TS_FLY) tour.ride = 1; }
    snprintf(a, sizeof a, "%d of %d: %s", s + 1, LEN(STOPS), STOPS[s].name);
    tour_card(a, STOPS[s].what);
}

/* ---------- the test itself ---------- */
static void tour_start(void) {
    if (touring) return;
    tour.realm = realm; tour.daytime = daytime;
    touring = 1;                                         /* from here nothing is written */
    char_new(&me, "Tester", 0x7e57ab1eu, 0x7e57ab1eu);
    me.style = 4; me.skin = 1; me.hair = 1; me.job = J_RED;
    me.marks = 9999; me.played = 60; me.story = 1; me.story_pick = 1;
    for (int i = 1; i < NITEMS; i++) me.bag[i] = ITEMS[i].kind == IK_USE || ITEMS[i].kind == IK_FOOD || ITEMS[i].kind == IK_MAT ? 20 : 1;
    for (int i = 0; i < NTRADES; i++) me.trade[i] = 999;
    me.ride = 1; me.wings = 1; snprintf(me.steed, sizeof me.steed, "Rowan");
    for (int j = 0; j < NJOBS; j++) me.lvl[j] = MAXLVL;
    learn(&me);
    tour.safe = tour.fit = 1; tour.lvl = MAXLVL; tour.stop = 0; tour.talk_to = tour.face = tour.aim = -1; tour.ride = 0;
    tour_card("This is a test world", "START, then Jump to, takes you anywhere. Next stop walks through the whole game. Nothing here is saved.");
    daytime = 0.5f; wx_force = 0;
    start_own(0);
}
static void tour_end(void) {
    if (!touring) return;
    touring = 0; wx_force = -1;
    realm = tour.realm; daytime = tour.daytime;
    saved_hash = 0;
}
/* what has to wait until the new place is there */
static void tour_tick(float dt) {
    if (!touring || !W.on || !tour_c()->ready) return;
    Ent *e = tour_e();
    if (tour.safe) for (int i = 0; i < FIRSTMOB; i++) if (W.e[i].type) { Ent *p = &W.e[i]; if (p->dead) p->dead = 0; p->hp = p->mhp; p->mp = p->mmp; }
    if (tour.card_t > 0 && !menu && !tale.on) tour.card_t -= dt;
    if (me.story < NBEATS && STORY[me.story].how == BT_KILL && me.story_n >= STORY[me.story].need && !tale.on)      /* won: the others let go, and the scene can begin */
        for (int k = FIRSTMOB; k < MAXENT; k++) if (W.e[k].type == E_MOB && !W.e[k].dead && W.e[k].zone == e->zone) mob_calm(&W.e[k]);
    double t = now_s - tour.at;
    if (my_zone != e->zone || tale.on || menu) { if (my_zone != e->zone) tour.at = now_s; return; }
    if (tour.face >= 0 && t > 0.2) { my_dir = tour.face; tour.face = -1; }
    if (tour.aim >= 0 && t > 0.2 && V[tour.aim].type == E_MOB) { target = tour.aim; tour.aim = -1; }
    if (tour.talk_to >= 0 && t > 1.2) { int n = tour.talk_to; tour.talk_to = -1; if (npc_here() == n) talk(n); }
    if (tour.ride == 1 && t > 0.6) { ask(C_RIDE, 1, 0); tour.ride = 0; }
    if (tour.ride == 2 && t > 0.6) { ask(C_RIDE, 1, 0); tour.ride = 3; tour.at = now_s; }
    if (tour.ride == 3 && t > 0.9) { ask(C_RIDE, 2, 0); tour.ride = 0; }
}
static void tour_draw(void) {
    if (!touring || tour.card_t <= 0 || menu || tale.on) return;
    char t[300];
    snprintf(t, sizeof t, "%s", hint_text(tour.card[1]));      /* the keys, on a keyboard */
    int w = eg.w < 500 ? eg.w - 24 : touch_on ? 330 : 380, h = wrap(eg.f_small, t, 0, 0, w - 28, INK, 0) + 40, x = eg.w - w - (touch_on && !upright ? 70 : 8), y = upright ? 150 : touch_on ? 88 : eg.h - 40 - h;
    window(x, y, w, h, tour.card[0]);
    wrap(eg.f_small, t, x + 14, y + 32, w - 28, SOFT, 1);
}

/* ---------- the menu ---------- */
static const struct { const char *s; float h; } HOURS[] = {{"Dawn", 0.27f}, {"Midday", 0.5f}, {"Dusk", 0.74f}, {"Night", 0.93f}};
static const char *const SKIES[] = {"As it comes", "Clear", "Windy", "Rain", "Mist"};
static void tour_menu(int which) {
    int w = eg.w < 500 ? eg.w - 16 : 440, x = (eg.w - w) / 2, y = 34, h = eg.h - 74, c;
    int step = eg_pressed(EB_RIGHT) - eg_pressed(EB_LEFT);
    Char *H = &tour_c()->c;
    rows_clear();
    if (which == MN_PLACES) {
        for (int i = 0; i < LEN(PLACES); i++) row(NULL, "%s", PLACES[i].name);
        c = choose(x, y, w, h, "Which place?");
        if (c >= 0) { menu = MN_NONE; tour_place(c); }
    } else if (which == MN_BEATS) {
        for (int i = 0; i < NBEATS; i++) { Row *r = row(STORY[i].goal, "%d  %s", i + 1, STORY[i].title); snprintf(r->r, sizeof r->r, "%s", i == H->story ? "you are here" : i < CHAPTER_TWO ? "Chapter 1" : "Chapter 2"); }
        c = choose(x, y, w, h, "Which part of the story?");
        if (c >= 0) { menu = MN_NONE; tour_beat(c); }
    } else if (which == MN_FOES) {
        for (int i = 0; i < NMOBS; i++) { row_v[nrows] = i; Row *r = row(NULL, "%s", MOBS[i].name); snprintf(r->r, sizeof r->r, "%sLevel %d", is_great(i) ? "Great  " : "", MOBS[i].l0); }
        c = choose(x, y, w, h, "Fight what?");
        if (c >= 0) { menu = MN_NONE; tour_fight(row_v[c]); }
    } else {
        enum { T_NEXT, T_PLACE, T_STORY, T_FIGHT, T_WIN, T_JOB, T_LEVEL, T_BODY, T_FRIENDS, T_RIDE, T_HOUR, T_SKY, T_SAFE, T_HEAL };
        int next = (tour.stop + 1) % LEN(STOPS), hour = 0, m = target >= FIRSTMOB && target < MAXENT && W.e[target].type == E_MOB && !W.e[target].dead ? target : -1;
        float bd = 9;
        for (int i = 0; i < LEN(HOURS); i++) { float d = fabsf(HOURS[i].h - W.daytime); if (d > 0.5f) d = 1 - d; if (d < bd) { bd = d; hour = i; } }
        Row *r = row("The whole game in order, one thing after the other.", "Next stop: %s", STOPS[next].name); snprintf(r->r, sizeof r->r, "%d of %d", next + 1, LEN(STOPS));
        row("Every waystone, shop and fishing water.", "Go to a place"); row("Any scene of either chapter, played from there on.", "Go to a story part"); row("Stands you in front of it, at a fair level.", "Fight something");
        r = row("One great blow ends it.", "Win this fight now"); r->off = m < 0;
        r = row("Left and right change it.", "Job"); snprintf(r->r, sizeof r->r, "< %s >", JOBS[H->job].name);
        r = row("For all jobs, with gear to match.", "Level"); if (tour.fit) snprintf(r->r, sizeof r->r, "< fits the place: %d >", tour.lvl); else snprintf(r->r, sizeof r->r, "< %d >", tour.lvl);
        r = row("Left and right change it.", "Body"); snprintf(r->r, sizeof r->r, "< %s >", H->style >= 3 ? "Man" : "Woman");
        r = row("Three of them, for great fights.", "Friends beside you"); snprintf(r->r, sizeof r->r, "< %s >", tour_friends() ? "Yes" : "No");
        r = row("Outdoors only.", "Getting about"); snprintf(r->r, sizeof r->r, "< %s >", mine()->fly ? "Flying" : mine()->ride ? "Riding" : "On foot");
        r = row("Left and right change it.", "Time of day"); snprintf(r->r, sizeof r->r, "< %s >", HOURS[hour].s);
        r = row("Left and right change it.", "Weather"); snprintf(r->r, sizeof r->r, "< %s >", SKIES[clampi(wx_force, -1, 3) + 1]);
        r = row("You and your friends never run out of health or magic.", "Can't be beaten"); snprintf(r->r, sizeof r->r, "< %s >", tour.safe ? "On" : "Off");
        row("Health, magic, focus, and every skill ready again.", "Heal and refill");
        c = choose(x, y, w, h, "Jump to");
        if (c >= T_JOB && c <= T_SAFE) step = 1;
        int at = c >= 0 ? c : sel;
        if (c == T_NEXT) { menu = MN_NONE; tour_stop(next); }
        else if (c == T_PLACE || c == T_STORY || c == T_FIGHT) { int beat = clampi(H->story, 0, NBEATS - 1); open_menu(c == T_PLACE ? MN_PLACES : c == T_STORY ? MN_BEATS : MN_FOES); if (menu == MN_BEATS) sel = beat; return; }
        else if (c == T_WIN) { menu = MN_NONE; hurt(tour_c()->ent, m, W.e[m].mhp * 9, EV_CRIT, 1); }
        else if (c == T_HEAL) tour_heal();
        else if (step && at >= T_JOB && at <= T_SAFE) {
            if (c < 0) snd_move();
            if (at == T_JOB) tour_job((H->job + step + NJOBS) % NJOBS);
            else if (at == T_LEVEL) { int l = (tour.fit ? 0 : tour.lvl) + step; if (l < 0) l = MAXLVL; if (l > MAXLVL) l = 0; tour.fit = !l; tour_level(l ? l : MAXLVL); }
            else if (at == T_BODY) { H->style = (u8)(H->style >= 3 ? H->style - 3 : H->style + 3); me.style = H->style; apply_char(tour_c()); tour_c()->changed = 1; }
            else if (at == T_FRIENDS) tour_hire(!tour_friends());
            else if (at == T_RIDE) { int s = (mine()->fly ? 2 : mine()->ride ? 1 : 0) + step; Ent *e = tour_e(); tour_heal(); e->hurt_at = -99; if (!indoors(my_zone)) { get_down(e); tour.at = now_s; tour.ride = s == 1 ? 1 : s == 2 || s < 0 ? 2 : 0; menu = MN_NONE; } else snd_no(); }
            else if (at == T_HOUR) tour_time(HOURS[(hour + step + LEN(HOURS)) % LEN(HOURS)].h);
            else if (at == T_SKY) { wx_force += step; if (wx_force > 3) wx_force = -1; if (wx_force < -1) wx_force = 3; }
            else tour.safe = !tour.safe;
        }
        if (c == -2) open_menu(MN_MAIN);
        return;
    }
    if (c == -2) open_menu(MN_TOUR);
}
#endif
