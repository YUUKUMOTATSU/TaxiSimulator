# Unreal slice: notes for whoever continues on Windows

Goal: a few short stretches of the Tokyo area that look real, with one JPN TAXI, by day and on a rainy night. The owner was happy with Ginza and asked for Chiba's Mihama ward next.

First compiled, built and driven on UE 5.8.4 in December 2026. Still untried: a real DualSense, packaging.

## Areas

| `-Area` | Level | What | Code |
|---|---|---|---|
| `ginza` (default) | `/Game/Ginza/Ginza` | Chuo-dori around the 4-chome crossing | `tools/ginza` |
| `mihama` | `/Game/Mihama/Mihama` | Makuhari: Kokusai-odori from the convention centre past Kaihin-Makuhari Station to the business towers | `tools/mihama` |

`tools/ginza/area.py` lists them: origin, bearing of the main road, size, taxi tariff. An area is a `site.json` (made by `extract.py --area NAME`) and three modules, `NAME_street.py`, `NAME_buildings.py`, `NAME_traffic.py`; kit, facades, cars, materials and the exporter are shared. A street module may come in several `PIECES`, bring its own `collision()`, and name fixed `SIGHTS` that the tour photographs at the end.
In Unreal every area has its own `Meshes` folder and `Content/Data/level_NAME.json`; the materials of all areas are in `/Game/Ginza/Materials`. The game reads the area from the name of the map (`Ginza::Area`).

## Driving school exam (`-Area exam`)

A second mode with a driving school's car: practising the first-stage test (修了検定) on a closed course. The owner's rule: no taxi here, and everything in the cabin works. `build.ps1 -Area exam` models and imports the car, compiles and starts, `-Step tour` lets it drive its own check (about a minute, pictures in `Saved/Shots/Exam`). It needs nothing of `ginza`.

- The car is `tools/school/car.py`: a saloon with the measures of Toyota's driving instruction car of 2018 to 2025, taken from `Content/Exam/school_car.json`; the driving model reads the same file (`Sim/School.h` turns the published numbers into a `CarSpec`). `export.py` writes `Import/school`, `Content/Python/build_school.py` imports it to `/Game/School` and leaves the place and axis of every moving part in `Content/Data/school.json`. `bodywork.py` has the lamps, grilles, panel lines, arches and wheels, `cabin.py` the linings and visors, `shapes.py` the helpers. What light goes through (kind `glass` in `materials.py`) belongs in a mesh whose name ends in `_glass`: one such piece in a solid mesh, and Nanite shows the whole of it as a rough stand-in without lettering; `export.py` refuses that. `preview.py` draws the car without Unreal in half a minute; look there first. The owner has confirmed the model (December 2026); what `sources` in that file calls estimates still has to be compared with the real car.
- `USchoolCar` moves the parts: steering wheel, blinker lever, selector, handbrake, pedals, needles, figures, tell-tales, the instructor's panel, belt. It only shows; what is pressed is decided in `AExamPawn`, engine, power and warning lamps in `Sim/Dash.h`. A new part: a mesh with its pivot at the origin in `car.py`, an entry with `at` and `axis` in its spec, a `Turn()` in `Show()`.
- The three mirrors are pictures taken from behind the glass (`USchoolCar::Mirrors`), one of them per frame, the one that is looked at most often. `-Step tour` puts a post behind the car and looks for it at the calculated spot in each. The instructor's mirrors are plain reflecting metal.
- `ATaxiPawn` takes its sizes from `FCarShape`; `AExamPawn` fills that before the base class builds the car.

