#!/usr/bin/env python3
"""Generate launcher/rumble/<system>.tsv memory-watch rumble catalogs from libretro-database cheats.

Each line in <system>.tsv:
  <players_key>\t<regions>\t<addr_hex>:<size>:<be>:<rtype>:<port>:<pstr>:<pdur>:<sstr>:<sdur>:<desc>[;...]

All generated entries use RetroArch's RAM watcher only (handler=1, cheat_type=0):
game memory is never modified and RetroAchievements hardcore mode stays active.
"""
import collections
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHT_ROOT = os.environ.get(
    "CHEATS_DIR",
    os.path.join(ROOT, "output/build/retroarch-cheats-latest"),
)
OUT_DIR = os.path.join(ROOT, "launcher/rumble")

REGION_WORDS = {
    "USA", "Europe", "Japan", "World", "Asia", "Australia", "Korea",
    "Brazil", "Canada", "China", "France", "Germany", "Italy", "Spain",
    "Netherlands", "Sweden", "UK",
}

# Native GBC MBC5 rumble cartridges (Gambatte already rumbles natively)
GBC_NATIVE_RUMBLE = {
    "10pinbowling", "3dultrapinballthrillride", "cheechaiallen", "disneystarzan", "holeinonegolf",
    "kirbytiltntumble", "littlemermaidiipinballfrenzy", "missilecommand",
    "nascar2000", "nascarchallenge", "perfectdark", "pokemonpinball",
    "polarissnocross", "ready2rumbleboxing", "starwarsepisodeiracer",
    "superblackbassrealfight", "testdriveoffroad3", "tonkaraceway",
    "topgearpocket", "topgearpocket2", "vigilante8", "zebcofishing",
}

# Native GBA rumble / Game Boy Player rumble games (mGBA already rumbles natively)
GBA_NATIVE_RUMBLE = {
    "apotris", "drilldozer", "goodboygalaxy",
    "konjikinogashbellunareyuujounozakeru", "marioandluigisuperstarsaga",
    "marioluigirpg", "marioluigisuperstarsaga", "pokemonpinballrubyandsapphire",
    "pokemonpinballrubysapphire", "screwbreaker", "screwbreakergoushindorirurero",
    "sennenkazoku", "shikakuiatamoomarukusuruadvancekanjikeisan",
    "shikakuiatamoomarukusuruadvancekokugosansuurikahen",
    "summonnightcraftswordmonogatari", "summonnightcraftswordmonogatari2",
    "summonnightcraftswordmonogatarihajimarinishi", "summonnightswordcraftstory",
    "summonnightswordcraftstory2", "supermarioadvance4",
    "supermarioadvance4supermariobros3", "wariowaretwisted",
    "mawarumadeinwario", "zatchbellelectricarena",
}

