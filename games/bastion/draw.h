/* draw.h - what Bastion looks like: its models, the island (drawn once, kept
 * as a picture), the moving things and the screens. Part of main.c. */

/* ---------- materials and models ---------- */
static int M_STONE, M_DARK, M_WOOD, M_METAL, M_GOLD, M_LEAF, M_LEAF2, M_LAMP, M_PORTAL, M_CITADEL, M_WHITE, M_FROZEN, M_DISH, M_TW[T_N], M_TG[T_N], M_EN[E_KINDS], M_EE[E_KINDS];
static Mesh tower_mesh[T_N][3], enemy_mesh[E_KINDS], scen_mesh[NSCEN], portal_mesh, citadel_mesh;
static const Lin WHITE = {1, 1, 1}, NONE = {0, 0, 0};

static void make_materials(void) {
    M_STONE = mat_add(lmix(pal[MUTED], pal[FG], 0.25f), 0.12f, NONE, 0);
    M_DARK = mat_add(lmix(pal[MUTED], pal[BG], 0.45f), 0.15f, NONE, 0);
    M_WOOD = mat_add(lmix(pal[ORANGE], pal[BG], 0.52f), 0.05f, NONE, 0);
    M_METAL = mat_add(lmix(pal[FG], pal[MUTED], 0.35f), 0.65f, NONE, 0);
    M_GOLD = mat_add(pal[YELLOW], 0.55f, pal[YELLOW], 0.22f);
    M_LEAF = mat_add(lmix(pal[GREEN], pal[BG], 0.48f), 0, NONE, 0);
    M_LEAF2 = mat_add(lmix(pal[CYAN], pal[GREEN], 0.55f), 0, NONE, 0);
    M_LAMP = mat_add(pal[YELLOW], 0, pal[YELLOW], 1.25f);
    M_PORTAL = mat_add(pal[RED], 0, pal[RED], 1.1f);
    M_CITADEL = mat_add(pal[ACCENT], 0.2f, pal[ACCENT], 1.1f);
    M_WHITE = mat_add(WHITE, 0, NONE, 0);
    mat_list[M_WHITE].unlit = 1;
    M_FROZEN = mat_add(lmix(pal[CYAN], WHITE, 0.25f), 0, pal[CYAN], 0.55f);
    M_DISH = mat_add(pal[YELLOW], 0.3f, pal[YELLOW], 0.25f);
    for (int i = 0; i < T_N; i++) {
        Lin c = pal[TD[i].col];
        M_TW[i] = mat_add(c, 0.25f, c, 0.28f);
        M_TG[i] = mat_add(lmix(c, WHITE, 0.22f), 0.15f, c, 0.95f);
    }
    for (int i = 0; i < E_KINDS; i++) {
        Lin c = pal[ED[i].col];
        int b = IS_BOSS(i);
        M_EN[i] = mat_add(b ? lmix(c, pal[BG], 0.12f) : c, b ? 0.38f : 0.2f, c, b ? 0.34f : 0.2f);
        M_EE[i] = mat_add(lmix(c, WHITE, b ? 0.3f : 0.55f), 0, c, 1.2f);
    }
}
/* place the next shape: material, position, turn */
static void at(int mat, float x, float y, float z, float rx, float ry, float rz) { mb_mat = mat; mb_x = xf_mul(xf_move(x, y, z), xf_rot(rx, ry, rz)); }
static void pos(int mat, float x, float y, float z) { at(mat, x, y, z, 0, 0, 0); }

