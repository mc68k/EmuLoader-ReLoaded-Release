EmuLoader ReLoaded
------------------

A frontend for MAME and HBMAME: it lists your games with their pictures, videos and documents,
helps you find them, and starts them.

It is a community continuation of Emu Loader, originally created by Ciro Alfredo Consentino
(1974-2021), rewritten in C++ and Qt from his version 8.9.4.

  User guide          press F1 in EmuLoader
  Getting started     Help > View Quick Setup Guide
  Questions           Help > View F.A.Q.
  Downloads           https://github.com/mc68k/EmuLoader-ReLoaded-Release/releases
  Report a problem    https://github.com/mc68k/EmuLoader-ReLoaded-Release/issues


WHAT YOU NEED
-------------

  - Windows 10 or 11, 64-bit.
  - MAME or HBMAME for Windows, and your own ROMs. Neither comes with EmuLoader.


WHAT IT DOES
------------

  - Lists arcade games, and MAME's consoles, computers and software lists if you turn them on.
  - Finds games as you type, by title, year, manufacturer, category and more, with filters on the
    tool bar for the games you have, clones, driver status, favorites and many others.
  - Shows snapshots, titles, flyers, marquees, cabinets, artwork and other pictures, one at a time or
    several together, from folders, .zip or .7z files.
  - Plays video previews by itself, with no other player to install.
  - Shows history, mameinfo and other game documents, and opens game manuals (PDF).
  - Checks your ROMs and CHDs with MAME and says what's missing.
  - Changes MAME's settings, for all games or for one, a driver or a kind of game.
  - Keeps favorites lists and play statistics.
  - Has a night mode, and comes in 41 languages besides US English.

EmuLoader keeps its settings in plain files, never in the Windows registry.


WHERE THINGS ARE
----------------

In your EmuLoader folder:

  EmuLoaderRL         your settings, games lists, favorites and play history. Copy this folder to
                      back them up.
  arcade\filters      catver.ini and the other files behind the filters
  lang                the program's texts in each language; the guide's are in lang\guide
  docs                this file, the F.A.Q. and the setup guide
  docs\history        the original Emu Loader's change logs
  licenses            EmuLoader's license, and those of the software it includes
  previous-version    after an update, the version it replaced


KEYS
----

  Enter               Play the selected game
  Esc                 Clear the search (in the search box)
  F1                  The guide
  F3                  Game documents on or off
  F6                  Pictures on or off
  F9, Ctrl+F9         Next, previous picture category
  F11, F12            Previous, next picture
  Shift+V             Play the game's video
  Ctrl+F3             Favorites list on or off
  Ctrl+Shift+F        Find a Setting


LICENSE
-------

EmuLoader ReLoaded is free of charge and open source, on the terms Ciro released Emu Loader on: it may
be copied, shared and changed, but not sold or used for commercial purposes. The full terms are in
licenses\EmuLoader-ReLoaded-License.txt. You use it at your own risk.

MAME is a registered trademark of Gregory Ember.


THANKS
------

To Ciro Alfredo Consentino, who made Emu Loader.

To the MAME team, and to the people whose work goes with it: AntoPISA (progetto-SNAPS), MAMu_ (the
game icons, and many of Emu Loader's own), M.A.S.H. (mameinfo.dat), Alexis Bousiges (history.xml) and
Nomax (nplayers.ini).

And to those Ciro thanked: Mugnier Aymeric (MAMu_), Ra Chen, AzzaAzza69, Marshall Brooks (TigerHeli),
Marco De Mori, Karasu, Roland Testa (TriggerFin), Humbert Stephane (StephH), L. D. Orchard (Eldio),
Fuzz Norelid, Gh0st, Stig Remnes, Dave Swanwick, cutebutwrong, hap, AntoPISA, and everyone who
reported a bug.

-- Master Control: "End of line." (quote from "TRON") --
