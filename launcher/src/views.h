/* ---------- Game list views: List (the classic list with art beside it), Grid
   (many covers at once) and Box art (a shelf of game boxes, the selected one
   in front). "ember/game_view" 0, 1 or 2; changed in a game's X menu or
   Settings > Library. (The shelf once showed cartridges: too few games have
   pictures of theirs, so it shows the boxes.) ----------

   Included into main.c (one program, one file of state), after the apps. */

/* (VIEW_* and game_view() are in main.c, beside the other setting names) */

/* -- many covers at once: a small cache. The pictures are read beside the
   drawing (picload.h); a couple per frame become textures here -- */
#define VA_N 48
static struct { char path[PATH_LEN]; int kind; SDL_Texture *t; int none; Uint32 used; int job; } va[VA_N];   /* kind 0 cover, 1 cartridge */
static unsigned va_gen;
static int va_loads;                    /* pictures made into textures this frame */
static int va_ahead;                    /* asking for pictures not on screen yet */

static void va_frame(void) {
    va_loads = 0;
    if (va_gen != ren_gen) {            /* the renderer was remade (after a game): textures went with it */
        for (int i = 0; i < VA_N; i++) pic_cancel(va[i].job);
        memset(va, 0, sizeof va);
        va_gen = ren_gen;
    }
}

/* a new media index (ember-media): games that had no picture may have one now */
static void va_forget_none(void) {
    for (int i = 0; i < VA_N; i++) if (va[i].path[0] && !va[i].t) { pic_cancel(va[i].job); memset(&va[i], 0, sizeof va[i]); }
}

/* the ROM's cover (kind 0) or a picture of its cartridge or disc (kind 1),
   NULL while it loads or when it has none (*none says which) */
static SDL_Texture *view_pic_of(const char *path, int sys, int kind, int *none) {
    int at = -1, slot = -1, old = 0;
    for (int i = 0; i < VA_N; i++) {
        if (va[i].path[0] && va[i].kind == kind && !strcmp(va[i].path, path)) { at = i; break; }
        if (slot < 0 && !va[i].path[0]) slot = i;
        if (va[i].used < va[old].used) old = i;
    }
    if (none) *none = 0;
    if (at >= 0) {
        va[at].used = SDL_GetTicks();
        if (va[at].t || va[at].none) { if (none) *none = va[at].none; return va[at].t; }
    }
    int room = va_loads < (G.held ? 1 : 2);            /* the rest next frame (one a frame while scrolling) */
    SDL_Surface *sf = NULL;
    if (at < 0) {
        at = slot >= 0 ? slot : old;
        if (va[at].t) SDL_DestroyTexture(va[at].t);
        pic_cancel(va[at].job);
        memset(&va[at], 0, sizeof va[at]);
        snprintf(va[at].path, sizeof va[at].path, "%s", path);
        va[at].kind = kind;
        va[at].used = SDL_GetTicks();
    }
    if (pic_start()) {
        int r = pic_take(va[at].job, va_ahead, room, &sf);
        if (r < 0) {
            const char *id = G.systems[sys].id;
            MEnt *m = kind ? media_get(sys, path) : NULL;
            if (kind && (!m || !m->f[MF_CART])) r = 1;     /* no such picture */
            else va[at].job = kind ? pic_ask(id, NULL, m->f[MF_CART], va_ahead) : pic_ask(id, path, art_media(id, path), va_ahead);
        }
        if (r <= 0) return NULL;
        va[at].job = 0;
    } else {                                           /* no thread: here and now */
        if (!room) return NULL;
        char p[PATH_LEN + 600];
        MEnt *m = kind ? media_get(sys, path) : NULL;
        if (kind == 0) sf = art_find(G.systems[sys].id, path, p, sizeof p) ? load_art_cached(p) : NULL;
        else if (m && m->f[MF_CART]) sf = load_art_cached(m->f[MF_CART]);
        if (!sf) va_loads++;                           /* looking for it took time too */
    }
    if (sf) {
        va[at].t = SDL_CreateTextureFromSurface(G.ren, sf);
        SDL_FreeSurface(sf);
        va_loads++;
    }
    va[at].none = !va[at].t;
    if (none) *none = va[at].none;
    return va[at].t;
}
static SDL_Texture *view_pic(int ri, int kind, int *none) { return view_pic_of(G.roms[ri].path, G.roms[ri].sys, kind, none); }
static SDL_Texture *view_art(int ri, int *none) { return view_pic(ri, 0, none); }