static void make_tower(int type, int level) {
    int l = level - 1, A = M_TW[type], G = M_TG[type];
    mesh_begin(&tower_mesh[type][l]);
    pos(M_DARK, 0, 0.12f, 0); m_box(1.48f, 0.24f, 1.48f);
    for (int i = 0; i < level; i++) { pos(M_GOLD, (i - l / 2.0f) * 0.28f, 0.28f, 0.68f); m_box(0.2f, 0.14f, 0.12f); }
    float my = muzzle_of(type, level);
    switch (type) {
    case T_ARROW: {
        float h = 1.2f + l * 0.24f, ty = 0.24f + h + 0.24f;
        pos(M_STONE, 0, 0.24f + h / 2, 0); m_cyl(0.42f, 0.56f, h, 8);
        pos(A, 0, 0.24f + h + 0.1f, 0); m_cyl(0.56f, 0.48f, 0.22f, 8);
        if (level >= 2) { at(M_GOLD, 0, 0.24f + h * 0.65f, 0, PI / 2, 0, 0); m_torus(0.49f, 0.045f, 14); }
        mb_part = P_TURRET;                     /* turned about the tower's axis */
        pos(M_WOOD, 0, ty, 0); m_box(0.36f, 0.24f, 0.76f);
        pos(A, 0, ty + 0.04f, 0.24f); m_box(1.05f + level * 0.1f, 0.09f, 0.12f);
        at(G, 0, ty + 0.08f, 0.5f, PI / 2, 0, 0); m_cone(0.12f, 0.36f, 4);
        if (level >= 2) { pos(A, 0, ty + 0.16f, 0.12f); m_box((1.05f + level * 0.1f) * 0.85f, 0.09f, 0.12f); }
        if (level == 3) { pos(G, 0, ty + 0.44f, -0.1f); m_octa(0.18f); }
        break; }
    case T_MORTAR: {
        float s = 0.95f + l * 0.12f;
        static const float barrel[6][2] = {{0.24f, 0}, {0.34f, 0.15f}, {0.30f, 0.82f}, {0.36f, 0.92f}, {0.24f, 0.94f}, {0.20f, 0.2f}};
        pos(M_STONE, 0, 0.56f, 0); m_cyl(0.66f, 0.76f, 0.68f, 8);
        at(A, 0, 0.88f, 0, PI / 2, 0, 0); m_torus(0.66f, 0.06f, 16);
        mb_part = P_TURRET;
        pos(M_DARK, 0, 1.11f, 0); m_box(0.68f, 0.34f, 0.62f);
        Xf b = xf_mul(xf_move(0, 1.2f, 0.05f), xf_rot(PI / 4.2f, 0, 0));
        mb_mat = M_METAL; mb_x = xf_mul(b, xf_scale(s, s, s)); m_lathe(barrel, 6, 10, 0);
        mb_mat = G; mb_x = xf_mul(b, xf_mul(xf_move(0, 0.9f * s, 0), xf_rot(PI / 2, 0, 0))); m_torus(0.32f * s, 0.055f, 12);
        if (level >= 2) for (int k = -1; k <= 1; k += 2) { pos(A, k * 0.42f, 1.22f, 0.05f); m_box(0.1f, 0.46f, 0.55f); }
        if (level == 3) { at(M_GOLD, 0, 1.0f, 0, PI / 2, 0, 0); m_torus(0.46f, 0.05f, 14); }
        break; }
    case T_FROST: {
        static const float ped[6][2] = {{0.68f, 0}, {0.66f, 0.2f}, {0.50f, 0.34f}, {0.42f, 0.85f}, {0.52f, 0.98f}, {0.34f, 1.05f}};
        float r = 0.38f + l * 0.06f;
        pos(M_STONE, 0, 0.22f, 0); m_lathe(ped, 6, 8, 1);
        mb_part = P_SPIN;                       /* round its own middle: built about 0 */
        mb_mat = G; mb_x = xf_scale(0.85f, 1.55f, 0.85f); m_octa(r);
        at(A, 0, 0, 0, PI / 2.6f, 0, 0); m_torus(0.56f, 0.045f, 16);
        if (level >= 2) { at(M_GOLD, 0, 0, 0, -PI / 2.6f, 0, PI / 4); m_torus(0.68f, 0.04f, 16); }
        if (level == 3) for (int i = 0; i < 3; i++) { float a = i * 2 * PI / 3; pos(G, cosf(a) * 0.65f, 0, sinf(a) * 0.65f); m_octa(0.14f); }
        break; }
    case T_TESLA: {
        float h = 1.25f + l * 0.22f;
        int coils = 2 + level;
        pos(M_DARK, 0, 0.48f, 0); m_cyl(0.54f, 0.66f, 0.5f, 8);
        pos(M_METAL, 0, 0.72f + h / 2, 0); m_cyl(0.13f, 0.2f, h, 6);
        for (int i = 0; i < coils; i++) {
            float t = i / (float)(coils - 1);
            at(i % 2 ? M_GOLD : A, 0, 0.92f + t * (h - 0.35f), 0, PI / 2, 0, 0); m_torus(0.46f - t * 0.16f, 0.055f, 12);
        }
        mb_part = P_SPIN;
        pos(G, 0, 0, 0); m_ico(0.28f + l * 0.04f, 1);
        break; }
    case T_PRISM: {
        static const float cup[7][2] = {{0.55f, 0}, {0.52f, 0.25f}, {0.32f, 0.55f}, {0.26f, 1.05f}, {0.50f, 1.48f}, {0.42f, 1.54f}, {0.22f, 1.2f}};
        pos(M_STONE, 0, 0.22f, 0); m_lathe(cup, 7, 8, 0);
        for (int i = 0; i < 3; i++) {
            float a = i * 2 * PI / 3;
            at(level == 3 ? M_GOLD : A, cosf(a) * 0.46f, 1.75f + level * 0.05f, sinf(a) * 0.46f, 0, -a, -0.25f); m_box(0.12f, 0.56f + level * 0.1f, 0.16f);
        }
        mb_part = P_SPIN;
        mb_mat = G; mb_x = xf_scale(1, 1.2f, 1); m_octa(0.32f + l * 0.05f);
        pos(A, 0, 0, 0); m_torus(0.46f, 0.04f, 16);
        break; }
    case T_BEACON: {
        float h = 1.15f + l * 0.24f;
        pos(M_STONE, 0, 0.24f + h / 2, 0); m_cyl(0.24f, 0.46f, h, 8);
        for (int i = 0; i < level; i++) { at(A, 0, 0.6f + i * 0.34f, 0, PI / 2, 0, 0); m_torus(0.44f - i * 0.06f, 0.045f, 14); }
        mb_part = P_SPIN;
        at(M_DISH, 0, 0, 0, PI * 0.72f, 0, 0); mb_two = 1;
        float dish[2][2] = {{0.56f + l * 0.08f, -0.17f}, {0, 0.17f}}; m_lathe(dish, 2, 10, 0);
        mb_two = 0;
        pos(G, 0, 0, 0); m_octa(0.22f + l * 0.04f);
        at(G, 0, 0, 0, PI / 2, 0, 0); m_torus(0.52f, 0.04f, 16);
        break; }
    case T_AMP: {
        int fins = 3 + level;
        pos(M_DARK, 0, 0.48f, 0); m_cyl(0.6f, 0.72f, 0.48f, 6);
        mb_part = P_SPIN;                       /* the fins too: they stand round the core */
        for (int i = 0; i < fins; i++) {
            float a = i * 2 * PI / fins;
            at(M_STONE, cosf(a) * 0.46f, 1.15f + level * 0.06f - my, sinf(a) * 0.46f, 0, -a, 0); m_box(0.14f, 1.15f + level * 0.16f, 0.28f);
        }
        pos(G, 0, 0, 0); m_ico(0.36f + l * 0.05f, 0);
        at(A, 0, 0, 0, PI / 3, 0, 0); m_torus(0.58f, 0.05f, 14);
        if (level >= 2) { at(M_GOLD, 0, 0, 0, -PI / 3, 0, PI / 3); m_torus(0.68f, 0.045f, 14); }
        break; }
    case T_LAB: {
        static const float dome[5][2] = {{0.62f, -0.06f}, {0.6f, 0.16f}, {0.47f, 0.40f}, {0.26f, 0.56f}, {0, 0.62f}};
        pos(M_STONE, 0, 0.6f, 0); m_cyl(0.62f, 0.72f, 0.72f, 8);
        pos(M_METAL, 0, 0.96f, 0); m_lathe(dome, 5, 10, 0);
        mb_part = P_SPIN;
        pos(M_TG[T_FROST], 0, 0, 0); m_ico(0.26f + l * 0.04f, 1);
        at(M_GOLD, 0, 0, 0, PI / 2.5f, 0, 0); m_torus(0.5f, 0.04f, 16);
        at(M_TG[T_FROST], 0, 0, 0, 0, PI / 2, 0); m_torus(0.42f, 0.035f, 14);
        if (level >= 2) { at(M_TG[T_ARROW], 0, 0, 0, -PI / 3, 0, 0); m_torus(0.62f, 0.035f, 16); }
        break; }
    }
    mesh_end();
}
static void make_enemy(int k) {
    int B = M_EN[k], E = M_EE[k];
    mesh_begin(&enemy_mesh[k]);
    mb_part = P_SPIN;                           /* it all turns with the road */
#define BODY(x) do { mb_skin = 1; x; mb_skin = 0; } while (0)
    if (IS_BOSS(k)) {
        at(E, 0, 0.25f, 0, PI / 2, 0, 0); m_torus(1.08f, 0.075f, 20);
        pos(B, 0, 0.82f, 0); BODY(m_cyl(0.62f, 0.78f, 1.32f, 6));
        pos(M_DARK, 0, 1.66f, 0); BODY(m_box(0.64f, 0.48f, 0.64f));
        pos(E, 0, 1.68f, 0.3f); m_box(0.56f, 0.14f, 0.18f);
        for (int s = -1; s <= 1; s += 2) {
            pos(B, s * 0.72f, 1.28f, 0); BODY(m_ico(0.36f, 0));
            at(M_GOLD, s * 0.28f, 2.08f, 0, 0, 0, -s * 0.14f); m_cone(0.11f, 0.48f, 5);
        }
    } else if (k == E_SCOUT) {
        at(B, 0, 0.56f, 0, PI / 2, 0, 0); BODY(m_cone(0.34f, 0.92f, 4));
        pos(E, 0, 0.56f, -0.1f); m_box(0.95f, 0.08f, 0.28f);
    } else if (k == E_GRUNT) {
        pos(B, 0, 0.52f, 0); BODY(m_box(0.62f, 0.76f, 0.56f));
        pos(M_DARK, 0, 1.04f, 0); BODY(m_box(0.46f, 0.34f, 0.46f));
        pos(E, 0, 1.04f, 0.22f); m_box(0.38f, 0.1f, 0.1f);
    } else if (k == E_BRUTE) {
        pos(B, 0, 0.6f, 0); BODY(m_box(0.92f, 0.92f, 0.84f));
        pos(M_METAL, 0, 0.62f, 0.5f); BODY(m_box(0.98f, 0.78f, 0.16f));
        pos(E, 0, 1.12f, 0.22f); m_box(0.48f, 0.18f, 0.2f);
    } else {
        mb_mat = B; mb_x = xf_mul(xf_move(0, 0.92f, 0), xf_scale(0.9f, 1.35f, 0.9f)); BODY(m_octa(0.38f));
        at(E, 0, 0.92f, 0, PI / 2.4f, 0, 0); m_torus(0.52f, 0.05f, 14);
    }
    mesh_end();
}
static void make_scenery(int i) {
    int seed = SCENERY[i].c * 17 + SCENERY[i].r * 31;
    float s = 0.85f + (seed % 30) / 100.0f;
    mesh_begin(&scen_mesh[i]);
    if (SCENERY[i].kind == 't') {
        int leaf = seed % 2 ? M_LEAF2 : M_LEAF;
        pos(M_WOOD, 0, 0.27f, 0); m_cyl(0.11f, 0.16f, 0.55f, 6);
        pos(leaf, 0, 0.85f * s, 0); m_cone(0.62f * s, 1.05f * s, 7);
        pos(leaf, 0, 1.42f * s, 0); m_cone(0.45f * s, 0.85f * s, 7);
        if (seed % 3 == 0) { pos(M_LEAF, 0.42f, 0.44f, -0.35f); m_cone(0.32f, 0.72f, 5); }
    } else if (SCENERY[i].kind == 'r') {
        mb_mat = M_STONE; mb_x = xf_mul(xf_move(-0.1f, 0.22f, 0.05f), xf_mul(xf_rot(0.2f, seed, 0.1f), xf_scale(1.2f, 0.72f, 1))); m_ico(0.48f * s, 0);
        mb_mat = M_DARK; mb_x = xf_mul(xf_move(0.34f, 0.14f, -0.2f), xf_scale(1.1f, 0.65f, 1.2f)); m_ico(0.28f * s, 0);
    } else {
        pos(M_DARK, 0, 0.44f, 0); m_cyl(0.08f, 0.14f, 0.88f, 6);
        pos(M_LAMP, 0, 1.02f, 0); m_octa(0.18f);
        pos(M_STONE, 0, 1.22f, 0); m_cone(0.26f, 0.2f, 6);
    }
    mesh_end();
}
static void make_landmarks(void) {
    mesh_begin(&portal_mesh);
    pos(M_DARK, 0, 0.15f, 0); m_cyl(0.88f, 1.02f, 0.3f, 8);
    pos(M_STONE, 0, 1.15f, -0.72f); m_box(0.28f, 2.1f, 0.34f);
    pos(M_STONE, 0, 1.15f, 0.72f); m_box(0.28f, 2.1f, 0.34f);
    pos(M_STONE, 0, 2.25f, 0); m_box(0.36f, 0.32f, 1.85f);
    mb_part = P_SPIN;
    at(M_PORTAL, 0, 0, 0, 0, PI / 2, 0); m_torus(0.62f, 0.07f, 20);
    at(M_GOLD, 0, 0, 0, 0, PI / 2, 0); m_torus(0.42f, 0.05f, 16);
    mb_part = P_TURRET;
    pos(M_PORTAL, 0, 0, 0); m_octa(0.26f);
    mesh_end();
    mesh_begin(&citadel_mesh);
    pos(M_STONE, 0, 0.22f, 0); m_cyl(1.05f, 1.22f, 0.45f, 8);
    pos(M_STONE, 0, 1.15f, 0); m_cyl(0.76f, 0.9f, 1.45f, 8);
    for (int i = 0; i < 4; i++) {
        float a = i * PI / 2 + PI / 4, x = cosf(a) * 0.72f, z = sinf(a) * 0.72f;
        pos(M_DARK, x, 1.1f, z); m_cyl(0.22f, 0.25f, 1.9f, 6);
        pos(M_GOLD, x, 2.25f, z); m_cone(0.28f, 0.45f, 6);
    }
    mb_part = P_TURRET;
    mb_mat = M_CITADEL; mb_x = xf_scale(0.85f, 1.45f, 0.85f); m_octa(0.46f);
    mb_part = P_SPIN;
    at(M_CITADEL, 0, 0, 0, PI / 2.4f, 0, 0); m_torus(0.74f, 0.055f, 20);
    mesh_end();
}

