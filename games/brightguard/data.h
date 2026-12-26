/* Brightguard's rules as tables: jobs, actions, items, monsters, quests.
 * The host and the players' devices must agree on these: vw_hash() covers
 * them and the maps, and a device with other rules is told to update. */
#ifndef VW_DATA_H
#define VW_DATA_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

#define VW_PROTO 5
#define TILE 16
#define MAXLVL 15
#define LEN(a) ((int)(sizeof(a) / sizeof((a)[0])))
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

/* ---------- jobs ---------- */
enum { J_VANGUARD, J_DUELIST, J_MENDER, J_KINDLER, J_STRIDER, J_RED, NJOBS };
typedef struct { const char *name, *abbr, *about; int hp, hpl, mp, mpl; float atk, atkl, def, defl, mag, magl, delay; int range; } Job;
static const Job JOBS[NJOBS] = {
    {"Vanguard", "VAN", "Holds the monster's attention and takes the hits.", 58, 15, 0, 0, 9, 2.2f, 10, 2.8f, 4, 1.0f, 2.4f, 26},
    {"Duelist", "DUE", "Fast blades. Builds Focus quickly and starts Links.", 48, 12, 0, 0, 9, 2.3f, 7, 2.0f, 4, 1.0f, 1.7f, 26},
    {"Mender", "MEN", "Heals, wards, and gets friends back on their feet.", 44, 10, 34, 9, 7, 1.7f, 6, 1.8f, 10, 2.3f, 2.8f, 26},
    {"Kindler", "KIN", "Fire, frost and storm. Best right after a Link.", 40, 9, 40, 10, 6, 1.5f, 5, 1.5f, 12, 2.7f, 3.0f, 26},
    {"Strider", "STR", "A bow from far away. Closes Links safely.", 46, 11, 0, 0, 10, 2.4f, 6, 1.8f, 5, 1.2f, 2.8f, 112},
    {"Cavalier", "CAV", "Sword and spell. Strengthens friends, weakens monsters.", 47, 11, 26, 7, 8, 2.0f, 7, 1.9f, 8, 2.0f, 2.3f, 26},
};

/* ---------- actions ---------- */
/* Arts spend Focus (100 or more, built by hitting). Arts of two party members
   Link when they follow each other in this ring within a few seconds:
   Cut > Crush > Pierce > Cut. A Link opens for one element: Fire, Frost or
   Storm; a spell of that element then Bursts. */
enum { K_ART, K_SPELL, K_ABIL };
enum { TG_ENEMY, TG_ALLY, TG_SELF, TG_PARTY, TG_FALLEN };
enum { P_NONE, P_CUT, P_CRUSH, P_PIERCE };
enum { EL_NONE, EL_FIRE, EL_FROST, EL_STORM, EL_LIGHT };
enum { FX_DMG, FX_HEAL, FX_TAUNT, FX_BRACE, FX_HASTE, FX_FEINT, FX_WARD, FX_RAISE, FX_SLOW, FX_AIM, FX_STUN,
       FX_KEEN, FX_RENEW, FX_CLEAR, FX_THIN, FX_DULL, FX_SLEEP, FX_QUICK };
typedef struct { const char *name, *about; u8 job, lvl, kind, target, prop, elem, fx; float power, cast, recast; int mp, range; } Act;
enum { A_BASH, A_RALLY, A_BREAK, A_TAUNT, A_BRACE, A_FANG, A_HEEL, A_WALTZ, A_QUICK, A_FEINT, A_THRUST, A_MEND, A_WARD, A_RAISE,
       A_MEND2, A_MENDALL, A_TAP, A_EMBER, A_FROST, A_STORM, A_MIRE, A_EMBER2, A_FROST2, A_LONG, A_AIM, A_PIN, A_STAR,
       A_LUNGE, A_THORNS, A_ROSE, A_MOTH, A_DULL, A_KEEN, A_RENEW, A_SWIFT, A_SLEEP, A_CLEAR, A_CHAIN, NACTS };
