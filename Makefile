# EmuLoader ReLoaded: building on Windows with MSYS2 (https://www.msys2.org)
#
# In an MSYS2 UCRT64 shell (or MINGW64), in this folder:
#   pacman -S make   installs make itself (once: MSYS2 doesn't come with it)
#   make deps        installs what the build needs with pacman (once)
#   make             builds EmuLoader-ReLoaded.exe (a release build, in build-msys2/)
#   make dist        puts the program, with its DLLs, data and guide, in dist-msys2/EmuLoader-ReLoaded/
#   make run         builds, gathers and starts it
#   make zip         dist-msys2/EmuLoader-ReLoaded-<version>-windows.zip
#   make clean       removes the build and dist folders
#
# The video previews need mpv's library. Either `make deps-video` (MSYS2's libmpv-2.dll and the
# DLLs it uses are then gathered by make dist) or MPV_DLL=/path/to/mpv-2.dll (a single-file
# build, such as the one in a release's zip: make dist MPV_DLL=/g/EmuLoader-ReLoaded/mpv-2.dll).
#
# Settings: TYPE=Debug (or Release, RelWithDebInfo) for the kind of build; JOBS=n for the number
# of compilers at once.

PREFIX  ?= $(MINGW_PREFIX)
PKG     ?= $(MINGW_PACKAGE_PREFIX)
JOBS    ?=
MPV_DLL ?=

BUILD   := build-msys2
DISTDIR := dist-msys2
KIND    := Release
TARGETS := emuloader
TYPE    ?= $(KIND)

REV     := $(shell git rev-parse --short HEAD 2>/dev/null || cat .build-rev 2>/dev/null || echo msys2)
VERSION := $(shell sed -n 's/^set(EL_VERSION_LABEL "\(.*\)")/\1/p' CMakeLists.txt | tr ' ' '-')
OUT     := $(DISTDIR)/EmuLoader-ReLoaded
EXE     := $(BUILD)/EmuLoader-ReLoaded.exe
QTPLUG  := $(PREFIX)/share/qt6/plugins

.PHONY: all deps deps-video configure build dist run zip clean check-shell

all: build

check-shell:
	@if [ -z "$(PREFIX)" ]; then \
	  echo "Run this in an MSYS2 UCRT64 (or MINGW64) shell: MINGW_PREFIX isn't set in this one."; exit 1; fi

deps: check-shell
	pacman -S --needed --noconfirm make git zip $(PKG)-gcc $(PKG)-cmake $(PKG)-ninja $(PKG)-qt6-base

deps-video: check-shell
	pacman -S --needed --noconfirm $(PKG)-mpv

$(BUILD)/build.ninja: CMakeLists.txt | check-shell
	cmake -S . -B $(BUILD) -G Ninja -DCMAKE_BUILD_TYPE=$(TYPE) -DEL_BUILD_REV=$(REV)

configure: $(BUILD)/build.ninja

build: $(BUILD)/build.ninja
	cmake --build $(BUILD) --target $(TARGETS) $(if $(JOBS),-j $(JOBS))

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
	cp -r $(BUILD)/data_template lang $(OUT)/
	sed 's|<p class="build">Build: dev</p>|<p class="build">Build: $(REV)</p>|' docs/EmuLoader-ReLoaded-Guide.html > $(OUT)/EmuLoader-ReLoaded-Guide.html
	cp -r docs/guide-images $(OUT)/
	cp $(if $(wildcard release/README.md),release/README.md,README.md) $(OUT)/README.md
	cp LICENSE $(OUT)/licenses/EmuLoader-ReLoaded-License.txt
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

clean:
	rm -rf $(BUILD) $(DISTDIR)
