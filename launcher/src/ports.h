/*
 * The Ports library: PC ports of console games rebuilt from
 * their code (Ship of Harkinian, Super Mario 64 ports, Perfect Dark, ...).
 * ports.cfg lists them; the ones not installed yet show under Ports as .eport
 * files (share/ember/ports-get). Starting one gets it through PortMaster in
 * the background (ember-ports install); starting an installed one first
 * copies the player's own ROM to where the port wants it (ember-ports
 * prelaunch). Ember never downloads a game's files: they come from the
 * player's own ROM. On a computer the same, under PC Ports (pcports, played
 * by app:ports = "ember-ports run"), from each project's GitHub releases
 * (share/ember/ports-get-pc). Included by main.c.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_PORTS_H
#define EMBER_PORTS_H

static pid_t ep_pid;                    /* ember-ports install */
static char ep_title[96];
static Uint32 ep_next;

static const char *ep_status_file(void) { return env_or("EMBER_PORTS_STATUS", RP("/tmp/ember-ports.status")); }

static void ep_status(char *word, size_t wn, char *text, size_t tn) {
    char line[256] = "";
    FILE *f = fopen(ep_status_file(), "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\r\n")] = 0;
    char *sp = strchr(line, ' ');
    if (sp) *sp++ = 0;
    snprintf(word, wn, "%s", line);
    snprintf(text, tn, "%s", sp ? sp : "");
}

/* the games folders, for finding the player's ROM */
static void ep_env(void) {
    char r[PATH_LEN * 3];
    int n = snprintf(r, sizeof r, "%s", G.roms_dir);
    for (int i = 0; i < G.nroots && n > 0 && (size_t)n < sizeof r; i++)
        if (root_mounted(G.roots[i])) n += snprintf(r + n, sizeof r - (size_t)n, ":%s", G.roots[i]);
    setenv("EMBER_ROOTS", r, 1);
    setenv("EMBER_PORTS_STATUS", ep_status_file(), 1);
}

/* before a game in Ports starts: 1 = don't start it (a message is up) */
static int eport_check(int sys, const char *rom) {
    if (strcmp(G.systems[sys].core, DESKTOP ? "app:ports" : "port")) return 0;
    if (ep_pid > 0) {
        char w[16], t[200];
        ep_status(w, sizeof w, t, sizeof t);
        toast(t[0] ? t : "A port is being installed");
        return 1;
    }
    ep_env();
    char out[256], *argv[] = {"ember-ports", "prelaunch", (char *)rom, NULL};
    int rc = cmd_capture(argv, out, sizeof out);
    out[strcspn(out, "\r\n")] = 0;
    if (rc == 0 || rc == 127 || rc < 0) return 0;        /* ready, or not one of ours */
    if (rc != 10) { toast(out[0] ? out : "This port can't start"); G.toast_until = SDL_GetTicks() + 6000; return 1; }
    /* not installed yet: get it */
    if (!DESKTOP && strcmp(G.wstate, "COMPLETED")) { toast("Connect to Wi-Fi to get this game"); return 1; }
    snprintf(ep_title, sizeof ep_title, "%s", out[0] ? out : "the port");
    char id[64] = "";
    FILE *f = fopen(rom, "r");
    if (f) { if (!fgets(id, sizeof id, f)) id[0] = 0; fclose(f); }
    id[strcspn(id, "\r\n")] = 0;
    unlink(ep_status_file());
    pid_t pid = fork();
    if (pid == 0) {
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
        execlp("ember-ports", "ember-ports", "install", id, (char *)NULL);
        _exit(127);
    }
    if (pid > 0) {
        ep_pid = pid;
        char m[160];
        snprintf(m, sizeof m, "Getting %s. It can take a few minutes", ep_title);
        toast(m);
        ep_next = SDL_GetTicks() + 3000;
    } else toast("Could not start the download");
    return 1;
}

/* called often from the main loop: progress, and the end of an install */
static void refresh_systems(void);
static void eport_reap(void) {
    if (ep_pid <= 0) return;
    char w[16], t[200];
    if (waitpid(ep_pid, NULL, WNOHANG) == ep_pid) {
        ep_pid = 0;
        ep_status(w, sizeof w, t, sizeof t);
        if (!strcmp(w, "done")) refresh_systems();
        else if (!t[0]) snprintf(t, sizeof t, "Could not get %s", ep_title);
        toast(t);
        G.toast_until = SDL_GetTicks() + 6000;
        return;
    }
    if (!SDL_TICKS_PASSED(SDL_GetTicks(), ep_next)) return;
    ep_next = SDL_GetTicks() + 3000;
    ep_status(w, sizeof w, t, sizeof t);
    if (!strcmp(w, "running") && t[0]) toast(t);
}

#endif