/* a picture filling a rectangle (the overflow cropped evenly) */
static void art_fill(SDL_Texture *t, int x, int y, int w, int h, float dim) {
    int tw, th;
    if (!t || SDL_QueryTexture(t, NULL, NULL, &tw, &th) != 0 || tw <= 0 || th <= 0 || w <= 0 || h <= 0) return;
    SDL_Rect src = {0, 0, tw, th};
    if ((double)tw / th > (double)w / h) { src.w = (int)((double)th * w / h); src.x = (tw - src.w) / 2; }
    else { src.h = (int)((double)tw * h / w); src.y = (th - src.h) / 2; }
    Uint8 m = (Uint8)(255 * dim);
    SDL_SetTextureColorMod(t, m, m, m);
    SDL_Rect d = {x, y, w, h};
    SDL_RenderCopy(G.ren, t, &src, &d);
    SDL_SetTextureColorMod(t, 255, 255, 255);
}

/* the favourite star (the theme's own picture when it has one) */
static void fav_star(int x, int y, int sz, Col c) {
    int custom = 0;
    SDL_Texture *st = tile_icon(MAX_SYSTEMS + T_FAV, "favorites", &custom);
    if (!st) return;
    SDL_SetTextureColorMod(st, custom ? 255 : c.r, custom ? 255 : c.g, custom ? 255 : c.b);
    SDL_SetTextureAlphaMod(st, 255);
    draw_art(st, x, y, sz, sz);
}

/* a cover on a cartridge's label: filling it when the shapes nearly match;
   otherwise all of it, centred, over a darkened, filled copy of itself (so
   nothing of the cover is cut off, and the label has no plain bars) */
static void art_label(SDL_Texture *t, int x, int y, int w, int h, float dim) {
    int tw, th;
    if (!t || SDL_QueryTexture(t, NULL, NULL, &tw, &th) != 0 || tw <= 0 || th <= 0 || w <= 0 || h <= 0) return;
    double at = (double)tw / th, al = (double)w / h;
    double kept = at < al ? at / al : al / at;           /* how much of the cover filling would keep */
    if (kept >= 0.88) { art_fill(t, x, y, w, h, dim); return; }
    art_fill(t, x, y, w, h, dim * 0.32f);
    double k = SDL_min((double)w / tw, (double)h / th);
    int dw = (int)(tw * k), dh = (int)(th * k);
    Uint8 m = (Uint8)(255 * dim);
    SDL_SetTextureColorMod(t, m, m, m);
    SDL_Rect d = {x + (w - dw) / 2, y + (h - dh) / 2, dw, dh};
    SDL_RenderCopy(G.ren, t, NULL, &d);
    SDL_SetTextureColorMod(t, 255, 255, 255);
}

static Col shade(Col c, float k) {
    return (Col){(Uint8)SDL_min(255, c.r * k), (Uint8)SDL_min(255, c.g * k), (Uint8)SDL_min(255, c.b * k), c.a};
}

static void soft_shadow(int x, int y, int w, int h, int rad) {
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill_round(x + 3, y + 6, w, h, rad, (Col){0, 0, 0, 70});
    fill_round(x + 1, y + 3, w, h, rad, (Col){0, 0, 0, 60});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
}