# Pre-DualShock / non-rumble PlayStation games safe for memory-watch rumble
# (excludes DualShock titles so native PS1 vibration is never interrupted)
PSX_NON_DUALSHOCK = {
    "2xtreme", "acecombat2", "aircombat", "alundra", "arcadegreatest",
    "arcthelad", "arcthelad2", "armoredcore", "armoredcoremasterofarena",
    "armoredcoreprojectphantasma", "battlearenatoshinden", "battlearenatoshinden2",
    "battlearenatoshinden3", "beyondthebeyond", "bloodyomenlegacyofkain",
    "bloodomenlegacyofkain", "bloodyroar", "breathoffireiii", "brigandine",
    "brokenhelix", "bubsy3d", "bushidoblade", "busterbros", "capcomvs",
    "castlevaniachronicles", "castlevaniasymphonyofthenight", "chronotrigger",
    "clocktower", "commandandconquer", "commandconquer", "commandconquerredalert",
    "contra", "contralegacyofwar", "coolboarders", "coolboarders2",
    "crashbandicoot", "crashbandicoot2cortexstrikesback", "croclegendofgobbos",
    "croclegendofthegobbos", "cyberbots", "darklightconflict", "darkstalkers",
    "darkstalkers3", "darkstalkersthenightwarriors", "destructionderby",
    "destructionderby2", "diablo", "diehardtrilogy", "disruptor", "doom",
    "dragonballgtfinalbout", "dragonseeds", "dragonvalor", "dragonwarriorvii",
    "dukenukemtotalmeltdown", "einhander", "exhumed", "fightingforce",
    "finaldoom", "finalfantasyanthology", "finalfantasychronicles",
    "finalfantasyorigins", "finalfantasytactics", "finalfantasyvii",
    "frontmission2", "frontmission3", "gex", "gexenterthegecko", "ghostintheshell",
    "grandtheftauto", "guiltygear", "gunnersheaven", "harvestmoonbacktonature",
    "hercsadventures", "hexen", "intelligentqube", "internationalsuperstarsoccerpro",
    "jade", "jetmoto", "jetmoto2", "jumpingflash", "jumpingflash2",
    "kartia", "kileak", "kingoffighters95", "kingoffighters96", "kingoffighters97",
    "kingsfield", "kingsfieldii", "klonoadoorphantomile", "klonoadoortophantomile",
    "koudelka", "kurush", "legacyofkainbloodomen", "legendoflegaia",
    "legendofmana", "loaded", "lomax", "lunar2eternalbluecomplete",
    "lunarsilverstarstorycomplete", "marvelsuperheroes",
    "marvelsuperheroesvsstreetfighter", "marvelvscapcomclashofsuperheroes",
    "mdk", "megaman8", "megamanlegends", "megamanx3", "megamanx4", "megamanx5",
    "megamanx6", "metalslug", "metalslugx", "monsterseed", "mortalkombat3",
    "mortalkombattrilogy", "mortalkombatmythologiessubzero", "motorhead",
    "namcomuseumvol1", "namcomuseumvol2", "namcomuseumvol3", "nhl97", "nhl98",
    "nightmarecreatures", "ninjashadowofdarkness", "nuclearstrike",
    "oddworldabesoddysee", "oddworldabesexoddus", "ogrebattle", "one",
    "pandemonium", "pandemonium2", "panzerbandit", "parappatherapper",
    "parasiteeve", "persona", "persona2eternalpunishment", "pocketfighter",
    "pointblank", "policenauts", "powerslave", "projectoverkill", "quakeii",
    "raceridge", "rageracer", "raidenproject", "rapidreload", "rayman",
    "raystorm", "raytracers", "reloaded", "residentevil", "residentevildirectorscut",
    "revelationspersona", "ridgeracer", "ridgeracerrevolution", "rivalSchools",
    "rivalschools", "roadrash", "roadrash3d", "rollcage", "romancesaga",
    "rtype", "rtypedelta", "rtypes", "sagafrontier", "sagafrontier2",
    "samuraishodowniii", "shadowmadness", "shinmegamitensei", "silhouette",
    "silversurfer", "skullmonkeys", "soulblade", "SovietStrike", "sovietstrike",
    "spawn", "starbladealpha", "staroceanthesecondstory", "streetfighteralpha",
    "streetfighteralpha2", "streetfighteralpha3", "streetfightercollection",
    "streetfighterexplusalpha", "strider2", "suikoden", "suikodenii",
    "superpuzzlefighterii", "superpuzzlefighteriiturbo", "syndicatewars",
    "tacticsogre", "tailconcerto", "talesofdestiny", "talesofeternia",
    "talesofphantasia", "tekken", "tekken2", "tenchustealthassassins",
    "themehospital", "thousandarms", "thunderforcev", "timecrisis",
    "tobalno1", "tobal2", "tomba", "tombider", "tombraider", "tombraiderii",
    "tomclancysrainbowsix", "torneko", "twistedmetal", "twistedmetal2",
    "valkyrieprofile", "vandalhearts", "vandalheartsii", "vanguardbandits",
    "viewpoint", "vigilante8", "warhammer", "warcraftii", "wildarms",
    "wildarms2", "wipeout", "wipeoutxl", "wipeout2097", "worms", "wormsarmageddon",
    "xenogears", "xmenchildrenoftheatom", "xmenvsstreetfighter",
}


def players_key(name: str) -> str:
    base = os.path.basename(name)
    m = re.match(r"^\d{4} - (.*)", base)
    if m:
        base = m.group(1)
    dot = base.rfind(".")
    if dot > 0:
        base = base[:dot]
    out = []
    for ch in base:
        if ch in "([":
            break
        if ch.isalnum():
            out.append(ch.lower())
    return "".join(out)


