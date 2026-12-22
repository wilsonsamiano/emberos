/*
 * Settings > Library > Steam games for your handheld: the player's own Steam
 * games that have a PortMaster version an Ember handheld can run (Steam
 * itself can't). ember-steamports finds them, gets the port from PortMaster
 * and works out which of the game's files it wants (steam-ports.cfg); they
 * go over Wi-Fi with "Send to another Ember" (send.h), or straight to the
 * handheld's card when it is in this computer. The port's package lands in
 * ports/autoinstall, which the handheld installs by itself (ports.h).
 * Computers only, and not Windows yet (ember-steamports is Python).
 * Included by main.c after send.h.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_STEAMPORT_H
#define EMBER_STEAMPORT_H

enum { SPS_READY, SPS_BUSY, SPS_BUILD, SPS_VERSION, SPS_ABSENT };
typedef struct {
    char id[64], title[96], cmd[96], beta[48], build[12], app[24], note[200], pic[PATH_LEN];
    int state;
    long long size;
} SteamPort;

enum { SPJ_NONE, SPJ_LIST, SPJ_PREPARE, SPJ_COPY };
static SteamPort *stp;
static int stp_n, stp_cap, stp_sel, stp_top, stp_job, stp_listed;
static pf_pid stp_pid;
static Uint32 stp_next, stp_relist;
static char stp_card[PATH_LEN];           /* an Ember card in this computer, or "" */
static int stp_q_job;                     /* asked for while the list was being read: right after it */
static char stp_q_id[64];
static char stp_want[24];                 /* the app to select once the list is in */
static char stp_err[256];                 /* why there is no list */
static enum Screen stp_ret = SCR_SETTINGS;
static SDL_Texture *stp_tex;
static char stp_tex_for[PATH_LEN];
static unsigned stp_tex_gen;

static const char *stp_status_file(void) { return RP("/tmp/ember-steamports.status"); }
static const char *stp_list_file(void) { return RP("/tmp/ember-steamports.tsv"); }
static const char *stp_plan_file(void) { return RP("/tmp/ember-steamports.plan"); }

static void stp_status(char *word, size_t wn, char *text, size_t tn) {
    char line[320] = "";
    FILE *f = fopen(stp_status_file(), "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\r\n")] = 0;
    char *sp = strchr(line, ' ');
    if (sp) *sp++ = 0;
    snprintf(word, wn, "%s", line);
    snprintf(text, tn, "%s", sp ? sp : "");
}

static void stp_read(void) {
    FILE *f = fopen(stp_list_file(), "r");
    if (!f) return;
    char keep[64] = "";
    if (stp_sel < stp_n) snprintf(keep, sizeof keep, "%s", stp[stp_sel].id);
    stp_n = 0;
    static char line[PATH_LEN + 1024];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        SteamPort it;
        memset(&it, 0, sizeof it);
        char *p = line, st[16], sz[24];
        gt_field(&p, it.id, sizeof it.id);
        gt_field(&p, st, sizeof st);
        gt_field(&p, it.title, sizeof it.title);
        gt_field(&p, sz, sizeof sz);
        gt_field(&p, it.cmd, sizeof it.cmd);
        gt_field(&p, it.beta, sizeof it.beta);
        gt_field(&p, it.build, sizeof it.build);
        gt_field(&p, it.app, sizeof it.app);
        gt_field(&p, it.note, sizeof it.note);
        gt_field(&p, it.pic, sizeof it.pic);
        if (!it.id[0]) continue;
        it.state = !strcmp(st, "ready") ? SPS_READY : !strcmp(st, "busy") ? SPS_BUSY : !strcmp(st, "build") ? SPS_BUILD
                 : !strcmp(st, "version") ? SPS_VERSION : SPS_ABSENT;
        it.size = atoll(sz);
        if (stp_n >= stp_cap) {
            int nc = stp_cap ? stp_cap * 2 : 64;
            SteamPort *ni = realloc(stp, (size_t)nc * sizeof *ni);
            if (!ni) break;
            stp = ni;
            stp_cap = nc;
        }
        stp[stp_n++] = it;
    }
    fclose(f);
    if (stp_sel >= stp_n) stp_sel = stp_n ? stp_n - 1 : 0;
    int found = !stp_want[0];
    for (int i = 0; i < stp_n; i++) {
        if (stp_want[0] ? !strcmp(stp[i].app, stp_want) : !strcmp(stp[i].id, keep)) { stp_sel = i; found = 1; break; }
    }
    if (!found) toast("There is no handheld version of this game");
    stp_want[0] = 0;
}

