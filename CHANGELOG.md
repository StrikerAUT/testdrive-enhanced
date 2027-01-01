# Changelog

## StrikerAUT build 11 (based on v1.2.0)

- Esc in the car selection goes back to "Choose your road", in the PC and the Amiga version, with the cursor on the course
  chosen before. In the Amiga version the key did nothing there, in the PC version it asked whether to go back to DOS. Esc
  while the car drives off in the Amiga's showroom goes back as well.
- A new car to drive: the Opel GT 1900 of 1973 in its American version, white, in the PC and the Amiga version, on every course. It
  needs no other game: its files are in `assets/opelgt` beside the program. Its cockpit is drawn to measure, with working
  gauges, a turning steering wheel and a gate for four gears; its round wings stand on both sides of the bonnet, with the
  wipers before the windscreen. Showroom with turning headlamps and a data sheet, petrol station, ending, name entry and
  high-score table have its picture. When it drives off its wheels turn. With Test Drive II there the side window goes
  down first and shows the driver of its Mustang, read from the player's own copy; without it the window stays closed.
- The Opel GT has 90 PS (66 kW) at 5100 rpm and takes 10.8 seconds from 0 to 60 mph. Its data sheet has the real top speed of
  115 mph (185 km/h); on a long straight it gets to 127 mph (205 km/h) in the game.
- The Opel GT has an engine sound of its own, in the PC and the Amiga version: four cylinders that follow the revs and the gas
  pedal. The game makes it itself, firing by firing; nothing is recorded. **Opel GT: four-cylinder engine sound** in the
  launcher or `--no-gt-sound` turns it off; then it sounds like the game's own cars. All other cars sound as before.
- The road blocks of Test Drive II on its courses, in the PC and the Amiga version: a police car stands at the edge of the road,
  and a policeman waves the driver there. Who came faster than 50 mph and brakes below 30 rolls up to him, stops and gets a
  ticket; who drives past has the police behind; who runs into their car is out. They stand where Test Drive II has them, where
  there was only a radar trap before. In Europe and North Germany every stage has at least one: where there was none, it takes
  the place of a radar trap. By the sea the coast is wider there, so that their car stands on dry land.
- In Europe and North Germany the policeman belongs to the police car of his country, in a uniform drawn for this game roughly in
  its colours of the late 1980s, for both versions. The American one is read from your own copy of Test Drive II.
- The Opel GT gets away from the police at its top speed, in both versions and on every stage: behind it their cars reach 110 mph.
  Behind all other cars they are as fast as before.
- An engine at its highest revs lasts two seconds before it blows, in every car and every gear. It used to blow at once. Until
  then the car gets no faster; who lets off the gas or changes up in time drives on. After a change down at far too high a
  speed the engine brakes the car, and lasts no longer than that either. For the cars of Test Drive II the two seconds begin at
  their red line, where they had three.
- An Opel GT drives in the traffic of every course, in both versions.
- The order of the car selection: the Jaguar XJ220 follows the Porsche 959, the Opel GT is the last of the Muscle Cars.

## StrikerAUT build 10 (based on v1.2.0)

- The twelve cars of Test Drive II to drive, on every course, in the PC and the Amiga version: Ferrari F40, Porsche 959, Corvette
  ZR-1, Ferrari Testarossa, Lamborghini Countach, Lotus Esprit Turbo, RUF Twin Turbo, Chevrolet Camaro, Dodge Charger Daytona,
  Pontiac GTO, Shelby GT500 and Corvette Stingray. They follow the game's own cars and the Jaguar XJ220 in the showroom.
- They are read from your own copy of Test Drive II, none of their files are included: the PC version's from `Game TD2`, for the
  Amiga version those of its disks or of the WHDLoad version as well. A car whose files are missing is not offered.
- Each has its cockpit with gauges, steering wheel and gear stick, its showroom with data sheet and animation, and its pictures
  for the petrol station, the ending, the name entry and the high-score tables, in the 16 colours of the EGA or in the Amiga's.
- They drive by Test Drive II's data and rules: gears, torque and grip of its PC version, in both versions. About three seconds
  above the red line, or going far beyond it, blows the engine.
- With the Amiga engine sound each has the engine and turbo samples of Test Drive II.
- Their bonnet is dented in a crash as in Test Drive II. The strip of bonnet while driving is in the car's colour; the PC
  version of Test Drive II shows none, there it is drawn for this game.
- On the courses of Test Drive II they show its own readout of distance and time in their roof, each car's in its place and
  colours. In the Amiga version the other cars have a yellow one like it there. The mountain road keeps the one in the red frame.
- The passing lanes on the courses of Test Drive II are a whole lane wide, as on the mountain road. Trees do not reach over them,
  and the sea keeps away from them.
- The tunnels are higher: the lorry with logs fits through.
- The mountain round a tunnel is closed: behind its exit the sky was seen under the rock in the distance.
- The change from the drive to the petrol station shows the last picture of the drive. The PC version showed the original's
  picture of the mountain road below it, also on the courses of Test Drive II, the Amiga version the start of the stage.
