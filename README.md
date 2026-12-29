# EmuLoader ReLoaded

*A community continuation of EmuLoader, originally created by Ciro Alfredo Consentino (1974–2021). Ported from his Emuloader v8.9.4.*

EmuLoader ReLoaded is a frontend for MAME and HBMAME: a games list with filters, pictures, videos and game
documents, from which you start your games. It looks and works like the original EmuLoader, and it can use an
existing EmuLoader folder as it is, with your games list, favorites, play history and settings.

It is written in C++ and Qt 6. It covers the MAME family only; the other emulators the original supports
(Demul, Supermodel, Model 2, ZiNc, Daphne and DICE) are left out.

> Make a backup copy of your EmuLoader folder before you try it.

## Download

Download one of these from the
[Releases page](https://github.com/mc68k/EmuLoader-ReLoaded-Release/releases/latest):

- **Windows**: `EmuLoader-ReLoaded-<version>-setup.exe`, a setup program that installs it for you, or
  `EmuLoader-ReLoaded-<version>-windows.zip`, the same program in a zip file to unzip yourself.
- **Linux**: `EmuLoader-ReLoaded-x86_64.AppImage`, the whole program in one file.

**You need:**

- Windows 10 or Windows 11, 64-bit; or 64-bit Linux, Ubuntu 24.04 or a system as new as that or newer
  (tested on Ubuntu 24.04, Ubuntu 26.04 and Fedora 45 with KDE)
- MAME or HBMAME (any build, including custom ones such as `mamearcade.exe`)

## Installing

### With the setup program

1. Start `EmuLoader-ReLoaded-<version>-setup.exe`.
2. It looks for MAME on your drives. Check the MAME program it found, or click **Browse...** to choose it.
   EmuLoader ReLoaded is set up to use it.
3. It suggests a folder beside MAME's, for example `D:\EmuLoader-ReLoaded` when MAME is in `D:\MAME`. You can
   choose another one, such as your EmuLoader folder, but not MAME's own folder or one inside it.
4. Choose whether you want a desktop shortcut, then click **Install**. A Start menu shortcut is always added.

The setup doesn't need administrator rights. To remove the program later, use **Settings > Apps > Installed apps**
(or **Apps & features**) in Windows. It asks whether to delete your settings, games lists, favorites and play
history too, and keeps them unless you tick the box.

The setup's last page can start EmuLoader ReLoaded. Installed in your EmuLoader folder, it takes your settings from the
original, as described below. Anywhere else, it first asks whether you have EmuLoader, or an earlier copy of
EmuLoader ReLoaded, in a different folder: select that folder to bring your settings, favorites and play history
over, or click **Skip**. Then click **Create the Games List** (if you left the MAME box empty, follow
**Starting fresh** below from step 3 instead).

### Using your existing EmuLoader folder

1. Make a backup copy of your EmuLoader folder.
2. Unzip the download, then copy the contents of its `EmuLoader-ReLoaded` folder into your EmuLoader folder.
   Nothing of the original is overwritten: the new program is `EmuLoader-ReLoaded.exe`, next to `EmuLoader.exe`.
3. Start `EmuLoader-ReLoaded.exe`.

The first time it starts, it copies your settings, favorites, play history, custom parameters, and picture and
video settings from the original, then makes the games list again from MAME, so that it matches your MAME
version. It keeps its own files in the `EmuLoaderRL` folder and never changes the original's: you can go on
using `EmuLoader.exe` as before.

### Starting fresh

1. Unzip the download anywhere you can write to (not under `Program Files`).
2. Start `EmuLoader-ReLoaded.exe`.
3. When it says that no emulator is set up yet, click **Set Up MAME...**, choose your `mame.exe`, then click **OK**.
4. Click **Create the Games List**. EmuLoader ReLoaded asks MAME for its list of machines and looks for your ROMs, which
   takes a minute or two.

### On Linux

1. Put `EmuLoader-ReLoaded-x86_64.AppImage` in a folder where it can stay, for example `Applications` in your home
   folder. Right-click it, open its properties and allow it to run as a program. Then double-click it.
2. At the first start it asks whether to add itself to the applications menu: click **OK**. **Help > Show in the
   Applications Menu** adds it or takes it out later.
3. Set up MAME as in **Starting fresh**, from step 3. MAME is `/usr/games/mame` on Ubuntu and `/usr/bin/mame` on Fedora
   (`sudo dnf install mame`). On Fedora, put your ROMs in `.local/share/mame/roms` in your home folder.

Nothing else has to be installed. Your settings, games lists and favorites are in
`.local/share/EmuLoader-ReLoaded` in your home folder, a hidden folder (**Ctrl+H** shows it in the file manager).

On a Mac, EmuLoader ReLoaded can be built from the source: see
[`BUILDING.md`](https://github.com/mc68k/EmuLoader-ReLoaded-Release/blob/main/BUILDING.md).
This hasn't been tried on a Mac yet.

### Windows warns about the program

The program and the setup aren't signed, so Windows SmartScreen may warn about them the first time. Click **More info**, then
**Run anyway**.

## Updating

If you say yes at the first start, EmuLoader ReLoaded checks once a week whether a new version has been released, and **Help > Check for Updates** checks
at any time. It only asks GitHub for the latest version number. When there's a newer version, the Update Available
window shows what's new and offers two ways to get it:

- **Install Update**: EmuLoader ReLoaded downloads the new version, checks it, replaces its own files and restarts. Your
  settings, games lists and favorites stay as they are, and the version it replaced is kept in the
  `previous-version` folder.
- **Download It Myself** opens the release's page. Close EmuLoader ReLoaded, then unzip the new version over the old one.
  Your settings stay in the `EmuLoaderRL` folder.

On Linux, Install Update replaces the AppImage file itself; the version it replaced goes to `previous-version` in the
folder with your settings.

The weekly check can be turned on or off in **Settings > General**.

## What's new in 1.4.1

Pictures in the right shape, your own categories, and a question before the weekly update check.

- **Correct Picture Proportions**: snapshots and other screen pictures are shown in the shape of the game's own monitor,
  4:3, or 3:4 for an upright one. MAME saves their pixels as they are, so many games looked squashed. It's on at first
  (**Settings > Pictures**); right-click a picture > **This Game's Proportions** to choose 4:3, 16:9 or As Stored for
  one game. The picture files aren't changed.
- **Set Category**: right-click a game to correct its category or the version it was added in, or to mark it as mature.
  Your changes are kept apart from `catver.ini`, so they stay when you get a new one.
- **Category Manager** (**Menu Options > Games List**) lists all your changes, imports categories from another file,
  exports yours, and cleans up the ones a new `catver.ini` has caught up with.
- **Clones without a category** use their parent's, and **Miscellaneous Filters** can show only the games with no category.
- **Find a Setting** in Settings finds the Miscellaneous Filters too.
- **The weekly update check** is now your choice: EmuLoader ReLoaded asks at the first start, and doesn't check until you
  say yes. **Help > Check for Updates** works as before.
- **On Linux**, the Recycle Bin is called the Trash, and messages no longer speak of Windows or `mame.exe`.
- **A privacy policy**, `Privacy-Policy.md`, is in the `licenses` folder, along with the notices of all the software
  EmuLoader ReLoaded is built with.

## What's new in 1.4.0

A new splash screen, fewer files on Windows, and a check for language files.

- **A new splash screen**: a neon sign that lights up piece by piece, with a tribute to Ciro, who created EmuLoader. It
  lights up at the first start of each day. The original's pictures are still there (**Menu Options > Customize Splash
  Screen**).
- **Fewer files on Windows**: Qt and the other libraries are now inside `EmuLoader-ReLoaded.exe`. Only the video
  player, `mpv-2.dll`, is still beside it. The first time this version starts after an update, it moves the old DLLs
  to the `previous-version` folder.
- **Help > Check a Language File**: for translators, it lists the translated texts that are too long for their places,
  and can save a picture of each window. It replaces `langcheck.exe`.
- **Linux**: the guide now says where Fedora's MAME is and where to put your ROMs there.

## What's new in 1.3.3

EmuLoader ReLoaded for Linux, a smoother Night Mode, and fixes. (There was no 1.3.2.)

- **Linux**: EmuLoader ReLoaded now comes as an AppImage too, one file that runs on Ubuntu 24.04 and newer, and on
  Fedora 45, without installing anything but MAME. It can add itself to the applications menu, plays the video previews in its own
  window, finds the settings of Ubuntu's and Fedora's MAME, and Install Update works there too.
- **Night Mode** fades to its colors and back. The whole tool bar is dark, and so are the buttons around the search
  box. Game titles whose font was saved in black are shown in the night colors, so they can be read.
- **Videos**: in a panel set to Video, a click (or Shift+V) pauses the video on its picture, and another plays on. At
  its end the panel shows the first frame again instead of going black. **Shift+V** works in the main window, as the
  guide says; it did nothing before.
- **No Video** shows its whole picture, not cut off at the bottom.
- **The Have/Missing and Parents/Clones buttons** have their menu's mark on the filter in use when the program starts.
  It was always on the first one, whatever the list showed.
- **The selected game stays selected** when Night Mode is turned on or off, the game fonts change, or the ROM folders
  are checked again.
- **Software list games** load in a fraction of a second. They could take half a minute, with the window frozen.
- **The full name**, EmuLoader ReLoaded, is in all of its messages and in the guide, in every language. EmuLoader
  alone now always means the original.

## What's new in 1.3.1

40 languages, 37 of them new, now for the guide too, and fixes; nothing else works differently unless one of these happened to you.

- **37 new languages**: EmuLoader ReLoaded and its setup program now also come in Albanian, Armenian, Basque,
  Belarusian, Bulgarian, Catalan, Chinese (simplified and traditional), Croatian, Czech, Danish, Dutch,
  Estonian, Finnish, Galician, Georgian, German, Greek, Icelandic, Italian, Korean, Latvian, Lithuanian,
  Macedonian, Norwegian, Polish, Portuguese, Portuguese (Brazil), Romanian, Russian, Serbian, Slovak,
  Slovenian, Spanish, Swedish, Turkish and Ukrainian. Choose yours in Settings > General > Language. They are
  new, so corrections from people who speak them are welcome on the Issues page.
- **The guide in the same 40 languages** (the 37 new ones, French, Hungarian and Japanese), with pictures in
  each. F1 opens it in EmuLoader ReLoaded's language; to choose another, right-click the Guide button > Guide Language.
  Its text is in plain files anyone can correct (`lang\guide\de.txt` for German): save the file, open the
  guide again and it shows the change.
- **Help > Visit Homepage** has progetto-SNAPS's pages for artwork, audio samples, catver.ini and pictures, and no
  longer lists sites that are gone or emulators EmuLoader ReLoaded doesn't run. The Readme, F.A.Q. and Quick Setup Guide are written anew.
- **The docs folder** no longer has the original's documents about things EmuLoader ReLoaded doesn't do; its change
  logs are kept in `docs\history`. The first time the new version starts, it moves the old ones to the
  `previous-version` folder. It leaves any you changed, and the `docs` folder of an original EmuLoader.
- **The update window** shows what's new in larger text and a larger window, in your language when it has been
  translated, and the download's progress window stays in the middle, the same size, while it works (all from the
  next update on).