static void stp_find_card(void) {
    char out[PATH_LEN] = "", *argv[] = {"ember-steamports", "cards", NULL};
    stp_card[0] = 0;
    if (cmd_capture(argv, out, sizeof out) != 0) return;
    out[strcspn(out, "\r\n")] = 0;
    snprintf(stp_card, sizeof stp_card, "%s", out);
}

static int stp_start(int job, const char *id) {
    if (stp_pid > 0) return 0;
    setenv("EMBER_DATA", G.data_dir, 1);
    setenv("EMBER_STEAMPORTS_LIST", stp_list_file(), 1);
    setenv("EMBER_STEAMPORTS_PLAN", stp_plan_file(), 1);
    setenv("EMBER_STEAMPORTS_STATUS", stp_status_file(), 1);
    unlink(stp_status_file());
    char *argv[5] = {"ember-steamports", job == SPJ_LIST ? "list" : job == SPJ_PREPARE ? "prepare" : "copy", (char *)id,
                     job == SPJ_COPY ? stp_card : NULL, NULL};
    pf_pid pid = pf_spawn(argv, PF_QUIET);
    if (pid <= 0) { toast("Could not start ember-steamports"); return 0; }
    stp_pid = pid;
    stp_job = job;
    stp_next = SDL_GetTicks() + 2500;
    return 1;
}

static void steamport_open(void) {
    if (!HAVE_GET || !DESKTOP) { toast("Not in this version of Ember yet"); return; }
    stp_ret = G.screen;
    G.screen = SCR_STEAMPORT;
    stp_err[0] = 0;
    stp_find_card();
    stp_start(SPJ_LIST, NULL);
}

/* X on a Steam game > Put it on your handheld */
static void steamport_open_game(const char *path) {
    char app[24] = "";
    FILE *f = fopen(path, "r");
    if (f) { if (!fgets(app, sizeof app, f)) app[0] = 0; fclose(f); }
    app[strcspn(app, "\r\n")] = 0;
    snprintf(stp_want, sizeof stp_want, "%s", app);
    steamport_open();
}

static void steamport_row(char *out, size_t n) {
    out[0] = 0;
    if (stp_pid <= 0 || stp_job == SPJ_LIST) return;
    char w[16], t[256];
    stp_status(w, sizeof w, t, sizeof t);
    snprintf(out, n, "%s", t[0] ? t : tr("Working..."));
}

/* called often from the main loop: progress, and the end of a job */
static void steamport_reap(void) {
    if (stp_pid <= 0) {
        /* what Steam finishes in the meantime shows up by itself */
        if (G.screen == SCR_STEAMPORT && SDL_TICKS_PASSED(SDL_GetTicks(), stp_relist)) { stp_find_card(); stp_start(SPJ_LIST, NULL); stp_relist = SDL_GetTicks() + 15000; }
        return;
    }
    char w[16], t[256];
    if (!pf_done(stp_pid, NULL)) {
        if (stp_job == SPJ_LIST || !SDL_TICKS_PASSED(SDL_GetTicks(), stp_next)) return;
        stp_next = SDL_GetTicks() + 2500;
        stp_status(w, sizeof w, t, sizeof t);
        if (G.screen != SCR_STEAMPORT && !strcmp(w, "running") && t[0]) toast(t);
        return;
    }
    int job = stp_job;
    stp_pid = 0;
    stp_job = SPJ_NONE;
    stp_relist = SDL_GetTicks() + 15000;
    stp_status(w, sizeof w, t, sizeof t);
    int ok = !strcmp(w, "done");
    if (job == SPJ_LIST) {
        stp_listed = 1;
        if (ok) { stp_err[0] = 0; stp_read(); }
        else { stp_n = 0; snprintf(stp_err, sizeof stp_err, "%s", t[0] ? t : tr("Couldn't read Steam's games")); }
        if (stp_q_job && G.screen == SCR_STEAMPORT) stp_start(stp_q_job, stp_q_id);
        stp_q_job = SPJ_NONE;
        return;
    }
    if (ok && job == SPJ_PREPARE) {
        if (G.screen == SCR_STEAMPORT) snd_open_plan(stp_plan_file());
        return;                                     /* (they left the screen: nothing is sent) */
    }
    toast(t[0] ? t : "That didn't work");
    G.toast_until = SDL_GetTicks() + 9000;
}

