#!/bin/bash
# shots.sh <launcher> <out dir> <setup dir>: every --launcher-shot screen in two setups, for a byte-for-byte
# before/after compare of a launcher change (docs/launcher-split.md: b0 and on; back for BT-94 with today's screens). Run it for both builds with the same
# <setup dir> (the logs hold its paths), then compare:
#   for f in before/*.bmp; do cmp -s "$f" after/$(basename "$f") || echo "differs: $f"; done
# Each build draws its version on screen: build both with it pinned, e.g.
#   GIT_DIR=/nonexistent cmake -S . -B build-shot && make -C build-shot mw3launcher   (the version says "unknown")
# Setup A asks stand-in releases (games on demand); B starts from an empty write dir. macOS names (-mac.dmg).
# Only folders this script made are cleared (its marker in them); a folder of anything else is refused.
# Nothing of this computer's own is read or started (2026-11-26): each setup has its own games folder and Pirate's
# Moon folder (MW3_GAMES_DIR, MW3_PM_WRITE_DIR); A's PM folder holds the repo's game/pm as its install when there.
# Beside each picture X.bmp: its log, and X.jsonl, the launcher's state and the screen's words (MW3_LAUNCHER_STATE), which
# tools/launcher/state_check.py <out dir> compares.
# Build the launcher's mw3 beside it too: MechWarrior 3's panel comes from its --status (launcher split b2).
set -u
L=$1; O=$2; S=$3
R=$(cd "$(dirname "$0")/../.." && pwd)
clear_ours() {  # an empty or missing folder, or one with our marker: cleared and made again with the marker
  if [ -e "$1" ] && [ -n "$(ls -A "$1" 2>/dev/null)" ] && [ ! -e "$1/.launcher-shots" ]; then
    echo "shots.sh: $1 holds files this script did not make: not cleared" >&2; exit 1
  fi
  rm -rf "$1"; mkdir -p "$1"; : > "$1/.launcher-shots"
}
clear_ours "$O"; clear_ours "$S"
# The player's own data folder and its pointer are never reached (BT-194): on macOS and Windows SDL's pref path ignores
# HOME, so a scratch HOME alone does not keep a run out of them.
mkdir -p "$S/usual/MechWarrior 3" "$S/pref"
export MW3_USUAL_FOLDER="$S/usual/MechWarrior 3" MW3_PREF_ROOT="$S/pref"
export MW3_LAUNCHER_PULSE_MS=1000  # UPDATE ALL's color breathes by the clock: held, so the same build draws the same picture
SCREENS="main setup pick files notes disc pmnotes pmdisc data found place nomusic update updatebox chifiles copies pmcopies work needs"
for k in mw3 pm mw1 mw1r chi chirm chr mcg; do SCREENS="$SCREENS game:$k game:$k:uninstall game:$k:notes place:$k"; done
# Setup A: games on demand against stand-in releases (an update for PM, MW1 Rebuild out, Inception not, its remake out).
A=$S/A; mkdir -p $A/api $A/games/pm $A/games/mw1 $A/wd/music $A/pmwd; printf x > $A/wd/music/track02.wav
[ -d "$R/game/pm/zbd" ] && ln -s "$R/game/pm" $A/pmwd/install
for kt in pm:mw3pm:pm-v1.2.5 mw1:mw1:mw1-v1.0.9; do IFS=: read key prog tag <<<"$kt"
  printf '#!/bin/sh\nexit 0\n' > $A/games/$key/$prog; chmod 755 $A/games/$key/$prog
  printf '# x\ngame=%s\ntag=%s\nfile=x\nsha256=x\nfrom=github\n' $key $tag > $A/games/$key/rebuild-game.txt; done
rel() { printf '[{"tag_name": "%s", "draft": false, "prerelease": false, "body": "x", "assets": [{"name": "%s%s-mac.dmg", "size": 1000, "browser_download_url": "file://%s/x"}, {"name": "SHA256SUMS", "size": 10, "browser_download_url": "file://%s/s"}]}]' $2 $3 $2 $A $A > $A/api/$1.json; }
rel mech3-pm-re pm-v1.2.6 PM-Rebuild-; rel mech1-remake-re mw1-v1.0.9 MW1-Remake-; rel mech1-re mw1r-v1.0.0 MW1-Rebuild-; rel inception-remake-re chirm-v0.1.0 CHI-Remake-; rel mech3-re v9.9.9 MW3-alone-
printf '[]' > $A/api/inception-re.json; printf '[]' > $A/api/revenge-re.json; printf '[]' > $A/api/mechcommander-re.json
n=0
for s in $SCREENS; do f=$(echo $s | tr : _)
  env MW3_GAMES_API="file://$A/api/{repo}.json" MW3_GAMES_DIR=$A/games MW3_PM_WRITE_DIR=$A/pmwd MW3_LAUNCHER_STATE=$O/A_$f.jsonl "$L" --write-dir $A/wd --launcher-shot $O/A_$f.bmp --launcher-screen $s > $O/A_$f.log 2>&1; n=$((n+1)); done
env MW3_GAMES_API="file://$A/api/{repo}.json" MW3_GAMES_DIR=$A/games MW3_PM_WRITE_DIR=$A/pmwd MW3_LAUNCHER_LIST_Y=200 MW3_LAUNCHER_STATE=$O/A_main_scrolled.jsonl "$L" --write-dir $A/wd --launcher-shot $O/A_main_scrolled.bmp --launcher-screen main > $O/A_main_scrolled.log 2>&1
env MW3_GAMES_API="file://$A/api/{repo}.json" MW3_GAMES_DIR=$A/games MW3_PM_WRITE_DIR=$A/pmwd MW3_LAUNCHER_SHOT_SIZE=1708x960 MW3_LAUNCHER_STATE=$O/A_main_big.jsonl "$L" --write-dir $A/wd --launcher-shot $O/A_main_big.bmp --launcher-screen main > $O/A_main_big.log 2>&1
# Setup B: a fresh, empty write dir; no game found, no repo asked.
B=$S/B; mkdir -p $B
for s in $SCREENS; do f=$(echo $s | tr : _); rm -rf $B/wd $B/games $B/pmwd; mkdir -p $B/wd $B/games $B/pmwd
  env MW3_FIND_INSTALL=1 MW3_GAMES_DIR=$B/games MW3_PM_WRITE_DIR=$B/pmwd MW3_LAUNCHER_STATE=$O/B_$f.jsonl "$L" --write-dir $B/wd --launcher-shot $O/B_$f.bmp --launcher-screen $s > $O/B_$f.log 2>&1; n=$((n+1)); done
echo "$n screens, $(ls $O/*.bmp | wc -l | tr -d ' ') shots"
