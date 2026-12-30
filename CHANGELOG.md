# Changelog

## Unreleased

- A choice of courses after the title sequence, before the car selection: the mountain road of the game and the
  sceneries of Test Drive II, Master Scenery, California, Europe and North Germany, each with a map, its stages and miles.
- The courses of Test Drive II need the files of its PC version (`TDS20.DAT` and so on) in a folder `Game TD2` beside the
  program, or in the one given with `--td2-dir`. None are included. Without them the mountain road is there as before.
- Their stages are driven on this game's road, with Test Drive II's bends, hills, third lanes, signs, obstacles, radar
  traps and traffic. There are no bridges yet.
- Tunnels where Test Drive II has them: a concrete portal in the mountain, walls and lamps, daylight at the end and a dark
  mirror. The wall is on both sides there: to the left the car hits it instead of falling down the hillside.
- The landscape of Test Drive II: meadows, desert and sand in its colours, with rock or a drop on either side of the road
  where it has them, also both at once. On open land the car can leave the road and come back; it slows down to about
  35 mph there. On the right it can now go over the edge as well.
- Trees, cacti, windmills, castles, ruins, place-name signs and the horizons of Test Drive II, from its Amiga version: put
  the files of its folder `scen` into `Game TD2/Amiga`. None are included; without them the landscape stays empty. They
  stand where the original has them, or as densely. Off the road the car crashes into trees, buildings and signs, not
  into bushes.
- The redwoods of California have a crown and a trunk that tapers. The original shows only their trunks, up to the edge of
  the window; here they are seen from far away and looked like bare poles.
- The courses of Test Drive II end as it does: at its petrol station, with the driver leaning on your car and the
  policewoman. She winks at him, or, if you left the police behind during the drive or they are still after you at the
  finish, she arrests him and the sentence is read. This needs the folders `pics` and `cars` of the Amiga version in
  `Game TD2/Amiga` as well as `scen`; without them the course ends at the dealership as before. The stations between the
  stages are still those of Test Drive.
- The Jaguar XJ220 at the petrol station is the one of the car selection. In both places it is drawn to the scale of the
  Testarossa now, and its wheels are round on the screen and as large as rims of 17 and 18 inches should be.
- Amiga petrol station with the XJ220: the ICE sign behind the car is whole.
- North Germany is put together from the PC's stages that match those of the Amiga disk.
- Every course has its own high scores.
- Developer aid: `TD_ENH_COURSE=n` (0..4).

## StrikerAUT build 8 (based on v1.2.0)

- A sixth car to drive: the Jaguar XJ220, in the PC and the Amiga version, with its own cockpit (turning wheel, speedometer
  to 360 km/h, rev counter to 8000), car selection with the window going down and the car driving off, petrol station, name
  entry and high-score picture. Choose it with "up" from the first car.
- It has clearly more power than the others and reaches about 218 mph; the engine holds up to 8400 rpm. It skids at about 4%
  less speed than the Testarossa in the same bend and swings out further while it does.
- Its engine sounds deeper and rougher than the others, with the Amiga's samples and on the PC speaker.
- The car's files are in `assets/xj220` beside the program. The game folder and the Amiga disk are not changed; without these
  files the game offers the five original cars.
- The tyres rumble quietly on the gravel just before the car hits the rock or goes over the drop, with every car: louder the
  closer it is, faster with its speed.
- A dull thump, front axle then rear, when the car runs over one of the small things on the road. `--no-rumble` turns this
  and the rumble off.
- You see further: oncoming cars and the cars ahead by about 85 m, the small things on the road by about 50 m,
  also with the Amiga projection. There is no more traffic than before, it only appears earlier.
- The smiley on the rock face is seen from about 200 m away instead of only just before it, and no longer cut off in left
  bends. New: writing on the rock face, "Grandma was faster!" with a snail where stage 1 has three lanes,
  a line about a mile before the end of stage 2, "Stage 4? That way!" with an arrow in a long left bend of stage 3,
  "Smile!" with a speed camera shortly before a radar trap of stage 4 and "Brakes are for wimps!",
  "See you 1987 in 2027" and a chequered flag near the finish on stage 5.