static const char *stp_state_name(const SteamPort *p) {
    switch (p->state) {
    case SPS_READY: return "Ready to send";
    case SPS_BUSY: return "Steam is still downloading it";
    case SPS_BUILD: return p->beta[0] ? "Needs an older version" : "Needs another build";
    case SPS_VERSION: return "Needs a certain version";
    default: return "Not installed on this computer";
    }
}

/* what the player does next, in words */
static void stp_help(const SteamPort *p, char *out, size_t n) {
    const char *os = !strcmp(p->build, "linux") ? "Linux" : !strcmp(p->build, "mac") ? "Mac" : "Windows";
    char m[600] = "";
    switch (p->state) {
    case SPS_READY:
        snprintf(m, sizeof m, "%s", tr("It goes to the handheld over Wi-Fi and installs there by itself, under Ports. The handheld needs PortMaster."));
        break;
    case SPS_BUSY: snprintf(m, sizeof m, "%s", tr("It can go to the handheld when Steam is done.")); break;
    case SPS_BUILD:
    case SPS_VERSION:
        if (p->beta[0]) snprintf(m, sizeof m, tr("In Steam: the game's Properties, then Betas, and choose \"%s\"."), p->beta);
        else if (p->cmd[0]) snprintf(m, sizeof m, "%s\n%s", tr("Steam's console has it: open it from here, paste this line and press Enter. The game shows as ready when Steam is done."), p->cmd);
        else if (!strcmp(p->build, "windows")) snprintf(m, sizeof m, "%s", tr("The port takes the game's Windows files. In Steam: the game's Properties, then Compatibility, and force a Proton version."));
        else snprintf(m, sizeof m, tr("The port takes the game's %s files, and Steam has other ones here."), os);
        break;
    default: snprintf(m, sizeof m, "%s", tr("Install it in Steam first.")); break;
    }
    snprintf(out, n, "%s%s%s", m, p->note[0] ? "\n" : "", p->note[0] ? tr(p->note) : "");
}

static const char *stp_label(int i, char *b, size_t n) {
    snprintf(b, n, "%s%s", stp[i].state == SPS_READY ? "\x03" : "\x04", stp[i].title);
    return b;
}

static SDL_Texture *stp_picture(const SteamPort *p) {
    if (!p->pic[0]) return NULL;
    if (stp_tex && !strcmp(stp_tex_for, p->pic) && stp_tex_gen == ren_gen) return stp_tex;
    if (stp_tex && stp_tex_gen == ren_gen) SDL_DestroyTexture(stp_tex);
    stp_tex = NULL;
    SDL_Surface *sf = load_art_cached(p->pic);
    if (!sf) return NULL;
    snprintf(stp_tex_for, sizeof stp_tex_for, "%s", p->pic);
    stp_tex_gen = ren_gen;
    stp_tex = SDL_CreateTextureFromSurface(G.ren, sf);
    SDL_FreeSurface(sf);
    return stp_tex;
}

