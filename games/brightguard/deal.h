/* Goods and marks going from one player to another: face to face (both offer,
 * both agree) and at a bazaar (a player's own goods, with prices on them).
 *
 * The two characters are saved on two devices, and either device, or the one
 * that holds the world, can drop out at any moment. So that nothing is ever
 * lost or doubled, a swap goes in steps, and each device has saved a step
 * before the next one is taken:
 *
 *   1. Put aside. What each gives leaves the bag and is kept in the
 *      character's file as "held", together with what it will get for it.
 *   2. Handed over. Once both files say so, each gets the other's goods, and
 *      keeps the swap's number among its "done" ones.
 *   3. Forgotten. Once the other's file no longer waits, the number can go.
 *
 * Whoever is cut off between 1 and 2 doesn't know how it ended. The other one
 * does: if the number is among their done ones it was handed over; if both
 * still hold, it can be handed over now; and if they know nothing of it, it
 * never happened and all goes back. So it is settled as soon as the two are in
 * one world again, whoever holds that world. Until then the goods stay held. */
#ifndef VW_DEAL_H
#define VW_DEAL_H
#define DEAL_REACH 84.0f        /* how close two have to stand */
#define DEAL_WAIT 8.0           /* seconds for both to have put their goods aside */
#define PURSE 999999u
#ifndef DEAL_ENDED
#define DEAL_ENDED(over, live) ((void)0)              /* deal-test.c counts them */
#endif
enum { TR_OFF, TR_ASKED, TR_OPEN };
enum { TO_ASK = 1, TO_LEAVE, TO_OFFER, TO_AGREE };                      /* what C_TRADE asks for */
enum { SO_PRICE = 1, SO_LOOK, SO_AWAY, SO_BUY };                        /* and C_SHOP */

/* others know a character by this; its id is a secret */
static int pub(const Char *c) { return (int)(fnv(fnv(2166136261u, "face", 4), c->id, strlen(c->id)) & 0x3fffffff) | 1; }
static int needed(const Char *c, int it) {              /* worn, or the first tool of a trade */
    if (c->arm == it || c->charm == it) return 1;
    for (int j = 0; j < NJOBS; j++) if (c->weap[j] == it || START_WEAPON[j] == it) return 1;
    return 0;
}
static int can_part(int it) { return it > 0 && it < NITEMS && ITEMS[it].price && it != I_CLOTH; }     /* the story's gifts stay with you */
static int spare(const Char *c, int it) { return can_part(it) ? clampi(c->bag[it] - needed(c, it), 0, 99) : 0; }
static int ware_left(const Char *c, const Ware *w) { int s = spare(c, w->item); return s < w->n ? s : w->n; }
static int has_shop(const Char *c) { for (int i = 0; i < NSHOP; i++) if (c->shop[i].n && ware_left(c, &c->shop[i])) return 1; return 0; }
static int nheld(const Char *c) { int n = 0; for (int i = 0; i < NHELD; i++) n += c->held[i].a != 0; return n; }