static const Act ACTS[NACTS] = {
    [A_BASH]   = {"Shield Bash", "Crush. Stuns, and stops what it was casting.", J_VANGUARD, 1, K_ART, TG_ENEMY, P_CRUSH, 0, FX_STUN, 1.9f, 0, 4, 0, 34},
    [A_RALLY]  = {"Rally Cut", "Cut. A strong blow that draws attention.", J_VANGUARD, 5, K_ART, TG_ENEMY, P_CUT, 0, FX_DMG, 2.5f, 0, 4, 0, 34},
    [A_BREAK]  = {"Bulwark Break", "Crush. The Vanguard's heaviest blow.", J_VANGUARD, 10, K_ART, TG_ENEMY, P_CRUSH, 0, FX_DMG, 3.5f, 0, 4, 0, 34},
    [A_TAUNT]  = {"Taunt", "The monster turns on you.", J_VANGUARD, 1, K_ABIL, TG_ENEMY, 0, 0, FX_TAUNT, 0, 0, 12, 0, 130},
    [A_BRACE]  = {"Brace", "Half again as much defence for 20 seconds.", J_VANGUARD, 4, K_ABIL, TG_SELF, 0, 0, FX_BRACE, 20, 0, 60, 0, 0},
    [A_FANG]   = {"Twin Fang", "Cut. Two quick strikes.", J_DUELIST, 1, K_ART, TG_ENEMY, P_CUT, 0, FX_DMG, 2.2f, 0, 3, 0, 34},
    [A_HEEL]   = {"Heel Drop", "Crush. A kick from above.", J_DUELIST, 4, K_ART, TG_ENEMY, P_CRUSH, 0, FX_DMG, 2.6f, 0, 3, 0, 34},
    [A_WALTZ]  = {"Red Waltz", "Cut. A whirl of quick steps.", J_DUELIST, 10, K_ART, TG_ENEMY, P_CUT, 0, FX_DMG, 3.8f, 0, 3, 0, 34},
    [A_QUICK]  = {"Quicken", "Attack faster for 15 seconds.", J_DUELIST, 3, K_ABIL, TG_SELF, 0, 0, FX_HASTE, 15, 0, 50, 0, 0},
    [A_FEINT]  = {"Feint", "The monster forgets most of its anger at you.", J_DUELIST, 7, K_ABIL, TG_SELF, 0, 0, FX_FEINT, 0, 0, 40, 0, 0},
    [A_THRUST] = {"Staff Thrust", "Pierce. A prod with the long end.", J_MENDER, 1, K_ART, TG_ENEMY, P_PIERCE, 0, FX_DMG, 2.0f, 0, 4, 0, 34},
    [A_MEND]   = {"Mend", "Heals one friend.", J_MENDER, 1, K_SPELL, TG_ALLY, 0, EL_LIGHT, FX_HEAL, 1.9f, 1.6f, 3, 7, 130},
    [A_WARD]   = {"Ward", "Raises a friend's defence for 40 seconds.", J_MENDER, 4, K_SPELL, TG_ALLY, 0, EL_LIGHT, FX_WARD, 40, 1.5f, 8, 8, 130},
    [A_RAISE]  = {"Raise", "Gets a knocked-out friend back on their feet.", J_MENDER, 6, K_SPELL, TG_FALLEN, 0, EL_LIGHT, FX_RAISE, 0.4f, 5, 20, 24, 130},
    [A_MEND2]  = {"Mend II", "Heals one friend, a lot.", J_MENDER, 8, K_SPELL, TG_ALLY, 0, EL_LIGHT, FX_HEAL, 3.4f, 2.0f, 5, 16, 130},
    [A_MENDALL]= {"Mend All", "Heals the whole party nearby.", J_MENDER, 10, K_SPELL, TG_PARTY, 0, EL_LIGHT, FX_HEAL, 1.9f, 2.4f, 9, 24, 130},
    [A_TAP]    = {"Spark Tap", "Pierce. A jab with a crackling wand.", J_KINDLER, 1, K_ART, TG_ENEMY, P_PIERCE, 0, FX_DMG, 1.9f, 0, 4, 0, 34},
    [A_EMBER]  = {"Ember", "Fire. Bursts after a Sunder.", J_KINDLER, 1, K_SPELL, TG_ENEMY, 0, EL_FIRE, FX_DMG, 1.9f, 1.9f, 3, 6, 130},
    [A_FROST]  = {"Frost", "Frost. Bursts after a Shatter.", J_KINDLER, 3, K_SPELL, TG_ENEMY, 0, EL_FROST, FX_DMG, 2.1f, 2.0f, 3, 8, 130},
    [A_STORM]  = {"Storm", "Storm. Bursts after a Rend.", J_KINDLER, 5, K_SPELL, TG_ENEMY, 0, EL_STORM, FX_DMG, 2.4f, 2.2f, 4, 10, 130},
    [A_MIRE]   = {"Mire", "The monster moves and attacks slowly for 25 seconds.", J_KINDLER, 7, K_SPELL, TG_ENEMY, 0, EL_FROST, FX_SLOW, 25, 1.8f, 12, 10, 130},
    [A_EMBER2] = {"Ember II", "Fire, and plenty of it.", J_KINDLER, 9, K_SPELL, TG_ENEMY, 0, EL_FIRE, FX_DMG, 3.2f, 2.6f, 5, 17, 130},
    [A_FROST2] = {"Frost II", "Frost to the bone.", J_KINDLER, 11, K_SPELL, TG_ENEMY, 0, EL_FROST, FX_DMG, 3.5f, 2.7f, 5, 20, 130},
    [A_LONG]   = {"Long Shot", "Pierce. An arrow from as far as you can see.", J_STRIDER, 1, K_ART, TG_ENEMY, P_PIERCE, 0, FX_DMG, 2.3f, 0, 4, 0, 130},
    [A_AIM]    = {"Steady Aim", "Your next arrow lands for sure, and twice as hard.", J_STRIDER, 3, K_ABIL, TG_SELF, 0, 0, FX_AIM, 20, 0, 30, 0, 0},
    [A_PIN]    = {"Pinning Shot", "Pierce. Slows the monster.", J_STRIDER, 5, K_ART, TG_ENEMY, P_PIERCE, 0, FX_SLOW, 2.2f, 0, 4, 0, 130},
    [A_STAR]   = {"Falling Star", "Cut. Loosed straight up. It comes down.", J_STRIDER, 10, K_ART, TG_ENEMY, P_CUT, 0, FX_DMG, 3.7f, 0, 4, 0, 130},
    [A_LUNGE]  = {"Scarlet Lunge", "Pierce. One long step behind the point.", J_RED, 1, K_ART, TG_ENEMY, P_PIERCE, 0, FX_DMG, 2.1f, 0, 3, 0, 38},
    [A_THORNS] = {"Crossed Thorns", "Cut. Two strokes that meet in the middle.", J_RED, 6, K_ART, TG_ENEMY, P_CUT, 0, FX_DMG, 2.7f, 0, 3, 0, 34},
    [A_ROSE]   = {"Thousand Roses", "Pierce. Too many thrusts to count.", J_RED, 11, K_ART, TG_ENEMY, P_PIERCE, 0, FX_DMG, 3.7f, 0, 3, 0, 38},
    [A_MOTH]   = {"Moth Light", "Eats at the monster's armour: a fifth less defence for 40 seconds.", J_RED, 1, K_SPELL, TG_ENEMY, 0, EL_LIGHT, FX_THIN, 40, 1.3f, 5, 5, 130},
    [A_DULL]   = {"Dull Edge", "The monster hits a quarter less hard for 40 seconds.", J_RED, 3, K_SPELL, TG_ENEMY, 0, EL_FROST, FX_DULL, 40, 1.5f, 8, 7, 130},
    [A_KEEN]   = {"Kindled Blade", "A friend's every hit burns as well, for a minute.", J_RED, 4, K_SPELL, TG_ALLY, 0, EL_FIRE, FX_KEEN, 60, 1.6f, 6, 9, 130},
    [A_RENEW]  = {"Renew", "A friend gets HP back little by little, for 45 seconds.", J_RED, 5, K_SPELL, TG_ALLY, 0, EL_LIGHT, FX_RENEW, 45, 1.6f, 6, 10, 130},
    [A_SWIFT]  = {"Swiftness", "A friend attacks and casts faster for 45 seconds.", J_RED, 7, K_SPELL, TG_ALLY, 0, EL_STORM, FX_HASTE, 45, 2.0f, 8, 14, 130},
    [A_SLEEP]  = {"Slumber", "The monster sleeps for 20 seconds, or until it is hit.", J_RED, 8, K_SPELL, TG_ENEMY, 0, EL_FROST, FX_SLEEP, 20, 2.0f, 15, 12, 130},
    [A_CLEAR]  = {"Clarity", "A friend gets MP back little by little, for a minute.", J_RED, 9, K_SPELL, TG_ALLY, 0, EL_STORM, FX_CLEAR, 60, 2.2f, 10, 16, 130},
    [A_CHAIN]  = {"Quickened Word", "For 12 seconds, every spell is cast at once.", J_RED, 13, K_ABIL, TG_SELF, 0, 0, FX_QUICK, 12, 0, 180, 0, 0},
};
/* A few spells have a second teacher. */
static const struct { u8 act, job, lvl; } ALSO[] = {{A_MEND, J_RED, 2}, {A_EMBER, J_RED, 3}, {A_FROST, J_RED, 5}, {A_WARD, J_RED, 6}, {A_STORM, J_RED, 8}, {A_RAISE, J_RED, 10}, {A_MIRE, J_RED, 10}, {A_MEND2, J_RED, 12}};
/* the level at which a job learns an act, 0 if it never does */
static inline int learns_at(int job, int act) { if (ACTS[act].job == job) return ACTS[act].lvl; for (int i = 0; i < LEN(ALSO); i++) if (ALSO[i].act == act && ALSO[i].job == job) return ALSO[i].lvl; return 0; }
static inline int job_has(int job, int lvl, int act) { int l = learns_at(job, act); return l && l <= lvl; }
static const char *const PROPS[] = {"", "Cut", "Crush", "Pierce"};
static const char *const ELEMS[] = {"", "Fire", "Frost", "Storm", "Light"};
static const char *const LINKS[] = {"", "Sunder", "Shatter", "Rend"};      /* by the element they open for */
/* the Link made by art b after art a (0 none, else the element it opens for) */
static inline int link_of(int a, int b) { return a == P_CUT && b == P_CRUSH ? EL_FIRE : a == P_CRUSH && b == P_PIERCE ? EL_FROST : a == P_PIERCE && b == P_CUT ? EL_STORM : 0; }

