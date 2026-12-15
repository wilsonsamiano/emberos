/*
 * BIOS check: for each console, the BIOS and firmware files its emulator
 * wants, whether they are in the BIOS folder, and whether each one is a good
 * copy (its MD5 matches a known dump). Ember never downloads BIOS files: this
 * only says what is there, what is missing and where it goes.
 *
 * Names and MD5s are from libretro-database's System.dat (the list RetroArch's
 * own "Core information" checks against); which files each core needs is from
 * the libretro core docs (docs.libretro.com/library/<core>). Shared by the
 * launcher (Settings > Library > BIOS & game check, a game's info page, the
 * warning when a game starts) and works with no SDL.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_BIOS_H
#define EMBER_BIOS_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <sys/stat.h>
#include "hashes.h"

enum BiosNeedKind {
    BN_REQ,       /* games won't start without it */
    BN_ONE,       /* one of this group is needed (the entries next to it with BN_ONE) */
    BN_SOME,      /* some games need it (ext: only games with that extension) */
    BN_OPT        /* optional: a boot logo, better accuracy */
};

typedef struct {
    const char *sys;    /* " id id " systems (systems.cfg's first folder name) */
    const char *core;   /* only with this emulator/core; NULL: whichever runs the console */
    const char *files;  /* where it may be, "a|b|c": relative to the BIOS folder; "@x" = in
                           the console's games folder; a name ending in * = any file of `size` bytes in that folder */
    const char *md5;    /* known good dumps, space separated */
    int need;
    int loose;          /* another MD5 is a different version, usually fine (zip sets) */
    const char *what;   /* what it is for */
    const char *ext;    /* BN_SOME: " fds " = games with that extension need it */
    long size;          /* (names ending in *): the size every dump has */
} BiosNeed;

#define BIOS_PS2_MD5 \
    "00da1b177096cfd2532c8fa22b43e667 0bf988e9c7aaa4c051805b0fa6eb3387 0d2228e6fd4fb639c9c39d077a9ec10c 0eee5d1c779aa50e94edd168b4ebf42e " \
    "18bcaadb9ff74ed3add26cdf709fff2e 1ad977bb539fc9448a08ab276a836bbc 1b6e631b536247756287b916f9396872 1c6cd089e6c83da618fbf2a081eb4888 " \
    "21038400dc633070a78ad53090c53017 21fe4cad111f7dc0f9af29477057f88d 240d4c5ddd4b54069bdc4a3cd2faf99d 2e70ad008d4ec8549aada8002fdf42fb " \
    "3016b3dd42148a67e2c048595ca4d7ce 30d56e79d89fbddf10938fa67fe3f34e 312ad4816c232a9606e56f946bc0678a 315a4003535dfda689752cb25f24785c " \
    "32f2e4d5ff5ee11072a6bc45530f5765 352d2ff9b3f68be7e6fa7e6dd8389346 35461cecaa51712b300b2d6798825048 3e3e030c0f600442fa05b94f87a1e238 " \
    "40c11c063b3b9409aa5e4058e984e30c 463d87789c555a4a7604e97d7db545d1 491209dd815ceee9de02dbbc408c06d6 549a66d0c698635ca9fa3ab012da7129 " \
    "573f7d4a430c32b3cc0fd0c41e104bbd 5b1ba4bb914406fae75ab8e38901684d 5b1f47fbeb277c6be2fccdd6344ff2fd 5de9d0d730ff1e7ad122806335332524 " \
    "63e6fd9b3c72e0d7b920e80cf76645cd 63ead1d74893bf7f36880af81f68a82d 666018ffec65c5c7e04796081295c6c7 6e69920fa6eef8522a1d688a11e41bc6 " \
    "6f9a6feb749f0533aaae2cc45090b0ed 7200a03d51cacc4c14fcdfdbc4898431 72da56fccb8fcd77bba16d1b6f479914 80ac46fa7e77b8ab4366e86948e54f83 " \
    "80bbb237a6af9c611df43b16b930b683 815ac991d8bc3b364696bead3457de7d 81f4336c1de607dd0865011c0447052e 8359638e857c8bc18c3c18ac17d9cc3c " \
    "838544f12de9b0abc90811279ee223c8 8aa12ce243210128c5074552d3b86251 8accc3c49ac45f5ae2c5db0adc854633 8db2fbbac7413bf3e7154c1e0715e565 " \
    "91c87cb2f2eb6ce529a2360f80ce2457 929a14baca1776b00869f983aa6e14d2 93ea3bcee4252627919175ff1b16a1d9 9959ad7a8685cad66206e7752ca23f8b " \
    "a20c97c02210f16678ca3010127caf36 ab55cceea548303c22c72570cfd4dd71 acf4730ceb38ac9d8c7d8e21f2614600 acf9968c8f596d2b15f42272082513d1 " \
    "af60e6d1a939019d55e5b330d24b1c25 afde410bd026c16be605a1ae4bd651fd b107b5710042abe887c0f6175f6e94bb b1459d7446c69e3e97e6ace3ae23dd1c " \
    "b53d51edc7fc086685e31b811dc32aad b7fa11e87d51752a98b38e3e691cbf17 bb6bbc850458fff08af30e969ffd0175 bd6415094e1ce9e05daabe85de807666 " \
    "c37bce95d32b2be480f87dd32704e664 cb801b7920a7d536ba07b6534d2433ca cee06bd68c333fc5768244eae77e4495 d333558cc14561c1fdc334c75d5f37b7 " \
    "d3e81e95db25f5a86a7b7474550a2155 d3f1853a16c2ec18f3cd1ae655213308 d5ce2c7d119f563ce04bc04dbc3a323e dc69f0643a3030aaa4797501b483d6c4 " \
    "dc752f160044f2ed5fc1f4964db2a095 df63a604e8bff5b0599bd1a6c2721bd0 eb4f40fcf4911ede39c1bbfe91e7a89a eb960de68f0c0f7f9fa083e9f79d0360 " \
   "f63bc530bd7ad7c026fcd6f7bd0d9525"

