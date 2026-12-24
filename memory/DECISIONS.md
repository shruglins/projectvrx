# DECISIONS - Project VRX (index)

Split 2026-12-17 23:49 (D-MEM-5): this file is the INDEX; the entries
themselves live in per-milestone files under memory/decisions/ so a session
opens only the milestone it is working on (context budget; PROTOCOL.md v6).
Entries were moved verbatim (verified byte-identical); all IDs unchanged.

Format unchanged: D-<id> | date | decision | rationale.
Appending: new decisions go to the CURRENT milestone file (S3 is closed; S5
planning is decisions/s5.md, S4 is decisions/s4.md); add a row here only when a new file starts.
At milestone end, curate durable items into the ROADMAP.md decision log
(separate edit, unchanged rule). Oldest decisions (S0-S2a) live in
ROADMAP.md and docs/physics.md - do not re-litigate them.

| File | IDs | Contents |
|---|---|---|
| decisions/meta.md | D-MEM-1..9 | memory-protocol decisions (7 = dual-agent restructure, 8 = descriptive branch names, 9 = one-lap test runs) |
| decisions/s2b.md | D-S2b-1..8 | suspension, wheel solve, sim wiring, damper rate |
| decisions/s2c.md | D-S2c-1..6 | tyre model, steering, drive split, validation pass |
| decisions/s2d.md | D-S2d-1..10 | drivetrain, gearbox, brakes, steering rack, lean re-scope |
| decisions/s2e.md | D-S2e-1..5 | keyboard driver, scenarios, handling balance, M2 exit |
| decisions/s3.md | D-S3-1..50 | renderer backend, SDL2, interface, resolution, slices, timing, present-step fix, track format v1 + spline + collision, interpolation semantics, v1 storage/API, road-mesh builder + S3a interface widening for track rendering, S3b-4 surface detection API + sim mu wiring + test placement, S3b-5/6 deferred to backlog + S3b-7 next (owner directive), S3b-7 Prototype 01 circuit shape/placement + drivable-check protocol, car physical-element visualization (mesh origin, palette, kinematic wiring, tests), pre-existing ground-quad near-plane artifact recorded (not fixed), rollover-after-turn heading fix (31), brake/drag heading fix (32), shared text overlay (33), track barrier + collision suite (34-36), chase camera + HUD + lap timing (37-42), debug telemetry view + us timing + memory + scenery (43-48), camera smoothing (49-50) |
| decisions/s4.md | D-S4-1.. | Saturn port plan and build: YAUL in WSL2, measured physics timings, NTSC first, bit-identical speed work, VDP1 backend, VDP2 HUD, standard pad, one CPU first, track cap, owner answers incl. SAROO (10), determinism check and emulator runner (11-12), faster engine (13), game loop and driven laps (14), shared scene, fixed-point camera and quad list (15), road on VDP1 (16), car, barriers, trees and gantry on VDP1 (17), sky, ground and HUD on VDP2 (18), profile, memory table, six-car load test (19) |
| decisions/s5.md | D-S5-1..34 | S5 scope from the owner: 6 cars, racing line, Saturn track format (supersedes the little-endian clause of D-S3-12), four tuning settings and their limits (7 and 8 settled by 10), second circuit is off-road (11, corrects 4), one game or two still open (12); S5-1..5 scope (13), light opponent model (14), lines (15), control (16), contact (17), race/grid (18), values found while building (19); S5-7/8: ground under the wheels (20), bumps and barrier data (21), height in the race (22), figure-8 circuit (23), circuit selection (24), figure 8 accepted, bumps to backlog (25), real race measured on the Saturn (26), first 15 s timed and made faster, same results (27), figure 8 on the Saturn measured (28), faster search on circuits with relief (29), its draw order (30), four cars as a fallback and no more physics speed work (31), circuit button (32), race physics on the second SH-2 (33), 352x240 screen (34) |
| decisions/cars.md | D-CAR-1..10 | car models and flat shading (owner task beside S5): three models, looks only (1), convex parts split by planes (2), flat shading (3), older tests adapted (4), checks on the PC and Saturn build fix (5), accepted and merged (6), menu cars through a narrower view, rejected (7), the owner's car shapes (8), finer saloons (9, 10) |
| decisions/camera.md | D-CAM-1..3 | close, low chase camera like Gran Turismo 1 (owner task): camera values on PC and Saturn (1), exact per-pixel depth on the PC (2), checks (3) |
| decisions/topdown.md | D-TOP-1..2, D-CAMSW-1.. | top-down cameras: close follow (D-TOP-1), whole circuit (D-TOP-2), both merged with one camera key on the PC and the Saturn (D-CAMSW) |
| decisions/menus.md | D-MENU-1..5 | pre-race menus (owner task): scope (1), car names Autobahn 3 / Henry F / Bird Roadster (2), shared menu module and both backends (3), checks (4), merged (5) |
| decisions/marks.md | D-MARK-1..4 | road marks like Virtua Racing on the test circuit (owner task): what and values (1), PC and Saturn drawing (2), Saturn cost (3), a third fewer skid marks and merged (4) |
| decisions/sidewinder.md | D-SW-1..9 | Sidewinder arena circuit from the owner's screenshot (owner task): route and generator (1), terrain features (2), mud (3), Saturn too (4), bump stop on relief (5), pins (6), Saturn picture and speed (7), cars behind hill crests (8), small3dlib sums in 64 bits (9) |
| decisions/offroad_marks.md | D-OFFM-1..3 | road marks on the off-road circuits from the figure-8 proposal (owner task): what is painted and what was adapted for the Sidewinder (1), drawing with the road on relief (2), Saturn cost, figure 8 start 5 late frames (3) |
| decisions/hud.md | D-HUD-1..3 | race panel (place, lap) and 3-2-1 / GO / FINISHED on the Saturn, shared with the PC (1); merged, no extra tests on merge (2); Arcade race HUD on both machines, drawn once in the engine (3) |
| decisions/sound.md | D-SND-1..10 | sound effects (owner task): synthesised by one script (1), formats and memory (2), engine crossfade and Doppler (3), checks (4), lower engines (5), in the game: shared logic (6), engines per car (7), Saturn SCSP from the SH-2 (8), Saturn samples from the disc (9), merged to local main (10) |
| decisions/buggy.md | D-BUG-1..9, 20..21 | buggy and off-road handling (owner task): Sidewinder probe and baseline (1), per-car parameter table (2), buggy physics (3), landing assist (4), fourth car in the menus, circuits per car (5), six buggies on the Sidewinder, opponent pace per car (6), chase camera eases its height on jumps (7), opponent buggies jump on a spring model (8), merged to local main (9), buggy model (20), soft top kept on quads (21) |
| decisions/asphalt_circuits.md | D-ASP-1..5 | Maple Valley and Trial Mountain from the owner's maps (owner task): routes, bridge, hills (1), asphalt marks on relief (2), circuit menu in two rows (3), checks and what was not measured (4), accepted and merged (5) |
| decisions/big_dukes.md | D-BD-1..2 | Big Dukes arena circuit from the owner's screenshot, level crossing in a mud pit, buggies only (1); merged after the asphalt circuits, circuit menu of six (2) |
| decisions/career.md | D-CRR-1..14 | career mode (owner task): rules and first balance (1), upgrades in the physics (2), car damage (3), screens and flow (4), the save (5), built and checked on the PC (6), owner's six points: overview (7), reverse (8), brakes upgrade (9), auto-continue (10), look back (11), music (12), replay (13), merged (14) |
| decisions/rain.md | D-RAIN-1..9 | rain and heavy rain (owner task): what was agreed (1), wet grip (2), opponents (3), colours (4), the falling rain on NBG2 (5), arcade choice and career draw (6), sound (7), what was checked (8), merged (9) |
| decisions/brake_lights.md | D-BRK-1..2 | brake lights on all cars, PC and Saturn (owner task) |
| decisions/scenery.md | D-SCN-1..4 | large scenery on the asphalt circuits (owner task): stands, rock walls and mountains, village; generator and format (1), drawing order (2), checks (3), combined with main, Saturn low work RAM (4) |
| decisions/music.md | D-MUS-1 | race songs in assets/music: files, sample licence credit (1); played since D-CRR-12 |
| decisions/saturn_drawing.md | D-SFD-1..6 | faster Saturn drawing (owner task): same picture with less work (1), cars on the second SH-2 before the physics (2), the large scenery through the fast routine (3), built and run in Ymir (4), combined with night, rain and sky (5), merged; backlog for 30 pictures a second: road, fences, trees as shared-corner meshes (6) |
| decisions/night.md | D-NGT-1..7 | night races on the asphalt circuits: what and how dark (1), shared light, PC per pixel (2), Saturn Gouraud (3), lamps and stars (4), menu and arguments (5), drawing made cheaper on the Saturn (6), combined with rain, sky and brake lights (7) |
| decisions/sky.md | D-SKY-1..2 | sky picture with clouds on the Saturn's VDP2 behind the race, box behind the top line (owner task) (1); merged (2) |
| decisions/pause.md | D-PAU-1 | pause menu in the race: continue, restart, quit (owner task) |
| decisions/options.md | D-OPT-1..4 | options menu and its save (owner task) (1); high-res Saturn races, 704x480 (2); red race fix (3); list of the race controls (4) |

