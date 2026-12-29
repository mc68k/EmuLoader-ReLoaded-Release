# Qt

EmuLoader ReLoaded is built with Qt (https://www.qt.io), by The Qt Company Ltd. and other contributors: Qt 6.4.2 for
Windows and Linux, and Qt 6.9.3 for macOS.
Qt is used under the GNU Lesser General Public License, version 3 (`Qt-LGPL-3.0.txt`, which adds to the GNU
General Public License, version 3: `Qt-GPL-3.0.txt`).

On Windows, Qt is built into EmuLoader-ReLoaded.exe. To use a changed Qt, build the program again with it: EmuLoader
ReLoaded's source code has everything that takes (https://github.com/mc68k/EmuLoader-ReLoaded-Release). In an MSYS2
CLANG64 shell, `tools/build-qt-clang64.sh static` builds Qt from its source, and `make -f Makefile.clang64` builds
EmuLoader ReLoaded with it. With a Qt in DLLs, the same Makefile builds a program that has them beside it, where they
can be replaced. On Linux, Qt's libraries are separate files (in the AppImage, or the system's own). On macOS, they are
separate files too, in the app's `Contents/Frameworks` and `Contents/PlugIns` folders, and can be replaced there (sign the
app again afterwards: `codesign --force --deep --sign - "EmuLoader ReLoaded.app"`).

Qt has software by other authors in it, each under its own license: see `Qt-parts.txt` (Windows and macOS), and the
`libraries` folder in the Linux AppImage's licenses.

Qt's source code: https://download.qt.io/archive/qt/6.4/6.4.2/single/ (6.4.2),
https://download.qt.io/archive/qt/6.9/6.9.3/single/ (6.9.3) and https://code.qt.io. EmuLoader ReLoaded uses Qt as it is,
without changes.
