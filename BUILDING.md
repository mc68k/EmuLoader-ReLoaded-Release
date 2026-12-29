# EmuLoader ReLoaded 1.4.1 — C++/Qt port (MAME family)

*A community continuation of EmuLoader, originally created by Ciro Alfredo Consentino (1974–2021). Ported from his Emuloader v8.9.4.*

Written in C++17 and Qt 6, scoped to MAME and HBMAME. It is built and tested on Windows and Linux (the code is
meant to build on macOS too), and it reads and writes the same files as the Delphi EmuLoader, so an existing installation
can be used directly:

```
EmuLoader-ReLoaded.exe --data "C:\Games\EmuLoader"
```

## Windows quick start (prebuilt zip)

Or start `EmuLoader-ReLoaded-1.4.1-setup.exe`, which installs it beside MAME's folder (see `README.md`).

1. Unzip `EmuLoader-ReLoaded-1.4.1-windows.zip` anywhere (not under Program Files).
2. To use your existing EmuLoader setup, either copy the *contents* of the
   `EmuLoader-ReLoaded` folder into your EmuLoader folder (it will not overwrite
   `EmuLoader.exe`; the new program is `EmuLoader-ReLoaded.exe`), or run it with
   `--data "C:\path\to\your\EmuLoader"`.
3. To start fresh, just run `EmuLoader-ReLoaded.exe`, then Menu Options (the orb) >
   MAME/Arcade > Emulators Setup, Select `mame.exe`, OK, and let it create the list.

It keeps its own files in the `EmuLoaderRL` folder of your EmuLoader folder and
never writes to the original's. The first time it starts, it copies your
settings, favorites, play history, custom parameters and image and video
settings from the original, then makes the games list again from MAME. MAME's
own files (`mame.ini`, `ui.ini`, the `ini` folder) are shared, as they belong to
MAME. In a folder of its own, the first start asks once for the
folder of the original or of an earlier copy of EmuLoader ReLoaded to copy from
(its whole `EmuLoaderRL` folder, then), or Skip. Make a backup copy of your EmuLoader folder anyway.

Every feature of the original is ported, except a few left out on purpose (see **Porting status** below). The user guide,
`EmuLoader-ReLoaded-Guide.html` (also Help > EmuLoader ReLoaded User Guide, or F1), covers
features, operation and the differences from the original.

## How the port works

The original is about 256,000 lines of Pascal and 119 forms. Retyping the
windows by hand would take months and drift from the original, so the port
converts what can be converted mechanically and hand-ports the logic.

1. **Forms are converted, not redrawn.** `tools/dfm2ui.py` turns every Delphi
   `.dfm` into a Qt Designer `.ui` (`forms/`). Every control keeps its exact
   position, size, caption, hint, font and color. Delphi-only behavior
   (Align, Anchors, gradient panel styles, initial visibility, event handler
   names) travels along as `vcl*` properties. Menus are written to
   `<Form>.menus.json` with their original captions, order and names.

2. **A small runtime makes them behave like VCL** (`src/ui/`).
   `vcl::apply()` runs after `setupUi()` and reproduces Align and Anchors on
   resize, pixel font sizes, colors, grouped speed buttons and float sliders.
   It also formats "value labels" from their hints, as the Delphi OnChange
   handlers do. `ElWidgets` draws TPanelEx's gradient styles (ported from
   `PanelEx.pas`), TShadowLabel's shadow, splitters, shapes and bevels.

3. **MAME option handling is data, not code.** `tools/extract_mame_options.py`
   reads `uMAMESettings.pas` and generates `src/forms/MameOptionMap.inc`: 257
   option groups mapped to the control that edits them. Each entry records
   MAME's aliases, the control kind and the value list or precision. One
   generic reader/writer replaces about 3,600 lines of if/else. The roughly 40
   options with custom logic (screens, BIOS, language, plugins, ...) are
   hand-ported in `MameSettingsExtras.cpp`. The script also generates
   `src/forms/MameOptionEnable.inc` from `EnableSettingsIniMAME`: controls that
   start grayed out and are enabled only when the user's mame.ini has the option,
   so the window follows the MAME version in use. `settingsview` (a development
   tool) opens the window on a data folder, changes controls and saves, for testing.

4. **Core logic is plain C++/Qt Core** (`src/core/`):
   - `ElDatabase` reads and writes `arcade\games\mame.el` and `.elstatus`, the
     format in `docs/arcade/el-listformat.txt`. It builds them from
     `mame -listxml` plus a quick ROM scan.
   - `MameIni` keeps the layout of MAME `.ini` files, and `MameIniChain` ports
     the 13-level per-machine chain (`GetCustomIniFileMAME`).
   - `WinIni` handles `EmuLoader.ini` (like TMemIniFile).
   - `Frontend` handles the data folder, emulator path and version, ini
     folder and ROM folders.

## Building