- After a crash a box shows how many lives are left, as small cars in the colour of the one driven, and the drive goes on only at a new press of Space, Enter or a gamepad
  button. Keys still held or hit while trying to avoid the crash no longer put the car straight back on the road, nor skip
  the GAME OVER picture. Esc ends the drive.
- The gear knob is drawn on the slot of its gear: it was too far to the right and too low on the Amiga dashboards, and a
  few pixels too far to the right in the PC cockpits of the Testarossa and the Countach.
- Amiga wide roads: the bushes, cracks and plants of the rock face stand at the wall of the wide road, no longer on its
  right lane as if the wall were transparent.

## StrikerAUT build 7 (based on v1.2.0)

- Insects hit the windscreen at 85 mph and more, as on the Amiga: with its pictures and its odds, about one in a minute
  and a half at that speed. They stay until the next stage or car. They come with the Amiga dashboards; the PC version never
  had them.
- A smiley is sprayed on the rock face, once in the second and once in the last stage, somewhere else each time. It is an
  addition of this fork: the original PC and Amiga data have none.
- Porsche: the bonnet in view is the same on both sides, with a straight lid between the wings.

## StrikerAUT build 6 (based on v1.2.0)

- A strip of the bonnet shows above the dashboard while driving, in the shape and the showroom colour of each car, in
  the PC and the Amiga version.
- Dented bonnet: the colours of the Amiga's Testarossa and of the PC version's Lotus and Porsche match the showroom better.
- Corvette: a little less grip, so that it skids at about 5% less speed in the same bend, like the Countach, and swings
  out a little further while it does. It had the most grip of all cars.

## StrikerAUT build 5 (based on v1.2.0)

- Corvette: the engine holds up to 8200 rpm in neutral, second and third gear too, as in first since build 4, and
  pulls all the way there: about 95 mph in second and 137 mph in third.

## StrikerAUT build 4 (based on v1.2.0)

- Amiga high scores: with the Amiga menu on, the table after the intro and after a game is the Amiga's own, each of
  the top four with its car, and a new high score is entered below the big picture of the back of your car. The table
  starts with eight names of this fork's own, not the disk's, and is kept apart from the PC version's, in a folder
  beside the disk image; the disk is never changed. Names are typed on your own keyboard layout, and are saved at once.
- **Options > Reset high scores** in the launcher (`--reset-scores`) puts the table of the version chosen back as it
  was before the first game: for the Amiga the eight names again. The PC version's `SCORES` is copied to
  `SCORES.default` before it is first changed.
- Corvette: in first gear the engine holds up to 8200 rpm instead of 7100, and pulls all the way there. In fourth gear
  it pulls an eighth harder, for a top speed of about 160 mph instead of 152. The other gears and cars are unchanged.

## StrikerAUT build 3 (based on v1.2.0)

- A 1984 Jeep Cherokee XJ in the traffic, with the Amiga vehicles (pixel art by StrikerAUT). It takes turns with the
  EGA and the Amiga van and sedans, both ways and in the mirror; there is as much traffic as before.
- Crashing into a car, the police or the rock face leaves a dented bonnet in view, in the colour of the car driven
  (as in the showroom of the version whose dashboard is shown).