def extract_regions(filename: str) -> str:
    found = []
    for m in re.finditer(r"\(([^)]+)\)", filename):
        for w in re.split(r"[,\s]+", m.group(1)):
            if w in REGION_WORDS and w not in found:
                found.append(w)
    # Also handle [US], [EU], [JP] tags in PSP cheat filenames
    for m in re.finditer(r"\[(US|USA|EU|EUR|JP|JPN)\]", filename):
        mp = {"US": "USA", "USA": "USA", "EU": "Europe", "EUR": "Europe", "JP": "Japan", "JPN": "Japan"}[m.group(1)]
        if mp not in found:
            found.append(mp)
    return ", ".join(found)


def parse_cht(path: str):
    txt = open(path, encoding="utf-8", errors="ignore").read()
    items = {}
    for line in txt.splitlines():
        if "=" not in line or line[0] == "#" or not line.startswith("cheat"):
            continue
        k, v = line.split("=", 1)
        k = k.strip()
        if "_" not in k:
            continue
        head, tail = k.split("_", 1)
        if not head[5:].isdigit():
            continue
        idx = int(head[5:])
        if idx >= 400:
            continue
        v = v.strip()
        if len(v) >= 2 and v[0] == '"' and v[-1] == '"':
            v = v[1:-1]
        d = items.get(idx)
        if d is None:
            d = {}
            items[idx] = d
        d[tail] = v
    return [items[i] for i in sorted(items)]


def clean_desc(s: str) -> str:
    s = re.sub(r"[\t;\r\n\"\\]+", " ", s).strip()
    return s[:60] if s else "Rumble"


def infer_rumble_from_legacy(item):
    """Repair legacy (Rumbles).cht entries where rumble_type was zeroed and port was 1-based."""
    desc = item.get("desc", "").strip()
    dl = desc.lower()
    # Skip cheats or threshold polls that could buzz continuously without a known rumble_value
    bad = ("infinite", "unlimited", "invincib", "untouch", "always", "never",
           "max ", "below", "timer low", "alarm", "enter code", "walk through",
           "level select", "unlock", "modifier", "have all", "moon jump")
    if any(b in dl for b in bad):
        return None
    try:
        addr = int(item.get("address", ""), 0)
    except ValueError:
        return None
    size = int(item.get("memory_search_size", "3") or "3")
    be = 1 if item.get("big_endian", "false").lower() == "true" else 0
    rt = int(item.get("rumble_type", "0") or "0")
    port = int(item.get("rumble_port", "0") or "0")
    pstr = int(item.get("rumble_primary_strength", "38550") or "38550")
    pdur = int(item.get("rumble_primary_duration", "160") or "160")
    sstr = int(item.get("rumble_secondary_strength", str(pstr)) or str(pstr))
    sdur = int(item.get("rumble_secondary_duration", str(pdur)) or str(pdur))

    if rt > 0:
        # Already has explicit rumble_type in RetroArch 1.22 numbering
        if rt in (5, 6, 7, 8):  # EQ/NEQ/LT/GT can buzz constantly if misconfigured
            return None
        port = max(0, min(3, port))
    else:
        # Legacy 1-based port: 1..4 -> 0..3; also detect player number in desc
        if "player 2" in dl or " 2p" in dl or "p2 " in dl:
            port = 1
        elif "player 3" in dl or " 3p" in dl:
            port = 2
        elif "player 4" in dl or " 4p" in dl:
            port = 3
        elif port >= 1:
            port = min(3, port - 1)
        else:
            port = 0

        if "pickup/loss" in dl or "change" in dl:
            rt = 1  # CHANGES
        elif any(w in dl for w in (
            "loss", "less", "death", "dies", "die", "hurt", "damage",
            "crash", "life", "lives", "hearts", "energy", "energie",
            "health", "shield", "armor", "pepper use", "torpedo",
            "megabomb", "bomb use", "bomb throw", "dynamite", "flash cube",
            "arrows", "ammo",
        )):
            rt = 4  # DECREASE
        elif any(w in dl for w in ("collect", "pickup", "rupie", "rupee", "rubis", "coin", "ring", "score", "bonus", "1up")):
            rt = 3  # INCREASE
        else:
            return None

    pstr = max(18000, min(65535, pstr))
    sstr = max(14000, min(65535, sstr))
    pdur = max(80, min(350, pdur))
    sdur = max(80, min(350, sdur))
    return (addr, size, be, rt, port, pstr, pdur, sstr, sdur, clean_desc(desc))