static Conn *who_is(int peer) { for (int i = 0; i < LEN(W.c); i++) if (W.c[i].used && W.c[i].ready && pub(&W.c[i].c) == peer) return &W.c[i]; return NULL; }
/* this change has to be in the player's file before the next step */
static void must_save(Conn *c) { c->changed = c->hurry = 1; c->need = c->sent_no + 1; }
static int has_saved(const Conn *c) { return c->saved_no >= c->need; }
static int held_at(const Char *c, int a, int b) { for (int i = 0; i < NHELD; i++) if (a && c->held[i].a == a && c->held[i].b == b) return i; return -1; }
static int done_at(const Char *c, int a, int b) { for (int i = 0; i < NDONE; i++) if (a && c->done[i].a == a && c->done[i].b == b) return i; return -1; }
static void done_drop(Char *c, int i) { memmove(c->done + i, c->done + i + 1, sizeof(Done) * (size_t)(NDONE - 1 - i)); memset(&c->done[NDONE - 1], 0, sizeof(Done)); }
static void done_add(Char *c, const Held *h) {
    int i = 0;
    if (done_at(c, h->a, h->b) >= 0) return;
    while (i < NDONE && c->done[i].a) i++;
    if (i == NDONE) { done_drop(c, 0); i--; }
    c->done[i] = (Done){h->a, h->b, h->peer};
}
static void goods_text(const Good *g, int n, u32 marks, char *o, int max) {
    int k = 0;
    *o = 0;
    for (int i = 0; i < n && k < max; i++) k += snprintf(o + k, (size_t)(max - k), g[i].n > 1 ? "%s%d %s" : "%s%.0d%s", k ? ", " : "", g[i].n > 1 ? g[i].n : 0, ITEMS[g[i].item].name);
    if (marks && k < max) k += snprintf(o + k, (size_t)(max - k), "%s%u marks", k ? ", " : "", marks);
    if (!k) snprintf(o, (size_t)max, "nothing");
}
/* the end of a swap for one of the two: handed over, or everything back */
static void deal_end(Conn *c, int k, int over) {
    Char *h = &c->c;
    Held q = h->held[k];
    char s[150];
    DEAL_ENDED(over, c->live[k] > 0);
    memset(&h->held[k], 0, sizeof q); c->live[k] = 0;
    const Good *g = over ? q.get : q.give;
    int n = over ? q.nget : q.ngive;
    u32 m = over ? q.paid : q.pay;
    for (int i = 0; i < n; i++) h->bag[g[i].item] = (u8)clampi(h->bag[g[i].item] + g[i].n, 0, 99);
    h->marks += m;
    if (over) {
        done_add(h, &q);
        if (q.sale) for (int i = 0; i < NSHOP; i++) if (h->shop[i].n && h->shop[i].item == q.give[0].item) { h->shop[i].n -= (u8)clampi(q.give[0].n, 0, h->shop[i].n); if (!h->shop[i].n) memset(&h->shop[i], 0, sizeof(Ware)); }
        char t[150];
        goods_text(q.get, q.nget, q.paid, s, sizeof s); goods_text(q.give, q.ngive, q.pay, t, sizeof t);
        if (q.sale) inform(c, LC_GOOD, "%s bought %s at your bazaar for %u marks.", q.with, t, q.paid);
        else if (q.nget || q.paid) inform(c, LC_GOOD, "You got %s from %s.", s, q.with); else inform(c, LC_GOOD, "You gave %s to %s.", t, q.with);
    } else if (!q.sale) inform(c, LC_BAD, "Nothing changed hands with %s. Everything is back with you.", q.with);
    must_save(c);
}
/* what stands in the way of giving this away, or of taking it */
static const char *cant_give(const Char *c, const Good *g, int n, u32 m) { if (c->marks < m) return "marks"; for (int i = 0; i < n; i++) if (spare(c, g[i].item) < g[i].n) return ITEMS[g[i].item].name; return NULL; }
static const char *cant_take(const Char *c, const Good *g, int n, u32 m) { u32 all = c->marks + m; for (int i = 0; i < NHELD; i++) all += c->held[i].pay + c->held[i].paid; if (all > PURSE) return "marks"; for (int i = 0; i < n; i++) if (room_for(c, g[i].item) < g[i].n) return ITEMS[g[i].item].name; return NULL; }
static int unsettled(const Conn *c) {                   /* the last swap is still being written down */
    for (int i = 0; i < NHELD; i++) if (c->c.held[i].a && (c->live[i] || who_is(c->c.held[i].peer))) return 1;
    for (int i = 0; i < NDONE; i++) if (c->c.done[i].a && who_is(c->c.done[i].peer)) return 1;
    return 0;
}
static void put_aside(Conn *c, const Conn *to, int a, int b, const Good *g, int n, u32 m, const Good *w, int nw, u32 mw, int sale) {
    Char *h = &c->c;
    int k = 0;
    while (h->held[k].a) k++;
    Held *q = &h->held[k];
    memset(q, 0, sizeof *q);
    q->a = a; q->b = b; q->peer = pub(&to->c); q->pay = m; q->paid = mw; q->ngive = (u8)n; q->nget = (u8)nw; q->sale = (u8)sale;
    for (int i = 0; i < n; i++) q->give[i] = g[i];
    for (int i = 0; i < nw; i++) q->get[i] = w[i];
    snprintf(q->with, sizeof q->with, "%s", to->c.name);
    for (int i = 0; i < n; i++) h->bag[g[i].item] -= g[i].n;
    h->marks -= m;
    c->live[k] = W.now > 0 ? W.now : 0.001;
    must_save(c);
}
/* x gives gx and mx, y gives gy and my. 0 when it can't be, and both have been told why */
static int swap(Conn *x, const Good *gx, int nx, u32 mx, Conn *y, const Good *gy, int ny, u32 my, int sale) {
    const char *no;
    if (x == y || unsettled(x) || unsettled(y)) { inform(x, LC_SYS, "One moment: the last trade is still being saved."); return 0; }
    if (nheld(&x->c) >= NHELD || nheld(&y->c) >= NHELD) { Conn *f = nheld(&x->c) >= NHELD ? x : y; inform(x, LC_BAD, "%s has too many trades still waiting for others to come back.", f->c.name); if (!sale) inform(y, LC_BAD, "%s has too many trades still waiting for others to come back.", f->c.name); return 0; }
    for (int s = 0; s < 2; s++) {
        Conn *c = s ? y : x, *o = s ? x : y;
        if ((no = cant_give(&c->c, s ? gy : gx, s ? ny : nx, s ? my : mx))) { inform(c, LC_BAD, "You don't have enough %s for that.", no); if (!sale || c != x) inform(o, LC_BAD, "%s doesn't have enough %s for that any more.", c->c.name, no); return 0; }
        if ((no = cant_take(&c->c, s ? gx : gy, s ? nx : ny, s ? mx : my))) { inform(c, LC_BAD, "You can't carry that much more %s.", no); if (!sale || c != x) inform(o, LC_BAD, "%s can't carry that much more %s.", c->c.name, no); return 0; }
    }
    int a = 1 + (int)(whash((u32)(frnd() * 1e9f), (u32)pub(&x->c), (u32)time(NULL)) & 0x3ffffffe), b = (int)(whash((u32)(frnd() * 1e9f), (u32)pub(&y->c), (u32)W.tick) & 0x3fffffff);
    put_aside(x, y, a, b, gx, nx, mx, gy, ny, my, 0);
    put_aside(y, x, a, b, gy, ny, my, gx, nx, mx, sale);
    return 1;
}

