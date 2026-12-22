#!/bin/sh
# Checks ember-steamports (Steam games for your handheld) without Steam or the
# internet: a made-up Steam folder and a made-up PortMaster list with file://
# downloads, and the real steam-ports.cfg.
#   tools/test-ember-steamports.sh
set -e
top=$(cd "$(dirname "$0")/.." && pwd)
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
S="$top/launcher/ember-steamports"
export EMBER_STEAM_ROOTS="$t/steam" EMBER_DATA="$t/data" EMBER_STEAMPORTS_LIST="$t/list" EMBER_STEAMPORTS_PLAN="$t/plan" \
       EMBER_STEAMPORTS_STATUS="$t/status" EMBER_PM_INFO_URL="file://$t/ports.json" EMBER_CARDS="$t/card:$t/other"
fail() { echo "FAIL: $*"; cat "$t/status" "$t/list" 2>/dev/null; exit 1; }
state() { awk -F'\t' -v i="$1" '$1==i{print $2}' "$t/list"; }
is() { [ "$(state "$1")" = "$2" ] || fail "$1 is '$(state "$1")', not $2"; }
# game LIBRARY APP NAME FOLDER [STATEFLAGS]
game() {
    mkdir -p "$1/steamapps/common/$4"
    printf '"AppState"\n{\n\t"appid"\t\t"%s"\n\t"name"\t\t"%s"\n\t"StateFlags"\t\t"%s"\n\t"installdir"\t\t"%s"\n}\n' "$2" "$3" "${5:-4}" "$4" > "$1/steamapps/appmanifest_$2.acf"
}
elf() { { printf '\177ELF'; head -c 8000 /dev/zero; } > "$1"; }

lib2="$t/a second drive/SteamLibrary"
mkdir -p "$t/steam/steamapps" "$lib2/steamapps" "$t/steam/userdata/1/config" "$t/steam/appcache/librarycache/2379780/ab12"
printf '"libraryfolders"\n{\n\t"0"\n\t{\n\t\t"path"\t\t"%s"\n\t}\n\t"1"\n\t{\n\t\t"path"\t\t"%s"\n\t\t"apps" { "2379780" "1" }\n\t}\n}\n' "$t/steam" "$lib2" > "$t/steam/steamapps/libraryfolders.vdf"
printf '"UserLocalConfigStore" { "Software" { "Valve" { "Steam" { "apps" { "391540" { "LastPlayed" "1" } "413150" { "LastPlayed" "1" } "2563800" { } } } } } }\n' > "$t/steam/userdata/1/config/localconfig.vdf"
echo jpg > "$t/steam/appcache/librarycache/2379780/ab12/library_600x900.jpg"

game "$lib2" 2379780 Balatro Balatro
echo balatro > "$lib2/steamapps/common/Balatro/Balatro.exe"; echo dll > "$lib2/steamapps/common/Balatro/love.dll"
F="$t/steam/steamapps/common/FTL Faster Than Light"
game "$t/steam" 212680 FTL "FTL Faster Than Light"
mkdir -p "$F/data"; echo x > "$F/FTLGame.exe"; echo x > "$F/ftl.dat"
game "$t/steam" 1000 "Not a port" Nothing
H="$t/steam/steamapps/common/Habroxia"
game "$t/steam" 2290270 Habroxia Habroxia 1026
mkdir -p "$H/Sub"; echo w > "$H/DATA.WIN"; echo o > "$H/Sub/a.ogg"; echo h > "$H/.hidden"; echo q > "$H/what?.txt"
game "$t/steam" 94400 Nidhogg Nidhogg
echo w > "$t/steam/steamapps/common/Nidhogg/data.win"

"$S" list || fail list
is balatro ready; is ftl build; is habroxia busy; is nidhogg build; is stardewvalleymainline absent; is thelastgame version
[ "$(grep -c . "$t/list")" = 6 ] || fail "games listed that shouldn't be"
grep "^balatro" "$t/list" | grep -q "library_600x900.jpg$" || fail "no picture"
grep "^balatro" "$t/list" | cut -f4 | grep -qx 8 || fail "Balatro's size counts files that don't go"
grep "^thelastgame" "$t/list" | grep -q "	download_depot 2563800 2563801 879463373856549854	" || fail "console command"
grep "^ftl" "$t/list" | grep -q "	download_depot 212680 221002	" || fail "FTL's Linux files"
grep "^nidhogg" "$t/list" | grep -q "	before_may_2017	" || fail "beta"