/* ---------- items ---------- */
enum { IK_NONE, IK_WEAPON, IK_ARMOUR, IK_CHARM, IK_USE, IK_MAT, IK_FOOD, IK_TOOL };
typedef struct { const char *name, *about; u8 kind, jobs, lvl; int a, b, price; } Item;     /* a, b: attack+magic, defence+hp, hp+mp given back; of a meal, strength (weapon and magic) and hp while it lasts */
enum { I_NONE, I_SWORD1, I_SWORD2, I_SWORD3, I_KNIFE1, I_KNIFE2, I_KNIFE3, I_STAFF1, I_STAFF2, I_STAFF3, I_WAND1, I_WAND2, I_WAND3, I_BOW1, I_BOW2, I_BOW3,
       I_CLOTH, I_PADDED, I_RING_MAIL, I_MANTLE, I_COPPER, I_BEAD, I_FANG, I_BELL, I_DRAUGHT, I_TEA, I_PELT, I_SHELL, I_TUSK, I_DUST, I_COIN,
       I_RAPIER1, I_RAPIER2, I_RAPIER3, I_LANTERN,
       I_ROD1, I_ROD2, I_DACE, I_PERCH, I_CARP, I_TENCH, I_EEL, I_COD, I_PIKE, I_TROUT, I_LAMPREY, I_KINGFISH, I_BOOT, I_HERB, I_ORE, I_TIMBER,
       I_SKEWER, I_SOUP, I_PIE, I_SMOKED, I_MOONLIT, I_FEAST, I_SWORD4, I_KNIFE4, I_STAFF4, I_WAND4, I_BOW4, I_RAPIER4, I_VEST, I_EELCOAT, I_NIGHTCOAT, I_KNOT,
       I_WOOL, I_FEATHER, I_EMBERSTONE, I_CROWN, I_LENS, I_PEARL, I_HERRING, I_SKATE, I_SAILFISH, I_PASTY, I_CHOWDER, I_CLOAK, I_PEARLRING,
       I_FROSTFUR, I_WICK, I_CARRIED, I_LEDGERCOAT, I_FURCOAT, I_PITKEY, I_COG, I_PITLAMP, I_SEAGLASS, I_GREATLENS, NITEMS };     /* only ever add at the end: bags are saved in this order */
