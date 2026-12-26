# The launcher and the first-start setup (ours; design, 2026-10-30)

Not original code: the rebuild's own front door, so a player installs,
starts and plays with no command lines (2026-10-30). The design
sketch's screens: `assets/launcher/` holds the art (with its prompts);
the mockups were handed over in the outbox (launcher-sketch).

## Where the code lives (BT-94, 2026-12-18)

The launcher's code is the setup kit's `rekit_launcher` module
(`extern/re-kit/launcher/`: `src/frontend/sdl`, `src/platform`,
`src/upgrades/update`, and RmlUi in the kit's `third_party/rmlui`); the
paths in these docs (`src/frontend/sdl/...`) are inside it. This repo
keeps what makes it the BattleTech launcher, and builds it with the kit's
`rekit_add_launcher(mw3launcher FAMILY ... CATALOG ... SOURCES ...)`:

- `assets/launcher/family.json`: the family's names and words (the
  program's file name, the launcher's name, its window title, its older
  name in the update words), its addresses (the owner, the counts' site,
  the self-update repos and file stems), its names on the player's disk
  (below), its name in the usage report and the counts (`report_name`; The
  report, below), the Setup's AppId, the variables' prefix (`MW3_`: the code reads
  `sdlfe::family::env("GAMES_DIR")`) and the catalog's sources and keys (Where the launcher looks, below).
- `src/upgrades/update/games.json`: the built-in catalog.
- `src/battletech_family.cpp`: the hooks (`frontend/sdl/family_games.h`):
  the games the code knows by place (the catalog's first six: their kit
  ids and the `MW3_<KEY>_BIN` names of their programs beside the
  launcher) and where each game's copies installed without the launcher
  are found (its Setups' AppIds, its older folder, its Mac bundle id).

**Names on the player's disk** (BT-177), never changed once a family has a
release: `own_folder` (the launcher's user folder, `<user data>/<name>/
<own_folder>`: BattleTech's is `MechWarrior 3`, the game's own, which the
launcher shares), `old_folder` (an earlier name of the family's folder,
moved from once: `MicroProse`; `""` for none), `root_record` (the file that
says where the games are installed) and `settings_file` (`mw3.cfg`). The
build stops on a family.json without one, and so does the program, at its
start: `the built-in family.json: <key>`, exit code 1. `saves_words`
(`pilots, saves`) is what its games keep of a player's, in the words about
an uninstall or an update. The
launcher tells the kit its family from them first thing
(`family::tell_kit`), so a second family's launcher looks for games, records
and settings in its own folders only.

The update logic the games share is one copy in the kit's core (BT-95):
the catalog reader (`rekit/catalog.h`), the releases list, the release tags
and file names, the JSON reader, `sums_line`, the HTTPS address check and
`swap_in`. The launcher's own judges (its self-update's and each game
card's) stay in the module, built on those. A broken releases list now reads
"Could not check for updates: the releases list is not JSON (<where>)".

The module names no game, except on MechWarrior 3's and Pirate's Moon's
older path (the find and notes screens) and the MW1 Remake's, which leave
it when b6 ends (BT-130). It finds them by the catalog's keys (`kMw3At`,
`kPmAt`, `kMw1At`; BT-177): a family without them has none of their
entries, options or folders. The build's names: `REKIT_LAUNCHER_VERSION`
(was `MW3_VERSION`), `REKIT_LAUNCHER_ASSETS_DIR` (`MW3_ASSETS_DIR`),
`REKIT_LAUNCHER_PACKAGE` (`MW3_PACKAGE_BUILD`). Two variables stay
literal, being contracts with other programs: `MW3_LAUNCHER_WATCHES` (set
for the games) and `MW3_RESTARTED_FROM` (the Setup's). A check run with
`MW3_CRASH_TEST` crashes at the crash report's install and prints the
box's words (`crash box: MechWarrior 3 crashed (...)`, the title family.json's
`box_title`) in place of the box. The shots
(`tools/launcher/shots.sh`, 104) and `tools/launcher/move_diff.sh` (each
file against its kit copy) checked the move.

## The flow

Since SETUP from any source (2026-10-31, docs/setup-sources.md and
games-layout.md): a plain `mw3` start goes straight into the game when an
install is found (mw3.cfg's, `<write dir>/install`, the finder's places),
with no launcher; with none, it opens the **find screen alone** (BACK is
QUIT there) and goes on into the game in the same window once one is
found or installed. The launcher below is its own program, `mw3launcher`
(the launcher split, 2026-11-01; The two programs, below):

1. SDL, the write dir, mw3.log (as now).
2. The window, made once and kept for the game: fullscreen at the desktop
   size, its 854x480 frame (16:9 since 2026-11-08: it opened 4:3)
   fitted as the menus are (sdl_fit), letterboxed on a 4:3 screen.
3. The install, quietly: mw3.cfg's `install=`, then the finder's places
   (`sdlfe::install_candidates`), each through `setup::check_install`.
   No message box any more: the setup screen replaces the Browse dialog.
4. **The launcher screen** (mockup 1). Entries:
   - **MechWarrior 3**: "Ready, official: data 1.2, program v1.1.0, <folder>"
     (each game's data version and its program's, sitting 5 of Pirate's Moon
     below). The label (2026-11-10: shown, never blocking) is
     "official" when the data is a release's (MW3 1.0, 1.2, or 1.0 with the
     patch's files; PM 1.0) and the program a release build (a bare vX.Y.Z
     tag, PM's pm-vX.Y.Z), else "modified (data, program)" naming which
     (`official_words`; breaks: any v tag taken as a release, the data always
     official: each caught), as "Ready, official: data 1.2,
     program v1.1.0, <folder>" (`versions_words`). Mods are not spoken of
     here (until 2026-11-10 a note "2 mods on" was): a game started from the
     launcher is the original, and mods are played from its MODS screen,
     each campaign with its own (mods-campaigns-plan.md). Or "Not found yet:
     click to find your game" (a click opens the find screen; v1.0,
     2026-11-02: only then, the launcher always opens on the games). A
     folder too long for the plate is
     shortened from the middle by its drawn width ("Ready, official: data 1.2, ...: "
     kept, more of the folder's end; `fit_middle`, text_fit.cpp): a long
     path ran past both sides on the reference PC (lead, 2026-10-31).
     `launcher_long_path_fits_the_button`.
   - **Pirate's Moon**: greyed, "Coming later", while `mw3pm` is not beside
     the launcher; with it, "Ready: <folder>" or "Not found yet: click to find
     your game" (below, Pirate's Moon).
   - **MechWarrior 1** (MW1 fork): when `mw1` is beside ours (below,
     MechWarrior 1), in place of the MechWarrior (1989) entry.
   - **MechWarrior (1989)**: without `mw1`, only when the MW1 port is found
     beside ours (below).
   - **Game files** (2026-11-02, after the rework): the find screen
     at any time, to repick or refresh the game's files (below), and
     **Quit** (for fullscreen; Escape too).
5. MechWarrior 3 chosen: the launcher's textures are freed and the start
   goes on exactly as today in the same window (mounts, data version,
   movies helper or import, `run()`), so the intro movie is the next
   thing seen.

## The find screen and the notes (v1.0, 2026-11-02)

Since launcher split b6 (2026-11-26) this screen, its checks and its notes are
the games' own: built into mw3 (and mw3pm) only, behind `MW3_GAME_FIND_SCREEN`,
until d1 replaces it with the kit's setup screen. mw3launcher reaches a game's
files only through its served `--setup`; for an older program (no `setup: 1`)
it takes mw3.cfg's `install=` / `pm_install=` unchecked, and its GAME FILES and
PLAY with no copy say to update the game (launcher-split.md, b6 piece 1). The
checks below run through `mw3 --launcher-shot F --launcher-screen S`.

**Anything can be picked (2026-11-24).** The pickers had a filter that showed
.bin and .iso first and hid the rest; they now show every file, and PICK A
FOLDER is beside the picker on the find screen, in the list of copies and in
the no-music dialog (the systems' pickers take files or folders, never both).
A file or a folder dropped on the window is taken as a pick on every screen
that asks for one (`dropped`). ADD FROM MY DISC takes a download too (.zip,
.7z, .rar, .tar): its disc image is unpacked into `<media>/setup-staging`,
read, and that folder removed (`disc_pick`). On a game's page a drop is
LOCATE's (BT-176): a release's file is installed into a folder asked for,
anything else linked; while LOCATE is grayed, linked only.

**NO MUSIC ADDED (2026-11-24, confirm 8).** A pick with no CD audio in it was
shown as an error. It is a question now: PLAY WITHOUT MUSIC (first), PICK
A FILE, PICK A FOLDER, BACK; what else the disc gave (sounds, movies) is kept
and said.

**BEFORE YOU PLAY is laid out by measure (2026-11-11, the playtest W3).**
The status line ("No disc in a drive. Pick its image ...") was drawn at a
fixed row and landed on the last lines of a long note (a long settings
folder in the music note; several notes at once). `Launcher::notes_layout`
measures the notes wrapped and takes the first of six forms at which they
and the status line end above the first button: 14 px at 470, 600 or 700
wide (the panel is the frame's whole width there), then 13, 12 and 11 px at
700. The status line goes under the notes; a line's room is kept for it
whenever ADD FROM MY DISC is there, so the notes do not change form when it
speaks. The buttons keep their places (the frame's bottom edge is just
under OK). Nothing is cut: if even the smallest form ran into the button
The log would say "into the buttons". A plate's second line is drawn 8
below its middle and its name 11 above (the art's rule along the bottom ran
through the letters of a 46-high plate; ADD FROM MY DISC is 52 high now),
and ADD FROM MY DISC's own is shorter ("A disc in a drive, or its image or
any file of the disc": the longer one was cut in the middle). The log has
"mw3: launcher: notes: N at size S and width W, the status line at y Y,
...". Test: `sdl_program_launcher_notes_fit_above_the_buttons`, three
cases under a long folder: no movies, no music and an empty soundsH.zbd
(two notes, 14 px); the same with two operations' missions gone (three
notes, 12 px); Pirate's Moon's own notes, its empty soundsH.zbd and no
music (13 px). `--launcher-screen pmnotes` and `pmdisc` (ours, for shots)
draw Pirate's Moon's notes as its start shows them. Break: the first form
alone with the status line at its old row says "into the buttons".

Reached by choosing a game without its files (none found at the start, or
mw3.cfg's gone), or alone on a plain mw3 start with none. At the top, in
the launcher's text, `kFindWords`: "MechWarrior 3 needs your own copy of the
game. Show us your disc, a disc image or download (.iso, .cue, .zip), or a
folder where it's installed. We copy what the game needs into your user
folder; your disc and any installed copy are left untouched."

| plate | shown | what it does |
| --- | --- | --- |
| Find the game | always (one option, 2026-11-02) | the finder (mw3.cfg's, the installer's places, a folder dropped beside the program) and a disc in a drive (`find_discs`) first. Only `<write dir>/install` (SETUP's own copy) or mw3.cfg's is used at once; anything else found is offered, never taken (2026-11-21: the player always chooses): "USE THESE GAME FILES?", one plate naming the find (clicking it opens the picker for other files), its summary, INSTALL / BACK. From GAME FILES the copy in use is no answer: the picker opens, "In use: ...". Choosing again without the launcher: Shift held while the game starts (`held_keys.h`: Windows' key state, the Mac's event flags, X11's keymap; a Wayland-only session has no answer, so `mw3 --setup` there) opens this screen with "In use: ... FIND THE GAME to choose other files, or PLAY to go on", PLAY in QUIT's place. Pirate's Moon the same (2026-11-21): a copy the search finds (not PM's own `<its settings>/install`) is offered on PIRATE'S MOON's click and copied into its settings folder's install; LauncherOptions::pm is mw3pm's own start (on the `pm` branch), the screen as Pirate's Moon's, its choice saved as its own mw3.cfg's install=. With neither, "Not found on this computer or in a disc drive. Pick it: a disc image, a download, or Mech3.exe." and one file picker opens (.iso .cue .bin .zip .7z .rar .., Mech3.exe, any file). `pick_source`: an image or archive is the source; any other file stands for its folder (Mech3.exe or any file of an installed copy, zbd\\ and video\\ up one; a disc's folder), a .bin for its .cue. Then `source::map_source` on the worker ("LOOKING AT YOUR GAME", its bar, CANCEL): anything found (an installed copy on disk too, since 2026-11-21: copied in, so the original may be deleted; only `<write dir>/install` itself is used where it is) INSTALL / BACK under its summary and `setup::install_from_source` into `<write dir>/install`, a cue's music into `<write dir>/music`. SDL3 has no file-or-folder dialog on the three systems (none on the Mac's panel either through SDL 3.4), so a folder is picked by one of its files |
| Back | always | the games (QUIT on a plain mw3 start) |

Once found or installed the game starts at once (`use_install`, `play`).
When the install lacks the movies (a CD-type install leaves them on the
disc: an empty video folder; dev 2's PC check) or the music, or its data is
of an unknown version, the notes come first ("BEFORE YOU PLAY", one OK that
starts the game; Escape as OK). They say what is missing (launcher_notes:
"Your install has no movies (they stayed on the CD) and no music ...").

| plate | shown | what it does |
| --- | --- | --- |
| Add from my disc | the notes (and GAME FILES' screen), when the movies or the music are missing | a disc in a drive first; else "No disc in a drive ..." and one picker (its image, or any file of the disc for its folder: `pick_source`); `setup::add_from_disc` on the worker ("ADDING FROM YOUR DISC"): the disc's VIDEO\*.AVI into `<write dir>/video` (`add_movies`, from a drive, the disc's folder, an .iso or a .cue's data track), the music from a .cue only (`add_music`; from a drive, a folder or an .iso it says the music needs a .cue). Back to the notes with what was added |

The game finds movies in the write dir before the install's (zutl::find),
so the Indeo helper plays the added AVIs on Windows. Elsewhere the movies
are converted in the launcher (a first start, 2026-11-02, sat 44 s on
"Starting MechWarrior 3..." while mw3 did it with only a status line): before
the game starts, and right after ADD FROM MY DISC, any AVI of the install or
the write dir without its .fmv goes through mw3import on the work screen
("CONVERTING THE MOVIES", "Converting the movies (K of N)", the movie's name,
CANCEL; movie_import.h, its "progress K N name" lines). A cancel keeps the
ones done; mw3's own first-run import (`first_run_import`, its small progress
window) stays the fallback for a start without the launcher. None on Windows,
nor with --no-import (passed on to the game) or MW3_NO_IMPORT; MW3_IMPORTER
names a stand-in for the checks. `sdl_program_launcher_converts_the_movies_before_the_game`.

The file picker (very slow to open on macOS 26): SDL shows NSOpenPanel
as a sheet on the launcher's window, and the panel is another process that
answers through the main run loop, which the launcher's vsync frame loop
served once a frame. While a picker is up the launcher draws nothing and
waits in SDL_WaitEventTimeout (the run loop serving the panel at once). The
log times it: "the file picker asked for", "the picker took the focus N ms
after", "the picker answered (...) N ms after".

The picker's wait (measured 2026-11-10, playtest-1.1.0 item 2). The call that
opens the panel (`SDL_ShowOpenFileDialog`) blocks the main thread until the
system's panel service answers; the sheet is on screen 3 to 20 ms after it
returns. On the Mac, a fresh process each row, the panel cancelled by code:

| Start folder | First picker | Second, same process |
|---|---|---|
| none (the system's last one) | 967 ms | 528 ms |
| Downloads (26 items, 9.7 GB, two disc zips) | 945 ms | 530 ms |
| an empty folder | 967 ms | 520 ms |
| none, fullscreen window | 948 ms | 249 ms |

A plain NSOpenPanel without SDL gave the same (905 to 1009 ms, then 497 to
560 ms; the same for the Desktop and /Volumes). So the start folder and what
is in it make no difference, and the picker is opened without one, as before:
the system reopens the player's last folder. The 9.5 s once seen ("took the
focus 9531 ms after") was the system's panel service starting cold for the
app: in the system log the launcher's main thread waits 8.4 s on it while the
service sets up iCloud Drive, Finder extensions and the sidebar's volumes,
then the panel is blank for 5 s more while the service fills it. None of it
is ours to shorten, and it did not happen again once the service was warm.

What was ours: the ask and the blocking call were made in the click's own
step, before the screen with its "Pick it" line was drawn, so the launcher sat
frozen on the old screen. Now the ask waits one frame (`ask_pending_`): the
launcher draws the screen with "Opening the file picker..." in a box at the
bottom, presents it, then calls (`open_picker`). The log adds "the picker's
notice shown" and "the picker's call took N ms". For the checks
`MW3_LAUNCHER_PICKER=cancel` answers the ask as cancelled with no window and
`MW3_LAUNCHER_PICKER_SHOT` saves the frame on screen at the ask
(`sdl_program_launcher_says_the_picker_is_opening_before_it_asks`).

GAME FILES (on the game's page since 2026-11-24) opens the same screen with the install in use ("Using
MechWarrior 3 1.2 at <folder>. No music.") and, while it lacks movies or
music, ADD FROM MY DISC (back to this screen after). A new pick goes back
to the games, not into the game, its folder saved to mw3.cfg. A disc or
archive install into `<write dir>/install` is built in `install.new` and
swapped in only once complete (`swap_in_folder`: the old copy set aside as
`install.old`, removed after the rename, put back if it fails), so a cancel
or a failure leaves the old one working and no second copy stays. An installed
copy picked is copied in over the launcher's own earlier copy (
2026-11-21: once found, the original may be deleted). An older mw3.cfg
pointing at a copy elsewhere still works; re-picking moves it in.
`sdl_program_launcher_game_files_repicks`.

Keys and a pad (`nav`): the arrows, Tab or the d-pad step through the
plates (QUIT included), Enter, Space, A or Start press,
Escape, B or Back go back. MW3_LAUNCHER_NAV (checks) feeds them as a list. What the checks press for a
player (MW3_LAUNCHER_NAV, _MOUSE, _VPAD, _PRESS, _PICK, ...) is all in the
kit's `launcher_checks.inl`.

Gone in v1.0: the old Setup screen, "A folder instead", "Search
again", "Apply the 1.2 patch" (the patch is built in, patch12.h, so a 1.0
install needs nothing; the launcher's pick for its zip went with BT-194). The
installer has no "MechWarrior 3 (no
launcher)" shortcut any more; mw3.exe is still installed.

Each screen logs its plates ("mw3: launcher: screen find: FIND THE GAME,
BACK"), which the checks follow.

Each operation runs on a worker thread; its `Progress` (stage, fraction,
message) goes to the screen under a mutex: the bar, the stage and the
current file (mockup 3). Cancel makes the callback return false
(Mw3 dev's calls stop within a file and change nothing). The result's
`summary` is shown in a line at the top of the launcher, green or red
(mockup 4); `warnings` under it; `detail` only in mw3.log. The first
start's notes are the notes screen above.

File and folder pickers are SDL's (`SDL_ShowOpenFileDialog`,
`SDL_ShowOpenFolderDialog`, as `sdl_install.cpp` waits on them now),
filtered to .iso/.cue, .zip, or Mech3.exe.

## How it is drawn (RmlUi, 2026-11-24)

Until 1.4.1 the launcher painted an 854x480 16-bit canvas itself and the window
showed it enlarged. Now its screens are a document (RmlUi 6.3, `third_party/rmlui`,
MIT, vendored) drawn at the window's own pixels, so text and edges are sharp at any
size and a larger window shows the same layout larger.

- The layout is `assets/launcher/ui/launcher.rml` and `launcher.rcss` (HTML and
  CSS's relatives): every screen of the launcher in one document, shown by its
  name. A release needs both files beside the pictures and fonts.
- The launcher (`launcher.cpp`) keeps its logic, its button names and its log. Each
  frame it fills a `UiModel` (`launcher_ui.h`: the words, the status line, the
  panels and rows, the buttons by group) and the document shows it;
  `<x buttons="group">` is filled with that group's buttons. `LauncherUi`
  (`launcher_ui.cpp`) is the only code that knows RmlUi.
- Drawn through SDL_Renderer (its own render interface; no GPU API of its own),
  with FreeType, the one SDL3_ttf is built with, linked into the programs.
  `mw3` holds the launcher's setup screens, so it links both too.
- Lengths are dp: pixels on the 854x480 canvas, scaled by the window.
- Text that must fit (`<fit>`) goes smaller down to its least size, then is cut in
  the middle; the notes before playing measure themselves (`notes_*`).
- The stars scroll to the left; a hovered button lights its edge; no ripple.
  Every button is the same flat kind (the steel plate is gone).
- Drawn while the window's edge is dragged; the window has no least size.
- Sounds: with an install, the main menu's rollover and select sounds through zSnd
  from the install; without one, silent (no sounds of ours).
- Mouse, keyboard (arrows, Enter, Escape) and a pad's d-pad and A/B.
- Checks: `--launcher-shot` draws without a window (a software renderer);
  `MW3_LAUNCHER_SHOT_SIZE=1708x960` at that size; `MW3_LAUNCHER_MOUSE` plays mouse
  steps ("move 712,130;click 712,130;wheel -2;down 800,120;up 800,300").

### Messages and their room (2026-11-28)

No message runs under a button (Owen saw a launcher's red error drawn behind its buttons). Each message has an area
of its own; `model()` wraps it there (`wrap_lines`, which also breaks a folder wider than a line) and, past the
area's last line, cuts it with "…" (`clip_lines`), the whole message in the log once as
`cut to fit (<area>): <message>`. Text is measured 4% narrower than its area, so the lines drawn at any scale are
never more than counted.

| area | where | lines |
|---|---|---|
| top | the games' top line, right of BATTLETECH (a hovered card's tip too) | 3 |
| find words / find | the find screen's box (a kit game's own words; it grows past 3 lines) / the slot above the buttons | 6 (3 with ADD FROM MY DISC) / 2 |
| data | under the plates | 2 (1 with two plates: it moves under the second) |
| ask, ask words | an ask's status, then its question, in what is left above its buttons | by room |
| game page | grows up from BACK's row line | 3 (1 under WHAT'S NEW's box) |
| notes | under BEFORE YOU PLAY's notes, when the smallest size does not fit | what is left |
| update | the launcher update's answer | 2 |
| work, work part | the step / the file | 1 / 5 |

A game's ask for its needs (DOWNLOAD …?) puts its question under its title (it ran over it before).
Checks: `MW3_LAUNCHER_SHOT_STATUS` gives a shot's screen a message, `MW3_LAUNCHER_SHOT_WORDS` its words (an ask's
question); `--launcher-screen needs` is MechWarrior 1 Remake's ask for the other two.

## Pirate's Moon (2026-11-06)

`mw3pm` is found in the launcher's own folder (`own_dir`, as `mw3`: a bundle's
Contents/MacOS, the AppImage's usr/bin; `MW3_PM_BIN` for checks), the final
package's layout. It is a separate game: it gets `--install <folder>
--no-launcher`, `--write-dir` with its own folder as the launcher knows it
(`MW3_PM_WRITE_DIR`, a MY DATA FOLDER move, else the usual one or where its
pointer leads; until 2026-11-11 it got none and fell back to the usual folder,
a named one ignored), the window and sound choices, and `--ready-file`, never
MW3's install or write dir; its settings and saves are its own. Its folder is
`pm_install=` in the launcher's mw3.cfg, checked at start with `map_source`
(a Pirate's Moon install, in a plain folder). A click on the entry starts it,
or, with no folder yet, asks for one. GAME FILES acts on its page's game (until 2026-11-24 the game last clicked):
for Pirate's Moon the same folder picker, which also keeps MY DATA FOLDER, ADD
FROM MY DISC and SETUP out of it (later items). Installing from a disc and its
music (the image's track 2) are later too.

### Pirate's Moon as MechWarrior 3 (plan, 2026-11-09; toward the combined 1.1.0)

The launcher does for Pirate's Moon everything it does for
MechWarrior 3. the rules for all of it: open and easy (players may replace
the games' programs or data; no integrity or hash refusals, no automatic
repair: the launcher re-detects what is there, shows it, and explains plainly
only what truly cannot run); nothing it does touches a player's mods, pilots,
saves, settings or imported data; each game still starts on its own, and the
single-game packages stay. One sitting each, each with its tests:

1. **Found by itself.** `sdlfe::install_candidates` takes the game: Pirate's
   Moon's registry key (HKLM `SOFTWARE\MicroProse\MechWarrior 3 EP1\1.0`
   "Program", both views and the VirtualStore copies), its default and usual
   folders, and the same Wine, Proton and Lutris prefixes as MechWarrior 3's,
   plus the Mac's (CrossOver and Whisky bottles, both games). Each candidate
   through `map_source`, so neither game's folder is taken for the other's.
   The launcher looks when mw3.cfg's `pm_install=` is empty or no longer
   holds the game, and saves what it finds. Tests: a fake HOME with prefixes
   and bottles (each game found in its own, an MW3 folder never taken as
   PM's, the saved one first); Windows' registry part by the mingw build.
   **Done (2026-11-09):** `install_candidates(pirates_moon)`, `Launcher::find_pm`.
   MechWarrior 3's search is a superset of what it was (the bottles added).
2. **Installed from the disc or an image** (.iso, .cue/.bin, a zip or 7z of
   either) into the rebuild's own folder, as MW3's SETUP does, music from
   the image's track 2. `setup::install_from_source` taking a Pirate's Moon
   source (today refused: "Its support comes later"). Tests on game/pm-disc
   (the image), the result read by `map_source` as PM and played to its
   first frame by mw3pm.
   **Done (2026-11-09):** `install_from_disc(..., pirates_moon)` and
   `setup::install_from_source` taking a PM source: from the disc, its image,
   its cue (track 2 as `music/track02.wav`) or an archive of any of them; no
   1.0 checks and no patch (PM had one release, "1.0"), `zbd\reader.zbd` and
   `zbd\c1\readersa1.zbd` required, the disc's loose `MECH3.EXE` (beside the
   cabinet, not in it) copied in as `Mech3.exe` and staged from an archive
   too; an installed PM copy on disk copied in (2026-11-21). The folder it goes to
   is the launcher's choice (sitting 4: PM's own settings folder).
   `setup_install_pirates_moon_from_its_disc`: the cue and a zip of the image
   each give game/pm's files at their sizes, the exe and reader.zbd byte for
   byte, read back by `map_source` as PM; with `MW3_PM_BIN`, mw3pm plays the
   result to a frame. Breaks: the loose exe dropped, the game not passed,
   the exe not staged: each caught.
3. **Checks before the first game**, in plain words: missing files; an
   empty `zbd\soundsH.zbd` (the disc's copy put in Pirate's Moon's settings
   folder, never into the install); anything else that blocks a start.
   Tests: each case made in a copy, the words checked, the install untouched.
   **Done (2026-11-09):** `setup::check_install(dir, write_dir, true)` and
   `Launcher::start_pm`. What blocks was measured on copies of game/pm with
   one file gone, mw3pm run to its menu and into c1m1: only an empty or
   missing `zbd\reader.zbd` and a missing `Mech3Msg.dll` stop it starting
   (refused, in words, nothing started). Missing `interp.zbd`, `mechlib.zbd`
   or `motion.zbd` stop the missions ("Failed to Interpret: c1.gs -- Mission
   Load Aborted"), and an operation without its `gamez.zbd` or `reader.zbd`
   crashes on its load (MW3's mw3 too): notes naming them. An empty or
   missing `soundsH.zbd` only drops to soundsL's 11 kHz sounds: a note.
   A file in PM's settings folder counts (searched before the install). The
   notes show once on BEFORE YOU PLAY (their CRC kept as `pm_notes=` in
   mw3.cfg; new ones show again), then only in the log. `setup::add_pm_sounds`
   takes the disc's `zbd\soundsH.zbd` from its cabinet into PM's settings
   folder's `zbd\` (one already there kept), for sitting 4's ADD FROM MY
   DISC. The launcher finds PM's settings folder as mw3pm does
   (`data_folder_at_start(..., "Pirate's Moon")`; `MW3_PM_WRITE_DIR` for
   checks) and writes nothing there. Tests: `setup_pirates_moon_checks_before_a_start`
   (each case by links, the words, the disc's sounds added and the install's
   listing unchanged, a cancel), `sdl_program_launcher_checks_pirates_moon`
   (refused, notes once, then logged, a new note shown, the settings
   folder's sounds counted). Breaks: the Mech3Msg.dll check dropped, the
   settings folder not read, the notes always shown, operation 4 missed:
   each caught.
4. **GAME FILES for Pirate's Moon**: its folder, ADD FROM MY DISC (the
   music), SETUP, and MY DATA FOLDER where it applies, the same screens as
   MW3's acting on the game last clicked. Tests: each button through the
   screens on PM, MW3's files untouched.
   **Done (2026-11-09):** GAME FILES opens on the game last clicked
   (`files_pm_`), and PIRATE'S MOON with none found opens its find screen
   as MECHWARRIOR 3 does (it asked for a folder before). On PM every screen
   uses PM's own settings folder: "BattleTech/Pirate's Moon" beside MW3's
   usual one, as SDL_GetPrefPath makes it for mw3pm (a player's earlier
   "MicroProse/Pirate's Moon" moved across once, program.md, The family
   folder), or where its pointer leads.
   - FIND THE GAME searches as at the start (sitting 1, plus its own
     `install\`), then a disc in a drive, then the picker. A pick is
     installed into `<PM settings>\install`, its music into `music\`. An
     installed copy is copied in too (2026-11-21). MechWarrior 3 picked there is said
     ("This is MechWarrior 3, not Pirate's Moon: give it under MECHWARRIOR
     3's GAME FILES"), and PM picked in MW3's is said the other way
     (`game_words`).
   - ADD FROM MY DISC (`setup::add_pm_from_disc`) adds the music from a
     .cue and the soundsH.zbd (sitting 3), each only when missing.
   - MY DATA FOLDER moves PM's folder (its pointer in PM's usual one, a
     "Pirate's Moon Data" folder inside a drive's root), its install with
     it (`pm_install=` follows). MW3's folder and settings are untouched.
   - PM's notes before a start add MW3's no-music note.
   Checks: `MW3_LAUNCHER_FILES=pm` (GAME FILES on PM), `MW3_LAUNCHER_ADD`
   (ADD FROM MY DISC's pick), and `--launcher-pm` with `MW3_LAUNCHER_PICK`
   and none found (its find screen, the pick installed, then started).
   **MechWarrior 3 too (2026-11-10, lead):** the check is `setup::start_check(dir, write_dir, game)`, both games'.
   MW3's folders are c1-c4, c4b ("operation 4's second part") and t1 ("training"); measured on copies of
   game/mw3-1.2 the same two files stop it starting. MW3's PLAY (`Launcher::mw3_ready`) shows its new notes once
   (`mw3_notes=`), on the same screen as a first start's notes when there is one (`mw3_notes_seen`), and leaves a
   blocker to mw3, which says it in its own box as the original does ("Cannot read mech3Msg.dll from the game
   folder.", "No MechWarrior 3 install at ..."): a second refusal in the launcher added nothing. PM's launcher
   refuses (mw3pm's own line is less plain). `setup_mechwarrior3_checks_before_a_start`,
   `sdl_program_launcher_checks_mechwarrior3` (breaks: training left out, the notes always shown: caught).
5. **Versions**: each entry shows its game's data version and its program's
   version. Test: the launcher's text for both games.
   **Done (2026-11-09):** "Ready: data 1.2, program v1.1.0, <folder>", PM's
   the same. PM's data version is measured as mw3pm measures it, its 14 main
   files against the 1.0 disc's sizes and CRCs (branch pm's kPmFiles, copied
   into `check_pm`), a settings folder's file first: "1.0", "unknown" (shown
   "data unknown (a mod?)") or "incomplete". Each program's version comes
   from its file, never by running it: `mw3_version_tag` in mw3_main.cpp
   ("MW3-PROGRAM-VERSION:" and MW3_VERSION, kept by `used`, printed by
   --version), found by `program_version` reading the file (a tag across its
   1 MB chunks too, the launcher's own half-needle skipped). Running mw3.exe
   to ask would load its DLLs, and Windows shows a box for a missing one. A
   file without the tag (a script, an older build) shows no program
   version. mw3pm gets the tag once pm merges main (its --version line
   should print `mw3_version_tag + 20` as mw3's does). Tests:
   `sdl_program_launcher_shows_each_games_versions` (both lines, a tag
   across the chunk edge, an empty match skipped, a file without one never
   run, the real mw3's equal to its --version) and the data cases in
   `setup_pirates_moon_checks_before_a_start` (a changed file of the same
   size, a missing one). Breaks: the program left out, the data CRC not
   checked, the chunk edge lost, the empty tag taken: each caught.

## Installed anywhere (2026-11-06, a player's request)

Nothing keeps where the programs are. They find each other beside themselves;
mw3.cfg keeps only the games' folders (`install=`, `pm_install=`), in the write
dir, so a moved package carries on. `sdl_program_launcher_follows_a_moved_folder`;
a bundle's start from another folder and volume was run on the Mac. Windows has
the plain-letters limit below. macOS asks the first time a bundle reads a
removable or network volume (a game on an external disk): the launcher waits in
its read until the player answers, which looks like a slow start.

Windows: the folders a player picks may be on any drive, with spaces and
apostrophes. Letters outside ASCII are the limit (`program.md`, The data
folder): the code is UTF-8 throughout, but on Windows `fs::path` and `fopen` read
narrow strings in the ANSI code page and `fs::path::string()` writes them in it.
MY DATA FOLDER refuses such a name; the install has no such guard.

## The covers (2.5.0, 2026-12-17)

The main screen since 2.5.0 (it replaces the panels below, whose words and buttons it keeps): a top bar (the emblem,
BATTLETECH, the status, CHECK FOR UPDATES and QUIT), then one scrolling list. At its top, the banner shows one game: its
wide screenshot fading into its tag, series, title, description, its button and its gear. Since 2.5.1 (BT-107) those
rows are fixed heights from a fixed top, so the title and the buttons sit at the same place for every game. Since 2.5.2
(BT-110) the third row is the catalog's one-sentence `description` (two lines; while a game's files download, that
line instead), and the button is one word: PLAY, DOWNLOAD, SET UP when something it needs is missing (any of the
blocked card's three below: what is missing is in its tip and the log, never the header's status line), split with UPDATE when a newer
release waits. The versions, the status and the folder are on the game's page only. A long title shrinks, then is
cut. Checks: `MW3_LAUNCHER_SHOT_GAME=<key>` puts a game in a shot's banner and logs `header status: ...` and `banner line: ...` (that line,
else the description) and each line's, cover's and button's `box <selector>: <class> x,y,w,h`, after ` | ` the words
a `<fit>` drew (the tests' `banner_stays_still`, which also finds the gear's cog in the middle of its square by its
pixels, and `covers_hold_their_names`). Under it, YOUR LIBRARY: every game's square cover, five to a row,
the second row peeking in at 16:9. A cover (2.5.2, BT-110) is its picture, its name right under it, and its series on
the bottom edge under a thin rule, with no action word. The series is the catalog's `"series"` (revision 20; read
since 2.5.2, older launchers skip it; MECHWARRIOR, POWERHITS: BATTLETECH (the compilation's own name), MECHCOMMANDER), else its `"section"`; the
banner's series line is the same. Every cover is as tall as the tallest name needs: the names are laid out at the
window's real scale, then every cover takes the tallest one's height (`launcher_ui.cpp` `even_covers`), so a long
name grows them all and never leaves its card. A cover clicked shows its game in the banner; double-clicked, it presses that game's
button as the banner shows it (nothing when that button is off). Only the banner's game has buttons; MW3_LAUNCHER_PRESS
picks a game first when it names one not shown ("picked <key> for <name>" in the log). By keys or a pad, a cover pressed
shows its game and moves the focus to the banner's button, so pressing again plays it. The log's `card <name>: <label>`
line says each game's button whether it is in the banner or not, `, UPDATE` after it when it is split.

**The featured game.** The catalog's `"featured"` (read since 2.5.0; older launchers skip it): a list of
`{"key", "until"}`, the website's shape. The first entry whose game is shown and whose `until` (YYYY-MM-DD,
inclusive, the player's local date; no `until`, always) has not passed is featured: shown in the banner at start, its cover first with
a FEATURED tag, its banner tagged NEW RELEASE (an entry with an end date) or FEATURED (one without). None: the first game.
A bad list refuses the built-in catalog and is left out of a fetched one. Logs: `featured <key>`, `banner <key>`.
MW3_TODAY (checks) sets the date. The website reads `until` the same way (inclusive, its own date in US Eastern
time): keep the two together.

**The art.** Covers (384x384) and banners (960x356) are cut from real screenshots of the rebuilds, never generated:
`tools/package/launcher_art.py` reads `catalog/art-sources.json` (each screenshot's repo, commit, path and SHA-256; a
shot taken for the launcher also its release tag and how), refuses any screenshot without them, copies each unchanged
to `catalog/art/shot_<game>_<name>`, crops and scales the cover and banner, and writes `catalog/art/PROVENANCE.json`.
A game's `cover`, `banner` and `screenshots` (with their sums) are in the catalog. Its `badge` (and `heading_badge`,
`card`) stays as it was, with its file in `catalog/art`: launchers before 2.5.0 draw it and look the same on revision
19 as before (checked with 2.4.3). 2.5.0 never fetches or draws a badge; a game with no cover gets a plain one with its
name (the launcher tests' `never_asks_for_a_badge`), and its package carries only covers and banners
(`check_catalog.py`). The banner's fade is
`fade.png`, a drawn alpha ramp the stylesheet tints.

## The panels (2026-11-24)

The main screen as a list, the download page's look (owenmorgan.com/battletech;
the mockup "BattleTech launcher: scrolling list", left board, picked on
2026-11-23): one panel a game, top to bottom MECHWARRIOR 3, PIRATE'S MOON,
MECHWARRIOR 1: REVERSE ENGINEERED, MECHWARRIOR 1 REMAKE, THE CRESCENT HAWK'S
INCEPTION. Inception is one panel until its remake has a release (or is
installed); then INCEPTION REMAKE gets its own and the first panel is the
original. MW1's first panel names MechWarrior 1 Rebuild (mech1-re) by its full
name, its blurb without the port it began from (2026-11-25: the game is no longer
that port; mech1-re credits it). The cards' tabs are gone (an old `tab_<card>=` in mw3.cfg is ignored).

- A panel (752x100 on the 854x480 canvas): the badge (76) at the left, dimmed
  while the game is not out; the name (the lettering, 20); then three small
  lines in the second font (`font_body.ttf`, Saira Condensed Medium, 12): the
  status's first line in amber (its second joined with " · " when both fit),
  the rest of the status, then a short line about the game only when it fits
  whole (2026-11-24: "there's no way to read the full description"; a status
  of three lines leaves no room, and it is left out). Its button at the right,
  upright in the middle: PLAY (split with its UPDATE when one is ready),
  DOWNLOAD, COMING SOON, with its gear to the left (A game's page). The panel whose button is
  hot (mouse, keys, pad) gets an amber, doubled edge.
- Inception has a badge (`badge_inception.png`, the hawk; README there).
- The list scrolls between the header and the bottom row (y 80 to 418): about
  three panels show. The mouse wheel scrolls (80 px a notch, smoothly; a
  trackpad's parts of one too); the scrollbar at the list's right (an amber thumb on a dark track)
  drags, and a click on its track pages. The keys and the pad scroll a focused
  panel's button into the list. A shade at the list's top and bottom shows more
  is there. Buttons are hit only inside the list.
- The log names each panel's button by its game, then the bottom row
  (UPDATE ALL (N) in CHECK FOR UPDATES' place when updates are known):
  "screen main: MECHWARRIOR 3, MECHWARRIOR 3 SETTINGS,
  PIRATE'S MOON, PIRATE'S MOON SETTINGS, ..., CHECK FOR UPDATES, QUIT" (a gear is "<GAME> SETTINGS"). `MW3_LAUNCHER_LIST_Y=<px>` starts the list scrolled (shots).
- Sections (2026-11-27): a game's optional `"section"` in the catalog is a
  heading over the list (the title font, amber, a rule under it), drawn above
  a panel whose section differs from the panel above it, so a hidden first
  game never takes its section's heading with it. The words are data: renamed
  or moved by a catalog revision, no launcher release. Launchers before 1.9.1
  ignore the field (a plain list). The log says "section <TITLE>".
- Sounds (2026-11-27; removed in 2.5.0, BT-105, with the files: the launcher has no sounds): hover.wav and click.wav play through one logical
  device on the default output, each its own stream bound to it. Before, each
  opened its own (`SDL_OpenAudioDeviceStream` twice), and SDL 3.4.12 broke its
  list of logical devices when the default output changed with more than one
  on it (fixed upstream in 3.4.14, 5e53f67155): SDL_Quit then crashed at the
  launcher's exit (a 1.8.0 report, after a two-hour session). The games open
  two as well (music, effects); the SDL 3.4.20 move covers them.
- Its log (run_log.cpp) sets stdout and stderr unbuffered once they are the
  pipe: buffered, a crash lost the lines still waiting (the report above kept
  only the crash handler's).
  On Windows, started without a console, both go to the log file (BT-222):
  its error lines were lost before.

The two sections below are the layouts before it; the game states, the COMING
SOON rule and the kit's contract are unchanged.

## The games catalog (2026-11-26, launcher-split.md b0)

The families and the games are data: `src/upgrades/update/games.json`,
built into the launcher as text (`rekit_add_launcher`'s CATALOG, BT-94)
and read once by `parse_catalog` (games.h). It replaced games.cpp's table
(key, name, repo, tag prefix, program), the release files' names
(`assets`, `{tag}` for the tag) and launcher.cpp's panel rows, badges,
blurbs, buttons' names and screen headers. Each game has four names:
`name` for the words ("MechWarrior 3: Pirate's Moon"; its folder's name too, unless `folder` gives one: A renamed game), `title` on its panel, `heading`
over its screens ("MECHWARRIOR 3: PIRATE'S MOON") and `button`, its panel
button's name in the log and for a pad. `heading_badge` is the badge a
game's own setup shows when it differs from its panel's (none does: the MW1
Rebuild's setup showed the Remake's `badge_mw1.png` until 2026-11-26, now its
panel's `badge_mw1o.png`). The panels go
by `order`; `panel_before_release: false` keeps a panel away until a
release is found or the game is installed (Inception Remake). `state`,
`needs` and `min_launcher` are read and checked, and acted on since the
fetched catalog (b7, below; `needs` by DOWNLOAD since 2.0.1, Games on demand, A game's needs). The code still knows each game by its
`Game` (games.h), linked to its entry by key; a built-in catalog without
one of them stops the program at its first read (the test stops it
first).

Checked: `games_catalog_built_in_as_the_tables_were` (every value as the
tables had it, the files' names on every platform) and
`games_catalog_refuses_bad_entries` (mw3tests); every `--launcher-shot`
screen, games on demand and an empty folder, byte for byte against the
build before (66 shots, the version text pinned).

### Release file names (2026-11-28, launcher 2.3.0)

The releases from 2.3.0 on name their files `<Name>-v<version>-<platform>`
(Mech3-v1.8.3-win64.zip, Mech3-PM-Setup-v1.4.3.exe), and the catalog says so
in a second key, `files`: `windows`, `mac` and `linux` (the release's file
for each system, as `assets`), and `windows_setup` (the Windows Setup, for
the kit's own updates), each a plain file name with `{version}` (the tag less
its `tag_prefix`, 1.4.3) or `{tag}` in it. `assets` stays as it was, with
the old names and `{tag}`: every launcher up to 2.2.0 requires `{tag}` in
each of its three and leaves out an entry that lacks it, so the new names
could not go there. A launcher from 2.3.0 asks a release for the `files`
name first and the `assets` one second (`catalog_asset_names`,
`release_asset`), so releases made before and after the rename both serve.
A bad `files` (a path, a name without either, a system missing) refuses the
built-in catalog and is left out of a fetched one, the game kept on its
`assets`. A game without `files` (Inception Remake, untouched) has its
`assets` alone. `check_catalog.py` holds both rules at a release.

Checked: `games_catalog_files_come_first` (the order, `{version}`, a release
with either name, both or neither), `games_catalog_refuses_bad_files` (the
built-in refused, a fetched one's left out, the game kept) and
`games_catalog_old_launchers_take_every_entry` (catalog/games.json and the
built-in read as 2.2.0 reads them: every `assets` with `{tag}`, nothing
dropped). Breaks: the `assets` name asked first (3 checks), a `/` allowed in
a name (1).

**Mac disk images: two layouts (hotfix 2.3.2, 2026-11-29).** A game's new-name Mac image (MW3 1.8.3, PM 1.4.4, MW1
Remake 1.2.2, MW1 Rebuild 1.2.0 on) holds the app in a game's folder ("MechWarrior 3/MechWarrior 3.app") beside
"Applications ->" and "Read me.txt"; the old-name image holds it at the root. 2.3.0 and 2.3.1 took only an app at the
root and stopped on the new ones ("the disk image holds no app"), so catalog revision 16 points `files.mac` of those
four games at the old names. From 2.3.2 the launcher takes the root's apps, else the one folder at the root holding an
app, all that folder's contents (`dmg_takes`, sdl_games.cpp); a link never, two such folders refused. Test:
`sdl_program_launcher_installs_either_disk_image_layout`. Every Mac release keeps its old-name image while revision 16
or later points at it.

### Fetched (2026-11-26, launcher-split.md b7)

A newer catalog comes from the addresses family.json's "sources" lists (Where the
launcher looks, below: reverse-engineered.com, then the hub's main on
GitHub and the mirror), each asked and checked against its signature, the
higher `revision` winning, with no word about the player sent. It is
fetched on a thread while the launcher is open and cached in the write
dir, `catalog/games.json`, with the art it names that the package does not
carry (`catalog/art/<name>` beside it on the hub; kept only when it is a
PNG). A start reads the cache and merges it over the built-in catalog:
an entry by its key replaces the built-in's, a new key adds a game, and
anything it does not list stays as built in. Offline, the cache serves;
with no cache, or one whose `revision` is below the built-in's, the
built-in catalog is used. At the built-in's own revision the cache gives
only its newest releases (`latest`; BT-176, never reached before). A check run (hidden, a shot) fetches first, and
only when `MW3_CATALOG_URL` (one address, or `A|B`; `file://` there) or
`MW3_SOURCES_FILE` is set, and never from an address that is not file://.

**A catalog fetched while open** (2026-11-27): every fetch is put in use as
soon as it lands and checks (signed, newer than the one in use), never one
start later. The window never waits on the network: the cached or built-in
list is on screen at once and the new one is swapped in when it arrives.
The fetches: the start's (on its thread), CHECK FOR UPDATES (the list
fresh too), the end of a game's install or update, every 4 hours while
open, and the start after the launcher's own update (an ordinary start, so
the first of these). A newer one waits while an install, an update or a
setup is running, while the games' releases are being asked, or while
another screen is open (`catalog: a newer one waits: ...`), then is merged
over the built-in as at a start (`catalog::apply_newer`,
`u::replace_catalog`): every game keeps its place in the launcher's tables
(a thread may hold one), a game the new catalog lacks keeps its last entry
(catalogs never drop one), new games follow; the catalog replaced is never
freed. The new games are looked up, every game's releases asked again, the
cards laid out again, their art read from the cache the fetch filled. Said
as `catalog: revision N in use (fetched while open, G games)`. Checks:
`MW3_CATALOG_START=late` leaves a check run's start fetch to the
launcher's thread (as a player's), `none` makes none;
`MW3_CATALOG_EVERY_S` sets the interval; `MW3_CATALOG_FETCH_DELAY_MS` (a check run) makes the thread wait that long before it asks; the test
`sdl_program_launcher_takes_a_catalog_while_open` covers the start, an
install, CHECK FOR UPDATES and a real self-update's relaunch.

