#!/bin/bash
# Builds the launcher's Linux package: an AppImage with mw3launcher, its art, the read-me and the notices, and the
# SDL3 and SDL3_ttf libraries it loads. No game is in it: the launcher downloads each game (docs/launcher.md, Games
# on demand). Its own build tree, build-linux-pkg, configured with MW3_PACKAGE. Vulkan, X11, Wayland and the audio
# servers are the system's (loaded by SDL at run time), as an AppImage expects. The names are every earlier
# launcher's, so the updater takes it.
# With CEF, an unpacked CEF (the kit's launcher/src/window/CMakeLists.txt says which), it is the launcher on its web pages
# (docs/launcher.md, The next launcher), named -linux.AppImage: with Chromium, and the libraries it needs that a system
# may lack.
# Usage: tools/linux/make-appimage.sh [PREFIX] [TOOLS] [CEF]
#   PREFIX: where SDL3 and SDL3_ttf are installed (tools/deps/build_deps.sh linux's build-deps/linux/prefix;
#           default ../prefix); TOOLS: the folder whose appimage-tools/ holds the AppImage
#           tools, pinned and fetched by get_appimage_tools.sh (default ../deps).
set -e
. "$(dirname "$0")/../package/err_trap.sh"
cd "$(dirname "$0")/../.."
PREFIX=$(cd "${1:-../prefix}" && pwd)
TOOLS="${2:-../deps}"; mkdir -p "$TOOLS"; TOOLS=$(cd "$TOOLS" && pwd)
CEF="${3:+$(cd "$3" && pwd)}"
CHROMIUM=extern/re-kit/tools/window/chromium.py
if [ -n "$CEF" ]; then step "Chromium's files"; python3 -I $CHROMIUM cef linux "$CEF"; fi
TOOLS="$TOOLS/appimage-tools"  # pinned by checksum; downloaded here when missing
step "the AppImage tools"
sh tools/linux/get_appimage_tools.sh "$TOOLS"
export APPIMAGE_EXTRACT_AND_RUN=1  # no FUSE needed (WSL, containers)

step "the launcher's build"
rm -rf build-linux-pkg
cmake -S . -B build-linux-pkg -G Ninja -DCMAKE_BUILD_TYPE=Release -DMW3_PACKAGE=ON -DCMAKE_PREFIX_PATH="$PREFIX" \
  ${CEF:+-DREKIT_WINDOW=ON -DREKIT_WINDOW_TEST=OFF "-DCEF_ROOT=$CEF"}
cmake --build build-linux-pkg --target mw3launcher ${CEF:+rekit_window_files}