#define JB(j) (1 << (j))
#define ANYJOB 255
static const Item ITEMS[NITEMS] = {
    [I_SWORD1] = {"Militia Sword", "Town issue.", IK_WEAPON, JB(J_VANGUARD), 1, 4, 0, 10}, [I_SWORD2] = {"Fenguard Blade", "Doesn't mind the wet.", IK_WEAPON, JB(J_VANGUARD), 5, 10, 0, 260}, [I_SWORD3] = {"Tollbreaker", "Good for opening gates.", IK_WEAPON, JB(J_VANGUARD), 10, 18, 0, 900},
    [I_KNIFE1] = {"Paired Knives", "One for each hand.", IK_WEAPON, JB(J_DUELIST), 1, 3, 0, 10}, [I_KNIFE2] = {"Reed Cutters", "Curved for the fen.", IK_WEAPON, JB(J_DUELIST), 5, 8, 0, 260}, [I_KNIFE3] = {"Dusk and Dawn", "Never drawn alone.", IK_WEAPON, JB(J_DUELIST), 10, 15, 0, 900},
    [I_STAFF1] = {"Ash Staff", "A walking stick with ideas.", IK_WEAPON, JB(J_MENDER), 1, 2, 3, 10}, [I_STAFF2] = {"Willow Staff", "Bends, doesn't break.", IK_WEAPON, JB(J_MENDER), 5, 5, 8, 260}, [I_STAFF3] = {"Beacon Staff", "Warm to hold.", IK_WEAPON, JB(J_MENDER), 10, 9, 15, 900},
    [I_WAND1] = {"Kindling Wand", "Smells of smoke.", IK_WEAPON, JB(J_KINDLER), 1, 1, 4, 10}, [I_WAND2] = {"Wispglass Wand", "There is a small light inside, and it dances.", IK_WEAPON, JB(J_KINDLER), 5, 3, 10, 260}, [I_WAND3] = {"Stormroot", "Struck twice. Kept growing.", IK_WEAPON, JB(J_KINDLER), 10, 6, 18, 900},
    [I_BOW1] = {"Short Bow", "Good for hoppers.", IK_WEAPON, JB(J_STRIDER), 1, 4, 0, 10}, [I_BOW2] = {"Fen Longbow", "Taller than some Striders.", IK_WEAPON, JB(J_STRIDER), 5, 10, 0, 260}, [I_BOW3] = {"Vesper Bow", "Best at sunset.", IK_WEAPON, JB(J_STRIDER), 10, 18, 0, 900},
    [I_CLOTH] = {"Travel Clothes", "Many pockets.", IK_ARMOUR, ANYJOB, 1, 1, 0, 10}, [I_PADDED] = {"Padded Coat", "Quilted by Pell's aunt.", IK_ARMOUR, ANYJOB, 3, 5, 8, 120}, [I_RING_MAIL] = {"Ringmail", "Jingles. Works.", IK_ARMOUR, ANYJOB, 8, 12, 18, 620}, [I_MANTLE] = {"Lantern Mantle", "For those who faced the Toll Warden.", IK_ARMOUR, ANYJOB, 12, 18, 34, 1500},
    [I_COPPER] = {"Copper Ring", "+12 HP.", IK_CHARM, ANYJOB, 2, 0, 12, 90}, [I_BEAD] = {"Tide Bead", "+4 magic, +10 HP.", IK_CHARM, ANYJOB, 4, 4, 10, 400}, [I_FANG] = {"Thornback Tusk", "+5 attack, +15 HP.", IK_CHARM, ANYJOB, 6, 5, 15, 700}, [I_BELL] = {"Toll Bell", "+8 to everything that matters.", IK_CHARM, ANYJOB, 10, 8, 30, 1500},
    [I_DRAUGHT] = {"Herb Draught", "Gives back 60 HP.", IK_USE, ANYJOB, 1, 60, 0, 18}, [I_TEA] = {"Clear Tea", "Gives back 30 MP.", IK_USE, ANYJOB, 1, 0, 30, 30},
    [I_PELT] = {"Soft Pelt", "Sells for a little.", IK_MAT, 0, 0, 0, 0, 8}, [I_SHELL] = {"Beetle Shell", "Bram the smith wants these.", IK_MAT, 0, 0, 0, 0, 14}, [I_TUSK] = {"Boar Tusk", "Sells well.", IK_MAT, 0, 0, 0, 0, 24}, [I_DUST] = {"Wisp Dust", "Glows in your bag.", IK_MAT, 0, 0, 0, 0, 32}, [I_COIN] = {"Sunken Coin", "Dropped off the ferry, long ago.", IK_MAT, 0, 0, 0, 0, 48},
    [I_RAPIER1] = {"Bodkin", "Thin, and quick to take offence.", IK_WEAPON, JB(J_RED), 1, 3, 2, 10}, [I_RAPIER2] = {"Fencer's Rose", "The guard is a flower. The rest is not.", IK_WEAPON, JB(J_RED), 5, 8, 5, 260}, [I_RAPIER3] = {"Vesper Thorn", "It hums a note before each thrust.", IK_WEAPON, JB(J_RED), 10, 14, 10, 900},
    [I_LANTERN] = {"Morning Lantern", "+10 to everything that matters. Lit from the white Beacon.", IK_CHARM, ANYJOB, 10, 10, 40, 0},
    [I_ROD1] = {"Willow Rod", "Stand by any water and press A.", IK_TOOL, 0, 0, 1, 0, 45}, [I_ROD2] = {"Heartwood Rod", "Reels faster, and the line holds longer.", IK_TOOL, 0, 0, 2, 0, 600},
    [I_DACE] = {"Silver Dace", "Small, and everywhere.", IK_MAT, 0, 0, 0, 0, 6}, [I_PERCH] = {"Reed Perch", "Striped like the reeds it hides in.", IK_MAT, 0, 0, 0, 0, 12}, [I_CARP] = {"Lantern Carp", "Fat on what the town throws in.", IK_MAT, 0, 0, 0, 0, 16}, [I_TENCH] = {"Golden Tench", "Slow, until it's hooked.", IK_MAT, 0, 0, 0, 0, 24}, [I_EEL] = {"Mudlark Eel", "Ties knots in the line.", IK_MAT, 0, 0, 0, 0, 34},
    [I_COD] = {"Blind Tollcod", "It never needed eyes down there.", IK_MAT, 0, 0, 0, 0, 38}, [I_PIKE] = {"Bridge Pike", "All teeth and temper.", IK_MAT, 0, 0, 0, 0, 60}, [I_TROUT] = {"Moon Trout", "Rises only at night.", IK_MAT, 0, 0, 0, 0, 72}, [I_LAMPREY] = {"Ferryman's Lamprey", "Older than the Tollhouse.", IK_MAT, 0, 0, 0, 0, 90}, [I_KINGFISH] = {"Old Candlewick", "The one that got away. Until now.", IK_MAT, 0, 0, 0, 0, 400},
    [I_BOOT] = {"Lost Boot", "Good leather, one owner.", IK_MAT, 0, 0, 0, 0, 3}, [I_HERB] = {"Feverleaf", "Smells of rain. For the pot or the bottle.", IK_MAT, 0, 0, 0, 0, 5}, [I_ORE] = {"Bog Iron", "Heavy, red and honest.", IK_MAT, 0, 0, 0, 0, 9}, [I_TIMBER] = {"Fallen Timber", "Dry enough to work.", IK_MAT, 0, 0, 0, 0, 6},
    [I_SKEWER] = {"Dace on a Stick", "15 minutes: +2 strength, +8 HP.", IK_FOOD, 0, 0, 2, 8, 30}, [I_SOUP] = {"Fen Soup", "15 minutes: +2 strength, +24 HP.", IK_FOOD, 0, 0, 2, 24, 54}, [I_PIE] = {"Captain's Pie", "15 minutes: +4 strength, +24 HP.", IK_FOOD, 0, 0, 4, 24, 90}, [I_SMOKED] = {"Smoked Eel", "15 minutes: +6 strength, +20 HP.", IK_FOOD, 0, 0, 6, 20, 120},
    [I_MOONLIT] = {"Moonlit Trout", "15 minutes: +8 strength, +36 HP.", IK_FOOD, 0, 0, 8, 36, 210}, [I_FEAST] = {"Candlewick Feast", "15 minutes: +11 strength, +60 HP.", IK_FOOD, 0, 0, 11, 60, 420},
    [I_SWORD4] = {"Wardenlight", "Beaten out of the old toll gate.", IK_WEAPON, JB(J_VANGUARD), 13, 25, 0, 2400}, [I_KNIFE4] = {"Ferryman's Pair", "One for each bank.", IK_WEAPON, JB(J_DUELIST), 13, 21, 0, 2400}, [I_STAFF4] = {"Daybreak Staff", "It is always a little warmer near it.", IK_WEAPON, JB(J_MENDER), 13, 13, 21, 2400},
    [I_WAND4] = {"Lampwick Wand", "Lights itself.", IK_WEAPON, JB(J_KINDLER), 13, 9, 25, 2400}, [I_BOW4] = {"Heron Bow", "Patient, then not.", IK_WEAPON, JB(J_STRIDER), 13, 25, 0, 2400}, [I_RAPIER4] = {"Crimson Vesper", "Red as the last light on the hills.", IK_WEAPON, JB(J_RED), 13, 20, 15, 2400},
    [I_VEST] = {"Shellback Vest", "Bram laughs at it. It works.", IK_ARMOUR, ANYJOB, 5, 8, 14, 330}, [I_EELCOAT] = {"Eelskin Coat", "Blades slide off. So do handshakes.", IK_ARMOUR, ANYJOB, 10, 15, 27, 960}, [I_NIGHTCOAT] = {"Nightwater Coat", "Dark as the fen at midnight, and as quiet.", IK_ARMOUR, ANYJOB, 14, 22, 44, 2700},
    [I_KNOT] = {"Angler's Knot", "+18 HP. Fish bite sooner while you wear it.", IK_CHARM, ANYJOB, 1, 0, 18, 60},
    [I_WOOL] = {"Downs Wool", "Warm before it is anything else.", IK_MAT, 0, 0, 0, 0, 26}, [I_FEATHER] = {"Kite Feather", "Points into the wind, whatever you do.", IK_MAT, 0, 0, 0, 0, 30}, [I_EMBERSTONE] = {"Hearthstone", "Lies in your hand like a loaf from the oven.", IK_MAT, 0, 0, 0, 0, 44},
    [I_CROWN] = {"Ring of the Downs", "+8 to strength, +45 HP. Nine small stones off the hill.", IK_CHARM, ANYJOB, 12, 8, 45, 1500}, [I_LENS] = {"Lamp Lens", "Somewhere a ship is missing this light.", IK_MAT, 0, 0, 0, 0, 40}, [I_PEARL] = {"Drift Pearl", "It glows a little when the tide turns.", IK_MAT, 0, 0, 0, 0, 52},
    [I_HERRING] = {"Saltlight Herring", "Never alone.", IK_MAT, 0, 0, 0, 0, 22}, [I_SKATE] = {"Lantern Skate", "Flat as a plate, and lit from below.", IK_MAT, 0, 0, 0, 0, 64}, [I_SAILFISH] = {"Evening Sail", "You see the fin first. Then you see your line go.", IK_MAT, 0, 0, 0, 0, 180},
    [I_PASTY] = {"Shepherd's Pasty", "15 minutes: +5 strength, +36 HP.", IK_FOOD, 0, 0, 5, 36, 120}, [I_CHOWDER] = {"Keeper's Chowder", "15 minutes: +7 strength, +50 HP.", IK_FOOD, 0, 0, 7, 50, 210},
    [I_CLOAK] = {"Harrow Cloak", "Three rams' worth of not being cold.", IK_ARMOUR, ANYJOB, 12, 19, 36, 1500}, [I_PEARLRING] = {"Drift Ring", "+6 to strength, +30 HP.", IK_CHARM, ANYJOB, 11, 6, 30, 900},
    [I_FROSTFUR] = {"Hoarfox Fur", "Melts if you look at it unkindly.", IK_MAT, 0, 0, 0, 0, 58}, [I_WICK] = {"Cold Wick", "It only wants a light.", IK_MAT, 0, 0, 0, 0, 66},
    [I_CARRIED] = {"Carried Coin", "+13 to everything that matters. Paid once, by someone who loved you.", IK_CHARM, ANYJOB, 14, 13, 55, 0},
    [I_LEDGERCOAT] = {"Creditor's Coat", "A great many pockets, all of them empty.", IK_ARMOUR, ANYJOB, 15, 26, 50, 3200}, [I_FURCOAT] = {"Hoarfox Coat", "Nobody has ever been cold in it.", IK_ARMOUR, ANYJOB, 14, 20, 62, 2700},
    [I_PITKEY] = {"Foreman's Key", "Opens the stair to the deep cut of the Harrow Quarry.", IK_MAT, 0, 0, 0, 0, 0}, [I_COG] = {"Brass Cog", "Still turning, a little.", IK_MAT, 0, 0, 0, 0, 48},
    [I_PITLAMP] = {"Quarrymaster's Lamp", "+11 to strength, +50 HP. It has never been put out.", IK_CHARM, ANYJOB, 13, 11, 50, 2200},
    [I_SEAGLASS] = {"Sea Glass", "Hold it to your ear. It has one note, and keeps it.", IK_MAT, 0, 0, 0, 0, 56}, [I_GREATLENS] = {"The Great Lens", "+9 to strength, +75 HP. Every light looks nearer through it.", IK_CHARM, ANYJOB, 14, 9, 75, 2500},
};
/* what the shops keep; the rest is found, caught or made */
static inline int in_shop(int it) { return (it <= I_LANTERN && it != I_MANTLE && (ITEMS[it].kind == IK_WEAPON || ITEMS[it].kind == IK_ARMOUR || ITEMS[it].kind == IK_USE)) || it == I_COPPER || it == I_ROD1; }
static inline int sells_for(int it) { return ITEMS[it].kind == IK_MAT ? ITEMS[it].price : ITEMS[it].price / 3; }
static const u8 START_WEAPON[NJOBS] = {I_SWORD1, I_KNIFE1, I_STAFF1, I_WAND1, I_BOW1, I_RAPIER1};

