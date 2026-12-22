/*
 * ember-glinfo: what OpenGL ES and SDL2 this handheld gives a port.
 *
 * Some ports need OpenGL ES 3.1 and the system's SDL2 (the GameCube and Wii
 * ports, "Starlet": Galaxy, Sunshine, Luigi's Mansion). This opens an
 * OpenGL ES context with no window (EGL's surfaceless platform, so it works
 * while the launcher has the screen) and prints, one per line:
 *
 *   GL_VERSION=OpenGL ES 3.1 Mesa ...
 *   GL_RENDERER=Mali-G31 (Panfrost)
 *   GLES=3.1                  the newest version a context opened for
 *   SDL2=2.30.9               the system's libSDL2, or "missing"
 *
 * Exit 0 when OpenGL ES 3.1 works, 1 when only older, 2 when none.
 * Called by ember-portmaster info. The libraries are opened at run time,
 * so building it needs no GL headers.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <dlfcn.h>
#include <stdio.h>
#include <stdint.h>

typedef void *EGLDisplay, *EGLContext, *EGLConfig, *EGLSurface;
typedef int32_t EGLint;
typedef unsigned EGLBoolean, EGLenum;
#define EGL_NONE 0x3038
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_OPENGL_ES2_BIT 0x0004
#define EGL_OPENGL_ES3_BIT 0x0040
#define EGL_OPENGL_ES_API 0x30A0
#define EGL_CONTEXT_MAJOR_VERSION 0x3098
#define EGL_CONTEXT_MINOR_VERSION 0x30FB
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02

static void *sym(void *lib, const char *n) { return lib ? dlsym(lib, n) : NULL; }

int main(void) {
    /* SDL2 */
    void *sdl = dlopen("libSDL2-2.0.so.0", RTLD_NOW);
    void (*sdl_ver)(unsigned char *) = (void (*)(unsigned char *))sym(sdl, "SDL_GetVersion");
    if (sdl_ver) {
        unsigned char v[3] = {0, 0, 0};
        sdl_ver(v);
        printf("SDL2=%u.%u.%u\n", v[0], v[1], v[2]);
    } else printf("SDL2=missing\n");

    void *egl = dlopen("libEGL.so.1", RTLD_NOW | RTLD_GLOBAL);
    void *gles = dlopen("libGLESv2.so.2", RTLD_NOW | RTLD_GLOBAL);
    if (!egl || !gles) { printf("GLES=none\nwhy=%s\n", dlerror()); return 2; }
    EGLDisplay (*get_platform_display)(EGLenum, void *, const intptr_t *) = sym(egl, "eglGetPlatformDisplay");
    EGLDisplay (*get_display)(void *) = sym(egl, "eglGetDisplay");
    EGLBoolean (*init)(EGLDisplay, EGLint *, EGLint *) = sym(egl, "eglInitialize");
    EGLBoolean (*bind_api)(EGLenum) = sym(egl, "eglBindAPI");
    EGLBoolean (*choose)(EGLDisplay, const EGLint *, EGLConfig *, EGLint, EGLint *) = sym(egl, "eglChooseConfig");
    EGLContext (*create)(EGLDisplay, EGLConfig, EGLContext, const EGLint *) = sym(egl, "eglCreateContext");
    EGLBoolean (*make_current)(EGLDisplay, EGLSurface, EGLSurface, EGLContext) = sym(egl, "eglMakeCurrent");
    EGLBoolean (*destroy)(EGLDisplay, EGLContext) = sym(egl, "eglDestroyContext");
    const unsigned char *(*get_string)(unsigned) = sym(gles, "glGetString");
    if (!get_display || !init || !bind_api || !choose || !create || !make_current || !get_string) {
        printf("GLES=none\nwhy=EGL is incomplete\n");
        return 2;
    }
    EGLDisplay dpy = get_platform_display ? get_platform_display(EGL_PLATFORM_SURFACELESS_MESA, NULL, NULL) : NULL;
    EGLint ma, mi;
    if (!dpy || !init(dpy, &ma, &mi)) {
        dpy = get_display(NULL);
        if (!dpy || !init(dpy, &ma, &mi)) { printf("GLES=none\nwhy=no EGL display\n"); return 2; }
    }
    bind_api(EGL_OPENGL_ES_API);
    static const int tries[][2] = {{3, 2}, {3, 1}, {3, 0}, {2, 0}};
    for (unsigned i = 0; i < sizeof tries / sizeof *tries; i++) {
        EGLint cattr[] = {EGL_RENDERABLE_TYPE, tries[i][0] >= 3 ? EGL_OPENGL_ES3_BIT : EGL_OPENGL_ES2_BIT, EGL_NONE};
        EGLConfig cfg = NULL;
        EGLint n = 0;
        if (!choose(dpy, cattr, &cfg, 1, &n) || n < 1) cfg = NULL;   /* (surfaceless: none is fine) */
        EGLint xattr[] = {EGL_CONTEXT_MAJOR_VERSION, tries[i][0], EGL_CONTEXT_MINOR_VERSION, tries[i][1], EGL_NONE};
        EGLContext ctx = create(dpy, cfg, NULL, xattr);
        if (!ctx) continue;
        if (!make_current(dpy, NULL, NULL, ctx)) { destroy(dpy, ctx); continue; }
        const unsigned char *v = get_string(GL_VERSION), *r = get_string(GL_RENDERER);
        printf("GL_VERSION=%s\nGL_RENDERER=%s\nGLES=%d.%d\n", v ? (const char *)v : "?", r ? (const char *)r : "?", tries[i][0], tries[i][1]);
        make_current(dpy, NULL, NULL, NULL);
        destroy(dpy, ctx);
        return tries[i][0] > 3 || (tries[i][0] == 3 && tries[i][1] >= 1) ? 0 : 1;
    }
    printf("GLES=none\nwhy=no OpenGL ES context\n");
    return 2;
}
