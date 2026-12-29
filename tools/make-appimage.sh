#!/bin/sh
# Makes the AppImage: EmuLoader ReLoaded for Linux in one file, which runs without being installed.
#
#   make appimage                    (builds the program first, then runs this)
#   tools/make-appimage.sh <folder with the program, as "make dist" makes it> <the file to make>
#
# In it: the program and its files, Qt 6, and the video player's library (MPV_LIB=/path/to/libmpv.so.2,
# made by tools/build-libmpv-linux.sh, with its licenses folder beside it). What every desktop has
# (the C library, X11, fonts, graphics drivers' and PulseAudio's libraries) is the system's own.
# It runs on the Linux it's made on and newer ones: made on Ubuntu 24.04 for the releases.
# The program finds its libraries by their place ($ORIGIN), not through the environment, so MAME and
# the other programs it starts aren't given them.
#
# Needs: patchelf, squashfs-tools, file, curl. GUIDE_PICTURES=<guide-pictures.7z> puts the translated
# guide's pictures in too.
set -e
FROM=${1:?the program folder}
TO=${2:?the file to make}
HERE=$(cd "$(dirname "$0")/.." && pwd)
APPID=io.github.mc68k.EmuLoader-ReLoaded
QMAKE=${QMAKE:-$(command -v qmake6 || command -v qmake)}
PLUGINS=$("$QMAKE" -query QT_INSTALL_PLUGINS)
[ -d "$PLUGINS/platforms" ] || { echo "Qt's plugins aren't in $PLUGINS (QMAKE=/path/to/qmake6)"; exit 1; }
for t in patchelf mksquashfs file; do command -v $t >/dev/null || { echo "$t isn't installed (make deps-appimage)"; exit 1; }; done

# The part that opens the file when it's started, from the AppImage project: this version of it, checked
RUNTIME_URL=https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
RUNTIME_SHA256=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d

APP=$(mktemp -d)
trap 'rm -rf "$APP"' EXIT
BIN=$APP/usr/bin
LIB=$APP/usr/lib
PLUG=$APP/usr/plugins
mkdir -p "$BIN" "$LIB" "$PLUG"
cp -r "$FROM/." "$BIN/"
rm -f "$BIN/built-from.ini"
[ -z "$GUIDE_PICTURES" ] || cp "$GUIDE_PICTURES" "$BIN/guide-pictures.7z"

for p in platforms/libqxcb.so platforms/libqwayland-generic.so platforms/libqoffscreen.so \
         imageformats/libqico.so imageformats/libqjpeg.so imageformats/libqgif.so imageformats/libqwebp.so \
         wayland-shell-integration/libxdg-shell.so wayland-decoration-client/libbradient.so \
         platformthemes/libqxdgdesktopportal.so platforminputcontexts/libibusplatforminputcontextplugin.so \
         platforminputcontexts/libcomposeplatforminputcontextplugin.so tls/libqopensslbackend.so; do
  if [ -f "$PLUGINS/$p" ]; then mkdir -p "$PLUG/$(dirname $p)"; cp -L "$PLUGINS/$p" "$PLUG/$p"; else echo "(without Qt's $p)"; fi
done
[ -f "$PLUG/platforms/libqxcb.so" ] && [ -f "$PLUG/tls/libqopensslbackend.so" ] || { echo "Qt's X11 and TLS plugins are needed"; exit 1; }
printf '[Paths]\nPrefix = ..\nPlugins = plugins\n' > "$BIN/qt.conf"
if [ -n "$MPV_LIB" ]; then
  cp "$MPV_LIB" "$BIN/libmpv.so.2"
  [ ! -d "$(dirname "$MPV_LIB")/licenses" ] || { mkdir -p "$BIN/licenses"; cp "$(dirname "$MPV_LIB")/licenses/"* "$BIN/licenses/"; }
else echo "Note: no mpv library (MPV_LIB=...): the video previews play only where the system has one"; fi

# the libraries these use, and the ones those use, but the system's own (AppImage's "excludelist",
# and libpulse, whose version goes with the sound server's)
SYSTEM='^(ld-linux.*|libc|libm|libdl|librt|libpthread|libresolv|libnsl|libutil|libanl|libBrokenLocale|libthread_db|libstdc\+\+|libgcc_s|libGL|libEGL|libGLX|libGLdispatch|libOpenGL|libdrm|libgbm|libglapi|libX11|libX11-xcb|libxcb|libXau|libXdmcp|libICE|libSM|libasound|libjack|libpipewire.*|libpulse|libpulsecommon.*|libfontconfig|libfreetype|libharfbuzz|libexpat|libfribidi|libz|libuuid|libp11-kit|libusb.*|libwayland-client)\.so'
libs() { # the libraries a file needs, "name path"
  ldd "$1" 2>/dev/null | awk '$2 == "=>" && $3 ~ /^\// {print $1, $3}'
}
# (what only the system's libraries need stays the system's: each file's own needs are followed)
todo=$(find "$BIN" "$PLUG" -maxdepth 2 -type f | xargs file -N | awk -F: '/ELF/ {print $1}')
while [ -n "$todo" ]; do
  next=
  for f in $todo; do
    for name in $(patchelf --print-needed "$f"); do
      echo "$name" | grep -qE "$SYSTEM" && continue
      [ -e "$LIB/$name" ] && continue
      from=$(libs "$f" | awk -v n="$name" '$1 == n {print $2; exit}')
      [ -n "$from" ] || { echo "$name isn't here, and $f needs it"; exit 1; }
      cp -L "$from" "$LIB/$name"
      next="$next $LIB/$name"
    done
  done
  todo=$next