- The Amiga's petrol station behind the Jaguar XJ220 has no more streaks beside and below the car, and its second pump is whole.
- The launcher's About box and file properties name Reinhold Schertler, and the box links to this fork.

Added to build 10 later on the day of its release:

- Cars in the traffic no longer vanish for a moment when another one appears in the distance, and oncoming cars no longer jerk
  backwards.
- The cracks in the windscreen stay on the glass. In the Amiga version they ran over the dash, the post and the mirror.
- The top of the steering wheel is round in the Amiga version.
- At the petrol stations the cars of Test Drive II have their whole roofs and cut out cleanly. Test Drive II's own station has
  a wall behind its door and a wider roof.
- The cracks and tufts of the rock on the left lie on the wall.

## StrikerAUT build 9 (based on v1.2.0)

- On the courses of Test Drive II the log lorry also drives our way and can be overtaken. Its back is drawn anew, as large as
  its front (`tools/make_log_truck.py`). It is the first lorry to overtake on a stage; in California it comes more often, in
  both directions, above all among the giant trees. It never comes where there are palms or cacti: from Santa Barbara on
  and on the desert stages of Master Scenery.
- The PC version has it in California and Master Scenery as well, in the 16 colours of the EGA and by the same rules, also without the files of
  Test Drive II's Amiga version. Its other lorry there is this game's.
- In the European Challenge and the Northern Germany Challenge a European lorry carries the logs instead, on all the
  stages: a Mercedes-Benz 1320 drawn for this game (`tools/make_euro_truck.py`), in the Amiga's colours or, in the PC
  version, in the 16 of the EGA, also without the files of Test Drive II's Amiga version.
- The cattle lorry drives in the European Challenge only.
- An Audi 100 of 1985, drawn for this game (`tools/make_audi.py`), takes the place of the American limousine in the European
  Challenge, in both versions, and with the Amiga's vehicles in the Northern Germany Challenge.
- The Saab is very rare in the Master Challenge and the California Challenge, in both versions.
- The PC version has the cars of Test Drive II's own PC version, in the 16 colours of the EGA and up to four paints, on the
  mountain road and all other courses: no car in the Amiga's colours drives there any more, unless the Amiga vehicles are chosen. Copy all files of the PC
  version into `Game TD2`, not only the stages (`TDS2CAR1.PES` and so on). Without them this game's EGA cars drive.
- The police of the six countries drives in the PC version's European Challenge as well, and the German one in its Northern
  Germany Challenge, in the 16 colours of the EGA (`tools/make_police_ega.py`) and with the countries' sirens.
- The van and the Mercedes of Test Drive II, each in four colours, drive on the mountain road as well, in turns with the cars
  there, in both versions, if the pictures of the same version are there. The traffic is no denser than before.
- The American lorry with logs is a rare guest on the last two stages of the mountain road, in both directions.
- The tyres of the Jeep Cherokee and of the Audi roll: while they drive, the blocks of their tread are blurred into its
  grooves, so they no longer seem to float over the road. In a crash and in the pause, when they stand, the tread is seen as drawn.
- The sound of a crash: on the courses of Test Drive II the original one of its Amiga version, from the disk The Duel or the
  WHDLoad version; on the mountain road one the game makes itself, as the original is silent there on the Amiga.
- A crash sound of your own is chosen in the launcher, a WAV or an MP3 (`--crash-sound`). `assets/crash.wav` is no longer
  looked for.
- The courses of Test Drive II have its twelve levels: Left and Right in the choice of courses, or `--td2-level`. As
  there, the level says how many of a stage's cars are on the road: about half on level 1, where the game starts, nearly
  all on level 12. Until now all of them came. The mountain road stays as it is.
- More variety in the traffic there: the cars of all its sceneries, most of them in three or four colours, and with the
  Amiga vehicles also this game's from the Amiga. The one that has not come for the longest time comes next.
- With the Amiga vehicles no EGA car drives on the courses of Test Drive II any more: the police of Master Scenery and
  California is always the Amiga's, and the traffic without the pictures of Test Drive II as well.
- The rear of the Jaguar XJ220 in the name entry and the score tables is drawn anew in the pixel style and to the scale of
  the other cars, in the PC and the Amiga version: it was too narrow and too high.
- A box says PAUSE while the drive is paused (the P key), in the PC version and with the Amiga features. Any key goes on.
- The launcher has a row for each set of files: TD1 PC files, TD1 Amiga ADF disk, TD2 PC files, TD2 Amiga ADF disks, TD2
  Amiga WHDLoad folder (optional) and the program. It says which courses get the Amiga's scenery and what is missing.
- The scenery of Test Drive II is read straight from the images of its Amiga disks (`--td2-disks`) or from its WHDLoad
  folder (`--td2-whdload`), besides `Game TD2/Amiga` as before. North Germany is only in the WHDLoad version.