| decisions/reversed.md | D-REV-1..5 | reversed circuits, in the career's second half of a year (owner task) |
| decisions/records.md | D-REC-1..3 | saved records, name entry, records screen (owner task) |
| decisions/shadows.md | D-SHD-1.. | blob shadows under cars and trees, PC; Saturn cost estimate (owner task) |
| decisions/transmission.md | D-TRN-1..5 | manual or automatic gears, PC options save (owner task) |
| decisions/ghost.md | D-GHO-1..4 | time trial and ghost car (owner task) |
| decisions/two_players.md | D-TWO-1..3 | two players on a split screen (owner task) |
| decisions/presentation.md | D-SHOW-1..3 | intro, title, demo, podium (owner task) |
| decisions/seven_features.md | D-ALL-1..3 | the seven above joined, checks, what the Saturn has |
| decisions/saturn_features.md | D-LOW-1, D-SFT-1..6 | second file for low work RAM (LOW-1); all seven features on the Saturn: arcade extras (1), show (2), ghosts (3), split screen (4), runner command 9 (5), checks (6) |
| decisions/countersteer.md | D-CST-1..2 | wider steering angle while countersteering a slide (owner task) |

Reading rule (PROTOCOL.md): read this index, then open only the
decisions/ file(s) the current task cites. If a code comment cites a D-id
that is not in the log, reconstruct it and mark RECONSTRUCTED
(precedent: D-S2c-4/5).

Note: D-S2b-4 appears twice in decisions/s2b.md - two distinct decisions
share that id (lever-rule reset placement; and the provisional test-bug
diagnosis, confirmed by D-S2b-5). Do not renumber; cite with context.

History (pre-split): full log up to 2026-12-17 21:50 is in this file's
git history (commit 7d6fc5f).