/* the label when a game has no picture: its name on a plain card */
static void blank_label(const char *title, int x, int y, int w, int h, float dim) {
    fill(x, y, w, h, shade(C_PANEL, dim * 1.15f));
    if (w < 60 || h < 40) return;
    TTF_Font *f = w > 150 ? G.f_med : G.f_small;
    int lh = w > 150 ? 30 : 22;
    draw_wrapped(f, title, x + 8, y + h / 2 - lh, w - 16, lh, 0, h / lh >= 3 ? 3 : 2, shade(C_TEXT, dim));
}

/* the game's box: its whole cover at its own shape, with a little depth */
static void draw_box_cover(SDL_Texture *t, int x, int y, int w, int h, float dim) {
    int tw, th;
    if (SDL_QueryTexture(t, NULL, NULL, &tw, &th) != 0 || tw <= 0 || th <= 0) return;
    double k = SDL_min((double)(w - 5) / tw, (double)h / th);
    int dw = (int)(tw * k), dh = (int)(th * k);
    int dx = x + (w - 5 - dw) / 2, dy = y + h - dh;
    soft_shadow(dx, dy, dw + 5, dh, 3);
    fill(dx + dw, dy + 3, 5, dh - 3, shade((Col){24, 24, 28, 255}, dim));     /* the box's side */
    art_fill(t, dx, dy, dw, dh, dim);
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill(dx, dy, dw, dh / 3, (Col){255, 255, 255, 12});                       /* a soft shine */
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
}

/* -- cartridge shapes, by console -- */
enum { CS_BOX, CS_GB, CS_GBA, CS_NES, CS_SNES, CS_N64, CS_SEGA, CS_DS, CS_DISC };
/* width / height of each shape */
static const float CART_ASPECT[] = {0.72f, 0.90f, 1.45f, 0.92f, 1.22f, 1.18f, 1.10f, 1.00f, 1.00f};

/* one cartridge drawn to fit (x, y, w, h), standing on the bottom edge;
   dim < 1 darkens it (the ones beside the selected game) */