/* ---------- monsters ---------- */
enum { M_HOPPER, M_BEETLE, M_BOAR, M_WISP, M_THORNBACK, M_BAT, M_BONES, M_WARDEN, M_RAM, M_KITE, M_STONE, M_KING, M_CRAB, M_BELL, M_FOX, M_LAMPLESS, M_CREDITOR, M_DIGGER, M_BAT2, M_FOREMAN, M_MASTER, M_ECHO, M_CORAL, M_LANTERN, NMOBS };
static inline int is_boss(int kind) { return kind == M_WARDEN || kind == M_KING || kind == M_CREDITOR || kind == M_MASTER || kind == M_LANTERN; }       /* these gather themselves for a blow all around */
static inline int is_great(int kind) { return kind == M_THORNBACK || kind == M_FOREMAN || is_boss(kind); }       /* there is one of each */
typedef struct { const char *name, *special; u8 l0, l1, aggro, links, magic; float hp, atk, def, speed, delay; int radius; u8 drop, dropc, rare, rarec; int marks, respawn; } Mob;
static const Mob MOBS[NMOBS] = {
    [M_HOPPER]    = {"Tuft Hopper", "Double Kick", 1, 3, 0, 0, 0, 0.72f, 0.85f, 0.8f, 40, 2.5f, 8, I_PELT, 45, I_DRAUGHT, 10, 5, 25},
    [M_BEETLE]    = {"Fen Beetle", "Shell Ram", 3, 5, 0, 1, 0, 1.0f, 0.95f, 1.3f, 30, 2.8f, 9, I_SHELL, 50, I_DRAUGHT, 10, 8, 30},
    [M_BOAR]      = {"Bramble Boar", "Charge", 5, 7, 1, 0, 0, 1.15f, 1.1f, 1.0f, 52, 2.6f, 11, I_TUSK, 40, I_DRAUGHT, 12, 13, 35},
    [M_WISP]      = {"Fen Wisp", "Cold Light", 6, 8, 1, 0, 1, 0.85f, 1.15f, 0.9f, 44, 2.6f, 8, I_DUST, 45, I_TEA, 18, 16, 35},
    [M_THORNBACK] = {"Old Thornback", "Furrow", 9, 9, 1, 0, 0, 3.2f, 1.3f, 1.1f, 56, 2.4f, 16, I_TUSK, 100, I_FANG, 35, 120, 240},
    [M_BAT]       = {"Toll Bat", "Swoop", 8, 9, 1, 1, 0, 0.75f, 1.0f, 0.8f, 62, 2.0f, 8, I_PELT, 40, I_TEA, 12, 15, 35},
    [M_BONES]     = {"Brass Clerk", "Past Due", 9, 12, 1, 0, 0, 1.15f, 1.1f, 1.1f, 44, 2.7f, 9, I_COIN, 45, I_DRAUGHT, 15, 24, 40},
    [M_WARDEN]    = {"The Toll Warden", "Final Toll", 14, 14, 1, 0, 0, 8.0f, 1.35f, 1.1f, 46, 2.7f, 18, I_COIN, 100, I_BELL, 40, 400, 300},
    [M_RAM]       = {"Hushram", "Headlong", 9, 11, 0, 1, 0, 1.15f, 1.0f, 1.0f, 58, 2.5f, 11, I_WOOL, 55, I_DRAUGHT, 12, 22, 35},
    [M_KITE]      = {"Hill Kite", "Stoop", 10, 12, 1, 0, 0, 0.85f, 1.15f, 0.85f, 70, 2.1f, 9, I_FEATHER, 50, I_TEA, 12, 25, 35},
    [M_STONE]     = {"Walking Stone", "Lean On", 12, 13, 1, 0, 0, 1.4f, 1.15f, 1.45f, 30, 3.3f, 11, I_EMBERSTONE, 40, I_ORE, 45, 32, 45},
    [M_KING]      = {"The Harrow Giant", "Rockslide", 14, 14, 1, 0, 0, 7.0f, 1.3f, 1.3f, 38, 2.9f, 18, I_EMBERSTONE, 100, I_CROWN, 40, 420, 420},
    [M_CRAB]      = {"Lamp Crab", "Snap Shut", 12, 14, 0, 1, 0, 1.1f, 1.1f, 1.35f, 36, 2.6f, 11, I_LENS, 50, I_DRAUGHT, 15, 34, 35},
    [M_BELL]      = {"Driftbell", "Cold Sting", 13, 15, 1, 0, 1, 0.95f, 1.15f, 0.95f, 40, 2.6f, 9, I_PEARL, 40, I_TEA, 20, 38, 40},
    [M_FOX]       = {"Hoarfox", "White Rush", 13, 14, 0, 1, 0, 0.95f, 1.15f, 0.95f, 66, 2.1f, 10, I_FROSTFUR, 50, I_TEA, 14, 40, 35},
    [M_LAMPLESS]  = {"Lampless", "Cold Snap", 13, 15, 1, 0, 1, 1.25f, 1.15f, 1.0f, 38, 2.9f, 10, I_WICK, 45, I_DRAUGHT, 18, 46, 40},
    [M_CREDITOR]  = {"The Creditor", "Final Demand", 15, 15, 1, 0, 0, 8.0f, 1.35f, 1.2f, 44, 2.7f, 18, I_WICK, 100, I_LEDGERCOAT, 40, 600, 420},
    [M_DIGGER]    = {"Brass Digger", "Overtime", 12, 14, 1, 1, 0, 1.2f, 1.1f, 1.2f, 42, 2.7f, 9, I_COG, 45, I_ORE, 40, 36, 40},
    [M_BAT2]      = {"Pit Bat", "Swoop", 11, 13, 1, 1, 0, 0.8f, 1.05f, 0.85f, 64, 2.0f, 8, I_PELT, 40, I_TEA, 14, 28, 35},
    [M_FOREMAN]   = {"The Night Foreman", "Double Shift", 14, 14, 1, 0, 0, 3.2f, 1.25f, 1.25f, 46, 2.6f, 13, I_PITKEY, 100, I_COG, 60, 180, 240},
    [M_MASTER]    = {"The Quarrymaster", "Bring It Down", 15, 15, 1, 0, 0, 8.0f, 1.35f, 1.25f, 44, 2.8f, 18, I_COG, 100, I_PITLAMP, 40, 560, 420},
    [M_ECHO]      = {"Echo Crab", "Snap Shut", 13, 14, 0, 1, 0, 1.15f, 1.1f, 1.4f, 38, 2.6f, 11, I_SEAGLASS, 40, I_LENS, 25, 40, 40},
    [M_CORAL]     = {"Reef Walker", "Lean On", 14, 15, 1, 0, 0, 1.45f, 1.15f, 1.4f, 32, 3.2f, 11, I_SEAGLASS, 45, I_PEARL, 30, 46, 45},
    [M_LANTERN]   = {"Old Lanternback", "All the Lamps at Once", 15, 15, 1, 0, 0, 8.4f, 1.35f, 1.35f, 42, 2.8f, 20, I_SEAGLASS, 100, I_GREATLENS, 40, 600, 420},
};