HP_POS_RE = re.compile(
    r"\b(infinite|unlimited|unendlich|inf\.?)\s+"
    r"(p1\s+|1p\s+|player\s*1\s+|party\s+|battle\s+)?"
    r"(health|energy|hp|hit\s*points|life|lives|vitality|hearts|shield|shields|armor|armour|hull|stamina|"
    r"energie|leben)\b",
    re.I,
)
HP_NEG_RE = re.compile(
    r"\b(time|timer|ammo|bullet|money|gold|cash|gil|zenny|rupee|ring|score|exp|xp|mp|magic|sp|ap|pp|"
    r"fuel|oxygen|air|boost|turbo|nitro|continue|credit|credits|retry|retries|stage|level|weapon|item|"
    r"bomb|grenade|key|keys|jump|speed|boss|enemy|cpu|p[234]|[234]p|player\s*[234]|partner\s*only|fake|"
    r"display|visual|max\s+health|max\s+hp|max\s+energy|one\s+hit|1\s+hit|instant|asm|press|button)\b",
    re.I,
)


def is_clean_hp_cheat(desc: str) -> bool:
    if not HP_POS_RE.search(desc):
        return False
    if HP_NEG_RE.search(desc):
        return False
    return True


def decode_code_to_ram(sys_id: str, code: str):
    """Decode a single-address RAM write cheat code into (offset, size_enum, big_endian) for Ember's core.
    size_enum: 3 = 8-bit, 4 = 16-bit, 5 = 32-bit (RetroArch cheat_manager_setup_search_meta).
    Returns None if the code is a ROM patch (Game Genie), conditional, pointer, or multi-write.
    """
    code = code.strip()
    if not code or any(ch in code for ch in ",;?*"):
        return None
    if code.count("+") > 1:
        return None
    if code.count("+") == 1 and sys_id not in ("gba", "psx", "nds", "n64"):
        return None

    if sys_id == "gba":
        # CodeBreaker: 32XXXXXX 00YY / 32XXXXXX+00YY (8b EWRAM), 82XXXXXX YYYY (16b EWRAM),
        #              3300XXXX 00YY (8b IWRAM), 8300XXXX YYYY (16b IWRAM)
        # In mGBA: IWRAM (0x8000) is at 0x0000, EWRAM (0x40000) is at 0x8000
        m = re.match(r"^([38])([23])([0-9A-Fa-f]{6})[\s:+]+([0-9A-Fa-f]{4})$", code)
        if not m:
            return None
        width, region, off_s, _ = m.groups()
        off = int(off_s, 16)
        sz = 3 if width == "3" else 4
        if region == "3" and off < 0x8000:
            return (off, sz, 0)
        if region == "2" and off < 0x40000:
            return (0x8000 + off, sz, 0)
        return None

    if sys_id == "psx":
        # PS1 GameShark: 30XXXXXX 00YY / +00YY (8b) or 80XXXXXX YYYY / +YYYY (16b) in 2MB RAM
        m = re.match(r"^([38]0)([0-9A-Fa-f]{6})[\s:+]+([0-9A-Fa-f]{4})$", code)
        if not m:
            return None
        op, off_s, _ = m.groups()
        off = int(off_s, 16)
        if off >= 0x200000:
            return None
        return (off, 3 if op == "30" else 4, 0)

    if sys_id in ("gb", "gbc"):
        # GameShark: 01YYLLHH or 91YYLLHH (WRAM 0xC000..0xDFFF -> Gambatte 0x0000..0x1FFF; HRAM 0xFF80..0xFFFE -> 0x2000..0x207E)
        m = re.match(r"^(?:01|91)([0-9A-Fa-f]{2})([0-9A-Fa-f]{2})([0-9A-Fa-f]{2})$", code)
        if m:
            _, ll, hh = m.groups()
            addr = (int(hh, 16) << 8) | int(ll, 16)
            if 0xC000 <= addr <= 0xDFFF:
                return (addr - 0xC000, 3, 0)
            if 0xFF80 <= addr <= 0xFFFE:
                return (0x2000 + (addr - 0xFF80), 3, 0)
            return None
        # Xploder $0DYYHHLL? Skip encrypted Xploder ($0D...) because Xploder scrambles addresses!
        return None

    if sys_id == "snes":
        # Pro Action Replay: 7EXXXXYY or 7FXXXXYY (128KB WRAM)
        m = re.match(r"^(7[EeFf])([0-9A-Fa-f]{4}):?([0-9A-Fa-f]{2})$", code)
        if not m:
            return None
        bank, off_s, _ = m.groups()
        off = int(off_s, 16) + (0x10000 if bank.upper() == "7F" else 0)
        return (off, 3, 0)

    if sys_id == "nes":
        # Raw RAM: 00XX:YY .. 07XX:YY (2KB internal RAM)
        m = re.match(r"^0([0-7][0-9A-Fa-f]{2}):([0-9A-Fa-f]{2})$", code)
        if not m:
            return None
        return (int(m.group(1), 16), 3, 0)

    if sys_id in ("md", "segacd"):
        # Pro Action Replay: FFXXXX:YYYY (68k WRAM 0xFF0000..0xFFFFFF)
        # Genesis Plus GX on little-endian stores 16-bit words native-endian (READ_BYTE = addr ^ 1)
        m = re.match(r"^[Ff]{2}([0-9A-Fa-f]{4}):([0-9A-Fa-f]{2,4})$", code)
        if not m:
            return None
        off = int(m.group(1), 16)
        val_s = m.group(2)
        if len(val_s) == 2:
            return (off ^ 1, 3, 0)
        if off & 1:
            return None
        # Many PAR codes write 00YY to an even word when only the low byte (off+1 on 68k = off^0 on LSB_FIRST) holds HP/lives,
        # or the full 16-bit word holds it: watching 16-bit little-endian at even off works for BOTH!
        return (off, 4, 0)

    if sys_id in ("sms", "gg"):
        # Pro Action Replay: 00C0-00YY or 00CXXX:YY (Z80 WRAM 0xC000..0xDFFF -> work_ram[0..0x1FFF])
        m = re.match(r"^00([CcDd][0-9A-Fa-f])-?([0-9A-Fa-f]{2}):?([0-9A-Fa-f]{2})$", code)
        if not m:
            return None
        addr = (int(m.group(1), 16) << 8) | int(m.group(2), 16)
        if 0xC000 <= addr <= 0xDFFF:
            return (addr - 0xC000, 3, 0)
        return None

    if sys_id == "virtualboy":
        # 0500XXXX:YY (64KB WRAM at 0x05000000)
        m = re.match(r"^0500([0-9A-Fa-f]{4}):([0-9A-Fa-f]{2})$", code)
        if not m:
            return None
        return (int(m.group(1), 16), 3, 0)

    if sys_id in ("ngp", "ngpc"):
        # CPUExRAM 16KB mapped at 0x4000..0x7FFF (or relative 0x0000..0x3FFF in Mednafen cheats)
        m = re.match(r"^([0-3][0-9A-Fa-f]{3}):([0-9A-Fa-f]{2})$", code)
        if not m:
            return None
        return (int(m.group(1), 16), 3, 0)

    if sys_id == "psp":
        # CWCheat single-write: _L 0x0XXXXXXX 0x000000YY (8b), 0x1XXXXXXX (16b), 0x2XXXXXXX (32b)
        # Relative to UserMemoryBase 0x08800000; PPSSPP RETRO_MEMORY_SYSTEM_RAM starts at 0x08000000 (+0x800000)
        m = re.match(r"^_L\s+0x([012])([0-9A-Fa-f]{7})\s+0x([0-9A-Fa-f]{1,8})$", code)
        if not m:
            return None
        kind, off_s, _ = m.groups()
        off = int(off_s, 16)
        if off >= 0x01800000:
            return None
        sz = {"0": 3, "1": 4, "2": 5}[kind]
        return (0x800000 + off, sz, 0)

    if sys_id == "nds":
        # NDS Action Replay unencrypted main RAM (4MB at 0x02000000):
        # 02XXXXXX YYYYYYYY (32b), 12XXXXXX 0000YYYY (16b), 22XXXXXX 000000YY (8b)
        m = re.match(r"^([012])2([0-9A-Fa-f]{6})[\s:+]+([0-9A-Fa-f]{8})$", code)
        if not m:
            return None
        kind, off_s, _ = m.groups()
        off = int(off_s, 16)
        if off >= 0x400000:
            return None
        sz = {"2": 3, "1": 4, "0": 5}[kind]
        return (off, sz, 0)

    if sys_id == "n64":
        # N64 GameShark: 80XXXXXX 00YY (8b -> ^ 3) or 81XXXXXX YYYY (16b -> ^ 2) in 4MB/8MB RDRAM
        m = re.match(r"^(8[01])([0-9A-Fa-f]{6})[\s:+]+([0-9A-Fa-f]{4})$", code)
        if not m:
            return None
        op, off_s, _ = m.groups()
        off = int(off_s, 16)
        if off >= 0x800000 or (op == "81" and (off & 1)):
            return None
        return (off ^ 3, 3, 0) if op == "80" else (off ^ 2, 4, 0)

    return None