/* ---------- the picture the scene is drawn into: twice the size, for smooth edges ---------- */
#define SS 2
static SDL_Texture *tex_scene, *tex_island, *tex_icon[T_N];
static int sw, sh, ss;

/* the original's view, as large as fits between the figures at the top and the
   tower cards, and to the right: the details of a tower go in the free corner on the left */
static void fit_camera(void) {
    const V3 dir = vnorm(v3(0.84f, 1.02f, 0.84f)), target = v3(0, -0.15f, 0.4f);
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    cam_look(vadd(target, vmul(dir, 78)), target);
    cam.ortho = 0; cam.k = 1; cam.cx = cam.cy = 0;
    for (int c = 0; c < 8; c++) {
        SDL_FPoint p = project(v3((c & 1 ? 1 : -1) * (COLS + 0.35f), c & 2 ? 1.2f : -0.9f, (c & 4 ? 1 : -1) * (ROWS + 0.35f)));
        x0 = fminf(x0, p.x); x1 = fmaxf(x1, p.x); y0 = fminf(y0, p.y); y1 = fmaxf(y1, p.y);
    }
    float top = 42 * ss, bottom = (eg.h - 62) * ss, right = (eg.w - 10) * ss;
    cam.k = fminf((bottom - top) / (y1 - y0), (right - 10 * ss) / (x1 - x0));
    cam.cy = bottom - y1 * cam.k;
    cam.cx = right - x1 * cam.k;
    if (eg.w > 760) cam.cx -= (eg.w - 760) * ss / 2.0f;
}

static const V3 UPV = {0, 1, 0};
static SDL_Color ground_col(Lin c, int a) { Material m = {c, NONE, 0}; return lin_out(lit(&m, UPV), a); }
/* a rectangle of a tile's 128 x 128 picture */
static void tile_px(float x, float z, float half, float y, float u0, float v0, float u1, float v1, SDL_Color c) {
    float k = half * 2 / 128;
    ground_quad(x - half + u0 * k, z - half + v0 * k, x - half + u1 * k, z - half + v1 * k, y, c);
}
static void tile_frame(float x, float z, float half, float y, float in, float w, SDL_Color c) {
    float a = in - w / 2, b = 128 - in + w / 2;
    tile_px(x, z, half, y, a, a, b, a + w, c); tile_px(x, z, half, y, a, b - w, b, b, c);
    tile_px(x, z, half, y, a, a + w, a + w, b - w, c); tile_px(x, z, half, y, b - w, a + w, b, b - w, c);
}
static void solid(Mesh *m) { Xf x = XF_ID; mesh_end(); mesh_draw1(m, x, -1, NULL); free(m->t); }
/* bricks on the two sides of the island that face us */
static void brick_side(int side, float w, float top, float h, Lin base, Lin seam) {
    V3 n = side ? v3(1, 0, 0) : v3(0, 0, 1);
    Material mb_ = {base, NONE, 0}, ms = {seam, NONE, 0};
    SDL_Color c = lin_out(lit(&mb_, n), 255), s = lin_out(lit(&ms, n), 255);
    float dist = (side ? COLS : ROWS) * TILE / 2 + 0.35f;
#define SP(u, y) project(side ? v3(dist, y, u) : v3(u, y, dist))
    quad2(SP(-w / 2, top), SP(w / 2, top), SP(w / 2, top - h), SP(-w / 2, top - h), c);
    for (int r = 0; r < 4; r++) {
        float y = top - r * h / 4, e = 0.035f;
        quad2(SP(-w / 2, y), SP(w / 2, y), SP(w / 2, y - e), SP(-w / 2, y - e), s);
        for (float u = -w / 2 + (r % 2) * 1.2f; u < w / 2; u += 2.4f) quad2(SP(u, y), SP(u + 0.07f, y), SP(u + 0.07f, y - h / 4), SP(u, y - h / 4), s);
    }
}
static void draw_island(void) {
    static const Lin black = {0, 0, 0};
    Mesh m;
    mesh_begin(&m); at(M_DARK, 0, -3.1f, 0, 0, PI / 6, 0); m_cyl(8.5f, 2.2f, 2.2f, 6); solid(&m);
    mesh_begin(&m); pos(M_DARK, 0, -1.75f, 0); m_box(COLS * TILE - 1.3f, 1.1f, ROWS * TILE - 1.1f); solid(&m);
    Lin cliff = lmix(pal[MUTED], pal[BG], 0.35f), seam = lmix(pal[BG], black, 0.35f);
    brick_side(0, COLS * TILE + 0.7f, -0.165f, 1.15f, cliff, seam);
    brick_side(1, ROWS * TILE + 0.7f, -0.165f, 1.15f, cliff, seam);
    ground_quad(-COLS - 0.35f, -ROWS - 0.35f, COLS + 0.35f, ROWS + 0.35f, -0.165f, ground_col(cliff, 255));
    Lin rim = lmix(pal[BG], black, 0.25f), speck = lmix(pal[GREEN], WHITE, 0.12f);
    Lin mortar = lmix(pal[MUTED], pal[BG], 0.45f), sa = lmix(pal[FG], pal[BG], 0.72f), sb = lmix(pal[MUTED], pal[FG], 0.18f);
    int mats = mat_n, side = mat_add(lmix(pal[GREEN], pal[BG], 0.72f), 0, NONE, 0), rside = mat_add(mortar, 0, NONE, 0);
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) {
            float x = tile_x(c), z = tile_z(r);
            if (grid[r][c] == G_ROAD) {
                mesh_begin(&m); pos(rside, x, -0.13f, z); m_box(TILE - 0.02f, 0.26f, TILE - 0.02f); solid(&m);
                for (int k = 0; k < 4; k++)
                    for (int j = -1; j < 4; j++) {
                        float u0 = j * 38 + (k % 2) * 18 + 3, u1 = u0 + 32, v = k * 32 + 3;
                        if (u0 < 0) u0 = 0;
                        if (u1 > 128) u1 = 128;
                        if (u1 - u0 > 2) {
                            SDL_Color sc = ground_col((k + j) % 2 == 0 ? sa : sb, 255);
                            tile_px(x, z, TILE / 2 - 0.01f, 0, u0 + 2, v, u1 - 2, v + 26, sc); tile_px(x, z, TILE / 2 - 0.01f, 0, u0, v + 3, u1, v + 23, sc);
                        }
                    }
                continue;
            }
            float h = TILE / 2 - 0.03f;
            mesh_begin(&m); pos(side, x, -0.09f, z); m_box(TILE - 0.06f, 0.34f, TILE - 0.06f); solid(&m);
            tile_px(x, z, h, 0.08f, 0, 0, 128, 128, ground_col(lmix(pal[GREEN], pal[BG], (c + r) % 2 ? 0.60f : 0.68f), 255));
            tile_frame(x, z, h, 0.08f, 4, 4, ground_col(rim, 66));
            tile_frame(x, z, h, 0.08f, 18, 2.5f, ground_col(speck, 56));
            for (int i = 0; i < 55; i++) { float u = (i * 47) % 116 + 6, v = (i * 83) % 116 + 6; tile_px(x, z, h, 0.08f, u, v, u + 3, v + 2, ground_col(speck, 34)); }
        }
    vb_flush();
    ground_glow(tile_x(0) + 0.1f, tile_z(2), 0.08f, 4.2f, pal[RED], 0.30f);
    ground_glow(tile_x(13), tile_z(6), 0.08f, 5.0f, pal[ACCENT], 0.32f);
    for (int i = 0; i < NSCEN; i++) {
        float x = tile_x(SCENERY[i].c), z = tile_z(SCENERY[i].r);
        char k = SCENERY[i].kind;
        if (grid[SCENERY[i].r][SCENERY[i].c] != G_SCENERY) continue;
        shadow(x, z, 0.085f, k == 't' ? 0.5f : k == 'r' ? 0.55f : 0.13f, k == 't' ? 1.7f : k == 'r' ? 0.4f : 1.2f, k == 't' ? 0.15f : 0.8f, 80);
        if (k == 'l') { ground_glow(x, z, 0.09f, 1.7f, pal[YELLOW], 0.22f); }
    }
    shadow(tile_x(0) - 0.15f, tile_z(2), 0.01f, 0.95f, 2.3f, 0.8f, 80);
    shadow(tile_x(13) + 0.15f, tile_z(6), 0.01f, 1.1f, 2.4f, 0.8f, 80);
    vb_flush();
    mat_n = mats;                   /* the tiles' own two are done with */
}