static void draw_steamport(void) {
    int keep_w = list_w;
    list_w = SCREEN_W * 50 / 100;
    draw_list(tr("Steam games for your handheld"), stp_n, stp_sel, &stp_top, stp_label);
    list_w = keep_w;
    if (!stp_n) {
        wrap_center = 1;
        draw_wrapped(G.f_med, !stp_listed ? tr("Looking through your Steam games...") : stp_err[0] ? stp_err
                     : tr("None of your Steam games has a version for the handheld yet."), 40, 200, SCREEN_W - 80, 32, 0, 3, C_DIM);
        wrap_center = 0;
        draw_footer("B  back");
        return;
    }
    const SteamPort *p = &stp[stp_sel];
    int px = SCREEN_W * 50 / 100 + 6, pw = SCREEN_W - px - 14, y = 58, ph = 128;
    fill_round(px, y, pw, ph, 10, C_PANEL);
    SDL_Texture *t = stp_picture(p);
    if (t) draw_art(t, px + 4, y + 4, pw - 8, ph - 8);
    else draw_text(G.f_small, tr("No picture"), px + pw / 2, y + ph / 2 - 10, C_DIM, 1, pw - 20);
    y += ph + 8;
    draw_text(G.f_med, p->title, px, y, C_TEXT, 0, pw);
    y += 32;
    char line[200], sz[32];
    if (p->state == SPS_READY) { snd_size(p->size, sz, sizeof sz); snprintf(line, sizeof line, "%s  \xC2\xB7  %s", tr(stp_state_name(p)), sz); }
    else snprintf(line, sizeof line, "%s", tr(stp_state_name(p)));
    draw_text(G.f_small, line, px, y, p->state == SPS_READY ? C_ACCENT : C_ACCENT2, 0, pw);
    y += 26;
    char help[1000];
    stp_help(p, help, sizeof help);
    draw_wrapped(G.f_small, help, px, y, pw, 21, 0, (SCREEN_H - 40 - y) / 21, C_DIM);
    char foot[340];
    if (stp_pid > 0 && stp_job != SPJ_LIST) {
        char w[16], s[256];
        stp_status(w, sizeof w, s, sizeof s);
        snprintf(foot, sizeof foot, "%s     B  %s", s[0] ? s : tr("Working..."), tr(stp_job == SPJ_COPY ? "stop" : "back"));
    } else if (p->state == SPS_READY) snprintf(foot, sizeof foot, "%s", stp_card[0] ? "A  send over Wi-Fi     X  copy to the card here     B  back" : "A  send over Wi-Fi     B  back");
    else if (p->state == SPS_ABSENT) snprintf(foot, sizeof foot, "A  open in Steam     B  back");
    else if (p->cmd[0] && !p->beta[0]) snprintf(foot, sizeof foot, "A  copy the line, open Steam     B  back");
    else snprintf(foot, sizeof foot, "B  back");
    draw_footer(foot);
}

static void steamport_input(enum Action a) {
    if (a == A_UP && stp_sel > 0) stp_sel--;
    if (a == A_DOWN && stp_sel < stp_n - 1) stp_sel++;
    if (a == A_PGUP) stp_sel = stp_sel > 8 ? stp_sel - 8 : 0;
    if (a == A_PGDN) stp_sel = stp_sel + 8 < stp_n ? stp_sel + 8 : (stp_n ? stp_n - 1 : 0);
    if (a == A_BACK) {
        if (stp_pid > 0 && stp_job == SPJ_COPY) { pf_stop(stp_pid, 0); return; }     /* it takes its half-written file away */
        G.screen = stp_ret == SCR_STEAMPORT || stp_ret == SCR_SEND ? SCR_SETTINGS : stp_ret;
        return;
    }
    if (stp_sel >= stp_n || (a != A_OK && a != A_X)) return;
    const SteamPort *p = &stp[stp_sel];
    if (p->state == SPS_READY) {
        if (a == A_X && !stp_card[0]) return;
        int job = a == A_X ? SPJ_COPY : SPJ_PREPARE;
        if (stp_pid > 0 && stp_job != SPJ_LIST) { toast("Wait for this one to finish"); return; }
        if (stp_pid > 0) { stp_q_job = job; snprintf(stp_q_id, sizeof stp_q_id, "%s", p->id); }
        else stp_start(job, p->id);
        return;
    }
    if (a != A_OK) return;
    if (p->state == SPS_ABSENT) {
        char url[64];
        snprintf(url, sizeof url, "steam://nav/games/details/%s", p->app);
        if (SDL_OpenURL(url) != 0) toast("Could not open Steam");
    } else if (p->cmd[0] && !p->beta[0]) {
        if (SDL_SetClipboardText(p->cmd) != 0) toast("Could not copy the line: type it in Steam's console");
        else toast("Copied. Paste it in Steam's console and press Enter");
        G.toast_until = SDL_GetTicks() + 8000;
        if (SDL_OpenURL("steam://open/console") != 0) toast("Could not open Steam");
    }
}

#endif