You need Qt 6 (Widgets; UiTools is optional and only used by `formview`) and
CMake 3.19 or newer.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
build/EmuLoader-ReLoaded  # the program (EmuLoader-ReLoaded.exe on Windows)
```

* **Windows:** install Qt 6 with the online installer (MSVC or MinGW kit).
  Open `CMakeLists.txt` in Qt Creator, or run the commands above from a Qt
  command prompt. Run `windeployqt build\EmuLoader-ReLoaded.exe` to collect the Qt
  DLLs.
* **Windows with MSYS2:** in a UCRT64 shell, `pacman -S make` and then `make deps` once (installs GCC, CMake, Ninja and
  Qt 6 with pacman), then `make` builds the program and `make dist` puts it, with the DLLs it
  needs, in `dist-msys2/EmuLoader-ReLoaded/` (`make run` starts it, `make zip` packs it). For
  the video previews, `make deps-video` (MSYS2's mpv) or `make dist MPV_DLL=/path/to/mpv-2.dll`.
* **Windows with clang and plain make (no CMake):** in an MSYS2 CLANG64 shell, with the llvm-mingw compiler
  and a static Qt built with it once (`tools/build-qt-clang64.sh static`), `make -f Makefile.clang64` builds
  `build-static/EmuLoader-ReLoaded.exe`, with Qt in it: no DLLs but `mpv-2.dll`, the video player (`run` starts it, `clean`
  starts over; the folders are set at the top of the file). With a Qt that is DLLs it builds in `build-make/`, and
  `deploy` puts them beside it.
* **Cross-compiling from Linux:** `tools/package-windows.sh [/path/to/static-qt6-for-clang]`
  builds the Windows version with clang (llvm-mingw) and a static Qt and produces
  `dist/EmuLoader-ReLoaded-1.4.1-windows.zip`: the downloads are made this way. `EL_STATIC=0` uses a Qt in DLLs
  (into `dist-clang/`), `EL_TOOLCHAIN=gcc` MinGW GCC with a Qt in DLLs (into `dist-gcc/`).
* **Linux:** install make (Ubuntu, Debian and Mint: `sudo apt install make`; Fedora: `sudo dnf install make`; Arch:
  `sudo pacman -S make`; openSUSE: `sudo zypper install make`), then `make deps` once (installs the compiler, CMake, Qt 6 and
  mpv's library), then `make` builds `build-linux/EmuLoader-ReLoaded` and `make run` starts it
  (`make dist` gathers the program and its data in `dist-linux/`, `make clean` starts over). `make install` puts it
  in `~/.local/share/EmuLoader-ReLoaded`, with its icon in the applications menu (`make uninstall` takes it out). Check for Updates then shows the
  commands that get, build and install a new version (from the folder and `JOBS=` in `built-from.ini`, which `make install` writes). A distribution's MAME (`/usr/games/mame`) works: its settings are then in
  `~/.mame`. On a Wayland desktop the program runs through XWayland, which the video previews need.
* **AppImage** (Linux in one file, for giving to others): on Ubuntu 24.04, `make deps-appimage` once,
  `tools/build-libmpv-linux.sh` for the video player's library, then
  `make appimage MPV_LIB=/path/to/mpvbuild-linux/out/libmpv.so.2` makes `dist-linux/EmuLoader-ReLoaded-x86_64.AppImage`
  (`tools/make-appimage.sh`). It runs on the Ubuntu it's made on and newer systems, needs nothing installed but MAME,
  and keeps its settings in `~/.local/share/EmuLoader-ReLoaded`, where `make install` has them too. Released under
  that same name, Install Update replaces the file itself (the old one goes to `previous-version` in that folder).
* **macOS** (not tried on a Mac yet; Apple's compiler and Homebrew's Qt 6 are expected): with Xcode's command
  line tools (`xcode-select --install`) and [Homebrew](https://brew.sh), `make deps` once, then `make` builds
  `build-macos/EmuLoader-ReLoaded.app` and `make run` starts it.
  * `make dist` makes `dist-macos/EmuLoader ReLoaded.app`, with Qt in it, to put in Applications; `make dmg` a
    disk image of it. Without an Apple developer certificate (`SIGN="Developer ID Application: ..."`) another Mac
    asks to allow it: System Settings > Privacy & Security > Open Anyway.
  * In Xcode: `cmake -S . -B build-xcode -G Xcode -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"`, then open
    `build-xcode/EmuLoaderRL.xcodeproj` and choose the `emuloader` scheme.
  * The program's files are in the app (`Contents/Resources`); the settings, favorites and pictures are in
    `~/Library/Application Support/EmuLoader` (`--data <folder>` for another).
  * The video previews play inside EmuLoader ReLoaded with Homebrew's mpv (`brew install mpv`; not tried on a Mac yet).
  * Not there yet: Install Update (Check for Updates opens the page) and `crash.log`
    (macOS keeps its own, in Console > Crash Reports).
  * Its icon and `Info.plist` are in `resources/macos`.

On first run, the program copies `data_template/` (EmuLoader's icons, images
and filter files) into its data folder.

## Data folder

Pass `--data <folder>`, or put the program in the folder. The data folder (an
EmuLoader folder) is only read; this version's own files are in `EmuLoaderRL\`
in it, with the Delphi version's layout (`src/core/Frontend.h`):