- At the end of the title sequence ENHANCED comes up from below in the lettering of the logo and pushes TEST DRIVE up,
  in the PC version and with the Amiga title sequence, each in its own colours.
- A choice of courses after the title sequence, before the car selection: the mountain road of the game and the
  sceneries of Test Drive II, Master Scenery, California, Europe and North Germany, each with a map, its stages and miles.
- The courses of Test Drive II need the files of its PC version (`TDS20.DAT` and so on) in a folder `Game TD2` beside the
  program, or in the one given with `--td2-dir`. None are included. Without them the mountain road is there as before.
- Their stages are driven on this game's road, with Test Drive II's bends, hills, third lanes, signs, obstacles, radar
  traps and traffic.
- Bridges where Test Drive II has them, over a river with banks, with a railing the car hits.
- The sea beside the coast roads of California, Europe and North Germany, with beach and surf. The coast goes round signs
  and trees, so that they stand on dry land. A car that drives into the sea crashes.
- The traffic of Test Drive II on its courses, in both directions and in the mirror: Mercedes, Thunderbird, van and log
  lorry, in Europe others, also a Beetle. They come from the
  Amiga version's folder `scen`; without it the cars are this game's.
- Tunnels where Test Drive II has them: a concrete portal in the mountain, walls and lamps, daylight at the end and a dark
  mirror. The wall is on both sides there: to the left the car hits it instead of falling down the hillside.
- The landscape of Test Drive II: meadows, desert and sand in its colours, with rock or a drop on either side of the road
  where it has them, also both at once. On open land the car can leave the road and come back; it slows down to about
  35 mph there. On the right it can now go over the edge as well.
- With the Amiga vehicles, the European Challenge has the police of its six countries instead of the American car: a
  Porsche in the Netherlands, a BMW in Germany, a Volvo in Switzerland, an Alfa Romeo in Italy, the Gendarmerie's Peugeot
  in France and a patrol car in Spain. They have flashing blue lights and brake lights, and each its own siren in the
  style of the late 1980s, mostly horns with two notes. Every one of these stages has at least one radar trap. The BMW
  is the police of the Northern Germany Challenge as well.
- Trees, cacti, windmills, castles, ruins, place-name signs and the horizons of Test Drive II, from its Amiga version: put
  the files of its folder `scen` into `Game TD2/Amiga`. None are included; without them the landscape stays empty. They
  stand where the original has them, or as densely. Off the road the car crashes into trees, buildings and signs, not
  into bushes.
- The redwoods of California have a crown and a trunk that tapers. The original shows only their trunks, up to the edge of
  the window; here they are seen from far away and looked like bare poles.
- The courses of Test Drive II end as it does: at its petrol station, with the driver leaning on your car and the
  policewoman. She winks at him, or, if you left the police behind during the drive or they are still after you at the
  finish, she arrests him and the sentence is read. This needs the folders `pics` and `cars` of the Amiga version in
  `Game TD2/Amiga` as well as `scen`; without them the course ends at the dealership as before.
- The Jaguar XJ220 at the petrol station is the one of the car selection. In both places it is drawn to the scale of the
  Testarossa now, and its wheels are round on the screen and as large as rims of 17 and 18 inches should be.
- Amiga showroom with the XJ220: the backdrop is the dark blue of the other cars' pictures, with their thin frame and
  the shadow under the car.
- Amiga petrol station with the XJ220: the ICE sign behind the car is whole.
- North Germany is put together from the PC's stages that match those of the Amiga disk. It is the Northern Germany
  Challenge, an unofficial fan expansion by mombasajoe; the course menu names its author.
- The petrol stations between the stages of these courses are Test Drive II's too, with its figures: the stage's miles,
  time, average speed and points, and those of the course so far. They follow the end as well. As in the original games
  each station gives two lives; the PC version still sends a driver home who averages less than 50 mph. Without the
  Amiga version's files the station is this game's.
- The petrol station of these courses stands beside the road, and as in Test Drive II you stop there yourself: between the
  two lines across the road, in the right lane. At the last finish, under a FINISH banner, either lane will do. Whoever
  drives past runs out of gas and loses a life and 20 seconds; the drive goes on at the station, after an enjoyable walk.
  The mountain road's car still pulls in by itself. The building needs `pics/road.shp` of the Amiga version.
- Test Drive II's graffiti, a smiley, a heart and "Sore heads", on its courses with long rock faces; the places are chosen
  anew for every drive.
- Test Drive II's signs before a passing lane and its end.
- Every course has its own high scores, named in the title of the table, and the course menu shows its best. They start
  with some names of the Amiga's and the PC version's tables and made-up ones like Disk Swapper and Guru Meditation. After the title sequence the tables take turns, the
  mountain road's first, each for 8 seconds; a key or fire ends it. The launcher has a reset button for each course and
  one for all (`--reset-scores=mountain`, `master`, `california`, `europe`, `germany`; `--reset-scores` alone: all).
- The launcher has a field for the folder of Test Drive II and says which courses are there.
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