# Load N64_MEMPAK_KEYS directly from launcher/src/main.c so both stay in sync
def _load_n64_mempak():
    mc = os.path.join(ROOT, "launcher/src/main.c")
    if not os.path.exists(mc):
        return set()
    txt = open(mc, encoding="utf-8", errors="ignore").read()
    m = re.search(r"N64_MEMPAK_KEYS\[\]\s*=\s*\{([^}]+)\}", txt)
    return set(re.findall(r'"([a-z0-9]+)"', m.group(1))) if m else set()


N64_MEMPAK = _load_n64_mempak()

SYSTEM_SOURCES = [
    ("gb", ["Nintendo - Game Boy"]),
    ("gbc", ["Nintendo - Game Boy Color"]),
    ("gba", ["Nintendo - Game Boy Advance"]),
    ("nes", ["Nintendo - Nintendo Entertainment System"]),
    ("snes", ["Nintendo - Super Nintendo Entertainment System"]),
    ("md", ["Sega - Mega Drive - Genesis"]),
    ("segacd", ["Sega - Mega-CD - Sega CD"]),
    ("sms", ["Sega - Master System - Mark III"]),
    ("gg", ["Sega - Game Gear"]),
    ("psx", ["Sony - PlayStation"]),
    ("psp", ["Sony - PlayStation Portable"]),
    ("n64", ["Nintendo - Nintendo 64"]),
    ("nds", ["Nintendo - Nintendo DS"]),
    ("virtualboy", ["Nintendo - Virtual Boy"]),
    ("pcengine", ["NEC - PC Engine - TurboGrafx 16"]),
    ("pcenginecd", ["NEC - PC Engine CD - TurboGrafx-CD"]),
    ("ngpc", ["SNK - Neo Geo Pocket Color"]),
    ("atari2600", ["Atari - 2600"]),
    ("atari7800", ["Atari - 7800"]),
    ("lynx", ["Atari - Lynx"]),
    ("msx", ["Microsoft - MSX", "Microsoft - MSX2"]),
    ("fbneo", ["FBNeo - Arcade Games"]),
]