- **Images Manager > Move Selected Files To Folder** no longer deletes pictures moved to the folder they are
  already in (it says they are already there), and asks before replacing files of the same name, which then go
  to the Recycle Bin.
- **Copy / Move Selected Games Files** with Overwrite Files can no longer delete the file it is copying when
  the destination is the folder it is in, written another way (other capitals, a mapped drive). A file being
  replaced is kept until the new one is complete.
- **Settings and favorites** are not written over when their file couldn't be read at that moment (another
  program had it open). If it is EmuLoader ReLoaded's own settings file, it says so and closes; start it again.
- **Rename Image** and the Images Manager's rename leave out characters that can't be in a file name, so a typed
  name can't move the picture to another folder. A rename that fails leaves the file under its own name.
- **Accents** stay whole in the play history (titles on lines the original EmuLoader wrote) and in the Images
  Manager's list of excluded icons.
- **Old history and info files** that aren't in UTF-8 show their curly quotes, dashes and "..." (they were blank).
- **MAME's messages** (a game that didn't start, the ROM audit) show accented folder names correctly.
- **A damaged play history file** with a count at its highest value no longer turns it negative.

## What's new in 1.3.0

- **A fresh look for the tool bar**: each picture sits in the same rounded frame, the buttons are closer
  together and two-line captions have room. **Menu Options > Framed Tool Bar Icons** turns it off, to see the
  pictures as the original shows them. The search bar's buttons are framed to match and line up with the box.