# the depot from Steam's console, still coming, then in
D="$t/steam/ubuntu12_32/steamapps/content/app_2563800/depot_2563801"
mkdir -p "$D"; echo pck > "$D/TheLastGame.pck"
"$S" list || fail list; is thelastgame busy
touch -d '1 hour ago' "$D/TheLastGame.pck"
"$S" list || fail list; is thelastgame ready
# FTL's Linux build
rm "$F/FTLGame.exe" "$F/ftl.dat"; echo d > "$F/data/ftl.dat"; elf "$F/data/FTL.amd64"
sed -i 's/"1026"/"4"/' "$t/steam/steamapps/appmanifest_2290270.acf"
"$S" list || fail list; is ftl ready; is habroxia ready

# PortMaster: a package each, one with a wrong checksum, one not for the RG34XX
mkdir -p "$t/pk"
for p in balatro habroxia ftl thelastgame; do echo "package $p" > "$t/pk/$p.zip"; done
python3 - "$t" <<'P'
import hashlib, json, sys
t = sys.argv[1]
ports = {}
for p in ("balatro", "habroxia", "ftl", "thelastgame"):
    data = open(f"{t}/pk/{p}.zip", "rb").read()
    ports[p + ".zip"] = {"name": p + ".zip", "items": [p + ".sh", p], "attr": {"title": p, "reqs": [], "arch": ["aarch64"], "runtime": [],
        "avail": ["rg34xx-h:ALL", "rg34xx-sp:ALL", "rg28xx:muOS"]},
        "source": {"url": f"file://{t}/pk/{p}.zip", "size": len(data), "md5": hashlib.md5(data).hexdigest()}}
ports["ftl.zip"]["source"]["md5"] = "0" * 32
ports["thelastgame.zip"]["attr"]["avail"] = ["rp5:ALL"]
json.dump({"ports": ports}, open(f"{t}/ports.json", "w"))
P
"$S" prepare balatro || fail prepare
grep -qx "devices	rg34xx-h rg34xx-sp" "$t/plan" || fail "devices"
grep -qx "file	balatro/Balatro.exe	$lib2/steamapps/common/Balatro/Balatro.exe" "$t/plan" || fail "Balatro.exe isn't in the plan"
grep -q "love.dll" "$t/plan" && fail "a file the port doesn't want is in the plan"
tail -1 "$t/plan" | grep -q "^file	autoinstall/balatro.zip	" || fail "the package must come last"
"$S" prepare habroxia 2>/dev/null || fail prepare
grep -q "^file	habroxia/assets/Sub/a.ogg	" "$t/plan" || fail "folders inside the game"
grep -q "hidden\|what" "$t/plan" && fail "names a card can't hold"
[ "$(sed -n 's/^files	//p' "$t/plan")" = "$(grep -c '^file	' "$t/plan")" ] || fail "file count"
rm "$t/plan"
"$S" prepare ftl && fail "a damaged download went through"
grep -q "damaged" "$t/status" || fail "damaged: why"
"$S" prepare thelastgame && fail "a port that isn't for this handheld went through"
"$S" prepare stardewvalleymainline && fail "a game that isn't installed went through"
[ ! -e "$t/plan" ] || fail "a plan after a failure"

# the card
mkdir -p "$t/card/.ember" "$t/card/PORTS" "$t/other"
[ "$("$S" cards)" = "$t/card" ] || fail cards
"$S" copy balatro "$t/other" && fail "copied to a card that isn't Ember's"
"$S" copy balatro "$t/card" || fail copy
cmp -s "$lib2/steamapps/common/Balatro/Balatro.exe" "$t/card/PORTS/balatro/Balatro.exe" || fail "game file on the card"
[ -f "$t/card/PORTS/autoinstall/balatro.zip" ] || fail "package on the card"
[ -z "$(find "$t/card" -name '*.part')" ] || fail "half-written files"
echo "ember-steamports: all good"