done
# (OpenSSL's are loaded by Qt by name)
for name in libssl.so.3 libcrypto.so.3; do
  [ -e "$LIB/$name" ] || cp -L "$(ldconfig -p | awk -v n=$name '$1 == n {print $NF; exit}')" "$LIB/$name"
done
chmod u+w "$LIB"/*
for f in "$LIB"/*; do strip --strip-unneeded "$f" 2>/dev/null || true; patchelf --set-rpath '$ORIGIN' "$f"; done
find "$PLUG" -name '*.so' | while read -r f; do chmod u+w "$f"; strip --strip-unneeded "$f"; patchelf --set-rpath '$ORIGIN/../../lib' "$f"; done
for f in "$BIN/EmuLoader-ReLoaded" "$BIN/libmpv.so.2"; do [ ! -f "$f" ] || patchelf --set-rpath '$ORIGIN/../lib' "$f"; done

# the licenses of what's packed: Qt's and the program's parts as in the Windows version, and those the
# distribution has for its libraries
mkdir -p "$BIN/licenses/libraries"
cp "$HERE/LICENSE" "$BIN/licenses/EmuLoader-ReLoaded-License.txt"
cp "$HERE/PRIVACY.md" "$BIN/licenses/Privacy-Policy.md"
cp "$HERE/resources/fonts/PressStart2P-OFL.txt" "$HERE/third_party/qt/LGPL-3.0.txt" "$HERE/third_party/qt/GPL-3.0.txt" "$BIN/licenses/"
cp "$HERE/third_party/qt/README.md" "$BIN/licenses/Qt.md"
cp "$HERE/third_party/mpv/README.md" "$BIN/licenses/mpv.md"
cp "$HERE/third_party/lzma/README.md" "$BIN/licenses/LZMA-SDK-7z-decoder.md"
cp "$HERE/third_party/miniz/LICENSE" "$BIN/licenses/miniz-MIT.txt"
if command -v dpkg >/dev/null; then
  for f in "$LIB"/*; do
    where=$(ldconfig -p | awk -v n="$(basename "$f")" '$1 == n {print $NF; exit}')
    [ -n "$where" ] || continue
    pkg=$( (dpkg -S "$(readlink -f "$where")" 2>/dev/null || dpkg -S "$where" 2>/dev/null || dpkg -S "${where#/usr}" 2>/dev/null) | head -1 | cut -d: -f1)
    [ -z "$pkg" ] || [ ! -f "/usr/share/doc/$pkg/copyright" ] || cp -L "/usr/share/doc/$pkg/copyright" "$BIN/licenses/libraries/$pkg.txt"
  done
fi

ln -s usr/bin/EmuLoader-ReLoaded "$APP/AppRun"
sed 's|^Exec=.*|Exec=EmuLoader-ReLoaded|; /^TryExec=/d; /^Path=/d' "$HERE/resources/linux/EmuLoader-ReLoaded.desktop.in" > "$APP/$APPID.desktop"
cp "$HERE/resources/linux/EmuLoader.png" "$APP/$APPID.png"
ln -s "$APPID.png" "$APP/.DirIcon"

mkdir -p "$(dirname "$TO")"
RUNTIME=${RUNTIME:-$(dirname "$TO")/appimage-runtime-x86_64}
[ -f "$RUNTIME" ] || curl -fsSL -o "$RUNTIME" "$RUNTIME_URL"
echo "$RUNTIME_SHA256  $RUNTIME" | sha256sum -c --quiet || { echo "The AppImage runtime isn't the one expected: delete $RUNTIME"; exit 1; }
rm -f "$TO.squashfs"
mksquashfs "$APP" "$TO.squashfs" -root-owned -noappend -no-progress -quiet -comp zstd -Xcompression-level 19 -b 256K
cat "$RUNTIME" "$TO.squashfs" > "$TO"
rm -f "$TO.squashfs"
chmod 755 "$TO"
echo "$TO ($(du -h "$TO" | cut -f1))"
