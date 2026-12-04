# Strife 360

Strife: Quest for the Sigil on an RGH, JTAG or Bad Avatar Xbox 360, from
[Crispy Doom](https://github.com/fabiangreffrath/crispy-doom) 7.2's Strife, built with
[xsdk](https://github.com/xenosworks/xsdk) and [SDL-xenon](https://github.com/xenosworks/SDL-xenon): true widescreen,
double resolution (640x400), an uncapped frame rate and Crispy's other options, on the 360 controller.

It's Hexen 360 0.1's port, the same Xbox 360 layer and the same changes, on Strife's code: the controller with
remappable buttons, the 360 Settings and Button Layout pages, vibration, the console's keyboard for naming
your character, the Guide pausing the game, the map on the controller, the developer cheat menu, the INFO controls
page, the version on the title screen and the WAD read into memory. Strife's own commands (objectives, inventory,
keys, health) are on the controller too, the right stick looks up and down as far as it's pushed, and the Veteran
Edition soundtrack can play in place of the OPL's music.

You need your own `strife1.wad` from Strife 1.2 to 1.31 (28,377,364 bytes; the GOG and Steam Veteran Edition's is
right) and `voices.wad` for the spoken dialogue. Neither is included. Veteran Edition's `SVE.wad` isn't used.

For the Veteran Edition soundtrack, put Veteran Edition's `strife-music.cfg` and its `music` folder (23 `.ogg` files,
47 MB) beside `strife.xex` too; GOG's and Steam's copies have both. Without them the music is the OPL's, as Strife
sounded on a Sound Blaster.

## Building (WSL Debian)

With xsdk built at `~/xsdk` and SDL-xenon built at `~/SDL-xenon/build-xsdk` (as for Heretic 360 and Hexen 360), from
this folder:

```
./build.sh
```

That makes `build/strife.xex`.

## Installing

