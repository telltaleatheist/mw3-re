#!/bin/bash
# The launcher's package for this platform (DEPLOY.md): from a vX.Y.Z tag on the hub's main, built in a clean
# worktree of its own, into build-pkg/dist/<platform>/:
#   BattleTech-Launcher-<v>-mac.dmg / -x86_64.AppImage (and MW3-Rebuild-* copies for older launchers)   the
#                                               launcher (what the launcher's updater takes); it downloads
#                                               each game from the game's own release (docs/launcher.md, Games on
#                                               demand). Each game's package is built in the game's repo.
# Then tools/package/sums.py writes their SHA256SUMS (and again over every platform's files once collected).
#
#   tools/package/combined.sh mac   <ref> [--deps]       (on the Mac; --deps for a release)
#   RE_LINUX_BASE=<base> tools/package/combined.sh linux <ref> PREFIX TOOLS   (in WSL; make-appimage.sh's, run in the kit's Ubuntu 22.04)
#
# The launcher on its web pages (docs/launcher.md, The next launcher), with an unpacked CEF; no copies by older names:
#   tools/package/combined.sh mac   <ref> --deps --cef <CEF for arm64> <CEF for Intel>
#   tools/package/combined.sh linux <ref> PREFIX TOOLS CEF
#
# The ref: the tag for a release (v1.6.1); any commit for a check (origin/main). The worktree is build-pkg/main
# (ours, replaced each run); the deps (build-deps/, ../prefix) are linked or passed.
set -euo pipefail
. "$(dirname "$0")/err_trap.sh"
cd "$(dirname "$0")/../.."
ROOT="$PWD"
PLATFORM="${1:?mac or linux}"
REF="${2:?the ref (a vX.Y.Z tag)}"
shift 2
case "$PLATFORM" in mac|linux) ;; *) echo "mac or linux, not $PLATFORM" >&2; exit 2 ;; esac
CEFS=()
EXTRA=()
while [ $# -gt 0 ]; do
  if [ "$PLATFORM" = mac ] && [ "$1" = --cef ]; then
    CEFS=("$(cd "${2:?--cef <arm64> <Intel>}" && pwd)" "$(cd "${3:?--cef <arm64> <Intel>}" && pwd)"); shift 3
  else EXTRA+=("$1"); shift; fi
done
if [ "$PLATFORM" = linux ]; then  # absolute, for the worktree
  [ ${#EXTRA[@]} -ge 2 ] || { echo "linux needs PREFIX and TOOLS (make-appimage.sh's)" >&2; exit 2; }
  [ -d "${RE_LINUX_BASE:-}" ] || { echo "RE_LINUX_BASE: the folder of the kit's build_base.sh (its docs/linux-base.md)" >&2; exit 2; }
  EXTRA=("$(cd "${EXTRA[0]}" && pwd)" "$(cd "${EXTRA[1]}" && pwd)" ${EXTRA[2]:+"$(cd "${EXTRA[2]}" && pwd)"})
fi
NEXT=0; if [ ${#CEFS[@]} -gt 0 ] || { [ "$PLATFORM" = linux ] && [ ${#EXTRA[@]} -ge 3 ]; }; then NEXT=1; fi
W="$ROOT/build-pkg"
OUT="$W/dist/$PLATFORM"
mkdir -p "$W"

step "a clean worktree at $REF"
# A clean worktree at the ref in build-pkg/main: an earlier one of ours removed first (only this path).
dir="$W/main"
if [ -e "$dir" ]; then
  git worktree remove --force "$dir" 2>/dev/null || { echo "$dir is not a worktree of ours: remove it yourself" >&2; exit 1; }
fi
git worktree prune
git worktree add --detach "$dir" "$REF" >/dev/null
# extern/re-kit; a checkout whose .git/config points it at a local clone (the kit's developers) is allowed
# that clone (git refuses the file transport for submodules by default).
git -C "$dir" -c protocol.file.allow=always submodule update --init --quiet
# The deps the package scripts read from the checkout (build_deps.sh's), linked in.
[ -d "$ROOT/build-deps" ] && ln -s "$ROOT/build-deps" "$dir/build-deps"
echo "main: $(git -C "$dir" describe --tags --always --dirty) ($(git -C "$dir" rev-parse --short HEAD))"
step "the built-in catalog"
# The built-in games catalog is the live one, its badges shipped (DEPLOY.md, step 1): refused otherwise.
python3 -I "$dir/tools/package/check_catalog.py" "$dir"
rm -rf "$OUT"
mkdir -p "$OUT"

# In the kit's Ubuntu 22.04 (its docs/linux-base.md): built here, it would ask for this system's glibc.
appimage() {
  local base="$dir/extern/re-kit/tools/linux/build_base.sh" show=(--show "$ROOT" --show "$(dirname "${EXTRA[0]}")") f
  for f in "${EXTRA[@]:1}"; do show+=(--show "$f"); done
  (cd "$dir" && "$base" "$RE_LINUX_BASE" "${show[@]}" run tools/linux/make-appimage.sh "${EXTRA[@]}")
  "$base" "$RE_LINUX_BASE" check "$dir/build-linux-pkg/AppDir"
}
step "the $PLATFORM package"
if [ "$NEXT" = 1 ] && [ "$PLATFORM" = mac ]; then
  for a in 0:arm64 1:intel; do  # one after the other: each its own build
    (cd "$dir" && tools/macos/make_app.sh ${EXTRA[@]+"${EXTRA[@]}"} --cef "${CEFS[${a%%:*}]}" --cpu "${a#*:}")
    cp "$dir"/build-mac/dist/BattleTech-Launcher-*-mac-"${a#*:}".dmg "$OUT/"
    python3 -I tools/package/next_offer.py measured "mac-${a#*:}" "$dir/build-mac/dist" "$W/next-mac-${a#*:}.json"
  done
elif [ "$NEXT" = 1 ]; then
  appimage
  cp "$dir"/build-linux-pkg/dist/BattleTech-Launcher-*-linux.AppImage "$OUT/"
  python3 -I tools/package/next_offer.py measured linux "$dir/build-linux-pkg/AppDir" "$W/next-linux.json"
elif [ "$PLATFORM" = mac ]; then
  (cd "$dir" && tools/macos/make_app.sh ${EXTRA[@]+"${EXTRA[@]}"})
  cp "$dir"/build-mac/dist/BattleTech-Launcher-*-mac.dmg "$OUT/"
else
  appimage
  cp "$dir"/build-linux-pkg/dist/BattleTech-Launcher-*-x86_64.AppImage "$OUT/"
fi
# MW3-Rebuild-* byte copies of the same files, the names 2.2.0 and older (and MW3 alone 1.8.x's launcher) take
# (tools/package/old_names.txt; DEPLOY.md, What a player downloads); checked once SHA256SUMS lists them.
if [ "$NEXT" = 1 ]; then
  step "the sums"
  python3 -I tools/package/sums.py "$OUT"
  ls -l "$OUT"
  exit 0
fi
step "the old names, the sums and their check"
python3 -I tools/package/old_names.py "$OUT"
python3 -I tools/package/sums.py "$OUT"
python3 -I tools/package/old_names.py --check "$OUT"
ls -l "$OUT"