static SDL_Texture *target(int w, int h, int alpha) {
    SDL_Texture *t = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h);
    if (!t) { fprintf(stderr, "bastion: texture: %s\n", SDL_GetError()); return NULL; }
    SDL_SetTextureBlendMode(t, alpha ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE);
    SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
    SDL_SetRenderTarget(eg.ren, t);
    if (alpha) { SDL_SetRenderDrawColor(eg.ren, 0, 0, 0, 0); SDL_RenderClear(eg.ren); }
    return t;
}
static void spin_xf(int type, Xf base, float yaw, float spin, float y, Xf x[P_PARTS]) {
    x[P_STILL] = base;
    x[P_TURRET] = xf_mul(base, xf_rot(0, yaw, 0));
    /* the core of a Power Core tumbles, but its fins stand: it only turns */
    x[P_SPIN] = xf_mul(base, xf_mul(xf_move(0, y, 0), xf_rot(0, type == T_ARROW || type == T_MORTAR ? 0 : spin, 0)));
}
/* the island's picture and the camera for it, at the scale ss */
static void make_pictures(void) {
    if (tex_island) SDL_DestroyTexture(tex_island);
    if (tex_scene) SDL_DestroyTexture(tex_scene);
    sw = eg.w * ss; sh = eg.h * ss;
    fit_camera();
    tex_island = target(sw, sh, 0);
    if (tex_island) { eg_clear(lin_col(pal[BG])); draw_island(); }
    tex_scene = target(sw, sh, 0);
    eg_to_screen();
}
/* a display chip that can't keep up gets the plain size, without smooth edges */
static void watch_speed(void) {
    static int slow, frames;
    if (ss == 1 || eg.script) return;
    slow += eg.dt > 0.024f;
    if (++frames < 150) return;
    if (slow > 75) { ss = 1; make_pictures(); fprintf(stderr, "bastion: slow display, plain edges\n"); }
    slow = frames = 0;
}
static void draw_init(void) {
    for (int i = 0; i <= 1024; i++) { float v = i / 1024.0f; srgb_lut[i] = (Uint8)(255 * (v <= 0.0031308f ? v * 12.92f : 1.055f * powf(v, 1 / 2.4f) - 0.055f) + 0.5f); }
    for (int i = 0; i < NCOL; i++) pal[i] = hexlin(HEX[i]);
    sky_ground = pal[BG];
    ss = SS; sw = eg.w * ss; sh = eg.h * ss;
    fit_camera();
    make_materials();
    for (int t = 0; t < T_N; t++) for (int l = 0; l < 3; l++) make_tower(t, l + 1);
    for (int k = 0; k < E_KINDS; k++) make_enemy(k);
    for (int i = 0; i < NSCEN; i++) make_scenery(i);
    make_landmarks();
    make_pictures();
    /* the tower cards show the towers themselves */
    Camera keep = cam;
    for (int t = 0; t < T_N; t++) {
        tex_icon[t] = target(128, 128, 1);
        cam.ortho = 1; cam.pos = v3(0, 0, 0); cam.k = 47; cam.cx = 64; cam.cy = 112;
        cam_look(vmul(keep.fwd, -1), v3(0, 0, 0)); cam.pos = v3(0, 0, 0);
        Xf x[P_PARTS];
        spin_xf(t, XF_ID, 0.5f, 0.6f, muzzle_of(t, 1), x);
        mesh_draw(&tower_mesh[t][0], x, -1, NULL);
        vb_flush();
    }
    cam = keep;
    eg_to_screen();
}

