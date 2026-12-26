#!/bin/bash
# Builds Qt 6.4 (qtbase and qtsvg) for EmuLoader's clang build, in the MSYS2 CLANG64 shell:
#   tools/build-qt-clang64.sh            builds into <root>/qt6-clang-new
#   tools/build-qt-clang64.sh clean      the same, from nothing (deletes the build folders first)
#   tools/build-qt-clang64.sh static     a Qt to be built into the program (no DLLs), into <root>/qt6-clang-static
#   tools/build-qt-clang64.sh static clean    the same, from nothing
# What it expects, all in one folder (ROOT=... to say another; default F:\msys64\EmuLoader):
#   llvm-mingw   the compiler (an llvm-mingw release, unpacked)
#   qtbase       Qt's source (qtbase-everywhere-src-6.4.2, renamed)
#   qtsvg        the same for qtsvg
# and, installed: cmake and ninja (pacman -S mingw-w64-clang-x86_64-cmake mingw-w64-clang-x86_64-ninja)
# and Strawberry Perl in C:\Strawberry (MSYS2's own perl writes Qt 6.4's headers with wrong paths).
# OUT=<name> gives the finished Qt's folder another name (default qt6-clang-new: the Qt in use,
# qt6-clang, is left alone until the new one is proven). Each step's output is kept in a .log
# file in its build folder; the script stops at the first step that fails and says which.
set -u
ROOT=${ROOT:-/f/msys64/EmuLoader}
STATIC=
[ "${1:-}" = static ] && { STATIC=1; shift; }
if [ -n "$STATIC" ]; then OUT=${OUT:-qt6-clang-static} BUILT=static; else OUT=${OUT:-qt6-clang-new} BUILT=new; fi
PERL_DIR=${PERL_DIR:-/c/Strawberry/perl/bin}
B=$ROOT/build

say()  { printf '\n== %s\n' "$*"; }
fail() { printf '\nSTOPPED: %s\n' "$*"; exit 1; }
# a step: its name, its log, the command. The log's last lines are shown when it fails.
step() {
    local name=$1 log=$2; shift 2
    say "$name  (log: $log)"
    if ! "$@" > "$log" 2>&1; then
        tail -n 25 "$log"
        fail "$name failed. The whole output is in $log"
    fi
}

