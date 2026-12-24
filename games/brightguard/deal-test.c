/* Swaps under every kind of accident (deal.h): three devices trade and buy
 * from each other while connections, devices and the one that holds the world
 * drop out at random moments, messages arrive late or never, and saving fails.
 * Whatever happens, once all three have been in one world again, together they
 * have exactly the goods and marks they began with.
 *   cc -O1 -I../common -o /tmp/deal-test deal-test.c -lm && /tmp/deal-test [rounds] [seed] */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static long ends[4];
#define DEAL_ENDED(over, live) (ends[over]++, ends[2] += !(live))
#include "sim.h"

#define ND 3
static u32 seed = 1;
static u32 rnd(u32 n) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed % n; }
static struct { char file[CHARTXT]; Char me; int on, conn, ver, st, asked, shop_n; Ware w[NSHOP]; int shop_who; } D[ND];
static double now = 10;

static Conn *cn(int d) { return &W.c[D[d].conn]; }
static int file_save(int d, const Char *c) { if (rnd(12) == 0) return 0; char_text(c, D[d].file, CHARTXT); return 1; }
static int join(int d) {                                /* from its file, as after a start; 1 when in */
    int i = 0;
    while (i < LEN(W.c) && W.c[i].used) i++;
    Conn *c = &W.c[i];
    memset(c, 0, sizeof *c); c->used = 1; c->fd = BADSOCK; c->heard = W.now;
    if (!char_parse(&D[d].me, D[d].file)) { puts("bad file"); puts(D[d].file); exit(1); }
    Msg m; m_begin(&m, C_HELLO); w16(&m, VW_PROTO); w32(&m, vw_rules); wstr(&m, D[d].file); m_send(&m, &c->in);
    D[d].on = 1; D[d].conn = i; D[d].st = 0; D[d].shop_who = -1;
    return 1;
}
static void hear(int d, int max) {                      /* the device reads what has come */
    static u8 tmp[4096];
    Conn *c = cn(d);
    Rd r;
    int t;
    if (!D[d].on || !c->used) return;
    while (max-- && (t = m_take(&c->out, tmp, &r)) > 0) switch (t) {
    case S_CHAR: { char s[CHARTXT + 1]; Char q; rstr(&r, s, sizeof s); u32 no = r32(&r); int must = r8(&r); if (r.bad || !char_parse(&q, s)) { printf("bad char %d: %s\n", r.bad, s); exit(1); } D[d].me = q; if ((must || rnd(4) == 0) && file_save(d, &q) && must) { Msg m; m_begin(&m, C_SAVED); w32(&m, no); m_send(&m, &c->in); } break; }
    case S_TRADE: { int st = r8(&r); r8(&r); D[d].ver = r16(&r); if (st == TR_ASKED) D[d].asked = 1; else D[d].st = st; break; }
    case S_SHOP: { D[d].shop_who = r8(&r); D[d].shop_n = r8(&r); for (int i = 0; i < D[d].shop_n && i < NSHOP; i++) { D[d].w[i].item = (u8)r8(&r); D[d].w[i].n = (u8)r8(&r); D[d].w[i].price = r32(&r); } break; }
    }
}
static void part(int d) { if (!D[d].on) return; if (rnd(2)) hear(d, (int)rnd(6)); if (rnd(2)) file_save(d, &D[d].me); if (cn(d)->used) leave(cn(d)); D[d].on = 0; }     /* some of it still arrived; it saved once more, or the power went */
static void world_ends(int kindly) {
    if (kindly) { deals_stop(); for (int d = 0; d < ND; d++) if (D[d].on && cn(d)->used && cn(d)->ready) { send_char(cn(d)); if (rnd(4)) hear(d, 99); } }
    for (int d = 0; d < ND; d++) if (D[d].on) { if (!kindly && rnd(2)) hear(d, (int)rnd(6)); if (rnd(2)) file_save(d, &D[d].me); D[d].on = 0; }
    memset(&W, 0, sizeof W); W.lst = W.udp = BADSOCK;
    Realm rl = {0, 0};
    sim_start("test", 0, &rl, 0.4f);
    W.now = now;
}
static void act(int d) {
    Conn *c = cn(d);
    int o = (d + 1 + (int)rnd(ND - 1)) % ND;
    Msg m;
    if (!D[d].on || !c->used || !c->ready || c->in.n > 30000 || !D[o].on || !cn(o)->used) return;
    int e = cn(o)->ent, it = 1 + (int)rnd(NITEMS - 1);
    switch (rnd(9)) {
    case 0: case 1: m_begin(&m, C_TRADE); w8(&m, TO_ASK); w8(&m, e); break;
    case 2: case 3: m_begin(&m, C_TRADE); w8(&m, TO_OFFER); w32(&m, rnd(3) ? rnd(200) : 0); { int n = (int)rnd(5); w8(&m, n); for (int i = 0; i < n; i++) { w8(&m, 1 + (int)rnd(NITEMS + 3)); w8(&m, (int)rnd(30)); } } break;
    case 4: case 5: m_begin(&m, C_TRADE); w8(&m, TO_AGREE); w16(&m, D[d].ver); break;
    case 6: m_begin(&m, C_SHOP); w8(&m, SO_PRICE); w8(&m, it); w8(&m, (int)rnd(9)); w32(&m, 1 + rnd(40)); break;
    case 7: m_begin(&m, C_SHOP); w8(&m, SO_LOOK); w8(&m, e); break;
    default: if (D[d].shop_who < 0 || !D[d].shop_n) return; { Ware *w = &D[d].w[rnd((u32)D[d].shop_n)]; m_begin(&m, C_SHOP); w8(&m, SO_BUY); w8(&m, D[d].shop_who); w8(&m, w->item); w8(&m, 1 + (int)rnd(w->n)); w32(&m, w->price); }
    }
    m_send(&m, &c->in);
}
static void run(int ticks) { while (ticks--) { now += TICK; sim_update(now, TICK); for (int i = FIRSTMOB; i < MAXENT; i++) W.e[i].type = E_NONE; } }
static void count(long *g) { memset(g, 0, sizeof(long) * NITEMS); for (int d = 0; d < ND; d++) { Char c; char_parse(&c, D[d].file); for (int i = 1; i < NITEMS; i++) g[i] += c.bag[i]; g[0] += c.marks; for (int k = 0; k < NHELD; k++) if (c.held[k].a) { ends[3]++; for (int i = 0; i < c.held[k].ngive; i++) g[c.held[k].give[i].item] += c.held[k].give[i].n; g[0] += c.held[k].pay; } } }

