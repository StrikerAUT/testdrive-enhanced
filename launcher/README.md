# Test Drive Enhanced (the launcher)

`Test Drive Enhanced.exe` starts `testdrive-enhanced` with the options chosen in its window. It is built with
[wxWidgets](https://www.wxwidgets.org/) 3.2 from the platform's own controls; the window, menus and pages follow
the Test Drive III Enhanced launcher.

## The window

The window shows only the game files:

* **Game files**
  * **TD1 PC files:** the folder with the DOS game's files (default `Game` beside the launcher). Always needed.
  * **TD1 Amiga ADF disk** (only when **Game settings > Version** is Amiga, or PC with the Amiga vehicles): the `.adf`, a
    folder holding it, or a folder with the disk's files (default `Game Amiga`).
  * **TD2 PC files:** the folder with the files of Test Drive II for the PC, for its courses: their roads are in them
    (`--td2-dir`, default `Game TD2`).
  * **TD2 Amiga ADF disks:** the folder with the disk images of Test Drive II for the Amiga, for the scenery of its courses
    (`--td2-disks`, default `Game TD2 ADF`): The Duel, California Challenge and European Challenge, as `.adf`, not zipped.
  * **TD2 Amiga WHDLoad folder (optional):** the unpacked WHDLoad version, or a folder with its files (`--td2-whdload`,
    default `Amiga` in `Game TD2`). It has all that the disks have and the scenery of North Germany, which is on none of them.
  * **Crash sound (optional):** a `.wav` or `.mp3` of your own for the crash (`--crash-sound`). Empty: the original of the Amiga
    version on the courses of Test Drive II, the game's own on the mountain road.
  * **Program:** `testdrive-enhanced.exe` (default: beside the launcher).
  * The lines below say what was found or what is missing, and which courses of Test Drive II there are. **Play** stays greyed out until the files are there.
* **Play** starts the game; the launcher stays open.

The main page and the settings pages are the same width (520 DIP, as in the other game launchers); only Key
bindings, with its two columns, is wider (780 DIP). The window's height follows the page.

## Menus

* **File:** **Preferences** (**Always on top** keeps the launcher above other windows) and **Exit**.
* **Game settings:** each item is a page shown in the window in place of the main one, with **Apply** (keeps the
  changes, saves them and goes back) and **Cancel** (or Esc: goes back without changing anything). The items are
  greyed out while a page is open.
  * **Version:** **PC** (the DOS game, enhanced) or **Amiga** (the DOS game with the Amiga features mixed in). The
    main page then shows or hides the row of the Amiga disk.
  * **Options:** **Original keyboard handling** (`--bios-keys`) and **Police siren** (on by default; off:
    `--no-siren`), **Opel GT: four-cylinder engine sound** (on by default; off: `--no-gt-sound`), and under **High scores** a **Reset** button for each course (`--reset-scores=mountain`, `master`,
    `california`, `europe`, `germany`) and one for all (`--reset-scores`). They put the tables of the version chosen
    back as they were before the first game.
  * **Graphics:**
    * **Window:** **Window size** (`--scale`) and **Start in full screen** (`--fullscreen`; Alt+Enter switches).
    * **Picture:** **Resolution** (`--res-scale`, 320 x 200 to 2560 x 1600, default 1280 x 800), **Sprite detail**
      (`--sprite-detail`: maximum or by distance) and **Frame rate** (`--frame-rate`, default 60, 0 = as fast as
      possible).
    * **PC version** (greyed out unless the version is PC): **Mix Amiga vehicles into the traffic**
      (`--amiga vehicles`, off by default; needs the Amiga disk).
    * **Amiga version** (greyed out unless the version is Amiga): the Amiga features that only change the
      picture, **Amiga dashboards**, **projection**, **sky**, **cliffs** and **vehicles** (`--amiga`).
    * **Default** puts everything on the page back.
  * **Amiga features** (`--amiga`; greyed out unless the version is Amiga): **All Amiga features** checks or
    clears all of them (it shows a mixed state when only some are checked), and any mix can be played: **Amiga
    intro**, **menu**, **music**, **engine sound**, **traffic speed**, **cops**, **wide roads** and **road signs** (the picture
    ones are under Graphics). Point at one for what it does.
  * **Key bindings:** the driving and game keys, in two groups. Click a key and press the new one ("Press new
    key"; Shift, Ctrl or Alt can be held with it, Esc cancels, **No key** leaves the action without one). Keys are
    the keyboard's places, whatever its layout. A key already used by another action can be moved, leaving that
    one without a key. **Default** puts every key back. The game gets the changed keys with `--keys` and applies
    them while driving; the menus and the name entry keep the game's own keys. The keypad, Home / PgUp / End /
    PgDn, Esc, Enter and Alt+Enter keep their jobs.
* **About:** version, author and links.

Everything is remembered in `%APPDATA%\Test Drive Enhanced\settings.ini` (`~/.config/test-drive-enhanced` on
Linux). A folder or program left at its default is stored empty, so it follows the launcher if the whole folder
moves. Delete the file to go back to the defaults.

## Building

Needs CMake 3.24, a C++17 compiler and wxWidgets 3.2 (MSYS2 `mingw64`: `mingw-w64-x86_64-wxwidgets3.2-msw`;
Debian and Ubuntu: `libwxgtk3.2-dev`). The main build makes it beside `testdrive-enhanced.exe` when wxWidgets is
found (`-DTDE_LAUNCHER=OFF` leaves it out). It also builds on its own (`cmake -S launcher -B launcher/build -G
Ninja`); then choose the program in the window or copy the launcher next to it.

On Windows the build copies every DLL the launcher needs beside it (`copy_dlls.cmake`): the two wxWidgets DLLs and
the MSYS2 libraries they load. Keep them with the `.exe` in a release. The C++ runtime of the launcher itself is
linked in.

## Files

* `app.cpp`: the wxWidgets application.
* `launcher.h`, `launcher.cpp`: the window, its menus, the Game settings pages (Version, Options, Graphics,
  Amiga features, Key bindings), Preferences and About.
* `game.h`, `game.cpp`: the file checks, the Amiga features' list and starting the game. The Amiga disk images are read
  with the game's own `src/adf.c`.
* `keys.h`, `keys.cpp`: the keys that can be changed, their names and the "Press new key" prompt (the game's own
  list is `src/keybind.c`).
* `settings.h`, `settings.cpp`: `settings.ini`.
* `icon.h`, `icon.cpp`: the app icon, a chequered flag drawn in code. `make_icon.py` (Pillow) writes the same
  drawing to `app.ico` for Explorer.
* `app.rc`, `app.manifest`, `app.ico`, `version.h`: icon, visual styles, DPI awareness, version info.
* `copy_dlls.cmake`: the post-build DLL copy.
* `CMakeLists.txt`: the build, standalone or from the main project.