static const BiosNeed BIOS_NEEDS[] = {
    /* Game Boy, Color, Advance (gambatte, mGBA): the real start-up logo */
    {" gb ", NULL, "gb_bios.bin", "32fbbd84168d3482956eb3c5051637f5", BN_OPT, 0, "Game Boy start-up logo", NULL, 0},
    {" gbc ", NULL, "gbc_bios.bin", "dbfce9db9deaa2567f6a84fde55f9680", BN_OPT, 0, "Game Boy Color start-up logo", NULL, 0},
    {" gba ", NULL, "gba_bios.bin", "a860e8c0b6d573d191e4ec7db1b1e4f6", BN_OPT, 0, "Start-up logo, a few games run better", NULL, 0},
    /* NES: the Famicom Disk System's own BIOS, for .fds disk games only */
    {" nes ", NULL, "disksys.rom", "ca30b50f880eb660a320674ed365ef7a", BN_SOME, 0, "Famicom Disk System (.fds) games", " fds ", 0},
    /* Sega (Genesis Plus GX) */
    {" md ", NULL, "bios_MD.bin", "d3293ebaaa7f4eb2a6766b68a0fb4609", BN_OPT, 0, "The SEGA start-up screen", NULL, 0},
    {" sms ", NULL, "bios_U.sms|bios.sms", "840481177270d5642a14ca71ee72844c", BN_OPT, 0, "Master System start-up (USA)", NULL, 0},
    {" sms ", NULL, "bios_E.sms", "840481177270d5642a14ca71ee72844c", BN_OPT, 0, "Master System start-up (Europe)", NULL, 0},
    {" sms ", NULL, "bios_J.sms", "24a519c53f67b00640d0048ef7089105", BN_OPT, 0, "Master System start-up (Japan)", NULL, 0},
    {" gg ", NULL, "bios.gg", "672e104c3be3a238301aceffc3b23fd6", BN_OPT, 0, "Game Gear start-up screen", NULL, 0},
    {" segacd ", NULL, "bios_CD_U.bin", "2efd74e3232ff260e371b99f84024f7f", BN_ONE, 0, "Sega CD, for USA games", NULL, 0},
    {" segacd ", NULL, "bios_CD_E.bin", "e66fa1dc5820d254611fdcdba0662372", BN_ONE, 0, "Mega-CD, for European games", NULL, 0},
    {" segacd ", NULL, "bios_CD_J.bin", "278a9397d192149e84e820ac621a8edd", BN_ONE, 0, "Mega-CD, for Japanese games", NULL, 0},
    {" sega32x ", NULL, "32X_M_BIOS.bin", "f88354ec482be09aeccd76a97bb75868", BN_OPT, 0, "32X master CPU (more accurate)", NULL, 0},
    {" sega32x ", NULL, "32X_S_BIOS.bin", "7f041b6a55cd7423a6c08a219335269e", BN_OPT, 0, "32X slave CPU (more accurate)", NULL, 0},
    {" sega32x ", NULL, "32X_G_BIOS.bin", "6a5433f6a132a2b683635819a6dcf085", BN_OPT, 0, "32X Genesis side (more accurate)", NULL, 0},
    /* PlayStation: PCSX ReARMed has a built-in BIOS, a real one is more
       compatible (memory cards, some games); Beetle PSX (the PC's sharper
       option) can't run without one */
    {" psx ", "mednafen_psx_hw", "scph5501.bin", "490f666e1afb15b7362b406ed1cea246", BN_ONE, 0, "PlayStation, USA games", NULL, 0},
    {" psx ", "mednafen_psx_hw", "scph5500.bin", "8dd7d5296a650fac7319bce665a6a53c", BN_ONE, 0, "PlayStation, Japanese games", NULL, 0},
    {" psx ", "mednafen_psx_hw", "scph5502.bin", "32736f17079d0b2b7024407c39bd3050", BN_ONE, 0, "PlayStation, European games", NULL, 0},
    {" psx ", NULL, "scph5501.bin|scph1001.bin|scph7001.bin|scph101.bin|SCPH1001.BIN",
     "490f666e1afb15b7362b406ed1cea246 924e392ed05558ffdb115408c263dccf 1e68c231d0896b7eadcad1d7d8e76129 6e3735ff4c7dc899ee98981385f6f3d0", BN_OPT, 0, "Real BIOS, USA (better compatibility)", NULL, 0},
    {" psx ", NULL, "scph5500.bin|scph1000.bin|scph3000.bin|scph3500.bin",
     "8dd7d5296a650fac7319bce665a6a53c 239665b1a3dade1b5a52c06338011044 849515939161e62f6b866f6853006780 cba733ceeff5aef5c32254f1d617fa62", BN_OPT, 0, "Real BIOS, Japan", NULL, 0},
    {" psx ", NULL, "scph5502.bin|scph1002.bin|scph7002.bin|scph7502.bin|scph5552.bin",
     "32736f17079d0b2b7024407c39bd3050 54847e693405ffeb0359c6287434cbef b9d9a0286c33dc6b7237bb13cd46fdee", BN_OPT, 0, "Real BIOS, Europe", NULL, 0},
    /* Nintendo DS (DeSmuME): built-in replacements, real ones for a few games and the firmware menu */
    {" nds ", NULL, "bios7.bin", "df692a80a5b1bc90728bc3dfc76cd948", BN_OPT, 0, "ARM7 BIOS (a few games)", NULL, 0},
    {" nds ", NULL, "bios9.bin", "a392174eb3e572fed6447e956bde4b25", BN_OPT, 0, "ARM9 BIOS (a few games)", NULL, 0},
    {" nds ", NULL, "firmware.bin", "e45033d9b0fa6b0de071292bba7c9d13", BN_OPT, 1, "DS firmware (the DS menu, your settings)", NULL, 0},
    /* Dreamcast family (Flycast): a built-in BIOS for Dreamcast, the arcade boards need theirs */
    {" dreamcast ", NULL, "dc/dc_boot.bin|dc_boot.bin", "e10c53c2f8b90bab96ead2d368858623", BN_OPT, 0, "Real Dreamcast BIOS (some games need it)", NULL, 0},
    {" dreamcast ", NULL, "dc/dc_flash.bin|dc/flash.bin|dc_flash.bin", "0a93f7940c455905bea6e392dfde92a4", BN_OPT, 1, "Dreamcast settings memory", NULL, 0},
    {" naomi ", NULL, "dc/naomi.zip|@naomi.zip", "526eda1e2a7920c92c88178789d71d84", BN_SOME, 1, "NAOMI games", NULL, 0},
    {" naomi ", NULL, "dc/awbios.zip|@awbios.zip", "85254fbe320ca82a768ec2c26bb08def", BN_SOME, 1, "Atomiswave games", NULL, 0},
    /* Neo Geo: the system's BIOS set, as a zip, beside the games or in the BIOS folder */
    {" neogeo ", NULL, "neogeo.zip|fbneo/neogeo.zip|@neogeo.zip", "00dad01abdbf8ea9e79ad2fe11bdb182", BN_REQ, 1, "Neo Geo system BIOS", NULL, 0},
    {" fbneo ", NULL, "neogeo.zip|fbneo/neogeo.zip|@neogeo.zip", "00dad01abdbf8ea9e79ad2fe11bdb182", BN_SOME, 1, "Neo Geo games", NULL, 0},
    {" fbneo ", NULL, "fbneo/pgm.zip|pgm.zip|@pgm.zip", "87cc944eef4c671aa2629a8ba48a08e0", BN_SOME, 1, "IGS PolyGame Master games", NULL, 0},
    {" mame ", NULL, "@neogeo.zip|mame2003-plus/neogeo.zip", NULL, BN_SOME, 1, "Neo Geo games", NULL, 0},
    /* PC Engine CD (Beetle PCE Fast): System Card 3 */
    {" pcenginecd ", NULL, "syscard3.pce", "38179df8f4ac870017db21ebcbf53114 0754f903b52e3b3342202bdafb13efa5", BN_REQ, 0, "System Card 3 (every CD game)", NULL, 0},
    {" pcenginecd ", NULL, "gexpress.pce", "6d2cb14fc3e1f65ceb135633d1694122", BN_OPT, 0, "Games Express CD games", NULL, 0},
    /* Atari */
    {" atari7800 ", NULL, "7800 BIOS (U).rom", "0763f1ffb006ddbe32e52d497ee848ae", BN_OPT, 0, "Atari start-up screen (USA)", NULL, 0},
    {" atari7800 ", NULL, "7800 BIOS (E).rom", "397bb566584be7b9764e7a68974c4263", BN_OPT, 0, "Atari start-up screen (Europe)", NULL, 0},
    {" lynx ", NULL, "lynxboot.img", "fcd403db69f54290b51035d82f835e7b", BN_REQ, 0, "Lynx boot ROM (every game)", NULL, 0},
    /* MSX (blueMSX): its Machines and Databases folders, from the blueMSX download */
    {" msx ", NULL, "Machines/Shared Roms/MSX.rom|Machines/Shared Roms/MSX.ROM", "364a1a579fe5cb8dba54519bcfcdac0d aa95aea2563cd5ec0a0919b44cc17d47", BN_REQ, 1, "blueMSX \"Machines\" folder", NULL, 0},
    {" msx ", NULL, "Databases/msxromdb.xml", "c0a94965701431e0df29949189e424dd", BN_REQ, 1, "blueMSX \"Databases\" folder", NULL, 0},
    /* more consoles and computers (Dec 2026) */
    {" neogeocd ", NULL, "neocd/neocd_z.rom|neocd/neocd_sz.rom|neocd/neocd_f.rom|neocd/neocd_sf.rom|neocd/neocd_t.rom|neocd/neocd_st.rom|neocd/front-sp1.bin|neocd/top-sp1.bin|neocd/neocd.bin|neocd/uni-bioscd.rom",
     NULL, BN_REQ, 1, "Neo Geo CD BIOS (any one of them, in bios/neocd)", NULL, 0},
    {" neogeocd ", NULL, "neocd/000-lo.lo|neocd/ng-lo.rom", NULL, BN_REQ, 1, "Neo Geo zoom table (000-lo.lo, in bios/neocd)", NULL, 0},
    {" pokemini ", NULL, "bios.min", "1e4fb124a3a886865acb574f388c803d", BN_OPT, 0, "Real Pokémon Mini BIOS (a built-in one works)", NULL, 0},
    {" colecovision ", NULL, "colecovision.rom|coleco.rom", "2c66f5911e5b42b8ebe113403548eee7", BN_REQ, 0, "ColecoVision BIOS (every game)", NULL, 0},
    {" intellivision ", NULL, "exec.bin", "62e761035cb657903761800f4437b8af", BN_REQ, 0, "Executive ROM (every game)", NULL, 0},
    {" intellivision ", NULL, "grom.bin", "0cd5946c6473e42e8e4c2137785e427f", BN_REQ, 0, "Graphics ROM (every game)", NULL, 0},
    {" odyssey2 ", NULL, "o2rom.bin", "562d5ebf9e030a40d6fabfc2f33139fd", BN_REQ, 0, "Odyssey 2 BIOS (every game)", NULL, 0},
    {" channelf ", NULL, "sl31253.bin", "ac9804d4c0e9d07e33472e3726ed15c3", BN_REQ, 0, "Channel F BIOS, part 1", NULL, 0},
    {" channelf ", NULL, "sl31254.bin", "da98f4bb3242ab80d76629021bb27585", BN_REQ, 0, "Channel F BIOS, part 2", NULL, 0},
    {" atari5200 ", NULL, "5200.rom", "281f20ea4320404ec820fb7ec0693b38", BN_REQ, 0, "Atari 5200 BIOS (every game)", NULL, 0},
    {" atari800 ", NULL, "ATARIXL.ROM", "06daac977823773a3eea3422fd26a703", BN_OPT, 0, "Atari XL/XE OS (a built-in one works for most)", NULL, 0},
    {" 3do ", NULL, "panafz10.bin|panafz1.bin|panafz10-norsa.bin|goldstar.bin|sanyotry.bin", NULL, BN_REQ, 1, "3DO BIOS (any one; panafz10.bin is best)", NULL, 0},
    {" amiga ", NULL, "kick34005.A500|kick40068.A1200", NULL, BN_OPT, 1, "Real Kickstart (a built-in AROS works for many)", NULL, 0},
    {" x68000 ", NULL, "keropi/iplrom.dat", NULL, BN_REQ, 1, "X68000 IPL ROM (in bios/keropi)", NULL, 0},
    {" x68000 ", NULL, "keropi/cgrom.dat", NULL, BN_REQ, 1, "X68000 font ROM (in bios/keropi)", NULL, 0},
    /* computers only (systems-desktop.cfg) */
    {" ps2 ", NULL, "*|ps2/*|pcsx2/bios/*", BIOS_PS2_MD5, BN_REQ, 1, "Any PlayStation 2 BIOS (PCSX2)", NULL, 4194304},
};
#define NBIOS_NEEDS ((int)(sizeof BIOS_NEEDS / sizeof BIOS_NEEDS[0]))