static void draw_cart(int st, SDL_Texture *art, const char *title, int x, int y, int w, int h, float dim) {
    float a = CART_ASPECT[st];
    int cw = w, ch = (int)(w / a);
    if (ch > h) { ch = h; cw = (int)(h * a); }
    int cx = x + (w - cw) / 2, cy = y + h - ch;         /* bottom-aligned: they stand on the shelf */
    int rad = cw / 16 + 2;
    soft_shadow(cx, cy, cw, ch, rad);
    /* body colours: (light grey Game Boy and SNES, grey NES, charcoal GBA/N64/DS, black Sega) */
    Col body = st == CS_GB ? (Col){188, 186, 190, 255} : st == CS_SNES ? (Col){176, 176, 184, 255}
             : st == CS_NES ? (Col){128, 128, 132, 255} : st == CS_SEGA ? (Col){30, 30, 34, 255}
             : st == CS_DISC ? (Col){214, 220, 228, 255} : (Col){66, 66, 74, 255};
    body = shade(body, dim);
    Col edge = shade(body, st == CS_SEGA ? 1.9f : 0.72f);
    int lx, ly, lw, lh;                                  /* the label */
    switch (st) {
    case CS_GB:
        fill_round(cx, cy, cw, ch, rad, body);
        fill(cx + cw - rad * 2, cy, rad * 2, rad, body);             /* square top-right corner, as on the real thing */
        for (int i = 0; i < 3; i++) fill(cx + cw / 6, cy + ch * 3 / 100 + i * (ch / 40 + 2), cw * 2 / 3, SDL_max(1, ch / 80), edge);
        lx = cx + cw * 12 / 100; ly = cy + ch * 16 / 100; lw = cw * 76 / 100; lh = ch * 58 / 100;
        break;
    case CS_GBA:
        fill_round(cx, cy, cw, ch, rad, body);
        fill(cx + cw / 8, cy, cw * 3 / 4, SDL_max(2, ch / 14), shade(body, 0.8f));   /* the step along the top */
        lx = cx + cw * 10 / 100; ly = cy + ch * 18 / 100; lw = cw * 80 / 100; lh = ch * 66 / 100;
        break;
    case CS_NES:
        fill_round(cx, cy, cw, ch, rad / 2, body);
        for (int i = 0; i < 5; i++) fill(cx + cw / 8, cy + ch * 70 / 100 + i * (ch / 22), cw * 3 / 4, SDL_max(1, ch / 70), edge);
        lx = cx + cw * 9 / 100; ly = cy + ch * 7 / 100; lw = cw * 82 / 100; lh = ch * 56 / 100;
        break;
    case CS_SNES:
        fill_round(cx, cy, cw, ch, rad * 3, body);
        fill(cx, cy + ch / 2, cw, ch / 2, body);                      /* rounded on top only */
        fill(cx, cy + ch * 40 / 100, cw / 22 + 1, ch / 5, edge);      /* the grips at the sides */
        fill(cx + cw - cw / 22 - 1, cy + ch * 40 / 100, cw / 22 + 1, ch / 5, edge);
        lx = cx + cw * 15 / 100; ly = cy + ch * 14 / 100; lw = cw * 70 / 100; lh = ch * 56 / 100;
        break;
    case CS_N64:
        fill_round(cx, cy, cw, ch, rad * 3, body);
        fill(cx, cy + ch / 2, cw, ch / 2, body);
        for (int i = 0; i < 6; i++) fill(cx + cw / 7 + i * (cw * 5 / 7) / 6 + cw / 24, cy + ch * 78 / 100, SDL_max(1, cw / 60), ch / 7, edge);
        lx = cx + cw * 13 / 100; ly = cy + ch * 10 / 100; lw = cw * 74 / 100; lh = ch * 60 / 100;
        break;
    case CS_SEGA:
        fill_round(cx, cy, cw, ch, rad, body);
        for (int i = 0; i < 3; i++) fill(cx + cw / 6, cy + ch * 88 / 100 + i * (ch / 40 + 1), cw * 2 / 3, 1, edge);
        lx = cx + cw * 8 / 100; ly = cy + ch * 8 / 100; lw = cw * 84 / 100; lh = ch * 74 / 100;
        break;
    case CS_DS:
        fill_round(cx, cy, cw, ch, rad, body);
        fill(cx + cw * 85 / 100, cy + ch / 10, cw / 30 + 1, ch / 6, edge);
        lx = cx + cw * 10 / 100; ly = cy + ch * 10 / 100; lw = cw * 72 / 100; lh = ch * 78 / 100;
        break;
    case CS_DISC: {
        /* a jewel case: a dark spine on the left, the cover behind clear plastic */
        fill_round(cx, cy, cw, ch, rad / 2, body);
        fill(cx + 2, cy + 2, cw / 11, ch - 4, shade((Col){40, 42, 48, 255}, dim));
        lx = cx + cw / 11 + 4; ly = cy + 3; lw = cw - cw / 11 - 7; lh = ch - 6;
        break;
    }
    default:
        /* a game box: the cover itself, with a little depth on the right */
        fill(cx + cw - 2, cy + 3, 5, ch - 3, shade((Col){20, 20, 24, 255}, dim));
        lx = cx; ly = cy; lw = cw - 2; lh = ch;
        break;
    }
    if (art) art_label(art, lx, ly, lw, lh, dim);
    else blank_label(title, lx, ly, lw, lh, dim);
    if (st == CS_DISC || st == CS_BOX) {
        /* a soft shine across the top (plastic or a glossy box) */
        SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
        fill(lx, ly, lw, lh / 3, (Col){255, 255, 255, (Uint8)(st == CS_DISC ? 26 : 14)});
        SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    } else {
        /* the label's edge */
        SDL_SetRenderDrawColor(G.ren, edge.r, edge.g, edge.b, 255);
        SDL_Rect lr = {lx - 1, ly - 1, lw + 2, lh + 2};
        SDL_RenderDrawRect(G.ren, &lr);
    }
}

