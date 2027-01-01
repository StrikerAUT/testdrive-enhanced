# Test Drive Enhanced — SDL3

An enhanced version of the EGA *Test Drive* (1987) by Accolade / Distinctive Software, running natively on
SDL3. The game itself is the faithful C reimplementation from
[test-drive-sdl3](https://github.com/kylofon/test-drive-sdl3) Parts of the Amiga release can be mixed in through the launcher. It is not an emulator - the original data is not redistributed, and you need to get it yourself.

## This fork: StrikerAUT build 11

**Newly created by StrikerAUT.** Like it? Please like and subscribe:
[PreRetro - Gaming mit Reini und Chrisi](https://www.youtube.com/@preretro-gamingmitreini) on YouTube.

Based on [kylofon's Test Drive Enhanced](https://github.com/kylofon/testdrive-enhanced) 1.2.0. Download it from
[this fork's releases](https://github.com/StrikerAUT/testdrive-enhanced/releases). It adds, among other things
(everything is in [CHANGELOG.md](CHANGELOG.md)):

* The Amiga's vehicles mixed into the traffic, in the Amiga and the PC version, with a yellow RX-7 and new drivers.
* The Amiga's police car, a police siren, and the measured speed on the ticket.
* A Jeep Cherokee XJ in the traffic, drawn by StrikerAUT.
* The Amiga's engine sound while driving, instead of the PC speaker's.
* The Amiga's high-score table and name entry, with the back of your car, and buttons to reset the high scores of each course.
* A Corvette that revs up to 8200 rpm, pulls harder in fourth gear and skids a little sooner.
* A sixth car to drive, the Jaguar XJ220, in the PC and the Amiga version (its files are in `assets/xj220` beside the program).
* The twelve cars of Test Drive II to drive, if you have that game: see [below](#the-cars-of-test-drive-ii).
* The four sceneries of Test Drive II to drive, if you have that game: see [below](#the-courses-of-test-drive-ii).
* The Opel GT 1900 of 1973 to drive, in the PC and the Amiga version (new in build 11; its files are in `assets/opelgt`
  beside the program).
* An engine at its highest revs lasts two seconds before it blows, in every car and gear (new in build 11).
* Esc in the car selection goes back to the choice of the road (new in build 11).
* A strip of the bonnet in view while driving, in the shape and colour of each car.
* The Amiga's insects on the windscreen at high speed, and graffiti on the rock face:
  a rare smiley, a snail, a speed camera, a chequered flag and a line of writing on every stage.
* A pause after a crash that shows the lives left, so you are not back on the road before you are ready.
* A dented bonnet in the car's colour after a crash, and a fall down the hillside before the windscreen breaks.
* The Amiga's ending, and an Amiga projection you can drive with.

### The cars of Test Drive II

New in build 10. Twelve more cars to choose from, on every course, in the PC and the Amiga version:

![The twelve cars of Test Drive II](docs/screenshots/td2/cars.png)

In front of the petrol stations of the mountain road and of Test Drive II's courses, Amiga version.

| From | Cars |
|---|---|
| The Duel | Ferrari F40, Porsche 959 |
| The Supercars | Chevrolet Corvette ZR-1, Ferrari Testarossa, Lamborghini Countach, Lotus Esprit Turbo, RUF Twin Turbo |
| The Muscle Cars | Chevrolet Camaro, Dodge Charger Daytona, Pontiac GTO, Shelby GT500, Corvette Stingray |

* Each has its own cockpit with working gauges and gear stick, showroom with data sheet and animation, bonnet that is dented
  in a crash, and pictures for the petrol station, the name entry and the high-score table.
* They drive by Test Drive II's own data: gears, torque, grip and red line. Whoever stays above the red line for two seconds
  blows the engine.
* With the Amiga engine sound each has its own samples from Test Drive II.
* The PC version shows the pictures of the PC version in the 16 colours of the EGA, the Amiga version those of the Amiga.
* The Testarossa, the Countach, the Lotus and the Corvette of Test Drive itself stay: Test Drive II's look and drive differently.

| | |
|---|---|
| ![RUF, Amiga](docs/screenshots/td2/car-ruf-amiga.png) The RUF in California, Amiga version | ![Pontiac GTO, Amiga](docs/screenshots/td2/car-goat-amiga.png) The Pontiac GTO in the Netherlands |
| ![Ferrari F40, PC](docs/screenshots/td2/car-f40-pc.png) The Ferrari F40 in the PC version | ![Countach in the showroom](docs/screenshots/td2/car-countach-showroom.png) The Countach in the showroom |

**What they need:** none of their files are included, they are read from your own copy of Test Drive II. A car whose files
are missing is not offered.

* PC version: all files of Test Drive II for the PC in `Game TD2`. For each car these are `.BIN`, `.SS`, `DASH.PES`, `ST.PES`
  and `REAR.PES`, for the F40 for example `F40.BIN`, `F40.SS`, `F40DASH.PES`, `F40ST.PES` and `F40REAR.PES`.
* Amiga version: the same PC files, and the cars of the Amiga version as well. The disk The Duel (`.adf`) has the F40 and the 959;
  the other ten are on the two car disks. The WHDLoad version with all data disks has all twelve.
* If the Camaro shows the Countach's cockpit in the PC version, your `CAMADASH.PES` is a copy of `COUNDASH.PES`, as in many
  copies of the game. It needs the right file.

### The courses of Test Drive II

Since build 9. All about them is in
**[docs/test-drive-2-courses.md](docs/test-drive-2-courses.md)**: what they need, traffic, police and petrol stations.

* Master Scenery, California, Europe and North Germany with their tunnels, bridges, sea, landscape, trees, buildings, signs,
  graffiti, petrol stations and ending, twelve levels and high scores of their own. They need the files of your own copy.
* The police of six countries in Europe, with their sirens, and a Mercedes-Benz 1320 and an Audi 100 in the traffic, all
  drawn for this game in the colours of the Amiga and in the 16 of the EGA.
* Its road blocks: a policeman at the roadside waves you over, in Europe in the uniform of his country.
* You stop at the petrol station yourself, between the two lines, or you lose a life and walk.
* North Germany is the Northern Germany Challenge, the unofficial fan expansion of the Amiga's Test Drive II by mombasajoe.
  Greetings to mombasajoe, Forum64, a1k.org and the German Amiga Community (GAC)!

| | |
|---|---|
| ![Choice of courses](docs/screenshots/td2/courses-menu.png) The choice of courses | ![California](docs/screenshots/td2/california.png) California: the lorry with logs |
| ![Netherlands](docs/screenshots/td2/windmills.png) Europe: the Netherlands | ![Coast](docs/screenshots/td2/coast.png) The coast of France |
| ![German police](docs/screenshots/td2/police-germany.png) The German police, Amiga version | ![Spanish police](docs/screenshots/td2/pc-police-spain.png) The Spanish police, PC version |
| ![Ending](docs/screenshots/td2/ending.png) The end of a course | ![Title](docs/screenshots/td2/title-enhanced.png) The new end of the title sequence |

![Police cars of six countries, Mercedes-Benz 1320 and Audi 100](docs/screenshots/td2/own-cars.png)

Also new: a crash sound, or [one of your own](#crash-sound-pc-and-amiga-version), a box while the game is paused, a rear view of the
XJ220 drawn anew, and a launcher with a row for each set of files.

### More pictures

![The five cars of Test Drive and the Jaguar XJ220](docs/screenshots/cars-td1.png)

The five cars of Test Drive and the Jaguar XJ220 at the petrol station.

| | |
|---|---|
| ![Jaguar XJ220, PC](docs/screenshots/xj220-pc.png) The Jaguar XJ220 in the PC version | ![Jaguar XJ220, Amiga](docs/screenshots/xj220-amiga.png) And in the Amiga version |
| ![Lives left](docs/screenshots/lives-left.png) After a crash: the lives left | ![Graffiti](docs/screenshots/graffiti/stage1-grandma-was-faster.png) Graffiti in stage 1 |
| ![Crash into the Jeep](docs/screenshots/jeep-crash.png) The Jeep, and what is left of the bonnet | ![Off the road](docs/screenshots/cliff-fall.png) Off the road on the left |
| ![Insects on the windscreen](docs/screenshots/insects.png) The Amiga's insects on the windscreen (more than usual) | ![Smiley](docs/screenshots/smiley.png) The smiley on the rock face |
| ![The Porsche's bonnet](docs/screenshots/bonnet-porsche.png) The bonnet in view, here the Porsche's | ![All five bonnets](docs/screenshots/bonnets.png) Countach, Lotus, Porsche, Testarossa and Corvette, Amiga and PC |
| ![Amiga name entry](docs/screenshots/amiga-name-entry.png) A new Amiga high score | ![Amiga high scores](docs/screenshots/amiga-high-scores.png) The Amiga's high scores, as the game starts |
| ![Yellow RX-7](docs/screenshots/yellow-rx7.png) The yellow RX-7 | ![Amiga truck, police in the mirror](docs/screenshots/amiga-traffic.png) Amiga truck ahead, police in the mirror |
| ![Amiga police car](docs/screenshots/amiga-police.png) The Amiga police car | ![EGA police car](docs/screenshots/ega-police.png) The EGA police car |
| ![Speeding ticket](docs/screenshots/speeding-ticket.png) The ticket shows the measured speed | ![PC version](docs/screenshots/pc-mixed-traffic.png) An Amiga van in the PC version |

The vehicles of the mountain road, front and back:

![All traffic and police cars, front and back](docs/screenshots/vehicles.png)

## How to play (Windows)

You need the files of the original DOS *Test Drive*. They are not included.

1. Open the [latest release](https://github.com/StrikerAUT/testdrive-enhanced/releases/latest) and download
   `testdrive-enhanced-…-win64.zip`.
2. Put your original game files in a folder named `Game`.
3. Open the zip. Copy everything inside its `testdrive-enhanced-…-win64` folder into the folder that holds
   `Game`, so that `testdrive-enhanced.exe` sits next to `Game`:

   ```text
   Test Drive\
   ├── Game\                    <- your original game files (TDEGA.EXE, CARS.TXT, SCORES, ...)
   ├── Game Amiga\              <- optional: the Amiga disk image (.adf), for the Amiga features
   ├── Game TD2\                <- optional: all files of Test Drive II (PC), for its cars, courses and EGA traffic
   │   └── Amiga\            <- optional: the folders "scen", "pics" and "cars" of its Amiga version (WHDLoad), for its cars, trees, buildings, horizons and the ending
   ├── Game TD2 ADF\            <- or for the same: the disk images (.adf) of its Amiga version, without North Germany's scenery; cars see above
   ├── Test Drive Enhanced.exe  <- the launcher
   ├── testdrive-enhanced.exe   <- the game
   ├── SDL3.dll
   ├── assets\                  <- the Jaguar XJ220, the Opel GT and the police cars of Europe
   ├── libiconv-2.dll
   └── (the other files from the zip)
   ```

4. Double-click `Test Drive Enhanced.exe`, choose **PC** or **Amiga** and the options, and press **Play**
   (or start `testdrive-enhanced.exe` directly).

Keep the folder somewhere you can save files, such as Documents or the Desktop, not Program Files. The game
saves its high scores in `Game`, the Amiga ones beside the Amiga disk image. If Windows says "Windows protected your PC", click **More info**, then
**Run anyway**. Press Alt+Enter for fullscreen. The keys are listed under [Controls](#controls).
If driving stutters on an older PC, see `--res-scale` under [Run](#run).

## Requirements

* Your game files in a folder. The game needs `TDEGA.EXE`, `CARS.TXT`, `SCORES`, `TDSND.SND`, the `*.PES`
  archives and the car `*.BIN` / `*.SS` files. By default it looks in `Game` under the working directory.
* For the Amiga features, the Amiga release's disk too: the `.adf`, a folder holding it, or a folder with the files
  from it (default `Game Amiga`).
* For compiling, CMake 3.24+, a C11 compiler and SDL 3. The launcher needs a C++17 compiler and wxWidgets 3.2 (it is left out
  when wxWidgets isn't found, or with `-DTDE_LAUNCHER=OFF`).
* A multi-core CPU for the default resolution. Rendering is split across all cores.

## Build

From the repository root, in Git Bash or an MSYS2 MinGW64 shell:

```bash
export PATH="/c/msys64/mingw64/bin:$PATH"
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

A `Makefile` wraps the same commands if you prefer: `make build`, `make check`, `make run`,
`make clean`, and `make syntax` to compile-check the sources without linking. `make help`
lists every target with its options. Git Bash has no `make`; use MSYS2's `mingw32-make`.

## Run

```bash
./build/testdrive-enhanced.exe --game-dir Game
```

Or `make run GAME_DIR=Game SCALE=3`.

| Option | Meaning |
|---|---|
| `--game-dir DIR` | Folder with the original game files (default `Game`) |
| `--scale N` | Initial window size as a multiple of 320×240 (default 3) |
| `--res-scale N` | Output resolution as a multiple of 320×200 (default 4 = 1280×800, range 1–8; lower it on slower CPUs) |
| `--frame-rate FPS` | Drawing rate while driving (default 60, `0` = unpaced) |
| `--sprite-detail max\|auto` | Sprite sizes: `max` (default) the most detailed sprite everywhere, `auto` chosen by distance |
| `--bios-keys` | Original keyboard behaviour for driving: keys act only through key repeat (see below) |
| `--no-gt-sound` | The Opel GT's engine sounds like the game's own cars (by default it has a sound of its own) |
| `--no-rumble` | No tyre rumble at the edge of the road and no thump over the things lying on it, like the original |
| `--no-siren` | No police siren, like the original (by default the police car sounds one while it chases you) |
| `--fullscreen` | Start in full screen |
| `--keys NAME=CODE,...` | Key bindings while driving (the launcher's Game settings > Key bindings; names in `src/keybind.c`) |
| `--amiga LIST` | Amiga features: `all`, or any of `intro,menu,dashboards,music,engine,projection,sky,cliffs,traffic,vehicles,cops,wide-roads,signs` |
| `--amiga-disk PATH` | The Amiga disk: the `.adf`, a folder holding it, or a folder with its files (default `Game Amiga`) |
| `--td2-dir DIR` | Folder with the files of Test Drive II, for its cars and courses (default: `Game TD2` beside the program) |
| `--td2-disks DIR` | Folder with the disk images (`.adf`) of Test Drive II for the Amiga, for its cars and the scenery of its courses (default: `Game TD2 ADF` beside the program) |
| `--td2-level N` | Level of the Test Drive II courses at the start, 1 (default) to 12: how much traffic there is. Left and Right change it in the choice of courses |
| `--td2-whdload DIR` | Folder of its WHDLoad version, for the same; only this one has the scenery of North Germany |
| `--crash-sound FILE` | A sound of your own for the crash, `.wav` or (on Windows) `.mp3`; without it the game's own |
| `--reset-scores`, `--reset-scores=COURSE` | Put the high scores back as they were before the first game and exit: those of every course, or of one (`mountain`, `master`, `california`, `europe`, `germany`); the Amiga's if `--amiga` has `menu`, else the PC version's |
| `--check` | Verify `TDEGA.EXE` loads and exit, without opening a window |

Alt+Enter toggles fullscreen. The window keeps the 4:3 aspect of a 200-line EGA monitor.

## Launcher

`Test Drive Enhanced.exe` starts the game from its window, which shows the game files; under **Game settings** are
the **Version** (**PC**, or **Amiga** with the Amiga features to mix in), the **Options** (keyboard handling, police siren, the Opel GT's engine sound, resetting the high scores), the
**Graphics** (window, resolution, sprite detail, frame rate and the Amiga picture features), the **Amiga
features** and the **Key bindings**. See [`launcher/README.md`](launcher/README.md).

## Controls

* Arrow keys / numeric keypad: steer, accelerate, brake and shift through the gear gate, as in the original.
* Esc: quit the current drive or menu. P: pause, any key goes on.
* Choice of courses: Up and Down the course, Left and Right the level of Test Drive II, Enter drives. Esc in the car
  selection goes back to it.
* After a crash a box shows the lives left: Space, Enter or a gamepad button (A, B, Start) drives on.
* Ctrl-J / Ctrl-K: joystick / keyboard control. A connected gamepad acts as the joystick (left stick or
  D-pad, A = fire).
* Ctrl-Q / Ctrl-S: sound off / on.
* The launcher's Game settings > Key bindings moves the driving and game keys to others.

## Changes from original

### Road view

* **Resolution:** the road is drawn at 4× the original resolution by default, with smoothed edges. The cockpit,
  mirror and sprites keep their original pixel art, scaled up.
* **Draw distance:** 126 road rows instead of 40. The road and cliffs get lighter and hazier in the distance. Oncoming
  cars and the cars ahead appear about 85 m earlier than in the original, the things on the road 50 m; there are no more
  of them.
* **Smooth motion:** 60 fps instead of 8. The road, the traffic and the scenery move continuously instead of
  stepping with the simulation, and steering drift is smoothed. The rows nearest the car keep straight edges.
* **Horizon:** on the open side, a horizon below eye level with mountains above it and a valley floor below it
  that moves as you drive. 
* **Distance and time** in the top right, in Test Drive II's style: miles left to the end of the stage and
  the stage clock, counting the same seconds the results screen shows.

### Game (from the faithful port)

* **Held-key driving:** arrows / keypad and A / Z are read while held, not only through key repeat
  (`--bios-keys` restores the original).
* **Speedometer:** the needle follows the car past 160 mph. The original stops it at 160, although the
  Countach and Testarossa reach about 172 and 175 mph and their dials go to 200.
* **Timing:** the gear-shift panel close delay and the windscreen crash animation keep the original 8 fps timing.
  The driving model is unchanged, except for the Corvette's engine and grip and the added cars, the Jaguar XJ220, the Opel GT and those of Test Drive II, and for the two seconds an engine lasts at its highest revs (see the changelog). For example, the brake does nothing while the tyres are skidding, as in the original.
* **Removed:** copy protection, the TD.EXE launcher password, and Hercules / CGA modes.
* **Missing SCORES:** starts with an empty table instead of exiting.
* **Extended-ASCII keys:** ignored instead of crashing.
* **Key bindings:** the driving and game keys can be moved to others (`--keys`).

## Layout

See `ENGINE.md` for the architecture and the rules the engine follows. In short:
* `src/enhanced/` holds the enhanced road renderer, the screen overlay and the distance and time readout.
* `src/mem.*` emulates the real-mode address space the game ran in.
* `src/host.*` wraps SDL3 and runs the render worker threads.
* `src/platform/` holds the EGA graphics, timer/sound, input and resource layers.
* `src/game/` holds game flow, scene rendering and simulation; `flow_amiga.c` and `sim_amiga.c` the Amiga
  features of the flow and the simulation.
* `src/amiga/` holds the Amiga release's engine from test-drive-sdl3 (its globals renamed by `anames.h`), with a
  host on top of this game's (`ahost.c`) and the parts the Amiga features use (`abridge.h`, `aimage.c`).
* `launcher/` holds the wxWidgets launcher.

Reverse-engineering tools, specs and file formats are in
[test-drive-sdl3](https://github.com/kylofon/test-drive-sdl3).

## License

MIT, see [LICENSE](LICENSE). *Test Drive* and its data belong to their respective owners.

The Amiga engine draws its text with a recreation of the Amiga's `topaz.font`:

> The FontStruction "Amiga Topaz" (https://fontstruct.com/fontstructions/show/675155) by Patrick H. Lauke is
> licensed under a Creative Commons Attribution license (http://creativecommons.org/licenses/by/3.0/).

It is rasterised to 8x8 cells in `src/amiga/font8.c` (the only change made to it); the font archive and its licence
are in `licenses/amiga-topaz/`.

## Support

Do you enjoy this version? Then please like the videos and subscribe to the YouTube channel
**[PreRetro - Gaming mit Reini und Chrisi](https://www.youtube.com/@preretro-gamingmitreini)**. It costs nothing and
means a lot!

Everything new in the StrikerAUT builds (the cars and the courses of Test Drive II, the police of six countries, the Jaguar XJ220, the Opel GT,
the new traffic and many fixes) comes from StrikerAUT: the ideas, the direction and the test drives, made with the help
of Claude Code. The basis is Test Drive Enhanced 1.2.0 by kylofon.

### Tyre sounds

The tyres rumble quietly on the gravel just before the car hits the rock or goes over the drop: louder the closer it
is, faster with its speed. Running over one of the small things on the road gives a dull thump per axle. The game
generates both sounds itself; `--no-rumble` turns them off.

### The Opel GT's engine

The Opel GT has an engine sound of its own, in the PC and the Amiga version: four cylinders that follow the revs and the gas
pedal. The game generates it itself. Turn it off with **Game settings > Options > Opel GT: four-cylinder engine sound** in the
launcher or `--no-gt-sound`; then it sounds like the game's own cars. All other cars keep their sound.

### Police

The police car sounds a siren while it chases you: it wails while it follows, yelps while it pulls you over, and is
louder the closer it is. The original has none on either machine; the game generates the sound itself. Turn it off
with **Game settings > Options > Police siren** in the launcher or `--no-siren`. The speeding ticket shows the speed
the radar measured.

With the Amiga cops (`--amiga cops`) the police car keeps the Amiga's speed but starts 20 road units behind you
instead of 30, so it shows in the mirror at once.

In both versions the European Challenge has the police cars of its six countries, with blue lights, brake lights
and a siren in the style of each country in the late 1980s. The German one is the police of the Northern Germany
Challenge as well. They are in `assets/police`, made by `tools/make_police.py`, and for the PC version, in the
16 colours of the EGA, in `assets/police/ega`, made by `tools/make_police_ega.py`.

On the courses of Test Drive II a policeman now and then stands before his car at the edge of the road and waves you there.
Were you faster than 50 mph, brake below 30 and you roll up to him and get your ticket, or drive past and have the police behind
you. In Europe he wears roughly the uniform of his country (`assets/police/officer`, made by `tools/make_police_officers.py`);
the American one comes from your own copy of Test Drive II.

The Opel GT gets away from the police at its top speed: behind it they reach 110 mph. Behind the other cars they are faster.

### Amiga engine sound

With `--amiga engine` (**Game settings > Amiga features > Amiga engine sound** in the launcher) the drive has the
Amiga's sampled sounds, read from the Amiga disk, instead of the PC speaker's tone. They are played by the Amiga's own
code on the emulated Paula: the engine's pitch follows the revs; a second layer gets louder with the gas and the revs,
and above 90 mph, and falls silent when braking (the turbo in the Porsche and the Lotus, an octave lower in the other
cars). The tyres squeal and the radar detector beeps as on the Amiga. Three things differ from it: the sounds come from
the middle instead of hard left and right, the squeal fades in and out because the DOS simulation only knows whether
the car skids, not how much, and a change down at too high a speed squeals briefly in place of the PC's grinding noise.

### Crash sound (PC and Amiga version)

* On the courses of Test Drive II the crash has the original sound of its Amiga version (`sfx/crash`), from the image of the
  disk The Duel or from the WHDLoad version.
* On the mountain road the game makes one itself: on the Amiga the original is silent there. It also stands in for Test
  Drive II's when its files are missing.
* A sound of your own, `.wav` or `.mp3`, is chosen in the launcher (**Crash sound**) or with `--crash-sound FILE` and is
  played on every course, up to 30 seconds of it. MP3 is read by Windows itself; on other systems it has to be a WAV.
