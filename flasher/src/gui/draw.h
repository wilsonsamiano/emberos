/* Drawing for the window app: Ember's colours, rounded panels, text.
 * Everything is laid out on a 960x600 page that is scaled to the window,
 * and drawn at the window's real resolution so text stays sharp.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef EF_DRAW_H
#define EF_DRAW_H
#include <SDL.h>

typedef struct { Uint8 r, g, b, a; } Col;

/* the launcher's "Ember" theme */
#define C_BG      ((Col){18, 16, 20, 255})
#define C_PANEL   ((Col){30, 27, 34, 255})
#define C_PANEL2  ((Col){42, 38, 47, 255})
#define C_ACCENT  ((Col){255, 122, 48, 255})
#define C_ACCENT2 ((Col){255, 186, 73, 255})
#define C_TEXT    ((Col){240, 234, 228, 255})
#define C_DIM     ((Col){150, 140, 135, 255})
#define C_FAINT   ((Col){90, 84, 88, 255})
#define C_GOOD    ((Col){98, 204, 112, 255})
#define C_BAD     ((Col){255, 84, 84, 255})
#define C_ON_ACCENT ((Col){30, 18, 10, 255})

#define PAGE_W 960.0f
#define PAGE_H 600.0f

enum { AL_LEFT, AL_CENTER, AL_RIGHT };

/* font: a .ttf; logo: a 32-bit BMP with transparency (may be NULL) */
int d_init(SDL_Renderer *r, const char *font, const char *logo);
void d_quit(void);
/* call at the start of every frame: works out the page's scale */
void d_frame(void);
/* page coordinates of a point in window pixels (for the mouse) */
void d_to_page(int wx, int wy, float *px, float *py);
/* where the pointer is, in page coordinates */
void d_pointer(float *px, float *py);
/* draw only inside this box, until d_clip_off() */
void d_clip(float x, float y, float w, float h);
void d_clip_off(void);
Col d_mix(Col a, Col b, float t);
Col d_alpha(Col c, Uint8 a);

void d_round(float x, float y, float w, float h, float rad, Col c);
/* a rounded box with a border of width bw */
void d_round_border(float x, float y, float w, float h, float rad, float bw, Col c);
/* soft shadow / glow round a box */
void d_glow(float x, float y, float w, float h, float rad, float spread, Col c);
void d_rect(float x, float y, float w, float h, Col c);
void d_circle(float cx, float cy, float r, Col c);
/* an arc of a ring from angle a0 to a1 (radians, 0 = up, clockwise) */
void d_arc(float cx, float cy, float r, float thick, float a0, float a1, Col c);
void d_line(float x0, float y0, float x1, float y1, float thick, Col c);
void d_logo(float x, float y, float h);

/* text; returns its width. size is in page points. */
float d_text(const char *s, float x, float y, float size, Col c, int align);
float d_text_w(const char *s, float size);
/* wraps to width w; returns the height used */
float d_text_wrap(const char *s, float x, float y, float w, float size, Col c, int align);
/* shortens s with "..." to fit w */
void d_fit(const char *s, float size, float w, char *out, size_t n);

#endif