/* the selected game's name and what it is, centred */
static void view_caption(int y) {
    if (!G.nroms) return;
    Rom *r = &G.roms[G.game_sel];
    char line[300];
    snprintf(line, sizeof line, "%s", r->label);
    int w = draw_text(G.f_med, line, SCREEN_W / 2, y, C_TEXT, 1, SCREEN_W - 80);
    if (r->fav) fav_star(SCREEN_W / 2 - w / 2 - 28, y + 3, 22, C_ACCENT2);
    MEnt *m = media_get(r->sys, r->path);
    char sub[200];
    int n = snprintf(sub, sizeof sub, "%s", G.systems[r->sys].name);
    if (m && m->f[MF_YEAR] && n < (int)sizeof sub) n += snprintf(sub + n, sizeof sub - n, "  \xC2\xB7  %.4s", m->f[MF_YEAR]);
    if (m && m->f[MF_GENRE] && n < (int)sizeof sub) n += snprintf(sub + n, sizeof sub - n, "  \xC2\xB7  %s", m->f[MF_GENRE]);
    if (r->players > 1 && n < (int)sizeof sub) snprintf(sub + n, sizeof sub - n, "  \xC2\xB7  %d players", r->players);
    draw_text(G.f_small, sub, SCREEN_W / 2, y + 32, C_DIM, 1, SCREEN_W - 40);
}

/* the grid's caption: name and console on one line, to leave the covers room */
static void view_caption_line(int y) {
    if (!G.nroms) return;
    Rom *r = &G.roms[G.game_sel];
    char line[340];
    snprintf(line, sizeof line, "%s  \xC2\xB7  %s", r->label, G.systems[r->sys].name);
    draw_text(G.f_med, line, SCREEN_W / 2, y, C_TEXT, 1, SCREEN_W - 40);
}

/* -- Box art: a grid of covers -- */
#define GRID_COLS 4
#define GRID_ROWS 2
/* -- the chosen game's video, once it has stayed chosen for 3 s (the list
   view starts its own sooner, beside the list) -- */
#define VIEW_VIDEO_MS 3000
static SDL_Texture *view_video(void) {
    if (!G.nroms || G.game_sel < 0 || G.game_sel >= G.nroms) return NULL;
    Rom *r = &G.roms[G.game_sel];
    return preview_for_after(r->sys, r->path, VIEW_VIDEO_MS);
}

/* the video fitted into (x, y, w, h), standing on its bottom edge, in a
   frame of the theme's colour */
static void draw_view_video(SDL_Texture *v, int x, int y, int w, int h) {
    int tw, th;
    if (SDL_QueryTexture(v, NULL, NULL, &tw, &th) != 0 || tw <= 0 || th <= 0) return;
    double k = SDL_min((double)w / tw, (double)h / th);
    int dw = (int)(tw * k), dh = (int)(th * k);
    int dx = x + (w - dw) / 2, dy = y + h - dh;
    soft_shadow(dx, dy, dw, dh, 8);
    fill_round(dx - 5, dy - 5, dw + 10, dh + 10, 10, C_ACCENT);
    SDL_Rect d = {dx, dy, dw, dh};
    SDL_RenderCopy(G.ren, v, NULL, &d);
}