def main():
    if not os.path.isdir(CHT_ROOT):
        sys.exit(f"missing cheats dir: {CHT_ROOT}")
    os.makedirs(OUT_DIR, exist_ok=True)
    total_games = 0

    for sys_id, folders in SYSTEM_SOURCES:
        # key -> (priority, regions, specs_list)
        # priority 2 = dedicated (Rumbles).cht, priority 1 = extracted HP/Lives decrease
        catalog = {}

        for folder in folders:
            fdir = os.path.join(CHT_ROOT, folder)
            if not os.path.isdir(fdir):
                continue

            # Pass 1: Dedicated (Rumbles).cht files
            for p in sorted(glob.glob(os.path.join(fdir, "*.cht"))):
                bn = os.path.basename(p)
                if "(rumble" not in bn.lower():
                    continue
                # Strip "(Rumbles)" before computing players_key
                clean_bn = re.sub(r"\s*\([Rr]umbles?\)", "", bn)
                key = players_key(clean_bn)
                if not key or key == "rumbles":
                    continue
                if sys_id == "gbc" and key in GBC_NATIVE_RUMBLE:
                    continue
                if sys_id == "gba" and key in GBA_NATIVE_RUMBLE:
                    continue
                if sys_id == "psx" and key not in PSX_NON_DUALSHOCK:
                    continue
                if sys_id == "n64" and key not in N64_MEMPAK:
                    continue
                specs = []
                seen_addr = set()
                for it in parse_cht(p):
                    sp = infer_rumble_from_legacy(it)
                    if sp and (sp[0], sp[4]) not in seen_addr:
                        seen_addr.add((sp[0], sp[4]))
                        specs.append(sp)
                    if len(specs) >= 8:
                        break
                if specs:
                    regs = extract_regions(clean_bn)
                    # Prefer explicit rumble_type files or files with more entries
                    prev = catalog.get(key)
                    if not prev or prev[0] < 2 or len(specs) > len(prev[2]):
                        catalog[key] = (2, regs, specs)

            # Pass 2: Verified RetroArch handler=1 or unambiguous single-RAM-address HP/Life cheats
            # Group candidate files by key; prefer USA or World release when multiple regional files exist
            by_key = collections.defaultdict(list)
            for p in sorted(glob.glob(os.path.join(fdir, "*.cht"))):
                bn = os.path.basename(p)
                if "(rumble" in bn.lower() or "beta" in bn.lower() or "proto" in bn.lower() or "demo" in bn.lower():
                    continue
                key = players_key(bn)
                if not key or key in catalog:
                    continue
                if sys_id == "gbc" and key in GBC_NATIVE_RUMBLE:
                    continue
                if sys_id == "gba" and key in GBA_NATIVE_RUMBLE:
                    continue
                if sys_id == "psx" and key not in PSX_NON_DUALSHOCK:
                    continue
                if sys_id == "n64" and key not in N64_MEMPAK:
                    continue
                # Skip existing hand-crafted .cht overrides (e.g. psx/finalfantasyvii.cht)
                if os.path.exists(os.path.join(OUT_DIR, sys_id, f"{key}.cht")):
                    continue
                by_key[key].append(p)

            def file_rank(p):
                b = os.path.basename(p)
                r = extract_regions(b)
                return (
                    0 if ("USA" in r or "World" in r) else 1 if not r else 2 if "Europe" in r else 3,
                    0 if "Code Breaker" in b or "Action Replay" in b or "GameShark" in b else 1,
                    len(b),
                )

            for key, paths in sorted(by_key.items()):
                paths.sort(key=file_rank)
                for p in paths:
                    bn = os.path.basename(p)
                    specs = []
                    seen_addr = set()
                    for it in parse_cht(p):
                        desc = it.get("desc", "").strip()
                        if not is_clean_hp_cheat(desc):
                            continue
                        if it.get("handler", "0") == "1" and it.get("address", ""):
                            try:
                                addr = int(it["address"], 0)
                                sz = int(it.get("memory_search_size", "3") or "3")
                                be = 1 if it.get("big_endian", "false").lower() == "true" else 0
                                if sz not in (3, 4, 5):
                                    continue
                                decoded = (addr, sz, be)
                            except ValueError:
                                continue
                        else:
                            decoded = decode_code_to_ram(sys_id, it.get("code", ""))
                        if not decoded:
                            continue
                        addr, sz, be = decoded
                        if addr in seen_addr:
                            continue
                        seen_addr.add(addr)
                        specs.append((addr, sz, be, 4, 0, 42000, 160, 28000, 240, clean_desc(f"Rumble: {desc}")))
                        if len(specs) >= 3:
                            break
                    if specs:
                        catalog[key] = (1, extract_regions(bn), specs)
                        break

        if not catalog:
            continue
        out_path = os.path.join(OUT_DIR, f"{sys_id}.tsv")
        with open(out_path, "w", encoding="utf-8") as out:
            out.write(f"# Ember OS added-rumble catalog for {sys_id} ({len(catalog)} games)\n")
            for key in sorted(catalog):
                _, regs, specs = catalog[key]
                spec_str = ";".join(
                    f"{a:x}:{sz}:{be}:{rt}:{pt}:{ps}:{pd}:{ss}:{sd}:{ds}"
                    for (a, sz, be, rt, pt, ps, pd, ss, sd, ds) in specs
                )
                out.write(f"{key}\t{regs}\t{spec_str}\n")
        total_games += len(catalog)
        n_curated = sum(1 for v in catalog.values() if v[0] == 2)
        n_hp = sum(1 for v in catalog.values() if v[0] == 1)
        print(f"{sys_id:12s}: {len(catalog):4d} games ({n_curated:3d} community rumble, {n_hp:4d} damage/life watch)", flush=True)

    print(f"Total games with added rumble profiles: {total_games} (+ hand-crafted .cht files)")


if __name__ == "__main__":
    main()
