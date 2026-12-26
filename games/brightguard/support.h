/* Support the game: where to buy its maker a coffee. The address as a code for the camera of a phone, since a
 * handheld has no browser; a computer or a tablet can open the page itself. Nothing in the game depends on it. */
#ifndef VW_SUPPORT_H
#define VW_SUPPORT_H
#define SUPPORT_URL "buymeacoffee.com/wilsonsamiano"
enum { CODE_N = 29 };
/* "https://" SUPPORT_URL, a row of the code to a number, the lowest bit on the left. Another address needs another code. */
static const u32 SUPPORT_CODE[CODE_N] = {0x1fdf3b7f, 0x10452d41, 0x17453e5d, 0x1742fd5d, 0x1749ea5d, 0x104c5441, 0x1fd5557f, 0x000e0700, 0x1a43baed, 0x11ef1b90,
    0x0c2540fa, 0x11fc3190, 0x0602054d, 0x1c4fe6bf, 0x1cde50d8, 0x0810ad1d, 0x0b3405fb, 0x0e92a780, 0x05a583e5, 0x046e9b8c, 0x07fe32ea, 0x1f176300, 0x0b5e297f,
    0x03108941, 0x05f25a5d, 0x1327ed5d, 0x1482535d, 0x0a516441, 0x08fcd37f};
static int can_browse(void) {
#if defined(VW_APP) && SDL_VERSION_ATLEAST(2, 0, 14)
    return !getenv("BRIGHTGUARD_EMBER");
#else
    return 0;
#endif
}
/* 1 once it is closed */
static int support_page(void) {
    static SDL_Rect open_at;
    static int failed;
    int k = 6, q = CODE_N * k + 8 * k, w = upright ? eg.w - 24 : 614, h = upright ? q + 236 : q + 76, x = (eg.w - w) / 2, y = (eg.h - h) / 2, go = can_browse(), hit = 0;
    window(x, y, w, h, "Support the game");
    int cx = upright ? eg.w / 2 - q / 2 : x + 18, cy = y + 48, tx = upright ? x + 18 : cx + q + 20, tw = upright ? w - 36 : x + w - 18 - tx, ty = upright ? cy + q + 12 : cy + 2;
    eg_rect(cx, cy, q, q, RGB(255, 255, 255));          /* (four empty squares all round it belong to the code) */
    for (int j = 0; j < CODE_N; j++) for (int i = 0; i < CODE_N; i++) if (SUPPORT_CODE[j] >> i & 1) eg_rect(cx + (i + 4) * k, cy + (j + 4) * k, k, k, RGB(0, 0, 0));
    ty += wrap(eg.f_small, "Brightguard is free. If you enjoy it, you can buy its maker a coffee.", tx, ty, tw, INK, 1) + 8;
    ty += wrap(eg.f_small, go ? "Scan the code with a phone, or open the page here." : "Scan the code with the camera of a phone.", tx, ty, tw, SOFT, 1) + 8;
    ty += wrap(eg.f_small, SUPPORT_URL, tx, ty, tw, GOLD, 1) + 8;
    if (failed) wrap(eg.f_tiny, "No browser answered. The code still works.", tx, ty, tw, SOFT, 1);
    if (go && touch_on) {
        open_at = (SDL_Rect){tx, y + h - 48, tw, 36};
        eg_rect(open_at.x, open_at.y, open_at.w, open_at.h, RGB(90, 70, 120)); eg_text(eg.f_small, "Open the page", open_at.x + open_at.w / 2, open_at.y + 7, INK, 1);
        hit = tap_x >= open_at.x && tap_x < open_at.x + open_at.w && tap_y >= open_at.y && tap_y < open_at.y + open_at.h;
    } else eg_text(eg.f_small, touch_on ? "Tap to close" : hint_text(go ? "A  Open the page     B  Close" : "B  Close"), upright ? eg.w / 2 : tx, y + h - 30, SOFT, upright ? 1 : 0);
    if (go && (eg_ok() || hit)) {
        tap_x = -1; snd_ok();
#if defined(VW_APP) && SDL_VERSION_ATLEAST(2, 0, 14)
        failed = SDL_OpenURL("https://" SUPPORT_URL) != 0;
#endif
        return 0;
    }
    if (eg_back() || (!go && eg_ok()) || tap_x >= 0) { tap_x = -1; failed = 0; snd_back(); return 1; }
    return 0;
}
#endif
