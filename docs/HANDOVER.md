# Hand-over notes

Cabela's Big Game Hunter (2007, Fun Labs), disc for the USA and Europe, English only, title ID 41560800, media ID 07DF5897,
entry 0x82431E00, image base 0x82000000. Runtime, launcher and tools come from the earlier recomps.

| Functions hooked | File | Why |
|---|---|---|
| sub_823CEFC0, sub_823C6F38 | cbgh_fps.cpp | "is a picture due" (the game's own 100 FPS limit, a busy wait) and the time step (whole milliseconds were too coarse) |
| sub_8247D560 | gpu_wait.cpp | Direct3D's fence wait: sleeps instead of spinning |
| sub_822136B8 | cbgh_scripts.cpp | luaL_loadbuffer: the game's texts and scripts, changed as they load |
| sub_82245230, sub_82245C60, sub_82246F20, sub_82247988 | cbgh_scripts.cpp | compiled menu files; a text there can only be replaced by one of the same length |
| sub_829C9660 | cbgh_camera.cpp | the view's turn and tilt: mouse 1:1 |
| sub_82194290 | cbgh_camera.cpp | the picture's camera: field of view, view while aiming, ultrawide (only its height / width value) |
| sub_821C32C0, sub_821C2D98, sub_829793A8 | cbgh_effects.cpp | motion blur, distance blur, glow |
| sub_82933320, sub_823628B0 | cbgh_cheats.cpp | what animals and people lose: one-shot kills |

The other cheats set the developers' own switches (addresses at the head of cbgh_cheats.cpp). The head of each file says how
it works. The button prompts need no hook: prompts.cpp and cbgh_prompt_icons.h draw them into the game's textures as they load.

Causes worth knowing
- **Ultrawide HUD:** `FrNarrowHud` in the Xenia patch, by vertex shader E56CF234FFF97EBB. It draws from a changed copy of the
  corners; changing the game's own corners in place moved letters by half. Pieces at the picture's sides are pushed out. The scope
  and the PDA are 3D models and need nothing.
- **Broken first picture of a map:** full-screen copies were skipped while their shaders were being built. Small draws without
  an index list now wait for theirs (pipeline_cache.cc).
- Animals and people lose health in different functions. The player: health at +412, position at +232.
- Glow is only 0.1 in the levels looked at, so its slider shows little. Motion blur comes after a shot, when hurt and with hunter
  sense.
- Reconfiguring CMake puts the Xenia patch back: regenerate `patches/xenia-cbgh.patch` (CRLF) after any edit there.
- After a new hook, add it to `ci/stub_ppc` (configure a second build folder with `-DCBGH_CI_STUB=ON` to check).

Launcher and F1 menu
- Pictures in `launcher/art` come from `tools/make_menu_art.py` and the project's artwork; nothing is from the game.
- `launcher/gameart.h` draws the letters at run time with Bahnschrift, which Windows has. No font is shipped.
- The same look is written twice: `launcher/menu_ui.h` (GDI+) and `runtime/src/gpu/xenia_bridge.cpp` (ImGui).

Tests: `CBGH_AUTOPRESS` with `CBGH_AUTOPRESS_DELAY`; `CBGH_COMMANDS="10:startmission r3a2$missionih1$1*0;22:go_to_animal 1"` runs
a command after so many seconds (each needs a value): startmission, go_to_animal, aim_at_animal, hurt_me, weather,
endMissionSuccess. Career maps are `<map>$mission0$0` with r1c1, r1c2, r2c1, r2c2, r1d1, r1d2, r3a2, r4d1, r4d2, r3b1, r3b2,
r4c1, r5c1, r6c1, r6c2, r5d1, r5d2. Also `CBGH_DUMP_FRAMES`, `CBGH_CAMERA_LOG=1` (also counts the frames the hunter moves on),
`CBGH_EFFECTS_LOG=1`, `CBGH_TRACE_HEALTH=1`, `CBGH_MENU_TRACE`, `CBGH_TEST_VOLUME=5`.
Fixes that can be turned off: `CBGH_NO_FPS_UNLOCK=1`, `CBGH_NO_DATA_PATCH=1`, `CBGH_NO_SKIP_INTRO=1`,
`CBGH_NO_PARTIAL_COLUMNS=1` (below).

## Speed (29 December 2026, i9-13900K and RTX 4090, first level, frame rate not capped)

| | FPS | Graphics card, ms a frame |
|---|---|---|
| 4K | 104 (100 before) | 8.8 (9.25 before) |
| 1440p | 120 | 4.4 to 4.8 |
| 720p | 120 | 2.2 to 2.4 |
| 720p at 40 FPS (handheld preset) | 40, 1 late frame in 400 | 3.7, the card clocks down |

- The game draws the scene with 4x MSAA in four tiles (left / right, top / bottom), about 3,800 to 6,000 draws a
  frame, and copies colour and depth out after each tile. At 4K the graphics card is the limit.
- `FrResolvedColumnsSince` (Xenia patch, `texture_cache.cc`): a tile covers half the width, so only the 32-pixel
  columns it wrote are loaded again, not only its rows. About 0.45 ms a frame at 4K. Not used at 720p, where nothing
  is scaled.
- `CBGH_AB_TEST=1` turns that saving off and on between two performance lines, so both are timed in one run. Two
  separate runs differ by up to 10%, too much to judge a saving this small.
- The depth of each tile is copied to two addresses, but the game draws in between, so the first can't be reused.
- Below 4K the limit is the processor: the thread that passes the draws on ("GPU Commands") is busy about 80% of the
  time, spread thinly over many functions, and the game's main thread waits for it. No single thing to fix.
- Not done: scene without 4x MSAA. It would save the most, but it changes the picture.

Checked: all 17 career maps and 35 instant hunts open without a crash, 32 starts in a row, a saved game goes on into a level,
30 to 240 FPS at the right speed, 21:9 and 32:9.
Not checked: hunts and seasons from start to finish, long sessions, a real ultrawide monitor, the F1 menu with a real controller,
unnoticed and all equipment compared on and off, DLC, sound by ear, handhelds, Linux.

## Losing the graphics card (GitHub issue 1, 30 December 2026)

- An RTX 5090 at 4K and 144 FPS lost Direct3D after 18 minutes. The cause of the loss is unknown: 0.1.0 did not log it.
- Xenia's `FatalError` then called `std::exit`, which destroys globals while the guest, audio and vblank threads use them.
  Sign in a log: several threads fault within 20 ms at host addresses below 0x200, then only STALL lines.
- From 0.1.1 `ShowSimpleMessageBox` (`xenia_bridge.cpp`) logs `GetDeviceRemovedReason`, shows a message and ends the
  process. The game does not recover the card.
- Tests: `CBGH_TEST_GPU_LOSS=<seconds>` takes the card away; `CBGH_OLD_FATAL_EXIT=1` brings the old way out back.
