# EmuLoader ReLoaded: one Makefile for Windows (MSYS2), Linux and macOS. It finds out by itself
# where it is; the commands are the same everywhere:
#
#   make deps        installs what the build needs (once)
#   make             builds the program (a release build)
#   make run         builds and starts it
#   make dist        puts the program, with its data and guide, in a folder of its own
#   make clean       removes the build and dist folders, for a build from nothing
#
# Windows: MSYS2 (https://www.msys2.org), in its UCRT64 shell (or MINGW64).
#   pacman -S make   installs make itself (once: MSYS2 doesn't come with it)
#   build-msys2/, dist-msys2/ (with the DLLs the program uses)
#   make zip         dist-msys2/EmuLoader-ReLoaded-<version>-windows.zip
#   The video previews need mpv's library. Either `make deps-video` (MSYS2's libmpv-2.dll and the
#   DLLs it uses are then gathered by make dist) or MPV_DLL=/path/to/mpv-2.dll (a single-file
#   build, such as the one in a release's zip: make dist MPV_DLL=/g/EmuLoader-ReLoaded/mpv-2.dll).
#   (Makefile.clang64 is another Windows build: clang, without CMake.)
# Linux: Ubuntu, Debian, Mint, Fedora, Arch or openSUSE; install make first (`sudo apt install make`, `sudo dnf install make`, ...).
#   build-linux/, dist-linux/. make deps installs mpv's library too.
#   make install     installs it for you, with its icon in the applications menu (make uninstall)
#   make appimage    dist-linux/EmuLoader-ReLoaded-x86_64.AppImage, one file to give others
#                    (make deps-appimage once; MPV_LIB=/path/to/libmpv.so.2 for the video player)
# macOS: Xcode's command line tools (xcode-select --install) and Homebrew (https://brew.sh).
#   build-macos/, dist-macos/. make dist makes "EmuLoader ReLoaded.app", with Qt in it, which is
#   put in Applications; its settings are in ~/Library/Application Support/EmuLoader.
#   make dmg         dist-macos/EmuLoader-ReLoaded-<version>-macos.dmg, the disk image to give others
#   SIGN="Developer ID Application: ..." signs it with that certificate (without it, for running on
#   this Mac; on others it then has to be allowed in System Settings > Privacy & Security).
#
# Settings: TYPE=Debug (or Release, RelWithDebInfo) for the kind of build; JOBS=n for the number
# of compilers at once.

UNAME   ?= $(shell uname -s)
SYSTEM  := $(if $(filter Linux,$(UNAME)),linux,$(if $(filter Darwin,$(UNAME)),macos,msys2))

BUILD   := build-$(SYSTEM)
DISTDIR := dist-$(SYSTEM)
KIND    := Release
TARGETS := emuloader
TYPE    ?= $(KIND)

OUT     := $(DISTDIR)/EmuLoader-ReLoaded
VERSION := $(shell sed -n 's/^set(EL_VERSION_LABEL "\(.*\)")/\1/p' CMakeLists.txt | tr ' ' '-')
E       :=
README  := $(if $(wildcard release/README.md),release/README.md,README.md)

.PHONY: all deps deps-video configure build dist run zip clean check-shell

all: build

ifeq ($(SYSTEM),msys2)
# ---------------------------------------------------------------- Windows
PREFIX  ?= $(MINGW_PREFIX)
PKG     ?= $(MINGW_PACKAGE_PREFIX)
JOBS    ?=
MPV_DLL ?=
E       := .exe
REV     := $(shell git rev-parse --short HEAD 2>/dev/null || cat .build-rev 2>/dev/null || echo msys2)
CONFIG  := -G Ninja -DEL_BUILD_REV=$(REV)
EXE     := $(BUILD)/EmuLoader-ReLoaded.exe
QTPLUG  := $(PREFIX)/share/qt6/plugins

check-shell:
	@if [ -z "$(PREFIX)" ]; then \
	  echo "Run this in an MSYS2 UCRT64 (or MINGW64) shell: MINGW_PREFIX isn't set in this one."; exit 1; fi