/* ---------- a frame of the island ---------- */
typedef struct { float key; int kind, i; } Item;
static int item_cmp(const void *a, const void *b) { float x = ((const Item *)a)->key, y = ((const Item *)b)->key; return x < y ? 1 : x > y ? -1 : 0; }
static float damp(float v, float to, float k) { return to + (v - to) * expf(-k * eg.dt); }
static void bar3(V3 p, float w, float frac, Lin c) {
    SDL_FPoint q = project(p);
    float k = cam.k / cam_depth(p), hw = w * k / 2, hh = 0.085f * k, e = 1.0f * ss;
    SDL_Color bg = {8, 8, 14, 230}, f = lin_out(c, 255);
    quad2((SDL_FPoint){q.x - hw - e, q.y - hh - e}, (SDL_FPoint){q.x + hw + e, q.y - hh - e}, (SDL_FPoint){q.x + hw + e, q.y + hh + e}, (SDL_FPoint){q.x - hw - e, q.y + hh + e}, bg);
    float x = q.x - hw + 2 * hw * clampf(frac, 0.02f, 1);
    quad2((SDL_FPoint){q.x - hw, q.y - hh}, (SDL_FPoint){x, q.y - hh}, (SDL_FPoint){x, q.y + hh}, (SDL_FPoint){q.x - hw, q.y + hh}, f);
}
static void draw_cursor(void) {
    Tower *t = tower_at(cur_c, cur_r);
    int pad = grid[cur_r][cur_c] == G_PAD;
    Lin c = pal[MUTED];
    float rng = 0;
    if (t) { c = pal[TD[t->type].col]; rng = t->eff_range; }
    else if (pad) { c = pal[gold >= TD[pick].cost ? TD[pick].col : RED]; rng = TD[pick].lv[0].range * (pick < T_COMBAT ? TIER[research[pick]].rng : 1); }
    float x = tile_x(cur_c), z = tile_z(cur_r);
    if (rng > 0.1f) {
        ground_ring(x, z, 0.11f, 0, rng * 0.96f, 48, lin_out(c, 26));
        ground_ring(x, z, 0.12f, rng * 0.965f, rng, 56, lin_out(c, 200));
    }
    float y = 0.17f + sinf(anim * 5.2f) * 0.04f, h = TILE / 2 - 0.02f, a = 0.6f, w = 0.13f;
    SDL_Color k = lin_out(lmix(c, WHITE, 0.25f), 255);
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            float ox = cur_x + sx * h, oz = cur_z + sz * h;
            ground_quad(ox, oz, ox - sx * a, oz - sz * w, y, k);
            ground_quad(ox, oz, ox - sx * w, oz - sz * a, y, k);
        }
}
static void draw_scene(void) {
    float dt = screen == SC_PAUSE || (screen == SC_HELP && help_from == SC_PAUSE) ? 0 : eg.dt;
    int playing = screen == SC_PLAY || screen == SC_PAUSE || (screen == SC_HELP && help_from == SC_PAUSE);
    anim += dt;
    shake = fmaxf(0, shake - dt);
    SDL_SetRenderTarget(eg.ren, tex_scene);
    SDL_RenderCopy(eg.ren, tex_island, NULL, NULL);
    vb_mode = SDL_BLENDMODE_BLEND;

    cur_x = damp(cur_x, tile_x(cur_c), 22); cur_z = damp(cur_z, tile_z(cur_r), 22);
    /* on the ground: shadows, the range, the cursor, shock waves */
    static Item it[NTOW + NEN + NSCEN + 3];
    int n = 0;
    for (int i = 0; i < NTOW; i++) {
        Tower *t = &tw[i];
        if (!t->used) continue;
        t->pop += (1 - t->pop) * (1 - expf(-14 * dt)); t->recoil *= expf(-16 * dt);
        t->spin += dt * (t->type == T_FROST ? 1.8f : 2.4f) * (t->adj || t->res >= 0 ? 2.4f : 1);
        shadow(t->x, t->z, 0.085f, 0.72f, 2.0f * t->pop, 0.45f, 80);
        it[n++] = (Item){cam_depth(v3(t->x, 0, t->z)), 0, i};
    }
    for (int i = 0; i < NEN; i++) if (en[i].used) {
        shadow(en[i].x, en[i].z, 0.02f, IS_BOSS(en[i].kind) ? 0.75f : 0.38f, IS_BOSS(en[i].kind) ? 1.9f : 0.9f, 0.7f, 80);
        it[n++] = (Item){cam_depth(v3(en[i].x, 0, en[i].z)), 1, i};
    }
    for (int i = 0; i < NSCEN; i++) if (grid[SCENERY[i].r][SCENERY[i].c] == G_SCENERY)
        it[n++] = (Item){cam_depth(v3(tile_x(SCENERY[i].c), 0, tile_z(SCENERY[i].r))), 2, i};
    it[n++] = (Item){cam_depth(v3(tile_x(0) - 0.15f, 0, tile_z(2))), 3, 0};
    it[n++] = (Item){cam_depth(v3(tile_x(13) + 0.15f, 0, tile_z(6))), 4, 0};
    for (int i = 0; i < nrings; i++) {
        Wave *w = &rings[i];
        float t = (w->age += dt) / 0.32f, r = 0.2f + t * w->r;
        if (t >= 1) { *w = rings[--nrings]; i--; continue; }
        ground_ring(w->x, w->z, 0.18f, r * 0.76f, r, 28, lin_out(w->col, (int)((1 - t) * 215)));
    }
    if (playing) {
        draw_cursor();
        if (grid[cur_r][cur_c] == G_PAD && !tower_at(cur_c, cur_r)) it[n++] = (Item){cam_depth(v3(tile_x(cur_c), 0, tile_z(cur_r))), 5, 0};
    }
    qsort(it, n, sizeof *it, item_cmp);
    for (int k = 0; k < n; k++) {
        Xf x[P_PARTS];
        int i = it[k].i;
        if (it[k].kind == 0) {
            Tower *t = &tw[i];
            float w = 1 + t->recoil * 0.06f;
            float y = t->muzzle + (t->type == T_FROST ? sinf(anim * 3 + t->col) * 0.08f : 0);
            spin_xf(t->type, xf_mul(xf_move(t->x, 0.08f, t->z), xf_scale(w, t->pop - t->recoil * 0.08f, w)), t->yaw, t->spin, y, x);
            mesh_draw(&tower_mesh[t->type][t->level - 1], x, -1, NULL);
        } else if (it[k].kind == 1) {
            Enemy *e = &en[i];
            int boss = IS_BOSS(e->kind);
            float bob = e->kind == E_PHANTOM ? sinf(anim * 4.5f + e->phase) * 0.18f : fabsf(sinf(anim * (boss ? 4.2f : 8.5f) + e->phase)) * (boss ? 0.08f : 0.11f);
            if (e->flash > 0) e->flash -= dt;
            mesh_draw1(&enemy_mesh[e->kind], xf_mul(xf_move(e->x, 0.04f + bob, e->z), xf_rot(0, e->angle, 0)), e->flash > 0 ? M_WHITE : e->slow_t > 0 ? M_FROZEN : -1, NULL);
        } else if (it[k].kind == 2) mesh_draw1(&scen_mesh[i], xf_move(tile_x(SCENERY[i].c), 0.08f, tile_z(SCENERY[i].r)), -1, NULL);
        else if (it[k].kind == 3) {
            x[P_STILL] = xf_move(tile_x(0) - 0.15f, 0.02f, tile_z(2));
            x[P_SPIN] = xf_mul(x[P_STILL], xf_move(0, 1.25f, 0));
            x[P_TURRET] = xf_mul(x[P_STILL], xf_mul(xf_move(0, 1.25f + sinf(anim * 3.2f) * 0.1f, 0), xf_rot(0, anim * 2.2f, 0)));
            mesh_draw(&portal_mesh, x, -1, NULL);
        } else if (it[k].kind == 4) {
            float y = 2.85f + sinf(anim * 2.4f) * 0.14f;
            x[P_STILL] = xf_move(tile_x(13) + 0.15f, 0.02f, tile_z(6));
            x[P_SPIN] = xf_mul(x[P_STILL], xf_move(0, y, 0));
            x[P_TURRET] = xf_mul(x[P_SPIN], xf_rot(0, anim * 1.1f, 0));
            mesh_draw(&citadel_mesh, x, -1, NULL);
        } else {
            SDL_Color g = lin_out(pal[gold >= TD[pick].cost ? TD[pick].col : RED], 80);
            spin_xf(pick, xf_move(tile_x(cur_c), 0.08f, tile_z(cur_r)), 0, 0, muzzle_of(pick, 1), x);
            mesh_draw(&tower_mesh[pick][0], x, -1, &g);
        }
    }
    /* in the air */
    vb_blend(SDL_BLENDMODE_BLEND);
    float px = ss, pulse = 0.85f + sinf(anim * 7) * 0.18f;
    for (int i = 0; i < nlinks; i++) {
        Link *l = &links[i];
        line3(l->a, l->b, l->r * 5 * px * pulse, lin_out(lmix(pal[l->amp ? RED : YELLOW], WHITE, l->over ? 0.35f : 0), l->over ? 230 : 110));
    }
    for (int i = 0; i < NTOW; i++) if (tw[i].used && tw[i].type == T_PRISM && tw[i].beam_on && playing) {
        Tower *t = &tw[i];
        V3 a = v3(t->x, t->muzzle + 0.08f, t->z);
        float w = (0.75f + t->beam_ramp * 0.55f) * 3.4f * px;
        line3(a, t->beam_to, w, lin_out(lmix(pal[MAGENTA], WHITE, 0.25f), 225));
        line3(a, t->beam_to, w * 0.4f, lin_out(WHITE, 200));
    }
    for (int i = 0; i < NSHOT; i++) {
        Shot *p = &shots[i];
        if (!p->used) continue;
        V3 q = v3(p->x, p->y, p->z);
        if (p->kind == T_ARROW) {
            V3 d = vnorm(vsub(v3(p->tx, 0.72f, p->tz), q));
            line3(vsub(q, vmul(d, 0.34f)), vadd(q, vmul(d, 0.34f)), 3.0f * px, lin_out(lmix(pal[GREEN], WHITE, 0.5f), 255));
        } else {
            SDL_FPoint s = project(q);
            float r = 0.24f * cam.k / cam_depth(q);
            SDL_Color c = lin_out(lmix(pal[TD[p->kind].col], WHITE, 0.35f), 255);
            for (int j = 0; j < 8; j++) { float a = j * PI / 4, b = a + PI / 4; tri2(s, (SDL_FPoint){s.x + cosf(a) * r, s.y + sinf(a) * r}, (SDL_FPoint){s.x + cosf(b) * r, s.y + sinf(b) * r}, c, c, c); }
        }
    }
    for (int i = 0; i < narcs; i++) {
        Arc *a = &arcs[i];
        if ((a->life -= dt) <= 0) { *a = arcs[--narcs]; i--; continue; }
        for (int j = 0; j + 1 < a->n; j++) line3(a->p[j], a->p[j + 1], 2.2f * px, lin_out(lmix(pal[BLUE], WHITE, 0.45f), (int)(255 * a->life / 0.18f)));
    }
    for (int i = 0; i < nsparks; i++) {
        Spark *s = &sparks[i];
        if ((s->life -= dt) <= 0) { *s = sparks[--nsparks]; i--; continue; }
        s->vy -= 12 * dt;
        s->x += s->vx * dt; s->y = fmaxf(0.08f, s->y + s->vy * dt); s->z += s->vz * dt;
        V3 q = v3(s->x, s->y, s->z);
        SDL_FPoint p = project(q);
        float r = 0.10f * cam.k / cam_depth(q);
        SDL_Color c = lin_out(s->col, (int)(235 * fminf(1, s->life / 0.66f * 1.6f)));
        quad2((SDL_FPoint){p.x, p.y - r}, (SDL_FPoint){p.x + r, p.y}, (SDL_FPoint){p.x, p.y + r}, (SDL_FPoint){p.x - r, p.y}, c);
    }
    /* light round what shines */
    float u = cam.k / cam_depth(v3(0, 0, 0));
    glow2(project(v3(tile_x(0) - 0.15f, 1.3f, tile_z(2))), 1.9f * u, pal[RED], 0.42f);
    glow2(project(v3(tile_x(13) + 0.15f, 2.9f, tile_z(6))), 1.9f * u, pal[ACCENT], 0.45f);
    for (int i = 0; i < NSCEN; i++) if (SCENERY[i].kind == 'l' && grid[SCENERY[i].r][SCENERY[i].c] == G_SCENERY)
        glow2(project(v3(tile_x(SCENERY[i].c), 1.1f, tile_z(SCENERY[i].r))), 0.7f * u, pal[YELLOW], 0.4f);
    for (int i = 0; i < NTOW; i++) if (tw[i].used && tw[i].type != T_ARROW && tw[i].type != T_MORTAR)
        glow2(project(v3(tw[i].x, tw[i].muzzle + 0.08f, tw[i].z)), 0.95f * u, pal[tw[i].type == T_LAB ? CYAN : TD[tw[i].type].col], 0.30f);
    for (int i = 0; i < NSHOT; i++) if (shots[i].used && shots[i].kind != T_ARROW) glow2(project(v3(shots[i].x, shots[i].y, shots[i].z)), 0.7f * u, pal[TD[shots[i].kind].col], 0.5f);
    for (int i = 0; i < NTOW; i++) if (tw[i].used && tw[i].type == T_PRISM && tw[i].beam_on && playing) glow2(project(tw[i].beam_to), (0.6f + tw[i].beam_ramp * 0.25f) * u, pal[MAGENTA], 0.6f);
    vb_blend(SDL_BLENDMODE_BLEND);
    for (int i = 0; i < NEN; i++) {
        Enemy *e = &en[i];
        int boss = IS_BOSS(e->kind);
        if (e->used && (boss || e->hp < e->max))
            bar3(v3(e->x, boss ? 2.75f : e->kind == E_BRUTE ? 1.8f : 1.62f, e->z), boss ? 1.9f : 1.15f, e->hp / e->max, pal[e->hp / e->max < 0.35f ? RED : GREEN]);
    }
    for (int i = 0; i < NTOW; i++) if (tw[i].used && tw[i].res >= 0) bar3(v3(tw[i].x, 2.7f, tw[i].z), 1.4f, tw[i].res_prog / fmaxf(0.01f, tw[i].res_dur), pal[CYAN]);
    vb_flush();
    eg_to_screen();
    eg_clear(lin_col(pal[BG]));
    SDL_Rect r = {(int)((eg_rand() - 0.5f) * shake * 26), (int)((eg_rand() - 0.5f) * shake * 26), eg.w, eg.h};
    SDL_RenderCopy(eg.ren, tex_scene, NULL, &r);
}