enum BiosState { BS_OK, BS_OTHER, BS_BAD, BS_CASE, BS_MISSING };

typedef struct {
    const BiosNeed *need;
    int state;              /* BiosState */
    char found[1024];       /* where it is (BS_OK/OTHER/BAD/CASE) */
    char want[160];         /* the name it should have */
} BiosRow;

/* a whole console's BIOS state, worst first */
enum BiosSys { BSYS_MISSING, BSYS_BAD, BSYS_SOME, BSYS_OPT, BSYS_OK, BSYS_NONE };

/* MD5s already worked out: a 4 MB PS2 BIOS takes a moment on a handheld */
static struct { char path[1024]; long long size, mtime; char md5[33]; } bios_md5_cache[48];
static int bios_md5_n;

static int bios_md5_file(const char *path, char out[33]) {
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) return 0;
    for (int i = 0; i < bios_md5_n; i++)
        if (bios_md5_cache[i].size == (long long)st.st_size && bios_md5_cache[i].mtime == (long long)st.st_mtime &&
            !strcmp(bios_md5_cache[i].path, path)) { memcpy(out, bios_md5_cache[i].md5, 33); return 1; }
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    EhMd5 m;
    eh_md5_init(&m);
    unsigned char buf[65536];
    size_t r;
    while ((r = fread(buf, 1, sizeof buf, f)) > 0) eh_md5_add(&m, buf, r);
    fclose(f);
    eh_md5_hex(&m, out);
    int k = bios_md5_n < (int)(sizeof bios_md5_cache / sizeof *bios_md5_cache) ? bios_md5_n++ : (int)(st.st_mtime % 48);
    snprintf(bios_md5_cache[k].path, sizeof bios_md5_cache[k].path, "%s", path);
    bios_md5_cache[k].size = (long long)st.st_size;
    bios_md5_cache[k].mtime = (long long)st.st_mtime;
    memcpy(bios_md5_cache[k].md5, out, 33);
    return 1;
}