static void draw_grid(void) {
    int top = G.game_top - G.game_top % GRID_COLS;
    int sel_row = G.game_sel / GRID_COLS;
    if (sel_row < top / GRID_COLS) top = sel_row * GRID_COLS;
    if (sel_row >= top / GRID_COLS + GRID_ROWS) top = (sel_row - GRID_ROWS + 1) * GRID_COLS;
    if (top < 0) top = 0;
    G.game_top = top;
    int gx = 12, gy = 52, cw = (SCREEN_W - 2 * gx) / GRID_COLS, ch = 182;
    int sel_cx = 0, sel_by = 0;                   /* the chosen cell: its middle and bottom */
    for (int k = 0; k < GRID_COLS * GRID_ROWS && top + k < G.nroms; k++) {
        int i = top + k, col = k % GRID_COLS, row = k / GRID_COLS;
        int x = gx + col * cw, y = gy + row * ch, sel = i == G.game_sel;
        hot_add(x, y, cw, ch, i, G.game_sel, A_RIGHT, A_LEFT, 0);
        int px = x + 6, py = y + 5, pw = cw - 12, ph = ch - 10;
        int none = 0;
        SDL_Texture *t = view_art(i, &none);
        int sx = px, sy = py, sw = pw;            /* where the cover ends up (for the star) */
        if (t) {
            /* the whole cover, at its own shape */
            int tw, th;
            SDL_QueryTexture(t, NULL, NULL, &tw, &th);
            double k2 = SDL_min((double)pw / tw, (double)ph / th);
            int dw = (int)(tw * k2), dh = (int)(th * k2);
            int dx = px + (pw - dw) / 2, dy = py + ph - dh;
            if (sel) fill_round(dx - 5, dy - 5, dw + 10, dh + 10, 10, C_ACCENT);    /* the outline hugs the cover */
            else soft_shadow(dx, dy, dw, dh, 4);
            art_fill(t, dx, dy, dw, dh, sel ? 1.0f : 0.86f);
            sx = dx; sy = dy; sw = dw;
        } else {
            char lab[256];
            snprintf(lab, sizeof lab, "%s", G.roms[i].label);
            if (sel) fill_round(px - 5, py - 5, pw + 10, ph + 10, 12, C_ACCENT);
            else soft_shadow(px, py, pw, ph, 8);
            blank_label(none ? lab : "", px, py, pw, ph, sel ? 1.0f : 0.86f);
        }
        if (G.roms[i].fav) fav_star(sx + sw - 26, sy + 4, 22, C_ACCENT2);
        if (sel) { sel_cx = x + cw / 2; sel_by = y + ch; }
    }
    /* the rows above and below, so they are there when you move */
    va_ahead = 1;
    for (int c = 0; c < GRID_COLS; c++) {
        if (top + GRID_COLS * GRID_ROWS + c < G.nroms) view_art(top + GRID_COLS * GRID_ROWS + c, NULL);
        if (top - GRID_COLS + c >= 0) view_art(top - GRID_COLS + c, NULL);
    }
    va_ahead = 0;
    /* the video: a bigger window over the chosen cover, kept on screen */
    SDL_Texture *vid = sel_cx ? view_video() : NULL;
    if (vid) {
        int vw = 336, vh = 252;
        int vx = sel_cx - vw / 2, vy = sel_by - vh - 4;
        if (vx < 8) vx = 8;
        if (vx + vw > SCREEN_W - 8) vx = SCREEN_W - 8 - vw;
        if (vy < 54) vy = 54;
        draw_view_video(vid, vx, vy, vw, vh);
    }
    if (G.nroms > GRID_COLS * GRID_ROWS) {
        int rows = (G.nroms + GRID_COLS - 1) / GRID_COLS, track = GRID_ROWS * ch - 10;
        int bar = SDL_max(20, track * GRID_ROWS / rows);
        int by = gy + (track - bar) * sel_row / SDL_max(1, rows - 1);
        fill_round(SCREEN_W - 8, gy, 4, track, 2, C_PANEL);
        fill_round(SCREEN_W - 8, by, 4, bar, 2, C_ACCENT2);
    }
    view_caption_line(gy + GRID_ROWS * ch + 2);
}