/* what a boss is seen to do three seconds before the great blow, and what is said when it falls */
static const char *const BOSS_WARNS[NMOBS] = {[M_WARDEN] = "The Toll Warden raises his bell...", [M_KING] = "The stones begin to roll...", [M_CREDITOR] = "The Creditor holds up his scales, and reads out a sum...", [M_MASTER] = "The Quarrymaster lifts his maul...", [M_LANTERN] = "Old Lanternback draws in all its light..."};
static const char *const BOSS_BLOWS[NMOBS] = {[M_WARDEN] = "The bell of The Toll Warden tolls!", [M_KING] = "The stones come rolling!", [M_CREDITOR] = "The Creditor calls in the debt!", [M_MASTER] = "The maul comes down, and the roof with it!", [M_LANTERN] = "Every lamp in the cave blazes at once!"};

/* ---------- vesperwings ---------- */
#define NCOATS 4
typedef struct { const char *coat, *name, *about; } Coat;               /* name: what Hollis calls it until you do */
static const Coat COATS[NCOATS] = {{"Amber", "Clover", "\"Steady. Swallows apples whole.\""}, {"Silver", "Drizzle", "\"Likes the rain, and says so.\""}, {"Ember", "Rowan", "\"First to the gate, every morning.\""}, {"Midnight", "Sable", "\"You'll only ever see the lantern.\""}};
#define RIDE_SPEED 158                                   /* twice a walk */
#define STABLE_LVL 5
#define STABLE_HERBS 6
#define STABLE_MARKS 150
/* and, once Innis has shown it how, above the ground: from this level, for these */
enum { FLY_SPEED = 236, SKY_LVL = 12, SKY_FEATHERS = 5, SKY_PEARLS = 3 };