VER=$(cat build-linux-pkg/mw3_version.txt)  # the program's own (CMakeLists.txt: never older than a release)
step "the AppDir"
APPDIR=build-linux-pkg/AppDir
mkdir -p "$APPDIR/usr/bin/assets/launcher/ui" "$APPDIR/usr/share/doc/mw3/licenses"
# The launcher is the AppImage's entry (mw3.desktop's Exec).
cp build-linux-pkg/mw3launcher "$APPDIR/usr/bin/"
EXES="-e $APPDIR/usr/bin/mw3launcher"
# The launcher's art (ours): beside the program, where SDL_GetBasePath finds it.
cp assets/launcher/ui/* "$APPDIR/usr/bin/assets/launcher/ui/"
cp assets/launcher/*.png assets/launcher/font.ttf assets/launcher/font_body.ttf "$APPDIR/usr/bin/assets/launcher/"
cp assets/launcher/launcher-settings.json "$APPDIR/usr/bin/assets/launcher/"  # its settings' defaults (docs/launcher-config.md)
mkdir -p "$APPDIR/usr/share/doc/mw3/licenses/saira-condensed"
cp assets/launcher/font-OFL.txt "$APPDIR/usr/share/doc/mw3/licenses/saira-condensed/OFL.txt"
mkdir -p "$APPDIR/usr/share/doc/mw3/licenses/rmlui"
cp extern/re-kit/third_party/rmlui/LICENSE.txt "$APPDIR/usr/share/doc/mw3/licenses/rmlui/"
cp extern/re-kit/third_party/rmlui/Include/RmlUi/Core/Containers/LICENSE.txt "$APPDIR/usr/share/doc/mw3/licenses/rmlui/LICENSE-containers.txt"
mkdir -p "$APPDIR/usr/share/doc/mw3/licenses/miniz"
cp extern/re-kit/third_party/miniz/LICENSE "$APPDIR/usr/share/doc/mw3/licenses/miniz/"
mkdir -p "$APPDIR/usr/share/doc/mw3/licenses/monocypher"
cp extern/re-kit/third_party/monocypher/LICENCE.md "$APPDIR/usr/share/doc/mw3/licenses/monocypher/"
cp tools/linux/README.txt tools/linux/THIRD-PARTY.txt "$APPDIR/usr/share/doc/mw3/"
[ -f LICENSE ] && cp LICENSE "$APPDIR/usr/share/doc/mw3/LICENSE.txt"
if [ -n "$CEF" ]; then
  cp -R assets/launcher/pages "$APPDIR/usr/bin/assets/launcher/"
  mkdir -p "$APPDIR/usr/share/doc/mw3/licenses/chromium"
  cp "$CEF/LICENSE.txt" "$CEF/CREDITS.html" "$APPDIR/usr/share/doc/mw3/licenses/chromium/"
  cat tools/package/THIRD-PARTY-chromium.txt >> "$APPDIR/usr/share/doc/mw3/THIRD-PARTY.txt"
fi
# Each library's licence files: from its source tree when the prefix is
# build_deps.sh's, else what the prefix installed.
if [ -d "$PREFIX/../work/src" ]; then
  for d in "$PREFIX"/../work/src/*/; do
    n=$(basename "$d"); mkdir -p "$APPDIR/usr/share/doc/mw3/licenses/$n"
    for f in "$d"LICENSE* "$d"COPYING* "$d"LICENSE.txt "$d"docs/LICENSE.TXT "$d"docs/FTL.TXT "$d"docs/GPLv2.TXT; do
      [ -f "$f" ] && cp "$f" "$APPDIR/usr/share/doc/mw3/licenses/$n/"
    done
  done
else
  for lib in SDL3 SDL3_ttf; do
    mkdir -p "$APPDIR/usr/share/doc/mw3/licenses/$lib"
    find "$PREFIX/share" -ipath "*$lib*" \( -iname "LICENSE*" -o -iname "COPYING*" \) -exec cp {} "$APPDIR/usr/share/doc/mw3/licenses/$lib/" \; 2>/dev/null || true
  done
fi

# The AppImage's own start program and the libfuse in it (LGPL): its notice and licences.
cp -R tools/linux/appimage-runtime "$APPDIR/usr/share/doc/mw3/licenses/appimage-runtime"
# libarchive, zlib and liblzma are linked in: build_deps.sh keeps their licences in the prefix.
[ -d "$PREFIX/share/licenses" ] && cp -R "$PREFIX/share/licenses/." "$APPDIR/usr/share/doc/mw3/licenses/"
# Named BattleTech in menus (2026-11-20), found by its games' names too (Keywords).
mkdir -p build-linux-pkg/desktop
DESKTOP=build-linux-pkg/desktop/mw3.desktop
sed -e 's/^Name=.*/Name=BattleTech/' -e "s/^Comment=.*/Comment=MechWarrior 3, Pirate's Moon and MechWarrior 1 rebuilt, with your own game files/" tools/linux/mw3.desktop > "$DESKTOP"
if [ -n "$CEF" ]; then echo "StartupWMClass=mw3launcher" >> "$DESKTOP"; fi  # its window's id (the kit's app_id)
step "the libraries (linuxdeploy)"
# The libraries they load (SDL's from PREFIX), the desktop entry and icon.
LD_LIBRARY_PATH="$PREFIX/lib:$LD_LIBRARY_PATH" "$TOOLS/linuxdeploy-x86_64.AppImage" --appdir "$APPDIR" $EXES \
  -d "$DESKTOP" -i tools/linux/mw3.png