**The start's fetch comes first** (BT-63): until the start's catalog fetch has
landed and been put in use (or failed), `auto_original` and `get_original` do
nothing (`catalog: ... not fetched yet`), so a cached older catalog cannot
start a source its successor dropped. Only the start's fetch holds them. A
game's `"downloads": false` means its entry has no sources at all
(DEPLOY.md, The sources switch); the launcher then offers none.

**A check run never uses the player's own folders** (BT-201). A check run is `--hidden`, a shot, or a start with one of
`MW3_LAUNCHER_FRAMES`, `MW3_LIVE_CHECK`, `MW3_LAUNCHER_APP_ID`, `MW3_USUAL_FOLDER`, `MW3_PREF_ROOT` or `MW3_GAMES_DIR` set.
- It needs a stand-in for the usual folder: `MW3_USUAL_FOLDER` (MechWarrior 3's; the other games' are beside it) or
  `MW3_PREF_ROOT` (the folder they are all in). On macOS and Windows a scratch `HOME` or `APPDATA` doesn't move the real
  one. Without either it doesn't start: exit 2, and the variable missing is named in its output and, with
  `--write-dir`, in its log. A portable copy has its own folder and needs neither.
- Without `MW3_GAMES_DIR` it has no games folder. It never looks for games installed on this computer (Applications,
  the registry, the family folder), so it never starts one to ask its state. It doesn't read or write the family record,
  and it leaves the taskbar's pins alone unless `MW3_PINS_DIR` names some.
- A real game in the games folder it was given is still asked, and keeps its own data where that game does.

Test: `sdl_program_launcher_check_runs_never_use_the_players_folders`.

**A live check** (`MW3_LIVE_CHECK=1`, 2026-11-27) lifts that one rule, so
a release is checked without a window: a check run then asks the real
addresses, as a player's start does: the catalog's (https only, its `.sig`
checked; "catalog: a live check: the real addresses asked"), each game's
releases and the launcher's own, on every home. Every other check-run rule
holds: only folders it is given (its own games folder), no picker, no
trash, `MW3_SOURCES_FILE` still read. Run it with a scratch write dir:

    MW3_USUAL_FOLDER="<scratch>/usual/MechWarrior 3" MW3_PREF_ROOT=<scratch>/pref \
      MW3_LIVE_CHECK=1 MW3_LAUNCHER_FRAMES=600 mw3launcher --hidden --nosound --write-dir <scratch>/wd

and read the log: each catalog address "answered, signed", the revision in
use, each game's "at <home>: answered", and the update check's verdict.
Test: `sdl_program_launcher_live_check_asks_the_real_addresses` (every
real address there is `https://127.0.0.1/`, refused at once: no network).

In the checks, `MW3_LAUNCHER_FRAMES=<n>` ends a run after n frames (60 a second), but not while the `--status` asks
run, nor while `MW3_LAUNCHER_GAME_INSTALL`'s press waits on the games check or its work runs (2026-11-28: under load a
mirror download outlasted 300 frames and ended mid-update). A check that reads a start check's answer also sets
`MW3_LAUNCHER_FRAMES_HOLD=checks`: then the launcher's own check, the games check and work they started hold the end
too. Without it a stalled check is quit on, which `sdl_program_launcher_quits_without_waiting_on_the_network` needs.
A check that reads a started game's end sets `MW3_LAUNCHER_FRAMES_HOLD=running`: then a game the launcher started holds
the end until it exits (2026-11-30: under load a game outlived 240 frames and its exit went unlogged). Both join with a
comma (`checks,running`). mech3-re's launcher reads the same variable.

What an entry does:

- `released`: its repo is asked and its panel shown, as before.
- `coming_soon`: COMING SOON, whatever its repo says and offline too; its
  repo is still asked, and a release found turns it to DOWNLOAD; with `panel_before_release: false` it has no panel until then.
  Flipped to `released`, its panel shows at once (COMING SOON until its
  repo has a release).
- `removed`: no panel and its repo not asked, unless it is on this
  computer: then it stays, plays and updates as before. No catalog change
  touches an installed game.
- A new game (as many as the list names) is a game on the setup kit's
  contract: DOWNLOAD from its repo (still checked against SHA256SUMS),
  then PLAY, its page and its links as the kit's games have them.
- Deleted by mistake (2026-11-26): a game only the fetched catalog has
  (not built in) that is installed or linked here keeps its last-known
  entry. At each start, and at its install or link (`catalog::keep`), the
  fetched catalog in use is copied to `<write dir>/catalog/kept/<key>.json`
  for each such game; a catalog in use without that key (a later fetch, or
  a newer built-in one) gets the entry back, its family too when missing,
  logged `catalog: <key> kept: installed here` (or `linked here`). It then
  plays and updates as before. Once the game is neither installed (its
  folder's `rebuild-game.txt`, in the folder its INSTALL picked, any folder
  in the family's (BT-176: it was missed there, so the entry was dropped) or
  an older launcher's games folder) nor linked (`link_<key>=` to a program still there), the
  kept file is removed at the next start (`catalog: <key> forgotten`). An
  entry set to `removed` is in the catalog, so it is not replaced.
- The catalog's signature is kept with it, `<key>.json.sig`, and checked at
  each start (BT-230; `core::KeptEntry` in the kit). A kept entry without a
  good one (an earlier launcher kept the text alone; a key since revoked; a
  file changed) still shows its game, plays it and uninstalls it, but its
  repo, its original files and every other address are dropped as it is read:
  nothing is asked, downloaded or updated, and its page says "No updates: it
  is no longer in the games list." The log says which: `catalog: <key> kept:
  saved without a signature` or `its signature does not check`. Once a
  catalog in use names the game again, its signature is kept with it.

An entry's `"original"` (2026-11-26) lists where the original game's
files can be fetched from, the same file at each address, tried in
order: up to `kMaxOriginals` (4) of `{"url", "sha256", "size", "name",
"note"}`, `url` https, `sha256` 64 hex digits, `size` in bytes, `name`
a plain file name. It is read and checked (a bad one is left out, said
in the log, and its game kept). The start's log line,
`catalog: <key> names an original download`, only means it is
listed: what fetches it is DOWNLOAD (Games on demand, The original game's
files). file:/// is taken only in checks (`MW3_GAMES_API` set). No
catalog lists an original source today, and without one nothing is ever
fetched. Launchers 1.6.0 to 1.7.1 ignore the field. Checked:
`games_catalog_original_read_and_unused`.

An entry's `"compact"` (2026-11-27) lists the same files made small
(mech3-re's docs/compact.md: a .tar.xz the game's own setup takes and
checks against the manifest inside it), with the same fields and checks
plus an optional `game_min`, a dotted version ("1.7.0"). An entry may have
`"compact"` without `"original"`. DOWNLOAD tries every original first,
then each compact whose `game_min` the game's own version (its status's,
"v1.7.0", "pm-v1.2.12", a build's tail read past) reaches; one with a
`game_min` is skipped when the version is unknown or older
(`upgrades::update::original_sources`). Launchers before 1.9.0 never read
the key. Checked: `games_catalog_compact_and_game_min`.

Trust: an entry whose `repo` names another owner (`owner/repo`) is left
out, so is one whose `min_launcher` is newer than this launcher (a build's
"unknown" version takes every entry), and one whose art is not a plain
`.png` name. A bad entry is left out and the rest read; a catalog that is
not JSON, or in a newer format (`"catalog"` above 1), is not used at all.
Each is said in the log (`catalog: ... left out: ...`). A catalog is taken
only when signed (Where the launcher looks, below).

Checked: `games_catalog_fetched_leaves_out_bad_entries`,
`games_catalog_fetched_merges_over_the_built_in` (mw3tests) and
`sdl_program_launcher_takes_a_fetched_catalog` (a stand-in adds a game with
its badge, flips Inception's remake to released, removes MechWarrior 1
Rebuild and an installed Inception, which still plays; offline with the
cache; offline with none), `sdl_program_launcher_keeps_an_installed_games_entry`
(revision 2 adds a game, installed; revision 3 leaves it out: kept, and it
plays; uninstalled: forgotten),
`sdl_program_launcher_fetches_nothing_for_an_unsigned_kept_entry`. `tools/launcher/shots.sh` takes every screen for
the byte-for-byte check: the built-in catalog's 66 shots are as before.

## One bar for a press (2026-11-27)

Everything one press starts shows one progress line and one bar, with a
total: a card's DOWNLOAD (the game's package, then its original files when
the catalog lists them and the game was not installed, then their setup),
an UPDATE, UPDATE ALL (each game's update, the launcher's last) and the
launcher's own update. `launcher_job.h` holds it (`job::Job`, time passed
in, so the checks run it on a fake clock); the launcher feeds it each frame
from the work under way (`job_tick`): the download's bytes (curl's `.part`,
through `DownloadFn` and the games' `Meter`), the words past them, and the
setup's own fractions.

- The total: the release asset's `size` from the releases list, plus the
  catalog's `size` of the original's first source. A part whose game turns
  out to have its files (its `--status` after the install) is left out,
  the reason on the smaller line, the total smaller; the bar may jump
  forward. A setup has the last 15% of the bar, by its own fractions.
- The line: `MechWarrior 3: 287 of 668 MB · 4.1 MB/s · about 2 min left`;
  `starting...` until the bytes have come for 2 s (the speed is taken over
  the last 5 s, afresh at each part); `waiting for the server...` after
  10 s without a byte, before curl's minute ends it; MB only with no size
  known; past the bytes, the step's words (`Checking the download`, the
  setup's stages).
- The smaller line: the part, `the game (43 MB)`, then `the original game
  files from the Internet Archive (625 MB)` (the source's `note`, else its
  host), then `setting up`.
- CANCEL stops the whole press: parts installed stay, the partial file is
  removed, UPDATE ALL's rows still waiting are skipped ("canceled").
  While a game is unpacked too (BT-255), for a picked file as well; once its
  files go in it finishes, and CANCEL is off.
- The log: `job: <name>: <parts> (<total> in all)` at the press, a line as
  the part changes and once a second, `job: <key> left out: <why>`, and
  `job: ended at <in> of <total>: ...`. The SHA256SUMS fetched first (a few
  hundred bytes) is not counted.
- Checks: `MW3_LAUNCHER_CANCEL_AT=<part key>` presses CANCEL once that
  part's bytes come; the test serves its files through FIFOs at a set pace
  (curl's `--limit-rate` does not slow `file://`).
  `launcher_job_one_bar_for_a_press` (the model) and
  `sdl_program_launcher_shows_one_bar_for_a_download` (two files one
  rising total, a status with files, a CANCEL in part 2).

## Where the launcher looks, and signed data (2026-11-26)

Nothing the launcher fetches from is fixed in its code. Three files say
where to look, each trusted for what it holds:

- **sources.json**, the `sources` object of `assets/launcher/family.json`,
  built in (BT-94; before it a file of that name shipped beside the
  badges): `{"sources": 1, "catalog": [...], "keys": [...],
  "unsigned_sums": [...]}`. `catalog` is the catalog's addresses in order
  (reverse-engineered.com's `/launcher/catalog.json`, the hub's main on
  GitHub, the mirror's copy; up to 6, https and a plain host), `keys` the
  public Ed25519 keys (64 hex digits, up to 8) that sign the catalog and
  the releases' sums, and `unsigned_sums` the releases lists (address
  prefixes) whose unsigned `SHA256SUMS` are still taken: GitHub's. The
  build embeds it (`rekit_add_launcher` writes it into
  `<target>_family/family_json.cpp`), and the launcher reads only that
  (`sources: the built-in copy` in the log; a build whose embedded copy
  does not read stops at the start). Launchers up to 2.5.3 read a
  sources.json shipped beside the program; the packages stopped shipping
  it (BT-129), and the Windows Setup deletes the one an earlier install
  left. CMake warns while `keys` is empty: such a build takes no fetched
  catalog (`catalog: sources.json lists no key`), and its built-in catalog
  is used. A check run reads `MW3_SOURCES_FILE` instead (file:// taken
  there; one missing or unreadable falls back to the built-in copy,
  `sources: the built-in copy (<path>: <why>)`). `upgrades/update/sources.h`.
- **The catalog** names everything else: `homes` (below, Two homes) for
  every repo's releases, the games and their `original`, and
  `catalog_sources`, its own addresses. The launcher keeps the last good
  catalog (the cache); the next start asks the cached catalog's
  `catalog_sources` first, then family.json's "sources", each once
  (`sdlfe::catalog::addresses`), so the catalog can move without a
  launcher release. All are asked at once, each catalog with its `.sig`
  (BT-96); the newest signed one is cached with its `.sig` (the first on a
  tie). With a signed cache, the first signed answer at or above the
  cache's revision ends the asking and the other addresses are not waited
  for (`catalog at <address>: not waited for: ...`), so one slow or silent
  address never holds the start. A newer catalog on a slower address is
  then taken on the next fetch. With no signed cache (a first start), every
  address is waited for. Each address is logged in the order above. The
  start says them: `catalog: asked at ...`.
- **Signatures.** Ed25519 (Monocypher 4.0.2, in re-kit: `rekit/sign.h`;
  the launcher uses the kit's copy). A signature is a detached `<file>.sig`,
  one line of 128 hex digits per key, each over the whole file; several
  lines let the old key and the next both sign while keys move. A fetched
  catalog is taken only if a line checks against a key the launcher knows;
  otherwise it is logged (`catalog at <address>: not used: no signature`, or
  `its signature does not check against the launcher's keys`) and the next
  address asked. A signed catalog may name `next_keys` (up to 4): they are
  learned (kept in `<write dir>/catalog/keys.txt`, read at each start), so
  a later catalog signed only by the next key is taken (key rotation; a
  launcher that never saw the vouching catalog needs family.json's
  "sources" to list the new key, at a launcher release). A signed catalog may also name `revoked_keys` (up to 8,
  shipped or learned): once it is taken they never verify again, are
  dropped from the learned keys and never learned again, and are kept in
  keys.txt as `revoked <key>`, so a leaked key cannot mint itself
  successors through `next_keys`. Sign a revoking catalog with a key that
  stays. The cache counts only while its stored `games.json.sig` checks
  against the keys in use: a cache an older launcher fetched unsigned
  (1.7.1 and before, same write dir), or one signed by a key since
  revoked, is not used at the start (`catalog: the cache is not signed: not
  used`, the built-in catalog then), its `catalog_sources` are not asked,
  and a signed catalog of any revision replaces it.
- **Release sums.** A release may carry `SHA256SUMS.sig` beside
  `SHA256SUMS`. Signed sums are taken from any home; unsigned ones only
  from a list family.json's "sources" names in `unsigned_sums` (GitHub's), so a
  mirror or another home can serve a file only when its sums are signed,
  or when GitHub's line vouches for it (`sdlfe::download_checked`). A
  refusal is said: `The release's SHA256SUMS could not be trusted (its
  SHA256SUMS is not signed), so nothing was downloaded.`
- **Art.** The badges are fetched beside the catalog (`art/<name>`), so
  the signed catalog vouches for them: each game's `badge_sha256` (and
  `heading_badge_sha256`, `card_sha256`; 64 hex digits, a bad one leaving
  the entry out) is the art's SHA-256. A fetched PNG is kept only when it
  matches (`catalog: art <name> not kept: not the catalog's sha256`), and
  art with no sum is never fetched (the carried file, or none). At each
  start the cached art the catalog in use names is checked the same way
  and removed when it is not its sum, or has none (art an older launcher
  fetched unchecked into the same write dir). Families carry no art.
  Launchers 1.7.1 and older ignore the fields. `publish_catalog.py` writes
  the sums from `catalog/art` before signing and refuses a named art that
  is not there.
- **Fresh copies.** The catalog and its `.sig` are asked with
  `Cache-Control: no-cache` and `Pragma: no-cache` (`curl_get`'s `fresh`;
  the kit's `fetch_url` the same), so a proxy between serves no stale copy:
  the site's server marks its static files good for years.
- **Signing** (`extern/re-kit/tools/list/sign.py`, Python's `cryptography`): the
  private key never goes in a repo; `MW3_SIGNING_KEY` names its file
  (several, `:`-separated, sign with each). `sign.py <file>` writes
  `<file>.sig`, `--public` prints the public keys for family.json's "sources",
  `--new-key <path>` makes one, `--check <file> <key>` checks.
  `sums.py` signs `SHA256SUMS` when the variable is set;
  `publish_catalog.py <folder>` signs `catalog/games.json` (its `.sig`
  committed beside it on the hub's main) and stages `catalog.json`,
  `catalog.json.sig` and `art/` for the site's `/launcher/` path, served
  as plain files (DEPLOY.md).
- **The newest release in the catalog** (BT-97). A fetched catalog may carry
  each game's newest release, `"latest": {"tag", "notes", "files": [{"name",
  "size", "sha256", "unpacked"}]}` (every file of the release but `SHA256SUMS` and its
  `.sig`), and the launcher's own as a top line, `"launcher": {"latest": ...}`.
  Each home may name `"downloads"`, a release file's address with `{repo}`,
  `{tag}` and `{name}` once each
  (`https://github.com/telltaleatheist/{repo}/releases/download/{tag}/{name}`).
  A game whose entry has a latest with a file for this computer that a home can
  serve is judged from it at the start, and nothing is asked
  (`games: <key>: <tag> from the catalog, nothing asked`). Its DOWNLOAD or UPDATE
  comes straight from the downloads addresses, the first home first, checked
  against the catalog's sum (the catalog's signature vouches for it), with no
  `SHA256SUMS` fetched. The launcher's own check works the same way
  (`update check: <tag> from the catalog, nothing asked`). The releases lists
  are still asked when the entry has no latest, has no file for this computer,
  no home has a downloads address, or the installed copy is newer than the
  latest (the catalog lagging a release). A latest is read only from a fetched
  catalog whose revision is at least the built-in's. A bad one is left out and
  the game kept. Launchers before this one ignore both keys. WHAT'S NEW gets
  the newest release's notes from the catalog, merged into the notes cache. When
  an update waits, opening the page asks that game's releases lists once a run
  for the versions between (`page <key>: the notes since <tag> asked of its
  releases lists`); the start never asks them. `extern/re-kit/tools/list/catalog_latest.py`
  writes the entries (run by `publish_catalog.py`; DEPLOY.md, The catalog);
  its `--live` checks the published catalogs against the newest releases, the
  last step of every release. A file's own `<name>.sha256` beside it in a
  release is not a download and is not listed.

