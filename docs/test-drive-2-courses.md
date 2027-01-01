# The courses of Test Drive II

Besides its own mountain road the game drives the four sceneries of *Test Drive II: The Duel*, on its own road engine and
with its own cars or, if their files are there, [those of Test Drive II](../README.md#the-cars-of-test-drive-ii). They are chosen after the title sequence. Nothing of Test Drive II is included: the roads and
pictures are read from your own copy of the game.

![Choice of courses](screenshots/td2/courses-menu.png)

| Course | Stages | Miles | Scenery |
|---|---|---|---|
| Mountain Road | 5 | 33 | Test Drive's own |
| Master Scenery | 6 | 32 | The Duel |
| California | 7 | 39 | California Challenge |
| Europe | 6 | 51 | European Challenge |
| North Germany | 7 | 49 | Northern Germany Challenge, an unofficial fan expansion by mombasajoe |

Up and Down choose the course, Left and Right the level, 1 to 12. As in Test Drive II the level says how many cars are on
the road: about half of them on level 1, nearly all on level 12. The mountain road has no levels.

## Setting it up

| What | Where | Launcher | Option | Gives |
|---|---|---|---|---|
| All files of the PC version | `Game TD2` | TD2 PC files | `--td2-dir` | The roads (required), the EGA traffic and the cars to drive |
| Images of the Amiga disks The Duel, California Challenge and European Challenge (`.adf`, not zipped) | `Game TD2 ADF` | TD2 Amiga ADF disks | `--td2-disks` | Trees, buildings, horizons, Amiga traffic, petrol station, ending, crash sound |
| Or the unpacked WHDLoad version | any folder, or `Game TD2\Amiga` | TD2 Amiga WHDLoad folder | `--td2-whdload` | The same, and the scenery of North Germany, which is on none of the disks |

The folders are beside the program. The launcher says which courses it found and what is missing. Without the Amiga files
the courses can be driven, but the landscape stays empty and the game's own petrol station and ending are shown.

## On the road

| | |
|---|---|
| ![Master Scenery](screenshots/td2/master.png) Master Scenery: a van of Test Drive II in the desert | ![California](screenshots/td2/california.png) California: the lorry with logs |
| ![Bridge](screenshots/td2/bridge.png) A bridge in California, the police in the mirror | ![Netherlands](screenshots/td2/windmills.png) Europe: the Netherlands |
| ![Coast](screenshots/td2/coast.png) The coast of France | ![Audi 100](screenshots/td2/audi.png) North Germany: overtaking the Audi 100 |

* The bends, hills, third lanes, signs, obstacles and radar traps are Test Drive II's, as are the tunnels, and the bridges
  with a railing that the car hits.
* On open land the car can leave the road and come back, at about 35 mph. Trees, buildings and signs stop it, bushes do
  not. A car that drives into the sea crashes.
* The redwoods of California have a crown here. The original shows only their trunks.
* Rock faces carry Test Drive II's graffiti, in new places for every drive.

## Petrol stations and the ending

| | |
|---|---|
| ![Petrol station ahead](screenshots/td2/station-ahead.png) The petrol station on the right, the first line across the road | ![Out of gas](screenshots/td2/out-of-gas.png) Whoever drives past walks |

Stop by yourself: between the two lines across the road, in the right lane. At the last finish, under the FINISH banner,
either lane will do. Whoever drives past runs out of gas and loses a life and 20 seconds; the drive goes on at the
station. Each station gives two lives. The PC version still sends a driver home who averages less than 50 mph.

![The ending](screenshots/td2/ending.png)

The course ends at the petrol station with the driver and the policewoman. She winks at him, or arrests him if the police
were left behind during the drive or are still after him at the finish.

## Traffic

No drive has more cars than the level says; the new ones only bring variety. The one that has not come for the longest
time comes next. The two versions never mix their pictures on these courses: with the Amiga vehicles all cars are in the
Amiga's colours, in the PC version all are in the 16 colours of the EGA, unless Amiga vehicles are chosen for it as well.

| Car | Mountain Road | Master Scenery | California | Europe | North Germany |
|---|---|---|---|---|---|
| Van and Mercedes of Test Drive II, four colours each | yes | yes | yes | yes | yes |
| Beetle, Ford Thunderbird, four colours each | | yes | yes | yes | yes |
| Saab, four colours | | rare | rare | yes | yes |
| American lorry with logs | rare, stages 4 and 5 | stages 3 to 5 | stages 1 to 6, often among the redwoods | | |
| Mercedes-Benz 1320 with logs | | | | yes | yes |
| Cattle lorry, three colours | | | | yes | |
| Audi 100 | | | | yes | Amiga version |
| Test Drive's own lorry | yes | yes | yes | Amiga version | yes |
| Test Drive's own limousine | yes | Amiga version | yes | | |
| Test Drive's own RX-7 and van, Jeep Cherokee | yes, the Jeep only in the Amiga version | Amiga version | Amiga version | Amiga version | Amiga version |

| | |
|---|---|
| ![Log lorry in the PC version](screenshots/td2/pc-log-lorry.png) The PC version: the lorry with logs from behind | ![Pause](screenshots/td2/pause.png) P pauses the drive |

## Police

Each stage of the European Challenge has the police of its country, with blue lights, brake lights and a siren in the style
of the late 1980s. The German car is the police of North Germany as well. Elsewhere it is
Test Drive's own patrol car.

Every stage of Europe and North Germany has at least one road block, as some stages of the other courses have: a policeman
stands before his car at the edge of the road and waves you there. Above 50 mph he means you: brake below 30 and you get
your ticket, drive past and the police come after you. The European ones wear roughly the uniform of their country, drawn by
`tools/make_police_officers.py`; the American one is read from your own copy.

| | |
|---|---|
| ![German police](screenshots/td2/police-germany.png) Germany, Amiga version | ![Speeding ticket](screenshots/td2/ticket.png) 116 mph were too many |
| ![Italian police](screenshots/td2/pc-police-italy.png) Italy, PC version | ![Spanish police](screenshots/td2/pc-police-spain.png) Spain, PC version |

The police cars and the two European vehicles are drawn for this game, each for both versions:

![Police cars of six countries, Mercedes-Benz 1320 and Audi 100](screenshots/td2/own-cars.png)

## High scores

Every course has its own table, in the PC and in the Amiga version, and they take turns after the title sequence. They start
with some names out of the time of floppy disks. The course menu shows the best of each.

![Score tables of the Amiga and the PC version](screenshots/td2/score-tables.png)

**Game settings > Options** in the launcher resets one course or all of them (`--reset-scores=mountain`, `master`,
`california`, `europe`, `germany`, or `--reset-scores` for all).

![Launcher options](screenshots/td2/launcher-options.png)

## For developers

| File | What it does |
|---|---|
| `src/course.c` | Reads the stages of Test Drive II and translates them into this game's road |
| `src/scenery.c` | Trees, buildings, horizons and cars, from the Amiga files or the PC version's `*.PES` |
| `src/td2_files.c`, `src/adf.c` | Finds the Amiga files: WHDLoad folder, disk images or `Game TD2\Amiga` |
| `src/enhanced/td2_ending.c` | Petrol stations and ending |
| `src/enhanced/police.c`, `src/enhanced/siren.c` | Police cars and sirens of the countries |
| `src/game/flow_course.c` | The choice of courses |
| `src/game/sim_amiga.c` | Which car comes next |
| `src/crash_sound.c` | The sound of a crash |

The game's own cars are made by scripts, which write the header or the pictures the game loads: `tools/make_police.py` and
`tools/make_police_ega.py` (`assets/police`), `tools/make_euro_truck.py`, `tools/make_audi.py`, `tools/make_log_truck.py`
and `tools/make_xj220.py`. `TD_ENH_COURSE=n` (0 to 4) starts a course directly.