KNOWN=""
SORTED=()
if [ -n "$CEF" ]; then  # after linuxdeploy, which would change its files
  step "Chromium"
  cp -R build-linux-pkg/extern/re-kit/launcher/src/window/files/. "$APPDIR/usr/bin/"
  KNOWN=build-linux-pkg/chromium-files.txt
  python3 -I $CHROMIUM packed linux "$(echo "$APPDIR"/usr/bin/chromium-*)" "$CEF" "$KNOWN"
  WINDOW=$(echo "$APPDIR"/usr/bin/chromium-*/launcher-window)
  readelf -d "$WINDOW" | grep -qF 'path: [$ORIGIN]' || { echo "$WINDOW doesn't look for Chromium in its own folder" >&2; exit 1; }
  # Chromium's files first and in one run of bytes, for a small update's sake (the kit's docs/launcher-window.md).
  rm -rf build-linux-pkg/appimagetool && mkdir -p build-linux-pkg/appimagetool
  (T=$(realpath "$TOOLS/appimagetool-x86_64.AppImage"); cd build-linux-pkg/appimagetool && "$T" --appimage-extract usr/bin/mksquashfs >/dev/null)
  SMALL=extern/re-kit/tools/window/small_update.py
  ORDER="$PWD/build-linux-pkg/chromium-order.txt"
  python3 -I $SMALL run "$KNOWN" "$APPDIR" "usr/bin/$(basename "$APPDIR"/usr/bin/chromium-*)" build-linux-pkg/appimagetool/squashfs-root/usr/bin/mksquashfs "$ORDER" \
    -comp zstd -Xcompression-level 22 -b 128K -root-owned -noappend -no-fragments -mkfs-time 0
  SORTED=(--mksquashfs-opt -no-fragments --mksquashfs-opt -sort --mksquashfs-opt "$ORDER")
  python3 -I extern/re-kit/tools/window/libraries.py "$(echo "$APPDIR"/usr/bin/chromium-*)" "$APPDIR/usr/share/doc/mw3/licenses/linux-libraries"
fi
step "the AppDir's checks"
# The launcher alone, as the entry (AppRun follows the desktop file's Exec): no game program in it.
[ -x "$APPDIR/usr/bin/mw3launcher" ] || { echo "no mw3launcher in the AppDir" >&2; exit 1; }
for p in mw3 mw3pm mw1 mw3import; do [ ! -e "$APPDIR/usr/bin/$p" ] || { echo "$p in the launcher's AppImage" >&2; exit 1; }; done
grep -qx 'Exec=mw3launcher' "$APPDIR"/*.desktop || { echo "the AppImage does not start the launcher" >&2; exit 1; }
# No local path or user name in anything shipped (release.md, Privacy).
python3 -I tools/deps/check_paths.py "$APPDIR" ${KNOWN:+--known "$KNOWN"} || exit 1
step "the AppImage"
mkdir -p build-linux-pkg/dist
OUT="build-linux-pkg/dist/BattleTech-Launcher-$VER-$([ -n "$CEF" ] && echo linux || echo x86_64).AppImage"
ARCH=x86_64 "$TOOLS/appimagetool-x86_64.AppImage" --runtime-file "$TOOLS/runtime-x86_64" \
  ${CEF:+--comp zstd --mksquashfs-opt -Xcompression-level --mksquashfs-opt 22} ${SORTED[@]+"${SORTED[@]}"} "$APPDIR" "$OUT"
if [ -n "$CEF" ]; then
  step "the small package"
  python3 -I $SMALL make linux "$OUT" "${OUT%.AppImage}.update" build-linux-pkg/small-linux.json
  python3 -I $SMALL check linux "${OUT%.AppImage}.update" "$OUT" build-linux-pkg/small-linux.json
fi
echo "$OUT"