Checked (BT-97): `games_catalog_reads_the_latest_releases`,
`games_catalog_latest_merges_and_makes_the_release`, `games_judged_from_the_catalogs_latest`,
`whats_new_merges_the_catalogs_notes`, `games_catalog_old_launchers_take_every_entry` (a catalog with latest lines),
`sdl_program_launcher_installs_from_the_catalogs_latest` (nothing asked, no `SHA256SUMS`, a wrong sum installing
nothing), `sdl_program_launcher_whats_new_asks_the_lists_on_opening`, and `extern/re-kit/tools/list/test_catalog_latest.py`.
Rehearsed with the real addresses (BT-206, 2026-12-23): the released 2.5.4, 2.6.0 and 2.6.1 on a catalog signed with a
test key downloaded 2.6.2 from GitHub, and from the mirror with GitHub out of reach, and took it on Linux and as a
portable Windows copy (2.5.4 and 2.6.0 by UPDATE; the background way there is their known fault, Updates on their own).
On the Mac it was downloaded, checked and staged; macOS lets no program a terminal started change a notarized app, so
putting it in place was shown with builds that aren't notarized. The Windows Setup way and 2.6.2 used a stand-in
release served at the same addresses.

Checked: `sources_read_shipped_and_built_in`,
`games_catalog_sources_and_next_keys` (mw3tests),
`sdl_program_launcher_asks_together` (a silent home holds back only its game,
a silent address not waited for once another answers at the cache's revision, a
lower revision ending nothing), `sdl_homes_lists_and_catalog_addresses`, `sdl_update_download_takes_signed_sums`
(signed sums from an untrusted home taken, unsigned and another key's
refused there, GitHub's unsigned taken, another home's signed line vouching
for GitHub's file), `sdl_program_launcher_takes_only_a_signed_catalog` (the
order with each address failing in turn, the newest winning, unsigned,
another key's, a changed text, a bad .sig, a key learned and used, refused
in a fresh write dir, signed by both; `catalog_sources` asked first on the
next start; 1.7.1's unsigned cache at revision 3 and 5 not used, then
replaced by a signed revision 3; the shipped key revoked, a catalog by it
refused and its successor not learned, a learned key revoked, its successor
taken; a check run's sources file (`MW3_SOURCES_FILE`) missing: the built-in copy, nothing taken, its real
addresses not asked) and `sdl_program_launcher_checks_for_updates` (an
unsigned newest on the backup: shown, not downloaded). Tests not about
signing have their catalogs signed by test key 1 (`spawn_launcher`); test
keys come from the kit's `tests/test_keys.h`.

## The launcher's own small copies (2026-11-26, launcher-split.md b1)

What the launcher took from the game's code for its own use is its own now, in `launcher_own.h` (`sdlfe::own`):
the Work types (`Progress`, `ProgressFn`, `Result`, were `mech3::setup`'s), mw3.cfg's line editor
(`save_config_value`, `save_install`), `crc32` (the notes' seen-once check), `any_case` and `path_from_config` (with
`narrow_paths_utf8`). Each is a copy that does what the game's does. MW3's setup calls the launcher still makes
(`check_install`, `start_check`, `install_from_source`, `add_from_disc`, `add_pm_from_disc`, `apply_patch`,
`find_discs`) go through `launcher_mw3_setup.h`, which turns their types into the launcher's; it is the one place
that names `mech3::setup`, and it goes when b2 and b3 put those calls behind the games' served verbs.

mw3.cfg is written to `mw3.cfg.part` and moved over it (BT-176), so a full disk leaves the old one whole; a link is
followed, a read-only or unreadable file left alone. On Windows a game that holds it open stops the move: it is written
in place then. Tests: `launcher_config_survives_a_failed_write`, `launcher_config_saves_while_a_game_holds_it` (Windows).

Checked: `launcher_own_copies_do_as_the_games` (mw3sdltests: mw3.cfg byte for byte against sdl_install's on the
same files, crc32 against zutl_zar's, any_case against zutl's on one tree, path_from_config); every
`--launcher-shot` screen byte for byte as before (`tools/launcher/shots.sh`, 66 shots).

## The copies on this computer (2026-11-24)

"The user should be able to pick what's used. Some copies have music and some
don't ... Show if anything is missing." GAME FILES, then FIND THE GAME, with a
copy in use (or Shift held at a game's start) lists every copy of the game the
launcher finds (the game's `--setup --copies`): the game's own folder's `install`, mw3.cfg's
(`install=`, `pm_install=`), the user folder's `install`, the installer's
places and a drop-in, each once, the one in use first. A row a copy: its
folder; under it IN USE, the game and its data's version, and what the game
would lack with it, or "nothing missing":

- MechWarrior 3: music, movies, the 1.2 patch (data 1.0).
- Pirate's Moon: music, full-quality sounds (a soundsH.zbd without them).

Music and movies the game already has outside the copy (the game folder's,
the user folder's) count for every copy. A row pressed: "Use these game
files?" as any find, then copied into the game's folder whole, its music
and movies with it. The row in use is greyed. PICK A FILE opens the one
picker (a disc image, a download, Mech3.exe); BACK returns. Up to four rows.
The log: "copy <folder>: <version>[, in use], missing <a> and <b>" (or
"nothing missing") and "screen copies: IN USE, COPY 2, PICK A FILE, BACK".
`--launcher-screen copies` / `pmcopies` draws it (checks:
`sdl_program_launcher_lists_the_copies`). MechWarrior (1989) keeps its own
picker: nothing of it can be missing that way.

## Copies installed without the launcher (2026-11-24)

"If somebody downloads mech3-re and installs independently of the launcher
... the launcher should automatically pick it up if it's one of ours." A
game's program records where it is: each start of a released build writes
`rebuild-program.txt` (game=, program=, version=) into its user folder
(`sdlfe::games::record_self`; mw3 into BattleTech/MechWarrior 3, mw3pm into
BattleTech/Pirate's Moon, MechWarrior 1 Remake from its 1.1.0 into
BattleTech/MechWarrior 1 Remake, read by path only; the kit's games when their
builds do it: Revenge Rebuild does, Inception and MechCommander Gold do not yet).
Every game after Pirate's Moon is looked for in BattleTech/<its folder name>
(BT-176; the first four alone before). The
program is the file a player starts: `$APPIMAGE` for an AppImage, never a
macOS App Translocation path. A development build (v1.3.1-29-g...) writes
nothing. Nor does a copy the launcher installed (`launchers_own`: its
rebuild-game.txt above it), so it is never linked as one installed without it.

At the start, a game with nothing beside the launcher looks for such a copy
(`find_link`, `sdlfe::games::found_elsewhere`): its record; the family
folder's `<root>/<Game>` (2026-11-28: the recorded root in
battletech-root.txt, then the per-user and all-users defaults; the folder
must carry the game's mark, and the program sits directly in it), which is
where the Setups and dmgs put a game; Windows' uninstall entry for its Setup (the AppId's InstallLocation, for every game with one in
the family's `game_places`; Revenge and MechCommander Gold too since BT-176), and
the Mac's /Applications and ~/Applications. Each is checked before it is
trusted (`identify`): the file is there and its stamp
(MW3-PROGRAM-VERSION) is this game's release, or, for an AppImage (its stamp
compressed) and the kit's games, its `--status` names the game. (MW3 alone's
AppImage starts mw3launcher: `--status`, `--setup` and `--ready-file` go to the
mw3 beside it.) The newest is
linked (mw3.cfg `link_<key>=`) and logged "games: pm: found <program> (its
record), linked". A check run (hidden, a shot) reads the record in its own
folder only, never the computer's family folder, Applications or registry.
The search only reads (2026-11-30): on the Mac it looks in
`/Applications/BattleTech` and `~/Applications/BattleTech` as they are, not
through the kit's `default_family_root`, which makes and removes a probe
file in /Applications/BattleTech to learn whether it may write there; the
Applications scan takes `rekit::applications_folder()` (a test build's
stand-in). The family folder the launcher installs into (`family_place`,
`rekit::family_root`) does probe, at every start that isn't a check: it is
the launcher's own folder, and the choice of where INSTALL puts a game has
to stay right for a standard user, who falls back to
`~/Applications/BattleTech` (the lead, 2026-11-30). A test of a plain start
names `MW3_GAMES_DIR`, so it never reaches the computer's record or that
probe.
A game's folder name is the same everywhere (`game_folder_name`:
"MechWarrior 3", "Pirate's Moon", "Revenge Rebuild"): its catalog `folder`,
else its catalog name. FIX (bug), 2026-11-28: INSTALL TO took it from a table
of six, read past its end for Revenge Rebuild. Tests:
`sdl_games_finds_a_copy_in_the_family_folder`,
`sdl_games_names_every_games_folder`.

**A renamed game (2.6.2, BT-204).** FIX (bug): until 2.6.1 the folder was the
catalog name alone. Catalog revision 19 (2026-12-17, with launcher 2.5.0) renamed
"Pirate's Moon" to "MechWarrior 3: Pirate's Moon", so in every launcher that
reads the list, 2.3.0 on, a copy installed before showed as not installed, and
on Windows, where a folder's name can't hold a colon, the game could not be
installed or updated at all (mw3-re #30). Now:

- The catalog's optional `folder` names it. Read in one place
  (`rekit::read_catalog`); not a plain folder name, it is refused in the
  built-in list and left out of a fetched one, the game kept. A fetched list
  without it keeps the built-in's (`merged_catalog`). Older launchers and the
  games' updaters don't read it.
- Without it, what Windows can't hold in the name is replaced on every system
  (`folder_safe`: "A: B" is "A - B").
- A copy is found by the mark in its folder, whatever the folder is called
  (`folders_with`, `place_in`): in the family folder, in a picked one, and among
  the copies installed without the launcher. It is updated where it is. Of two,
  the newer one is used; the other is left alone. A game's own record
  (`rebuild-program.txt`) is found the same way among the user folders.

The mark's line is read with or without a carriage return at its end
(`rekit::mark_names`). FIX (bug): the Windows Setups write one, so until 2.6.1 the
launcher took a folder a Setup had marked for "another game's folder" and would
not install into it. Test: `sdl_games_takes_the_folder_a_setup_marked`.

The user folders are the games' own (MechWarrior 3's and Pirate's Moon's by fixed
names), so pilots, saves and settings never moved. Tests:
`sdl_games_finds_a_renamed_games_copy`,
`sdl_program_launcher_finds_a_renamed_game`,
`games_catalog_folder_is_read_checked_and_kept`; every folder name of the shipped
list is checked for Windows in `sdl_games_names_every_games_folder`, and the
checks' own list has the shipped one's names (`games_catalog_shipped_reads`).

PLAY starts the launcher's own copy or the linked one, whichever is newer
(the launcher's on a tie). UPDATE on a linked copy installs the new version
into the launcher's folder, which then plays; the player's own install is
never written to (the launcher only writes folders it made). The log:
"games: pm: linked pm-v1.2.6 at <program>".

From 2.3.0 (re-kit's `--update`, G3, 2026-11-28), a linked copy whose
status says `"update": 1` updates itself in place instead, so a Setup's
install or a copy the player unpacked stays where it is
(`sdlfe::games::ask_update`). The launcher starts `<program> --update --to
<tag>` with the game's own status arguments and follows its lines on the work
screen (CANCEL sends "cancel"). The game checks the tag against its own
signed sources, makes its backup and its update note, and swaps by its own
install kind, without a restart. On Windows it hands over to its Setup or the
kit's helper. The launcher then waits for the helper's script (the line's
`helper`; it removes itself last, finished or not), never starting the
program while it is being replaced, and asks `--status` once: at the tag's
version it is done, and otherwise `update_failed`'s words are shown. A script
already gone, or whose folder is gone, counts as finished at once. One still
there after 10 minutes says "The update did not finish." (the path is in the
log). A game whose line has no `helper` gets its `--status` asked every 2 s
instead. The update is the game's to count (at its next start); the launcher
counts nothing. Afterwards the copy is read again (`resolve_game`). A linked
copy whose status does not say `update` is updated as before, or by its own
Setup (next). Tests:
`sdl_games_asks_a_linked_copy_to_update_itself`,
`sdl_program_launcher_asks_a_linked_copy_to_update_itself`.

**A copy its game's own Setup installed (2.7.0, BT-223).** FIX (bug): the family
folder is where the Setups and the launcher both put a game, so the new version
goes into the very folder a Setup's copy is in, and until 2.6.2 UPDATE refused
it ("holds assets, which is not the launcher's"). Every game but MechCommander
Gold had it: none of their programs up to December 2026 says `update`. Now, on Windows,
the launcher runs the game's own new Setup over it (`game_setup.h`):

- **When** (`by_setup`): the copy PLAY starts is the linked one, it doesn't say
  it updates itself, it is in the folder the new version would go into, and
  Windows lists that folder as an install of the game's own newest Setup: its
  AppId (`game_places`, the newest first), in either hive, its
  `InstallLocation` the same real folder. A copy linked somewhere else is
  updated as before, into the launcher's folder. The Setup is the release's
  `files.windows_setup` from the games list; without one there, or in a portable
  launcher (which reads no registry), the copy counts as put there by hand.
- **How:** downloaded and checked as every download is, then run with `/SILENT
  /SUPPRESSMSGBOXES /NORESTART /NOCLOSEAPPLICATIONS`, `/CURRENTUSER` or
  `/ALLUSERS` as it was installed, and `/DIR=` that folder, so it can't land
  elsewhere. The screen says "<Game>'s own Setup is updating it", and for an
  all-users copy that Windows asks for permission. Never under a running game.
- **Once started it is never ended.** CANCEL only stops the wait, and quitting
  says it finishes by itself. While it is at work a second UPDATE says so.
- **Done** only when the copy then says the new version. Else: "<Game> was not
  updated", whether its Setup ended before it began (Windows' question answered
  No) or didn't finish, and the version the copy has. The log has its exit code.
  The launcher counts the update.
- **An all-users copy** is left out of UPDATE ALL, its row saying "for all users:
  use its UPDATE" and the box why: Windows' question should follow the player's
  own press.
  No Setup's copy is updated in the background.
- **A copy put there by hand** (unpacked, dragged) is still never written over.
  UPDATE says so before any download, and what to do instead.
- **Inception Rebuild and Revenge Rebuild** since 2026-12-24 (games list revision 31), with Inception 1.4.1 and
  Revenge 1.3.1. Their earlier Setups emptied the game's `data` folder, a file the player put there with it; these
  leave the folder's other files alone (BT-217). MechWarrior 1 Rebuild's does since 1.4.1. The new release's Setup is
  the one that runs, so a copy of an earlier version is updated safely too.

`MW3_GAME_APP_IDS` ("pm=<AppId>;mw3=<AppId>") names stand-in AppIds for a check on
Windows with twin Setups. FIX (bug), found with it: the search for copies
installed without the launcher looked for MechWarrior 3's older AppId alone, so
its Setups since 1.8.3 were found only in the family folder or by their own
record; each of a game's AppIds is looked for now. Test:
`sdl_games_runs_a_games_own_setup_over_its_copy`.

## A game's page (2026-11-24)

"There should be a gear that pops up an option to link an existing install
... they should have an uninstall option for every game." Every panel with a
game (not COMING SOON) has a gear, a square left of its button
(`Button::gear`, `kGear + game`), after PLAY and UPDATE in the focus order so
a pad's first press is still PLAY; the log calls it "<GAME> SETTINGS". It
opens the game's page (`kGamePage`, headed with the game's name): THE REBUILD, then GAME FILES, then BACK. (Until
the evening of 2026-11-24 the page was a column of plates, and GAME FILES and ADD FROM FILE were on the games' bottom
row. Until 2.5.3 it had an INSTALLED GAME row and two small buttons, LINK A COPY ALREADY INSTALLED and INSTALL FROM A
DOWNLOADED FILE, where THE REBUILD is now.)

