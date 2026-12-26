/* The painted close-ups (faces/, made ready by faces/prepare.py), built into the
 * program. Whoever has no painting yet is drawn by toon.h. All face right. */
#ifndef VW_FACES_H
#define VW_FACES_H

#ifdef __APPLE__
#define FACE_IN ".const_data\n"
#define FACE_OUT ".text\n"
#define FACE_SYM "_"
#elif defined _WIN32
#define FACE_IN ".section .rdata,\"dr\"\n"
#define FACE_OUT ".text\n"
#define FACE_SYM ""
#else
#define FACE_IN ".section .rodata\n"
#define FACE_OUT ".text\n"
#define FACE_SYM ""
#endif
#define FACE(id, file) \
    __asm__(FACE_IN ".globl " FACE_SYM #id "\n.balign 4\n" FACE_SYM #id ":\n.incbin \"" file "\"\n.globl " FACE_SYM #id "_end\n" FACE_SYM #id "_end:\n.byte 0\n.balign 4\n" FACE_OUT); \
    extern const unsigned char id[], id##_end[];

/* job and sex, or who; add a line for each new painting (prepare.py first, and
 * looks.py for a player, whose skin and hair take the colours that were picked) */
#define HERO_FACES(X) \
    X(J_RED, 1, "hero-red-mage-man") \
    X(J_RED, 0, "hero-red-mage-woman") \
    X(J_VANGUARD, 1, "hero-vanguard-man") \
    X(J_VANGUARD, 0, "hero-vanguard-woman") \
    X(J_DUELIST, 1, "hero-duelist-man") \
    X(J_DUELIST, 0, "hero-duelist-woman") \
    X(J_MENDER, 1, "hero-mender-man") \
    X(J_MENDER, 0, "hero-mender-woman") \
    X(J_KINDLER, 1, "hero-kindler-man") \
    X(J_KINDLER, 0, "hero-kindler-woman") \
    X(J_STRIDER, 1, "hero-strider-man") \
    X(J_STRIDER, 0, "hero-strider-woman")
#define FOLK_FACES(X) \
    X(N_WREN, "wren") \
    X(N_CAPTAIN, "captain-ysolde") \
    X(N_SMITH, "bram") \
    X(N_PEDLAR, "pell") \
    X(N_INN, "orla") \
    X(N_TAM, "old-tam") \
    X(N_STABLE, "hollis") \
    X(N_MAUD, "maud") \
    X(N_INNIS, "innis") \
    X(N_ALDITH, "aldith") \
    X(N_JOSS, "joss") \
    X(N_NELL, "nell") \
    X(N_HOB, "hob") \
    X(N_MARGET, "marget") \
    X(N_EVANDER, "evander") \
    X(N_BRAN, "bran") \
    X(N_THEA, "thea") \
    X(N_DUNSTAN, "dunstan") \
    X(N_PETRA, "petra") \
    X(N_NESSA, "nessa") \
    X(N_IDONY, "idony") \
    X(N_PERRIN, "perrin") \
    X(N_SELA, "sela") \
    X(N_GAR, "gar") \
    X(N_TOBIN, "tobin") \
    X(N_FENNA, "fenna") \
    X(N_BRIONY, "briony") \
    X(N_ODILE, "odile") \
    X(N_RUFUS, "rufus") \
    X(N_OSRIC, "osric") \
    X(N_TILDA, "tilda") \
    X(N_WAT, "wat") \
    X(N_ALDER, "alder") \
    X(N_COLM, "colm") \
    X(N_MORWEN, "morwen") \
    X(N_MERCY, "mercy") \
    X(SP_WARDEN, "toll-warden") \
    X(SP_CREDITOR, "the-creditor") \
    X(SP_EDRIC, "edric")

#define X(job, man, file) FACE(face_##job##_##man, "faces/" file ".png") FACE(look_##job##_##man, "faces/" file "-look.png")
HERO_FACES(X)
#undef X
#define X(who, file) FACE(face_##who, "faces/" file ".png")
FOLK_FACES(X)
#undef X

static SDL_Surface *face_png(const unsigned char *a, const unsigned char *b) {
    SDL_Surface *s = IMG_Load_RW(SDL_RWFromConstMem(a, (int)(b - a)), 1), *c = s ? SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ARGB8888, 0) : NULL;
    SDL_FreeSurface(s);
    return c;
}
/* they are painted with sand-coloured skin and chestnut hair; l: red where the skin is, green where the hair is */
static void face_dye(SDL_Surface *s, const SDL_Surface *l, const Look *k) {
    u32 to = HSKIN[k->skin % 5], was = HSKIN[1], hue = HHAIR[k->hair % 6];
    int skin = k->skin % 5 != 1, hair = k->hair % 6 != 1, dark = k->hair % 6 == 0;
    if (s->w != l->w || s->h != l->h) return;
    for (int y = 0; y < s->h; y++) {
        u32 *p = (u32 *)((u8 *)s->pixels + y * s->pitch);
        const u32 *m = (const u32 *)((const u8 *)l->pixels + y * l->pitch);
        for (int x = 0; x < s->w; x++) {
            float a = skin ? (m[x] >> 16 & 255) / 255.0f : 0, b = hair ? (m[x] >> 8 & 255) / 255.0f : 0, li = 0;
            if (a + b <= 0) continue;
            u32 out = p[x] & 0xff000000u;
            if (b > 0) li = (0.30f * (p[x] >> 16 & 255) + 0.59f * (p[x] >> 8 & 255) + 0.11f * (p[x] & 255)) / 95;
            float d = b > 0 ? powf(li, dark ? 0.9f : 0.85f) : 0;
            for (int i = 16; i >= 0; i -= 8) {
                float c = (float)(p[x] >> i & 255), h = (float)(hue >> i & 255);
                c += c * ((float)(to >> i & 255) / (float)(was >> i & 255) - 1) * a;
                h = li < 1 || dark ? h * d : h + (255 - h) * fminf(1, (li - 1) * 0.45f);      /* the shine goes towards white */
                c += (h - c) * b;
                out |= (u32)fmaxf(0, fminf(255, c)) << i;
            }
            p[x] = out;
        }
    }
}
/* the painting of one of the world's people, or for who < 0 of a player who looks like this; NULL: none */
static SDL_Texture *face_of(int who, const Look *k, int *w, int *h) {
    const unsigned char *a = NULL, *b = NULL, *c = NULL, *d = NULL;
#define X(job_, man, file) if (who < 0 && k->job == job_ && is_man(k) == man) { a = face_##job_##_##man; b = face_##job_##_##man##_end; c = look_##job_##_##man; d = look_##job_##_##man##_end; }
    HERO_FACES(X)
#undef X
#define X(who_, file) if (who == who_) { a = face_##who_; b = face_##who_##_end; }
    FOLK_FACES(X)
#undef X
    SDL_Surface *s = a ? face_png(a, b) : NULL, *l = s && c ? face_png(c, d) : NULL;
    if (!s) return NULL;
    if (l) face_dye(s, l, k);
    SDL_Texture *t = SDL_CreateTextureFromSurface(eg.ren, s);
    if (t) { SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear); *w = s->w; *h = s->h; }
    SDL_FreeSurface(l); SDL_FreeSurface(s);
    return t;
}
#endif
