# Qt

EmuLoader ReLoaded is built with Qt 6.4.2 (https://www.qt.io), by The Qt Company Ltd. and other contributors.
Qt is used under the GNU Lesser General Public License, version 3 (`Qt-LGPL-3.0.txt`, which adds to the GNU
General Public License, version 3: `Qt-GPL-3.0.txt`).

On Windows, Qt is built into EmuLoader-ReLoaded.exe. To use a changed Qt, build the program again with it: EmuLoader
ReLoaded's source code has everything that takes (https://github.com/mc68k/EmuLoader-ReLoaded-Release). In an MSYS2
CLANG64 shell, `tools/build-qt-clang64.sh static` builds Qt from its source, and `make -f Makefile.clang64` builds
EmuLoader ReLoaded with it. With a Qt in DLLs, the same Makefile builds a program that has them beside it, where they
can be replaced. On Linux, Qt's libraries are separate files (in the AppImage, or the system's own).

Qt's source code: https://download.qt.io/archive/qt/6.4/6.4.2/single/ and https://code.qt.io. EmuLoader
ReLoaded uses Qt as it is, without changes.