| File | Contents |
|---|---|
| `EmuLoaderRL\EmuLoaderRL.ini` | settings: the Delphi version's `EmuLoader.ini`, copied the first time; this version's own in `[EmuLoaderRL]` |
| `EmuLoaderRL\arcade\emulators.ini` | `[MAME] emu_FileName`, `emu_Build`, … |
| `EmuLoaderRL\arcade\games\mame.el`, `mame.elstatus` | games list and have/miss status, made from MAME (never copied) |
| `EmuLoaderRL\favorites\`, `ini_files\`, `el_extras.ini`, `arcade\played_games\`, `arcade\custom_params\` … | copied from the Delphi version the first time |
| `resources\…`, `docs\…`, `arcade\filters\…` | icons and images, documents, catver.ini … (the data folder's, only read) |
| `lang\<code>.ini` | language files (also next to the program) |

Text files keep every character (`src/core/TextFile.h`): EmuLoader's own are Windows-1252, as the Delphi version
writes them, unless the text has a character Windows-1252 can't hold, when they're UTF-8 with a BOM (the Delphi
version reads those too). MAME's files (`mame.ini`, `ui.ini`, `plugin.ini`, `ini\<game>.ini`) are plain ASCII as
they are and UTF-8 with a BOM otherwise: MAME reads a file without the BOM in Windows' own code page. Reading takes
UTF-8 (with or without a BOM) and falls back to Windows-1252.

Files in zip and 7z archives are copied in pieces (`SevenZip::forEachPiece`, miniz's `add_cfile`), so Convert to
Zip, Unzip and Zip Images take a file of any size; nothing over `SevenZip::kMaxLoad` (512 MB) is loaded whole to be
shown.

## Porting status

**Working**

- Main window, converted from `uMain.dfm`. It has the original toolbar pictures and dropdown menus, the search box, the games list, the status bar and the snapshot panel.
- Tool bar: the captions the original draws into the pictures (in English) are shown as text under them instead, translated and sharp at any display scaling (pictures from the 128×128 frames at 150–200%). Buttons widen to fit their caption (two lines past one and a half pictures); buttons that don't fit go into a » menu. Icon Size (Extra Large 68×68, Large 48×48, Small 30×24) works from Menu Options > Games List > Tool Bar Buttons; Large is the default, as in the original. The Parameters button (the original's Emulator Parameters To Use) opens the selected game's custom parameters; the Load Game Using Metadata File (.cue) and Select Default Emulators buttons, for other emulators, are never shown (`MainWindow::removedToolButton`).
- Games list with EmuLoader's icons (parent, clone, BIOS and device, colored for available and gray for missing) and red text for sets with missing ROMs. Columns can be sorted.
- Filters: Have/Miss (all 6 modes), Parent/Clone, Driver Status (the Driver Status Filter window: driver, emulation, color, sound or graphics status; `[ListFilter] DriverStatusCategory`), Favorites, title search, Games Filters (the "All Games" button: `arcade\filters\mame_filters.ini`, by driver and BIOS, without the driver's folder so they work with MAME 0.2xx) and the Miscellaneous Filters (Misc button: ROMs, BIOS, devices, audio, controls, orientation, save state, cocktail, artwork, CHD, no dump, merged, CRC32 collisions, multi-slot machines, catver.ini categories; `ini_files\games_filters.ini` [Miscellaneous]; the ROM flags are worked out from `-listxml` when the list is made and kept as `<romflags>` in the .el) (`src/core/GameFilters.cpp`, `src/app/MiscFiltersDialog.cpp`, `src/app/GamesFiltersDialog.cpp`). Color, sound, graphics, protection and local network come from MAME's `<feature>` lines (MAME 0.190 and later) or the older `<driver>` attributes, and the games list saves them with the cocktail status as the original does (`clrstat`, `sndstat`, `grpstat`, `protectionstat`, `cocktailstat`, `lanstat`). The toolbar pictures and captions change to show the active filter.
- Run Game (double-click, Enter or the menu). MAME starts from its own folder, and its exit code is reported.
- Run Game (Extra) (`FormArcadeRunGameExtraMAME`): play back or record an input file, load a save state (autosave), insert memory cards (the machines with slots are written to `arcade\games\mame_memcard_support.ini` with the games list; last used cards in `arcade\memcard_lastused\mame\`) and record a movie (AVI/MNG/WAV), with the file lists (F2 rename, Delete to the Recycle Bin). Folders come from `mame.ini`; options are compared with the game's whole ini chain (`src/app/RunGameExtraDialog.cpp`).
- Custom Parameters (games list menu): Set / Delete Game Parameters and Parent Game Parameters, in the original's `arcade\custom_params\mame\<name>.txt` (`custom_params=`), used when the game (or a clone without its own) runs; the window shows samples and MAME's `-listslots` / `-listmedia` for the machine (`src/core/RunExtras.cpp`, `src/app/CustomParametersDialog.cpp`).
- Create Arcade Games List (`-listxml`, with a progress window: step, "Found N machines", elapsed time, Cancel keeps the current list; a quick scan of the ROM folders), Reload ROM folders.
- Scan Games (Audit ROMs)... (`src/core/RomAudit.cpp`, `src/app/MainWindowAudit.cpp`, `ScanGamesDialog.cpp`, `ScanResultsDialog.cpp`): one window, made from `FormArcadeScanGamesMode`, in place of the original's Select Scan Mode and Scan Games submenu: which games (all, available, missing, incomplete, selected, with their counts) and how (Full Scan with CHDs and Audio Samples, Quick Scan, Mark Games Available; Scan MAME Sets for software list games), and every scan says what it did. View Missing ROMs/CHDs (`FormArcadeScanGamesResults`, all games or the selected one). The Full Scan has MAME check the sets (`-verifyroms <names...>` in batches, `-verifysoftlist <list>`, `-verifysamples`) instead of the original's own CRC check (`.elrom`, `.miss`), so merged sets are checked too; it asks before updating the games list, and keeps the results in `arcade\games\mame_audit.txt`.
- Emulator Settings dialog, converted from `uMAMESettings.dfm`. All 8 pages work: every option the original reads is read and written, including per-screen settings, the BIOS list (`mame_biossets.ini`, written when the list is created), languages, LUA plugins (`plugin.ini` / `plugin`), controller definitions, snapshot size, debugger font, audio latency (frames from MAME 0.278) and `skip_warnings` (`ui.ini`). The browse, reset and help buttons and the BGFX shader chain list work too. Controls for options your MAME doesn't have stay grayed out, as in the original.
- Custom settings for every chain level: game, driver, horizontal, vertical, debug, raster, vector, LCD, SVG, arcade, console, computer and othersys. You can set or delete each one. Files hold only the values that differ, with an optional check against all previous files ("Validate All Custom Files").
- Image panel: the single image and the 26 multi-image layouts (dual, triple, quad) with resizable splitters, the layout selector and Layout Settings (categories per panel, panels 2/3 on or off, hidden layouts, console/computer categories), all in `screenshot_layouts.ini`; all 17 categories (prev/next, category selector), several images per game (EmuLoader ReLoaded's `name0000.png` and MAME's `name\0000.png` naming, Ctrl + mouse wheel; the wheel alone changes category), folders from MAME's `ui.ini` / `mame.ini`, images in `<category>.zip`, the parent's image for clones, the artwork-to-snapshot fallback, the "not available" pictures, per-category background colors, the hint box (Preferences page 2) and the image menu (Stretch, Stretch Larger Only, Display Parent, Disable Aspect Ratio, Single Background Color, Go To First Image, Show Tool Bar).
- Game Details (games list menu): the game's information and its set files (set, parent, BIOS, devices, CHDs) found or missing, and every ROM and disk with CRC32, SHA-1, size and status. The ROMs come from `mame -listxml <name>` when the window opens (the original reads its `.elrom` file); ROMs are checked by CRC in `.zip` files (`src/core/MachineInfo.cpp`, `src/app/GameDetailsDialog.cpp`).
- Arcade Emulators Setup (`FormArcadeEmulatorsSetup`): the emulator for MAME and HBMAME with its version read from `-version` and written as the original does ("MAME v0.289 (Aug 03 2026)", `emu_Build`, `emu_DateTime` in `arcade\emulators.ini`), Reset System, Clear System, Default Settings (opens Emulator Settings), the MAME site links, and `mame.ini` / `ui.ini` created with `-createconfig` when missing. AlterMAME 1/2 is not carried over: an older MAME build's ROM sets no longer match today's games list (its keys in `emulators.ini` are left as they are).
- Play statistics, in the original's `arcade\played_games\mame.txt` (`hbmame.txt`), so both programs keep the same totals: every play is counted when MAME exits (times played, last played, total playtime), shown in the Played / Last Played / Playtime columns and Game Details. The Last Played tool bar button opens the Top 25 window (Select Game, Select Game and Exit); the games list menu's Reset Selected Games Info clears the playtime, the date, the count or the whole line; Preferences can hide the seconds (`src/core/PlayedGames.cpp`, `src/app/LastPlayedDialog.cpp`).
- Game documents (F3, or Show MAME Game Documents in the games list menu): mameinfo.dat / messinfo.dat, history.xml (or history.dat), story.dat, scores3.htm (or marp.dat) and gameinit.dat from ui.ini's historypath, in the order and display mode of Preferences (single panel above / below / beside the pictures with a splitter, or Images / Docs tabs), with the right-click menu (font, position, Go To, Disable) and the colors of Preferences page 2. Settings in `el_extras.ini` and `lightmode.ini`, as in the original (`src/core/GameDocs.cpp`, `src/app/MainWindowDocs.cpp`).
- Image tools: Rename / Delete Image (image menu; deleted files go to the Recycle Bin), Show Layout Dimensions, Category Settings (folders per system written to MAME's `ui.ini` / `mame.ini` or `sysimagefolders_arcade.ini`, categories shown or hidden, background colors, in `image_category.ini`), Delete Images of Clone Games (with Rename to Parent) and the MAME Images Manager (missing images, images of missing games, invalid images, Scan All Categories; rename, move, delete, also inside zip files: changes written to a new zip that replaces the old one once checked), settings in `el_extras.ini` as the original (`src/core/ImageFinder.cpp`, `src/app/ImageDeleteRenameDialog.cpp`, `ImagesDeleteClonesDialog.cpp`, `CategorySettingsDialog.cpp`, `ImagesManagerDialog.cpp`, `src/core/ImageIndex.cpp`, `ZipArchive.cpp`).
- Video previews: the selected game's video played in the picture panel by the built-in player (`src/app/VideoPanel.cpp`, libmpv), or by your own media player if set (Shift+V, the image tool bar button, the games list menu, or AutoPlay), found in the folder of Video Preview Settings, `videosnaps` folders or the snapshot folders, with the parent's video and the dummy video that stops playback, in `ini_files\videopreview.ini` (`src/core/VideoPreview.cpp`, `src/app/VideoPreviewSettingsDialog.cpp`).
- Help menu: web links, the original's readme/FAQ/quick setup guide and this port's user guide.
- Find a Setting (Menu Options, Ctrl+Shift+F; also a box in Preferences): searches Preferences, MAME Settings and the menus by name, tooltip and description, and "Take me there" opens the page with the setting highlighted, or the menu with the item selected. The entries are collected from the windows' controls and the menus at run time (`src/app/SettingsSearch.cpp`), so new options are found without a list to keep up.
- Languages: every text can be translated (`lang\<code>.ini`, chosen on first start or in Preferences > General); a French example and British English (`en_GB.ini`) are included. See **Languages** below.
- Favorites use the original's `favorites\favorites.txt` (or the `[Preferences] FavoriteFile` profile), so both programs share them. The Favorites Manager (Favorites button menu > More...) lists the profiles: New, Clear Games, Cleanse, Replicate, Delete, edit title (F2) or file name (F3), set active (`src/core/Favorites.cpp`, `src/app/FavoritesManagerDialog.cpp`). Last selected game, filters and window size are remembered.
- The splash screen (TFormStatus): at startup and for long jobs (creating the games list, scanning files), with the original's artwork, texts, timer, count and progress bar color schemes, and Customize Splash Screen (`ini_files\splash.ini` [Splash], the original's keys). New: the neon sign, a tribute to Ciro (`Picture=neon`, the default; `neon.png`, `neon-4K.png` and the parts that light up in `neon/`), with the original's two pictures still there to choose (`original`, `night`), and startup effects (neon sign, vector grid, marquee light-up, card flip, starfield warp, high scores, signal glitch, or Random) with an optional blinking INSERT COIN, drawn with Qt while the games list is read on a second thread (`src/app/SplashView.cpp`, `SplashEffects.cpp`, `SplashScreen.cpp`, `SplashCustomizeDialog.cpp`). The arcade lettering is Press Start 2P (SIL Open Font License, `resources/fonts/`), built into the program.
- Update check (`src/core/UpdateCheck.cpp`, `src/app/UpdateFetch.cpp`, `src/app/MainWindowUpdates.cpp`): Help > Check for Updates, and once a week a few seconds after the start (Settings > General > Check for Updates Once a Week, asked at the first start, `src/app/FirstStart.cpp`; `[EmuLoaderRL] CheckForUpdates`, `UpdateCheckAsked`, `LastUpdateCheck`, `SkipUpdateVersion`), asks GitHub for the latest release of mc68k/EmuLoader-ReLoaded-Release and, when it's newer, shows its notes and offers Install Update (on Linux the commands to run instead, `UpdateInstall::buildCommands`, with Copy Commands), Download It Myself (the release's page), Skip This Version, Remind Me Later and Turn Off. Install Update (`src/app/UpdateDownload.cpp`, `src/core/UpdateInstall.cpp`) downloads the release's `*-windows.zip` asset with a progress window, checks its size and SHA-256 (GitHub's `digest`), unpacks it into `update-download`, moves each file it replaces into `previous-version` (a running program's files can be moved on Windows, not deleted; everything is put back if a file can't be placed), then starts the new version with `--after-update` (it waits up to 30 seconds for the lock the old one holds) and closes. Only the zip's files are touched, so the data folders stay as they are. WinHTTP on Windows (no Qt Network to ship), Qt Network elsewhere; `EMULOADER_UPDATE_URL` points it at a file. What's new is shown in EmuLoader ReLoaded's language when the release repository has `whats-new/<code>.md` (Markdown) at the release's tag, else as the release's page has it.
- Arcade ROMs Folders (each system's `rompath`), Arcade Files Versions (the emulator's version and the games list's, in red when they differ) and Export MAME and Arcade Games List (Full Format, also as Excel CSV; Short Format `gamename=system`; MAME Content Manager Plus; all, visible or selected games; `el_extras.ini` [ExportArcadeGames]) (`src/app/RomsFoldersDialog.cpp`, `FileVersionsDialog.cpp`, `ExportGamesDialog.cpp`).
- Scan MAME/HBMAME Missing Audio Samples (the samples sets from `-listxml` kept in `arcade\games\mame.elsamples`; `src/app/ScanSamplesDialog.cpp`), View Game Manual (PDF) (`manuals\<set>.pdf` in MAME's folder, `manuals_directory` in `sysimagefolders_arcade.ini`, set in Preferences), Number of Players from `nplayers.ini` (with Show Players Info From nplayers.ini Only) and Language from `languages.ini` (column, search, Game Details), the search box's Use Small Icons, Show Filter Labels in Small Tool Bar and Help, and Use Alternate Frontend Icons (`resources\main_icons\alternate`).
- Customize Columns and the columns header font (`src/app/ColumnsEditorDialog.cpp`); the view modes: Grouped (parents with their clones under a title band), Small Icons, Large Icons, Tiles and Thumbnails (`src/app/GamesIconView.cpp`, sharing the details list's model and selection), and Thumbnail Settings (`ThumbnailSettingsDialog.cpp`, `games_filters.ini` [Thumbnails]).
- Help > About (`src/app/AboutDialog.cpp`): the version and build, the setup to copy for a problem report (no folders), links, the folders and the credits.
- The guide in other languages (`src/app/GuideText.cpp`, `src/app/MainWindowGuide.cpp`): F1 opens the guide in EmuLoader ReLoaded's language, or the one chosen in the Guide button's right-click menu > Guide Language (`[EmuLoaderRL] GuideLanguage`). Its text is `lang/guide/<code>.txt` (each English text and, under it, `=` and the translation; `[[Menu Options]]` is the program's own text from `lang/<code>.ini`), put together with the English page each time it's opened, so a correction shows at once. The pictures are in `guide-pictures.7z`, unpacked for a language the first time into `EmuLoaderRL/guide/<code>`.
- The documents that came with versions before 1.3.1 and don't any more (`src/core/RetiredDocs.cpp`) are moved to `previous-version` at the first start, unless they were changed or the folder is the original EmuLoader's.
- Night Mode (`src/app/NightMode.cpp`: the night profile `nightmode\<profile>.ini`, the original's keys and defaults; the program drawn dark through the Fusion style's palette and the forms' colors turned around in `VclRuntime`) and Customize Night Mode Colors (`NightModeDialog.cpp`, with profiles, and Copy Color / Paste Color on a color's right-click menu).
- MAMu_ icons (`src/app/MamuIcons.cpp`): loose `.ico` files and `icons.zip` (`src/core/ZipArchive.cpp`), the parent/clone/device/BIOS/driver options, the folder in Preferences (with the progetto-SNAPS link). The MAMu_ Icons Manager is the Images Manager's Icons category: games with and without an icon, unused and invalid icons (driver icons and `deviceset.ico` aren't), the excluded list (`arcade\el_mamu_exclude.ini`), Create / Edit Icon.
- Smaller menu items: the Special List (`ini_files\special.txt`, with the Misc filter), Select Game at Startup (`[SelectGameStartup]`), Alternate Title Format and Game Title Extra Info, Incremental Search by title or set name, Show Tool Bar / Bound to Games Panel / Show Games Status Bar, the Restore Default and Reset Columns items, the Run Game Confirmation Dialog, Show Favorite Icon in Games, the image Resampler (Off, Linear, Cosine, Hermite; `src/app/ImageResample.cpp`) and the splitter bar's own menu.
- Delete Selected Games Files, Copy/Move Selected Games Files to Folder: one window for one or many games, with the ROM set, CHDs and config/NVRAM files of each, checked by type; deleted files go to the Recycle Bin; CHDs are copied into a folder named after their game (`src/core/GameFiles.cpp`, `src/app/GameFilesDialog.cpp`).
- Customize Tool Bar (`src/app/ToolBarCustomizer.cpp`, in Settings > Tool Bar): the buttons' order by drag and drop, presets, each button shown or not, the search box too (`[ToolBar] GamesFilters_Buttons`), Bound To Games Panel, Show Tool Bar, the icon size; also a right-click on the tool bar.
- The search bar's Controls filter: the control types of `arcade\filters\mame_control_type.ini`; one picked shows the games with it (Include Tool Bar Filters: `[ListFilter] SearchBarControlsIncludeMainFilters`).
- Internet Game Info (`src/core/GameInfoPage.cpp`): the images tool bar's globe and the games list menu open the game's page in the browser: by default a page made from your files (`EmuLoaderRL\gameinfo\<name>.html`: pictures, details, clones, game documents; made again each time), else the website in Preferences (ProgettoEMMA / Arcade Italia, `%s` the set and the list). The original's built-in browser panel isn't ported.
- Preferences: Disable Clone Indent, Multiline Captions (games list and Machines List panel, `GamesListDelegate::twoLineCaption`), Disable "Delete/Copy/Move Games Files" (the three items), Left Align Emulators Info and Games (the Run Game Confirmation Dialog), Enable Diagnostic Log (`EmuLoaderRL\diagnostic.log`, `--debug-log`, 5 MB then `.1`; `src/core/DiagnosticLog.cpp`). Fix RetroArch Image File Names is hidden: it was for the original's non-MAME console games.
- MAME Settings > RAM Size: `arcade\games\mame_ramsize.ini` written with the games list from `<ramoption>` (the original's format), the machine's choices in its custom settings.
- Multi-slot machines (`src/core/MultiSlot.cpp`, `src/app/MultiSlotDialog.cpp`): with several Neo-Geo MVS, ST-V, Mega-Tech or PlayChoice-10 games selected, Run Game opens Multi-Slot Machines (the slots' order, the Neo-Geo board from `arcade\mame_multislot_machines.txt`, the last one kept) and runs `<machine> -cart1 <game> -cart2 <game> ...`; the Neo-Geo and ST-V cartridge lists (`arcade\games\mame_multicart_neogeo.ini`, `_stv.ini`) are made from MAME's hash folder with the games list, and the Show Only Neo-Geo MVS / ST-V Multi-Slot filters use them.
- Console and computer machines (MAME): off by default. Preferences > General > "Enable Console and Computer Support" ([EmuLoaderRL] ConsoleComputerSupport) lists them and shows the Machines tool bar button (arcade / machines with software lists / without, saved in `ini_files\games_filters.ini` [MachineType]) and the console.ini / computer.ini / othersys.ini custom settings. Machines are recognized as in the original: by their software lists (`arcade\games\mame.elsoftlist`, written when the list is created) and AntoPISA's `arcade\filters\mess.ini`.
- MAME software lists (`src/core/SoftwareLists.cpp`, `src/app/MainWindowSoftware.cpp`): Create MAME Software Games List (Update / Overwrite, also run by Create Arcade Games List unless turned off) reads MAME's hash folder into the original's `arcade\mame_softwarelist_games\<list>.el` / `.elstatus` and `arcade\games\mame.elsoftlistreq`; the games are listed with the machines (console/computer support, Machines button > MAME Software List Games), scanned in `roms\<list>\`, run as `mame <machine> [requirement] -<media> <game>` with the machine kept per list (`arcade\mame_machines_usercustom.ini`) and chosen in Select a Machine to Run the Game With (`SelectMachineDialog.cpp`) when there are several; the software list and machine custom parameters; Game Details from the hash file; favorites and play statistics as `nes\smb`; pictures in `snap\<list>\`; history.xml's software entries; the vgmplay filter and the export option; their pictures (`snap\<list>\<name>.png`, `<list>.zip`, `<list>\<list>.zip`, `snap_sl.zip`) in the main window, the Images Manager (Scan Software List Games) and Delete Images of Clone Games. The Machines List panel (`MainWindowMachines.cpp`: Enable MAME Machines Filter Panel; a machine's software list games listed and run with it; its filters, disabled machines, icon size and columns in `[MAMEMachinesFilterPanel]`), Customize MAME Software List and Customize MAME Machines List (`CustomizeListDialog.cpp`, `mame_softlist_exclude.txt` / `mame_machines_exclude.txt`).
- Preferences window, page 1: Don't Minimize, Allow Only One Instance, Ignore Exit Code 1, Hide Command Prompt Box (create list / run game), natural sorting, grayscale icons for sets with missing ROMs, hide seconds in Last Played / Playtime, Show Driver Path (new: `sony/zn1.cpp` or `zn1.cpp` in the Driver Name column; driver custom settings always go to `ini\source\zn1.ini`, as MAME reads them), the status column options (icons, texts, first letter, short titles) the console/computer setting and the game documents' display mode and order. Page 2 (light mode, `ini_files\lightmode.ini`): tool bar background (Windows theme / gradient / solid), search panel colors, the games list selection bar (gradient, alpha blending, round corners; missing-ROMs and inactive colors), status bar, list background color and image (tiled or not), the games list splitter style (the 17 TMS styles, single color, grip), the image border color, the image layout splitters, the image hint box and the game documents' colors and font, previewed live.

- Main CPU filter (Misc Filters > Filter MAME Games by Main CPU): a row under the tool bar, the CPU kept in the games list (`<maincpu>`).

**Left out on purpose.** The original Scan Games Mode window's Add MAME Device Sets With No ROMs (a hidden developer switch: the device sets without ROMs are never shown and aren't needed to check ROMs). AlterMAME. Browse Games With an arcade controller (Devastator II, Hot Rod SE, SlikStik, X-Arcade) and View Arcade Controllers Layout: such controllers are set up as a keyboard; Keyboard + Mouse is the only choice.

Consoles and computers run by emulators other than MAME, and the other arcade
emulators (Demul, Supermodel, Model 2, ZiNc, Daphne, DICE), are out of scope.
(Console and computer machines in MAME are supported; see above.) Their windows are converted in
`forms/` in case they are wanted later.

### Porting the next window

1. Its `.ui` is already in `forms/`. Preview it with
   `build/formview forms/FormX.ui out.png`.
2. Add it to the `emuloader` target, then call `setupUi()` and `vcl::apply()`.
3. Port the Pascal event handlers (their names are in the `vclOnClick` and
   related properties). Hook up menu items by name with `Menus::on()`.

## Languages

Every text can be translated with a plain UTF-8 file named by language code,
`lang/<code>.ini` (`fr.ini`, `de.ini`, `pt_BR.ini`; "English text=translation"
per line, one section per window, named in `src/app/LanguageSections.inc`: a window's
code (`eld::FavoritesManagerDialog`) and form (`FormFavoritesManager`) share `[Favorites Manager]`;
the program's names still work as sections). `src/app/Language.cpp` loads it as a
`QTranslator`, so it covers the converted forms (uic), `tr()` in the code and
the menus (`[Menus]`). The code also loads Qt's `translations/qtbase_<code>.qm`, where Qt has
the language; the buttons and the color and font windows are in `[Standard Buttons and Windows]`;
`Locale=` and `Name=` in the file are optional. A clean install asks for the
language, with the system language preselected; Preferences > General changes
it. A setting by shown or English name (`Français`, `French`) still finds the
file and is rewritten as the code. `lang` holds 40 complete translations, and the setup
program (`tools/installer-lang.nsh`) speaks the same languages. A file in a right-to-left language
(by its code, or `[Language] Direction=RTL`; `Direction=LTR` turns it off) shows the program mirrored.

The program's texts are in US English. `lang/en_GB.ini` (English (UK)) gives
every text with a word spelt differently in British spelling; it's generated by
`tools/make_british.py` (run it after `make_language_template.py`). A clean
install picks it only on an en_GB system; other English systems keep US English.

* `tools/make_language_template.py` writes `lang/English.ini` (the template)
  from `lupdate` and `forms/FormMain.menus.json`; with a file argument it adds
  new texts to an existing translation.
* New code: wrap user-visible strings in `tr()` (or
  `QCoreApplication::translate` / `QT_TRANSLATE_NOOP` outside a QObject), never
  ini keys, file names or MAME option values.
* Texts with a count: `trp("%1 games", "%1 game", n).arg(n)` (`src/core/Plurals.h`)
  instead of `n == 1 ? tr("1 game") : tr("%1 games")`. The language file gives
  the forms its language needs, separated by `|` (`%1 игра|%1 игры|%1 игр` in
  Russian), in the order of `pluralHint`; English picks the second text for 1.
  `make_language_template.py` reads `trp` as `tr` with a count (lupdate's
  `-tr-function-alias tr+=trp`) and marks those lines "Counted".
* Long translations: `vcl::relayout` widens AutoSize labels, check boxes and
  radio buttons into free space (never over a neighbor), and
  `vcl::elideLongTexts` cuts what still doesn't fit with "…", the full text in
  the tooltip. `EmuLoader-ReLoaded --langcheck <file> [--grab <folder>]`
  (`src/app/LangCheck.cpp`) lists texts that don't fit and can save a picture of each
  window. It checks the main window's designed texts (the ones its code doesn't
  size: tool bar captions, the search label and the status bar size themselves),
  the picture selectors and MAME Settings as it's laid out; the windows in
  layouts and the Settings tabs make room for their texts.
* The main window docks with Qt layouts: `vcl::useQtDocking(window)` gives each
  container a layout that docks and anchors its controls as the original's
  Align and Anchors did. In a right-to-left window the controls are mirrored;
  code that places a control uses `vcl::put(w, rect)` and reads its place back
  with `vcl::logical(w)`, both as designed (left to right). `EL_RTL=1` in the
  picture-taking copy shows the program right to left;
  `tools/compare-layout-shots.py` compares two sets of layout pictures. What the
  program draws itself (the games list's title rows, the icon views, the splash
  screen, the picture panels) lays its parts out from the left and mirrors them
  with `QStyle::visualRect`; text is given its side outright with `startAlign()`
  (`src/ui/Bidi.h`), as a painter follows the program's direction, not its
  widget's.
* Rows that wrap: `src/ui/FlowLayout.h` puts widgets on one line when there's
  room and on more when there isn't (Night Mode's profile row, the Tool Bar
  presets), so a longer language doesn't make a Settings tab scroll sideways.
* Flexible layouts from the original windows: `vcl::autoLayout(container)`
  (`src/ui/VclRuntime.cpp`) cuts a converted form's controls into rows and
  columns along the gaps of the design (columns first for panels side by side,
  rows first for controls), keeping the design's gaps, indents and sizes as
  minimums. In English the window looks as designed; a longer text or a larger
  font makes the window grow instead of cutting the text. Controls that overlap
  keep their design places; right-anchored ones stay at the right edge. MAME
  Settings uses it for all its pages (`MameSettingsDialog::setupPages`), and
  `--langcheck` measures that window converted. Drop-down lists open as wide as
  their longest entry in every window.
* Fonts for other scripts: `src/ui/ScriptFonts.cpp` gives every installed font
  the system's font for each script as a substitute (`QFont::insertSubstitutions`,
  the language's script first) when the language is installed. A language's
  `[Language] Font=` replaces the usual interface fonts (forms and the
  application font), and `FontSize=+N` is added where fonts are shown
  (`ScriptFonts::shown`, `shownPixels`), never to a font that's saved.
* Tool bar captions: the original draws them into the pictures, in English.
  `src/app/ToolBarIcons.cpp` cuts that strip off, takes the best frame of each
  icon for the display scaling, and gives the caption as text (`[ToolBar]` in
  the language file), which `ElButton::setCaption` draws under the picture.
* `tools/dfm2ui.py` marks the `vcl*` properties and the MAME settings combo
  values `notr`, so they can't be translated by accident.

## Updating for new MAME versions

* A new option that the dialog already has a control for: add a line to
  `src/forms/MameOptionMap.inc`, e.g.
  `{ {"newoption"}, "bool", "SomeCheckBox", "", false },`.
* A new option without a control: add the control to the `.ui` (Qt Designer
  can edit converted forms), then add the line.
* Options the dialog doesn't know are never removed from `mame.ini`, and
  options missing from the user's `mame.ini` are never added (an older MAME
  would reject them).

## License

EmuLoader ReLoaded keeps the original EmuLoader's terms: free of charge and open source, it may be copied,
shared and changed, but not sold or used for commercial purposes; changed versions keep the credits and these
terms, say they're changed and share their source. See [LICENSE](LICENSE). There is no warranty.

What the program saves, and what it asks GitHub, is in [PRIVACY.md](PRIVACY.md).

It uses, under their own licenses: Qt 6 (LGPL v3; its parts by others are in
`third_party/qt`), the compiler's libraries on Windows (`third_party/llvm-mingw`), miniz (`third_party/miniz`, MIT), the LZMA SDK's 7z decoder
by Igor Pavlov (`third_party/lzma`, public domain), the Press Start 2P font (SIL
Open Font License), and, for the built-in video player, libmpv and FFmpeg (an LGPL build: see `third_party/mpv`).

## Tools

| Tool | Purpose |
|---|---|
| `tools/dfm2ui.py` | `.dfm` → `.ui` + menus JSON (`python3 tools/dfm2ui.py source/*.dfm -o forms`) |
| `tools/extract_mame_options.py` | regenerates `MameOptionMap.inc` from `uMAMESettings.pas` and lists what needs hand porting |
| `tools/formview.cpp` | renders a converted form to PNG |
| `tools/settingsview.cpp` | opens the Emulator Settings window on a data folder, for testing |
| `tools/make_language_template.py` | writes `lang/English.ini`; with a file argument, adds new texts to a translation |
| `tools/make_british.py` | writes `lang/en_GB.ini` (English (UK)) from `lang/English.ini` |
| `tools/guide_translate.py` | checks a translation of the guide (`lang/guide/<code>.txt`) and puts its page together as the program does |
| `tools/mingw-toolchain.cmake` | the CMake toolchain file for the Windows cross-build |
| `tools/build-libmpv-linux.sh` | builds the LGPL `libmpv.so.2` for the AppImage, from the same sources (without Direct3D's) |
| `tools/make-appimage.sh` | makes the AppImage from the program folder (`make appimage` runs it) |
| `tools/qt-notices.py` | makes `third_party/qt/Notices-*.txt`, the notices of the software that is part of Qt, from Qt's source: again when the version of Qt changes |
| `tools/build-libmpv-lgpl.sh` | builds the LGPL `mpv-2.dll` the Windows version ships, from the sources listed in `third_party/mpv/README.md` |
| `tools/crash-lookup.sh` | turns a `crash.log` into source file names and line numbers (`tools/crash-lookup.sh crash.log [program folder]`) |
| `tools/build-rev.cmake` | runs at every build: writes the build identifier (the git commit, `-modified` with changes not committed, `dev` without git) to `generated/BuildRev.h` and the version resource, only when it changes; `-DEL_BUILD_ID=...` sets it instead |
| `tools/package-windows.sh` | cross-builds the Windows version and makes `dist/EmuLoader-ReLoaded-1.4.1-windows.zip`, and, when NSIS's `makensis` is there, the setup program `dist/EmuLoader-ReLoaded-1.4.1-setup.exe` from `tools/installer.nsi` |

A community continuation of EmuLoader, originally created by Ciro Alfredo Consentino (1974–2021). Ported from his Emuloader v8.9.4.
