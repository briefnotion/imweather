#!/bin/sh
# Make a Debian/Ubuntu package of the built imweather (build it first: cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build):
#   packaging/make_deb.sh <version>      e.g. 0.1.0-beta
# Result: build/imweather_<version>_<arch>.deb.   Install it with:   sudo apt install ./imweather_*.deb   (that brings the libraries it needs)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$HERE/..
VERSION=${1:?usage: make_deb.sh <version>}
BIN=$ROOT/build/imweather
[ -x "$BIN" ] || { echo "make_deb: $BIN is not built (cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build)" >&2; exit 1; }
[ -f "$ROOT/data/basemap.bin" ] || { echo "make_deb: data/basemap.bin is missing" >&2; exit 1; }
command -v dpkg-deb >/dev/null 2>&1 || { echo "make_deb: dpkg-deb is needed" >&2; exit 1; }

ARCH=$(dpkg --print-architecture)
DEBVERSION=$(printf '%s' "$VERSION" | sed 's/^v//; s/-/~/')      # 0.1.0-beta is before 0.1.0: ~ sorts it so
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
PKG=$WORK/imweather_${DEBVERSION}_$ARCH

install -Dm755 "$BIN" "$PKG/usr/bin/imweather"
strip --strip-unneeded "$PKG/usr/bin/imweather" 2>/dev/null || true
install -Dm644 "$ROOT/data/basemap.bin" "$PKG/usr/share/imweather/basemap.bin"
install -Dm644 "$ROOT/settings.sample.json" "$PKG/usr/share/imweather/settings.sample.json"
install -Dm644 "$HERE/imweather.desktop" "$PKG/usr/share/applications/imweather.desktop"
install -Dm644 "$HERE/imweather-256.png" "$PKG/usr/share/icons/hicolor/256x256/apps/imweather.png"
install -Dm644 "$HERE/imweather-48.png" "$PKG/usr/share/icons/hicolor/48x48/apps/imweather.png"
install -Dm644 "$ROOT/README.md" "$PKG/usr/share/doc/imweather/README.md"

# the copyright file: imweather's own licence, and what is compiled or shipped in it
{
  echo "Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/"
  echo "Upstream-Name: imweather"
  echo "Source: https://github.com/briefnotion/imweather"
  echo
  echo "Files: *"
  echo "Copyright: the imweather authors"
  echo "License: GPL-3"
  echo " On Debian systems the full text is in /usr/share/common-licenses/GPL-3."
  echo
  echo "Files: third_party/imgui/*"
  echo "Copyright: 2014-2026 Omar Cornut"
  echo "License: MIT"
  sed 's/^$/./; s/^/ /' "$ROOT/third_party/imgui/LICENSE.txt"
  echo
  echo "Files: imterm_remote/*"
  echo "Copyright: the imterm authors"
  echo "License: MIT"
  sed 's/^$/./; s/^/ /' "$ROOT/imterm_remote/LICENSE"
  echo
  echo "Files: third_party/json/*"
  echo "Copyright: 2013-2025 Niels Lohmann"
  echo "License: MIT"
  echo
  echo "Files: src/app/ui_font.cpp"
  echo "Copyright: Christian Robertson (the Roboto Medium font, compressed in the file)"
  echo "License: Apache-2.0"
  echo " On Debian systems the full text is in /usr/share/common-licenses/Apache-2.0."
  echo
  echo "Files: data/basemap.bin"
  echo "Copyright: Natural Earth (naturalearthdata.com), made into this file by tools/make_basemap.cpp"
  echo "License: public-domain"
} > "$WORK/copyright"
install -Dm644 "$WORK/copyright" "$PKG/usr/share/doc/imweather/copyright"

# what the program needs of the system: the libraries it was linked to (dpkg-shlibdeps), else the usual names
DEPENDS=
if command -v dpkg-shlibdeps >/dev/null 2>&1; then
  mkdir -p "$WORK/debian"
  printf 'Source: imweather\n\nPackage: imweather\nArchitecture: any\n' > "$WORK/debian/control"
  DEPENDS=$(cd "$WORK" && dpkg-shlibdeps -O -e"$PKG/usr/bin/imweather" 2>/dev/null | sed -n 's/^shlibs:Depends=//p') || DEPENDS=
fi
[ -n "$DEPENDS" ] || DEPENDS="libc6, libstdc++6, libglfw3, libgl1, libcurl4"

SIZE=$(du -sk "$PKG" | cut -f1)
mkdir -p "$PKG/DEBIAN"
cat > "$PKG/DEBIAN/control" <<CONTROL
Package: imweather
Version: $DEBVERSION
Section: science
Priority: optional
Architecture: $ARCH
Installed-Size: $SIZE
Depends: $DEPENDS
Recommends: imterm
Maintainer: imweather <noreply@github.com>
Homepage: https://github.com/briefnotion/imweather
Description: Weather radar map with live rain, drawn with Dear ImGui
 An overhead map of where you are with the live NOAA rain radar on it: zoom
 and pan, go to a place, saved places, grid, city names, scale bar, and a GPS
 driving card that follows the car (heading up). Runs inside an imterm
 console (also over ssh, drawn on the machine you sit at) or in a window of its
 own. Beta software.
CONTROL

chmod -R go-w "$PKG"
OUT=$ROOT/build/imweather_${DEBVERSION}_$ARCH.deb
dpkg-deb --root-owner-group --build "$PKG" "$OUT" >/dev/null
echo "made: $OUT"