/* ---------- the figures round it ---------- */
#define TXT RGB(214, 220, 245)
#define DIM RGB(138, 146, 184)
#define BOX RGBA(20, 21, 31, 226)
#define EDGE RGBA(120, 128, 170, 90)
static Col pc(int i) { return lin_col(pal[i]); }
static void box(int x, int y, int w, int h, Col edge) { eg_round(x, y, w, h, 8, BOX); eg_frame_round(x, y, w, h, 8, 1, edge); }
static int pill(int x, const char *s, Col c, int icon) {
    int w = eg_text_w(eg.f_small, s) + (icon ? 36 : 20);
    box(x, 8, w, 28, EDGE);
    float cx = x + 16, cy = 22;
    if (icon == 1) { eg_circle(cx - 3, cy - 2, 4, c); eg_circle(cx + 3, cy - 2, 4, c); SDL_Color k = {c.r, c.g, c.b, 255}; tri2((SDL_FPoint){cx - 7, cy - 0.5f}, (SDL_FPoint){cx + 7, cy - 0.5f}, (SDL_FPoint){cx, cy + 7}, k, k, k); vb_flush(); }
    if (icon == 2) { eg_circle(cx, cy, 6.5f, c); eg_circle(cx, cy, 3, RGB(140, 104, 50)); }
    eg_text(eg.f_small, s, x + (icon ? 27 : 10), 12, c, 0);
    return x + w + 6;
}
static void draw_top(void) {
    char b[96];
    snprintf(b, sizeof b, "WAVE %d/%d", wave > WAVES ? WAVES : wave, WAVES);
    int x = pill(8, b, pc(ACCENT), 0);
    snprintf(b, sizeof b, "%d", lives); x = pill(x, b, pc(RED), 1);
    snprintf(b, sizeof b, "%d", gold); x = pill(x, b, pc(YELLOW), 2);
    snprintf(b, sizeof b, "%d", score);
    if (eg.w >= 700 || eg_text_w(eg.f_small, b) < 60) pill(x, b, TXT, 0);
    /* right: speed, and the next wave */
    snprintf(b, sizeof b, "%dx", speed_x);
    int w = eg_text_w(eg.f_small, b) + 20, rx = eg.w - 8 - w;
    box(rx, 8, w, 28, speed_x > 1 ? pc(YELLOW) : EDGE);
    eg_text(eg.f_small, b, rx + 10, 12, speed_x > 1 ? pc(YELLOW) : TXT, 0);
    if (wave_on) snprintf(b, sizeof b, BOSS_WAVE(wave) ? "BOSS WAVE" : "UNDER ATTACK");
    else snprintf(b, sizeof b, "%s in %ds", BOSS_WAVE(wave) ? "BOSS" : "Next", (int)ceilf(fmaxf(prep, 0)));
    w = eg_text_w(eg.f_small, b) + 20; rx -= w + 6;
    box(rx, 8, w, 28, wave_on || BOSS_WAVE(wave) ? pc(RED) : pc(ACCENT));
    eg_text(eg.f_small, b, rx + 10, 12, wave_on || BOSS_WAVE(wave) ? pc(RED) : TXT, 0);
    int y = 44;
    for (int i = 0; i < NEN; i++) {
        Enemy *e = &en[i];
        if (!e->used || !IS_BOSS(e->kind)) continue;
        int bw = 250, bx = 8;          /* on the left: the road starts in the middle */
        box(bx, y, bw, 36, pc(RED));
        eg_text(eg.f_tiny, ED[e->kind].name, bx + 12, y + 5, pc(RED), 0);
        snprintf(b, sizeof b, "%d / %d", (int)ceilf(e->hp), (int)e->max);
        eg_text(eg.f_tiny, b, bx + bw - 12, y + 5, TXT, 2);
        eg_round(bx + 12, y + 22, bw - 24, 7, 3, RGB(52, 54, 74));
        int fw = (int)((bw - 24) * clampf(e->hp / e->max, 0, 1));
        if (fw > 2) eg_round(bx + 12, y + 22, fw, 7, 3, pc(RED));
        y += 42;
        break;
    }
    if (toast_t > 0) {
        toast_t -= eg.dt;
        int big = eg_text_w(eg.f_small, toast) <= 270;
        TTF_Font *f = big ? eg.f_small : eg.f_tiny;
        w = eg_text_w(f, toast) + 24;
        box(8, y, w, 28, toast_warn ? pc(RED) : pc(ACCENT));
        eg_text(f, toast, 20, y + (big ? 4 : 7), toast_warn ? pc(RED) : TXT, 0);
    }
}
static void draw_dock(void) {
    char b[64];
    int gap = 5, cw = (eg.w - 16 - 7 * gap - 6) / 8, y = eg.h - 58;
    if (cw > 92) cw = 92;
    int x = (eg.w - (cw * 8 + 7 * gap + 6)) / 2;
    for (int t = 0; t < T_N; t++) {
        int broke = gold < TD[t].cost;
        Col c = pc(TD[t].col);
        eg_round(x, y, cw, 52, 8, t == pick ? RGBA(c.r / 5 + 14, c.g / 5 + 14, c.b / 5 + 20, 240) : BOX);
        eg_frame_round(x, y, cw, 52, 8, t == pick ? 2 : 1, t == pick ? c : EDGE);
        SDL_Rect r = {x + 2, y + 3, 44, 44};
        SDL_SetTextureAlphaMod(tex_icon[t], broke ? 100 : 255);
        SDL_RenderCopy(eg.ren, tex_icon[t], NULL, &r);
        snprintf(b, sizeof b, "%d", TD[t].cost);
        eg_text(eg.f_small, b, x + cw - 6, y + 25, broke ? RGB(150, 84, 98) : pc(YELLOW), 2);
        if (t < T_COMBAT && research[t]) { snprintf(b, sizeof b, "R%d", research[t]); eg_text(eg.f_tiny, b, x + cw - 6, y + 5, pc(CYAN), 2); }
        x += cw + gap + (t == T_COMBAT - 1 ? 6 : 0);
    }
}
static void draw_info(void) {
    Tower *t = tower_at(cur_c, cur_r);
    char b[96], v[3][20];
    static const char *names[4][3] = {{"DAMAGE", "RANGE", "RATE"}, {"DAMAGE", "RANGE", "GROWS TO"}, {"BOOST", "REACH", "LINKED"}, {"SPEED", "TECHS", ""}};
    if (!t) {
        /* what is about to be built, over its card */
        const TowerDef *d = &TD[pick];
        int w1 = eg_text_w(eg.f_small, d->name), w2 = eg_text_w(eg.f_tiny, d->desc), w = (w1 > w2 ? w1 : w2) + 24;
        box(8, eg.h - 108, w, 44, EDGE);
        eg_text(eg.f_small, d->name, 20, eg.h - 105, pc(d->col), 0);
        eg_text(eg.f_tiny, d->desc, 20, eg.h - 84, DIM, 0);
        eg_text(eg.f_tiny, grid[cur_r][cur_c] == G_PAD ? eg_hint("A build   L R tower") : "L R tower", eg.w - 12, eg.h - 98, DIM, 2);
        eg_text(eg.f_tiny, wave_on ? "R2 speed   START menu" : "SELECT wave now   R2 speed", eg.w - 12, eg.h - 81, DIM, 2);
        return;
    }
    if (!panel) return;
    const TowerDef *d = &TD[t->type];
    const Level *st = &d->lv[t->level - 1];
    int kind = t->type == T_PRISM ? 1 : t->type < T_COMBAT ? 0 : t->type == T_LAB ? 3 : 2, up[3] = {0, 0, 0};
    int w = 236, lines = t->level < 3 ? 1 : 0, tags = 0, h, x = 8;
    char tag[96] = "";
    if (kind <= 1) {
        snprintf(v[0], 20, kind ? "%d/s" : "%d", (int)t->eff_dmg);
        snprintf(v[1], 20, "%.1f", t->eff_range);
        if (kind) snprintf(v[2], 20, "%.1fx", st->max_mult); else snprintf(v[2], 20, "%.1f/s", t->eff_rate);
        up[0] = t->dmg_mult > 1.01f; up[1] = t->range_mult > 1.01f; up[2] = !kind && t->rate_mult > 1.01f;
        if (research[t->type]) snprintf(tag, sizeof tag, "Research %d  ", research[t->type]);
        if (up[0]) snprintf(tag + strlen(tag), sizeof tag - strlen(tag), "Power x%.1f  ", t->dmg_mult);
        if (up[1]) snprintf(tag + strlen(tag), sizeof tag - strlen(tag), "Range x%.1f", t->range_mult);
    } else if (kind == 2) {
        snprintf(v[0], 20, "x%.2f", t->eff_mult); snprintf(v[1], 20, "%.1f", st->range); snprintf(v[2], 20, "%d", t->linked);
        up[0] = t->adj > 0;
        snprintf(tag, sizeof tag, "%s", t->adj ? "Multiplied by its neighbour!" : "Two side by side multiply");
    } else {
        int sum = 0;
        for (int i = 0; i < T_COMBAT; i++) sum += research[i];
        snprintf(v[0], 20, "%.1fx", st->speed); snprintf(v[1], 20, "%d/15", sum); v[2][0] = 0;
        if (t->res >= 0) snprintf(tag, sizeof tag, "%s %d: %d%%", TD[t->res].name, research[t->res] + 1, (int)(100 * t->res_prog / fmaxf(0.01f, t->res_dur)));
    }
    tags = tag[0] != 0;
    lines += 1 + (kind != 2 && !(kind == 3 && t->res >= 0));
    h = 74 + tags * 18 + lines * 19 + 4;
    int y = eg.h - 64 - h;
    box(x, y, w, h, pc(d->col));
    eg_text(eg.f_small, d->name, x + 12, y + 7, pc(d->col), 0);
    snprintf(b, sizeof b, "Level %d", t->level);
    eg_text(eg.f_tiny, b, x + w - 12, y + 11, TXT, 2);
    for (int i = 0; i < 3 && names[kind][i][0]; i++) {
        int cx = x + 12 + i * 72 + 34;
        eg_text(eg.f_tiny, names[kind][i], cx, y + 32, DIM, 1);
        eg_text(eg.f_small, v[i], cx, y + 46, up[i] ? pc(GREEN) : TXT, 1);
    }
    y += 72;
    if (tags) { eg_text(eg.f_tiny, tag, x + 12, y, t->over_power || t->over_range || (kind == 2 && t->adj) ? pc(YELLOW) : pc(CYAN), 0); y += 18; }
    if (t->level < 3) {
        snprintf(b, sizeof b, "A  Upgrade  %dg", st->up);
        eg_text(eg.f_small, eg_hint(b), x + 12, y, gold >= st->up ? pc(GREEN) : DIM, 0);
        y += 19;
    }
    if (kind <= 1) { snprintf(b, sizeof b, "Y  Aim: %s", MODES[t->mode]); eg_text(eg.f_small, eg_hint(b), x + 12, y, TXT, 0); y += 19; }
    else if (kind == 3 && t->res < 0) { eg_text(eg.f_small, eg_hint("Y  Research"), x + 12, y, pc(CYAN), 0); y += 19; }
    if (sell_ask) snprintf(b, sizeof b, "X  again to sell"); else snprintf(b, sizeof b, "X  Sell  +%dg", refund_of(t));
    eg_text(eg.f_small, eg_hint(b), x + 12, y, pc(RED), 0);
}
static void draw_lab(void) {
    int w = 380, h = 236, x = (eg.w - w) / 2, y = 112;
    char b[64];
    eg_round(x, y, w, h, 10, RGB(20, 21, 31));
    eg_frame_round(x, y, w, h, 10, 2, pc(CYAN));
    eg_text(eg.f_med, "Research", x + 20, y + 10, pc(CYAN), 0);
    for (int i = 0; i < T_COMBAT; i++) {
        int l = research[i], ry = y + 48 + i * 31, busy = being_researched(i);
        if (i == lab_sel) eg_round(x + 10, ry - 3, w - 20, 29, 6, RGB(46, 50, 76));
        snprintf(b, sizeof b, "%s %d", TD[i].name, l < 3 ? l + 1 : 3);
        eg_text(eg.f_small, b, x + 22, ry + 1, pc(TD[i].col), 0);
        if (l >= 3) snprintf(b, sizeof b, "complete"); else if (busy) snprintf(b, sizeof b, "in progress"); else snprintf(b, sizeof b, "%dg", TIER[l + 1].cost);
        eg_text(eg.f_small, b, x + w - 22, ry + 1, l >= 3 || busy || gold < TIER[l + 1].cost ? DIM : pc(YELLOW), 2);
    }
    eg_text(eg.f_tiny, eg_hint("A start   B close"), x + w / 2, y + h - 24, DIM, 1);
}