- Going off the road on the left, the car first falls about 3 m down the hillside, and only then the windscreen breaks.
- Amiga engine sound (`--amiga engine`, on the launcher's Amiga features page): the Amiga's sampled sounds while
  driving in place of the PC speaker's. The engine follows the revs, a second layer comes in with the gas and above
  90 mph (the turbo in the Porsche and the Lotus), and the tyre squeal and the radar detector are the Amiga's too.

## StrikerAUT build 2 (based on v1.2.0)

- Amiga vehicles (`--amiga vehicles`, on the launcher's Graphics page, for the PC version too): the Amiga's truck, sports car, van and
  sedan drive in the traffic both ways, in turn with the EGA ones, always from the most detailed picture. In the
  mirror a car keeps the look it had on the road. The Amiga's sports car, empty in the original, has a driver, and comes
  in yellow as well as red. The Amiga's police car takes turns with the EGA one from chase to chase.
- The police car has a siren, louder the closer it is (**Options > Police siren** in the launcher, `--no-siren`).
- The speeding ticket shows the speed the radar measured.
- Amiga cops: the police car starts 20 road units behind instead of the Amiga's 30, so it is in the mirror at once.
- Amiga road signs: the pole no longer covers the lower half of the sign, it is drawn behind it as on the Amiga.
- Amiga ending: with the Amiga menu or dashboards on, the dealership and the note after the last stage are the
  Amiga's, seen from the Amiga cockpit of the car driven, instead of the EGA pictures. Without the files on the
  Amiga disk the DOS ending is shown as before.
- Amiga projection: the road near the car is the normal one, the Amiga's depths begin 8 units ahead. The road at
  the bottom of the window was 7 units ahead of the car and several bends at once wound through the foreground, so
  the picture didn't match the steering.
- Amiga dashboards: the top row of the dash no longer shows as a stray line.
- No strip of the EGA picture beside "Pulling into the gas station..." any more.
- Developer aid: `TD_ENH_ENDING=1` goes from the first drive straight to the ending (no score is kept).
- Optional crash sound: `assets/crash.wav`, if present, is played with the windscreen crash (not included).
- Amiga petrol station: its music stops when the next stage begins.

## v1.2.0

- Launcher: the window shows only the game files and Play; Version, Options, Graphics, Amiga features and Key bindings are pages of the Game settings menu, each with Apply and Cancel.
- Launcher: the Amiga dashboards, projection, sky and cliffs are on the Graphics page.

## v1.1.0

- Launcher (`Test Drive Enhanced.exe`): the version (PC or Amiga), the game folders and the options, with menus
  (File > Preferences with Always on top, Game settings, About), Game settings > Graphics and Game settings > Key
  Bindings.
- Amiga features (`--amiga`, `--amiga-disk`), each on its own or all together: the Amiga intro, menu, dashboards,
  music, projection, sky, cliffs, traffic speed, cops, wide roads and road signs. They need the Amiga disk.
- Key bindings while driving (`--keys`).
- `--fullscreen`.
- Developer aids: `TD_ENH_DEMO=1` (straight to an attract-mode drive), `TD_ENH_STAGE=n`, `TD_ENH_UNIT=n` (start
  stage n, n units in) and `TD_ENH_SHOT=<folder>` (the shown frame once a second as BMP).

### Fixes

- The stage clock stops at 45:30. Left running for many hours, it used to overflow and could end the stage
  early ([#3](https://github.com/kylofon/testdrive-enhanced/issues/3)).

## v1.0.4

- The speedometer needle follows the car past 160 mph. The Countach and Testarossa reach about 172 and 175 mph,
  but the original stopped their needles at 160.

## v1.0.3

- Increased framerate for smooth gameplay.
- Cars, signs, poles, roadside pieces and hazards always use their largest, most detailed sprite.
- Far sprites no longer sparkle as they are scaled down.
- Test Drive II's distance and time readout in the top right replaces the stage clock.
- Minor scenery and police adjustments.

### Parameters

- `--sprite-detail max|auto`: sprite sizes, the most detailed everywhere (default) or chosen by distance.
- `TD_ENH_STATS=1`: render and overlay times on stderr every 300 frames.

## v1.0.2

- `--check` no longer opens an error box when `TDEGA.EXE` cannot be loaded. The reason goes to the console
  and the exit status is 1, so scripts and `make check` no longer wait for a click.
- Building: a `Makefile` wraps the CMake build (`make build`, `make check`, `make run`, ...). Contributed by
  @felipe-dos-santos81.
- README: step-by-step "How to play" instructions for Windows at the top.
- The zip now includes the SDL3 and libiconv licences.

## v1.0.1

- Smoother horizon: the valley floor and the foot of the mountains now meet at the same haze level, so the
  bright mist band between them is gone. The mist builds up gradually towards the horizon and thins out
  evenly a few rows up the mountains.

## v0.1.0

- First release: enhanced renderer on the faithful Test Drive engine, higher-resolution road view, sprite
  detail levels.