/* ---------- face to face ---------- */
static void tell_trade(Conn *c, int st, int with) {
    Conn *o = st == TR_OPEN ? conn_of(with) : NULL;
    if (st == TR_OPEN && !o) st = TR_OFF;
    Msg m; m_begin(&m, S_TRADE); w8(&m, st); w8(&m, with); w16(&m, c->ver); w8(&m, c->agreed); w8(&m, o ? o->agreed : 0);
    for (int s = 0; s < 2; s++) { const Conn *q = s ? o : c; w32(&m, q ? q->offer_m : 0); w8(&m, q ? q->noffer : 0); for (int i = 0; q && i < q->noffer; i++) { w8(&m, q->offer[i].item); w8(&m, q->offer[i].n); } }
    m_send(&m, &c->out);
}
static void trade_shut(Conn *c) { c->with = 0; c->agreed = 0; c->noffer = 0; c->offer_m = 0; tell_trade(c, TR_OFF, 255); }
static void trade_off(Conn *c, const char *why) {       /* called off, for both */
    Conn *o = c->with ? conn_of(c->with - 1) : NULL;
    if (!c->with) return;
    trade_shut(c);
    if (o && o->with == c->ent + 1) { trade_shut(o); if (why) inform(o, LC_SYS, why, c->c.name); }
}
static int close_by(const Conn *a, const Conn *b, float d) { const Ent *p = &W.e[a->ent], *q = &W.e[b->ent]; return p->zone == q->zone && dist(p, q) < d; }
static int hands_free(const Conn *c) { const Ent *e = &W.e[c->ent]; return !e->dead && !e->aloft && !e->engaged; }
static void on_trade_msg(Conn *c, Rd *r) {
    int op = r8(r);
    switch (op) {
    case TO_ASK: {
        Conn *o = conn_of(r8(r));
        if (r->bad || !o || o == c || c->with) return;
        if (!hands_free(c) || !close_by(c, o, DEAL_REACH)) { inform(c, LC_BAD, "Stand next to %s, with your hands free.", o->c.name); return; }
        if (o->with || !hands_free(o)) { inform(c, LC_BAD, "%s is busy just now.", o->c.name); return; }
        if (o->asked == c->ent + 1 && W.now - o->asked_at < 30) {
            o->asked = c->asked = 0; o->with = c->ent + 1; c->with = o->ent + 1; o->ver = c->ver = (c->ver + 1) & 0xffff;
            o->agreed = c->agreed = 0; o->noffer = c->noffer = 0; o->offer_m = c->offer_m = 0;
            tell_trade(c, TR_OPEN, o->ent); tell_trade(o, TR_OPEN, c->ent);
            return;
        }
        if (c->asked == o->ent + 1 && W.now - c->asked_at < 3) return;
        c->asked = o->ent + 1; c->asked_at = W.now;
        tell_trade(o, TR_ASKED, c->ent);
        inform(o, LC_SYS, "%s would like to trade with you.", c->c.name); inform(c, LC_SYS, "You ask %s to trade.", o->c.name);
        break; }
    case TO_LEAVE:
        if (c->with) { trade_off(c, "%s has stopped the trade."); return; }
        c->asked = 0;
        for (int i = 0; i < LEN(W.c); i++) if (W.c[i].used && W.c[i].ready && W.c[i].asked == c->ent + 1) { W.c[i].asked = 0; inform(&W.c[i], LC_SYS, "%s would rather not trade just now.", c->c.name); }
        break;
    case TO_OFFER: {
        Good g[NGOODS] = {{0, 0}};
        u32 marks = r32(r);
        int n = r8(r), k = 0;
        Conn *o = c->with ? conn_of(c->with - 1) : NULL;
        if (!o || n > NGOODS) return;
        for (int i = 0; i < n; i++) { int it = r8(r), q = r8(r), dup = 0; for (int j = 0; j < k; j++) dup |= g[j].item == it; if (!r->bad && !dup && can_part(it) && spare(&c->c, it) > 0 && q > 0) g[k++] = (Good){(u8)it, (u8)clampi(q, 1, spare(&c->c, it))}; }
        if (r->bad) return;
        memcpy(c->offer, g, sizeof g); c->noffer = k; c->offer_m = marks > c->c.marks ? c->c.marks : marks;
        c->agreed = o->agreed = 0; c->ver = o->ver = (c->ver + 1) & 0xffff;      /* a yes was to the offers as they were */
        tell_trade(c, TR_OPEN, o->ent); tell_trade(o, TR_OPEN, c->ent);
        break; }
    case TO_AGREE: {
        int ver = r16(r);
        Conn *o = c->with ? conn_of(c->with - 1) : NULL;
        if (r->bad || !o || ver != c->ver) return;
        if (!c->noffer && !c->offer_m && !o->noffer && !o->offer_m) { inform(c, LC_SYS, "Nobody has offered anything yet."); return; }
        c->agreed = 1;
        if (o->agreed) {
            if (swap(c, c->offer, c->noffer, c->offer_m, o, o->offer, o->noffer, o->offer_m, 0)) { trade_shut(c); trade_shut(o); return; }
            c->agreed = o->agreed = 0;
        }
        tell_trade(c, TR_OPEN, o->ent); tell_trade(o, TR_OPEN, c->ent);
        break; }
    }
}