/* ---------- quests (Captain Ysolde hands them out in order) ---------- */
typedef struct { const char *name, *ask, *thanks; u8 lvl, mob, need, item; int marks, xp; } Quest;
static const Quest QUESTS[] = {
    {"Soft Landing", "The hoppers have been at the seed stores again. Thin them out: four will do. The east gate leads to Goldenfen.", "Four fewer. The bakers send their thanks, and this coat.", 1, M_HOPPER, 4, I_PADDED, 60, 150},
    {"Shells for the Smith", "Bram says fen beetles make the best shield rims. Beat three. They stick together, so pick one at the edge.", "Good, solid shells. Here is your share.", 3, M_BEETLE, 3, I_COPPER, 140, 250},
    {"Two Trades", "You are getting good at one job. Bring down three bramble boars, across the river. Then see Old Tam about another: whatever a job teaches you, you keep.", "That was tidy. Go on, try another trade with Old Tam. Nothing you've learned is lost.", 5, M_BOAR, 3, I_TEA, 180, 350},
    {"Lights on the Water", "Travellers follow the wisps by the south mere, and come home at noon with wet boots. Catch four of them.", "Quieter already. One of them left this behind.", 6, M_WISP, 4, I_BEAD, 220, 450},
    {"Old Thornback", "One boar is as big as a hay cart, and has had every garden in the parish. It shows itself when enough of the others have been chased off. Bring friends.", "I didn't think I'd see the day. The whole town will hear of it.", 8, M_THORNBACK, 1, I_RING_MAIL, 400, 800},
    {"The Unpaid Toll", "Under the Sunken Tollhouse, the Warden still makes people pay a toll nobody owes. When he raises his bell, stun him or stand clear. Put a stop to it.", "Then the road north is free. Wear this. You've earned it.", 11, M_WARDEN, 1, I_MANTLE, 1000, 1500},
    {"The Old Road East", "East of Goldenfen the land opens up. Good riding, if the hushrams let you by. Move five of them off the road, and tell me how Maud is keeping.", "So the road is open again. Maud sends wool, and her opinions.", 11, M_RAM, 5, I_TEA, 420, 900},
    {"A Light in the Shallows", "The lighthouse lost its lamp in a storm, and now the lamps are walking about. Innis on the shore wants four crabs fewer.", "Innis wrote. Four words. That's a long letter, from Innis.", 12, M_CRAB, 4, I_CHOWDER, 600, 1200},
    {"The Giant in the Grass", "One of the big stones on Harrowdown gets up and goes for walks. It sat on a barn last week. When the stones begin to roll, get out from among them. Take friends.", "The farmer has a new barn, and the giant has a hill of its own. Well done.", 13, M_KING, 1, I_PEARLRING, 1400, 2200},
};
#define NQUESTS 9

/* ---------- talking without a keyboard: ready-made phrases ---------- */
static const char *const PHRASES[] = {"Hello!", "Follow me.", "Ready?", "Ready!", "Wait a moment.", "Let's rest.", "Help!", "Pull it here.", "I'll start the Link.", "You close the Link.", "Burst now!", "Low on MP.",
                                      "Thank you!", "Well done!", "Sorry!", "Let's go to town.", "To the Tollhouse!", "One more, then I stop.", "Good night!", "Yes.", "No."};
static const char *const COMP_NAMES[NJOBS] = {"Hale", "Sparrow", "Linnet", "Cinder", "Rook", "Corvin"};
static const u8 COMP_STYLE[NJOBS] = {6, 1, 2, 7, 5, 4};       /* Look.style in hero.h */

/* xp from level l to the next */
static inline int xp_need(int l) { return 180 + 110 * l; }
#endif