deps: check-shell
	pacman -S --needed --noconfirm make git zip $(PKG)-gcc $(PKG)-cmake $(PKG)-ninja $(PKG)-qt6-base

deps-video: check-shell
	pacman -S --needed --noconfirm $(PKG)-mpv

# The program folder: the program, the MSYS2 DLLs it and its Qt plugins use, its data, languages,
# guide and licenses
dist: build
	rm -rf $(OUT)
	mkdir -p $(OUT)/platforms $(OUT)/styles $(OUT)/imageformats $(OUT)/licenses
	cp $(EXE) $(OUT)/
	$(if $(filter Release,$(TYPE)),strip $(OUT)/EmuLoader-ReLoaded.exe)
	cp $(QTPLUG)/platforms/qwindows.dll $(OUT)/platforms/
	-cp $(QTPLUG)/styles/*.dll $(OUT)/styles/ 2>/dev/null
	-cp $(QTPLUG)/imageformats/*.dll $(OUT)/imageformats/ 2>/dev/null
	@if [ -n "$(MPV_DLL)" ]; then cp "$(MPV_DLL)" $(OUT)/mpv-2.dll; \
	elif [ -f $(PREFIX)/bin/libmpv-2.dll ]; then cp $(PREFIX)/bin/libmpv-2.dll $(OUT)/; \
	else echo "Note: no mpv library (make deps-video, or MPV_DLL=...): the video previews won't play"; fi
	@# every DLL from MSYS2 that these use, and the ones those use
	@for i in 1 2 3; do \
	  find $(OUT) -name '*.exe' -o -name '*.dll' | while read f; do ldd "$$f"; done \
	    | awk '{print $$3}' | grep -i '^$(PREFIX)/bin/' | sort -u \
	    | while read d; do [ -f "$(OUT)/$$(basename $$d)" ] || cp "$$d" $(OUT)/; done; \
	done
	cp -r data_template lang $(OUT)/
	sed 's|<p class="build">Build: dev</p>|<p class="build">Build: $(REV)</p>|' docs/EmuLoader-ReLoaded-Guide.html > $(OUT)/EmuLoader-ReLoaded-Guide.html
	cp -r docs/guide-images $(OUT)/
	cp $(README) $(OUT)/README.md
	cp LICENSE $(OUT)/licenses/EmuLoader-ReLoaded-License.txt
	cp PRIVACY.md $(OUT)/licenses/Privacy-Policy.md
	cp resources/fonts/PressStart2P-OFL.txt third_party/qt/LGPL-3.0.txt third_party/qt/GPL-3.0.txt $(OUT)/licenses/
	cp third_party/qt/README.md $(OUT)/licenses/Qt.md
	cp third_party/lzma/README.md $(OUT)/licenses/LZMA-SDK-7z-decoder.md
	cp third_party/miniz/LICENSE $(OUT)/licenses/miniz-MIT.txt
	@echo "The program is in $(OUT)"

run: dist
	cd $(OUT) && ./EmuLoader-ReLoaded.exe &

zip: dist
	rm -f $(DISTDIR)/EmuLoader-ReLoaded-$(VERSION)-windows.zip
	cd $(DISTDIR) && zip -qr EmuLoader-ReLoaded-$(VERSION)-windows.zip EmuLoader-ReLoaded
	@echo "$(DISTDIR)/EmuLoader-ReLoaded-$(VERSION)-windows.zip"

else
# ---------------------------------------------------------------- Linux and macOS
JOBS    ?= $(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2)
SUDO    := $(shell [ "$$(id -u)" = 0 ] || echo sudo)
CONFIG  := $(if $(filter macos,$(SYSTEM)),-DCMAKE_PREFIX_PATH="$(shell brew --prefix qt 2>/dev/null)")

check-shell:
	@command -v cmake >/dev/null || { echo "CMake isn't installed: run \"make deps\" first."; exit 1; }

# (Linux: mpv's library plays the video previews)
deps:
ifeq ($(SYSTEM),macos)
	@command -v brew >/dev/null || { echo "Install Homebrew first: https://brew.sh"; exit 1; }
	brew install cmake qt
else
	@if command -v apt-get >/dev/null; then \
	  $(SUDO) apt-get update && $(SUDO) apt-get install -y git g++ cmake qt6-base-dev qt6-tools-dev && \
	  { $(SUDO) apt-get install -y libmpv2 || $(SUDO) apt-get install -y libmpv1; }; \
	elif command -v dnf >/dev/null; then $(SUDO) dnf install -y git gcc-c++ cmake qt6-qtbase-devel qt6-qttools-devel mpv-libs; \
	elif command -v pacman >/dev/null; then $(SUDO) pacman -S --needed git gcc cmake qt6-base qt6-tools mpv; \
	elif command -v zypper >/dev/null; then $(SUDO) zypper install -y git gcc-c++ cmake qt6-base-devel qt6-tools-devel libmpv2; \
	else echo "Install a C++ compiler, CMake, Qt 6 (Widgets, with its development files) and libmpv."; exit 1; fi
endif

deps-video: deps

ifeq ($(SYSTEM),macos)
SIGN    ?= -
QTBIN   ?= $(firstword $(wildcard $(shell brew --prefix qt 2>/dev/null)/bin $(shell brew --prefix qtbase 2>/dev/null)/bin))
APP     := $(DISTDIR)/EmuLoader ReLoaded.app
RES     := $(APP)/Contents/Resources
DMG     := $(DISTDIR)/EmuLoader-ReLoaded-$(VERSION)-macos.dmg
BUILT   := $(BUILD)/EmuLoader-ReLoaded.app

# The app bundle: the program with its data, languages, guide and licenses in it (CMakeLists.txt
# puts them there), and Qt (macdeployqt). Signed last: a change after it makes it invalid.
dist: build
	@[ -x "$(QTBIN)/macdeployqt" ] || { echo "macdeployqt isn't found: give Qt's folder of programs, QTBIN=/path/to/Qt/bin"; exit 1; }
	rm -rf "$(APP)"
	mkdir -p $(DISTDIR)
	cp -R $(BUILT) "$(APP)"
	$(if $(filter Release,$(TYPE)),strip "$(APP)/Contents/MacOS/EmuLoader-ReLoaded")
	mkdir -p "$(RES)/licenses"
	cp LICENSE "$(RES)/licenses/EmuLoader-ReLoaded-License.txt"
	cp PRIVACY.md "$(RES)/licenses/Privacy-Policy.md"
	cp resources/fonts/PressStart2P-OFL.txt third_party/qt/LGPL-3.0.txt third_party/qt/GPL-3.0.txt "$(RES)/licenses/"
	cp third_party/qt/README.md "$(RES)/licenses/Qt.md"
	cp third_party/qt/Notices-macos.txt "$(RES)/licenses/Qt-parts.txt"
	cp third_party/lzma/README.md "$(RES)/licenses/LZMA-SDK-7z-decoder.md"
	cp third_party/miniz/LICENSE "$(RES)/licenses/miniz-MIT.txt"
	"$(QTBIN)/macdeployqt" "$(APP)" -always-overwrite
	codesign --force --deep $(if $(filter -,$(SIGN)),,--options runtime --timestamp) --sign "$(SIGN)" "$(APP)"
	codesign --verify --deep --strict "$(APP)"
	@echo "The program is $(APP)"

# The disk image: the app and a shortcut to Applications to drag it to
.PHONY: dmg
dmg: dist
	rm -rf $(DISTDIR)/dmg $(DMG)
	mkdir -p $(DISTDIR)/dmg
	cp -R "$(APP)" $(DISTDIR)/dmg/
	ln -s /Applications $(DISTDIR)/dmg/Applications
	cp $(README) $(DISTDIR)/dmg/README.md
	hdiutil create -volname "EmuLoader ReLoaded" -srcfolder $(DISTDIR)/dmg -ov -format UDZO $(DMG)
	rm -rf $(DISTDIR)/dmg
	@echo "$(DMG)"

# (the program itself, not "open": its messages are then shown here)
run: build
	$(BUILT)/Contents/MacOS/EmuLoader-ReLoaded
else
# The program folder: the program, its data, languages, guide and license (Qt is the system's)
dist: build
	rm -rf $(OUT)
	mkdir -p $(OUT)
	cp $(BUILD)/EmuLoader-ReLoaded $(OUT)/
	$(if $(filter Release,$(TYPE)),strip $(OUT)/EmuLoader-ReLoaded)
	cp -r data_template lang docs/guide-images docs/EmuLoader-ReLoaded-Guide.html $(OUT)/
	cp $(README) $(OUT)/README.md
	cp LICENSE PRIVACY.md $(OUT)/
	@echo "The program is in $(OUT)"

# For this user, in ~/.local (nothing else is changed): the program, and its entry and icon in the
# desktop's applications menu. A new version goes over the old one; the settings, which are in the
# same folder, stay. (Another place: make install TO=/some/folder)
DATAHOME := $(or $(XDG_DATA_HOME),$(HOME)/.local/share)
TO       ?= $(DATAHOME)/EmuLoader-ReLoaded
APPID    := io.github.mc68k.EmuLoader-ReLoaded
ICONS    := $(DATAHOME)/icons/hicolor
.PHONY: install uninstall
install: dist
	mkdir -p "$(TO)" "$(DATAHOME)/applications" "$(ICONS)/256x256/apps"
	cp -r --remove-destination $(OUT)/. "$(TO)/"
	@# where it was built, for the commands Check for Updates shows (JOBS= and TO= only when given)
	@printf '[Source]\nFolder=%s\nJobs=%s\nTo=%s\n' "$(CURDIR)" "$(if $(findstring command,$(origin JOBS)),$(JOBS))" \
	  "$(if $(findstring command,$(origin TO)),$(TO))" > "$(TO)/built-from.ini"
	cp resources/linux/EmuLoader.png "$(ICONS)/256x256/apps/$(APPID).png"
	sed 's|@FOLDER@|$(TO)|' resources/linux/EmuLoader-ReLoaded.desktop.in > "$(DATAHOME)/applications/$(APPID).desktop"
	-@touch "$(ICONS)"; update-desktop-database "$(DATAHOME)/applications" 2>/dev/null; true
	@echo "Installed in $(TO), and in the applications menu as EmuLoader ReLoaded"

# The whole program in one file that runs without being installed: made on Ubuntu 24.04 it runs there
# and on newer systems. MPV_LIB=/path/to/libmpv.so.2 puts the video player in (tools/build-libmpv-linux.sh
# makes it; the distributions' own is under the GPL, which the program's license doesn't go with).
APPIMAGE := $(DISTDIR)/EmuLoader-ReLoaded-x86_64.AppImage
.PHONY: appimage deps-appimage
appimage: dist
	MPV_LIB="$(MPV_LIB)" GUIDE_PICTURES="$(GUIDE_PICTURES)" sh tools/make-appimage.sh $(OUT) $(APPIMAGE)

deps-appimage: deps
	$(SUDO) apt-get install -y qt6-wayland patchelf squashfs-tools file curl ninja-build meson nasm pkg-config autoconf automake libtool libpulse-dev

uninstall:
	rm -f "$(DATAHOME)/applications/$(APPID).desktop" "$(ICONS)/256x256/apps/$(APPID).png"
	@echo "Removed from the applications menu. The program and your settings are still in $(TO): delete that folder to remove them."

run: build
	cd $(BUILD) && ./EmuLoader-ReLoaded
endif

zip:
	@echo "make zip is for Windows; here it's make dist$(if $(filter macos,$(SYSTEM)), or make dmg)"; exit 1
endif

# ---------------------------------------------------------------- everywhere
$(BUILD)/CMakeCache.txt: CMakeLists.txt | check-shell
	cmake -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=$(TYPE) $(CONFIG)
	@touch $@

configure: $(BUILD)/CMakeCache.txt

build: configure
	cmake --build $(BUILD) --target $(TARGETS) $(if $(JOBS),-j $(JOBS))
	@echo "Built: $(BUILD)/EmuLoader-ReLoaded$(E)"

clean:
	rm -rf $(BUILD) $(DISTDIR)