int main(int argc, char **argv) {
    int rounds = argc > 1 ? atoi(argv[1]) : 3000;
    if (argc > 2) seed = (u32)atoi(argv[2]) | 1;
    long first[NITEMS], last[NITEMS];
    static const char *const nm[] = {"Ada", "Ben Two", "Cay"};
    make_worlds();
    W.lst = W.udp = BADSOCK;
    for (int d = 0; d < ND; d++) { Char c; char_new(&c, nm[d], 1000u + (u32)d, 77u * (u32)(d + 1)); for (int i = 1; i < NITEMS; i++) c.bag[i] = (u8)(8 + d); c.marks = 5000; char_text(&c, D[d].file, CHARTXT); }
    count(first);
    world_ends(0);
    for (int n = 0; n < rounds; n++) {
        for (int k = 0; k < 400; k++) {
            int d = (int)rnd(ND);
            u32 q = rnd(100);
            if (!D[d].on) { if (q < 40) join(d); }
            else if (rnd(60) == 0) part(d);
            else if (rnd(150) == 0) world_ends(rnd(2) != 0);
            else if (q < 55) act(d);
            else hear(d, 1 + (int)rnd(20));
            for (int i = 0; i < ND; i++) if (D[i].on && !cn(i)->used) D[i].on = 0;
            run((int)rnd(4));
            if (rnd(200) == 0) run(170);                 /* nobody answers for a while */
        }
        /* all three meet, and everything is read and saved */
        for (int d = 0; d < ND; d++) if (!D[d].on) join(d);
        for (int k = 0; k < 900; k++) { run(1); for (int d = 0; d < ND; d++) hear(d, 99); }
        for (int d = 0; d < ND; d++) { hear(d, 99); char_text(&D[d].me, D[d].file, CHARTXT); if (nheld(&cn(d)->c) || nheld(&D[d].me)) { printf("round %d: %s still holds something\n", n, nm[d]); return 1; } for (int i = 0; i < NDONE; i++) if (cn(d)->c.done[i].a) { printf("round %d: %s remembers something\n", n, nm[d]); return 1; } }
        count(last);
        for (int i = 0; i < NITEMS; i++) if (first[i] != last[i]) { printf("round %d: %s: %ld became %ld\n", n, i ? ITEMS[i].name : "marks", first[i], last[i]); return 1; }
    }
    printf("%d rounds: nothing lost, nothing doubled. %ld handed over, %ld called back, %ld settled only after meeting again.\n", rounds, ends[1], ends[0], ends[2]);
    return 0;
}
