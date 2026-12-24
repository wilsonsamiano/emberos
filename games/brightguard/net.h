/* The wire: messages in byte buffers, and sockets that never block.
 * The player's own world uses the same buffers without a socket, so playing
 * alone and playing together run the same code. */
#ifndef VW_NET_H
#define VW_NET_H
#include "data.h"
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET Sock;
#define BADSOCK INVALID_SOCKET
#define sock_close closesocket
#define sock_again() (WSAGetLastError() == WSAEWOULDBLOCK || WSAGetLastError() == WSAEINPROGRESS)
static void sock_nb(Sock s) { u_long on = 1; ioctlsocket(s, FIONBIO, &on); }
static void net_start(void) { WSADATA d; WSAStartup(MAKEWORD(2, 2), &d); }
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
typedef int Sock;
#define BADSOCK (-1)
#define sock_close close
#define sock_again() (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS)
static void sock_nb(Sock s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
static void net_start(void) { signal(SIGPIPE, SIG_IGN); }
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#define VW_UDP 55440
#define VW_TCP 55441
#define BUFSZ 65536

typedef struct { u8 b[BUFSZ]; int n; } Buf;
/* one message: 2 bytes length (of the rest), 1 byte type, then the fields */
typedef struct { u8 d[4096]; int n, bad; } Msg;
static void m_begin(Msg *m, int type) { m->n = 3; m->bad = 0; m->d[2] = (u8)type; }
static void w8(Msg *m, int v) { if (m->n + 1 > (int)sizeof m->d) { m->bad = 1; return; } m->d[m->n++] = (u8)v; }
static void w16(Msg *m, int v) { w8(m, v & 255); w8(m, v >> 8 & 255); }
static void w32(Msg *m, u32 v) { w16(m, (int)(v & 65535)); w16(m, (int)(v >> 16)); }
static void wstr(Msg *m, const char *s) { size_t n = strlen(s); if (n > 2800) n = 2800; w16(m, (int)n); for (size_t i = 0; i < n; i++) w8(m, s[i]); }
static int m_send(Msg *m, Buf *b) {
    if (m->bad || b->n + m->n > BUFSZ) return 0;
    m->d[0] = (u8)((m->n - 2) & 255); m->d[1] = (u8)((m->n - 2) >> 8);
    memcpy(b->b + b->n, m->d, (size_t)m->n); b->n += m->n;
    return 1;
}
typedef struct { const u8 *d; int n, at, bad; } Rd;            /* reading past the end gives zeros and sets bad */
static int r8(Rd *r) { if (r->at >= r->n) { r->bad = 1; return 0; } return r->d[r->at++]; }
static int r16(Rd *r) { int a = r8(r); return a | r8(r) << 8; }
static u32 r32(Rd *r) { u32 a = (u32)r16(r); return a | (u32)r16(r) << 16; }
static void rstr(Rd *r, char *out, int max) {
    int n = r16(r), k = 0;
    if (n > r->n - r->at) { r->bad = 1; n = 0; }
    for (int i = 0; i < n; i++) { int c = r8(r); if (k < max - 1) out[k++] = (char)c; }
    out[k] = 0;
}
/* take the next whole message out of a buffer: its type, 0 when there is none, -1 when it makes no sense */
static int m_take(Buf *b, u8 *tmp, Rd *r) {
    if (b->n < 3) return 0;
    int len = b->b[0] | b->b[1] << 8;
    if (len < 1 || len > 4094) return -1;
    if (b->n < len + 2) return 0;
    memcpy(tmp, b->b + 2, (size_t)len);
    b->n -= len + 2;
    memmove(b->b, b->b + len + 2, (size_t)b->n);
    *r = (Rd){tmp + 1, len - 1, 0, 0};
    return tmp[0];
}
/* move bytes between a socket and the buffers; 0 when the other side is gone */
static int sock_pump(Sock s, Buf *in, Buf *out) {
    while (in->n < BUFSZ) {
        int k = (int)recv(s, (char *)in->b + in->n, (size_t)(BUFSZ - in->n), 0);
        if (k == 0) return 0;
        if (k < 0) { if (sock_again()) break; return 0; }
        in->n += k;
    }
    while (out->n > 0) {
        int k = (int)send(s, (const char *)out->b, (size_t)out->n, MSG_NOSIGNAL);
        if (k < 0) { if (sock_again()) break; return 0; }
        if (k == 0) break;
        out->n -= k;
        memmove(out->b, out->b + k, (size_t)out->n);
    }
    return 1;
}
static Sock tcp_listen(int port) {
    Sock s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == BADSOCK) return BADSOCK;
    int on = 1;
#ifndef _WIN32
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&on, sizeof on);
#else
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&on, sizeof on);
#endif
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons((u16)port); a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0 || listen(s, 8) != 0) { sock_close(s); return BADSOCK; }
    sock_nb(s);
    return s;
}
static void sock_quick(Sock s) { int on = 1; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof on); setsockopt(s, SOL_SOCKET, SO_KEEPALIVE, (const char *)&on, sizeof on); sock_nb(s); }
/* start connecting to "address" or "address:port" (a number address, so that nothing waits for a name lookup) */
static Sock tcp_connect(const char *where) {
    char h[64];
    int port = VW_TCP;
    snprintf(h, sizeof h, "%s", where);
    char *c = strchr(h, ':');
    if (c) { *c = 0; port = atoi(c + 1); }
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons((u16)port);
    if (port <= 0 || port > 65535 || inet_pton(AF_INET, h, &a.sin_addr) != 1) return BADSOCK;
    Sock s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == BADSOCK) return BADSOCK;
    sock_quick(s);
    if (connect(s, (struct sockaddr *)&a, sizeof a) != 0 && !sock_again()) { sock_close(s); return BADSOCK; }
    return s;
}
/* 1 connected, 0 not yet, -1 refused */
static int tcp_ready(Sock s) {
    fd_set w, x;
    FD_ZERO(&w); FD_ZERO(&x); FD_SET(s, &w); FD_SET(s, &x);
    struct timeval tv = {0, 0};
    if (select((int)s + 1, NULL, &w, &x, &tv) <= 0) return 0;
    int e = 0;
    socklen_t n = sizeof e;
    getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&e, &n);
    return e || FD_ISSET(s, &x) ? -1 : 1;
}
static Sock udp_open(int port) {
    Sock s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s == BADSOCK) return s;
    int on = 1;
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof on);
#ifndef _WIN32
    if (port) setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&on, sizeof on);
