/*
 * CRC32 (zip/No-Intro style) and MD5, small and dependency-free, for the
 * BIOS check (bios.h) and ember-romcheck (romcheck.c).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_HASHES_H
#define EMBER_HASHES_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#if defined(__GNUC__)
#define EH_FN static __attribute__((unused))
#else
#define EH_FN static
#endif

/* ---------- CRC32 (IEEE 802.3, reflected, as zip and DAT files use) ---------- */
static uint32_t eh_crc_tab[8][256];
EH_FN void eh_crc_init(void) {
    if (eh_crc_tab[0][1]) return;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        eh_crc_tab[0][i] = c;
    }
    for (int t = 1; t < 8; t++)
        for (int i = 0; i < 256; i++)
            eh_crc_tab[t][i] = (eh_crc_tab[t - 1][i] >> 8) ^ eh_crc_tab[0][eh_crc_tab[t - 1][i] & 0xFF];
}
/* crc = 0 to start; feed the result back in for the next piece */
EH_FN uint32_t eh_crc32(uint32_t crc, const unsigned char *p, size_t n) {
    eh_crc_init();
    crc = ~crc;
    while (n >= 8) {                       /* slicing-by-8: fast enough on an A53 */
        uint32_t a = crc ^ ((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24);
        uint32_t b = (uint32_t)p[4] | (uint32_t)p[5] << 8 | (uint32_t)p[6] << 16 | (uint32_t)p[7] << 24;
        crc = eh_crc_tab[7][a & 0xFF] ^ eh_crc_tab[6][(a >> 8) & 0xFF] ^ eh_crc_tab[5][(a >> 16) & 0xFF] ^ eh_crc_tab[4][a >> 24] ^
              eh_crc_tab[3][b & 0xFF] ^ eh_crc_tab[2][(b >> 8) & 0xFF] ^ eh_crc_tab[1][(b >> 16) & 0xFF] ^ eh_crc_tab[0][b >> 24];
        p += 8; n -= 8;
    }
    while (n--) crc = eh_crc_tab[0][(crc ^ *p++) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

/* ---------- MD5 (RFC 1321) ---------- */
typedef struct { uint32_t a, b, c, d; uint64_t len; unsigned char buf[64]; size_t nbuf; } EhMd5;

#define EH_F(x, y, z) (((x) & (y)) | (~(x) & (z)))
#define EH_G(x, y, z) (((x) & (z)) | ((y) & ~(z)))
#define EH_H(x, y, z) ((x) ^ (y) ^ (z))
#define EH_I(x, y, z) ((y) ^ ((x) | ~(z)))
#define EH_ROT(x, n) (((x) << (n)) | ((x) >> (32 - (n))))

EH_FN void eh_md5_block(EhMd5 *m, const unsigned char *p) {
    static const uint32_t K[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
        0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
        0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
        0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
    static const int S[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                              5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
                              4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                              6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
    uint32_t w[16];
    for (int i = 0; i < 16; i++)
        w[i] = (uint32_t)p[i * 4] | (uint32_t)p[i * 4 + 1] << 8 | (uint32_t)p[i * 4 + 2] << 16 | (uint32_t)p[i * 4 + 3] << 24;
    uint32_t a = m->a, b = m->b, c = m->c, d = m->d;
    for (int i = 0; i < 64; i++) {
        uint32_t f;
        int g;
        if (i < 16) { f = EH_F(b, c, d); g = i; }
        else if (i < 32) { f = EH_G(b, c, d); g = (5 * i + 1) & 15; }
        else if (i < 48) { f = EH_H(b, c, d); g = (3 * i + 5) & 15; }
        else { f = EH_I(b, c, d); g = (7 * i) & 15; }
        uint32_t t = d;
        d = c;
        c = b;
        b = b + EH_ROT(a + f + K[i] + w[g], S[i]);
        a = t;
    }
    m->a += a; m->b += b; m->c += c; m->d += d;
}

EH_FN void eh_md5_init(EhMd5 *m) {
    m->a = 0x67452301; m->b = 0xefcdab89; m->c = 0x98badcfe; m->d = 0x10325476;
    m->len = 0; m->nbuf = 0;
}

EH_FN void eh_md5_add(EhMd5 *m, const unsigned char *p, size_t n) {
    m->len += n;
    if (m->nbuf) {
        size_t k = 64 - m->nbuf < n ? 64 - m->nbuf : n;
        memcpy(m->buf + m->nbuf, p, k);
        m->nbuf += k; p += k; n -= k;
        if (m->nbuf == 64) { eh_md5_block(m, m->buf); m->nbuf = 0; }
    }
    while (n >= 64) { eh_md5_block(m, p); p += 64; n -= 64; }
    if (n) { memcpy(m->buf, p, n); m->nbuf = n; }
}

/* 32 lowercase hex digits and a 0 into out[33] */
EH_FN void eh_md5_hex(EhMd5 *m, char out[33]) {
    uint64_t bits = m->len * 8;
    unsigned char pad = 0x80, zero = 0, lenb[8];
    eh_md5_add(m, &pad, 1);
    while (m->nbuf != 56) eh_md5_add(m, &zero, 1);
    for (int i = 0; i < 8; i++) lenb[i] = (unsigned char)(bits >> (8 * i));
    eh_md5_add(m, lenb, 8);
    uint32_t v[4] = {m->a, m->b, m->c, m->d};
    static const char *hx = "0123456789abcdef";
    for (int i = 0; i < 16; i++) {
        unsigned char byte = (unsigned char)(v[i / 4] >> (8 * (i % 4)));
        out[i * 2] = hx[byte >> 4];
        out[i * 2 + 1] = hx[byte & 15];
    }
    out[32] = 0;
}
#undef EH_F
#undef EH_G
#undef EH_H
#undef EH_I
#undef EH_ROT
#endif
