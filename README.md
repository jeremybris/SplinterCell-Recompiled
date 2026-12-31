# Tom Clancy's Splinter Cell - XBE Recomp

An unofficial native Windows port of the original Xbox version of Tom Clancy's Splinter Cell (USA, 2002).

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

This port was created using the [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp) tool.

> [!NOTE]
> This project does not include any game assets. You must provide the files from your own legally acquired copy of the game.

## Playing

Needs 64-bit Windows 10 or later and Direct3D 12, Direct3D 11 or Vulkan 1.3.

- Download the zip from [Releases](https://github.com/jeremybris/SplinterCell-Recompiled/releases) and extract all of it to a folder you can write to.
- Put your disc image (`.iso`) of the USA release in the `assets` folder beside `SplinterCell.exe`, or start with `--game "D:\Games\SplinterCell.iso"`.
- Run `SplinterCell.exe`. The first start builds the game's code from your copy, which can take a few minutes. This only happens once for each version.
- Every checkpoint is kept, also after you close the game. LOAD CHECK POINT lists it as LATEST, below the three slots, and the next checkpoint replaces it. The game still asks whether to save in a slot too.
- Settings, saves and logs stay in the same folder. When you update, copy `hdd` and `settings.toml` over.
- **Settings > RECOMP**, in the main menu and the pause menu, has the same settings as F10: resolution, widescreen, display mode and the rest. Press A on the tab, Up / Down to choose, Left / Right or A to change, B to go back. Changes apply at once.
- **Settings > ENHANCED**, beside it, has the additions from Enhanced SC, also on the ENHANCED page of the F10 panel. Many of them are on from the start and change how the game plays. **ALL OPTIONS: ORIGINAL**, the first row, puts them back to the console's way; the fixes stay.
- **F10** opens Recomp Settings anywhere.
- **QUIT GAME**, in the main menu and below EXIT in the pause menu, closes the game after asking. EXIT goes back to the main menu. Alt+F4 closes the game too, without asking.
- Starting a level closes the window and opens it again for a moment: the original restarts itself there too.

### With RecompLauncher

The release zip carries a `recomplauncher.json`, so [RecompLauncher](https://recomplauncher.com) can ask for your disc image (or a folder of its files), build the game's code without a window, show the settings on the game's page and back up your saves. The game then keeps everything it writes (settings, saves, logs, caches, texture packs and the built code) in `recompdata` inside its folder instead of beside the exe. To carry on from a copy you ran without the launcher, copy its `hdd` folder and `settings.toml` into `recompdata`.

## Features

- **Display** - Monitor, display mode (borderless by default), resolution, render resolution, V-Sync, HDR output, frame rate limit, colour blind modes.
- **Graphics** - DirectX 12, DirectX 11 or Vulkan, MSAA, anisotropic filtering.
- **Shadows, ambient occlusion, shader model** - Shadow resolution up to 8192 x 4096, shadow distance, soft shadow edges, SSAO or GTAO, and shader model 3.0. See the table below.
- **Field of view** - 45 to 140 degrees, 75 as on the Xbox. Scopes, cameras, the optic cable and cutscenes keep the game's own view.
- **Widescreen** - A wider view in levels when the resolution is wide. The HUD stands in the corners of the wide picture and keeps its shape. Crosshairs, the rifle scope and the pause menu stay in the middle. The picture is 16:9 at most: on a wider screen the corners are those of the picture, between black bars. The main menu and movies stay 4:3.
- **PC controls** - Keyboard and mouse beside a controller, always on: mouse look, keys you can change, walking speed on the wheel, a mouse pointer in the menus, and prompts that name the key or the button, whichever you used last.
- **Language** - LANGUAGE: ENGLISH (default) or FRENCH, both from your disc: texts, voices, the pictures of the loading screens and some of the films. The gadget films and the mission videos are on the disc in one version only. A change counts from the next level on, or from the next start of the game. The settings themselves stay English.
- **Skip Intro Videos** - On by default.
- **Skip Mission Videos** - HOLD A (default): hold A for a second to skip a mission video, a short press does nothing. PRESS A: a short press skips it, as on the Xbox. START skips it either way.
- **Enhanced SC** - Options and fixes translated from the PC mod [Enhanced SC](https://github.com/Joshhhuaaa/EnhancedSC): burst fire, zoom levels, binoculars, a whistle, mission statistics with ratings, achievements, Elite and Permadeath profiles, HUD choices, a menu at Mission Failed, and fixes to missions, guards, doors and controls. See [below](#enhanced-settings).
- **Frame rate warning** - Choosing more than 60 f.p.s. asks for an OK first: it may break the physics and A.I.
- **Texture replacement and dumping** - `textures\replacement` and `textures\dumps`.

### Graphics settings

In the RECOMP tab of the game's Settings and in the F10 panel. They apply at once, and the defaults give the console's picture. Everything past them costs graphics card time, the 4096 shadow map and the soft filter most.

| Setting | Key in `settings.toml` | Values |
|---|---|---|
| FIELD OF VIEW | `fov` | 45 to 140, default 75: degrees across a 4:3 picture, and Widescreen adds to it |
| SHADOW RESOLUTION | `shadow_resolution` | 0 follows the render resolution (default), 512 as on the console, 1024, 2048, 4096 |
| SHADOW DISTANCE | `shadow_distance` | 1 (default), 2, 4, 8: lights and their shadows turn off this many times further away. A small difference in most places |
| SHADOW FILTER | `shadow_filter` | 0 the console's (default), 1 soft edges |
| AMBIENT OCCLUSION | `ambient_occlusion` | 0 off (default), 1 SSAO, 2 GTAO: darker corners and contact shadows. Off in night and thermal vision |
| SHADER MODEL | `shader_model` | 1 the console's (default), 3: light adds up past white, and bright lamps and windows get a soft glow. A new look, not the original's. Off in night and thermal vision |
| TEXTURE REPLACEMENT | `custom_textures` | On by default: draws the images in `textures\replacement` |
| TEXTURE DUMPING | `dump_textures` | Off by default: saves the game's textures to `textures\dumps` |
| DUMP FORMAT | `texture_dump_format` | 0 PNG (default), 1 DDS |

### Enhanced settings

In the ENHANCED tab of the game's Settings and in the F10 panel. In the values, the bold one is the default. The numbers are what `settings.toml` holds.

| Setting | Key in `settings.toml` | Values; default | On the console | |
|---|---|---|---|---|
| **Gameplay** | | | | |
| Picks and cable in the door box | `door_box_gadgets` | on, off; **on** | off | The lock pick, the disposable pick and the optic cable are entries of a door's own list. |
| Random lock combinations | `random_locks` | on, off; **on** | off | A lock has another combination each time. |
| Lists pause the game | `lists_pause` | on, off; **off** | on | On as on the console: the list of interactions and the quick inventory stop the game. |
| Guards notice near misses | `near_misses` | on, off; **on** | off | A shot that just misses a guard's head is noticed. |
| Briefing after the first talk | `later_briefings` | on, off; **on** | off | In 2_2_1 and 4_1_1 Lambert waits with his briefing until Sam has talked to his contact. |
| Mission statistics | `mission_statistics` | 0 Off, 1 Ghost rating, 2 Stealth rating; **Ghost rating** | Off | Counts and a rating at the end of a mission. BACK (F1) on the pause menu shows them too. |
| Achievements | `achievements` | on, off; **on** | off | 57 achievements, kept beside the profile. |
| Achievement notices | `achievement_notices` | on, off; **on** | off | A notice in play when one is reached. |
| Unlock levels | `unlock_levels` | 0 Off, 1 All missions, 2 All levels; **Off** | Off | More entries on the LEVELS page. Not for Elite or Permadeath profiles. |
| **Difficulty** | | | | |
| Rules of new profiles | `new_profile_rules` | 0 Standard, 1 Elite, 2 Permadeath, 3 Elite, Permadeath; **Standard** | Standard | Fixed when a profile is made. Elite: 100 health, almost no ammunition, one alarm less, only the start of each level is saved. Permadeath: a failed mission starts the profile's progress over. |
| **Weapons** | | | | |
| SC-20K burst fire | `burst_fire` | on, off; **on** | off | A third rate of fire: single, burst, automatic. |
| SC-20K zoom levels | `scope_zoom_levels` | on, off; **on** | off | Three levels: D-pad up / down or the mouse wheel. |
| PS2 pistol accuracy | `ps2_pistol_accuracy` | on, off; **off** | off | The pistol's accuracy of the PlayStation 2 version. |
| Shell cases kept | `shell_cases` | 0 For 3 seconds, 1 50, 2 100, 3 250, 4 500; **500** | For 3 seconds | How many shell cases stay on the ground. For 3 seconds as on the console. |
| **Gadgets** | | | | |
| Binoculars | `binoculars` | on, off; **on** | off | Hold the right stick, or Z. D-pad up / down or the wheel zooms. |
| Whistle | `whistle` | on, off; **on** | off | Lures guards: the left stick's click with no weapon in hand, or H. |
| Thermal vision in every level | `thermal_everywhere` | on, off; **off** | off | Also before Sam gets it in the story. |
| Visions in the optic cable | `optic_cable_visions` | on, off; **on** | off | Night and thermal vision while looking through it. |
| Visions in the laser microphone | `laser_mic_visions` | on, off; **off** | off | Night and thermal vision while listening. |
| Zoom in the laser microphone | `laser_mic_zoom` | on, off; **on** | off | D-pad up / down or the wheel. |
| Camera jammer locks on | `camera_jammer_lock` | on, off; **off** | off | The jammer stays on a camera once it has it. |
| Diversion camera noise | `diversion_noise_on_x` | 0 B button, 1 X button; **B button** | B button | The button for its noise. |
| Wall mine delay | `wall_mine_delay` | 0 1.75 seconds, 1 0.5 seconds, 2 None; **1.75 seconds** | 1.75 seconds | From the moment it is set off. |
| Full gadget damage on Hard | `gadget_damage_on_hard` | on, off; **on** | off | Gadgets do as much damage on Hard as on Normal. |
| **Controls** | | | | |
| Controller layout | `controller_layout` | 0 Xbox, 1 Enhanced, 2 PlayStation; **Xbox** | Xbox | Where the buttons are. The training's tips always name the Xbox layout. |
| Controller sensitivity | `controller_sensitivity` | 1 to 100; **50** | 50 | Turning speed of the right stick. 50 is the game's own. |
| Starting walking speed | `starting_speed` | 1 to 5; **5** | 5 | The keyboard's walking speed at the start of a level. 5 is full speed. |
| Normalised diagonal movement | `normalize_movement` | on, off; **on** | off | Walking diagonally is no faster than straight on. |
| Drop with the Crouch button | `crouch_drops` | on, off; **on** | off | Crouch lets go of ledges, pipes and ropes, Jump raises the legs. Off as on the console. |
| Aiming from the wall stays | `toggle_wall_aim` | on, off; **on** | off | One press aims round the corner until the next. |
| Quick inventory stays open | `toggle_quick_inventory` | on, off; **off** | off | Opens and closes with a press instead of while held. |
| **HUD** | | | | |
| Show the HUD | `show_hud` | on, off; **on** | on | The whole of it, also with F2. |
| Show the life bar | `show_life_bar` | on, off; **on** | on |  |
| Horizontal life bar | `horizontal_life_bar` | on, off; **off** | off |  |
| Show the stealth meter | `show_stealth_meter` | on, off; **on** | on |  |
| Show the item in hand | `show_items` | on, off; **on** | on |  |
| Name of the item in hand | `show_current_gadget` | on, off; **off** | off | For 3 seconds after taking it. |
| Show the current goal | `show_goal` | on, off; **on** | on |  |
| Keypad code Sam has read | `show_keypad_code` | on, off; **on** | off | At a keypad, once the code is in Sam's notes. |
| Show new goals and notes | `show_mission_news` | on, off; **on** | on |  |
| Show the messages | `show_messages` | on, off; **on** | on |  |
| Number of alarms | `show_alarms` | on, off; **on** | off |  |
| Show the countdown | `show_timer` | on, off; **on** | on |  |
| Show the interactions | `show_interactions` | on, off; **on** | on |  |
| Interactions from the top | `interactions_top_down` | on, off; **on** | off | Off as on the console: the list begins at the bottom. |
| All groups in the inventory | `inventory_all_groups` | on, off; **on** | off | The quick inventory shows the items of every group. |
| Show the crosshair | `show_crosshair` | on, off; **on** | on |  |
| Show the scope | `show_scope` | on, off; **on** | on |  |
| HUD in gadget views | `persistent_hud` | on, off; **off** | off | The life bar, stealth meter and messages stay there. |
| Letterbox in cinematics | `letterbox_cinematics` | on, off; **on** | on | The black bars above and below the game's own scenes. |
| **Menus** | | | | |
| Menu at Mission Failed | `mission_failed_menu` | on, off; **on** | off | Load the last save, load a game, restart the mission or quit. |
| Pause opens new data | `data_stick_view` | on, off; **on** | off | After a data stick the pause menu opens on what it brought. |
| Videos in the idle menu | `menu_idle_videos` | on, off; **on** | on |  |
| **Sound** | | | | |
| Sound before the alert music | `alert_sound` | on, off; **on** | on |  |

Left out of the mod, because the disc lacks what they need: its extra missions, suits, crosshairs, icons and PlayStation 2 HUD.

### Keyboard and mouse

| Action | Keys |
|---|---|
| Move | W A S D, arrows |
| Walk faster / slower, five speeds | Wheel up / down |
| Look | Mouse, I K J L |
| Jump; scope while aiming | Space, left Shift |
| Crouch | C, left Ctrl |
| Interact | E, Enter |
| Draw or holster the weapon | F, middle button |
| Fire, use the gadget | Left button |
| Second fire | Right button |
| Reload | R |
| Back to the wall | Q |
| Rate of fire | V |
| Quick inventory: hold, then move keys or wheel | Tab, G |
| Night vision | 1, N |
| Thermal vision, once Sam has it | 2, T |
| Reset the camera; hold for the binoculars | Z |
| Previous / next gadget | 4 / 5 |
| Whistle | H |
| Scope on / off | X |
| Show or hide the HUD | F2 |
| Camera stands still | not set |
| Pause | Esc, P |
| Controller picture | F1 |
| Texture replacement on / off | not set |

- **Changing keys** - The KEYS row in the RECOMP tab, or the CONTROLS page of the F10 panel: two keys for each action. Enter or a click, then the new key; Delete or the right button clears one. One key given to two actions does both.
- **Mouse settings** - MOUSE, VERTICAL, AIM and SCOPE SENSITIVITY, INVERT MOUSE and INVERT MOUSE X.
- **Gadgets** - Keypads take the digits or the number pad; Backspace, Delete or Num * for `*`, Num . for `#`. Lock picks: W up-left, A down-left, S down-right, D up-right. Thrown cameras: mouse to look, wheel or W / S to zoom. Esc leaves them.
- **Menus** - Point and click, right button to go back, wheel to move up and down. Or arrows, W A S D, Enter or Space to accept, Esc or Backspace to go back, Q to delete, R to create, P to resume. Profile names can be typed. The lists of goals, notes and data, and the brightness, contrast and position pages, work by keys only.

## Building

Needs Visual Studio 2022 with Desktop development with C++, the C++ Clang tools and the C++ CMake tools. Put your disc image in `assets` as `SplinterCell.iso`, with its `default.xbe` beside it (`tools\xiso.py` can take it out), and run `tools\build.bat`. The program is written to `out\build\release`. `release.bat v0.2.1` packs it into a zip, without any game code.

`src\game\shader_list.inc` lists how the game was seen to draw, as settings and hashes without any of its shaders, so that they are built from your own disc image while the game starts and not in the middle of play. `vertex_programs.inc` beside it says which of its vertex programs the game was seen to use; these are made at the start too.

## Status

Checked with scripted input: all 24 maps start and draw on Direct3D 12. Logos and intro movie, main menu, new profile, profile kept after a restart, briefing, the first cutscene, saving a checkpoint and loading it back into play. Moving, aiming, firing, pause menu, night and thermal vision, mouse look, widescreen at 1280x720, and Recomp Settings. The RECOMP tab from the main menu and the pause menu: resolution and widescreen changed in play. Widescreen against 4:3: HUD, messages, pause menu with its inventory films, rifle aiming, scope, sticky and diversion cameras, optic cable, laser microphone, lock pick, keypad, retinal scanner, mission failed, night and thermal vision. QUIT GAME from the main menu, in a level and after loading a checkpoint: YES, NO, B and START. Mission videos: held A, short presses, START, both settings, and one hold through two videos in a row. The level clock runs at real speed. Direct3D 11 and Vulkan match Direct3D 12 in one level. The kept checkpoint: after answering NO to the game's question and after ending the program, replaced by a later one, loaded from the main menu and after mission failed, slots still loading, and deleted with its profile. With the arguments and folder RecompLauncher gives it: building the code, starting the build again when it is done, four wrong copies refused, settings read from its file, a checkpoint loaded from an image laid out like a full disc dump, and QUIT GAME.

The graphics settings and the PC controls, all by scripted input: every setting on at once with Direct3D 12, Direct3D 11 and Vulkan, and the defaults against the version before them, pixel for pixel the same on Direct3D 11 and Vulkan. The field of view at 45 to 140 in the first area of 16 levels. Every key, the mouse in the menus, changed keys, prompts, keypad, lock pick, thrown camera, scope and optic cable.

The additions from Enhanced SC: each area in short scripted runs with the situation set up by a test tool, and all 24 levels started in a build with all of them together. Not played by hand, and no mission from start to finish. Corrections were merged after that, and the final build was compiled but not tested again.

Not checked yet: a real keyboard and mouse, the menus' pointer in fullscreen, finishing a level and moving on to the next, a full playthrough, a real controller, sound by ear, fullscreen and borderless, frame rate on an otherwise idle PC, RecompLauncher itself, Linux through Proton. The reverb of the original is missing. Xbox Live does not work, so DOWNLOAD LEVELS is left out of the main menu.

## Testing tools

- `tools\test.sh <name> <seconds,...> [level] [input script]` runs a separate copy and saves pictures to `analysis\`. See the notes at its top.
- `tools\scripts` holds the input scripts for it, for example `tools/test.sh quit 6,11,16 "" tools/scripts/quit-main.txt`.
- `tools\shader_list.sh` records the kinds of draw the game makes, for the two lists in `src\game`. The notes at its top list the options.
- `tools\sweep.sh` starts the levels, `tools\save_test.py` saves a checkpoint, `tools\panel_test.py` pictures Recomp Settings, `tools\clock.py` measures the level clock, `tools\turn.py` reads the view's angles.
- `SC_SCRIPT_TEST=1` tries the hooks into the game's scripts (`src\game\script.h`) in a level and logs OK or FAILED for each part, `SC_SCRIPT_DO` reads and changes things in the scripts at given times, `SC_SCRIPT_DUMP` logs the code of a script function, `SC_SCRIPT_STATS=1` counts the calls. See `src\game\script_test.cpp`.
- `SC_LEVEL=1_1_0Tbilisi` in the environment starts in that map. There is no profile then, so saving a checkpoint fails.

## Credits

- [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp), the recompiler and runtime this is built on.
- [SCDA-XBERecomp](https://github.com/TGP482/SCDA-XBERecomp) by TGP482 and Joshhhuaaa, the Double Agent recompilation that the PC controls, field of view, shadow, ambient occlusion and shader model settings come from. MIT, see [LICENSE](LICENSE).
- [Enhanced SC](https://github.com/Joshhhuaaa/EnhancedSC) by Joshhhuaaa, the mod for the PC version that the ENHANCED page and fixes to the game's scripts come from. MIT, see [LICENSE](LICENSE).
- The libraries the SDK uses are listed in [sdk/THIRD_PARTY.txt](sdk/THIRD_PARTY.txt).

## Licence

MIT, see [LICENSE](LICENSE). The SDK in `sdk/` has its own, [sdk/LICENSE](sdk/LICENSE). None of this covers the game, which belongs to its owners.
