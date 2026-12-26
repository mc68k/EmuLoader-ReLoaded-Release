#!/bin/sh
# Builds the video player's library for the AppImage, libmpv.so.2, from source, under the LGPL: the
# same parts and versions as the Windows one (tools/build-libmpv-lgpl.sh, third_party/mpv), with
# PulseAudio (or PipeWire) sound. A distribution's own libmpv is under the GPL. It has no video output
# of its own (mpv's X11 one is under the GPL): EmuLoader draws its pictures (src/app/VideoPanel.cpp).
#
#   tools/build-libmpv-linux.sh [work folder]      (default: mpvbuild-linux beside the source folder)
#
# Needs: gcc, g++, meson, ninja, nasm, pkg-config, autotools, git, and PulseAudio's development files.
# The result: <work folder>/out/libmpv.so.2, and the licenses in <work folder>/out/licenses.
set -e
W=${1:-$(cd "$(dirname "$0")/../.." && pwd)/mpvbuild-linux}
SRC=$W/src
P=$W/prefix
B=$W/build
OUT=$W/out
JOBS=${JOBS:-$(nproc)}
mkdir -p "$SRC" "$P" "$B" "$OUT/licenses"

fetch() { # repository tag folder
  [ -d "$SRC/$3" ] || git clone -q --depth 1 --branch "$2" "https://github.com/$1" "$SRC/$3"
}
fetch mpv-player/mpv v0.35.1 mpv
fetch FFmpeg/FFmpeg n5.1.4 FFmpeg
fetch libass/libass 0.17.1 libass
fetch freetype/freetype VER-2-13-2 freetype
fetch fribidi/fribidi v1.0.13 fribidi
fetch harfbuzz/harfbuzz 8.3.0 harfbuzz
fetch madler/zlib v1.3.1 zlib

# (the paths in the library start with "mpvbuild", not with this computer's folders)
MAP="-ffile-prefix-map=$W=mpvbuild"
export CFLAGS="-O2 -fPIC $MAP" CXXFLAGS="-O2 -fPIC $MAP"
export PKG_CONFIG_PATH="$P/lib/pkgconfig"
mesonbuild() { # source folder, options...
  name=$1; shift
  [ -d "$B/$name" ] || meson setup --prefix "$P" --libdir lib --default-library "${LIBRARY:-static}" --buildtype release --wrap-mode nofallback \
    "$B/$name" "$SRC/$name" "$@" >"$B/$name.log" 2>&1 || { tail -5 "$B/$name.log"; exit 1; } # (Meson says why on its output)
  ninja -C "$B/$name" -j "$JOBS" install >/dev/null
}

if [ ! -f "$P/lib/libz.a" ]; then
  mkdir -p "$B/zlib" && cd "$B/zlib"
  "$SRC/zlib/configure" --prefix="$P" --static >/dev/null
  make -j "$JOBS" install >/dev/null
fi
[ -f "$P/lib/libfreetype.a" ] || mesonbuild freetype -Dbrotli=disabled -Dbzip2=disabled -Dharfbuzz=disabled -Dpng=disabled -Dzlib=system -Dtests=disabled
[ -f "$P/lib/libfribidi.a" ] || mesonbuild fribidi -Ddocs=false -Dbin=false -Dtests=false
[ -f "$P/lib/libharfbuzz.a" ] || mesonbuild harfbuzz -Dfreetype=enabled -Dglib=disabled -Dgobject=disabled -Dcairo=disabled -Dicu=disabled \
  -Dgraphite2=disabled -Dtests=disabled -Ddocs=disabled -Dutilities=disabled -Dintrospection=disabled
if [ ! -f "$P/lib/libass.a" ]; then
  cd "$SRC/libass" && [ -f configure ] || ./autogen.sh >/dev/null
  mkdir -p "$B/libass" && cd "$B/libass"
  "$SRC/libass/configure" --prefix="$P" --enable-static --disable-shared --with-pic --disable-fontconfig --disable-libunibreak --disable-require-system-font-provider >/dev/null
  make -j "$JOBS" install >/dev/null
fi

# FFmpeg: LGPL (no --enable-gpl, no --enable-nonfree); decoding only, as in the Windows build
if [ ! -f "$P/lib/libavcodec.a" ]; then
  mkdir -p "$B/FFmpeg" && cd "$B/FFmpeg"
  "$SRC/FFmpeg/configure" --prefix="$P" --extra-cflags="$MAP" --enable-pic \
    --enable-static --disable-shared --disable-programs --disable-doc --disable-debug --disable-autodetect \
    --enable-zlib --disable-network --disable-indevs --disable-outdevs --disable-postproc \
    --disable-encoders --enable-encoder=png,mjpeg --disable-muxers --disable-hwaccels >/dev/null
  make -j "$JOBS" install >/dev/null
fi

# mpv: the library only, LGPL. The names of the parts linked into it stay its own.
rm -rf "$B/mpv"
LIBRARY=shared mesonbuild mpv -Dauto_features=disabled -Dprefer_static=true -Dlibmpv=true -Dcplayer=false -Dgpl=false \
  -Dbuild-date=false -Dgl=disabled -Dpulse=enabled -Dc_link_args='-Wl,--exclude-libs,ALL -Wl,-Bsymbolic'
cp "$P/lib/libmpv.so.2" "$OUT/libmpv.so.2"
strip "$OUT/libmpv.so.2"

cp "$SRC/mpv/LICENSE.LGPL" "$OUT/licenses/mpv-LGPL-2.1.txt"
cp "$SRC/FFmpeg/COPYING.LGPLv2.1" "$OUT/licenses/FFmpeg-LGPL-2.1.txt"
cp "$SRC/libass/COPYING" "$OUT/licenses/libass-ISC.txt"
cp "$SRC/freetype/docs/FTL.TXT" "$OUT/licenses/FreeType-FTL.txt"
cp "$SRC/fribidi/COPYING" "$OUT/licenses/FriBidi-LGPL-2.1.txt"
cp "$SRC/harfbuzz/COPYING" "$OUT/licenses/HarfBuzz-MIT.txt"
cp "$SRC/zlib/LICENSE" "$OUT/licenses/zlib.txt"
echo "Made $OUT/libmpv.so.2"