- No level asset. `AExamGameMode` runs on the engine's empty map; `AExamYard` builds ground, kerbs, slopes, lines, signs, signals and sky from `Content/Exam/<name>.json` when the game starts (`course` by default, `-ExamYard=name` for another; `yard_step0` is the small yard of the wheel checks).
- `Content/Exam/course.json` is the one place for positions and sizes of the course: origin at its south-west corner, metres, x east, y north, angles in degrees from east, kerb outlines with the radius of each corner as third number. `Sim/Course.h` reads it (`Course::Read`), for the game and for the tests alike. Narrow passages are cut out of a block by their middle line (`go`: metres, or `[left|right, degrees, radius]`), so their width is exact everywhere.
- Sizes follow the law (道路交通法施行規則 別表第三: S 3.5 m wide with 7.5 m to the outer edge, crank 3.5 m and 12 m, slopes 6.5 to 9 % and 10 to 12.5 %); `tests/exam_test.cpp` measures them on the built outlines, within 5 cm. Change the course there first: `exam_test --plan plan.txt`, then `tools/school/plan.py` draws it, without Unreal.
- `routes` are ways through the course for `sim::Pilot`, a plain test driver. The offline test and `-Step tour` both drive all of them: no wheel may touch a kerb, the body may touch nothing.
- What stands on the course is modelled in `tools/school/things.py`, the school's houses and the town around in `tools/school/town.py` (`props`, `rows`; `mix` in a row: several models that take turns; `solid` gives a mesh the box that the car runs into, and its name for the message). Facing: a sign, signal or road marking is turned by the driver's direction minus 90 degrees.
- `ExamGround` makes what the ground looks like, none of which the wheels feel: the rounded kerb with its joints (`Kerb`), wear (`Wear`: dust, tyre trails along `routes`, cracks, oil where cars stand) and grass (`Grass`). Wear is stains, materials `stain_*` of the kind `stain` (a decal on a mesh): U is how strong, V runs across. Outside the fence nothing is solid, the learner never gets there.
- Assumed, to be replaced by what the school says: where the stop signs, obstacles, start and goal are, and which way the hill is driven.
- `Sim/Yard.h` is that course as the wheels feel it, `Sim/Gauges.h` what an examiner would read off the car (which wheel is on which kerb and for how far, rolling back, slope), `Sim/Controls.h` hands and feet. All free of engine types; `tests/exam_test.cpp` checks them. The wheels ask `Sim::Yard`, not the mesh.
- `Car.Manual` is what separates the modes: the selector stays where it is put, and the engine creeps against a light brake. `Car.Road` adds the push of slopes and kerbs. Both are off in the taxi.
- Kerb states: *touch* = the tyre is against the kerb (within `KerbTouch`), *up* = lifted by `KerbUp` of the kerb's height; it stays *up* until the tyre is back on the road.
- The examiner is `Sim/Examiner.h`: a `Moment` (car, gauges, dash, pedals, blinker, eyes, hits) goes in every frame, lines on `Sim/Sheet.h` come out. It judges what the car did, never a planned way: a wrong turn costs nothing, mistakes on the way back count. `Sim/Eyes.h` knows where the eyes rest, `Sim/Places.h` reads the `judge` section of `course.json` (streets, junctions, bends, berths...), `Sim/Record.h` writes the drive as text. In the game `FExamDesk` holds all that.
- What the standard leaves open is assumed in `judge.json` (`street_kmh` 40, `narrow_kmh` 12, `cross_kmh` 30, `idle_s`, `soon_m`...): where it only says "too fast" or "far too early". A stretch with a told speed is judged by that alone.
- Points, texts and the standard's names are in `Content/Exam/points.csv` (`plain` costs each time, `special` only from the second of its group on, `stop` ends the test, `hint` is advice without points, `later` is not judged yet), limits in `judge.json`, where `[標準]` marks what the National Police Agency fixed. Nothing of that belongs into the code.
- `Sim/Lessons.h` holds one drive for every rule with exactly that mistake, the same drives without it, and the plan's own test list; `Sim/Pupil.h` drives them. `tests/score_test.cpp` runs them at three frame rates in seconds (`score_test <part of a name or rule key> v` tells the story of a drive), `-Step tour` in the game. A new or changed rule needs its lesson: booked once when done wrong, nothing when done right.
- One whole test is `Sim/Tour.h`: `Content/Exam/routes/<name>.json` lists what the examiner asks for, `Roads` knows how one street goes on into the next, `Guide` says the next command (`words.csv`, Japanese and Chinese) in time (two turns closer together than `pair_m` in one go, "左折したら、…", as after the first there is no time left to signal 30 m ahead) and leads back after a wrong turn (first where to go, then that it was wrong; `Examiner::Hear` knows when a turn was asked for, and for `told_s` after that nobody is late with lamp or side), `Bookmarks` keep the last good place for "once more from here". `Sim/Boarding.h` is what comes before and after: walking round, door, seat, mirrors, lock; it only gives advice, the examiner takes no points for it.
- The ways of a test are all files in `Content/Exam/routes`; one is drawn before each test (`Route=random` in `DefaultExam.ini`, `-ExamRoute=route_2` names one, the checks take the first). A new one needs nothing but its file: `tour_test` counts what the plan asks of a way (2 km, stop signs, turns with room to change lanes, level crossing, S, crank, slope...) and drives it. `Sim/Chart.h` draws it on the map that is shown before the test.
- `Sim/Trips.h` lists whole tests with what has to be on the sheet afterwards: none wrong, every mistake in every part it can be made in, wrong turns, stopped and taken up again, the ringing crossing. `Sim/Chauffeur.h` drives them for any route. `tests/tour_test.cpp` makes every mistake on the first route, and on the others drives clean, turned off the way and taken up again, a minute in all (`tour_test <route>` only that one, `tour_test <route> <number> v` tells the story), the game those marked `Game` (`-ExamCheck -ExamTests=1/5`), and one more with nothing but the buttons of a pad, from the walk round the car to locking it. `tests/board_test.cpp` breaks each rule about getting in and out.
- `tests/chaos_test.cpp` lets somebody loose who presses and turns anything, among cars and people, at 24 to 144 frames a second: the car stays a car, no line without its words and numbers, every record can be read back, and the same mistake within `once_s` is one line (a kerb counts once for each axle, as the standard says). `chaos_test <drive>` tells one of them.
- `tests/pause_test.cpp` drives the four routes without a mistake but stops once for three seconds, every so many metres: the test always goes on, and only what such a stop deserves is written down (`pause_test 10` for a finer look).
- `tests/stray_test.cpp` glides along the lanes for thousands of kilometres and turns where it likes: everybody comes home, a street never ends without a word where to go, and nobody is called lost who went as told (`stray_test 0.4 113` tells drive 113 with 40 % turns of its own). Run it after every change to `Guide` or `Roads`.
- Practice is `Sim/Practice.h`: `Items` (`practice.json`: entrance, card, steps; what a step waits for is a word of `Task::Read`), `Drill` (which step is due, done or missed), `CardFor` (which card belongs to the part of the route ahead), `Advice` (`right.csv`: the right way for every rule, its item, its row on the time line), `Tally` (the book of mistakes), `Quiz` (`quiz.csv`). A new rule needs a line in `right.csv` and a question; `tests/practice_test.cpp` says what is missing.
- `Sim/Replay.h` reads a record back: the film of a drive needs nothing but the text that `Sim/Record.h` writes, so files of earlier drives play as well. A rule about something forgotten says when it was due (`Fault::When`, `Examiner::Want`); that is the green frame. After the end five more seconds are recorded.
- The modes differ in `FExamDesk::EMode` only, never in the judging. The practice half of `AExamPawn` is in `ExamPractice.cpp` (menus are rows with an id, `Pick(id)` does it; `Roll` puts the car where the film has it, `CloseFilm` puts everything back), its screens in `ExamPracticeHud.cpp`.
- `-ExamCheck -ExamOnly=board+menu` takes only the pictures whose names begin like that. `-ExamPlaces=<file>` takes one from the driver's seat at every place of a list (`name x y direction [head right, up] [night] [rain]`): the way to look for flaws along a whole route.
- `Sim/Crossing.h` is the bell, the lamps and the arms of the level crossing. It rings by itself now and then, never when a car is about to go in; in the checks it is off unless a drive asks for it.
- The examiner's voice is `Content/Exam/Voice/<key>.wav`, one file for each sentence of `words.csv`, made by `unreal/voice.ps1` with a Japanese voice of Windows and not in the repository. `UExamVoice` plays them (`Sim/Wave.h` reads and queues); without files the desk takes the time for reading instead. After a change to `words.csv` run the script again, and listen: Windows misreads some words (脱輪). Those go into `readings.csv`, which only the voice uses. To find them without listening, speak the sentence once more with the word in kana, right and wrong, and see which recording is closer.
- The other cars and the people are `Sim/Fleet.h`: cars of the school that wander through the streets by the same `Places` and `Roads` that the examiner uses, stop at signs and signals, give way, go round what stands in the street, and people who cross the zebras. `Sim/Others.h` is what the examiner gets of them in `Moment::Them` (who is near, whom the learner made brake). `Fleet::Open` puts out so many, `Invite` puts one at a certain place for a lesson, `Escort` is how a scripted learner minds them. Nobody may ever stand for good: `tests/fleet_test.cpp` runs hours of it. They must never cost a clean drive points: `tour_test` and the game drive whole tests among them.
- `AExamOthers` shows them, live or from the record (`Replay::Others`); models are `other_car` (the learner's car in one mesh, with a learner and an instructor inside) and the people of `tools/school/people.py`, stiff parts that `Person` swings. How many: `OtherCars`, `Walkers` in `DefaultExam.ini`; the checks have none unless a scene asks (`Meet`).
- Night and rain are `AExamYard::SetWeather`; `Ginza::FWeather` (`GinzaUnits`) draws the rain and tells the materials, for the city as well. The player's wish (`bNight`, `bRain`) counts at every new start (`Company`), a film shows the weather of its record (fifth field of the first line). At night the learner has to switch on the headlamps (`hint_lights`, no points: the standard has no rule about it), the street lamps are the props `yard_lamp`. A wet road has `Car.Grip` 0.7: a gentle brake does the same as on a dry one, only the limit is lower. The wipers (`wipe_driver`, `wipe_side`) clean the windscreen where they pass: `DROPS` in `ginza_materials.py` is told by `USchoolCar::Wipe`. Exposure, light in the cabin and the mirrors go together: `AExamPawn::SetWeather`.
- After a change of light Lumen keeps the old one for seconds, so `SetWeather` has everything worked out anew for a while (`Anew`). In the rain the sun casts no shadow and would shine through the car's roof: nearly all light comes from the sky then. Screen traces of reflections are off on the course: they showed the instruments in the windscreen.
- Names of materials decide what they do (`INSIDE`, `SOAK`, `DIALS` in `ginza_materials.py`): one that begins with `carpet` shines by itself, like the floor of a shop.
- One event is one line: what gets worse replaces its own line (`Raise`), it is not booked twice.
- Unreal binds F1 to F5 to debug views; `ATaxiPawn::PossessedBy` takes them away.
- Not judged: what is marked `later` in `points.csv`, a pad cannot tell it or the course has no place for it. A line of the bodywork that runs where the skin turns from one projection to the next (`H.region`) comes out as teeth: give it as points on the metal (`bodywork.run`, `on`), which draws it in every projection it passes, the ones seen across the corners (`NOSE`, `STERN`) too. `S.calm` keeps the refining away from what nobody sees, else the car has a million triangles more.
- Tuning numbers are in `Config/DefaultExam.ini`, sizes and places in the JSON; neither needs compiling.
- Order of work: 0 values and wheels (done) → 1 course and school car (done) → 2 scoring (done) → 3 one whole test (done) → 4 practice and replay (done) → 5 variety: four routes, other cars and people, night and rain (done). One step at a time, each with its own checks.
- This repository is public: keep the real school's name, address and course photos out of it.

## Setting up the PC

`setup.ps1` installs Git, Visual Studio 2026 with the needed parts and the Epic Games Launcher through winget, then clones the project; every part is skipped when present. `.github/workflows/windows.yml` runs it on real Windows. Unreal itself has to be installed by the owner from the launcher (Epic account). `build.ps1 -Step assets` works before Unreal is there.

## Compiler

Epic lists MSVC 14.50.35723 or later as recommended for 5.8 and 14.51 as not supported (14.51 dropped `<hash_map>`, which nvtesslib includes). `build.ps1 -Check` looks for 14.44.35211 to 14.50. Users report that UnrealBuildTool may still look for Visual Studio 2022 when only 2026 is installed; then set Source Code Editor to Visual Studio 2026 in the editor preferences.

`setup.ps1` leaves two toolsets side by side: 14.50.35717 and the newest one (14.52 in December 2026). If the compile log shows that UnrealBuildTool took the newest, pin 14.50 in `BuildConfiguration.xml` (`WindowsPlatform`, `CompilerVersion`).

## Order of work

Add `-Area mihama` to any step for that area.

1. `build.ps1 -Check`, then `-Step assets`, `-Step compile`.
2. `-Step level`. The log prints `[ginza]` lines; a warning "bounds differ" means the import axes are wrong (see `orientation()`).
3. `-Step tour` drives by itself and saves 12 pictures, then one of each `SIGHTS` view, to `TokyoTaxi/Saved/Shots` (`Shots/Mihama`), with frame rates in the log. Look at every picture.
4. Tune, in this order: exposure limits and sun (`Moods` in `CityDirector.cpp`), light panel power (`tools/ginza/materials.py`), wet road (`SURFACE`, `NORMAL` in `ginza_materials.py`), glass.

After a change to `ginza_materials.py` or `build_level.py` run `-Step level`; meshes whose content did not change are kept. `-Only name,name` re-imports single meshes after `-Step assets`.

## Conventions

- Slice frame: metres, origin at a crossing, x along the main road (Ginza: 4-chome, Chuo-dori to the north-east, 40.91° east of north; Mihama: 41.37°), y left, z up. Drive on the left. Unreal: `X = 100x, Y = -100y, Z = 100z`, yaw negated (`GinzaUnits.h`, `pos()` and `yaw()` in `build_level.py`).
- A lane is a polyline (`X0,Y0`, `Via`, `X1,Y1`); ask `Yaw(S)` for its heading at a distance. A signal phase is a letter for the direction and, where an area has several crossings, a digit for the crossing, whose clock is shifted by `Signals::Offset`.
- Props with 100 copies or more are placed as instances (`AGinzaInstances`), one actor per 120 m square; everything else is an actor of its own.
- `Sim/*.h` stay free of engine types, in metres and radians, so that `tests/sim_test.cpp` can run anywhere.
- Material slots carry the names from `tools/ginza/materials.py`; the instance is `MI_<name>`. Lamps change through the `Glow` parameter of a dynamic instance (`Ginza::Lamp`, `Ginza::Glow`).
- Emission is in cd/m², lights in lumens, exposure in EV100.
- The pawn moves its box by sweep; there is no Chaos vehicle. Wheels find the road through `ECC_Visibility` against `col_ground`.
- Everything under `Content/Ginza`, `Content/Mihama`, `Content/School`, `Content/Data`, `Import` is generated. Change the generator, not the asset.

## Speed

On a card below RTX 4070 class: turn off MegaLights shadows for the traffic beams first, then `r.ScreenPercentage 67`, then `r.Lumen.HardwareRayTracing 0`. With power to spare, `r.Lumen.HardwareRayTracing.LightingMode 2` makes the reflections on the wet road sharper.

## Next, after the picture is right

Pedestrians (MetaHuman crowd or City Sample crowd), hailing and passengers on top of the existing meter and door, then the job flow from the Godot version (`game/src/taxi`).