/* ---------- the screens ---------- */
enum { M_PLAY, M_NEW, M_HELP, M_QUIT };
static int title_items(void) { return sv.has_run ? 4 : 3; }
static int title_id(int i) { return sv.has_run ? i : i == 0 ? M_PLAY : i + 1; }
static void menu_row(const char *s, int y, int on, Col c) {
    if (on) { eg_round(eg.w / 2 - 150, y, 300, 34, 8, RGB(46, 50, 76)); eg_frame_round(eg.w / 2 - 150, y, 300, 34, 8, 1, pc(ACCENT)); }
    eg_text(eg.f_small, s, eg.w / 2, y + 7, on ? c : DIM, 1);
}
static void dim_all(int a) { eg_rect(0, 0, eg.w, eg.h, RGBA(12, 12, 20, a)); }
static void draw_title(void) {
    char b[96];
    dim_all(132);
    eg_text(eg.f_huge, "BASTION", eg.w / 2 + 3, 49, RGB(30, 40, 80), 1);
    eg_text(eg.f_huge, "BASTION", eg.w / 2, 46, pc(ACCENT), 1);
    eg_text(eg.f_small, "Hold the floating citadel through 20 waves", eg.w / 2, 126, TXT, 1);
    if (sv.has_run) {
        snprintf(b, sizeof b, "Saved: wave %d of %d, %d tower%s, %d %s, %dg", sv.wave, WAVES, sv.ntowers, sv.ntowers == 1 ? "" : "s", sv.lives, sv.lives == 1 ? "life" : "lives", sv.gold);
        eg_text(eg.f_tiny, b, eg.w / 2, 154, pc(YELLOW), 1);
    } else if (sv.best) { snprintf(b, sizeof b, "Best score %d", sv.best); eg_text(eg.f_small, b, eg.w / 2, 152, pc(YELLOW), 1); }
    for (int i = 0; i < title_items(); i++) {
        int id = title_id(i);
        if (id == M_PLAY && sv.has_run) snprintf(b, sizeof b, "Continue wave %d", sv.wave);
        else snprintf(b, sizeof b, "%s", id == M_PLAY ? "Play" : id == M_NEW ? (erase_ask ? eg_hint("Press A to give up the saved run") : "New run") : id == M_HELP ? "How to play" : "Quit");
        menu_row(b, 190 + i * 42, i == menu_sel, id == M_NEW && erase_ask ? pc(RED) : TXT);
    }
    eg_text(eg.f_tiny, eg_hint("A  choose     SELECT + START  quit"), eg.w / 2, eg.h - 28, DIM, 1);
}
static void draw_help(void) {
    static const char *rows[][2] = {
        {"D-pad", "Move over the island"}, {"A", "Build, or upgrade the tower there"}, {"L  R", "Choose the tower to build"},
        {"Y", "Who a tower aims at / research at a lab"}, {"X  X", "Sell a tower for 75%"}, {"B", "Hide or show a tower's details"},
        {"SELECT", "Send the next wave now, for extra gold"}, {"R2", "Normal or double speed"}, {"START", "Pause"}};
    int w = 560, x = (eg.w - w) / 2;
    dim_all(150);
    eg_round(x, 36, w, 408, 12, RGB(20, 21, 31));
    eg_frame_round(x, 36, w, 408, 12, 1, pc(ACCENT));
    eg_text(eg.f_med, "How to play", x + 24, 50, pc(ACCENT), 0);
    for (int i = 0; i < 9; i++) {
        char k[24];
        snprintf(k, sizeof k, "%s", i == 0 ? rows[i][0] : eg_hint(rows[i][0]));
        eg_text(eg.f_small, k, x + 24, 92 + i * 27, pc(YELLOW), 0);
        eg_text(eg.f_small, rows[i][1], x + 122, 92 + i * 27, TXT, 0);
    }
    eg_text(eg.f_tiny, "Relays and cores strengthen the towers near them, and multiply when two", x + 24, 346, DIM, 0);
    eg_text(eg.f_tiny, "of a kind stand side by side. A lab improves every tower of the kind you pick.", x + 24, 364, DIM, 0);
    eg_text(eg.f_tiny, "Your run is saved by itself: come back to the wave you left.", x + 24, 382, DIM, 0);
    eg_text(eg.f_small, eg_hint("B  back"), eg.w / 2, 410, TXT, 1);
}
static void draw_all(void) {
    static const char *pm[4] = {"Resume", "How to play", "Main menu", "Quit"};
    char b[96];
    watch_speed();
    draw_scene();
    if (screen == SC_TITLE || (screen == SC_HELP && help_from == SC_TITLE)) {
        if (screen == SC_HELP) draw_help(); else draw_title();
        return;
    }
    draw_top();
    if (screen == SC_PLAY || screen == SC_PAUSE) { draw_dock(); draw_info(); }
    if (screen == SC_PLAY && lab_menu) draw_lab();
    if (screen == SC_HELP) draw_help();
    if (screen == SC_PAUSE) {
        dim_all(150);
        eg_text(eg.f_big, "Paused", eg.w / 2, 104, TXT, 1);
        for (int i = 0; i < 4; i++) menu_row(pm[i], 176 + i * 42, i == menu_sel, TXT);
        eg_text(eg.f_tiny, "Your run is saved", eg.w / 2, 356, DIM, 1);
    }
    if (screen == SC_OVER) {
        dim_all(160);
        eg_text(eg.f_big, won ? "The citadel is saved" : "The citadel has fallen", eg.w / 2, 130, won ? pc(YELLOW) : pc(RED), 1);
        if (won) snprintf(b, sizeof b, "All %d waves beaten, %d of %d lives left", WAVES, lives, START_LIVES); else snprintf(b, sizeof b, "You reached wave %d of %d", wave, WAVES);
        eg_text(eg.f_small, b, eg.w / 2, 190, TXT, 1);
        snprintf(b, sizeof b, "Score %d", score);
        eg_text(eg.f_med, b, eg.w / 2, 224, TXT, 1);
        if (is_best) eg_text(eg.f_small, "New best!", eg.w / 2, 262, pc(YELLOW), 1);
        eg_text(eg.f_small, eg_hint("A  play again     B  main menu"), eg.w / 2, 320, DIM, 1);
    }
}