Put `strife.xex`, `NOTICES.md`, `strife1.wad` and `voices.wad` in one folder on the console, such as
`Hdd1:\Homebrew\Strife\`, and launch `strife.xex` from Aurora's file browser. `Send to 360.bat` and
`Send WADs to 360.bat` beside the project do that over FTP (the soundtrack too, if `Game Data` has it). The settings (`strife.cfg`, `crispy-strife.cfg`), the
saves and the log, `strife.log`, are written beside it.

## Controls

| In the game | | In the menus and conversations | |
|---|---|---|---|
| Left stick | move and strafe | Left stick or D-pad | choose; left / right change an option |
| Right stick | turn and look up or down | A | select (yes, on a question) |
| RT | fire | B | back (no, on a question) |
| LT | use (doors, switches, talking) | Start | open the menu |
| A | jump | **On the map** | |
| B (hold) | objectives | LB / RB | zoom out / in |
| X | use the chosen item | Right stick click | follow the player, or not |
| Y (hold) | quick inventory | | |
| LB | previous weapon | | |
| RB | next weapon; held, the weapon wheel | | |
| D-pad left / right | choose an item | | |
| D-pad up | use health | | |
| D-pad down | keys (again for the next page) | | |
| Left stick click | walk (or run, with always run off) | | |
| Right stick click | centre the view | | |
| Back | map | | |
| Start | menu | | |

Strife's objectives, inventory, keys, health, drop, quick save and quick load, and the map's zoom and follow, are keys
on a PC; the controller presses those keys (`xenon/i_joystick.c`), so they work as Strife's own code has them.

**Options > 360 Settings > Button Layout** gives any button but Start another action (left / right or A to
change one, and Reset to Defaults), or set them in `crispy-strife.cfg` as `joystick_button_<button> "<action>"`, the
buttons being `a b x y lb rb lt rt back lstick rstick dpad_up dpad_down dpad_left dpad_right` and the actions `none
fire use jump speed prevweapon nextweapon invleft invright useitem usehealth dropitem objectives inventory keys center
map menu quicksave quickload recall itemcount weaponwheel quickinventory objectivelog` (`recall` shows the last message
again, `itemcount` how many of the chosen item you have, `inventory` Strife's own inventory popup). Dropping an item,
quick save and load, recall, item count, Strife's inventory popup and the objective log aren't on a button as the game
starts.

**The weapon wheel:** hold RB and Strife's eight weapons ring the screen, the one in your hand green, those you haven't
found dark; point the right stick at one and let go of RB to take it (the crossbow's, grenade launcher's and Mauler's
other kinds as pressing the weapon's number twice does on a PC). Tapped, RB is the next weapon, as before.

**The quick inventory:** hold Y and everything you carry shows, eight to a row, with how many of each, the chosen
item under Strife's cursor and its name below; the D-pad or the left stick chooses, A uses it. Let go of Y and the item
stays chosen for X.

**The objective log:** Options > Objective Log (or a button given `objectivelog`) shows every objective the game has
given you, the current one first, left and right going through them. It's kept with your save.

**Options > 360 Settings** also sets:

- **Controller:** the turn and look speeds, the sticks' dead zone, **invert Y axis**, **always run** (on as the game
  starts; click the left stick to walk) and **vibration**, Off, Light, Normal or Strong (each weapon kicks as hard as
  it hits, getting hurt shakes harder the harder the hit, picking things up buzzes, and a heartbeat pulses while your
  health is 25 or less, faster at 10 or less).
- **Display:** **brightness** (Crispy's 18 levels, -4 to 4; 0 is the original's), **picture size**, 80% to 100%
  of the screen, for a TV that cuts off the picture's edges, and **scaling**, how Strife's 400 (or 200) lines go onto
  the screen's 720:
  - **Sharp** (as the game starts): each pixel crisp and the same size, blended only across its last screen pixel
    (`xenon/sharp.frag`, sharp bilinear);
  - **Smooth:** filtered, soft;
  - **Pixel:** point sampled, crisp but some rows of pixels a screen line taller than others;
  - **CRT:** scanlines, each of Strife's lines brightest in its middle and a bright colour's wider, as a monitor's
    beam (`xenon/crt.frag`); best with Crispness' High Resolution off, its 200 lines each 3.6 of the screen's 720.

  Crispness' Smooth Pixel Scaling is the same setting: turned on there it's Smooth, off Pixel.

  **True color** (on as the game starts): Strife is drawn in 32-bit colour, as Crispy Doom's true-color build draws
  it: with Crispness' smooth lighting, light fades over 256 levels in place of COLORMAP's 32, so dark rooms don't
  band, and translucency is blended, not looked up in a table. The palette's flashes (red when hurt, yellow when
  picking things up, green in nukage) are drawn over the picture by the GPU. Off, Strife's own palette's colours and
  32 light levels come back (still drawn in 32-bit colour).
- **Music and Game:** **music**, Veteran Edition or Sound Blaster (heard at once; Sound Blaster without the
  soundtrack beside the `.xex`); **autosave on new map** (on as the game starts: each time you go to another map the
  game is saved to your character's slot, as Save Game would); **auto use health**, Strife's own (F5 on a PC: med kits and
  med patches are used whenever a hit leaves you under 50 health), kept with your character, so only in a game.

Crispy's options are under **Options > Crispness**, as on a PC; LB / RB turn its pages.

The right stick looks up and down as far as it's pushed, at the Look Speed set, through Crispy's mouse look. Strife
pulls the view level whenever you run; with always run on, that would stop you ever looking up or down, so it only
happens while you hold the run button with always run off (Crispness' "Run" Centers View still turns it off).

On the save and load screens, **Y** deletes the highlighted character's save (A to confirm).

On the map, LB / RB zoom, the right stick's click follows the player or not, and with following off the left stick
scrolls the map.

Naming your character (New Game asks, as Strife does) opens the console's own keyboard, with `PLAYER <slot>` in it to
start with. If it can't open (with no profile signed in, it may not), A takes the name shown. Opening the Guide during
a level opens the game's menu, which pauses the game.

The main menu's **Read This!** shows these controls on a picture of the controller, in place of Strife's three PC
keyboard pages.

### Developer cheat menu

Hold **LB + RB + Back** for about a second during a level. The game pauses and a small menu opens over it. Each item
types its cheat into Strife's own cheat code, so it does just what typing it on a PC does, with the same message.

| Cheat | Same as typing |
|---|---|
| God Mode (on / off) | `omnipotent` |
| All Weapons and Ammo | `boomstix` |
| Keys (again for more) | `jimmy`: the first keys, then all, then none |
| Health Items | `pumpuph` |
| Stamina and Accuracy | `pumpups` |
| No Clipping (on / off) | `elvis` |
| Kill Every Monster (on / off) | `stonecold` |
| Frame-Rate Counter (on / off) | `showfps` (Crispy's) |

D-pad or left stick chooses, A selects, B closes. It isn't in the main menu or the options.

## What this version does and doesn't do yet

- **Does:** Strife with Crispy's options; Strife's own graphical startup (the peasant and the laser); sound effects
  and voices; music, as Strife sounded on a Sound Blaster (AdLib OPL, emulated by Nuked OPL3); the controller, in
  the game, the menus and conversations; the 360 Settings and Button Layout pages; the Veteran Edition soundtrack;
  analog looking; autosave; vibration; the map on
  the controller; the console's keyboard for names; settings and saves; the developer cheat menu; the INFO controls
  page.
- **Not yet:** an icon for Aurora (xsdk's `.xex` packer can't put one in yet).
- **Not yet run on a console:** 0.3's soundtrack, looking, autosave, deleting saves, heartbeat and new actions were
  compiled on a PC to check them; the first xsdk build is in WSL.

## Layout

- `src/` is Crispy Doom 7.2's code, the files Strife needs: Hexen 360's shared files, Strife's (`src/strife/`) and
  the Dehacked code Strife uses (`deh_io.c`, `deh_main.c`, `deh_mapping.c`, `deh_text.c`), and `i_truecolor.c`,
  Crispy's blending for true colour (its pixels' bytes in the 360's big-endian order).
- `opl/` is Crispy Doom's OPL library, for the music.
- `third_party/stb_vorbis.c` is Sean Barrett's Ogg Vorbis decoder (v1.25, public domain or MIT), unchanged.
- `art/` holds the controller picture for the INFO page (`360_controller.svg`, CC BY-SA 3.0; its credit is in
  `art/README.md`); `tools/make_controls_art.py` turns it into `src/strife/info360_art.h` in Strife's palette.
- `xenon/` is the Xbox 360's side, Hexen 360's, with the Scaling setting's shaders (`blit.frag` for Pixel and Smooth,
  `sharp.frag`, `crt.frag`), chosen in `i_video.c`: video, controller, sound, the console's keyboard and Guide, timer,
  system, start, headers that replace Crispy Doom's SDL2 ones, and stubs for what's left out (`stubs.c`).

### What changed in Crispy Doom's code

All under the `STRIFE360` define.

- The shared files (`src/*.c`, `opl/`) have Hexen 360's changes (settings beside the `.xex`, the WAD read into
  memory, music in memory, SDL3's names); `src/m_controls.c` keeps Strife's centre-view key for the controller; and
  `src/m_misc.c`'s `M_rename` copies a file in place of renaming it (the console's rename doesn't move it).
- `src/strife/m_menu.c`: an empty slot is named `PLAYER <slot>` and the console's keyboard names characters and
  saves; Enter and Escape on a name are `M_SaveStringAccept` and `M_SaveStringCancel`, for the keyboard too.
- `src/strife/m_menu.c`: Options' mouse page is the 360 Settings page, which leads to Button Layout (both drawn as
  Crispness' pages are); LB / RB turn Crispness' pages; Read This! is the controls page; Y deletes a save
  (`M_S360AskDelete`); `M_S360AutoSave` saves to your character's slot.
- `src/strife/g_game.c`: the right stick's look as far as it's pushed (`cmd->lookdir`), not at the look keys' one
  speed; running doesn't centre the view while always run is on; autosave after each map change (`G_DoWorldDone`).
- `src/strife/s_sound.c`: `S_RestartMusic`, for changing the music between the OPL and the soundtrack.
- `src/strife/p_user.c`: the low-health heartbeat (`S360_Heartbeat`, `strife360.c`).
- `src/strife/strife360.c` (new): what the Xbox 360 layer asks of the game (whether a menu or conversation is up,
  opening the menu when the Guide opens), the developer cheat menu, the weapon wheel, the quick inventory, the
  objective log, the INFO controls page and the title screen's version; `strife360.h` declares them, and
  `info360_art.h` is the controller picture. `g_game.c` sends the wheel's weapon (as its number key) and the quick
  inventory's use; `d_main.c` gives them events and draws them.
- `src/strife/d_main.c`: the cheat menu takes events first and draws last; the PAUSE graphic hides under it; the
  version on the title screen.
- `src/strife/am_map.c`: the left stick scrolls the map when it isn't following the player.
- `src/strife/p_inter.c`, `src/strife/p_pspr.c`: vibration when hurt, picking up (wherever the screen flashes for
  it) and firing (by weapon).
- `xenon/i_joystick.c`: Strife's layout and actions, and Strife's keys pressed for its own commands.
- `xenon/i_sound.c`: Strife's sound lumps are `DS<name>`; its voices, from `voices.wad`, are named by their lumps;
  each song plays from the music pack if it has it, on the OPL otherwise.
- `xenon/i_musicpack.c` (new): the Veteran Edition soundtrack: `strife-music.cfg` read at startup and every `.ogg`
  read into memory by a loader thread (47 MB; a song asked for first is read first), each song found by its lump's
  SHA1 and decoded on the mixer's thread by stb_vorbis
  (`third_party/stb_vorbis.c`, built by `xenon/i_vorbis.c`), resampled from 44.1 to 48 kHz.

## Changes

- **0.6.2:** the weapon wheel shows each weapon's sprite (as it lies on the ground) in place of its name: dark
  until found, boxed in green for the one in hand and in gold for the one the stick points at, its name in the
  middle. The dagger, never picked up, uses the player's dagger hand at half size; the Sigil follows its pieces.
  4:3 screens fill the screen, as in Hexen 360 0.2: a CRT at 480p, or any screen the dashboard calls normal rather
  than widescreen, gets the console's own 640x480 display, and match screen (the default aspect ratio) draws a 4:3
  picture there. Before, the 16:9 frame was letterboxed there, the 4:3 picture boxed in by black bars on every side.
- **0.6.1:** the weapon wheel and the quick inventory reach an older settings file: `crispy-strife.cfg` keeps each
  button's action, so RB and Y stayed "nextweapon" and "inventory" from before 0.6. Buttons still at those old defaults
  are moved to the new ones once (`joystick_layout_version`); a button you chose an action for keeps it.
- **0.6:** the weapon wheel (RB held), the quick inventory (Y held), the objective log (Options, kept with the save
  as `objlog` in its folder), and Vibration's Light, Normal and Strong.
- **0.5.2:** the cheat menu and the INFO controls page work with true colour: they darkened the picture behind
  them through COLORMAP, reading each pixel as a palette index, which a 32-bit colour isn't (the game crashed as the
  cheat menu opened); they now scale the colours towards black, and the controller picture's indexes are turned into
  colours.
- **0.5.1:** translucent things and effects no longer come out blue with true colour: Crispy's blending
  (`src/i_truecolor.c`) read a pixel's bytes in the PC's order; on the big-endian 360 it now reads them in its own.
- **0.5:** true-color rendering (`CRISPY_TRUECOLOR`, `xenon/config.h`): the frame drawn in 32-bit colour and
  uploaded as it is, the palette's flashes a tint the shaders blend in; True Color in 360 Settings.
- **0.4:** the Scaling setting (Options > 360 Settings): Sharp, Smooth, Pixel or CRT, in shaders of their own on the
  GPU (`xenon/sharp.frag`, `xenon/crt.frag`); Sharp as the game starts.
- **0.3.3:** files are never renamed on the console: `M_rename` always copies, as the console's rename reported
  success with 0.3.2 yet the save still had no map in it. Each copy, and each file a save or load copies between
  folders (`m_saves.c`'s `ToCurr` and `FromCurr`), is noted in the log.
- **0.3.2:** saves keep their map: the console's C library can't rename a file, and Strife saves through renames
  (the game written to `temp.dsg`, then renamed into the save's folder), so a save had no map in it and loading it
  started the level again. `M_rename` (`src/m_misc.c`) now copies the file when a rename fails. Saves made with
  0.3.1 or earlier have no map in them; save again with 0.3.2.
- **0.3.1:** the soundtrack's files are read into memory by a thread of their own from startup, so the game no
  longer stops (for up to 2.4 s) while a song's file is read from an idle hard drive; the heartbeat is strong enough
  to feel (55% / 70% for 120 ms, was 20% / 30% for 70 ms) and is noted in the log.
- **0.3:** the right stick looks up and down (as far as it's pushed; running no longer pulls the view level with
  always run on); the Veteran Edition soundtrack from its music pack, chosen in the new 360 Settings page (the
  Controller & Display page, renamed, with a Music and Game section); autosave on each new map; auto use health in
  the menu; deleting a save with Y; a low-health heartbeat on the controller; recall message and item count
  actions.
- **0.2:** the rest of Hexen 360's port: the Controller & Display and Button Layout pages, vibration, scrolling the
  map with the left stick, the developer cheat menu, the INFO controls page and the version on the title screen.
- **0.1.1:** builds with xsdk's C library (`abs`, `malloc` and `free` declared in `p_setup.c` and `p_extnodes.c`).
- **0.1:** first version: Crispy Doom 7.2's Strife on Hexen 360 0.1's Xbox 360 layer, with Strife's sounds and
  voices, its commands on the controller and the console's keyboard for naming your character.

## Licence

GPL 2 or later, as Crispy Doom and Chocolate Doom (`COPYING.md`). `NOTICES.md` has every notice a built `strife.xex`
carries (xsdk, SDL); it goes beside the `.xex` in a release. Strife's WADs are not covered. The controller picture
(`art/360_controller.svg`) is CC BY-SA 3.0, after Alphathon; see `art/README.md`.