static int bios_md5_known(const char *list, const char *md5) {
    if (!list) return 1;
    size_t n = strlen(md5);
    for (const char *p = list; (p = strstr(p, md5)); p += n)
        if ((p == list || p[-1] == ' ') && (p[n] == ' ' || !p[n])) return 1;
    return 0;
}

static int bios_is_file(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

/* name in dir in another letter case ("SCPH5501.BIN"): emulators on Linux won't see it */
static int bios_find_case(const char *dir, const char *name, char *out, size_t n) {
    char d[1024], base[256];
    const char *sl = strrchr(name, '/');
    if (sl) snprintf(d, sizeof d, "%s/%.*s", dir, (int)(sl - name), name);
    else snprintf(d, sizeof d, "%s", dir);
    snprintf(base, sizeof base, "%s", sl ? sl + 1 : name);
    DIR *dd = opendir(d);
    if (!dd) return 0;
    struct dirent *e;
    int ok = 0;
    while (!ok && (e = readdir(dd)))
        if (!strcasecmp(e->d_name, base) && strcmp(e->d_name, base)) { snprintf(out, n, "%s/%s", d, e->d_name); ok = 1; }
    closedir(dd);
    return ok;
}

/* names ending in *: the first file there of the right size, a known dump first */
static int bios_find_sized(const char *dir, const BiosNeed *nd, char *out, size_t n) {
    DIR *dd = opendir(dir);
    if (!dd) return 0;
    struct dirent *e;
    int got = 0;
    while ((e = readdir(dd))) {
        if (e->d_name[0] == '.') continue;
        char p[1024];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(p, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size != nd->size) continue;
        char md5[33];
        if (bios_md5_file(p, md5) && bios_md5_known(nd->md5, md5)) { snprintf(out, n, "%s", p); got = 2; break; }
        if (!got) { snprintf(out, n, "%s", p); got = 1; }
    }
    closedir(dd);
    return got;
}

/* one file's state. game_dirs: the console's games folders (for "@x") */
static void bios_check_one(const BiosNeed *nd, const char *bios_dir, char game_dirs[][1024], int ngd, BiosRow *row) {
    row->need = nd;
    row->state = BS_MISSING;
    row->found[0] = 0;
    char alts[512];
    snprintf(alts, sizeof alts, "%s", nd->files);
    char *save = NULL;
    int first = 1;
    for (char *a = strtok_r(alts, "|", &save); a; a = strtok_r(NULL, "|", &save), first = 0) {
        if (first) {                       /* the name to tell people */
            if (a[0] == '@') snprintf(row->want, sizeof row->want, "%s", a + 1);
            else if (!strcmp(a, "*")) snprintf(row->want, sizeof row->want, "%s", "any name");
            else snprintf(row->want, sizeof row->want, "%s", a);
        }
        size_t al = strlen(a);
        if (al && a[al - 1] == '*') {      /* any file of the right size in a folder */
            char dir[1024];
            snprintf(dir, sizeof dir, "%s/%.*s", bios_dir, (int)(al - 1), a);
            size_t dl = strlen(dir);
            if (dl && dir[dl - 1] == '/') dir[dl - 1] = 0;
            int g = bios_find_sized(dir, nd, row->found, sizeof row->found);
            if (g) { row->state = g == 2 ? BS_OK : nd->loose ? BS_OTHER : BS_BAD; return; }
            continue;
        }
        for (int k = a[0] == '@' ? 0 : -1; k < (a[0] == '@' ? ngd : 0); k++) {
            char p[1024];
            if (k < 0) snprintf(p, sizeof p, "%s/%s", bios_dir, a);
            else snprintf(p, sizeof p, "%s/%s", game_dirs[k], a + 1);
            if (!bios_is_file(p)) continue;
            snprintf(row->found, sizeof row->found, "%s", p);
            char md5[33];
            if (!nd->md5 || (bios_md5_file(p, md5) && bios_md5_known(nd->md5, md5))) row->state = BS_OK;
            else row->state = nd->loose ? BS_OTHER : BS_BAD;
            if (row->state == BS_OK) return;
        }
    }
    if (row->state != BS_MISSING) return;
    /* there, but not by that name in this letter case */
    char first_alt[256];
    snprintf(first_alt, sizeof first_alt, "%.*s", (int)strcspn(nd->files, "|"), nd->files);
    if (first_alt[0] != '@' && !strchr(first_alt, '*') && bios_find_case(bios_dir, first_alt, row->found, sizeof row->found))
        row->state = BS_CASE;
}

/* does need nd apply to console sys with emulator core? */
static int bios_applies(const BiosNeed *nd, const char *sys, const char *core) {
    char key[48];
    snprintf(key, sizeof key, " %s ", sys);
    if (!strstr(nd->sys, key)) return 0;
    if (nd->core && (!core || strcmp(nd->core, core))) return 0;
    /* a core-specific list replaces the general one for that core */
    if (!nd->core && core)
        for (int i = 0; i < NBIOS_NEEDS; i++)
            if (BIOS_NEEDS[i].core && !strcmp(BIOS_NEEDS[i].core, core) && strstr(BIOS_NEEDS[i].sys, key)) return 0;
    return 1;
}

/* every file console sys wants, checked. Returns how many (0: needs none) */
static int bios_check_system(const char *sys, const char *core, const char *bios_dir, char game_dirs[][1024], int ngd, BiosRow *rows, int max) {
    int n = 0;
    for (int i = 0; i < NBIOS_NEEDS && n < max; i++)
        if (bios_applies(&BIOS_NEEDS[i], sys, core)) bios_check_one(&BIOS_NEEDS[i], bios_dir, game_dirs, ngd, &rows[n++]);
    return n;
}

/* the console's state from its rows */
static int bios_summary(const BiosRow *rows, int n) {
    if (!n) return BSYS_NONE;
    int worst = BSYS_OK, one_seen = 0, one_ok = 0;
    for (int i = 0; i < n; i++) {
        const BiosNeed *nd = rows[i].need;
        /* (a file that isn't a known dump may still work: only the BIOS page says so) */
        int have = rows[i].state == BS_OK || rows[i].state == BS_OTHER || rows[i].state == BS_BAD;
        if (nd->need == BN_ONE) { one_seen = 1; one_ok |= have; }
        if (rows[i].state == BS_BAD && worst > BSYS_BAD) worst = BSYS_BAD;
        if (have) continue;
        /* (a file only games of one kind need, .fds disks: the console itself is ready) */
        int w = nd->need == BN_REQ ? BSYS_MISSING : nd->need == BN_SOME && !nd->ext ? BSYS_SOME : nd->need == BN_ONE ? BSYS_OK : BSYS_OPT;
        if (w < worst) worst = w;
    }
    if (one_seen && !one_ok) worst = BSYS_MISSING;
    return worst;
}

/* is the file a game needs missing? For the warning when it starts:
   the first file it needs and can't have, or NULL */
static const BiosRow *bios_blocking(const BiosRow *rows, int n, const char *rom) {
    const char *dot = strrchr(rom, '.');
    char ext[24] = "";
    if (dot) { snprintf(ext, sizeof ext, " %s ", dot + 1); for (char *c = ext; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32; }
    int one_seen = 0, one_ok = 0;
    const BiosRow *one_first = NULL;
    for (int i = 0; i < n; i++) {
        const BiosNeed *nd = rows[i].need;
        /* (a file that isn't a known dump may still work: only the BIOS page says so) */
        int have = rows[i].state == BS_OK || rows[i].state == BS_OTHER || rows[i].state == BS_BAD;
        if (nd->need == BN_ONE) { one_seen = 1; one_ok |= have; if (!one_first) one_first = &rows[i]; continue; }
        if (have) continue;
        if (nd->need == BN_REQ) return &rows[i];
        if (nd->need == BN_SOME && nd->ext && ext[0] && strstr(nd->ext, ext)) return &rows[i];
    }
    return one_seen && !one_ok ? one_first : NULL;
}
#endif