- THE REBUILD (BT-117, since 2.5.3; the owner, 2026-12-17: "the rebuild should have some kind of clear difference from
  the others since thats downloaded from github directly"): a heading with a small tag "OUR GAME · FROM ITS GITHUB
  RELEASE", then one taller panel set apart from the rows under it (an amber edge, a warm tint): the game's cover, its
  name, a state line and a second line.
  - Not installed: "Not installed. Version X is on GitHub." (or that GitHub is being asked, can't be reached, or has
    no download for this computer), and in amber what must be located first ("Locate MechWarrior 3 and MechWarrior 3:
    Pirate's Moon below first.") while a needed game's files are missing. LOCATE and DOWNLOAD; DOWNLOAD is dim while
    a needed game's files are missing (the game's own files never dim it).
  - The launcher's copy: "Version X, up to date." or "Version X. Update Y is ready.", "Linked: <its folder>", LOCATE
    and UNINSTALL. A linked copy: its version, "Linked: <folder>", LOCATE and UNLINK. A copy beside the launcher: its
    version and folder, no buttons.
  - LOCATE (`kGameLocate`, logged LOCATE THE REBUILD) opens the picker for either a copy already installed or a
    release's file. A file named as any catalog game's release (its `files` or `assets` pattern, the version or tag
    left open; `release_file`) is installed from: checked against a SHA256SUMS beside it, then the "where" screen
    (INSTALL), then unpacked inside the picked folder (so the move never crosses disks; `install_file`'s `stage_in`)
    and put in place there. Anything else is linked as LINK A COPY did (below).
  Logged `rebuild: <name> | <state> | <second line> | <buttons, (dim) after a dim one>`.

- GAME FILES (BT-112 and BT-117, since 2.5.3; `file_rows`): under THE REBUILD, a heading ("the original games it
  needs") and one row per set of game files the game uses: its own, then each game in its catalog entry's `needs` (the
  MW1 Remake: MechWarrior 1 (1989), MechWarrior 3, Pirate's Moon). A row has a sign (a green tick when linked, an
  amber mark when missing), the catalog's `files_title` (else its title), one line and its buttons. The launcher does
  two things with game files, kept apart in the words: it **locates** them (the program told where the player's copy
  is) or **downloads** them (the catalog's `original` files fetched, then linked). Every row has LOCATE; a row whose
  game has an `original` source also has DOWNLOAD (the owner, 2026-12-17: "maybe each line has a 'locate' button and an
  automatic download button if one is available"). A button the row can't use yet is there, dim.
  - Linked: "Linked: <folder>", or "Linked: downloaded from <source>" while the folder the launcher downloaded into is
    still the one in use (`<write dir>/files-from/<key>.txt`, "<source>\t<folder>", written when a download sets
    up). LOCATE: that game's find screen; DOWNLOAD dim (its files are there).
  - Downloads, game not installed yet: "Downloaded with the game." (linked), both dim.
  - Downloads, installed, missing: "Missing. Not downloaded yet." DOWNLOAD asks where (below), then fetches as the
    card's GET GAME FILES; after a failed download "Missing. The download failed: locate your own copy."
  - The player's own copy, installed: "Missing. Locate your own copy." Not installed yet: "Missing. Locate your own
    copy after it installs.", LOCATE dim (the owner, 2026-12-17: the game installs first, then its files are set up).
  - A needed game not installed: "Missing. <Name> isn't installed yet." LOCATE opens its page (`kPageOpen`).
  A program that hasn't said anything about its files shows what it is doing ("Checking its game files...").
  LOCATE (`kPageFiles`) opens that game's find screen, and a set-up there (or its BACK) comes back to this page with
  the row filled (`back_to_files_page`). The banner's SET UP for a blocked game opens this page with the focus on its
  first missing row's first button that can be pressed. The keys (d-pad, Tab) go down the page as drawn: the tabs, THE REBUILD's LOCATE
  then DOWNLOAD or UNINSTALL, each files row, BACK (until BT-117 the row buttons came first). The own row's
  LOCATE is logged GAME FILES and a needed game's "<ITS FILES' NAME> FILES", each DOWNLOAD that name and " DOWNLOAD";
  each row is logged `game files: <name> | linked|missing | <line> | <buttons, (dim) after a dim one>`, and the
  rebuild's DOWNLOAD `game files: DOWNLOAD lit|dim`. Checks: `MW3_LAUNCHER_PRESS_THEN` ("|" between names) presses buttons in turn on
  any screen after `MW3_LAUNCHER_PRESS`. Until 2.5.3 this was one GAME FILES row (`files_row`) whose CHANGE (logged
  GAME FILES) opened its find screen, whose BACK came back here (`open_files`, `files_page_`). Each needs its game installed (with games on demand)
  (`can_open_files`; 2026-11-28: MechWarrior 3's was there without it, and
  after an UNINSTALL its CHANGE asked a program no longer here, "MechWarrior 3
  is not installed here."); an uninstalled game's page offers DOWNLOAD, LINK
  and INSTALL FROM A DOWNLOADED FILE instead. MechWarrior (1989)'s opens the
  picker. A kit game that does not
  serve its setup shows the row alone: PLAY asks. One that does: with files
  in use it has PICK A FILE and PICK A FOLDER and no FIND THE GAME, as the
  search finds the copy in use, which is no answer. A game that takes no folder
  has no PICK A FOLDER.
- The tabs (BT-112): SETTINGS and WHAT'S NEW, centered as words above the page, the open one amber with a 3 dp amber
  underline, a thin rule beneath. WHAT'S NEW starts with the catalog's `credit` and its `credit_url` (shown without
  https://; the launcher opens no links) when a game has one: the MechWarrior 1 Rebuild and Revenge credit Elthial's
  SDL ports.
- THE REBUILD shows the copy PLAY starts (the launcher's or the linked one, the newer; the launcher's on a tie); when
  both are here its state line adds "Another copy is linked too." (Until 2.5.3 an OTHER COPY row.)
- UNINSTALL, for the launcher's copy: a confirm with UNINSTALL (the game
  only) and, when allowed, UNINSTALL AND REMOVE GAME FILES; KEEP IT (and
  Escape) goes back. The folder goes only when it carries the launcher's
  record (`sdlfe::games::uninstall`, moved aside first so a running game is
  refused whole). The game files go only for MechWarrior 3 and Pirate's
  Moon, only when the copy going is the last one (none unlinked but still
  there, none beside, no other game here that needs it by the games list, so
  plays them too: MechWarrior 1 Remake), and only a
  folder our copying made (its mw3-install.txt) in the user folder's or the
  game's folder's `install` (`own_files`): never a copy of the original the
  player pointed at. Pilots, saves, settings and mods always stay. When
  there are files in `install` its list doesn't name, the button says so and
  names the first two and how many more; they go to `kept files`. With no
  list the button isn't there and a line says the files stay (BT-193).
- A linked copy has UNLINK (forgotten, `unlinked_<key>=`, so it is not linked
  again by itself; nothing is deleted). The launcher no longer uninstalls one
  (its button went when the page got its rows; the code with BT-194). Its row
  still says why some copies could not be removed whole (`removal_of`): a
  program loose in a folder (what else is in there is not ours to say), one
  in a package with another game of ours or with this launcher.
- LOCATE's link (until 2.5.3 LINK A COPY ALREADY INSTALLED): the picker; the game's
  program in what was picked (the program, its folder, a .app, an AppImage;
  `program_of_pick`), checked as above, a development build allowed. Not the
  game: for one that serves its setup the pick is looked at as its game files
  instead (a .zip of the game was picked here), else said.
  The picker starts where the copy most likely is (2026-11-30, `launcher_pick_start.h`), the player free to go
  elsewhere; the first of these that exists, logged ("the picker starts at ... (source)"):
  - Windows: its Setup's registration (its AppIds' uninstall entries, HKCU then HKLM, read only; one counts when
    the program is in its folder, as the retired shared AppId's may be an old launcher's), then
    `%LOCALAPPDATA%\Programs\BattleTech\<game>`, `Program Files\BattleTech\<game>`, the earlier Setups' folder
    (`<Programs or Program Files>\MechWarrior 3 Rebuild`, `Pirate's Moon Rebuild`, ...), the recorded family
    folder's `<game>`, the recorded family folder, Program Files.
  - Mac: the app by its bundle id through LaunchServices (one holding the game's program, as MechWarrior 3's id is
    the launcher app's too; LaunchServices lists every copy it has seen, gone, in the Trash or on a disk image
    included, in no useful order, so those are dropped and one in an Applications folder comes first), then
    `/Applications/BattleTech/<game>`, the recorded family folder's `<game>`, /Applications. Never the kit's
    `default_family_root`, which tries writing in /Applications/BattleTech.
  - Linux: the family folder's `<game>`, the family folder, home.
  The program is preselected on Windows (SDL splits the path: the folder to `SetFolder`, the name to `SetFileName`,
  so the dialog opens there with `mw3.exe` in its name box) and on the Mac (the .app's folder, its name in the
  panel's name field); Linux's portal takes a folder only. A folder ends with its separator (SDL takes what follows
  the last one as a file name). Looked up only when the system's picker opens: a check's `MW3_LAUNCHER_PICKER`
  reads nothing of the computer's. Check: `launcher_pick_start_places_in_order` (each platform's places with
  stand-in folders, a stand-in registry and LaunchServices list, each added above the last and taking over).
- INSTALL FROM A DOWNLOADED FILE (the main screen's; on the page until 2.5.3, now LOCATE with a release's file): a
  game's own download (any game's: the file says which), as ADD FROM FILE did.

`--launcher-screen game:<key>` and `game:<key>:uninstall` draw it. Checks:
`sdl_games_finds_a_setups_copy_in_a_picked_folder` (Windows: every game's
uninstall entry, in a stand-in registry),
`launcher_linked_copy_says_why_and_unlinks` (`removal_of`'s reasons on the row, UNLINK).

### Keys and a pad (BT-164, 2026-12-21)

The arrows, the d-pad and the left stick go to the nearest button that way as drawn (within 45 degrees of it; none:
the next or previous in order); Tab and Shift+Tab step in order. Held, the d-pad and the stick repeat (400 ms, then
every 120 ms) and stop at a row's end. A or Start presses, B or Back goes back, LB and RB switch a page's tabs. A and
B are the ones printed so on the controller pressed (BT-198; the kit's docs/controls.md). On WHAT'S NEW, up and down scroll the notes (held: on), left and right move along the buttons. A page opened by keys or a
pad focuses its main button (the rebuild's DOWNLOAD when lit, else the open tab); by the mouse, nothing. A pad is
ignored while another window has the focus (a game it started). The system file pickers still want a mouse: the find
screen's PICK A FILE and PICK A FOLDER, GAME FILES' copies list (PICK A FILE), INSTALL FROM A DOWNLOADED FILE, ADD FROM
MY DISC, and the data folder's MOVE.

Since BT-175 (2026-12-23):

- **The picked button stays picked** when the same screen is drawn again: a check that answers, a background update
  (`layout`: the same screen, page, question and box as before, `laid_`). A button now grayed stays the place the
  arrows go on from; one that is gone (an UPDATE that was made) gives way to the first of its row. LB and RB leave the
  tab they open picked.
- **A mouse click asks what is under the mouse** at the press and again as it is let go, so a second click without a
  move works (a layout forgets what the mouse was over). A press counts only when let go on the button it began on.
- **While a download or an install runs,** B, Back or Escape cancels it. Any other of the keys above picks CANCEL
  first; A or Enter then presses it, so a double press on DOWNLOAD never cancels what it began (`work_keys`).
- **A pad plugged in at any time is heard** (a download, a game starting, a system picker up). A check (`--hidden`)
  opens virtual pads only.
- Checks: `MW3_LAUNCHER_MOUSE` also takes `still X,Y` (a click with no move before it), `key <SDL's name>` and `wait
  <file>`; `MW3_LAUNCHER_VPAD` also takes `unplug` (out and in again) and `wait:<file>`. Tests:
  `launcher_click_without_a_move_presses`, `launcher_keeps_the_picked_button_when_redrawn`,
  `launcher_shoulders_pick_the_tab_they_open`, `launcher_download_canceled_by_a_pad_or_the_keys`,
  `launcher_pad_plugged_in_during_a_start_works`.
- A and B as printed (BT-198): `MW3_LAUNCHER_VPAD_IDS=057e:2009` makes the checks' pad a Switch Pro (SDL knows a
  controller's print by its vendor and product); `MW3_LAUNCHER_VPAD`'s `south`, `east` and `west` stay places. Tests:
  `launcher_pad_accepts_and_goes_back_as_printed`, `launcher_keyboard_setup_stopped_by_the_printed_b`, and the Switch
  Pro's cases of `launcher_download_canceled_by_a_pad_or_the_keys`.

### Quitting while something installs (BT-196, 2026-12-23)

Every way out asks first while work the player would lose goes on: QUIT NOW?, what stops and what is left then, a bar
that keeps moving, KEEP GOING (picked; Escape and B too) and QUIT AND STOP. The work goes on behind the box
(`ask_quit`, `quit_words`). A second close or Quit while it is open does nothing more. The work ending closes it, and
the launcher stays open; the next part of the same press (a DOWNLOAD's original files, UPDATE ALL's next row) keeps it.

- **The ways:** the window's X, QUIT (Escape and B on the main screen), and the Mac's Cmd+Q and Dock Quit. A minimized
  window comes back to show the question.
- **What asks** (`quit_loses_work`): an install, an update, UPDATE ALL, a game's original files (also those that come by
  themselves on its card), a file being checked or copied in, files from a disc, the movies' conversion, the data
  folder's move, an uninstall. **What doesn't:** a background update, the launcher's own update (it restarts by itself), a
  look at a picked copy (it changes nothing), and the old data copy's removal (the launcher finishes it before it ends).
- **Once a stop no longer stops it** (BT-203, `goes_on_by_itself`): a game that updates itself is at its `install` step, or
  has handed the update (or its removal) to its own Setup. The question then says it finishes by itself, and the button
  is QUIT; an open question changes as it happens. The launcher never ends that Setup: a quit only stops waiting for it.
  A game still at its `install` step is waited for, up to 10 minutes (30 s before it).
- **Stopped too late** (BT-212, `Jobs::close`): what was at its last step when the launcher closed (a download being
  unpacked, a game's setup that no longer listens) may end well all the same. What it did is then kept: the folder the
  player picked for it, the game files named in mw3.cfg, the note of the launcher's own update. Nothing is shown, asked
  or started. An install or update that ends so isn't counted: the count would hold the quit up for the network.
  Before, the next start didn't know a game in a folder the player had picked. Test:
  `launcher_closing_keeps_an_install_that_ended_well`.
- **Never held up: the computer shutting down, restarting or logging out** (`sdl_quit.h`).
  - The Mac: the quit event names its reason. AppKit passes SDL the quit once that event is over, so the launcher takes
    the event itself. SIGTERM and SIGINT are told apart too.
  - Windows: SDL answers the shutdown's question with yes and sends nothing, so nothing is asked. `taskkill` without
    `/F` and Task Manager's polite close are the window's X, so they ask.
  - Linux: a signal or a lost display is a quit of SDL's own, never asked. A desktop that logs out by closing each window
    can't be told from the X, so the launcher asks there.
- SDL's quit beside the last window's X is off while the launcher runs (`SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE`), so the X
  is one event and a quit always comes from elsewhere.
- Checks: `MW3_LAUNCHER_MOUSE` also takes `close` (the X) and `quit` (Cmd+Q, the Dock). A check's own end
  (`MW3_LAUNCHER_FRAMES`, `--launcher-play`) never asks. Tests: `launcher_quit_asks_while_a_game_installs` (each way and
  each answer), `launcher_quit_asks_by_what_goes_on`,
  `launcher_quit_says_a_started_setup_finishes_by_itself`, `launcher_quit_tells_a_shutdown_from_the_player` (the Mac).

A kit game whose status says `"controls": 1` has CONTROLLERS beside BACK: the kit's controller setup on the
launcher's screens (re-kit docs/controls.md, The launcher's page). MechWarrior 3 and Pirate's Moon don't serve it.

### WHAT'S NEW (2.2.0, 2026-11-27)

The page has two tabs at its top, SETTINGS (its rows, above) and WHAT'S NEW
(`page_notes_`, `kPageTabGame` / `kPageTabNotes`), last in the keys' order after
BACK so the rows' steps are as before. WHAT'S NEW shows the installed version's
release notes; with an update waiting, every version after the installed one up
to the newest, newest first, each under VERSION x.y.z (`notes_to_show`). Someone
three versions behind sees all three. Not installed: the newest's.

- **Where the notes come from:** the releases lists the games' check already
  reads (both homes; `GameCheck::notes`, `collect_notes`: the game's own tags, no
  drafts or prereleases, one a tag, the first home with words). No new requests.
  Each check's notes are cached in `<write dir>/whats-new/<key>.json` (a releases
  list's JSON, read back by `parse_releases`) for an offline start; with no
  cache, "Notes need a connection." The kit's `launcher/src/core/notes.h` keeps
  this and `seen.txt` (below).
- **The Markdown, done simply** (`whats_new_lines`): headings, items (nested ones
  indented), a paragraph's or item's wrapped lines joined, marks dropped, a link
  as its text. A line of # signs alone is a blank line (BT-175; it ended the program,
  `whats_new_reads_a_line_of_only_hashes`). Left out for every repo alike, no per-repo rules: a section headed
  "Download..." or "Before you install" (to the next heading as high), a
  paragraph naming SHA256SUMS, a "Reporting a bug" paragraph. The wheel scrolls
  the notes; Up and Down, Page Up and Page Down, Home and End and the d-pad's up
  and down do too (`notes_scroll`, `LauncherUi::scroll_notes`); Left and Right
  step through the buttons.
- **Once after an update** (`land_on_whats_new`): `whats-new/seen.txt` keeps the
  version each page last knew installed. A page opened with a newer version than
  that lands on WHAT'S NEW, once; a first install, or the first open after the
  launcher learnt of WHAT'S NEW, records the version without landing. An update
  by the launcher records the version it updates from first when the page never
  knew one, so an update made before the page was ever opened still lands.
- **The launcher's own notes:** its UPDATE box shows every launcher version after
  this one up to the newest, each under VERSION x.y.z, through the same
  `whats_new_lines` (`Verdict::notes`, `read_update_notes`).
- Checks: `--launcher-screen game:<key>:notes` opens a page on WHAT'S NEW; the
  log says "page <key>: WHAT'S NEW, updated from A to B" and each line as
  "whats new: <kind>: <text>". Tests: `whats_new_picks_the_versions_between`,
  `whats_new_reads_release_markdown`, `whats_new_cache_reads_back`,
  `whats_new_lands_once_after_an_update`,
  `sdl_program_launcher_whats_new_after_an_update`.

## The family cards (2026-11-22, replaced by the panels 2026-11-24)

2026-11-22, from four mockups (the canvas "Launcher Families"): option
A, "everything up front and center". One card a family, a tab a game in it:

- **MECHWARRIOR 3**: MECHWARRIOR 3 | PIRATE'S MOON.
- **MECHWARRIOR 1**: ORIGINAL (MechWarrior 1 Rebuild, mech1-re; Elthial's
  port instead when a package carries it) | REMAKE (MechWarrior 1 Remake).
- **INCEPTION**: ORIGINAL (Inception Rebuild, inception-re) | REMAKE
  (Inception Remake, inception-remake-re).

Originals on the left. The first tabs are MW3, MW1's REMAKE and Inception's
ORIGINAL; the last pick is kept (`mw3.cfg` `tab_mw3=`, `tab_mw1=`,
`tab_inception=`, the game's key). The badge follows the tab: MW3's, Pirate's
Moon's, the remake's, and `badge_mw1o.png` for MW1's original (a pixel-art
'Mech on green phosphor, `assets/launcher/README.md`); Inception has none
yet (our own art only): a plain disc. Under the tabs, the selected game's
status lines, then its button: PLAY (split with its UPDATE when one is
ready), DOWNLOAD, or COMING SOON. A tab whose game has an update carries a
small mark.

**COMING SOON by itself** ("as soon as the releases are on the github,
it switches to play"): every game is asked of its repo's releases. A repo with
no release (`GameCheck::kNoRelease`) greys that game's button as COMING SOON;
once a release is out the same launcher shows DOWNLOAD, then PLAY. The repos
are public with no release until it is approved (MW1 Rebuild and Inception
Rebuild; Inception Remake's repo stays untouched until Inception is done). A
card whose games are all COMING SOON or COMING LATER is greyed.

MW1 Rebuild and Inception's two are on the setup kit's contract (below): the
launcher reads their `--status` at the start and after each run or install
(its state and note on the card) and PLAY starts them plain; their own setup
screen opens when their game files are missing. One that serves its setup
(`"setup": 1`) goes through the launcher's screens first while its files are
not ready, or were only found by its own search and not set up (2026-11-25:
ready with the note "found by the search, not set up yet", both games' words;
`kit_set_up`). Their names: `mw1r`
(`mw1r-v`, `MW1-Rebuild-*`), `chi` (`chi-v`, `CHI-Rebuild-*`), `chirm`
(`chirm-v`, `CHI-Remake-*`); `MW3_MW1R_BIN`, `MW3_CHI_BIN`, `MW3_CHIRM_BIN`
for the checks.

The log names each card's button by its game, the tabs after the bottom row
(so the pad and the keys reach PLAY first): "screen main: MECHWARRIOR 3,
MECHWARRIOR 1, INCEPTION ORIGINAL, GAME FILES, UPDATES, ADD FROM FILE,
QUIT, MECHWARRIOR 3 TAB, PIRATE'S MOON TAB, MECHWARRIOR 1 ORIGINAL TAB,
MECHWARRIOR 1 REMAKE TAB, INCEPTION ORIGINAL TAB, INCEPTION REMAKE TAB". Every
game's entry line is logged once whichever tab shows, plus "entry INCEPTION
ORIGINAL:" and "entry INCEPTION REMAKE:".

The header says BATTLETECH (2026-11-22: the family's launcher), on the cards
and on the launcher's own screens, the window is "BattleTech", and the corner's
version reads "BattleTech launcher <v>" (was "MechWarrior 3 Rebuild <v>"); title.png's
"MW3 REBUILD" is no longer drawn. A game's setup screen keeps its game's name. Since 2026-11-24 ("launcher yes, game
no"): inside the launcher every screen is headed with the emblem and BATTLETECH,
the game a setup screen is for named under it in amber; a game started on its
own (mw3's or mw3pm's own setup, Shift at the start) keeps its badge and name.
The log's "header <game>" line names the screen's game either way. Every
button's words fit inside it: drawn smaller, down to a floor (a plate's name
13, its line 10; a flat button's 11 and 9), until they fit, and only what
still does not fit at the floor (a long folder's path) is cut in the middle,
never a button's own name ("it should never say CHANG...LDER"). A plate keeps
16 px clear at each end for its rivets, a flat button 8.

The section below is the card layout before the families (one card a game);
its panel, badges, square buttons and bottom row are unchanged.

## The cards (layout C, 2026-11-20)

The main screen as the mockup picked on 2026-11-19 (layout C, "Cards";
its source in claude-files/keep/mw3-rebuild/launcher-mockup-2026-11-19):
the 1280x720 mockup at two thirds on the 854x480 canvas.

- The starfield darkened (its colour at 45%), no metal bands; the emblem and
  "MW3 REBUILD" top left; the status message in the header's right half.
- A card a game, left to right: MECHWARRIOR 3, PIRATE'S MOON, MECHWARRIOR 1
  (only when its remake or Elthial's port is there; two cards otherwise).
  Each card: the mockup's panel (a dark gradient, a steel edge, an amber
  line along its bottom), its badge on the panel with no box, its name, up
  to three status lines (the verdict, the versions, the folder; the folder
  shortened in the middle), and its buttons along the bottom.
- MW3 and Pirate's Moon: "REBUILT ON ITS OWN ENGINE" above one amber PLAY,
  which does what the round entry's click did (finds the game first).
- MW1: a grey PLAY ORIGINAL (Elthial's port of the 1989 game) above the
  amber PLAY REMAKE (MechWarrior 1 Remake). Both use the same MechWarrior
  (1989) folder (MechWarrior 1's files, below). The remake needs MW3 and
  Pirate's Moon first; the original needs only its port. The card says what
  is missing short ("Remake needs MW3 and Pirate's Moon"; the whole sentence,
  with GAME FILES, cut in the middle on a fresh install: MW1 dev 2's 1.2.0
  pass); the status line and the log keep the whole sentence.
- The original is cut for now (2026-11-20: Elthial's port does not
  run well enough yet; MW1 original may come out with Crescent Hawk's
  Inception). PLAY ORIGINAL is greyed, "COMING LATER", with "Original: coming
  later" on the card. The port is looked for only at `MW3_MW1_PORT` (the
  checks), so its start below stays tested; the packaging is opt-in
  (`combined.sh --mw1-port`, `MW3_PKG_WITH_PORT=1` for combined.cmd).
- The original's combat plays one BTECH.EXE revision (the port's
  CombatInstallation.c pins the whole file's CRC-32, 0x36A13E1A, 174,267
  bytes): `sdlfe::mw1::original_supported`. Another revision greys PLAY
  ORIGINAL ("BTECH.EXE NOT SUPPORTED", and "Your BTECH.EXE isn't a revision
  Elthial's port supports" on the card) instead of failing at the first
  battle; a pick made from PLAY ORIGINAL is kept for the remake and said.
  The checks use a stand-in of zeros with its last four bytes set to the
  CRC (`tests/mw1_btech_stand_in.h`): no game data.
- b5 (2026-11-26): the port's path is out of the launcher (MechWarrior 1's
  files and Elthial's port, below).
- The bottom row: CHECK FOR UPDATES, QUIT (flat buttons; GAME FILES and UPDATES until 2026-11-24), the package's
  version and the trademark line at the right.
- Square buttons only: a hovered one lights its edge in amber (an amber
  button also brightens); no ripple. The click sound stays.
- The badges are cut out (`tools/badge_cutout.py`: the black surround
  flooded to transparent from the edges) and drawn with their own alpha;
  `assets/launcher/README.md` has their prompts and seeds.
- The log and the checks name each card's PLAY by its game ("screen main:
  MECHWARRIOR 3, PIRATE'S MOON, MECHWARRIOR 1 ORIGINAL, MECHWARRIOR 1, GAME
  FILES, UPDATES, QUIT"), and the entry lines are as before, plus
  "entry MECHWARRIOR 1 ORIGINAL: <port> | needs Elthial's port".
- `--launcher-mw1` (checks) presses PLAY REMAKE, or PLAY ORIGINAL when
  there is no remake. Checks: `sdl_program_launcher_screens` (the hover's
  edge).
- The other screens (find, notes, data, updates, working) keep their
  metal-band look for now.

## MechWarrior 1 (MechWarrior 1 Remake, through the contract since b5, 2026-11-26)

The panel MECHWARRIOR 1 starts MechWarrior 1 Remake (mech1-remake-re). It is
shown when `mw1` (`mw1.exe`) is beside the launcher or installed by it
(`MW3_MW1_BIN` names it, for checks). It needs MechWarrior 3 and Pirate's Moon
(the catalog's `needs`), and its own files are the player's MechWarrior (1989),
`BTECH.EXE`'s folder.

- **Its needs** are the launcher's own view: MW3's install and Pirate's
  Moon's as their panels have them. Without one the panel says "Needs ..."
  and its line "Not ready: needs MechWarrior 3 and/or Pirate's Moon", PLAY
  starts nothing. Never the Remake's `missing`, which holds only its own files'
  gaps (launcher split b5: missing means not ready).
- **A Remake that serves its setup** (its `--status` says `"setup": 1`; the
  Remake's mw1/src/mw1_start.cpp) is asked with the needs' copies,
  `--status --with mech3=<MW3> --with mech3-pm=<PM>`. Its status gives the 1989
  game's state and `where`. Without them its line says "Not found yet: click
  to find your MechWarrior (1989)", and PLAY or GAME FILES opens its setup on
  the launcher's screens as a kit game's (find, the picker, look, install:
  the Remake's own finder and copy-in, mw1/src/mw1_game_files). A game-files
  pick given to LINK A COPY goes there too. Set up, PLAY starts it with the
  same `--with` pair, `--no-launcher` and this start's choices (`--windowed`,
  `--window`, `--nosound`, `--hidden`, `--no-import`); `play: 1`.
- **An older Remake** (no status, or one without `"setup": 1`) is started as
  before: `--install <PM> --mw3-install <MW3> --mw1-game <MW1> --no-launcher`
  and the choices, with mw3.cfg's `mw1_game=` read as it is (unchecked). With
  no `mw1_game=` the launcher can no longer give it one (its MW1 finder went
  with the port in b5): its line says "Not set up: update MechWarrior 1 Remake
  to find your MechWarrior (1989)", its page's GAME FILES row says the same
  with no CHANGE, and PLAY starts its UPDATE when a newer release is known, or
  says so on the status line. This is why the new launcher and the new Remake
  ship together (docs/launcher-split.md, c4).
- Its line is "Ready: <MW1 folder>" ("Ready, mw1-v1.0.0: <MW1 folder>" when its
  file holds a version, read as mw3pm's is), also on the log's programs line;
  the launcher stays open while it runs (While a game runs), then its status is asked again.
- Checks: `sdl_program_launcher_offers_an_older_remake_its_update` (PLAY on an
  older one with a newer release known: its UPDATE). `MW3_LAUNCHER_FILES=mw1`
  opens its GAME FILES; `MW3_LAUNCHER_PICK` with `--launcher-mw1` answers its
  picker.

### MechWarrior 1's files and Elthial's port (removed from the launcher in b5)

From 2026-11-20 to b5 the launcher found, offered and copied in MechWarrior
(1989) itself (`frontend/sdl/mw1_files`, `test_mw1_files.cpp`; the find plate
shots `mw1found`, `mw1origfound`). That finder is the Remake's own now
(mw1/src/mw1_game_files, mw1tests' `mw1_game_files_*`), served through
`--setup`, and its rules (ours first, the named folders, the 512 MB refusal,
the marker, the zip picks) are documented there.

Elthial's MechWarrior SDL port (github.com/Elthial/Mechwarrior-sdl-port) was
the MECHWARRIOR (1989) entry from 2026-10-31, then MW1's PLAY ORIGINAL, cut to
COMING LATER on 2026-11-20 and looked for only at `MW3_MW1_PORT`. b5 (Decided,
6 in launcher-split.md) took its path out: the port's start, PLAY ORIGINAL,
the BTECH.EXE revision check (`original_supported`, CRC-32 0x36A13E1A) and
its words. MECHWARRIOR 1 ORIGINAL is MechWarrior 1 Rebuild's (mech1-re)
alone. The port's opt-in
packaging went right after: `tools/package/mw1port/` (build_port.sh/.cmd,
its pins and patches, THIRD-PARTY-MW1989.txt), `MW3_PKG_MW1_PORT_DIR` in
make_app.sh, make-appimage.sh and package.cmd, and `check_dist.ps1 -Mw1Port`
(combined.sh's `--mw1-port` and combined.cmd's `MW3_PKG_WITH_PORT` had gone
already). The Windows installer still removes `{app}\MechWarrior1989` and
`THIRD-PARTY-MW1989.txt` from an older install it is put over.

## Mods (2026-11-08, removed 2026-11-10)

The launcher had a MODS button and screen (the list, on and off, UP and
DOWN, IMPORT, EXPORT, ADD FOLDER, MODS FOLDER, CHECK and a mod's report,
on the game last clicked). Removed (2026-11-10: "we don't need it
there anymore... if we're doing mods directly in the games"): each game's
own MODS screen does all of it, and more (REPORT, TEST, custom campaigns,
the editor; docs/modding.md). The shared code those screens use
(`mods_list`, `mod_report`, `mod_needs`, `mod_install`, `mod_export`) and
its tests stay. The note "N mods on" that stayed on each game's line went
too (2026-11-10, mods by campaign): a plain start mounts no mods, so the
count said nothing true.

## Built (2026-10-30, mac5/launcher-ui)

`frontend/sdl/launcher.cpp` (`sdlfe::run_launcher`), called from
`mw3_main.cpp` for a player's plain start (not `--hidden`, `--frames`,
`--shot`, a chain, `--mission`/`--fly`, `--movie`, `--dialog`, `-nofmv`, a
named install or `--install-from`/`--patch`; `--no-launcher` skips it):
- Its own SDL_Renderer window, always windowed since 1.2.0 (2026-11-20: on the Mac a fullscreen launcher is a
  fullscreen game to macOS, its bundle in the games category, so Game Mode came on and slowed every other process,
  the file picker's among them: 7-12 s to open, about 1 s windowed; gamepolicyd's log showed Game Mode on exactly
  while the picker loaded). The games still go fullscreen.
  an 854x480 (16:9) RGB565 canvas letterboxed into it; a window without
  `--window` is 1280x720. PLAY hands the window to the
  game (2026-10-31): the renderer is freed and `SdlWindow::init` claims the
  same window for its GPU device instead of opening a second one. The
  window is not high pixel density, as the game's never was (its sizes are
  the window's points). `--launcher-play` presses MECHWARRIOR 3 at once
  (for checks); `sdl_program_launcher_window_goes_on_to_the_game`. The
  window's events are flushed at the hand-over, so the launcher's lost
  focus cannot reach the game as a deactivation (program.md, Message pump).
- The install found quietly: mw3.cfg's, `<write dir>/install` (the disc
  install's), the finder's places, a development copy; each through
  `setup::check_install`. None: the setup screen first.
- The main screen: MechWarrior 3 (ready, its version and folder, or "not
  set up yet"), Pirate's Moon greyed, MechWarrior (1989) when its port is
  there (below), SETUP, QUIT.
- The setup screen: FIND (the finder, else a folder picker), INSTALL (a
  disc `find_discs` sees, else a .iso/.cue picker; `probe_source`'s line and
  INSTALL/BACK, then `install_from_disc` into `<write dir>/install`, a
  .cue's music into `<write dir>/music`), the 1.2 PATCH (enabled for 1.0 or
  a mix; a .zip picker, `apply_patch`), the MUSIC (a .cue picker,
  `add_music`), BACK. Each operation on a worker thread with the bar, its
  stage and file, and CANCEL; its summary on the main screen's line.
- Art from `assets/launcher` (beside the exe in a package, the repo's in a
  development build: `REKIT_LAUNCHER_ASSETS_DIR`); the font `assets/launcher/font.ttf`,
  Saira Condensed Bold (SIL OFL, `font-OFL.txt` beside it; from 1.0.4, after
  an Arch player with none of the fixed paths got empty buttons), else a
  condensed system face (Bahnschrift on Windows, DIN Condensed on the Mac,
  docs/linux.md on Linux). A placeholder, as is the title art's "MW3 REBUILD".
- The games are round badges (2026-10-31: the ripple is a circle's):
  `badge_mw3.png`, `badge_pm.png`, `badge_mw1.png` (assets/launcher, ours,
  their prompts in its README), each with its name and line beside it,
  the ripple from the badge's centre.
- Spaces (2026-11-02, the lead from setup.png: "No MechWarrior 3was
  found"): DIN Condensed's space is 2 pixels at 13 and its digits draw a
  pixel past their advance, so a space after a digit vanished. A font
  whose space is under a fifth of its size has each space doubled, drawn
  and measured alike, in the launcher's one text path (`Text::shown`,
  `widen_spaces` in text_fit.h); the gap after "3" goes from 2 pixels to 4
  (the font's own "a g" is 3). `launcher_narrow_spaces_widen`.
- Only the round badges ripple (2026-11-02, after the PC's fresh
  install: the ripple belongs to a circle, as in the original's menus). A
  square plate hovered is brightened and lights its edge in the frame's
  amber (a line, a softer one inside); the rollover sound as before. The
  shot logs what the hovered entry drew (`hover <label>: ripple|edge`),
  and `sdl_program_launcher_screens` checks it on each screen with the
  edge's pixel.
- The ripple is the main menu's own ("much slower than the original
  ripple"): `mech3::menu_ripple_step` (menu_ripple.h), the one SlideButton
  runs (0x00485650): from 20 pixels, 120 a second, the amplitude 7 less 0.3
  a 30 fps frame; drawn by 0x00558dd0. `launcher_ripple_matches_the_main_menus`.
- Pacing: vsync never alone (2026-11-25). macOS does not hold a present back for a window not on screen (behind a
  fullscreen game): 1.5.0 drew some 950 frames a second there, every one with new drawables, and took 25 to 55 GB.
  A frame now takes at least 0.9 of the display's refresh, and a window the system calls covered or minimised waits
  100 ms between frames, any event at once. `MW3_LAUNCHER_UNPACED` (checks) is a present that does not wait.
- Paced by vsync (else a precise sleep to 60 a second). Timed on the reference PC
  (2026-10-31): the first frame drawn 306 ms after the start (art 86 ms,
  the install search 197 ms), shown in a window at 339 ms; 55.9 frames a
  second with vsync, 54.8 with the sleep, the draw 2.6 ms (direct3d11). The
  start was never slow: the old ripple was (80 pixels a second, 2 s long).
  The log gives these at every start and quit.
- The hover ripple went with the cards (2026-11-24). The sounds are the
  launcher's own since b6 (2026-11-26; assets/launcher/README.md, how they
  were made): `hover.wav` at 0.7 when the hovered or focused button changes
  and `click.wav` on a press, the gains of the main menu's (sounds.zrd's
  MAINMENU set), through an SDL audio stream, from the first screen with no
  install needed. Before, they were the game's own sfx_button2.wav and
  sfx_button6.wav, read from the install's soundsL.zbd or soundsH.zbd (none
  without an install). None with `--nosound`; `MW3_LAUNCHER_MUTE` plays them
  at no volume (checks). `sdl_program_launcher_plays_the_menus_sounds`.
- Mouse, arrows/Tab, Enter/Space, Escape (back, or quit on the main
  screen).
- The first start's notes (2026-10-31): with no `install=` in mw3.cfg yet
  (PLAY saves one) and something to say, the launcher opens on BEFORE YOU
  PLAY, then OK to the main screen. The notes (`launcher_notes`,
  launcher_notes.cpp) are the start's in the launcher's words: 1.0 data or
  a mix (SETUP can apply the 1.2 patch), files of no known version, and no
  music (SETUP's ADD THE MUSIC, or a rip as track02.ogg ... in the write
  dir's music; the folder shortened to fit). Logged on every start. Before
  this, a player who came through the launcher never saw them: the install
  it hands over is not a searched one, so the message box after it
  (mw3_main, still there for `--no-launcher`) did not show.
  `launcher_first_start_notes`.
- `--launcher-shot FILE [--launcher-screen main|setup|work|notes]` draws one
  screen into a BMP; `sdl_program_launcher_screens` checks the four.
- `MW3_LAUNCHER_STATE=<file or folder>` (checks, BT-195) writes a line of JSON each time something changed: the state a
  page will read (re-kit's docs/plan-launcher-pages.md, 2.2), the question on screen, WHAT'S NEW's notes and, under
  `shown`, every word and button the screen has then. A folder gets a file a run. Without it the state is never filled.
  `tools/launcher/state_check.py <file or folder>...` draws each screen again from the state alone and compares it with
  `shown`; `tools/launcher/shots.sh` writes one beside each picture. `launcher_state_says_what_every_picture_shows`,
  `launcher_state_says_what_a_run_shows`. Any test that starts the launcher can be run with the option set. A new word
  on a screen needs its place in the state and in state_check.py.

## While a game runs (2026-11-26)

The launcher stays open beside the games it starts (the owner, 2026-11-26: "just keep the launcher open. if they
want it closed they can close it."; no setting: a `game_start=` line an earlier build wrote to mw3.cfg is ignored).
A game's own setup (mw3 or mw3pm started alone) is not the launcher: it is the game's own, and closes once its game is up.

- Each game started is a run of its own (the kit's `core/runs.h`, one a game): its panel's PLAY says RUNNING, grayed, until
  its process exits; the other games start as usual. MechWarrior 3 and Pirate's Moon count as running from their
  first frame (the ready file, as below; input is ignored before it, as it always was); a kit game and MechWarrior 1
  Remake, which have no first-frame signal, from their start (until 2026-11-26 the launcher hid for them and blocked
  until they exited).
- At the first frame the status line says "<game> is running."; the game is let to the front on Windows
  (`allow_foreground`, FIX (A) W4; now for the kit games too). A game's end: "<game> closed." (or its error), its
  PLAY back, a kit game's status asked again, and the launcher raised once no game runs.
- UPDATE (the split's arrow) for a running game waits for its end: "<game> updates when it closes",
  begun by the run loop once the game exits and nothing else is being done. UPDATE ALL leaves a running game out
  (its row can't be ticked; one started meanwhile is skipped, "it's running"). The game's page keeps its buttons grayed while it runs (no
  CHANGE, UNINSTALL or UNLINK under a running game).
- Pacing while a full-screen game covers the launcher (1.5.1's rule, Built below): a window the system calls covered,
  minimized or hidden waits 100 ms between frames; with a game running, so does a window without the input focus,
  so the rule holds where the system does not report the cover (Windows under an exclusive full-screen game).
- A Windows game that starts itself again (a MODS campaign's restart, `kStartedAgainExit`): the game goes on as a
  process the launcher did not start. The launcher stays and says "<game> started itself again: it runs on, but its
  panel can't follow it." (PLAY is then live again: the restarted process does not tell the launcher its id; a later
  game build could, beside the ready file.) A game's own setup closes, as before.
- Quitting the launcher while games run leaves them running. An AppImage-mounted game (`in_own_mount`, a game
  beside the launcher in its AppImage): the launcher never ends from under it; a quit waits for it hidden
  (`mount_wait`, FIX (A)), and its crash box is the launcher's.
- No AppImage's variables reach a program the launcher starts (2026-11-28, from bt dev 3's Revenge, whose install
  kind trusted APPIMAGE and took itself for the launcher's AppImage: its folder guess, and its UPDATE aimed at ours).
  At its start `keep_appimage_from_children` takes APPIMAGE, APPDIR, ARGV0 and OWD out of SDL's environment, which
  every started program gets (games, their `--status`, `--setup` and `--update`, Setups, tools), and drops each entry
  of another variable that points into APPDIR (LD_LIBRARY_PATH's, PATH's, XDG_DATA_DIRS'; one left empty goes). The
  launcher's own `getenv` keeps them (its self-update, `in_own_mount`). A program inside its own mount (MechWarrior 3
  alone's AppImage: mw3 beside the launcher is that AppImage) gets them back (`ChildEnv`). The log names what was
  taken: "kept from the programs it starts (the AppImage's): ...". Test:
  `sdl_program_launcher_keeps_the_appimage_from_its_games` (a stand-in writes each call's environment).
- Every program the launcher starts is told so (2026-11-28): `RE_LAUNCHER` is set in SDL's environment at its start,
  to the launcher's version. re-kit and the games read it as non-empty: no start-up update check or prompt of
  the game's own, no setup hint, the original files left to the launcher. No launcher before 2.3.0 set it, so the games
  it started ran their own check and could show their own update prompt. And `MW3_LAUNCHER_WATCHES` is set ("1")
  only for a game run from this AppImage's own mount, the one case where the launcher shows the crash box; otherwise
  it is unset. FIX (bug): it was set to "", which the games read as set (`getenv` non-null), so a game run from its
  own folder crashed with no box from either program. Test: `sdl_program_launcher_tells_its_games_it_started_them`.
- A game's update, said to it (2026-11-29, launcher 2.3.1): a game this launcher installed is started with
  `RE_UPDATE_AVAILABLE=<full tag>` when this run's check found a newer release of it (its card's UPDATE). re-kit's
  in-game corner then shows UPDATE AVAILABLE and sends the player back here (the kit takes it only under `RE_LAUNCHER`,
  only for that game's own tag prefix, only when newer). Nothing is given for a game that is up to date, whose check
  failed or has not answered yet, one beside the launcher (not its to update), or one with no release tag. A value
  given to the launcher itself never reaches a game: it is unset at the start and logged as not passed on. Logged per
  start: `RE_UPDATE_AVAILABLE=<tag> for its start`. Test: `sdl_program_launcher_tells_a_game_its_update` (an
  installed Inception, newer and current; breaks caught: the tag given whatever the check found, the inherited value
  kept).
- On Windows, a code page other than UTF-8 is said once at the start (re-kit's `code_page_note()`: Windows
  before 10 version 1903 ignores the manifest's UTF-8 setting, and a folder or file name outside the code page, such
  as the user's own name, will not work). Nothing is logged on UTF-8 or off Windows.
- A kit game's output (2026-11-28): its stdout and stderr go to `<key>-output.log` in the launcher's data folder
  (replaced each start; until then the game inherited the launcher's own log). When it exits, its last 40 lines are
  copied into mw3launcher.log after "<game>'s last lines (<file>):". A non-zero exit within 10 s of its start
  (`kEarlyExitSecs`: its files or settings, not a crash in play) puts its last line on the status line, "<game>
  stopped at its start: <line>", and opens its own setup screen (its files, then PLAY), if the player is on the
  main screen or a game page. Later errors still say "closed with an error (N): see its log." (until 2026-11-28 every
  error did, which said nothing of why). MechWarrior 3 and Pirate's Moon (install matrix G4, the same day): a
  non-zero exit before their first frame quotes the last line of their mw3.log in their own data folder, only when
  that file was written since the start (an earlier run's is never quoted: "see mw3.log" then), and opens GAME FILES.
- A game removed outside the launcher while it is open (install matrix G5, 2026-11-28: Add/Remove, its folder
  deleted): PLAY and its page look for it again first (`gone`) when its program file is gone, so the page shows what
  is here now (DOWNLOAD, LINK) and PLAY starts nothing; "<game> was removed outside the launcher: it is not installed
  now." Before, it was noticed only at the next start, and PLAY said "did not start".
- A kit game whose status could not be read (2026-11-28: Revenge started while its status read "',' or '}' expected
  at 218"): PLAY asks again and presses again once it answers; still unread, its setup is offered instead of a
  plain start. The cause was SDL 3.4.20 on Windows: a pipe read smaller than its 1024-byte read-ahead goes through
  it, and when the pipe then has no more, what the read-ahead held is dropped (`windows_file_read`'s FIXME), so
  256-byte reads gave back the first 256 bytes of a 334-byte status. Child output is read 4096 at a time
  (`kPipeRead`, sdl_update.cpp; sdl_games.cpp's readers already were).
- Tests: `sdl_program_launcher_starts_mw3_as_its_own_program` (stays open, quits at the game's end with
  --launcher-play), `sdl_program_launcher_stays_when_the_game_fails_or_is_slow` (the restart before and after the
  first frame), `sdl_program_launcher_waits_for_the_game_in_an_appimage` (a quit leaves the game; in an AppImage it
  waits), `sdl_program_launcher_says_why_a_game_failed_at_its_start` (the last line and the files screen; a good
  close says neither), `sdl_program_launcher_says_why_mw3_failed_at_its_start` (this run's log, an earlier run's,
  a failure after the first frame), `sdl_program_launcher_sees_a_game_removed_while_open`,
  `sdl_program_launcher_never_plays_an_unread_status`, `sdl_update_reads_a_programs_whole_output`
  (334, 700 and 5000 bytes through `run_program`; its proof is on Windows).

### Starting programs (2026-11-30)

Every program the launcher starts (a game, its `--status`, `--setup` and `--update`, curl, hdiutil, gio) goes through
`create_process` (sdl_update.cpp): one start at a time, and tried again up to four times, 10, 20 then 30 ms apart,
when the spawn itself failed ("a program did not start (...): tried again" in the log). The cause, found in a
player's Mac log ("chi: status no answer (it did not start (posix_spawn() failed: Bad file descriptor))"): SDL's
POSIX spawn lists every descriptor open without close-on-exec (on macOS by trying each number up to the open-file
limit) and asks the child to close each one. If another thread closes one of them first, macOS fails the whole spawn
with EBADF. That thread can be another start (its pipe is made before close-on-exec is set, and its write end is
closed once its child runs) or any file read meanwhile. At the start every game's status is asked at once, one
thread each, so a game could be left unasked for the whole session. The lock removes the first kind and the retry
covers the second. Test: `launcher_status_checks_at_once_all_start` (eight checks at once, 25 rounds, a thread
opening and closing a file meanwhile: 14 of 200 failed before; with the lock alone, 7). SDL's message names `errno`,
not the error `posix_spawnp` returns, and its scan leaves `errno` at EBADF (each closed number it tries), so the words
alone prove nothing. The reproduction does: the failures come only with starts at once, and stop with the lock and
the retry.

**Files marked close-on-exec before each start (BT-131, 2026-12-17).** The lock and the retry left about one Mac start
in three tried again at a player's open-file limit (256). Interposing `posix_spawnp` for an experiment showed it
really returns EBADF. The files were mostly the launcher's own: the main thread opening `font.ttf` and `font_body.ttf`
and writing `launcher-version.txt` at the start while the status checks start on their threads. So before each start,
under the lock, `keep_files_from_children` marks every descriptor open above stderr close-on-exec. The list comes from
`/dev/fd` (`/proc/self/fd` on Linux), which holds only open descriptors, so it is quick. SDL's walk then skips them,
and one closing mid-start no longer fails it. Children never meant to inherit them (that is why SDL closes them);
what a start hands its child goes by SDL's `dup2` onto stdin, stdout or stderr, which clears the mark on the child's
copy (a game's output file), and no start hands one over by number. Measured, launcher starts at limit 256 with three
games' statuses asked at the start, alternating runs: 30 retries in 23 of 60 starts before, 5 in 4 of 60 after; none
failed outright either way. What is left is a file opened after the marking and closed before the spawn, and the retry
covers it. The complete fix, if it ever matters: a spawn of our own on the Mac with `POSIX_SPAWN_CLOEXEC_DEFAULT`
(the child closes every descriptor not named, so there is no list to go stale), in place of SDL's for POSIX starts, in
the launcher and the kit. The kit's `stop_inheriting` does the same marking for its own starts (it clears inheritance
on Windows). Tests: `launcher_keeps_its_files_from_children`, `launcher_starts_first_time_while_files_close` (the race
is rarer there than in the launcher: it says its retries).

On Windows (2026-12-01) SDL starts every child with `bInheritHandles=TRUE` and no handle list, so the child got a
copy of every inheritable handle the launcher had open, and files opened the C runtime's way (`fopen`,
`std::ofstream`) are inheritable. A child started while the portable self-update wrote a staged file held that file
for its whole life, and the rename failed "used by another process" (a release gate, 12-01). `create_process` now
starts through the kit's `rekit::sdl::create_process`, which first clears the inherit flag on every handle the
launcher holds; SDL makes the child's own pipes inside the start, so the child gets those and nothing else. Kit test:
`sdl_child_holds_none_of_the_programs_files`; the launcher's `sdl_update_child_holds_none_of_the_launchers_files`.

### The day a game was last played (BT-214)

The day of each game's last PLAY is kept in `last-played.txt` in the launcher's data folder (`<key><tab>YYYY-MM-DD`, the
computer's own date), for the web pages to show and sort by. **It stays on the player's computer: it is never sent, and
no report, count or log line has it.** It is apart from the report's own dates (The report, below). CONFIGURE is no
play. A missing, damaged or future date counts as never played. Checked by the kit's `launcher_core_played_keeps_the_day`
and `launcher_keeps_the_day_a_game_was_played_to_itself`.

## The two programs (2026-11-01, the launcher split; games-layout.md)

`mw3launcher --version` prints the build's version on one line and ends with 0, as `mw3 --version` does, before
anything is opened or made (2026-11-11: a package check wants all three programs' versions without a window;
`sdl_program_launcher_says_its_version`).

- `mw3launcher` (`launcher_main.cpp` over the same `launcher.cpp`): the
  main icon. Windows: mw3launcher.exe, "BattleTech launcher" in its version
  resource, no console in any build (its output in the write dir's
  mw3launcher.log; the game's stays mw3.log); the installer's main and
  desktop shortcuts, "MechWarrior 3", start it; "MechWarrior 3 (no
  launcher)" in the Start menu starts mw3.exe. Mac: "MechWarrior 3.app"'s
  own executable (CFBundleExecutable), mw3 beside it in Contents/MacOS.
  Linux: the AppImage's entry (mw3.desktop's Exec, its Name "MechWarrior
  3"). The installed names are the game's (2026-11-01); the release
  files keep MW3-Rebuild-... (release.md).
  Each package script checks both programs are in it.
- MECHWARRIOR 3 starts `mw3` beside it (its own folder: `_NSGetExecutablePath`,
  `/proc/self/exe`, `GetModuleFileNameW`; `MW3_GAME_BIN` for checks) as
  `mw3 <install> [--write-dir D] [--windowed | --window WxH] [--nosound]
  [--hidden] --ready-file F`, saving the install to mw3.cfg first, with its
  own stdio (none: the game writes mw3.log itself; the launcher's log pipe
  in its stdout would hold the launcher's exit until the game's). The
  launcher stays on screen ("Starting MechWarrior 3...", input ignored)
  until the game writes F at its first frame with a swapchain image
  (`sdlfe::mark_ready`, sdl_render3d.cpp), so the switch shows no empty
  moment, then stays open beside it (While a game runs, above; from
  2026-11-01 to 2026-11-26 it **closed** there, the game running on alone). A failed start
  leaves it up: a game that exits first has its exit code on the status
  line; no first frame in 20 s says so on the status line ("has not shown
  a picture yet") and the launcher keeps watching, closing at the frame if
  it comes. `--hidden` keeps its window unshown and goes on to the game
  (checks); `MW3_LAUNCHER_READY_MS` shortens the 20 s for them.
  While the game works before its first frame it says what it is doing in
  F.status (`sdlfe::set_ready_status`: its first start's movie import,
  "Importing your movies (first start only)..." with the count when the
  importer gives one, then "Starting MechWarrior 3..."; removed at the first
  frame). The launcher reads it four times a second and shows it on its
  status line in place of the 20 s "not shown a picture yet" (
  2026-11-02: a first start sat a minute on "Starting MechWarrior 3...").
  Test: `sdl_program_launcher_shows_the_games_status`.
  Tests: `sdl_program_launcher_starts_mw3_as_its_own_program` (the
  launcher's process ends at the ready file, the stand-in game still
  running) and `sdl_program_launcher_stays_when_the_game_fails_or_is_slow`.
  MechWarrior (1989) is unchanged: it has no ready signal, so the launcher
  hides until it exits, as below.
- The gap, measured (the launcher's log: "the game's first frame N ms after
  MECHWARRIOR 3 was pressed"; the game's: "first frame shown N ms after the
  start"): Mac, the app, 1.94 s, of which the game's own start 1.76 s (a
  development build: SDL and mounts 0.20 s, the data version 0.08 s, the
  window and GPU device 0.30 s, the original's start-up to its first frame
  1.1 s) and the process's start about 0.2 to 0.45 s. The old one-process
  hand-over saved the window and SDL's start (about 0.5 s) but drew nothing
  either until the game's first frame; now the launcher is that picture.
  Windows: over ssh the game gets no swapchain (windows.md), so the gap is
  to be measured in a desktop session.
- `mw3` started alone: straight into the game when an install is found;
  the game's own setup screen otherwise (the game's code, no longer this
  launcher's: `setup_only` went with BT-194). `--launcher`, `--launcher-shot`, `--launcher-play` and
  `--launcher-mw1` are mw3launcher's now.
- Tests: `sdl_program_launcher_starts_mw3_as_its_own_program` (a stand-in
  game keeps its arguments and writes the ready file: the install, the
  write dir, the window, --nosound, --ready-file; the launcher's first-frame
  and exit lines), `sdl_program_launcher_window_goes_on_to_the_game` (now the
  setup screen's hand-over in mw3: an installed copy picked, the window
  claimed, a frame shown), `sdl_program_plain_start_goes_straight_in_or_to_setup`
  (mw3 refuses --launcher), the screens, sounds and MechWarrior (1989)
  checks on mw3launcher.

## The setup kit's contract (2026-11-21, branch setup-kit)

The shared setup kit (github.com/telltaleatheist/re-kit, `extern/re-kit`)
lets each game answer the launcher on its own, so the launcher need not carry
each game's recipe (DESIGN.md there).

**The rule (2026-11-28): the launcher never sends a game a verb its status
does not advertise.** A game asked a `--setup` verb its kit does not know
started as if run on its own, through every release to 2026-11-28 (a WSL run of
2.3.0 asked the MW1 Remake 1.2.0 `--setup --shared`, and its needs box came
up). What each verb needs in the game's `--status`, checked against the
released games' kits:

| verb | needs | released games without it |
|---|---|---|
| `--describe`, `--search`, `--look`, `--install [--folder]` | `setup` >= 1 | kit before 88411ce (mech3-re 1.3.6, pm-v1.2.8 and earlier, mw1 1.1.1 and earlier, chi 0.1.0): they say no `setup` |
| `--copies`, `--add`, `--first-run` | `setup` >= 1 and `play` >= 1 (both came with 78e1a76) | kit 2f0feb1: mech3-re 1.4.0 to 1.5.2, pm-v1.2.9 and 1.2.10 |
| `--shared [--folder]` | `setup` >= 2 (`kServedShared`, re-kit dev2/served-shared) | every release to 2026-11-28 |
| `--update` (G3) | `update` >= 1 | every release to 2026-11-28 |

A game too old for a verb gets the older path (its own setup screen, "update it
to set up its game files", or straight to the download). From re-kit
dev2/served-shared on, a game answers any `--setup --<verb>` it does not know
"not a setup this game answers" (exit 2) instead of opening its screen, so a
later verb fails safe on it; the rule stays for the games released before.
Checked by `sdl_program_launcher_fetches_missing_original_files_and_names_what_blocks_a_card`,
whose stand-ins start their "game" on a verb they do not serve.

- `mw3 --status`: one JSON line on stdout, exit 0, no window and no log; the
  start's own search (mw3.cfg's `install=`, `<write dir>/install`, the
  installer's places) and `check_install`. `files.state` is `ready`,
  `missing` or `incomplete`; `first_run.pending` lists `movies` while the
  importer has movies to convert.
- `mw3 --setup`: the find screen alone, whatever is found; exit 0 once a pick
  is installed and saved to mw3.cfg, 1 when the player quits it, 2 when SDL
  cannot start. `sdl_program_status_and_setup_answer_the_launcher`.
- `mw3 --setup --describe | --search | --look <pick> | --install <pick>
  [--folder <dir>]` (2026-11-25, docs/launcher-split.md a2): the same asks a
  kit game answers, through MechWarrior 3's recipe (`frontend/sdl/mw3_recipe`:
  map_source's rules named `mech3` and `mech3-pm`, the start's search then a
  disc in a drive, install_from_source). No window; the copy a look finds in
  place, or an install puts in `<write dir>/install`, is saved as `install=`.
  A Pirate's Moon pick is refused in its words. The status says `"setup": 1`;
  the launcher asks it only once MW3 is one of its kit games (a later step).
  The data folder and `rebuild-program.txt` are the kit's too
  (`rekit/data_folder.h`, `rekit/program_record.h`), with the same files.
- Its extras (a3): `--setup --copies` (GAME FILES' list, as find_copies:
  each copy once, the one in use first, what it lacks: music, movies, the 1.2
  patch), `--add <pick>` (ADD FROM MY DISC: what the copy in use lacks, from a
  disc, its image or download; `""` takes the disc in a drive) and
  `--first-run movies` (the importer, as convert_movies; on Windows nothing
  to do). The status also carries `notes` (launcher_notes' and the start
  check's), `user` (the write dir) and `"play": 1`.
  `sdl_program_serves_the_launchers_extras`.
- What the panels need (b2, 2026-11-26): the status looks where the launcher
  looked (`mw3_status_find`): the card INSTALL's folder's `install/` and
  this program's own marked game folder's (`own_game_files`: the mark must
  name `mw3`), mw3.cfg's `install=`, the user folder's `install/`, the
  installer's places, the development copy. A copy from the installer's
  places, or any other while the game's own folder is set, gets the note
  `found by the search, not set up yet` (the kit games' words: offered to be
  copied in, never taken). `--copies`, `--add` and `--first-run` use the same
  copy in use. The start check's warnings come first in `notes`, counted in
  `notes_once` (the launcher shows them once, by `mw3_notes=`'s hash), then
  launcher_notes' every time. `files.lacks` says what the copy lacks
  (`music`, `movies`, `the 1.2 patch`) from the code its `--copies` row
  uses. `--status` wins over `--setup` and its asks, in any order: a
  launcher's child never reaches a screen. `sdl_program_status_finds_as_the_launcher`.
**MechWarrior 3's and Pirate's Moon's panels from their status (b2,
2026-11-26).** The launcher asks every game's `--status`: MechWarrior 3's
with its own user folder (they share it), Pirate's Moon's with `pm_wd()`,
the kit games' as before. MechWarrior 3's and Pirate's Moon's programs are
asked only when their file carries our program version (the tag the panels'
"program" words come from): a file without one, a script or not ours, is
never run, as before. At the start all are asked at once, each on its
own thread, beside the fonts and the Vulkan check, and collected where the
checks of the files were (`status_collect`), so the first frame has every
panel's lines and nothing flickers. Measured on the Mac (a shot, five runs):
the first frame at about 1.16 s with both programs answering, 3.2 s with
neither (the older path's own checks, Pirate's Moon's search the slow part);
Pirate's Moon's ask adds nothing. After the start a status is asked again
when something changed: an install, an update, an uninstall, a link, the
game's end, its files copied in or added to, the data folder moved, a game it
needs found or gone (BT-211: on its own thread, the last answer shown
meanwhile; until then once a frame, the picture held still). From
the status: the copy in use and its data (`find_install`, `find_pm`; the
note `found by the search, not set up yet` makes it an offer), what it
lacks (`files.lacks`: the panel's "no music" and the like), the notes (the
start check's `notes_once` hashed under `mw3_notes=` / `pm_notes=` as
before, so saved hashes stay valid; the music's folder shortened to fit).
A copy that only `pm_install=` names is still looked at by the launcher.
MechWarrior 3's start check is the status's too: its notes come as
`notes_once`; a copy it refuses (no Mech3Msg.dll) is started and mw3 says so
in its own box, as before, but the launcher's log no longer has the check's
"cannot start" line on that path.
**The older programs' path:** a status without `"setup": 1` (a game
released before), no answer, a program without our version, a copy in use the status does not name, and
mw3's own find screen and mw3pm's own start (no program of their own to
ask) keep the launcher's own checks (`find_install_older` and the like),
unchanged; they end at b6 (docs/launcher-split.md). Panels and PLAY are
otherwise the same code; MechWarrior 3 and Pirate's Moon become kit games
(their GAME FILES and PLAY through the game) at b3 and b4. Tests:
`sdl_program_launcher_panels_from_the_status` (stand-ins answering as the
games do; the older path's hash equal to the status's), the launcher tests
through the real mw3's status and setup (`kAsksAsMw3` and `kVersionLine` in the
stand-ins; Pirate's Moon's stand-ins carry no version, so they test the
older path).

**A status unknown is not an older program (1.7.1, mech1-remake-re #2,
2026-11-26).** Launcher 1.7.0 told players with Remake 1.1.3 that it was
"older than the launcher": its status had not come, and no status was taken
for no served setup. Three ways it had none: a Linux AppImage the player
downloaded and the launcher linked carries its version only inside its
packed files, so it was never asked; an ask past 10 s (a first start under a
virus scan, a slow disk) counted as none; any other failure (it did not
start, it exited with an error, it printed no status) was folded in, the log
saying only "no answer". Now:
- An AppImage linked is asked when its own `--status` said it is the game
  (`find_link`'s `identify`, which runs AppImages): `may_ask`. Its version
  in the panels comes from that answer too (`program_tag`).
- `kit_status` says why it had none (`it did not start`, `no answer in 10 s:
  stopped`, `it exited 1: ...`, `no status in its answer: ...`, its status
  unreadable, `not asked: its program file carries no version of ours`), in
  the log line `games: <key>: status no answer (<why>)`.
- Its answer is read whatever else the program prints (2.1.1, mech1-remake-re
  #2): the launcher merges the program's errors into its output, and the game
  points its own stdout at stderr while it builds the status, so a line
  holding a `{` before it (a log line) shifted the old slice, first `{` to
  last `}`, and every status failed with "',' or '}' expected". The object
  is now found from the writer's own start, `rekit::status_json`'s
  `{"kit":` (the last one), to its matching `}` (strings skipped), the old
  slice only when there is none. A served setup's messages need no change:
  only its stdout is read, each whole line parsed, any other line passed
  over. Checked by `sdl_games_reads_a_status_among_other_text`.
- The Remake's start ask runs on its own thread (`ask_later`, 30 s), its
  panel "Checking the Remake..." meanwhile; the first frame no longer waits
  for it. MechWarrior 3's and Pirate's Moon's start asks still run beside the
  fonts (10 s); one that gave none is asked once more on its own thread.
- PLAY (or GAME FILES, ADD FROM MY DISC and the other `older_game` callers)
  on a game whose status is unknown asks it again on its own thread, with
  "Checking <game>..."; once it answers, the PLAY is pressed again. One that
  still gives none says "<game> did not answer the launcher (see
  mw3launcher.log)" and nothing about updating. Only a status that came
  without `"setup": 1` is older (`older_game`, `mw1_too_old`). The panels
  say "Checking ..." or "did not answer: PLAY asks again" instead of
  "Update it".
- A panel's lines never ask (a program that hangs would hold every frame);
  an event (PLAY, a run's end, an install, a link) does.
- Since BT-211 every ask is on its own thread (the kit's `core/games.h`):
  - PLAY for MechWarrior 3 and Pirate's Moon asks what the game says now, as
    before, but its button says CHECKING... meanwhile. Any other press, Escape
    or a file dropped leaves it, and an answer more than 5 s after the press
    starts nothing while the window is out of sight ("... is ready: press
    PLAY.").
  - A game that failed at its start is asked first; its game files are
    offered then, unless the player has moved on.
  - Work that changed a game's files (`Jobs::finish`) ends once the game has
    answered, its bar up until then.
  - An install, an update, an uninstall or the data folder's move first stops
    that game's ask, by the program's own handle. One that won't end within
    6 s: nothing is changed, and the status line says why. PLAY waits while a
    background update is being put in place.
- A quit does not wait for an ask on its thread: its answer is its own
  (`core::Asked`), and its program is stopped with the curls (`stop_asking`,
  `run_program`'s `quits`), the launcher waiting at most a second for that.
- A link to a copy older than one found elsewhere (the program's own record,
  a Setup's, Applications) moves to the newer one (`find_link`); before, a
  link kept the older copy asked after the player installed a new one.

`MW3_STATUS_SECONDS` (checks) sets every ask's limit. Test:
`sdl_program_launcher_says_an_unknown_status_is_not_older` (stand-ins: a
Remake without our version, one too slow, one slow only the first time, a
linked AppImage, one without a served setup; MechWarrior 3 slow at the
start, and one without our version).

**GAME FILES through the game (b3, 2026-11-26).** MechWarrior 3's and
Pirate's Moon's GAME FILES keep their own screens (the find screen's words
and buttons, the copies list, USE THESE GAME FILES?, the notes, NO MUSIC
ADDED), and what the screens do underneath is asked of the game's program
when it answers for its files (`files_served`, the status's `"setup": 1`),
each ask with its user folder (`--write-dir`): the copies list from
`--setup --copies`, a disc in a drive from `--search` (its copy is the
status's already), a pick looked at by `--look` (the user folder's own copy
taken in place, anything else on the plate with the game's words), GO's copy
by `--install <pick> [--folder]` (the launcher claims the folder first, as
before, so a folder of someone else's is refused before anything starts; the
game claims it too), ADD FROM MY DISC by `--add`. The game saves `install=`;
the launcher asks its status again after each. `--add` says only whether it
worked, so NO MUSIC ADDED comes from the status: the music wanted before and
still wanted after (never for a stopped add); the movies an add brought are
converted when the status has `pending: ["movies"]`. The launcher still
removes its own earlier copy when GAME FILES moves to another (marked
folders only); that moves into the game's `--install` at b6. The older path
(no program to ask: mw3's own find screen, mw3pm's own start; an older
program) is unchanged. Test: `sdl_program_launcher_game_files_through_the_game`
(the real mw3's `--add` with a cue sheet's music, a data-only image and a
stopped add; a scripted mw3pm's look, install, copies and adds); the stand-ins
pass `--setup` to the real mw3 (`kAsksAsMw3`).

**PLAY through the game (b4, 2026-11-26).** Before MechWarrior 3 starts,
the movies its status lists as pending (`first_run.pending: ["movies"]`)
are converted by the game, `--setup --first-run movies`, on the same work
screen (CONVERTING THE MOVIES, its stages "Converting the movies (K of N)"
as before; every step the game sends is shown, a quick one's too), unless
this launcher was told not to (`--no-import`, `MW3_NO_IMPORT`). The same
after ADD FROM MY DISC brought movies. mw3's status counts them as the
launcher did: the copy's own and those in the media folder's `video\`, and
only with the importer beside the program. The start options `play: 1`
names were already passed (window, sound, hidden, the user folder, the
ready file, and `--no-import`); the copy in use is passed too, until b6
settles how the game's own find and the status's agree
(docs/launcher-split.md, b6). Each work screen's stage is logged once
(`work stage:`) for the checks.

**A kit game's files, on the launcher's screens (2026-11-24).** "I thought we
manage the setup kits from the launcher": PLAY on Inception opened Inception's
own setup window. A game whose status says `"setup": 1` answers `--setup
--describe | --search | --look <pick> | --install <pick> [--folder <dir>]`
with JSON lines (the kit's `rekit/sdl/setup_serve.h`; `sdlfe::games::kit_setup`
runs it, a "cancel" line on its stdin for CANCEL). PLAY with its files missing
opens the find screen with the game's words; FIND THE GAME is its search, then
the picker; any pick goes to the game as it is (it knows what a pick holds);
the find's plate, INSTALL and CHANGE FOLDER as MW3's, the default being the
folder its DOWNLOAD picked, else the game's own. Installed, its status is read
again and the game starts. GAME FILES after its PLAY, and its page's GAME
FILES CHANGE, open the same screens without starting it (`open_kit_files`;
the search is the kit's `core/finder.h`, whose `game()` says whose the screens
are). A game without it is started plain, its own setup opening as
before. The recipe stays the game's. `--launcher-screen chifiles` draws it.
Check: `sdl_program_launcher_sets_a_kit_game_up` (a stand-in).

**The find screen's room (2.7.0, BT-237, BT-243).** `launcher.rcss` places its rows for three lines of words and one
big button. The kit's `LauncherUi::make_room` (`launcher_ui.cpp`) fits the rest in: the words' box grows to six lines
and moves what is under it down, and a row that would lie on the one above moves down to clear it (through 2.6.2
FIND THE GAME lay under PICK A FILE and PICK A FOLDER when DOWNLOAD THE GAME FILES was over it). Rows that would then
reach BACK take the empty room under the words first, then lose height, and their second lines where those no longer
fit. "In use: ..." is one line, cut in its middle with the last name of the path kept whole (`rekit/name_kept.h`). A
game whose `--describe` says `"folders": false` has no PICK A FOLDER. Checks: the kit's `one_family_tests`, built with
this repo's assets (`one_family_find_screen_no_button_over_another`: every mix of buttons, words and status, in four
window sizes); a shot of the screen logs where its box, its status and its buttons are drawn (`box .find ...`).

## Open

- The working title ("MW3 REBUILD" on the title art) and the font: ours.
- The calls are Mw3 dev's `mech3::setup` (game_setup.h, mac4/setup-api).
- Once the GUI-subsystem build lands, mw3.log is the only console.

## Updates (planned 2026-11-10; 2026-11-09, no signing)

CHECK FOR UPDATES in the launcher, the same flow on all three platforms, never
the settings folders (MW3's, PM's, or where their pointers lead): only the
program files are replaced.

1. **Check**: GitHub's releases lists of both homes of the package
   (`api.github.com/repos/telltaleatheist/mw3-re/releases`, the hub every
   copy up to 1.2.1 asks, and `.../mech3-re/releases`, MechWarrior 3's own
   repo after the split; 2026-11-21), merged (one not answering is
   fine; the check fails only when neither does), the highest
   bare `vX.Y.Z` tag of the releases that are neither drafts nor
   prereleases (`pm-v*` game releases and anything else left out; lead
   2026-11-10: not the Latest flag, which anyone may set otherwise), compared
   with the launcher's own tag (`MW3_VERSION`, numbers part by part; a build
   between releases counts as its last release). Fetched with the
   system's `curl` (macOS, Linux, and Windows 10 1803+ ship it: no new
   library, and its HTTPS is the system's), run as a child with no shell, a
   time limit and its arguments an array; a small JSON reader for the fields
   needed (`tag_name`, `draft`, `prerelease`, `body`, `assets[].name`,
   `assets[].browser_download_url`). The individual games' downloads may sit
   on the same release as extra assets: only the platform's package asset is
   taken. Since 2026-11-21 (each game released on its own repo, its
   builds bundled into the launcher's package on mw3-re) a release counts
   only when it holds this platform's bundle (`MW3-Rebuild-...`), so a
   game's own release on mech3-re (MW3-alone downloads) is never the update;
   a game repo's release and the hub's bundle carry the same version, so the
   1.2.2 copies (which still take the highest tag of either) find the
   bundle first, on mw3-re, read first. `MW3_UPDATE_API` names another URL for
   checks (a `file://` JSON). Tests: newer, same, older, a dev build, no
   network, a broken answer: each said in plain words.
   **Done (2026-11-10):** `upgrades::update` (`parse_releases`, a small JSON
   reader; `package_tag`, `newest_package`, `compare_versions`, `judge`) and
   `sdlfe::curl_get` / `check_for_updates` (`frontend/sdl/sdl_update`; curl
   found at Windows' System32\curl.exe or /usr/bin/curl, never through
   PATH; `--proto =https`, `file://` only for `MW3_UPDATE_API`). UPDATES on
   the main screen (since 2026-11-24 CHECK FOR UPDATES, below) asked on the worker and
   said the verdict on the status line. Checked once against GitHub's real
   list: v1.0.5 the newest package, this build up to date. Tests:
   `update_reads_the_releases_list` (escapes, \u, a surrogate pair, four broken
   answers), `update_picks_the_newest_package_release` (drafts, prereleases,
   pm-v*, rc tags, 1.10 above 1.9), `update_compares_versions` (a dev build
   counts as its release), `update_says_what_it_found`,
   `sdl_update_fetch_by_curl`, `sdl_program_launcher_checks_for_updates`.
   Breaks: drafts kept, rc tags taken: each caught.
   **At every start (2026-11-23: so new games, features or a reworked
   look reach players):** the same check runs quietly on a thread of its own
   (`start_self_check`, collected each frame by `take_self_check`), both
   repos in both homes as CHECK FOR UPDATES asks them. The main screen never waits on
   it and it never prompts. A newer release turns the bottom left's CHECK FOR
   UPDATES into UPDATE ALL (N): amber, and pulsing slowly while it waits
   (2026-11-29 UPDATE AVAILABLE <v>; from 2026-11-23 a separate button in the
   header's top right; 2026-11-30 UPDATE ALL (N), below). `updates_button`
   gives the label and the action by state: CHECKING... while asked (not
   pressable), UPDATE ALL (N) once N updates are known (the games' and the
   launcher's), else CHECK FOR UPDATES (after a failed check too, which the
   status line says). Always 176 dp wide, so QUIT never moves: "UPDATE ALL
   (12)" is about 110 dp at the label's 18 dp, inside the 160 dp its padding
   leaves (`launcher_updates_button_by_state` measures it in the font). The pulse (`update_pulse`) is a 2 s sine by
   the clock, not by frames, between #b07414 (the label's dark text still
   4.8 to 1 on it) and #ffb84d. While the button is lit or off, the
   stylesheet's own colours show. `MW3_LAUNCHER_PULSE_MS` holds the clock for
   shots. Pressing it opens UPDATE ALL's box (below). Nothing is downloaded or
   installed until the player presses UPDATE ALL there. The same version, an older one or a failed check
   change nothing; the verdict goes to the log only ("update check at the
   start: ..."). Tests: `launcher_updates_button_by_state` (the states, the
   pulse's cycle and its low point's contrast) and
   `sdl_program_launcher_update_button_pulses` (shots at the low point and
   the top, and with none: the colours only on that button, and only when
   found). A check run (`--hidden`, or
   a `--launcher-shot`) without `MW3_UPDATE_API` asks nothing, so tests never
   reach GitHub or git.owenmorgan.com (unless it is a live check,
   `MW3_LIVE_CHECK=1`); a shot with it asks before drawing.
   `MW3_LAUNCHER_NAV_LATE=1` (checks) runs `MW3_LAUNCHER_NAV`'s steps once
   that check has answered. Test:
   `sdl_program_launcher_offers_its_own_update_at_start` (newer: the footer
   line, the button in the main screen's list after QUIT, reached by the keys,
   never opening anything by itself, nothing downloaded; the same version and a failed check: the footer kept,
   the verdict in the log; a hidden run: nothing asked).
   **CHECK FOR UPDATES (2026-11-24: for a launcher left open for days; was UPDATES):** asks again for the launcher
   and for every game, in place (`recheck`, collected by `recheck_done`; the main screen stays). Games with a newer
   release get their UPDATE beside PLAY; each update found is named on the status line, the launcher last ("Ready to
   update: Pirate's Moon 1.2.5, the BattleTech launcher 2.4.0."); else "Everything is up to date." or what could not
   be reached. Nothing opens by itself: the button turns to UPDATE ALL (N). Test:
   `sdl_program_launcher_rechecks_while_open`. Two checks can run at once, so a temporary file's number is counted
   atomically (they once shared one and an update could be missed).
   **Update all (2026-11-30; replaces the box that offered UPDATE LAUNCHER / UPDATE ALL / NOT NOW):** UPDATE ALL (N)
   opens a box over the games, "UPDATE ALL?": a ticked row per update, "<name> <from> → <to>", the games in the list's
   order and the launcher last ("last: it restarts"). A running game's row is grayed and unticked ("running: close it
   to update"), and so is a game's whose own Setup installed it for all users ("for all users: use its UPDATE", BT-223).
   "Untick any you want to leave for now."; UPDATE ALL (off with none ticked) and CANCEL (Escape). The
   keys and the pad move through the rows and the buttons; a press ticks or unticks. The buttons beneath are off
   while the box is up. Each card keeps its split PLAY | UPDATE.
   Pressed, the box becomes UPDATING: one bar for them all (one `job::Job`, "Updates"; the launcher alone keeps its
   own job), each row waiting, downloading N%, done, skipped (left unticked: "left for now"; started meanwhile:
   "it's running", a guard: while the box is up every button beneath is off and nothing else starts a game, so no
   run of the launcher's begins after the press; already current: "it's up to date already") or failed, with the job's own words
   ("failed: the download arrived damaged, so nothing was installed. Try again"). A failure doesn't stop the rest.
   Each game is installed as its own UPDATE would be, and counted the same way (one request each, `via=launcher`).
   The launcher goes last and restarts; after a failure it waits instead: UPDATES, the rows, "One didn't update, so
   the launcher waits for you: it restarts.", UPDATE LAUNCHER and CLOSE. CANCEL stops the one at work and skips the
   rest ("canceled"). CLOSE leaves "Updated: ... Not updated: ..." on the status line.
   A game the player started outside the launcher (its own shortcut, the program directly) is one the launcher can't
   see: `running()` knows only its own runs, and a game leaves no mark that it runs. Its row is ticked like the rest
   and its update goes in under it: the swap moves the old copy's entries aside and the new ones in, and the game runs
   on from what it already loaded; its next start is the new version. Checked on 2026-11-30: on the Mac in the test
   (the old copy's aside removed), and on Windows by hand with MW3 1.8.x running (every entry of its folder, the
   running mw3.exe, its loaded DLLs and assets/ included, could be moved aside and back while it ran). On Windows the
   running program can't be deleted, so part of the old copy's `.rebuild-gone` can stay behind. A removed copy goes
   file by file with its list, record and staging mark last (`drop_copy`; before 2.6.1 entry by entry), so what stays
   keeps the mark and `mend_folder` finishes it at the next start, install or uninstall; one an older launcher left
   without its mark goes by its name in a folder marked as the game's, never in another. Test:
   `sdl_games_mend_finishes_a_removal_stopped_part_way` (a folder that refuses its deletes stands in for the running
   program).
   The log: "update all: <name> <to>" per row at the box, "pressed UPDATE ALL (N)", "update all: <name> <to>: at
   work / done / failed: <why>", "update all: ended: <each row's words>". The start's self-check still logs "UPDATE
   AVAILABLE <v> (in UPDATE ALL, bottom left)" (the Setup cases read it). `--launcher-screen updatebox` draws the box.
   Checks: `MW3_LAUNCHER_UPDATE_ALL` opens the box once the checks are idle and presses UPDATE ALL
   (`MW3_LAUNCHER_UPDATE_GO` the same for the launcher alone), after `MW3_LAUNCHER_UPDATE_WHEN=<file>` exists when
   set, with `MW3_LAUNCHER_UPDATE_UNTICK=<key>` unticked first; `MW3_LAUNCHER_UPDATE_LAUNCHER` presses the end's
   UPDATE LAUNCHER. Tests: `sdl_program_launcher_updates_all` (three stand-in games and a newer launcher: a failed
   check, an update counted once, a running game skipped, the launcher waiting and then pressed; none failed, one
   unticked: the launcher straight on; CANCEL during a slow download; a game started outside the launcher, updated
   under it), `sdl_program_launcher_update_box_lists_flush_left`
   (the rows read from a shot), `sdl_program_launcher_checks_for_updates`.
2. **The notes and the question**: an UPDATE screen, from 2026-11-10 until BT-214. UPDATE ALL's box took its place on
   2026-11-30; the release's notes are still written to the log as its update begins ("update notes: ..."). An update
   that fails with the box closed, as a page's `update_launcher` can, goes back to the main screen: its words are on the
   status line and UPDATE ALL (N) is there to try again (`MW3_LAUNCHER_UPDATE_ALONE=1` begins it that way in a check;
   test: `launcher_its_own_update_fails_on_the_main_screen`). Tests: `update_notes_as_plain_lines`,
   `sdl_program_launcher_checks_for_updates`.
3. **The download and its check**: the platform's asset
   (`MW3-Rebuild-Setup-<v>.exe`, `MW3-Rebuild-<v>-mac.dmg`,
   `MW3-Rebuild-<v>-x86_64.AppImage`, the packaging's names) and the
   release's `SHA256SUMS`, over HTTPS by curl into the system's temp folder,
   with the bar and CANCEL; the asset's SHA-256 (patch_import's) against its
   line. A mismatch, a missing line or a cut download installs nothing and
   says so. Tests: good, wrong sum, no sums file, cancelled, cut short.
   **Done (2026-11-10):** `upgrades::update::platform_asset` (the games' own
   downloads on the release are other names, never taken), `sums_line` (text
   and binary forms, any case), `sdlfe::curl_download` (to `.part`, renamed when
   complete; no total limit, a minute without data ends it; the bar from the
   file's size against the asset's; CANCEL kills curl and removes the part),
   `download_update` (SHA256SUMS first, then the package, hashed by
   `mech3::sha256_file_hex` a megabyte at a time). UPDATE runs it
   on the worker into `<temp>/MW3-Rebuild-update` (never a settings folder);
   every failure removes the file and says why ("did not match its checksum,
   so nothing was installed", "has no SHA256SUMS", "has no line for ...",
   curl's reason). Tests: `update_picks_the_platforms_package_and_its_sum`,
   `sdl_update_download_and_its_check` (good, wrong sum, no line, no sums, no
   package, cancelled, gone), `sdl_program_launcher_checks_for_updates` (the
   newer release downloaded and checked through the screen, into the test's
   own TMPDIR). Breaks: the sum not compared: caught; a cancel keeping the
   part file: not caught (a local copy ends before the cancel can meet a part
   file; the cancel's words and nothing kept are tested).
4. **The install, each platform's normal way**: Windows runs the new Setup
   (Inno Setup, the same AppId, upgrading in place; the launcher quits
   first); the Mac replaces the whole app (the downloaded DMG attached with
   `hdiutil`, the new app copied beside the old one, swapped in, the old one
   removed only once the new one is in place, the DMG detached); Linux swaps
   the AppImage (`$APPIMAGE`: the new one written beside it, made executable,
   renamed over it). Then the new launcher is started and this one quits.
   Tests: the Mac and Linux swaps on scratch copies (a bundle, an AppImage
   file), a failure part way leaving the old program working; Windows
   compile-checked with the mingw build and played on the reference PC.
   **Done (2026-11-10):** `upgrades::update::swap_in` (copied beside the old as
   .new, the old moved aside as .old, the new renamed in, the old removed last;
   any failure puts the old back; an earlier try's .new/.old cleared); since 2026-11-25 a
   Mac app keeps its own folder and exchanges its `Contents` with the new one's
   in one step (renamex_np RENAME_SWAP; the whole-folder move only where that
   fails), because the Dock follows the folder: renamed to X.app.old it was
   seen as a plain folder, a click listing "Contents". Found on 1.5.1, the disk
   and Launch Services right (an application bundle, one path), so the Dock's
   own memory; the rename as its cause is inferred, not seen happening) and
   `sdlfe::install_update`: Windows starts the new Setup and the launcher quits;
   the Mac attaches the DMG (`hdiutil attach -nobrowse -readonly -noautoopen`,
   and `-noverify` since its SHA-256 was checked (BT-98), on a mount point of our own), swaps its app in for the running one (found
   from the executable's path; only an .app with Contents/MacOS/mw3launcher,
   the new one too), detaches; Linux swaps the AppImage in for `$APPIMAGE`
   (only a file *.AppImage). A copy not run from its package (the build, a
   dev run) refuses in words ("cannot replace itself: ...use the downloaded
   file"). After an install the new launcher starts on its own
   (`start_detached`) and this one quits; `MW3_UPDATE_TARGET` and
   `MW3_UPDATE_NO_RESTART` for checks. Tests:
   `update_swaps_the_program_in_or_keeps_the_old` (a folder, a file with its
   execute bit, a missing new copy, a missing target, a read-only folder: the
   old kept), `sdl_update_installs_the_mac_app` (a real DMG made by hdiutil:
   swapped, detached, the DMG removed, the settings folder beside unchanged;
   not our app and a DMG without one refused), the launcher test (the build's
   launcher refuses to replace itself). Breaks: any target taken, not
   detached: each caught. Windows' branch compile-checked with mingw; Linux's
   is not compiled on this Mac (its package build is the first), and the
   Windows Setup run waits for the reference PC.
   **Windows, run for real (owens-pc, 2026-11-23):** two launcher-only
   packages from package.cmd: the old one from main 09da080e, the new one
   from pc/launcher-self-update tagged v1.3.99 for the run (a local tag,
   deleted after). Both Setups were built from a test-only variant of
   installer.iss: another AppId and name ("BattleTech upgrade test"),
   `PrivilegesRequired=lowest`, a scratch install folder, the
   `MechWarrior 3.lnk` deletes and the desktop icon left out. The PC's own
   per-machine 1.2.0 install, under the real AppId, would otherwise have been
   the one upgraded. User folders: fake BattleTech ones, the real MicroProse
   folder renamed aside and back. The run:
   - the old Setup installed;
   - the old launcher started with `MW3_UPDATE_API` at a `file://` list
     naming the new Setup and its SHA256SUMS;
   - UPDATES, then the UPDATE screen with the notes;
   - UPDATE: "Downloaded and checked", the new Setup started
     and the old launcher quit;
   - the normal wizard (licence, the folder page offering the installed
     folder, tasks, Ready, Install);
   - Finish with the Launch box ticked by default.

   Result:
   - the new launcher opened by itself from the same folder, its corner
     "BattleTech launcher 1.3.99-dirty", its start check saying it is the
     newest;
   - one uninstall entry, now v1.3.99, with the same `unins000`: upgraded in
     place;
   - every user file's SHA-256 the same before UPDATE and
     after the new launcher was up (8 files: mw3.cfg, a pilot, a save, PM's
     mw3.cfg and pilot, rebuild-games.txt, names-utf8.done; the log is
     rewritten by each start);
   - The real install untouched (still v1.2.0).

   Not covered: the admin (UAC) path with the real AppId over an existing
   per-machine install; that needs someone at the PC. Found on the way and
   fixed: since the two homes, every Windows package built on this PC failed
   `check_dist.ps1`, because the user name was inside git.owenmorgan.com's
   API address. It and `check_paths.py` (the kit's `tools/package` since BT-278) now allow the backup's
   addresses, as they allow GitHub's.
5. **the hard rule, checked**: the upgrade test (`sdl_program_package_upgrade_keeps_the_players_files`)
   run through the updater's own swap, the settings folders unchanged by
   hash.
   **Done (2026-11-10):** the test's new program folder is built beside and
   put in by `upgrades::update::swap_in`; the 12 player files (MW3's data
   folder through its pointer, PM's settings folder) kept byte for byte,
   every mw3.cfg line kept, both games started from the new programs. Break
   (the new copy never put in: the old programs started again): caught. The
   Mac's own install (`sdl_update_installs_the_mac_app`) checks the settings
   folder beside the app the same way. Left for the release: the Windows
   Setup's upgrade over 1.0.x on the reference PC (release.md, Windows).

## Updates on their own (BT-136, 2.5.4)

A newer launcher, or a newer release of an installed game, downloads in the background while the launcher is open;
PLAY and everything else stay live. Nothing is replaced while it runs.

**The launcher.** At the start's update check, a newer release is staged (its download checked against the signed
SHA256SUMS as an UPDATE is), then its program is asked `--version` (60 s at most, on the download's thread, ended at
once by a quit; 10 s until BT-199, which a slow Mac could pass while macOS reads a whole new app before its first
start; it must answer the release's version, and the answer writes nothing: no data folder, no log). The stage note `launcher-staged.txt` in the data
folder keeps the tag, the way, the staged copy, the copy it replaces and the program's SHA-256. At the next start,
before the window opens, the program's sum is checked again and the stage put in place:

- **Mac:** the app copied out of its disk image with `ditto` to `<app>.staged` beside the running one (its
  signature, staple and attributes kept exactly; the test checks `codesign --verify --deep --strict` and the same
  Gatekeeper verdict). The two Contents are exchanged in one step (`renamex_np` with `RENAME_SWAP`), the old copy
  set aside as `<app>.old`, and the new program started in its place.
- **Linux:** the AppImage written to `<AppImage>.staged`, then two renames.
- **A portable Windows copy:** the zip unpacked into `.launcher-update` inside the copy, then put in place file by
  file as an UPDATE does (the launcher last, the player's files kept, the zip's `portable.txt` never copied).
- **A Windows install only for me:** the Setup is kept in `staged-setup` and started with `/VERYSILENT /CURRENTUSER
  /AFTEREXIT /REOPENIF=<data folder>\launcher-reopen.txt` when the launcher closes. A start while that Setup runs is
  never left beside it: it writes `launcher-reopen.txt` and quits at once, showing nothing, and the Setup opens the
  new launcher at its end when that note is there (its `[Run]` entry, `--after-update`), taking the note. No copy of
  the launcher ever runs from %TEMP%: the first design had a copy there wait for the Setup, and Windows Defender's
  model quarantined it as `Trojan:Win32/Bearfoos!ml` (a program copying itself to %TEMP% and starting a silent
  installer as it exits looks like a dropper).
- **Left alone:** an all-users Windows install (its Setup needs an administrator), a development build, an app macOS
  runs from a read-only copy, a folder the player can't write. Their UPDATE button stays as before.

A stage is thrown away, the copy untouched, when its program no longer matches its sum, the release is no longer
newer than the copy (updated by hand since), the setting is off, or it was staged for another copy.

**One that failed is not downloaded again at every start (BT-199).** A release that arrived whole and could not be
staged or put in place (no answer to `--version`, a sum that changed, a swap the system refused, a Setup that left the
old version) is noted in `launcher-update-failed.txt` in the data folder: its tag, the copy it was for, how often and
when. The same release is tried again by itself after 1, 2, 4, then every 7 days; a newer one at once. A failed
download, or a quit meanwhile, doesn't count. UPDATE is never held back.

**The restart (Mac, Linux; BT-199).** The new program takes over the process (`execv`). Launchers 2.5.4 and 2.6.0 leave
it their own log's pipe as stdout and stderr, whose reader ends there, so its first line ended it (SIGPIPE): the
launcher closed after its own update and opened at the next click. So every launcher looks at both before its first
line (`live_output`, run_log.h) and puts `/dev/null` where one leads nowhere, which cures the update from those versions
too; and the restart gives back the console's own handles, writes the log to its last line and passes on no open file.
SIGPIPE's own setting is never changed, as the programs the launcher starts would inherit it.

**The clean-up at a start** (`clear_update_leftovers`: downloads over an hour old, the Mac's and Linux's `.old` and
`.new`, a portable copy's files set aside and its `.launcher-update`) comes after a stage is put in place. Until BT-199
it came before, so a portable copy threw its own update away at each start and downloaded it again; only UPDATE worked.
A portable copy's update cut short goes on at the next start, and each file it sets aside is listed first.

**The Setup waits for the launcher (Windows).** Every launcher from 2.5.4 holds the mutex `Local\<launcher
AppId>-running` while it runs. A silent Setup a launcher started (at its exit, `/AFTEREXIT`; its UPDATE, `/RELAUNCH`;
or a 2.3.0 launcher's, from the update folder) waits in `PrepareToInstall`, before Restart Manager looks at the files
in use, until no launcher of that AppId holds it, checking every 100 ms. Without the wait the Setup could start while
the launcher was still closing; Restart Manager then found it, could not close it, and with `/SUPPRESSMSGBOXES`
answered its box with Abort and rolled the install back (seen in case 21 for all users). After 60 s it stops waiting
and Restart Manager's own check goes on: if a launcher still runs then, that check aborts and rolls back, the copy
keeps its version, and the update is tried again a day later (above). Any launcher of the AppId counts, a portable copy too
(it only delays the Setup). Launchers before 2.5.4 hold no mutex, so their Setups don't wait, as before.

**A known edge:** a start in the last moment of the Setup, after it has passed its `[Run]` step, still leaves its
note and quits, and nothing opens. The next start clears the note (and the finished stage) and opens normally, so the
player clicks once more.

**The games.** An installed game whose newer release is out downloads it in the background (one at a time) and is
put in place once nothing runs it: neither the launcher's own PLAY nor any copy of its program the player started
(found by its path: `proc_pidpath` for the user's own processes on the Mac, `/proc` on Linux, the process list on
Windows; nothing that needs an entitlement). A game whose copy still has to move into its folder keeps its UPDATE
button (the move is the UPDATE's). An UPDATE pressed while that game updates in the background says so. UPDATE ALL waits
for it ("updating in the background"), then goes on, the launcher's own update last (until BT-175 the row said "failed:
it could not start" and held that back). CANCEL ends the wait, not the background update. One that only waits for its
game to be closed is skipped (once it has closed, waited for again), and one that fails is tried again as the game's own UPDATE
(`launcher_update_all_waits_for_a_background_update`). A game on the
kit's second update contract gets `--to <version>` after it closes, as its UPDATE does; `--from <file>` (the
launcher's checked download handed over) is for the per-game pass.

**An older version put in from a file stays** (BT-261) until the player presses UPDATE or UPDATE ALL, or a version after the
newest one known then comes out; the install's line says so. Kept in `mw3.cfg` as `kept_<key>=<its version> <the newest>`
(re-kit's `docs/plan-launcher-pages.md`; `launcher_leaves_a_version_put_back_from_a_file`).

**Off:** `update_launcher_automatically` and `update_games_automatically` in `launcher-settings.json`
(docs/launcher-config.md).

Checks: `sdl_update_stages_and_puts_in_place_at_start` (Mac, Linux), `sdl_update_stages_a_portable_copy_and_puts_it_in_place_at_start`
(Windows), `sdl_program_launcher_lives_without_its_output` and `sdl_program_launcher_restart_hands_over_its_output` (Mac, Linux), `sdl_program_launcher_version_writes_nothing`, `sdl_update_finds_a_program_running`,
`sdl_program_launcher_updates_games_in_the_background` (closed, running, off), and `setup_cases.ps1` case 22 (the
Setup at exit, a start while it runs, no copy in %TEMP%, the all-users install left alone; the breaks: a Setup built
`/DNoReopen` opens nothing, one built `/DNoLauncherWait` meets a running launcher and rolls back where the real one
waits). Cases 21 and 22 each fail on any Windows Defender detection made while they ran.

**Free space first (BT-206).** Before a byte is asked for, `no_room` looks at the disks an update writes to: its
download (less what is kept) where it lands, and what is installed beside the old copy, from the catalog's `unpacked`,
else three times the package (an AppImage: its own size). Folders on one disk count together, with the kit's spare
(`rekit::space_spare`, 64 MB). Too little: UPDATE says how much is needed and how much there is, a background one only the
log; it isn't an update that failed, so the next start looks again. `MW3_FREE_SPACE` stands in for the free bytes.
A game's download is looked at in the same way (BT-260), with what every other download has yet to write (`sdlfe::Room`).
Without the catalog's `unpacked` a game counts its file's own size once more, not three times: nothing is kept out by a guess.
`catalog_latest.py` writes it for every game's files that a launcher takes (BT-269), taken from the packages by
`extern/re-kit/tools/list/unpacked.py`: a zip's files, what the launcher copies off a `.dmg`, and an AppImage's files, as a game's
AppImage is unpacked. What the list says of a file already stays. Launchers before this one pass over the field
(`check_old_launchers_take.py --field unpacked`: 2.3.0, 2.5.3 and 2.7.0). Checked in the whole launcher by
`tests/launcher_pages/new_pages.py`'s `room_by_the_list`.

**A stopped download goes on (BT-206).** The launcher's own update keeps its part in `launcher-download/` in the data
folder: `<file>.part`, and `<file>.part.txt` with the whole file's sum and size. A quit, a crash or a lost connection
leaves it, and the next download, in the background or UPDATE's, goes on from its end, only for the same sum and size.
- **The whole file's sum decides**, whatever was kept: a file gone on with that has another size or sum is got once
  more from its start, and only that one can be called damaged.
- CANCEL, a finished file, a damaged one, one taken back and a full disk keep nothing. A part nothing went on with for
  14 days goes at a start.
- A crashed launcher's curl goes on by itself: while the part still grows, the next launcher waits (`take_kept`).
- Games' downloads keep nothing, as before.

Checks: `sdl_update_keeps_a_stopped_download`, `sdl_update_looks_at_the_free_space_first`,
`sdl_program_launcher_goes_on_with_a_stopped_update`. **Mac and Linux only: none of the three builds on Windows.** There
the launcher itself was run by hand (a portable copy killed as it downloads, with its curl left running and with it gone;
no room), and `setup_cases.ps1` case 22 covers the kept Setup.

**Its setup and its update (BT-214).** A game's program is never asked for its files while an update of it is being put in
place: LOOK, INSTALL, ADD and the movies wait for the update on their own thread, then run; opening the find screen, its
search and the list of copies are refused ("Wait until the work under way has ended."). The other way round, an update
goes in only once no program of that game's is being asked. Checked by the kit's
`launcher_core_finder_waits_for_an_update_being_put_in`.

## The next launcher (BT-206)

The launcher whose pages Chromium draws has files released launchers must never take: other names, two for the Mac,
over ten times the size, and a newer system needed. The catalog offers it beside the newest release every launcher
takes:

    "launcher": {"latest": {...}, "next": {"tag", "notes", "repo", "needs", "files"}}

A `pages` beside them (BT-258, the kit's `docs/plan-launcher-pages.md`) lists the packages of the launcher's pages. The kit's
`tools/pages/pages.py` writes it; `catalog_latest.py` keeps it as it is. The built-in catalog never has it: a launcher takes
`launcher` from a fetched catalog only, and has pages of its own.

**What a game's pages are given** (BT-277): `system` (`{"key": "3ds", "name": "Nintendo 3DS"}`), `year` (2013) and `look` (an
object, at most 4 KB, that only the family's own pages understand) are optional in a game's entry, and go to the pages by the
same names. A wrong one is left out alone. BattleTech's list gives none, as its pages show none. Tests:
`catalog_reads_what_a_games_pages_are_given`, `catalog_leaves_out_a_wrong_one_of_them_alone`, `app_gives_pages_what_the_list_says`.

**The banner's items** (BT-247): a `banner` beside them, news or another launcher, shown without a launcher release:

    "banner": [{"key": "kites", "title": "The kite launcher", "words": "One line.", "link": "https://...",
                "until": "2027-01-31", "pictures": [{"name": "wide", "file": "kites.png", "sha256": "..."}]}]

- Written by hand; `catalog_latest.py` keeps it as it is, and `check_catalog.py` says what a launcher wouldn't take. All but
  `key` and `title` may be left out. `until` is the last day it is shown. At most eight.
- A picture is a PNG in `catalog/art`, fetched as the games' are and shown only while it has the list's sum. A changed one
  gets a new file name, so launchers with the older list keep theirs.
- What a page gets, and how the link opens: the kit's `docs/plan-launcher-pages.md`, 2.2 and 2.3.
- Launchers before 3.0.0 pass over it (`check_old_launchers_take.py --field banner`).
- Tests: `catalog_reads_the_banner_items`, `catalog_leaves_out_a_bad_banner_item_alone`, `app_banner`,
  `window_banner_link` (the kit's), `tests/launcher_pages/run.py --only banner` and `extern/re-kit/tools/list/test_catalog_latest.py`.

- **`latest` stays on the last release with the old names**, for good. Launchers before this one read nothing else
  there: from 2.3.0 on, each takes a catalog with `next` as it takes one without
  (`tools/package/check_old_launchers_take.py --field next`), and so does every game's own updater.
- **The files**, each `BattleTech-Launcher-<tag>-` and `windows-setup.exe`, `windows.zip` (what a portable copy
  updates from), `windows-portable.zip` (the page's), `mac-arm64.dmg`, `mac-intel.dmg`, `linux.AppImage`. No released
  launcher's names match them, so in a releases list they are no launcher at all. They count only from the signed
  catalog's `next` (`Release::next`, `platform_asset`), the whole name compared. A file or a field not known is passed over. `unpacked` (optional) is a file's
  installed size.
- **Which Mac:** `hw.optional.arm64` (`mac_arm64`), which is right in a program Rosetta runs too. A release without
  this Mac's file isn't offered, and never the other one's.
- **`needs`**, the oldest system for each: `mac` against macOS' version, `windows` against 10.0.<build>, `linux`
  against glibc's. One that is missing, or isn't numbers and dots, isn't met; so is a system the launcher can't read.
- **`repo`** (optional) names the release's own repo, only one of the family's owner, as a game's.
- **Offered** (`judge_launcher_next`, asked before `latest`) when it is newer than both `latest` and this launcher,
  has this computer's file, a home has a `"downloads"` address, and this system meets its need. Else `latest`, as
  before; the log says why.
- **The Windows Setup** refuses such a Windows itself, whole or small, before anything is changed: somebody may start it by
  hand over a launcher that works. The number is `MinWindows` in `installer.iss`, and `needs` is taken from there
  (`next_offer.py`). It ends with code 1. A launcher never meets it: 2.7.0 asks `needs` first, and earlier ones are only
  ever given `latest`. Checked: `setup_cases.ps1` case 27 and the kit's `test_next_offer.py`.
- **A system too old for it** is told once a release, on the line beside CHECK FOR UPDATES (`launcher-too-old.txt` in
  the data folder), and again whenever CHECK FOR UPDATES is pressed. The launcher goes on as it is.
- **The download** must have the catalog's size and sum. One that doesn't is tried again after 1, 2, 4, then every 7
  days by itself, as one that couldn't be staged.
- **Taking it back:** a catalog without `next`, or with another one. A launcher that fetches it stops the download
  under way (`note_next`, `next_withdrawn`), offers `latest` again, and throws a staged copy away, at the start or the
  exit that would have put it in place (the stage note keeps which one it was; the cached catalog is asked). A launcher
  closed since it staged the copy puts it in place at its next start, before it fetches anything.

**What its packages hold.** Today's files, the pages (`assets/launcher/pages`), Chromium and the window
(`chromium-<version>/` beside the program; on the Mac in `Contents/Frameworks`), and Chromium's licenses
(`licenses/chromium`). The kit's `tools/package` builds them: `package.cmd <CEF>`, `make_app.sh --cef <CEF> --cpu arm64|intel` and
`make-appimage.sh PREFIX TOOLS <CEF>`, with this launcher's names from `packaging/` and family.json (BT-278). The launcher
without Chromium is built from v2.7.0's tag with that tag's scripts (DEPLOY.md).

- **The local-path checks** (`check_paths.py --known`, `check_dist.ps1 -Known`) let Chromium's own files through by their
  sums alone; the kit's docs/launcher-window.md, A package's Chromium, says which sum is checked where.
- **Signing (Mac):** the framework first (or its kept copy), then the window's library, the three helper apps and the app.
  Only the pages' helper, "mw3launcher Helper (Renderer)", may make code while it runs (the kit's `tools/package/pages.entitlements`).
  Chromium finds the helpers by the program's name (the kit's `launcher/src/window/mac/in_app.sh`). Before notarizing, a
  copy of the signed app is started hidden, in a home of its own (the kit's `tools/window/start_mac.py`): the build stops
  unless its pages come up and each process runs from a helper of its kind.
- **An update to another Chromium (Setup):** the other version's folder goes once the new launcher is in place
  (`RemoveEarlierFiles`, `RemoveOurs`): only `chromium-<numbers and dots>` in the launcher's own folder, never through a link.
  A Setup that fails or is stopped leaves the old launcher its Chromium.
- **Small updates** (the kit's docs/launcher-window.md, A small update): `windows-setup.update`, `windows.update`,
  `mac-arm64.update`, `mac-intel.update` and `linux.update` beside the whole files, of the same kind but without
  Chromium's own files. The ending keeps anyone from opening one by mistake. `windows-setup.update` is a Setup built with
  `/DSmall`: `ChromiumLacks` compares the installed Chromium first. If it differs, it changes nothing, opens the launcher
  again and names the whole Setup. The sums go into the catalog by way of `launcher-next.json`'s `small`.
- **The uninstaller** takes what Chromium kept for itself, `%LOCALAPPDATA%\mw3launcher\window-<8 letters and digits>`, and
  that folder when nothing else is in it. Only the account's that uninstalls: others keep theirs, of no use to
  anyone else. A portable copy has it in its own folder.
- **The shortcuts** have the window's own taskbar id (`mw3launcher`), as the window is another program's.
- Checked: `setup_cases.ps1` case 26 (twins; its breaks: neither folder removed, links gone through, no id),
  the kit's `test_next_offer.py`, the kit's `tools/window/test_chromium.py` and `window_libraries`.

`catalog_latest.py` writes both: `latest` from the newest release with an old name, `next` only while
`catalog/launcher-next.json` offers one (DEPLOY.md, The next launcher).

`MW3_SYSTEM_VERSION` and `MW3_MAC_CPU` (`arm64`, `intel`) stand in for this computer's in checks. Checked:
`games_catalog_reads_the_next_launcher`, `update_next_names_and_systems`, and `extern/re-kit/tools/list/test_catalog_latest.py`;
on the Mac and Linux only (they don't build on Windows) `launcher_judged_from_the_catalogs_next`,
`sdl_update_next_sums_and_taken_back` and `sdl_program_launcher_next_too_old_and_taken_back`.


## The way to 3.0.0 rehearsed (BT-189)

`tools/package/rehearse_the_way.py` (its head has the arguments; `rehearse_twins.ps1` makes the Windows Setups) goes every
player's way in one player's folder, on one computer, hidden and silent: 2.3.0, 2.5.2 and 2.7.0 as released, each to
2.7.0, then to the first web-page launcher whole, then to the one after it by its small package; and once more from 2.7.0
with `update_launcher_automatically` off, by UPDATE alone. One line for each link; it ends with 1 when any fails.

- **What is out:** the catalog and the lists of releases as they are live, byte for byte, plus what the new launcher adds:
  its releases, `launcher-pages` first in the launcher's list, `next` and the homes' `"downloads"` as `catalog_latest.py`
  writes them. All of it comes from a server on this computer by the real addresses (curl's own `.curlrc` in the player's
  home). Anything else asked for fails the run.
- **Signatures:** the launchers get the kit's test key beside the real one (`MW3_SOURCES_FILE`): the catalog with `next` is
  signed by the test key, 2.7.0 by its real one (but for the Setups' twins). Releases before are never changed.
- **After each link:** the version, the pages up, both installed games (stand-ins) listed and ready, the saves, the games'
  files and `launcher-settings.json` the same byte for byte, the player's lines in `mw3.cfg` kept, nothing asked, the
  program's folder the release's own file for file, and nothing left beside it, in the data folder or in the temp folder.
  A download by UPDATE stays in the temp folder until a start an hour later: the rehearsal makes it that old.
- **Windows' Setups** are twins: each release's own `installer.iss` and files with stand-in AppIds and folders
  (`twin_safe.ps1`), run without a window. Real places are compared before and after.
- **The Mac:** macOS lets nothing a terminal started change a notarized app, so the old one gets an ad hoc signature, and
  each link says which signature is in place. `--not-started` stops when the new app is in place and compared.
- **Not shown by it:** the real Setup with the real AppId, the start by itself after UPDATE (a check's launcher starts no
  other one: it would have a window), a notarized Mac launcher that replaces itself, the real addresses.

A Windows copy that came from 2.3.0 to 2.5.3 keeps the files newer releases dropped (a Setup's copy all but
`sources.json`, which newer Setups delete), all in `assets/launcher`:
`badge_*.png` (inception, mcg, mw1, mw1o, mw3, pm, revenge), `bg_metal.png`, `bg_stars.png`, `title.png`, `click.wav`,
`hover.wav` and `sources.json`. The rehearsal names them. The web-page launcher opens none of them: its sources are built in
(BT-94), and of the catalog's art it takes covers and banners alone. The small update goes in over them.

## The pages (BT-265, for 3.0.0)

`assets/launcher/pages` is every screen as a web page: plain HTML, CSS and JavaScript, drawn from `launcher.state` alone
(the kit's docs/plan-launcher-pages.md, section 2). No game's name is in it. The next launcher's packages have it.

- `js/app.js` draws the one screen `js/view.js` picks; a script and a stylesheet a screen, small tools in `js/dom.js`.
- The layout is 854 x 480 units, ten to a `rem`, as large as the window fits.
- `css/buttons.css`: a kind of button names its colors, and one rule for all says how lit, pressed and dim look. Only
  opacity, transform and colors move, and nothing while the window is behind others or a game runs.
- `js/quietly.js`: with automatic updates on there is no UPDATE button, but where the player is needed. It reads the
  background's jobs: `working`, `waiting` (`code` "held", or "needs_permission"), `failed` and `done`.
- `js/strip.js`: the slim strip over the picked game, with the first of the signed list's banner items the player hasn't put
  away (The banner's items, above). Pressed, its link opens in the browser; its cross puts it away for good. Its picture is the item's one named
  `small`, drawn square. With no item there is no strip, and the keys never start on it.
- `questions.css` is the look of the kit's questions, within the kit's limits.

`tests/launcher_pages` (Linux, with a test build of the kit's `launcher-window`, hidden):
- `states/*.json` are made-up states, laid on `base.json`; `states.py` says how one is written.
- `pictures.py <launcher-window> <folder>` makes a picture of each, beside today's with `--today`.
- `press.py <launcher-window>` presses each button by mouse, keys and controller and compares what it asks for with
  `presses.json`.

## The report (BT-100, 2.5.4)

Who uses the launcher and each game, per UTC day, ISO week and calendar
month, with no ID: the launcher keeps only the last UTC date it sent each
report on (`launcher-report.txt` in its data folder: `launcher=<date>`,
`game.<key>=<date>`), and a date is written only when the site answered.
Where no date can be kept (a read-only folder, a full disk) every flag is 0:
the start or play is counted, never as a first (BT-176).

`GET <catalog "report">?r=2&f=<family>&e=start|play&launcher=<ver>&os=mac|windows|linux&d=0|1&w=0|1&m=0|1[&g=<key>.<ver>.<dwm>,...][&own=1]`

- The address is the signed catalog's top-level field `report` (in it since
  revision 25). A newer fetched catalog's wins over the built-in's, none
  included; at the same revision the built-in's stands. No field: no report.
  It is apart from `counts`. Launchers before 2.5.4 ignore it, and 2.5.4
  never sent one: the catalog had no `report` yet, and its merge of a fetched
  catalog dropped the field (fixed in 2.6.0, BT-171).
- `r`: the report's format, 2. `f` (BT-190): which launcher sends it, its
  family.json's `report_name` (`battletech`). The site takes only the names it
  knows and counts each apart. Up to 2.6.1 the report was `r=1`, the same
  without `f`: the site still takes it, as BattleTech's.
- `e`: which report.
  - `e=start`, at each launcher start (once the catalog in use names the
    address, or the start's fetch ends without one): `d`, `w`, `m` are the
    launcher's own flags (first start this UTC day, ISO week, calendar month;
    1 or 0). `g` lists every installed game, each with flags `000`: key,
    version, flags.
  - `e=play`, when PLAY starts a game (not at its exit: a crash or a closed
    launcher would lose that report): `d`, `w`, `m` are that game's own flags
    (its first play this UTC day, ISO week, calendar month), and `g` names
    that one game, with flags `000`.
- `g` items: key, version, then three digits; the last dot-part is the
  digits, the version may hold dots (`mw3.1.12.0.000`). A game whose key or
  version doesn't fit the value rule is left out.
- `own=1`: a run marked as ours (Counts, above).
- Every value is `[A-Za-z0-9._-]{1,40}` (the `g` list at most 1,500
  characters; games past it left out). The site takes a GET with the fields
  in exactly this order, `g` and `own` only when present, nothing else.
- A new field means a new format, `r=3`; the site keeps taking the older ones.
- Sent on its own thread, 5 s at most, never retried, never kept for later
  when offline, never waited on. The site answers 204 and keeps no address.
- **Off.** `send_update_counts` off sends nothing (Counts, above).
- **Check runs** send only to `MW3_REPORT_TO` (a stand-in server);
  `MW3_REPORT_TODAY=YYYY-MM-DD` stands in for the UTC date.
- Checked by `launcher_report_flags_and_addresses` (the flags across day,
  week, month and year edges, ISO weeks, the URLs, the value rule, the
  1,500-character cut, BT-143's marks) and
  `sdl_program_launcher_sends_its_report` (a stand-in server: the first
  start and PLAY, the same day again, a new year in the same ISO week, our
  own run, the switch off, offline). `MW3_REPORT_TO` skips the catalog, so
  the address itself is checked by
  `sdl_program_launcher_reports_to_the_fetched_catalogs_address` (a signed
  catalog with and without it, at the start and while open) and
  `games_catalog_report_address_merges`. `tools/package/check_old_launchers_take.py`
  runs each released Mac launcher from 2.3.0 on a signed catalog with and
  without `report` and checks it takes both alike.
- The code of both (Counts and this) is the kit's `launcher/src/core/counts.h`,
  which knows no window, catalog or clock of its own; its tests are the kit's
  `rekit_launcher_core_tests` (BT-210).

## The launcher's Setup (2026-11-28)

Until 2.3.0 the launcher's Windows Setup and MechWarrior 3 alone's (mech3-re) shared one AppId,
`{920C98A6-550D-41A3-839E-540B93B8F40D}`, and the folder `Program Files\MechWarrior 3 Rebuild`: either one
installed over the other (install-matrix.md, row 2). From 2.3.0 each has its own. The launcher's is
`{5C4ADD42-A118-4624-8CE2-61B0AEDE2BB3}`, named "BattleTech launcher", in the BattleTech family folder: the
player's own `%LOCALAPPDATA%\Programs\BattleTech` by default ("only for me", no administrator rights;
`PrivilegesRequired=lowest`), or `Program Files\BattleTech` for all users. The family folder holds the launcher
and one subfolder per game (its program and `install\`), so a game installed on its own and the same game
installed by the launcher are one copy; the launcher's uninstaller removes only its own files, so the games'
subfolders and the folder stay (`dirifempty`); MechWarrior 3 alone's is
`{8C7000EA-0732-4C93-ACD2-A39F84FC8CCD}` (mech3-re). The old AppId retires. Each new Setup reads the old registration once and takes only its
own shape (`packaging/installer-extra.iss`, put into the kit's `tools/package/installer.iss`; BT-278):

| The old folder holds | Whose | The launcher's Setup |
|---|---|---|
| mw3launcher.exe, and no mw3.exe or else mw3pm.exe too | the launcher (1.2.4 and before carried the games; 1.3.0 on, the launcher alone) | takes it over: installs into BattleTech, then runs the old uninstaller (`/VERYSILENT /SUPPRESSMSGBOXES /NORESTART`, waited for until its key is gone), then makes its own shortcuts again (that uninstaller removes `BattleTech.lnk`, the same name) and points taskbar pins that go exactly to the old exe at the new one. A folder the player chose (not the old default name) is updated in place: no old uninstaller, only its key and its `unins000.*` removed (this install's is `unins001`). |
| mw3.exe and no mw3pm.exe | MechWarrior 3 alone 1.8.x (it carried the launcher and started it) | leaves it to that game's Setup: installs fresh into BattleTech, removes only `<alone>\mw3launcher.exe`, points "MechWarrior 3.lnk" (Start menu and desktop of that install's hive, taskbar pins; only shortcuts going exactly to its mw3launcher.exe) at its mw3.exe, keeps its shortcuts and registration. The folder page refuses that folder. |
| anything else | not ours to judge | left alone, logged |

The launcher's own registration in the other install mode: an all-users Setup takes over this user's own copy,
so that switch leaves one launcher. A just-me Setup leaves an all-users copy (HKLM) where it is, since it is every
user's (2026-11-29): it logs that, runs nothing of it and asks no permission. A launcher before 2.3.0 installed for
all users (the old AppId, above) is still taken over from a just-me Setup, through one administrator prompt. Every step goes to
Setup's log (`SetupLogging`, `%TEMP%\Setup Log <date>.txt`, or `/LOG=<file>`). A failure while installing rolls back
before any of this runs, so a working launcher stays in the old place, and the log says why.

**A Setup stopped part way (BT-207).** Windows shutting down, a power cut or Task Manager ends a Setup where it is:
nothing is rolled back. Until 2.6.1 the launcher's program was the third of the files written, so a stop after it left
the new launcher without the new version's other files, saying it was the newest: it never repaired itself. And
`[InstallDelete]` ran before any file, so a stop left the old launcher without what the new version drops. Now:

- `mw3launcher.exe` is the last file written (its own `[Files]` entry, after all the others). Stopped before it, the old
  launcher opens beside some of the new version's files and updates again: at its next exit, a day later when the
  launcher itself saw the update fail (`launcher-update-failed.txt`, above), or at once with UPDATE. So a new version's
  files must never keep the launcher before it from opening.
- What earlier versions had and this one doesn't is removed after that (`RemoveEarlierFiles`, `ssPostInstall`), never by
  `[InstallDelete]`. A stop between the two leaves those files until the next update; the launcher reads none of them.
- Inno's half-written files (`is-<5 to 10 letters and digits>.tmp`) that a stopped Setup left are removed by the next one before
  it writes any, and by the uninstaller: in the launcher's own folder, `assets` and `licenses`, never in a game's
  (`RemoveStoppedFiles`). Its unpacked copy in `%TEMP%\is-*.tmp` stays: its name doesn't say whose Setup it was.
- Stopped after the last file but before the end, everything is in; Windows' list of apps shows the old version
  number until the next update.

`setup_cases.ps1` case 25 stops this Setup after its first, middle, last but one and last file, for one user and all
users, and by force in the middle of a file, over a real earlier package: the launcher opens and is whole again after its own
update. Break: the Setup before BT-207, stopped after its launcher.

**Pins (2026-11-30).** The Setup can point only the pins of the account it runs as. One started by another
account's administrator (over the shoulder) leaves the starting user's pins alone, so a launcher that moved between
Program Files and `AppData\Local\Programs` has pins going to the removed copy. At each start, the launcher that
is the Setup's registered install (`sdlfe::registered_scope`, the same check the self-update uses) looks at the
user's taskbar pins (`%APPDATA%\Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar`). A pin to an
`mw3launcher.exe` that no longer exists, and isn't this one, now goes here: its target, its working folder, and its
icon when the icon was the old program's (`sdlfe::pins`, `launcher_pins.cpp`). Missing means gone, not
unreachable: the target must be on a local drive that is mounted now (`GetDriveTypeW`). A pin to a copy on an
unplugged USB drive, a drive letter not mounted now, a mapped network drive or a `\\server\` share is left alone,
as is a pin to a copy that still exists or to a game. A portable or development copy never changes pins. Neither does a twin (a stand-in
`MW3_LAUNCHER_APP_ID`): it looks only in `MW3_PINS_DIR`, a check's folder. Tests:
`launcher_pins_to_a_missing_launcher_only` (the rule) and, on Windows, `launcher_pins_repointed_on_windows`
(real shortcut files in a scratch folder, and the folder a twin looks in).

**The portable copy** (the zip, `MW3-Rebuild-<v>-win64.zip`, its top folder `BattleTech` from 2.3.0): a copy
with no `unins*.exe` beside it updates from the zip, not the Setup (`sdlfe::portable_copy`,
`sdlfe::self_asset`, `sdlfe::install_portable`). The zip is unpacked beside the program
(`.launcher-update`), each file of the package is renamed in over the old one, the old moved aside as
`<name>.update-old` (a running exe can be renamed on Windows, not overwritten), the launcher itself last; any
failure puts every file back ("this copy is as it was"). Only the zip's own files are replaced: the player's
files and the games' folders beside the launcher (it sits at the family folder's root) are untouched. An aside
still held (the running exe) is listed in `.launcher-update-old.txt`, and the next start removes only the
listed files, each inside the copy with an aside's name (`clear_update_leftovers`; no walk of the folder, so a
game's own files are never looked at). `MW3_UPDATE_PORTABLE=<folder>` for checks; `portable_copy_in` and
`self_asset_in` ask the same of a given folder.
Test: `sdl_update_replaces_a_portable_copy_in_place` (replaced with the player's file and a game's folder
kept, a blocked file undoing everything, a zip without the launcher refused, only the listed leftovers
cleared (not a game's aside-named file, not a listed path outside the copy), the zip asked for only by a
portable copy, and by folder: unins000.exe beside the program picks the Setup on Windows, none the zip, the
platform's file elsewhere). Breaks: the undo skipped: caught (2 checks); the folder walk back, the outside
guard dropped: caught (1 check each); a portable_copy_in that ignores unins (Mac: always portable): caught.

**Portable mode** (2026-11-30, for the tranche after 1.8.5; the kit's `rekit/portable.h` and its
`docs/plan-portable.md`). The Windows zip ships `portable.txt` beside the launcher. With it, the launcher keeps
everything in its folder. `portable_mode(own folder)` and `use_portable` run first in `launcher_main`, before any folder
or family lookup.
- **The write dir:** still MW3's folder, as it always is (launcher-split.md), now MW3's portable one:
  `<launcher folder>\MechWarrior 3\user-data`. Pirate's Moon's is `<launcher folder>\Pirate's Moon\user-data`
  (`usual_folder`). Neither follows a data-folder pointer. The MW3 the launcher installs there from its zip keeps
  `portable.txt` and finds the same folder for itself (its `<program folder>\user-data`), so the two share one
  `mw3.cfg`, `mw3.log` and `install/`, as the usual folder is shared (the lead, 2026-11-30).
- **The launcher's own `user-data`:** the family record (through the kit's `family_settings_root`) and the catalog
  cache (`catalog::cache_dir`). Until BT-175 a fetched catalog was written there and looked for in the write dir, so
  none was ever used (`games_catalog_portable_fetch_is_used_at_the_next_start`).
- **The family root** (`family_place`) is the launcher's own folder. The copies search looks there first.
- **No registry:** no Setup registration read (`found_elsewhere`, the LINK picker's start, `registered_scope`) and no
  pins.
- **A folder that can't be written** (a zip unpacked into Program Files): the usual folders, and the kit's note in the
  log.

A game's folder holding only `user-data` counts as empty for an install (`bare_folder`: the launcher makes it before
the game is there). `user-data` stays through every install, update and uninstall (`stays_in_folder`), as on the
kit's stay list. A launcher without `portable.txt` takes it out of a game's zip as it installs it (`install_release`,
`install_file`): a game it installs keeps the user folder, as its launcher does, so the two still share one. An update
keeps what the folder had (the lead, 2026-11-30). A `portable.txt` in the copy's file list came with it (a portable
launcher's install), so the zip's replaces it. One the list doesn't name is the player's file, kept in place as their
data (`data_of`), so the zip's is dropped. Either way the copy stays portable.

Windows packages come as two zips from one folder (the lead, 2026-11-30): the usual one, unmarked, which every updater
fetches, and `<zip>-portable.zip` with `portable.txt`, for people. Released clients never strip the mark: kits'
in-game updates and launchers' game installs fetch by exact name (the catalog's `files`, then `assets`; the recipe),
launchers up to 2.3.3 update themselves from any `BattleTech-Launcher-*` ending in `-win64.zip` and put every file in
place. So the portable zip has no catalog or recipe entry, its name never ends in
`-win64.zip`, and the mark is deleted before the Setup is made (its `Excludes` leaves it out too).
The kit's `tools/package/test_zip_portable.py` holds `package.cmd`, `installer.iss` and `combined.cmd` to that.
As a second guard for clients from now on, the launcher's update in place (`install_portable`) never puts a zip's mark
in place: a zip copy without one stays a usual launcher (its games in the usual folders), one with its own keeps it.
Test: `sdl_update_replaces_a_portable_copy_in_place` (break: the zip's mark put in place: caught on both copies).

Later: an MW3 linked elsewhere (a Setup's, another zip's) keeps its own folder whatever the launcher's. The fix is to
pass `--write-dir` to mw3, as to mw3pm.

Test: `launcher_portable_shares_mw3s_portable_folder`. A portable launcher (the Mac reads the mark through the kit's
test build) gets these folders: its write dir, Pirate's Moon's, the family place, the cache and the record. It writes
its mw3.cfg, log and `install/` into MW3's folder before MW3 is there. MW3 then installs from a zip holding
`portable.txt` into that folder: `portable.txt` is kept, MW3's own `portable_mode` names the launcher's write dir, and
the launcher's files are all still there. The same zip installed by a usual launcher comes without `portable.txt`, an
update by a usual launcher keeps the folder's own (one the player made, and the portable launcher's copy), and nothing
is written to HOME. Breaks: always stripped, and always kept: caught (the portable launcher's copy loses it; the
player's refuses the update).

**Checks** (`tools/windows/check_install.ps1`): after each Setup run, what is registered in which hive and
where, the uninstaller, the shortcuts, the earlier registration's fate (gone, or MechWarrior 3 alone kept with
its shortcuts on mw3.exe), no pin left on the old exe, the program answering `--version`, and for the chain
MechWarrior 3's own registration. `-Breaks` runs every check against a wrong expectation too and fails if one
passes. Test builds take `/DLauncherAppId=` and `/DSharedAppId=` (stand-ins, so the real old registration
on the reference PC is never touched) and `/DFailForTest` (fails after its files). The cases: all users, just
me, a mode switch, a self-update, the portable copy, a forced failure, and the chain (a 1.8.2 alone install,
its launcher's update to this one, then MechWarrior 3 alone's new Setup: one MW3 registration and one launcher
registration, both working). `tools/windows/setup_cases.ps1` runs the headless ones (15 cases: fresh in
each mode and with none asked, both mode switches, the old launcher moved in each mode and updated in place, 1.2.4's shape, MechWarrior 3
alone handed back with and without rights, the forced failure, the chain with MechWarrior 3's new Setup, the
portable zip's layout, the uninstaller leaving a game's subfolder), every Setup built there with stand-in AppIds, the old ones from git (the launcher's before
2.3.0, MechWarrior 3 alone 1.8.2's) and installed into a scratch folder named like the old default. The shortcuts
of the names the Setups use are saved first and put back byte for byte after every case, and the real
MechWarrior 3 Rebuild folder and registration are compared before and after. Cases 18 to 20 (2026-11-28) open
the launcher's window, so they run in the desktop session (a one-off scheduled task, `-Cases 18,19,20 -KitStub
<kit_stub.exe>`, the script called with `&`: through `powershell -File` PowerShell 5.1 reads the list as one
number, and a number with no case fails), never over ssh, against file:// fixtures (`MW3_UPDATE_API`, a
sources file (`MW3_SOURCES_FILE`) taking the fixture's unsigned SHA256SUMS, no catalog fetched, counts to a closed port):
18, the launcher before 2.3.0 updating itself through CHECK FOR UPDATES (`MW3_LAUNCHER_NAV`,
`MW3_LAUNCHER_UPDATE_GO`): the new Setup downloaded, checked and started, `MW3_UPDATE_SETUP_ARGS` (checks only:
its arguments, one per line) making it silent, then the install checked as case 6 does; 19, the portable copy
updating itself while it runs: the zip's files renamed in, the running ones set aside and listed, a game's
folder beside it untouched, and the next start removing only the listed ones; 20, a kit game
(`tools/windows/kit_stub.c`) started from its panel, its output in `<key>-output.log` and, when it fails at
its start, its last line on the status line and its game files offered. All passed on the reference PC
(d3f0140f..2bc9a382).

**The update without pages (2.3.1, 2026-11-29).** A launcher that updates itself starts the new Setup with
`/SILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER|/ALLUSERS /DIR=<its folder> /RELAUNCH` when its folder is a
Setup's registered install (its AppId's uninstall key, HKCU then HKLM, `InstallLocation` the same folder; else
the pages show, as before, and the log says the copy is not registered). The Setup's `[Run]` entry for
`/RELAUNCH` opens the launcher again with `--after-update`, which logs its new version. Launchers 2.3.0 and
older start the Setup with no arguments, so the Setup also knows that case by itself: run from
`%TEMP%\MW3-Rebuild-update` (where every launcher downloads it) with its own AppId already installed, it skips
every page it is asked about, and the ones it is not (the welcome, Ready and Preparing pages showed on Inno Setup
7.1.1) and the last go on by themselves, the last with its Launch box ticked, so the launcher opens again. The
Next click is posted, not called: one made inside a page change is ignored, and the Setup stopped on its Ready
page. From any other folder every page shows. Test builds are twins: `/DTwin=<word>` with the stand-in AppIds (all or none, an
`#error` otherwise) renames the shortcuts (`BattleTech <word>`), the family record
(`battletech-root-<word>.txt`) and the update folder (`MW3-Rebuild-update-<word>`), so no check touches a
player's own launcher; the old Setups from git get the same shortcut names by text. A twin also takes
`/DFamilyRootStandIn=<scratch>` (required with `/DTwin`, refused with the real AppId): its default folders are
`<scratch>\userpf\BattleTech` (only for me) and `<scratch>\commonpf\BattleTech` (all users), the same choice by
install mode as the real ones, and it refuses to install into or under the real `Programs\BattleTech` or
`Program Files\BattleTech` whatever its folder says (a Setup error, nothing copied). `setup_cases.ps1` puts the
stand-in root under its `-Work` and compares a player's launcher in the real folders before and after; its break
runs its folder guard on the real folders (the define ignored) and passes when that guard stops on a launcher
there. Since 2026-11-30 a twin also writes no real place, even for a moment: `setup_cases.ps1` builds each Setup
from a copy of its .iss passed through `twin_safe.ps1`'s `Twin-Iss -ByMode`, which moves this user's and all users'
Start menus and desktops, `%APPDATA%` (the family record, the taskbar pins it repoints) and the swap folder under
`<Work>\twin` (`{autoprograms}` and `{autodesktop}` follow the install mode at run time); the cases' own pins and
records go there, and `check_install.ps1 -TwinDir` looks there. Every real place a twin could write (the Start
menus, desktops, pins, the BattleTech folders, the Uninstall keys but the stand-ins) is compared before and after
each case and over the run, before anything is cleared, and any change fails it; the breaks: each shortcut case's
checks run again on the real folders and must find nothing, each pin case's pin is there before the new Setup, and
case 1 watches the twin's all-users Start menu as if real and must see its shortcut. Case 12 (the chain) refuses a MechWarrior 3 Setup built outside it, which is no twin of this kind, until it builds one through `Twin-Iss`. It gives every launcher it
starts its own `APPDATA`. Case 21: the update through UPDATE in each mode into folders of its own (the
relaunched copy's log read, the Setup's log saying `/SILENT /RELAUNCH`, 9.0.1 registered); its break, a copy
not registered (another AppId), gets the pages; its variant runs the twin Setup with no arguments from
`%TEMP%\MW3-Rebuild-update-Twin` (no pages, 9.0.1 installed, the launcher reopened) and from elsewhere (waiting
on its pages, stopped by its id, nothing installed).

**Over the shoulder (2026-11-30).** A standard user who picks "all users" types an administrator's name and
password, and the Setup then runs as that administrator: its HKCU and `%APPDATA%` are the administrator's, not the
player's. So an all-users Setup first asks who started it. `ExecAsOriginalUser` runs `whoami /user` as the
starting account, into a fresh folder under ProgramData named `BattleTech-setup-<GUID>` (CoCreateGuid, so no
other local user can know the name in time; Users may create files there; the folder is made new, never reused,
and removed at the end). The file counts only when it holds exactly one line with a local account's SID
(`S-1-5-21-` and digits). That SID is compared with the Setup's own. When they differ, four things use the
starting account instead of the administrator:
- **The launcher's other-mode copy.** `TakeOverOtherMode` also reads `HKU\<SID>`. The player's own (only for me)
  copy is taken over like HKCU's: the same folder in place, or its uninstaller run as that account.
- **The family record.** It is read from that account's `%APPDATA%\BattleTech`, found from its User Shell Folders
  and the machine's profile list, not from cmd, whose code page would spoil a name. It is written there by that
  account's own process (copied from the shared folder), so the file is the player's.
- **The old shared registration** (`ReadOld`, a 2.2.0 install only for that player) is read from `HKU\<SID>`
  before the administrator's HKCU. A launcher there is taken over as above; MechWarrior 3 alone's shortcuts are
  repointed in that account's own Start menu and desktop.
- **The taskbar pins.** They are left as they are. Repointing a pin that goes to a missing copy is the launcher's
  job at its start, as that account (a follow-up, useful beyond this case).
The same account (an administrator who elevated) or one the Setup can't tell (Run as administrator, where the
original user is the administrator too; any step that fails, an exception from `ExecAsOriginalUser` included):
nothing changes, and the log says which.
Uninstalling reads nothing of the player's. Case 1 checks the same-account path ("started by this account", no
shared folder left). A real second account is needed for the over-the-shoulder path itself, and it is not run
by the cases.

## Two homes for every release (2026-11-22)

Every family repo and its releases (with `SHA256SUMS`) are copied from GitHub
to a read-only Forgejo at `git.owenmorgan.com`, under the same paths
(`git.owenmorgan.com/telltaleatheist/<repo>`). The launcher reads both, so it keeps working if one is forgotten
or GitHub goes away.

- **The list of homes (2026-11-26; GitHub an entry since the signing).**
  The copies are data: the catalog's `"homes"`, each `{"key",
  "releases", "order"}`, `releases` a releases list's address with
  `{repo}` in it once (and `{count}` where the list takes a page size),
  https and a plain host (file:/// in checks), asked by `order`; the
  first is the one downloads come from first. The built-in list is
  GitHub's (`gh`, `api.github.com/repos/telltaleatheist/{repo}/releases?per_page={count}`)
  then the mirror's (`om`, Forgejo, `limit=40`); a fetched catalog with a
  higher revision replaces it the way it replaces games
  (`merged_catalog`), and one without `"homes"` keeps the built-in list.
  A bad list (not a list, empty, more than `kMaxHomes` (4), an address
  that is not https and a plain host or lacks `{repo}`, a key or address
  twice, a field missing, the older `url` shape) is left out whole, said
  in the log (`catalog: ... left out: homes[0]: ... (the built-in homes
  kept)`), and the built-in list stays; the games read as before. The
  start says the list in use (`catalog: homes: gh, om`). The releases
  lists (`release_lists`, through `home_lists`) and so the download's
  fallback (`other_homes`, in the homes' order) take the catalog in
  use's list (`upgrades::update::active_homes`); the catalog's own
  addresses are family.json's "sources" and `catalog_sources` (Where the launcher
  looks). Unsigned `SHA256SUMS` are taken only from a list family.json's
  "sources" names (GitHub's). A move of the mirror is a catalog edit with its
  revision raised. Launchers 1.6.0 to 1.7.1 ignore `"homes"`,
  `"catalog_sources"` and `"next_keys"` (1.7.1's `read_catalog` looks
  each field up by name, so an unknown one is never read) and keep
  asking git.owenmorgan.com and GitHub, built into them, for releases and
  for `catalog/games.json` on the hub's main, unsigned: so that name and
  that file stay.

- **The lists.** Each repo is asked in both homes, git.owenmorgan.com first
  (`https://git.owenmorgan.com/api/v1/repos/telltaleatheist/<repo>/releases?limit=40`:
  Forgejo takes `limit`, not `per_page`), then GitHub. Forgejo's JSON has
  the same fields `parse_releases` reads (`tag_name`, `body`, `draft`,
  `prerelease`, `assets[name, browser_download_url, size]`). The update
  check asks mw3-re and mech3-re in both homes, four lists in all
  (`check_for_updates`); a game's card asks its repo in both
  (`games::check`). `sdlfe::release_lists` builds them; `ask_lists` asks
  them all at once and logs them in order. Each game's check runs on a
  thread of its own (BT-96), so every panel knows its newest version in
  about the time of the slowest single answer, and a silent home holds back
  only its own game.
- **The judging.** Every list that reads counts, and the newest release on
  any of them wins (`upgrades::update::read_homes`, then `judge` or
  `judge_game` over all of them). One home down or unreadable is fine; the
  check fails only when no list reads, saying the first one's reason.
- **The download.** A release in both homes is downloaded from GitHub
  first; the other home carries only what GitHub can't. `with_homes` builds the chosen release from the
  GitHub copy (an `Answer` marked `download_first`) and keeps the other
  home's assets as `Release::other_homes`. `sdlfe::download_checked`
  (used by the updater's `download_update` and the games'
  `install_release`) tries each home in turn when the one before fails:
  its file gone or cut short, or not its checksum. A newest release on only
  one home downloads from that home. Each home's file is checked against
  that home's `SHA256SUMS` line. A home without one (no `SHA256SUMS`, it
  could not be fetched, or no line for the file) uses the other homes'
  line when they agree, and nothing when they disagree. A cancel never
  tries the other home. The log names the home that failed and the one
  that served the file.
- **Checks.** `MW3_UPDATE_API` and `MW3_GAMES_API` name one list (taken as
  a trusted first home, as GitHub's) or two as `UNTRUSTED|TRUSTED`, the
  second downloaded from first (`{repo}` in each for the games).
  The list of homes: `games_catalog_homes_built_in_and_fetched`,
  `games_catalog_bad_homes_leave_the_built_in`,
  `sdl_homes_lists_and_catalog_addresses`,
  `sdl_update_download_falls_back_to_the_second_home` (two homes and
  GitHub: GitHub's file and the first home's gone, the second's served)
  and `sdl_program_launcher_uses_the_catalogs_homes` (built in, fetched,
  a bad list).
  Tests: `update_reads_both_homes` and `games_read_both_homes` (the same
  release in both: GitHub's file with the backup's behind it, in either
  order; newest on GitHub only; newest on the backup only; either home
  down; both down; a home without the platform's file; a draft is no
  copy), `sdl_release_lists_both_homes` (the URLs, and both forms of the
  variables), `sdl_update_download_falls_back_to_the_backup` (GitHub's
  file gone, GitHub's file damaged, GitHub without `SHA256SUMS` checked
  against the backup's line, no line anywhere, both gone, a cancel), and
  `sdl_program_launcher_checks_for_updates` (the launcher with two lists:
  newest on GitHub only, on the backup only, GitHub down, the backup
  down, both failing).

## Mac signing (2026-11-26, from 1.7.0)

The Mac launcher is Developer ID signed and notarized from 1.7.0 (every release before it was signed ad hoc, and
macOS asked once before the first open). The kit's `tools/package/make_app.sh` does it through its
`tools/macos/sign_notarize.sh` (the same script every game's build uses: the kit's README, Mac signing), which
takes both from the environment, so no name or team ID is ever in the repo: `RE_SIGN_IDENTITY` (the keychain's
Developer ID Application identity, its name or SHA-1) and `RE_NOTARY_PROFILE` (a `xcrun notarytool
store-credentials` profile). The `MW3_SIGN_IDENTITY`, `MW3_NOTARY_PROFILE` and `MW3_ALLOW_UNSIGNED` names are read
too.

- Signed: every Mach-O inside the app (the libraries in Frameworks), then the app, with the hardened runtime and a
  secure timestamp; `app.entitlements` (`mw3.entitlements` until BT-278) grants nothing (no JIT, nothing loaded at run time, no sandbox). Then the
  DMG.
- Notarized: the DMG, `notarytool submit --wait`; Accepted is stapled to the DMG and to the app beside it,
  `stapler validate`, and `spctl` must say "Notarized Developer ID" for both. A rejection prints Apple's log and
  fails the build.
- A build that would not be notarized (no identity, no profile, or the profile not in the keychain) is refused before
  anything is built unless `RE_ALLOW_UNSIGNED=1` (development and check builds), so an unnotarized DMG never
  reaches a release. Its README.txt keeps the right-click > Open paragraph; a notarized one says it opens like any
  other app (`[notarized]`/`[unsigned]` in packaging/README-mac.txt, picked by make_app.sh).
- Checked 2026-11-26: a dev DMG notarized at the first submission; the released 1.6.0 (ad hoc) updated itself to it
  through a file:// release, and the swapped app passed `codesign --verify --deep --strict` and `spctl` (Notarized
  Developer ID), its bundle ID and the player's files kept.
- Gatekeeper checks only what carries the quarantine flag (a browser's download). The games the launcher downloads
  and installs itself carry none, so the launcher's own DMG is the one players meet first.
- No Windows signing for now.

**When a build stops** (BT-109, 2026-12-21; Linux BT-168). The kit's `tools/package/combined.sh`, `make_app.sh` and `make-appimage.sh` (bash since) source its `err_trap.sh`:
each step logs a start line (`make_app.sh: the launcher's build`), and a command that stops the script under
`set -e` logs `<script>:<line>: stopped, exit <n>: <command>` first. The launcher's build keeps its output in
`build-mac-pkg/build.log` and prints its last 40 lines when it fails. The 2.5.1 Mac build stopped after
check_catalog with exit 1 and nothing else in its log; stderr was in that log, and the one step found that fails
with nothing on stderr was this build (`cmake --build ... >/dev/null`: Ninja prints what failed on stdout). Run by
hand it built, and 2.5.2 built too, so the build's own error was never seen. The other places named in the report
(`rm -rf "$OUT" && mkdir -p "$OUT"`, the `make_app.sh` subshell, `nice` and the redirect) all print on stderr when
they fail. Checked: the kit's `tools/package/test_err_trap.py` (a failed `git worktree add` in combined.sh, a
refused signing check and a failed build in make_app.sh, a failed build in make-appimage.sh (whose build output was never hidden), with a stand-in git, cmake and signer: nothing is built or
signed).

## Games on demand (2026-11-22)

"Make the launcher download the games when the player wants to play
them, with an update button", like StarCraft 2's launcher; players choose to
update; each game can still be downloaded and played on its own. So since
1.3.0 the combined package (`MW3-Rebuild-...`, the one the updater takes) is
**the launcher alone**, and each card installs its game from that game's own
release.

- **The check.** At the start each card's repo is asked for its releases
  (`mech3-re` for MechWarrior 3, `mech3-pm-re` for Pirate's Moon,
  `mech1-remake-re` for MechWarrior 1 Remake), on a thread, the cards
  saying "Asking GitHub..." meanwhile. The newest release whose tag is the
  game's own (`vX.Y.Z`, `pm-vX.Y.Z`, `mw1-vX.Y.Z`), not a draft or a
  prerelease, with this platform's file, is the answer
  (`upgrades::update::newest_game`). A check run (`--hidden`, or a
  `--launcher-shot` since 2026-11-23) asks only `MW3_GAMES_API` (a URL with
  `{repo}`, `file://` allowed), never GitHub or git.owenmorgan.com (a live
  check, `MW3_LIVE_CHECK=1`, asks the real homes); without
  it the log says "games: not asked in a check run" and the cards show what
  they show with no answer ("Can't reach the server").
  **A quit never waits on the network (lead, 2026-11-23).** Both start checks
  run on threads that the launcher joins as it closes. A home that hangs
  would have held the quit for the curl limits: up to 4 lists × 20 s for its
  own update, 6 games × 2 homes × 15 s for the games. Now `~Launcher` calls
  `sdlfe::stop_asking()` first. Any curl running is killed at once, a
  download too, and any later `curl_get` fails at once ("the launcher is
  closing"), so the threads end and join in moments. Nothing is detached,
  so no thread outlives the process's own teardown. Test:
  `sdl_program_launcher_quits_without_waiting_on_the_network` (both checks
  stuck on a FIFO list nobody writes: the quit took 1.1 s; with
  `stop_asking` a no-op it took over 60 s and failed).
  **The launcher-only package carries no FFmpeg.** The launcher loads none of
  it: the movies' import runs an installed MechWarrior 3's own `mw3import`,
  from that game's folder with its own DLLs. Until 2026-11-23 `package.cmd`'s
  `for` loop matched `av*.dll`/`sw*.dll` in the current folder, not the
  package's, so they shipped anyway. It now deletes them from the package,
  and `check_dist.ps1 -LauncherOnly` fails a package that has them. The
  installer's LauncherOnly delete of `{app}\av*.dll` and `sw*.dll` stays: it
  clears an earlier package's copies on an upgrade.
- **The files** (`game_asset_name`): Windows takes the zip, never the Setup
  (`MW3-alone-<v>-win64.zip`, `mw3pm-<pm v>-win64.zip`,
  `MW1-Remake-<mw1 v>-win64.zip`); the Mac the disk image (`MW3-alone-`,
  `PM-Rebuild-`, `MW1-Remake-` `...-mac.dmg`: attached read-only, its app
  copied out); Linux the AppImage (unpacked with its own
  `--appimage-extract`, no FUSE needed). Each is checked against its
  release's `SHA256SUMS` line; nothing is installed without one.
- **The card.** A game not installed shows DOWNLOAD (2026-11-23: no "install" on the launcher's own buttons; was INSTALL) (with the version and the
  download's size) where PLAY goes; offline it says it can't reach the
  server and points to its page's INSTALL FROM A DOWNLOADED FILE. An installed game with a newer
  release splits its PLAY button (2026-11-22: "the main button can
  be play, and there can be a divider on the end"): PLAY (its word centred
  in its own part, 2026-11-24), a short divider,
  and at its end a download arrow over the version, which is that game's
  UPDATE (its own button for clicks, focus and the checks, logged as
  "<GAME> UPDATE"). Since the family cards each tab's game splits its own
  button the same way. Nothing installs until the player presses one.
- **Where.** The launcher's own games folder, per user and writable without
  rights: `%LOCALAPPDATA%\BattleTech\games`,
  `~/Library/Application Support/BattleTech/games`,
  `~/.local/share/BattleTech/games` (`$XDG_DATA_HOME`); up to 1.3.1 under
  `MicroProse/BattleTech`, moved across once (program.md, The family
  folder). One
  folder a game (`mw3`, `pm`, `mw1`), each with `rebuild-game.txt` (game,
  tag, file, its SHA-256, github or file). The games folder carries
  `rebuild-games.txt`; a folder is unpacked into `.incoming` (marked) and
  swapped in, the old one moved aside and removed last. The launcher removes
  or replaces only folders that carry its marks; anything else in the way
  stops the install with a message.
- **The player's files are never touched.** Each game copies what it needs
  from the player's original into its own data folder (since 1.2.3), apart
  from the program, so an update replaces only the program: the original is
  never asked for again.
- **A game beside the launcher wins.** A package or development build that
  carries a game (MW3 alone, `build/`) starts that one, as before; its card
  has no UPDATE (it updates with its package). The Windows Setup of the
  launcher alone removes an earlier package's game programs from its folder
  (installer.iss, `LauncherOnly`), so an update from 1.2.4 does not keep
  starting old copies; the Mac app and the AppImage are replaced whole.
- **INSTALL FROM A DOWNLOADED FILE** (a game's page; ADD FROM FILE on the bottom row until 2026-11-24): a game's download from
  anywhere (a modder's build, no internet). A `SHA256SUMS` beside it is
  checked: a match installs, a mismatch is refused; without one the player
  is told it can't be checked and asked (ADD ANYWAY). Which game it is
  comes from the program inside it; the full package (more than one game) is
  refused.
- **Started from there.** An installed game runs from its own folder, so the
  AppImage launcher no longer waits for it to end (that wait was for a game
  inside its own mount, `in_own_mount`). The movies' converter of an
  installed MechWarrior 3 is used when the launcher has none beside it.
- **Code.** `src/upgrades/update/games.{h,cpp}` (the logic: tags, files,
  the record, a card's verdict; tests `games_*` in `test_update.cpp`),
  `src/frontend/sdl/sdl_games.{h,cpp}` (the folder, check, download,
  unpacking, swap). Checks: `MW3_GAMES_DIR`, `MW3_GAMES_API`,
  `MW3_LAUNCHER_GAME_INSTALL=<mw3|pm|mw1>` (DOWNLOAD or UPDATE pressed once
  the answer is in), `MW3_LAUNCHER_INSTALL_FILE=1` with
  `MW3_LAUNCHER_PICKER=path:<file>`, `MW3_LAUNCHER_INSTALL_ANYWAY=1`.

### The original game's files (2026-11-26)

A game whose catalog entry lists `"original"` sources (The games catalog;
MechWarrior 3 and Pirate's Moon since revision 5, the MechWarrior 1 games
since revision 6) gets them on DOWNLOAD, right after its own release is
installed, and since 2.3.0 whenever its status says they are missing
(Original files on their own, below).
DOWNLOAD is the player's consent, so no question and no confirm screen
follows (decided 2026-11-26). Only the progress and the usual CANCEL show.

- **When.** Once a card's DOWNLOAD is installed (not an UPDATE, not INSTALL
  FROM A DOWNLOADED FILE), the launcher asks
  the game's `--status` (its write folder passed, as for every status). It
  fetches only when the game has no files yet (`missing`; `incomplete` is
  some of them, left to its GAME FILES) and answers a served setup
  (`setup` >= 1). Otherwise the log says why
  (`original: <key>: not fetched: it has its game files`, `...: no answer`,
  `...: its setup is not one the launcher drives`).
- **The fetch** (`sdlfe::games::get_original`). The work is "GETTING THE
  ORIGINAL GAME FILES". Each source is fetched in turn with the release
  downloads' curl (`curl_download`: HTTPS only, redirects too), into
  `<temp>/MW3-Rebuild-originals/<name>`. That folder carries the mark
  `rebuild-original-download.txt`. A folder of that name without the mark
  that holds anything is never written to, and the fetch stops there. Each
  file's size and then its SHA-256 are checked. A bad one is logged
  (`original: <url>: <why>`), deleted and the next source tried.
- **A slow source left for the next** (2.3.1, 2026-11-29). While a later
  source is listed, one that is too slow or would take too long is left
  (`sdlfe::games::fetch_sources`, re-kit's `rekit/slow_watch.h`, the
  rule a game's own download uses). After `download_switch_after_seconds`
  (60), its speed over the last `download_switch_window_seconds` (30) under
  `download_switch_bytes_per_second` (256 KB/s), or at that speed past
  `download_switch_max_seconds` (1200) from its first request: its part is
  removed and the next starts from its first byte, logged as `original:
  <name> from <host>: <why>: trying <next> from <host>`. The last source is
  never left; only curl's stall rule gives it up. The four keys are the
  kit's own names, defaults and ranges, in `launcher-settings.json`. Test:
  `launcher_original_leaves_a_slow_source_for_the_next` (a stand-in server:
  by speed, by time, and a slow last source kept; breaks caught: the watch
  never fed, a switch taken as the player's cancel).
- **The hand-over.** The good file goes to the game's own served setup
  exactly as PICK A FILE sends a pick: `--setup --look <file>`, then
  `--install <file>` with the game's folder. The game imports it by its own
  recipe. The launcher copies nothing into a game's folder.
- **Afterwards** the file is deleted, success or not, and the folder goes
  with its mark once nothing else is in it.
  - Success: `original: <key>: set up at <where>`, and the game's panel
    reads its status again.
  - Failure of any kind (every source bad, the setup refusing the file, a
    cancel, the folder not ours): `original: <key>: not set up: <why>`. The
    status line then says "<name> is installed. Its original game files
    could not be fetched (<why>): GET GAME FILES on its card tries again, or
    finds your own copy." (2.3.0; the card's button opens the files screen
    with RETRY first).
- **A game run on its own** offers the same download from its find screen
  when its recipe names a catalog (re-kit DESIGN.md, Original files).
- Checked: `sdl_program_launcher_gets_a_games_original_files`. A stand-in
  game's release is served by file://. Its status lacks files until its
  setup is handed a file. The cases are a good source, a wrong sum, a cut
  file, a missing source then a good one, a setup that refuses the file, no
  source, the temp folder's name taken by someone's own folder, and a game
  that has its files already. Each checks that the temp file is gone.

### Original files on their own (2.3.0, 2026-11-28)

Before 2.3.0 the fetch ran only after a card's first DOWNLOAD. A game
installed before its catalog entry listed a source (every MechWarrior 1
Remake before revision 6), updated, linked, or installed by its own Setup or
AppImage never got its files, and its card said only a grayed PLAY (a
player's report, 2026-11-28). Now `auto_original`, run from the run loop
when nothing else is going on (the main screen, no work, no question, no
update queue), fetches them for the first installed game whose `--status`
says `missing`, whose setup is served and whose catalog lists a source
(`can_fetch_original`). No question at any size: the game is the player's.

- **On its card**, not the work screen: the card's first line follows the
  work's stage and percent (`model`, `original_panel_`), its button is
  CANCEL. The log says `original: <key>: its game files are missing:
  fetched without a press` and `... (N sources ...), on its card`.
- **Once per state change.** `original_tried_` is set by every fetch and
  cleared by `original_state_changed`: an install or update
  (`game_installed`), a refresh of the game (`resolve_game(i, true)`: a
  link, an uninstall), and the presses below. A failure is kept in
  `original_failed_` (shown on the card and on its files screen) until the
  player acts or the launcher starts again; it is never retried in a loop.
- **Check runs** (hidden, a shot) fetch only with
  `MW3_LAUNCHER_AUTO_ORIGINAL=1` or a live check, so no other check
  downloads anything it did not ask for.
- **Who pulls** (agreed with the Remake's side): started by the launcher
  (`RE_LAUNCHER`, non-empty) a game leaves its files to the launcher, which pulls at
  DOWNLOAD, UPDATE, link and start; started alone, the game's own setup
  offers the download (re-kit, Original files).
- **The files screen** offers DOWNLOAD THE GAME FILES first (`kGetOriginal`,
  the catalog's note and size under it) while the game's files are missing
  and a source is listed; after a failure it says RETRY THE DOWNLOAD and
  the status line gives the reason. That one runs on the work screen.

### Original files shared (2.3.0, 2026-11-28)

Before anything is downloaded, `get_original` asks the game
`--setup --shared [--folder <L>]` (re-kit, served like `--install`,
its progress lines then done). The launcher has no game's file list, so
the game itself copies another family game's install made from the same
source, checked file by file: ok, with `where`, means set up and nothing
downloaded (`original: copied from another game's install at <where>`).
Not ok ("no other game holds these original files", a copy that failed)
means the download as before (`original: not shared: <why>`). Asked only
of a game whose status says `"setup": 2`; any other is not asked
(`original: <key>: --shared not asked: its setup (1) does not serve it`),
since a game released before it starts on the verb (The setup kit's
contract, the rule). A game whose catalog source
is listed records it in its install (`rebuild-source.txt`), so the next
game sharing it copies. Today the MechWarrior 1 Remake and MechWarrior 1
Rebuild list the 1989 source. Checked by the blocked-card test's
"shared" case (the stand-in says setup 2 and copies; no download, no
`--look`); every other case's stand-ins say setup 1 and would start on
`--shared`, and the test checks they are never asked it.

Then the player's own copy, before any download (2.0.0's rule: each game
uses your own copy if it finds one): the game's own `--setup --search`
(an installed original, a disc in a drive, an image it knows; the
setting `game_setup_search_seconds`), then `--look` on what it found. In
place (the copy in use already) means done; otherwise `--install` from
where it is, as the files screen's FIND does
(`original: your own copy at <path> set up: nothing downloaded`). Only
with no copy found (`original: no copy of yours found`), one not taken,
or one whose install failed, is anything downloaded. So a player with
MechWarrior 3 installed from their disc, not linked, is set up from it
at the launcher's start, never sent a 625 MB download. The order is
shared copy, own copy, download. Checked by the "own_copy" case.

### A blocked card (2.3.0, 2026-11-28)

What stops a card's PLAY is its button (`blocked`), the first missing thing
naming it; the status line lists all of them while the button is under the
mouse or focused ("Missing: Pirate's Moon, its game files"). Since 2.5.2 the
banner's button says SET UP for each of the three; the log's `card` line and
the press keep the names below:

- **GET <GAME>** (`kFixGet` + the need): a game it needs (the catalog's
  `needs`, in the catalog's order) is not installed. The press asks the
  needs question for the blocked game (`ask_needs(i, true)`: "MechWarrior 1
  Remake needs Pirate's Moon. Install it? Up to N MB.", INSTALL), then
  installs the needs as a DOWNLOAD would, their original files included.
- **SET UP <GAME>** (`kFixSetUp` + the need): the need is installed but its
  game files are not set up (`need_where` empty); the press opens that
  game's files screen.
- **GET GAME FILES** (`kFixFiles` + the game): its own files are missing
  and a source is listed, or their download failed. The press fetches them
  on the card; after a failure (or with no source) it opens its files
  screen, RETRY first.

A game whose files are missing with no source keeps PLAY, which opens its
own setup as before. Checked by
`sdl_program_launcher_fetches_missing_original_files_and_names_what_blocks_a_card`:
an installed game and a linked copy fetched without a press, a failed fetch
tried once, a check run without the switch fetching nothing, a blocked card
(GET NEED REBUILD, its tooltip) pressed through to the need installed and
PLAY, a need without a release named in the question, a copy taken from
another game, the player's own copy found, and a search that says nothing
stopped by its card's CANCEL.
`MW3_LAUNCHER_PRESS=<name>` (checks) presses a button by its log name once
it is enabled on the main screen (a card's CANCEL too, while it fetches; the
press is logged with the card's line), and with
`MW3_LAUNCHER_PRESS_WHEN=<path>` only once that file is there; each card's
button is logged as it changes (`card <name>: <label> (<tip>)`).

The fetch runs on the job's own thread, so the window goes on while a game's
search looks through the disks for up to `search_seconds` (120 by default):
the card reads "Looking for your copy of the game" (or the step the search
names) beside CANCEL. The job polls every 20 ms, so CANCEL tells a search
that says nothing to stop ("cancel" on its input, killed 30 s later if it
does not), and nothing after the search is asked. The fetch started without
a press takes the game's status from the start's check instead of asking
again on the window's thread.

### Offline (2026-11-27)

The launcher counts as offline when every game's repo was asked and none answered (each game's check `kFailed`).
A game marked `coming_soon` with no release found doesn't count: its repo may not be there yet. Then only the installed
games and those coming are listed, so nothing on the list needs the network to work. When neither is there, the list's place says "Can't connect to the internet, and no game is installed yet. Check your connection or
firewall, then press CHECK FOR UPDATES to try again." CHECK FOR UPDATES asks the catalog and every repo again, and the
first answer brings the whole list back. There is no sign-in of any kind. A check run never asks the network and so
never counts as offline; `MW3_LAUNCHER_OFFLINE` makes one, for shots and tests.

### A dropped download (2026-11-27)

`curl_download` (and the kit's `fetch_url`, which the games' own setup uses) tries again after 5 s when the connection
drops: curl's codes 6, 7, 18, 28, 35, 52, 55 and 56, or a file of known size that came short. Each try resumes from the
`.part` file's end (`--continue-at -`), up to 5 tries, as long as each try gets further. A server that will not resume
(curl 33, HTTP 416) starts it over once. The finished file is still checked whole (size and SHA-256) by the caller,
so a resume can never install a bad file. Test: `launcher_download_resumes_after_a_dropped_connection`, where a
stand-in server on this computer (plain http, allowed only for 127.0.0.1 under `MW3_DOWNLOAD_LOCAL_HTTP`) drops a 3 MB
file halfway.

**What a failed one says (BT-176).** curl's 23 is a full disk or a file it can't write, in the same words: the free
space there tells which (`write_failure`). `failure_words` then names no room, a folder that can't be written, a
damaged file (only our own size and SHA-256 checks), or the connection; it called every "destination" damaged before.
Free space is always asked through the kit's `free_space` (`rekit/files.h`): the Mac's library says -1 for a full disk.
Tests: `sdl_update_failure_words_name_the_cause`, `sdl_update_says_a_full_disk` (on Windows it needs
`MW3_TEST_FULL_DISK`, a folder on a small virtual disk with under 8 MB free).

### A game's needs (2.0.1, 2026-11-27)

DOWNLOAD on a game whose catalog `needs` names a game that is not installed
(the MechWarrior 1 Remake: MechWarrior 3 and Pirate's Moon) asks once, in
the launcher's usual box: "MechWarrior 1 Remake needs MechWarrior 3 and
Pirate's Moon. Install all three? Up to N MB.", INSTALL ALL or CANCEL
(the question `needs`, `ask_needs`). Only DOWNLOAD asks; the panels and PLAY say what
is missing as before (MechWarrior 1, above).

- **Which needs.** Each key in `needs` whose game has no program here (not
  installed, not beside the launcher) and has a release for this computer.
  Since 2.3.0 none is skipped silently: a need whose check is still asking
  is waited for ("Checking Pirate's Moon...", `needs_wait_`, asked again
  once it answers), and one without a release (offline, none for this
  platform) is named in the question with its reason ("It also needs X,
  which can't be downloaded right now (<reason>)"; when it is the only one,
  "Install <game> on its own?" with INSTALL ANYWAY, which asks the place as
  a first install does).
- **N** is the sum of the job's parts (`needs_parts`): each missing need's
  package, its original files (the catalog's first `original`, else
  `compact`) unless its game files are already known (`need_where`, the
  same folder `--with` would give), then the game's package and, on a first
  install, its own original files. "Up to": a need's setup that finds a
  copy (a disc in a drive, an install) skips their download.
- **INSTALL ALL** starts one job (one bar, `launcher_job.h`) and queues
  the needs, then the game, as one group (the kit's `core/group.h`); each is installed by
  `install_game_now` exactly as its own DOWNLOAD would (its package, then
  `get_original` when its status says its files are missing), into its
  usual folder (the place screen is not asked). `got_original` goes on to
  the next in the group after MechWarrior 3's or Pirate's Moon's files are
  put in use; MechWarrior 3's notes screen waits for PLAY (`mw3_ready`,
  still unseen) while the group runs.
- **CANCEL** during the job, or a failure, stops the group there: what is
  installed stays, the rest is not started. A need whose original files alone
  fail doesn't stop it.
- **The Remake's status** is then asked with the new copies (`--with`),
  as `find_mw1` does after any install.
- Checked by `sdl_program_launcher_installs_what_a_game_needs` (a stand-in
  game needing another: the box's words and total, the need installed and
  set up first in the same job, not pressed, CANCEL during the need's
  original files). The MechWarrior 3 and Pirate's Moon branches of
  `got_original` (use_install, use_pm) are not run by a check.
- `MW3_LAUNCHER_NEEDS_GO` (checks): INSTALL ALL pressed.

### Counts (updates 2.1.0, 2026-11-27; installs 2026-11-30)

The launcher reports each install and update it makes, and its own, once
each, so the site counts them apart from GitHub's download totals. A game
counts what it did itself (its setup, its menu's update, an update put in
place by hand) through the setup kit (the kit's docs/counts.md), with the
same fields.

- **What is sent.** One request:
  `GET <counts>?f=<family>&kind=install|update|self&game=<catalog key, or launcher>&from=<old
  version>&to=<new version>&launcher=<this launcher's version>&via=launcher|hand&src=github|mirror|none`.
  `f` is family.json's `report_name` (`battletech`; BT-218, from 2.7.0), as in
  the report: the site takes only the names it knows, and counts a request
  without one (a launcher before 2.7.0, a game's own) as BattleTech's.
  An install's `from` is empty. `src` is the home the package actually came
  from (`Fetched::github`: GitHub's list, `Release::first_home`, served it),
  `none` when the launcher downloaded nothing. Each value is cut to the
  site's `[A-Za-z0-9._-]{1,40}` (another character becomes `_`). Nothing
  else from the launcher: no name, no account, no machine id, no file paths.
  The site keeps counts only.
- **When.**
  - A game's UPDATE (UPDATE ALL's too) and DOWNLOAD, installed and checked:
    `kind=update` or `kind=install`, from `game_work_ended`. A
    linked copy updated by its own `--update` is counted by the game (the
    kit, `via=launcher`), not here.
  - INSTALL FROM A DOWNLOADED FILE: `kind=install&src=none`, the version
    the installed program names.
  - The launcher's own update: the old one writes `launcher-updated.txt` in
    its data folder before the restart (on Windows the new Setup runs after
    it quits, so "installed" is only known there); the new one takes it at
    its first start (read and removed, so never twice) and sends
    `kind=self`. A note whose `to` is not this launcher's version (a Setup
    that did not finish) is dropped.
  - The launcher's own install and an update put in place by hand
    (`sdlfe::launcher_start`, from `launcher-version.txt` in the data
    folder: the highest version started there, never lowered):
    `kind=install&game=launcher` when there is no record, no launcher ran
    there before (no `mw3launcher.log`, read before this start writes it)
    and no note; `kind=update&via=hand&from=<recorded>` when an older
    version is recorded and no note. An older launcher started in turn
    records nothing. The first start of a launcher that already ran there
    before the record came records only. The setup programs (`mw3`'s and
    `mw3pm`'s find screens, `own_setup()`) record nothing.
  - Each on its own thread (`count_update`), 3 s at most, never retried,
    its answer ignored; a failure is one log line. The launcher's own
    counts wait until a catalog naming counts is in use, or are dropped
    after the start's catalog fetch when none does.
- **Where.** The catalog's top-level `"counts"`
  (`https://reverse-engineered.com/launcher/hit`), https only. A newer
  fetched catalog's value wins over the built-in's, none included, so the
  site can stop it without a release. Older launchers ignore the field.
- **Off.** `"send_update_counts": false` (or 0) in the player's
  `launcher-settings.json` (docs/launcher-config.md) sends nothing, installs
  included (the key's name kept from 2.1.0), and since 2.5.4 no report
  either (The report, below): one switch for everything sent. A player's file
  that is there but can't be read (a comma too many, a comment) sends nothing
  either, nor does a value that is not a number, true or false (BT-176).
- **Our own runs (BT-143, 2.5.4).** With `REKIT_OWN_TRAFFIC=1` in the
  environment a count carries `&own=1` at its end and every User-Agent ends
  in ` own` (`MW3-Rebuild-launcher/2.5.4 own`); the setup kit's fetches send
  `re-setup-kit/<its commit>` and ` own` the same way. They still send, so
  the site counts our traffic apart and a broken mark shows.
- **Check runs.** A hidden or `--launcher-shot` start sends only to
  `MW3_COUNTS_TO` (a stand-in server), never to the catalog's address: each
  check's fresh data folder would be an install.
- **Launcher starts.** Every `curl_get` (the catalog fetch, its `.sig`, the
  releases lists) sends `User-Agent: MW3-Rebuild-launcher/<version>`, so the
  site counts the catalog fetches by launcher version.
- Checked by `sdl_program_launcher_counts_updates` (a stand-in server:
  update from GitHub and from the mirror, a DOWNLOAD, INSTALL FROM A FILE,
  switch off, no field, the new launcher's note and one for another
  version, the launcher's own install, a launcher seen before, a hand
  update, an older launcher, a hand update with the switch off, a check
  run, the User-Agent) and `sdl_program_launcher_takes_a_catalog_while_open`
  (a real self-update's note taken by the relaunched launcher).

### The Mac's disk image (2.0.1, 2026-11-27)

A game's package on the Mac is a disk image: attached read-only out of
sight (`MW3-Rebuild-game-mount-*` in the temp folder), its app copied out,
detached. The first detach after macOS sees a new app took 10.6 s (its
first look holds the volume), so the bar sat at 100%. Since 2.0.1 the
install ends once the app is copied: `detach_soon` starts the detach in a
shell of its own session (`POSIX_SPAWN_SETSID`, so nothing that ends the
launcher's process group cuts it off), tried 3 times 5 s apart, which then
removes the empty mount folder. The launcher's own update (its
`-update-mount-*`) does the same, so the restart does not wait. An update
staged in the background mounts at `-stage-mount-*`.

At each start `clear_old_mounts` looks at the temp folder for these names:
one from over 10 minutes ago (its name's number is the system clock since
boot, so also any from before a restart) is detached when still attached
and removed when empty; one made just now (another launcher's install), one
with files in it, or any other name is left alone. Checked by
`sdl_games_detaches_disk_images_behind_the_install` and
`sdl_update_installs_the_mac_app`.

**hdiutil's own check skipped for a checked download (BT-98, 2026-12-17).** On a
file it has not seen before, `hdiutil attach` checks the image's own checksums
first: 2 to 4 s for Revenge's 62 MB image, every install and update, since each
download is a new file. A download the launcher has already checked (its SHA-256
against signed sums, GitHub's sums, or the signed catalog) is attached with
`-noverify` (`dmg_attach_args`), which takes the attach to about 0.3 s. A disk
image the player picks (INSTALL FROM A DOWNLOADED FILE) has been checked against
nothing signed, at most the `SHA256SUMS` they put beside it, so hdiutil still
checks it. The log says which (`<file> attached without hdiutil's own check` or
`with hdiutil's own check`). Measured through a Release launcher at `ulimit -n 256`,
with a fresh copy of Revenge 1.2.0's image each time, from "Installing" to the game's
status read after it: 6.48, 3.84 and 2.67 s before, 1.28, 1.25 and 1.26 s after (an
update: 3.68, 3.34 and 4.19 s before, 1.18, 1.78 and 1.25 after). The first numbers
written here (5.0 s to 2.5 s) came from a Debug build, whose SHA-256 is slower; the
saving, about 2.5 s, is the same. Checked by
`sdl_dmg_attach_skips_its_check_only_for_a_checked_file` and
`sdl_program_launcher_installs_either_disk_image_layout` (downloaded: skipped;
picked: checked).

## Where a game goes (2026-11-22)

"Everything can be installed in the same location the user picks", and
the saves "should probably stay in the normal user folder, for modding
purposes". So each game has a folder of its own that the player picks, holding
its program and its game files; pilots, saves, settings and mods stay in the
user folder (the write dir). Its music and converted movies go there too
("we can have it look inside the game folder for movies and music"):
`sdlfe::media_dir(install, write_dir)` is the folder above the install when it
carries the game's mark, else the user folder as before; the game mounts it
after the install (`music/`, `video/*.fmv`), and the conversions (the
launcher's and the game's first-run one), ADD FROM MY DISC and a disc
install's music write there. A rip the player put in the user folder's
`music` still counts. Moving an install into a game's folder later converts
the movies again, once, there.

- **A card's first DOWNLOAD** asks where (the question `where`: CHANGE FOLDER, then
  DOWNLOAD, large, amber and focused in the middle, then BACK; INSTALL of the
  game files is laid out the same, `add_choices`, 2026-11-24), the default being the games folder above. The program went under
  the picked folder as under the games folder (`<folder>/<key>`; from 2.3.0
  directly in `<folder>/<Game>`, The game's folder below), and the
  folder is kept in mw3.cfg as `games_<key>=` (every catalog game, kit games included; the owner, 2026-12-17: "i want
  people to be able to pick their install location"), read at every start (in a game's own setup too). UPDATE goes
  where the game is, unasked. A new or empty folder picked is the game's folder itself; any other gets the game's
  folder inside it (`game_folder_in`), and one that holds someone else's files is refused (`claim_game_folder`).
  The main screen's INSTALL FROM A DOWNLOADED FILE still installs into the games folder and forgets a picked one (its
  unpacking is staged inside the games folder, and a rename does not cross drives). The page's LOCATE with a release's
  file (BT-117) asks where (`where` with INSTALL, "INSTALL <GAME> FROM <FILE>?"), stages inside the picked folder and
  keeps it as `games_<key>=`.
- **A files row's DOWNLOAD** (BT-117) asks where the original files go the same way ("DOWNLOAD <FILES' NAME>?"), the
  default beside the game (its folder); the kit's `--setup --install <file> --folder <it>` puts them in its
  `install/`. Kept in mw3.cfg as `files_<key>=` ("" for the game's own folder) for the next download and the card's
  own GET GAME FILES; until 2.5.3 they went into the game's folder (else the program's default) unasked. Check:
  `MW3_LAUNCHER_FILES_PLACE` (that folder picked, "" the one shown, then DOWNLOAD). Test:
  `sdl_program_launcher_downloads_go_where_asked`.
- **"Use these game files?"** has CHANGE FOLDER beside INSTALL, in the
  launcher and in each game's own setup (`mw3 --setup`, `mw3pm`). The game
  files go into `<folder>/install` (mw3.cfg `install=`, `pm_install=` as
  before), the default being the folder its card's DOWNLOAD picked, else the
  user folder's `install`. The line under the find says where, fitted to one
  line.
- **The game folder's own files first** (issue #10, 2026-11-23). A player put 1.3 on E: while an older
  rebuild's copy of the game files stayed on C:, named by mw3.cfg's `install=`; the launcher used C:. The
  lookup now tries `<the card's folder>/install` (`games_mw3=`) before `install=`; when the files are only
  elsewhere they are offered as a find is ("Use these game files?", INSTALL copies them into the game's
  folder), never used in place, and the old copy is never touched. mw3 started on its own does the same
  (`sdlfe::own_game_files`: the nearest folder above the program carrying the game's mark). Test:
  `sdl_program_launcher_takes_the_game_folders_own_files_first`.
  Pirate's Moon and MechWarrior (1989) the same (2026-11-24: "they should get the latest copy"; found
  by MW1's lead in the shared lookups): Pirate's Moon's `<its folder>/install` (`games_pm=`), then its
  user folder's `install`, before `pm_install=`; MW1's `mw1/game` in the write dir before `mw1_game=`.
  Ours found, mw3.cfg follows it ("<game> in our folder X, not Y: ours in use"); with none of ours, the
  setting is used as before.
- **Whose folder.** A picked folder is the game's when it is empty or carries
  this game's mark (`rebuild-game-folder.txt`, `game=<key>`), else a folder
  named for the game inside it (`MechWarrior 3`, `Pirate's Moon`,
  `MechWarrior 1 Remake`): a drive's top or someone's folder is never filled
  loose. Before anything goes in, the folder is claimed
  (`sdlfe::games::claim_game_folder`): made when missing, given the games
  folder's mark and the game's; one holding anything else is refused and
  nothing is written. An install that stops or fails takes both marks away
  again, and the folder if it made it (BT-227: `expect_claim`, `undo_claim`,
  `keep_claim`). `game_folder_in` and `claim_game_folder` are in
  `sdl_games`; they move to the setup kit with the setup screen.
- **The headers.** Each setup screen names the game it sets up, with its badge
  (`kHeaderNames`: MECHWARRIOR 3, MECHWARRIOR 3: PIRATE'S MOON, MECHWARRIOR 1
  REMAKE, MECHWARRIOR 1 for the 1989 game's PLAY ORIGINAL), never the
  launcher's title (the kit is game-agnostic); the metal bands stay. The
  cards, the launcher's own update and a checked download keep the launcher's.
  Logged as `header <title>`.

Checks: `MW3_LAUNCHER_INSTALL_TO=<folder>` (the card INSTALL's CHANGE FOLDER
pick, with `MW3_LAUNCHER_GAME_INSTALL`), `MW3_LAUNCHER_FILES_TO=<folder>` (the
game files' pick); shots `--launcher-screen place`, `found` (`mw1found` and
`mw1origfound` until b5). Test: `sdl_program_launcher_finds_the_game_then_plays` (CHANGE
FOLDER into a folder holding someone's file; someone's own `MechWarrior 3`
folder refused), the screens test and PM's GAME FILES test (the headers).

### The game's folder (2026-11-28)

From 2.3.0 a game's program goes directly in its folder L: the family
folder's `<root>/<Game>` (`rekit::family_root`, its catalog name), or
INSTALL TO's `<picked>/<Game>`. Its files and the game files sit together
there (`install/`, `music/`, `video/`). INSTALL TO shows the chosen folder
and why it was chosen. Every swap is renames inside L
(`.rebuild-part`, `.rebuild-old`, `.rebuild-gone`), the launcher's record
going in last and out first, so a stop part way is mended at the next start
(`mend`): the new copy whole if its record is in, else the old one back
(The player's files, below).

**Older copies move in at their next UPDATE** ("remove the old one,
transfer old saves over"): 2.x's `games/<key>` and INSTALL TO's
`<picked>/<Game>/<key>`, the latter put aside as `L/.rebuild-older` first
(a program may share the key's name: `mw3` on Linux). `finish_move` removes
the older copy only when L's program answers `--status` for the game with
its files ready and the older one carries the launcher's record. Its data
comes first: `install/`, `music/`, `video/`, and anything its
`rebuild-files.sha256` doesn't list (without one, anything the new copy
lacks). Each is copied into L as `.rebuild-copy-<name>`, checked file by file
(SHA-256) and renamed in. Never only moved. If L holds that name already
and differs, the older copy stays whole and the log says so. The game's
`install=` follows before the older copy goes. A move a stop left is
finished at the next start. An older games folder holding nothing but its
mark afterwards goes too. If L holds something not ours, the update stays in
the older place, logged.

**Data is told from the program by the file list.** A package without its
own `rebuild-files.sha256` gets one at install (before the record), so
in-place updates carry what the game wrote beside its program into the new
copy (checked the same way), and UNINSTALL leaves it. UNINSTALL takes the
record, the program and the list. A player's `install/`, `music/` or `video/`
stays, in L and in an older `games/<key>` alike, and a bare L goes with its
marks.

**The player's files (2.6.1, BT-174).** 2.6.0 and older lost files a player
kept in a game's folder three ways: the mend of a stopped update or uninstall
deleted every entry in L before it put the old ones back; an UNINSTALL that
could not move a file left its moves as they were, which the next start took
for that; and a file inside one of the game's own folders (`lib/mine.txt`)
went with the folder at every update and uninstall. The rules now
(`sdl_games.cpp`):

- *Only what a list names is deleted* (`Owned`): the copy's own
  `rebuild-files.sha256`, the launcher's record, list and marks, a link to
  something inside the copy (lists leave links out), `.DS_Store`, and what a
  signed Mac app's own seal names (a game that updated itself there leaves
  the launcher's list behind). Everything else is the player's.
- *What is not the program's goes back where it was* (`drop_copy`,
  `give_back`), or, when the new copy has that name, when it was inside an
  app, or when no list tells whose it is, into L's `kept files`. It is logged
  ("is not the program's: kept at").
- *No list, or one that can't be read:* a copy from before 2.3.0. UNINSTALL
  takes the program and the record, an update what the new copy's list names.
  The rest stays, logged.
- *A move that fails* undoes the ones before it, the record last. If one of
  those is held too, everything stays put and the next start goes on. Until
  then no install or uninstall runs over it ("... that stopped part way in L
  can't be put right yet: close the game and try again").
- *The mend* (`put_back`) takes the new copy's files out again by its list,
  back into `.rebuild-part` (one of them is a file the list names that the
  part no longer has), then puts the old copy's back, the record last.
  Something else in an old file's place goes to `kept files`. It deletes
  nothing until the game is whole, and a folder 2.6.0 or older left half done
  mends the same way.
- An older launcher's `games/<key>` is updated and removed by the same code,
  inside that folder. A `.<key>.old` left beside it is renamed back when
  `<key>` has gone and it is whole (`mend_place`).
- *The original game's files* (BT-193): UNINSTALL AND REMOVE GAME FILES, and
  the launcher's own earlier `install` once other files are in use, go
  through the kit's `remove_install`. Files its list doesn't name, and game
  files changed since, go to `kept files/install` beside it. An `install`
  with no list stays (set up before 2026-11-29). One a stop left half gone
  (`.install.removing`) is finished at the next start. The rules are now the
  kit's (`rekit/player_files.h`), used by a game's own update and setup too.
  An `install` whose first list CHECK MY FILES made is taken as one with no
  list: that list may name a mod (the kit's DESIGN.md, A list made later).
- *The launcher's own update on the Mac* (BT-193): what the player put in the
  old app goes to `kept files` in the launcher's settings folder, for a
  clicked update and one put in place at a start.
- *A background update:* UNINSTALL, and INSTALL FROM A FILE, stop it and wait
  for it to end before they touch the folder (`Jobs::take`); one already being
  put in place finishes first. It went in even if the uninstall or the install
  is then canceled, so the game is looked at again after either. LOCATE THE
  REBUILD and UNLINK are refused while one is being put in place. A finished download is put in place only while the game is still
  installed.
- *A running game* started outside the launcher (one it started has its
  UNINSTALL grayed) is not uninstalled: "Game X is running. Close it and try
  again" (BT-175). Windows lets a running program be moved, so the game went
  from under it. An UPDATE goes in under one; what it still holds is
  cleared at a later start.

Tests: `tests/launcher/test_folder_swaps.cpp` stops an update and an uninstall
before every change they make on disk (`disk_step`), then their mend before
every change of its own, and fails each change alone and with all after it.
`game_folder_mends_what_an_older_launcher_left` lays out what 2.6.0 left at
each of its moves and of its own mend, and holds ours up at each change. `sdl_program_launcher_uninstall_stops_a_background_update`,
`launcher_uninstall_refused_while_the_game_runs`,
`sdl_program_launcher_uninstall_keeps_what_the_player_put_in_the_game_files`;
the kit's `tests/test_player_files.cpp`.

**No leftovers of the launcher's own:** at every start the downloaded update
an hour old in the temp folder's `MW3-Rebuild-update` is removed, and so is
a `.old` or `.new` beside the running app or AppImage that a swap could not
remove (only ours: an AppImage file, or a folder holding our launcher). A
portable copy's replaced files go by their list as before.

Tests: `sdl_program_launcher_moves_its_copies_into_the_game_folder`
(default, picked, stranger, differs, stopped, not_ready, swap, in_l, the
download cleanup), `sdl_games_uninstall_keeps_the_players_files`,
`sdl_games_move_leaves_no_bare_games_folder`, and nine breaks.
