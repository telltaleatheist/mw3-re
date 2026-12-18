#!/bin/sh
# BT-94: each launcher file the hub had at <commit> beside its copy in the setup kit (extern/re-setup-kit/launcher, or
# <kit dir>): identical, or how many lines differ. -v prints the differences.
#   tools/launcher/move_diff.sh [-v] <commit> [<kit dir>]
set -e
v=; [ "$1" = -v ] && { v=1; shift; }
C=${1:?usage: move_diff.sh [-v] <commit> [<kit dir>]}; K=${2:-extern/re-setup-kit}
same=0; diff=0; gone=0
for f in $(git ls-tree -r --name-only "$C" -- src/frontend src/platform src/upgrades/update third_party/rmlui); do
  case $f in src/upgrades/update/games.json) continue;; third_party/*) k=$K/$f;; *) k=$K/launcher/$f;; esac
  if [ ! -f "$k" ]; then echo "not in the kit: $f"; gone=$((gone+1)); continue; fi
  if git show "$C:$f" | cmp -s - "$k"; then same=$((same+1)); continue; fi
  n=$(git show "$C:$f" | diff - "$k" | grep -c '^[<>]' || true)
  echo "differs: $f ($n lines)"; diff=$((diff+1))
  [ -n "$v" ] && git show "$C:$f" | diff -u --label "hub:$f" --label "kit:${k#$K/}" - "$k" || true
done
echo "$same identical, $diff differ, $gone not in the kit"