# ---- the shell, the folders and the tools
[ "${MSYSTEM:-}" = CLANG64 ] || echo "Note: this isn't the CLANG64 shell (MSYSTEM=${MSYSTEM:-none})"
for d in llvm-mingw/bin qtbase $([ -n "$STATIC" ] || echo qtsvg); do [ -d "$ROOT/$d" ] || fail "$ROOT/$d isn't there"; done
[ -f "$ROOT/qtbase/configure.bat" ] || fail "$ROOT/qtbase has no configure.bat: is it Qt's qtbase source?"
[ -x "$PERL_DIR/perl.exe" ] || fail "no Strawberry Perl in $PERL_DIR (winget install StrawberryPerl.StrawberryPerl)"
export PATH=$PERL_DIR:$ROOT/llvm-mingw/bin:$PATH
export CC=clang CXX=clang++
# (Qt 6.4's headers count on the C++ library to bring these in with other headers; this one no longer does)
export CXXFLAGS="-include iterator -include algorithm -include functional -include utility -include memory"
for t in clang cmake ninja perl; do command -v $t > /dev/null || fail "$t isn't installed (see the top of this script)"; done
case "$(command -v clang)" in "$ROOT"/llvm-mingw/bin/*) ;; *) fail "clang is $(command -v clang), not the one in $ROOT/llvm-mingw/bin";; esac
case "$(command -v perl)" in "$PERL_DIR"/*) ;; *) fail "perl is $(command -v perl), not Strawberry's";; esac
say "Compiler: $(clang --version | head -n 1)"

WROOT=$(cygpath -w "$ROOT")   # F:\msys64\EmuLoader
MROOT=$(cygpath -m "$ROOT")   # F:/msys64/EmuLoader
# MSYS2's own libraries (in its clang64 folder) are kept out: Qt would need their DLLs to run
MSYS_CLANG64=$(cygpath -m /clang64)

if [ "${1:-}" = clean ]; then
    say "Deleting $B/qtbase-$BUILT, $B/qtsvg-$BUILT and $ROOT/$OUT"
    rm -rf "$B/qtbase-$BUILT" "$B/qtsvg-$BUILT" "$ROOT/$OUT"
fi
mkdir -p "$B/qtbase-$BUILT"

# static: Qt and the compiler's own libraries go into the program; without the parts it doesn't use
KIND="-shared"
[ -n "$STATIC" ] && KIND="-static -static-runtime -no-opengl -no-feature-sql -no-feature-testlib"

# ---- qtbase
cd "$B/qtbase-$BUILT" || fail "can't enter $B/qtbase-$BUILT"
if [ ! -f build.ninja ]; then
    # (a batch file with short lines: one long command line is cut in two when pasted or passed on)
    cat > cfg.bat <<BAT
call $WROOT\\qtbase\\configure.bat ^
 -release $KIND -platform win32-clang-g++ -c++std c++17 ^
 -qt-zlib -qt-libpng -qt-libjpeg -qt-freetype -qt-harfbuzz -qt-pcre ^
 -no-icu -no-zstd -no-openssl -no-dbus ^
 -nomake examples -nomake tests ^
 -prefix $WROOT\\$OUT ^
 -- -DCMAKE_IGNORE_PREFIX_PATH=$MSYS_CLANG64
BAT
    step "Configuring qtbase (a minute or two)" configure.log cmd //c cfg.bat
    [ -f build.ninja ] || { tail -n 25 configure.log; fail "the qtbase configure didn't finish (configure.log)"; }
fi
step "Building qtbase (the long one)" build.log cmake --build . --parallel
step "Installing qtbase into $ROOT/$OUT" install.log cmake --install .

if [ -z "$STATIC" ]; then
# ---- qtsvg
mkdir -p "$B/qtsvg-$BUILT"; cd "$B/qtsvg-$BUILT" || fail "can't enter $B/qtsvg-$BUILT"
if [ ! -f build.ninja ]; then
    printf 'call %s\\%s\\bin\\qt-configure-module.bat %s\\qtsvg\r\n' "$WROOT" "$OUT" "$WROOT" > cfg.bat
    step "Configuring qtsvg" configure.log cmd //c cfg.bat
    [ -f build.ninja ] || { tail -n 25 configure.log; fail "the qtsvg configure didn't finish (configure.log)"; }
fi
step "Building qtsvg" build.log cmake --build . --parallel
step "Installing qtsvg" install.log cmake --install .
fi

# ---- the result: everything EmuLoader ships is there, and needs nothing of MSYS2's
say "Checking $ROOT/$OUT"
bad=0
if [ -n "$STATIC" ]; then
    for f in lib/libQt6Core.a lib/libQt6Gui.a lib/libQt6Widgets.a lib/libQt6BundledFreetype.a bin/moc.exe bin/uic.exe bin/rcc.exe \
             plugins/platforms/libqwindows.a plugins/platforms/libqoffscreen.a plugins/styles/libqwindowsvistastyle.a \
             plugins/imageformats/libqjpeg.a plugins/imageformats/libqgif.a plugins/imageformats/libqico.a; do
        [ -f "$ROOT/$OUT/$f" ] || { echo "  missing: $f"; bad=1; }
    done
    [ $bad = 0 ] || fail "the new Qt isn't right (see the lines above)"
    say "Done: $MROOT/$OUT"
    exit 0
fi
for f in bin/Qt6Core.dll bin/Qt6Gui.dll bin/Qt6Widgets.dll bin/Qt6Svg.dll bin/moc.exe bin/uic.exe bin/rcc.exe \
         plugins/platforms/qwindows.dll plugins/styles/qwindowsvistastyle.dll plugins/imageformats/qjpeg.dll \
         plugins/imageformats/qgif.dll plugins/imageformats/qico.dll plugins/imageformats/qsvg.dll; do
    [ -f "$ROOT/$OUT/$f" ] || { echo "  missing: $f"; bad=1; }
done
for f in Qt6Core Qt6Gui Qt6Widgets; do
    [ -f "$ROOT/$OUT/bin/$f.dll" ] || continue
    extra=$(llvm-objdump -p "$ROOT/$OUT/bin/$f.dll" | sed -n 's/.*DLL Name: //p' | tr -d '\r' \
            | grep -viE '^(api-ms-|Qt6|libc\+\+\.dll|libunwind\.dll)' \
            | grep -viE '^(kernel32|user32|gdi32|shell32|ole32|oleaut32|advapi32|version|winmm|ws2_32|netapi32|userenv|mpr|imm32|dwmapi|uxtheme|comdlg32|shlwapi|setupapi|dwrite|d3d9|d3d11|d3d12|dxgi|opengl32|winspool|comctl32|authz|ntdll|wtsapi32|shcore|d2d1|bcrypt|crypt32|iphlpapi|dnsapi|secur32|psapi|dbghelp)\.(dll|drv)$' | tr '\n' ' ')
    [ -n "$extra" ] && { echo "  $f.dll also needs: $extra"; bad=1; }
done
[ $bad = 0 ] || fail "the new Qt isn't right (see the lines above)"
say "Done: $MROOT/$OUT"
echo "Try EmuLoader with it:   make -f Makefile.clang64 clean && make -f Makefile.clang64 -j8 run QT=$MROOT/$OUT"
echo "To make it the one in use, rename $OUT to qt6-clang (after deleting or renaming the old one)."
