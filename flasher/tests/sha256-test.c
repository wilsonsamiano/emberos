/* SHA-256 against the FIPS 180-4 examples, fed in odd-sized pieces. */
#include "../src/sha256.h"
#include <stdio.h>
#include <string.h>

static int check(const char *msg, size_t reps, const char *want) {
    sha256_ctx c;
    uint8_t d[32];
    char hex[65];
    sha256_init(&c);
    size_t n = strlen(msg);
    for (size_t r = 0; r < reps; r++)
        for (size_t i = 0; i < n; i += 7) sha256_update(&c, msg + i, n - i < 7 ? n - i : 7);
    sha256_final(&c, d);
    sha256_hex(d, hex);
    if (strcmp(hex, want)) { printf("FAIL %s\n  got  %s\n  want %s\n", msg, hex, want); return 1; }
    return 0;
}

int main(void) {
    int bad = 0;
    bad += check("", 1, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    bad += check("abc", 1, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    bad += check("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 1,
                 "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    bad += check("a", 1000000, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    printf(bad ? "sha256: %d failed\n" : "sha256: ok\n", bad);
    return bad != 0;
}