/* ---------- a bazaar of one's own ---------- */
static void tell_shop(Conn *c) {
    Conn *o = c->looking ? conn_of(c->looking - 1) : NULL;
    if (!c->looking) return;
    if (!o || !close_by(c, o, DEAL_REACH + 30) || !hands_free(c)) { o = NULL; c->looking = 0; }
    Msg m; m_begin(&m, S_SHOP); w8(&m, o ? o->ent : 255);
    int at = m.n, n = 0;
    w8(&m, 0);
    for (int i = 0; o && i < NSHOP; i++) { const Ware *w = &o->c.shop[i]; int l = w->n ? ware_left(&o->c, w) : 0; if (l) { w8(&m, w->item); w8(&m, l); w32(&m, w->price); n++; } }
    m.d[at] = (u8)n;
    m_send(&m, &c->out);
}
static void on_shop_msg(Conn *c, Rd *r) {
    int op = r8(r);
    Char *h = &c->c;
    if (op == SO_PRICE) {                                /* this many of that, for so much each; none takes it out */
        int it = r8(r), n = r8(r), at = -1;
        u32 p = r32(r);
        if (r->bad || !can_part(it)) return;
        for (int i = 0; i < NSHOP; i++) if (h->shop[i].n && h->shop[i].item == it) at = i;
        if (!n) { if (at >= 0) { memset(&h->shop[at], 0, sizeof(Ware)); c->changed = 1; } return; }
        if (p < 1 || p > PURSE || !spare(h, it)) return;
        for (int i = 0; i < NSHOP && at < 0; i++) if (!h->shop[i].n) at = i;
        if (at < 0) { inform(c, LC_BAD, "A bazaar has room for %d kinds of things.", NSHOP); return; }
        int fresh = !has_shop(h);
        h->shop[at] = (Ware){(u8)it, (u8)clampi(n, 1, spare(h, it)), p}; c->changed = 1;
        if (fresh) inform(c, LC_GOOD, "Your bazaar is open. Others near you can buy while the game runs, also when you put it down.");
        return;
    }
    if (op == SO_AWAY) { c->looking = 0; return; }
    Conn *o = conn_of(r8(r));
    if (r->bad || !o || o == c) return;
    if (!hands_free(c) || !close_by(c, o, DEAL_REACH)) { inform(c, LC_BAD, "Stand next to %s, with your hands free.", o->c.name); return; }
    if (op == SO_LOOK) { c->looking = o->ent + 1; tell_shop(c); }
    else if (op == SO_BUY) {
        int it = r8(r), n = r8(r);
        u32 p = r32(r);
        if (r->bad || n < 1) return;
        for (int i = 0; i < NSHOP; i++) {
            const Ware *w = &o->c.shop[i];
            if (!w->n || w->item != it) continue;
            if (w->price != p || ware_left(&o->c, w) < n) break;
            if ((unsigned long long)p * (unsigned)n > PURSE) { inform(c, LC_BAD, "Nobody can carry that many marks."); return; }
            Good g = {(u8)it, (u8)n};
            swap(c, NULL, 0, p * (u32)n, o, &g, 1, 0, 1);
            tell_shop(c);
            return;
        }
        inform(c, LC_BAD, "%s has just changed that. Look again.", o->c.name); tell_shop(c);
    }
}