- **The picture tool bar**: three groups, each with its arrows around what it steps through: the picture
  (Image 1 / 3, counting the game's pictures in the category), the category and the layout, with short names
  and lists that open from them. When the panel is narrow, groups move into a >> menu.
- **Easier to read**: the status bar shows the number of games, then the selected game's title and MAME
  name; the search label is no longer small and red; preliminary games are a darker gray; in night mode the
  selected game stands out and the background logo is fainter.
- **The games list menu** is shorter and grouped, with the deleting choices last.
- **Icon views** fill the window's width, and a title never wraps to a cut-off third line. Manufacturer starts
  wider on a new install.
- **The splash screen** keeps its effect moving while the game documents load, and Windows no longer marks
  EmuLoader ReLoaded as not responding during a slow start.
- **Fixed**: a hand-edited filter value out of range could crash EmuLoader ReLoaded at every start; a problem while
  loading the games list in the background ended the program instead of being reported.

## What's new in 1.2.1

- **Customize Game Fonts**: each kind of set (parent, clone, preliminary, missing ROMs) shows its color beside
  its font, with a button to change it (or double-click it). **Settings > Preferences** has a Games List Text
  group that opens it, and Find a Setting finds it by "color".
- **Any character in a folder's name**: a ROM, picture or other folder named in Japanese, Hungarian or any
  other language is saved as it is, in EmuLoader ReLoaded's settings and in MAME's (`mame.ini`, `ui.ini`, `plugin.ini`,
  a game's own settings), and MAME reads it correctly. Settings that don't need it are saved as before.
- **Favorites** from the original EmuLoader keep their accented profile titles.
- **Large files in archives**: Convert 7z to Zip, Unzip Images, Zip Images and renaming in a zip handle a file
  of any size (a CHD put in a 7z, say), without holding it in memory.
- **A picture too large to show** (over 512 MB) says so, with its size, instead of slowing EmuLoader ReLoaded down; a
  very large picture that can't be resampled is shown with plain scaling instead.
- **Install Update** only follows secure (https) addresses from GitHub.
- **Fixed**: a line break pasted into a setting could add lines to its settings file; the crash log could stop
  short after a crash that damaged the program's stack.

## What's new in 1.2.0

- **A setup program**, for those who'd rather not unzip: it finds MAME, suggests a folder beside it, sets
  EmuLoader ReLoaded up with that MAME, adds the shortcuts and an entry in Windows' installed apps, and asks before
  deleting your settings when you uninstall. It speaks English, French, Hungarian or Japanese, as Windows does.
- **Translations**: French is complete, and Hungarian and Japanese are new. Corrections from people who speak
  them are welcome on the Issues page.
- **Right-to-left languages** (Arabic, Hebrew, Persian ...): the windows are shown mirrored, reading from the
  right, while names and other text left in English keep their own order. That includes the Grouped view's title
  rows, the icon views, the splash screen's status texts and the picture panels.
- **Longer translations fit the main window too**: its tool bar captions, search label and status bar size
  themselves to their texts, and the Settings window's Tool Bar and Night Mode tabs fit a narrower window.
- **Waiting for MAME no longer freezes the windows**: Game Details, Custom Parameters and Emulators Setup show a
  small window, with Cancel, while MAME answers.
- **Closing EmuLoader ReLoaded while a game runs** no longer ends the game (MAME would lose its NVRAM, high scores and
  settings): the window goes, and the program closes once the game ends, its play counted.
- **Play history**: if it can't be saved, EmuLoader ReLoaded says so after the game instead of losing the play without a
  word, and it never writes over a play history file it couldn't read.
- **Install Update** asks first when GitHub gives no checksum to check the download against, and restarts the
  new version even when the running copy has been renamed.
- **Old zip files**: accented file names in zips made by older programs (PKZIP, early WinZip, Windows' zip
  folders before Windows 11) are read correctly.
- **Faster sorting** of a large games list by any column, and sorting keeps the selected game in view.
- **Fixed**: a game's own MAME settings (Custom Settings) could be lost if saving them failed; a rare freeze when
  the diagnostic log was on; Custom Parameters lowercasing what you typed in the machine slots box; after a game
  started with a double-click, the mouse selecting every game it passed over; a button dragged in Customize Tool
  Bar landing one place off in a right-to-left language; "1 Bytes" and other counted texts.

## What's new in 1.1.1

- **Install Update**: from this version on, when a new version is out, EmuLoader ReLoaded shows what's new and can
  download and install it itself, then restart. Your settings stay as they are, and the version it replaced is
  kept in the `previous-version` folder. **Download It Myself** opens the release's page, as before.
- **The user guide has pictures**: the main windows and settings pages, with numbered keys for the main
  window, Game Details and Custom Parameters.

## What's new in 1.1.0

- **A new About window** (**Help > About**): your setup (EmuLoader ReLoaded, Windows, Qt and MAME versions) with
  **Copy Version Info** to paste into a problem report, links to this page, the Issues page, the user guide and
  Check for Updates, and the data and settings folders.
- **Night mode**: right-click a color in Customize Night Mode Colors to copy it, or paste it onto another.
- **The tool bar's Parameters button** opens the selected game's custom parameters.
- **Games List Appearance** (Menu Options > Games List) opens Settings at Colors.
- **Removed**: what was left of the original's other emulators for consoles and computers (they run through
  MAME's software lists), with the tool bar's Load Game Using Metadata File (.cue) and Select Default Emulators
  buttons, and Browse Games With's arcade controller modes (set such a controller up as a keyboard). Nothing is
  grayed out as "not ported yet" anymore.

## What's new compared with the original

- **One Settings window**, with a tab for each subject and a search box: type part of a setting's name to find it.
- **Pictures and icons in `.7z` archives** as well as `.zip` files, read in the background so the games list
  never waits for them.
- **Its own video player** for video previews, with sound.
- **Startup effects** for the splash screen, from a vector grid to an arcade high-score table.
- **MAME's software lists** and **multi-slot machines**, such as the Neo-Geo's cartridges.
- **Scan Games** in one window, with MAME's own full check of every ROM and CHD.
- **When a game doesn't start**, a window explains why, with MAME's own message.
- **Translations**: every text can be translated with a language file. English (US), English (UK) and 40 other
  languages are included.
- **A diagnostic log** to help track down problems.

The user guide, `EmuLoader-ReLoaded-Guide.html` (**Help > EmuLoader ReLoaded User Guide**, or **F1**), describes
every feature and lists every difference from the original.

## Problems and questions

Report problems and ask questions on the
[Issues page](https://github.com/mc68k/EmuLoader-ReLoaded-Release/issues). To help track a problem down:

- **The user guide** has a troubleshooting section.
- **Help > About > Copy Version Info** copies your EmuLoader ReLoaded, Windows and MAME versions: paste them into
  your report.
- **Settings > General > Enable Diagnostic Log** records what EmuLoader ReLoaded does in
  `EmuLoaderRL\diagnostic.log`. Include it when you report a problem.
- **If EmuLoader ReLoaded closes unexpectedly**, it writes what happened to `EmuLoaderRL\crash.log`. Include that too.

## Going back to the original

Start `EmuLoader.exe`: its files are as it left them. Changes made in one program don't show in the other.

## Source code

The source code of every version is on GitHub, at https://github.com/mc68k/EmuLoader-ReLoaded-Release, next
to its download: each release is tagged with its version (v1.0.0, ...). [`BUILDING.md`](https://github.com/mc68k/EmuLoader-ReLoaded-Release/blob/main/BUILDING.md)
there explains how to build it.

## Privacy

EmuLoader ReLoaded doesn't collect any information about you. It connects to the internet only to ask GitHub
for updates, and it asks you first whether it may do that once a week. See the
[Privacy Policy](https://github.com/mc68k/EmuLoader-ReLoaded-Release/blob/main/PRIVACY.md), which is also in the
download, in the `licenses` folder.

## License and credits

EmuLoader ReLoaded keeps the terms Ciro released EmuLoader on: it's free of charge and open source, and it can be
copied and shared freely, but it can't be sold or used for commercial purposes. You may change it and share your
changed version, as long as it keeps the credits and these terms, says it's changed, and shares its source code.
The full terms are in `licenses\EmuLoader-ReLoaded-License.txt` in the download. The `licenses` folder also has
the licenses of the parts below.

- **EmuLoader** by Ciro Alfredo Consentino (1974–2021), whose program and files this version continues.
- **Qt** by The Qt Company and contributors, used under the GNU Lesser General Public License, version 3. Qt has
  smaller parts by other authors, each under its own license (`Qt-parts.txt`).
- **LLVM** and **MinGW-w64** (the Windows compiler's own libraries, in the program), under permissive licenses
  (`Compiler-libraries.md`).
- **LZMA SDK** (the `.7z` reader) by Igor Pavlov, in the public domain.
- **miniz** (the `.zip` reader and writer) by Rich Geldreich and contributors, under the MIT License.
- **mpv** and **FFmpeg** (the video player, `mpv-2.dll`), under the GNU Lesser General Public License, with
  libass, FreeType, FriBidi, HarfBuzz, zlib, shaderc and SPIRV-Cross, each under its own license.
- **Press Start 2P** (the splash screen's arcade lettering) by CodeMan38, under the SIL Open Font License 1.1.

MAME is a registered trademark of Gregory Ember. EmuLoader ReLoaded isn't affiliated with the MAME team.