/* -- Box art: a shelf of boxes that slides, the selected game in front -- */
static float shelf_pos = -1;
static Uint32 shelf_last;
static const void *shelf_key;
static void draw_shelf(void) {
    if (shelf_key != (const void *)G.roms || shelf_pos < 0 || fabsf(shelf_pos - G.game_sel) > 8) {
        shelf_pos = (float)G.game_sel;
        shelf_last = 0;
    }
    shelf_key = (const void *)G.roms;
    shelf_pos = glide(shelf_pos, (float)G.game_sel, &shelf_last);
    int floor_y = 338;                          /* where they stand */
    int front_x = 0, front_w = 0, front_h = 0;  /* the chosen box, once it is in front */
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill_round(24, floor_y + 2, SCREEN_W - 48, 10, 5, (Col){0, 0, 0, 60});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    fill_round(30, floor_y, SCREEN_W - 60, 6, 3, C_PANEL);
    /* far ones first, so the nearer ones cover them */
    int first = (int)floorf(shelf_pos) - 3, last = (int)ceilf(shelf_pos) + 3;
    int order[8], n = 0;
    for (int d = 3; d >= 0; d--) {
        int a = (int)lroundf(shelf_pos) - d, b = (int)lroundf(shelf_pos) + d;
        if (a >= first && a <= last && a >= 0 && a < G.nroms) order[n++] = a;
        if (d && b >= first && b <= last && b >= 0 && b < G.nroms) order[n++] = b;
    }
    for (int k = 0; k < n; k++) {
        int i = order[k];
        float off = i - shelf_pos, ad = fabsf(off);
        float sc = ad < 1 ? 1.0f - 0.42f * ad : ad < 2 ? 0.58f - 0.14f * (ad - 1) : 0.44f - 0.1f * (ad - 2);
        float dim = ad < 1 ? 1.0f - 0.35f * ad : 0.65f - 0.12f * (ad - 1);
        float x_off = off < 0 ? -1 : 1;
        float dist = ad < 1 ? 210 * ad : ad < 2 ? 210 + 125 * (ad - 1) : 335 + 95 * (ad - 2);
        int bw = (int)(280 * sc), bh = (int)(262 * sc);
        int cx = SCREEN_W / 2 + (int)(x_off * dist) - bw / 2;
        Rom *r = &G.roms[i];
        SDL_Texture *t = view_art(i, NULL);
        hot_add(cx, floor_y - bh, bw, bh, i, G.game_sel, A_RIGHT, A_LEFT, 0);
        /* the game's box; without a picture, a plain box with its name */
        if (t) draw_box_cover(t, cx, floor_y - bh, bw, bh, dim);
        else draw_cart(CS_BOX, NULL, r->label, cx, floor_y - bh, bw, bh, dim);
        if (i == G.game_sel && ad < 0.05f) { front_x = cx; front_w = bw; front_h = bh; }
    }
    va_ahead = 1;                                /* the next ones, so they are there when you move */
    for (int d = 4; d <= 6; d++) {
        if (G.game_sel + d < G.nroms) view_art(G.game_sel + d, NULL);
        if (G.game_sel - d >= 0) view_art(G.game_sel - d, NULL);
    }
    va_ahead = 0;
    /* the video, in front of the chosen box once the shelf has stopped */
    SDL_Texture *vid = front_w ? view_video() : NULL;
    if (vid) draw_view_video(vid, front_x - 30, floor_y - front_h, front_w + 60, front_h);
    view_caption(floor_y + 22);
}

static void draw_games_view(void) {
    va_frame();
    if (game_view() == VIEW_GRID) draw_grid();
    else draw_shelf();
}

/* moving around: the grid by rows and columns, the shelf one at a time */
static void games_view_move(enum Action a) {
    int v = game_view(), n = G.nroms, s = G.game_sel;
    if (!n) return;
    if (v == VIEW_GRID) {
        if (a == A_LEFT) s--;
        if (a == A_RIGHT) s++;
        if (a == A_UP) s -= GRID_COLS;
        if (a == A_DOWN) s += GRID_COLS;
        if (a == A_PGUP) s -= GRID_COLS * GRID_ROWS;
        if (a == A_PGDN) s += GRID_COLS * GRID_ROWS;
    } else {
        if (a == A_LEFT || a == A_UP) s--;
        if (a == A_RIGHT || a == A_DOWN) s++;
        if (a == A_PGUP) s -= 10;
        if (a == A_PGDN) s += 10;
    }
    if (s < 0) s = 0;
    if (s > n - 1) s = n - 1;
    G.game_sel = s;
}