/* ---------- keeping it going ---------- */
/* somebody goes: what wasn't handed over yet goes back to both */
static void deals_part(Conn *c) {
    if (!c->ready) return;
    trade_off(c, "%s has left.");
    for (int k = 0; k < NHELD; k++) if (c->c.held[k].a && c->live[k]) {
        Held h = c->c.held[k];
        Conn *o = who_is(h.peer);
        int j = o ? held_at(&o->c, h.a, h.b) : -1;
        if (j >= 0) deal_end(o, j, 0);
        deal_end(c, k, 0);
    }
    for (int i = 0; i < LEN(W.c); i++) { if (W.c[i].asked == c->ent + 1) W.c[i].asked = 0; if (W.c[i].looking == c->ent + 1) { W.c[i].looking = 255; tell_shop(&W.c[i]); } }
}
static void deals_tick(Conn *c) {
    if (c->with) {
        Conn *o = conn_of(c->with - 1);
        if (!o || o->with != c->ent + 1) trade_shut(c);
        else if (!close_by(c, o, DEAL_REACH + 30) || !hands_free(c)) { inform(c, LC_SYS, "The trade with %s is off.", o->c.name); trade_off(c, "The trade with %s is off."); }
    }
    if (W.tick % 10 == 0) tell_shop(c);
    for (int k = 0; k < NHELD; k++) if (c->c.held[k].a) {
        Held h = c->c.held[k];
        Conn *o = who_is(h.peer);
        if (!o || o == c) { if (c->live[k]) deal_end(c, k, 0); continue; }
        int j = held_at(&o->c, h.a, h.b);
        if (done_at(&o->c, h.a, h.b) >= 0) deal_end(c, k, 1);
        else if (j < 0) deal_end(c, k, 0);
        else if (has_saved(c) && has_saved(o)) { deal_end(c, k, 1); deal_end(o, j, 1); }
        else if (c->live[k] && W.now - c->live[k] > DEAL_WAIT) { deal_end(c, k, 0); deal_end(o, j, 0); }
    }
    for (int i = 0; i < NDONE; i++) if (c->c.done[i].a) {
        const Done *d = &c->c.done[i];
        Conn *o = who_is(d->peer);
        if (o && o != c && held_at(&o->c, d->a, d->b) < 0 && has_saved(o)) { done_drop(&c->c, i--); c->changed = 1; }
    }
}
#endif