#endif
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons((u16)port); a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0) { sock_close(s); return BADSOCK; }
    sock_nb(s);
    return s;
}
/* this device's address on its network (0 when it has none); nothing is sent */
static u32 my_address(void) {
    Sock s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s == BADSOCK) return 0;
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(9); a.sin_addr.s_addr = htonl(0xC0000201u);     /* 192.0.2.1: an address reserved for examples */
    u32 r = 0;
    socklen_t n = sizeof a;
    if (connect(s, (struct sockaddr *)&a, sizeof a) == 0 && getsockname(s, (struct sockaddr *)&a, &n) == 0) r = ntohl(a.sin_addr.s_addr);
    sock_close(s);
    return r;
}

/* ---------- finding worlds on the same network ---------- */
typedef struct { char addr[32], name[32]; int players, max, same; double seen; } Found;
static Found found[12];
static int nfound, find_at;
static Sock find_sock = BADSOCK;
static double find_next;
/* asks everyone at once, and also every address of this network one by one:
   firewalls such as Omarchy's let an answer in only from a device we wrote to */
static void find_tick(double now) {
    if (find_sock == BADSOCK) { find_sock = udp_open(0); if (find_sock == BADSOCK) return; }
    static const char ask[] = "VESPERWOLD?";            /* the first name of the game, so that older versions still show up and can be told to update */
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(VW_UDP);
    u32 me = my_address();
    if (now >= find_next) {
        find_next = now + 3; find_at = 1;
        a.sin_addr.s_addr = htonl(INADDR_BROADCAST);
        sendto(find_sock, ask, sizeof ask - 1, 0, (struct sockaddr *)&a, sizeof a);
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        sendto(find_sock, ask, sizeof ask - 1, 0, (struct sockaddr *)&a, sizeof a);
    }
    for (int k = 0; me && k < 8 && find_at < 255; k++, find_at++) {
        a.sin_addr.s_addr = htonl((me & 0xFFFFFF00u) | (u32)find_at);
        if (find_at != (int)(me & 255)) sendto(find_sock, ask, sizeof ask - 1, 0, (struct sockaddr *)&a, sizeof a);
    }
    for (;;) {
        u8 d[128];
        struct sockaddr_in f;
        socklen_t fl = sizeof f;
        int n = (int)recvfrom(find_sock, (char *)d, sizeof d, 0, (struct sockaddr *)&f, &fl);
        if (n <= 0) break;
        Rd r = {d, n, 0, 0};
        if (r8(&r) != 'V' || r8(&r) != 'W') continue;
        int same = r16(&r) == VW_PROTO;
        same &= r32(&r) == vw_rules;
        int pl = r8(&r), mx = r8(&r), port = r16(&r);
        char nm[32], ip[24], at[32];
        rstr(&r, nm, sizeof nm);
        if (r.bad) continue;
        inet_ntop(AF_INET, &f.sin_addr, ip, sizeof ip);
        snprintf(at, sizeof at, "%s:%d", ip, port);
        int i = 0;
        while (i < nfound && strcmp(found[i].addr, at)) i++;
        if (i == nfound) { if (nfound >= LEN(found)) continue; nfound++; }
        for (char *c = nm; *c; c++) if ((u8)*c < 32) *c = '?';
        snprintf(found[i].addr, sizeof found[i].addr, "%s", at);
        snprintf(found[i].name, sizeof found[i].name, "%s", nm);
        found[i].players = pl; found[i].max = mx; found[i].same = same; found[i].seen = now;
    }
    for (int i = 0; i < nfound; i++) if (now - found[i].seen > 10) { found[i] = found[--nfound]; i--; }
}
#endif