#ifdef BASTION_DEMO
/* a full board, for pictures and speed tests (never in a release build) */
static void demo_board(void) {
    static const int L[][4] = {{5, 4, T_ARROW, 3}, {4, 4, T_MORTAR, 2}, {5, 6, T_FROST, 3}, {4, 1, T_TESLA, 3}, {8, 3, T_PRISM, 2}, {9, 4, T_BEACON, 2}, {8, 5, T_AMP, 2}, {11, 4, T_LAB, 2}, {2, 4, T_ARROW, 1}, {6, 3, T_MORTAR, 3}};
    for (unsigned i = 0; i < sizeof L / sizeof *L; i++) tower_put(L[i][0], L[i][1], L[i][2], L[i][3])->pop = 1;
    if (getenv("BASTION_FULL")) for (int i = 0; i < NTOW; i++) if (grid[i / COLS][i % COLS] == G_PAD && !tw[i].used) tower_put(i % COLS, i / COLS, i % T_N, 3);
    recompute(0);
    gold = 500; wave = 10; screen = SC_PLAY;
    start_wave(0);
    for (int i = 0; i < 120 * 9; i++) { if (i % 2 == 0) anim += 1 / 60.0f; update(1 / 120.0f); }
    gold = 500;
}
/* plays a whole run by itself, without a screen: is it winnable, does it end? */
static void demo_sim(int smart) {
    static const int spots[][2] = {{4, 4}, {5, 4}, {4, 6}, {8, 4}, {9, 4}, {8, 6}, {6, 5}, {5, 6}, {11, 5}, {9, 6}, {4, 3}, {8, 3}, {6, 3}, {2, 3}, {11, 3}, {12, 5}};
    static const int kinds[] = {T_ARROW, T_FROST, T_MORTAR, T_TESLA, T_PRISM, T_ARROW, T_AMP, T_TESLA, T_MORTAR, T_PRISM, T_BEACON, T_LAB, T_TESLA, T_ARROW, T_PRISM, T_MORTAR};
    int last = 0, steps = 0;
    save_drop_run(); reset_run(); screen = SC_PLAY;
    while (screen == SC_PLAY && steps < 120 * 3600) {
        if (smart && steps % 60 == 0) {
            int i = 0;
            while (i < 16 && tower_at(spots[i][0], spots[i][1])) i++;
            Tower *lo = NULL;
            for (int k = 0; k < NTOW; k++) if (tw[k].used && tw[k].level < 3 && (!lo || tw[k].level < lo->level)) lo = &tw[k];
            if (i < 16 && (i < 4 || !lo || lo->level > 1 || i < wave)) build_tower(spots[i][0], spots[i][1], kinds[i]);
            else if (lo && gold >= TD[lo->type].lv[lo->level - 1].up) upgrade_tower(lo);
            for (int k = 0; k < NTOW; k++) if (tw[k].used && tw[k].type == T_LAB && tw[k].res < 0) for (int c = 0; c < T_COMBAT; c++) if (research[c] < 3 && gold > 400 && start_research(&tw[k], c)) break;
        }
        update(1 / 120.0f); steps++; anim += 1 / 120.0f;
        if (wave != last) { fprintf(stderr, "sim: wave %d gold %d lives %d score %d at %ds\n", wave, gold, lives, score, steps / 120); last = wave; }
        if (steps % 6000 == 0) { save_write(); sv_due = -1; }
    }
    fprintf(stderr, "sim: over, won %d, wave %d, lives %d, score %d\n", won, wave, lives, score);
}
#endif
