# The repos, how they connect, and how a release is deployed

This file is the same in every repo of the family. Edit the copy in
[mw3-re](https://github.com/telltaleatheist/mw3-re/blob/main/DEPLOY.md) (the
hub, where the download is built), then copy it to the others.

## The repos

| Repo | What it is | Its tags | Its Releases page holds |
|---|---|---|---|
| [mw3-re](https://github.com/telltaleatheist/mw3-re) | **The hub.** The launcher (named BattleTech), its packaging, the games catalog (`catalog/`) and this page | `vX.Y.Z` (the launcher's version) | **The download**: the launcher for every platform and `SHA256SUMS`. The launcher's updates come from here |
| [mech3-re](https://github.com/telltaleatheist/mech3-re) | MechWarrior 3 | `vX.Y.Z` | MechWarrior 3 alone (`MW3-alone-...`), which the launcher downloads |
| [mech3-pm-re](https://github.com/telltaleatheist/mech3-pm-re) | Pirate's Moon: a complete copy of the game with Pirate's Moon's changes in place | `pm-vX.Y.Z` | Pirate's Moon alone (`PM-Rebuild-...`) |
| [mech1-remake-re](https://github.com/telltaleatheist/mech1-remake-re) | MechWarrior 1 Remake: MechWarrior (1989)'s campaign on this engine | `mw1-vX.Y.Z` | MechWarrior 1 Remake (`MW1-Remake-...`) |
| [mech1-re](https://github.com/telltaleatheist/mech1-re) | MechWarrior 1: Reverse Engineered (MW1 Rebuild), MechWarrior (1989) as our own C++ | its own | MW1 Rebuild |
| [inception-re](https://github.com/telltaleatheist/inception-re) and [inception-remake-re](https://github.com/telltaleatheist/inception-remake-re) | BattleTech: The Crescent Hawk's Inception, rebuilt and remade | their own | their own |
| [re-kit](https://github.com/telltaleatheist/re-kit) | The shared "find your game files" kit and the contract between the launcher and each game | none (pinned by commit) | nothing |

The hub's tags before v1.6.1 (v1.5.0 to v1.6.0) point at mech3-re's
commits, from when the launcher was built there. From v1.6.1 the launcher is
tagged on the hub's own main. Each repo's version numbers are its own: a
launcher release and a game release need not share a number.

## How they connect

```
mw3-re  (the original repo; the launcher and the download hub)
  └─ mech3-re          its full history continues here: MechWarrior 3
       └─ mech3-pm-re       a fork: the whole game with Pirate's Moon's changes in place
            └─ mech1-remake-re   a fork of Pirate's Moon: MW1's campaign on the same engine

re-kit  (a git submodule at extern/re-kit in the hub and in each game repo)
```

- **mw3-re is the base of all of them.** mech3-re was pushed with mw3-re's
  whole history, mech3-pm-re from its `pm` branch and mech1-remake-re from
  its `mw1` branch, so every game repo shares one history. The tree as it was
  at the split (2026-11-21) is on mw3-re's branch `archive/frozen-2026-11-21`
  and its tag `frozen-2026-11-21`; mw3-re's main holds only the launcher.
- **The launcher and the games meet only through the setup kit's contract.**
  The launcher runs a game's program and asks it (`--status`, `--setup`), and
  starts it to play; it carries no game code. Each game sets itself up from
  the player's own copy and starts on its own, without the launcher.
- **Fixes flow down by merge**: mech3-re's main is merged into mech3-pm-re,
  and mech3-pm-re's into mech1-remake-re. Nothing merges back up: Pirate's
  Moon's improvements never reach MechWarrior 3, which stays as it shipped
  plus bug fixes. A bug found downstream that MechWarrior 3 also has is fixed
  on mech3-re (cherry-picked or redone) and comes down again by merge.
- **The setup kit** is pinned by commit in each repo. A kit change reaches a
  program only when its repo moves its submodule.
- **Until the old copy is taken out** (docs/launcher-split.md, step d),
  mech3-re still holds an older copy of the launcher's code (mw3's own find
  screen uses it) and MW3 alone's package still carries a launcher. Launcher
  changes are made on the hub.

## What a player downloads

The launcher, from mw3-re's Releases:

| Platform | The launcher (the one updates take) |
|---|---|
| Windows | `BattleTech-Launcher-v<v>-windows-setup.exe` (or `-windows.zip`; `-windows-portable.zip` keeps everything in its folder) |
| Mac | `BattleTech-Launcher-v<v>-mac-arm64.dmg`, `-mac-intel.dmg` |
| Linux | `BattleTech-Launcher-v<v>-linux.AppImage` |

These are the names from 3.0.0 on. Up to 2.7.x they were `BattleTech-Launcher-Setup-v<v>.exe`, `-v<v>-win64.zip`, `-v<v>-mac.dmg` and
`-v<v>-x86_64.AppImage`, which launchers before 2.7.0 still look for: the games list's `latest` stays on the last release that has them.

The launcher was `MW3-Rebuild-*` up to 2.2.0. Launchers up to 2.2.0, and the
launcher inside MechWarrior 3 alone 1.8.x, take only an
`MW3-Rebuild-Setup-*.exe`, `MW3-Rebuild-*-mac.dmg` or
`MW3-Rebuild-*-x86_64.AppImage`. So each release from 2.3.0 also carries
byte copies of its files under the old names, up to 2.7.x. 3.0.0 and later have the new names alone.

**A 2.7.x hotfix** is built from the `v2.7.0` tag (or the hotfix's own, on top of it) with that tag's own scripts, in a checkout of it:
`tools/package/combined.sh` and `.cmd`, `old_names.py` and `tools/package/sums.py` as its DEPLOY.md says. The scripts here build only
the launcher whose screens are web pages.

- **The launcher downloads each game** from that game's own release when the
  player installs it (docs/launcher.md, Games on demand), into a folder of
  its own, checked against the release's `SHA256SUMS`. Which games there are,
  their repos, tags and asset names come from the games catalog: the copy
  built into the launcher (`src/upgrades/update/games.json`) and the one it
  fetches from the hub (`catalog/games.json` and `catalog/art/` on main, on
  GitHub and on the mirror). The fetched one is used only when its
  `revision` is above the built-in one's.
- **Each program carries its own version**, read from its repo's tag when it
  was built (`git describe`) and stamped into the file. The launcher reads it
  back without running the program.
- **No game files are ever in a package.** Each game copies what it needs
  from the player's own copy into its own settings folder.

## How updates work

The launcher's own update (the setup kit's launcher/src/upgrades/update and src/frontend/sdl/sdl_update.cpp):

1. Asks GitHub for the releases of **mw3-re** and then **mech3-re** (`curl`,
   HTTPS only), and the mirror's copy of each. One not answering is fine.
2. Takes the highest bare `vX.Y.Z` tag that is not a draft or a prerelease
   **and carries this platform's launcher package** (`BattleTech-Launcher-...`,
   or `MW3-Rebuild-...` before 2.3.0). A game's own release (mech3-re's MW3
   alone, any `pm-v` or `mw1-v` tag) is never taken. So no game repo's
   release may carry a `BattleTech-Launcher-...` or `MW3-Rebuild-...` asset.
3. If it's newer than its own version, shows the release's notes and offers
   DOWNLOAD AND INSTALL.
4. Downloads the package and the release's `SHA256SUMS`, and installs only if
   the package's SHA-256 matches its line. A missing line, a mismatch or a cut
   download installs nothing. From the next launcher on, `SHA256SUMS` from a
   home other than GitHub is taken only with its `SHA256SUMS.sig` checking
   against a key in the launcher's sources (docs/launcher.md, Where
   the launcher looks, and signed data).
5. Installs it each platform's normal way: Windows runs the new Setup over
   the install; the Mac copies the new app beside the old one and swaps it
   in; Linux writes the new AppImage beside the old one and swaps it in. The
   old copy is removed only once the new one is in place. Settings, pilots,
   saves, mods and installed games are never touched.

Each installed game is checked the same way against its own repo's releases
(the catalog's `repo`, `tag_prefix` and asset names).

So the launcher package's names, its `SHA256SUMS` and the hub's Releases
page are a contract with every copy already installed. Don't rename the
assets, move the download off mw3-re, or publish without `SHA256SUMS`.

## Deploying a release

Releases are cut by the lead session when the project owner clears them.

**A launcher release (the hub):**

1. **Get main ready:** the launcher's changes, its tests for what changed
   passing (`build/launchertests`), the release notes, and the catalog: a
   change to the games list goes in `catalog/games.json` with its `revision`
   raised, and the built-in copy follows it at the launcher's next release:
   `python3 -I extern/re-kit/tools/list/check_catalog.py --write` writes
   `src/upgrades/update/games.json` from `catalog/games.json` (with its art
   sums) less its `latest` entries, which a launcher takes only from a fetched
   catalog (the built-in may be one revision behind when only those changed),
   and any new badge goes from `catalog/art` into `assets/launcher`. The package build refuses otherwise
   (`extern/re-kit/tools/list/check_catalog.py`, run by `combined.sh` and
   `combined.cmd` on the tag's checkout): a launcher with an older built-in
   shows an older list on any start without a signed cache (1.8.0 shipped
   revision 1, with no Revenge, while 4 was live). The checks use their own
   built-in (`tests/fixtures/builtin-catalog.json`, `MW3_BUILTIN_CATALOG_FILE`),
   so they don't move with it.
2. **Choose the version.** Features raise the second number, fixes alone the
   third (1.3.9 is followed by 1.3.10).
3. **Tag locally, don't push yet:** `vX.Y.Z` on the hub's main.
4. **Build every platform from that tag**, with the kit's scripts (`extern/re-kit/tools/package`; `tools/package/combined.sh` and
   `.cmd` only start them), each with an unpacked CEF of the version the kit names
   (`extern/re-kit/launcher/src/window/CMakeLists.txt`; one for each system, two for the Mac):
   - Mac: `RE_SIGNED_CHROMIUM=<folder> tools/package/combined.sh mac <tag> --deps --cef <CEF for arm64> <CEF for Intel>`
   - Windows (the PC): `tools\package\combined.cmd <tag> <CEF folder>`
   - Linux (WSL on the PC, after Windows), in the kit's Ubuntu 22.04 (its docs/linux-base.md: how to make that folder
     and build the prefix in it; built on a newer system, the launcher doesn't start on Ubuntu 22.04 or Debian 12):
     `RE_LINUX_BASE=<its folder> tools/package/combined.sh linux <tag> <PREFIX> <TOOLS> <CEF folder>`

   The names, pictures, notices and the Setup's own steps are in `packaging/`: `packaging.json`, `installer-extra.iss` (the
   earlier launchers a Setup takes over), the read-mes, `THIRD-PARTY.txt` and `icons/`. The kit's docs/make-a-launcher.md, 13,
   says what each is, and how the libraries are built (`extern/re-kit/tools/deps`).

   Each builds the launcher's package in `build-pkg/dist/<platform>/` and
   runs its checks: every library present, the licenses, no game program or
   game file, no local path or user name, and no version ending in `-dirty`.
   If a platform fails, fix it on main, move the local tag, and rebuild every
   platform from the new tag. The tag is pushed only once all three build.
5. **Gather, sum and sign:** every file of the three `build-pkg/dist` folders but their `SHA256SUMS` in one folder (six
   packages and five `.update`), each checked against its platform's `SHA256SUMS`, then
   `MW3_SIGNING_KEY=<key file> python3 -I extern/re-kit/tools/list/sums.py <folder>`
   writes the release's `SHA256SUMS` and `SHA256SUMS.sig`. Without the
   variable it writes no `.sig`, and only GitHub's copy of the release
   installs.
6. **Push the tag and publish** the `vX.Y.Z` release on mw3-re with the
   files, `SHA256SUMS` and `SHA256SUMS.sig`, not a draft or a prerelease.
7. **Check it live:** download every asset again and check its checksum, then
   run the previous release's launcher, press its update, and confirm it
   finds the new one. Without a window: `MW3_USUAL_FOLDER="<scratch>/usual/MechWarrior 3"
   MW3_PREF_ROOT=<scratch>/pref MW3_LIVE_CHECK=1 MW3_LAUNCHER_FRAMES=600
   mw3launcher --hidden --nosound --write-dir <scratch>/wd` asks the real
   catalog and releases, and its log says what each answered
   (docs/launcher.md, A live check).

**A game release** is built and published in the game's own repo, by its
own checklist (mech3-re's `docs/release.md`), with its files and their lines
of `SHA256SUMS` (signed the same way, `sums.py` with `MW3_SIGNING_KEY`, so
the mirror's copy installs too). It needs no launcher release: installed launchers find it by
the catalog. A new game, or a game's new asset names, is a catalog change on
the hub.

**The catalog** (a change to `catalog/games.json`, its `revision` raised; and
after every release of a game or the launcher, hotfixes included, once its files
are live, so the catalog names it):

0. Look at it first: sign a copy with a throwaway key (`sign.py --new-key`),
   list that key and the copy's `file://` address in a sources file, and run
   `MW3_USUAL_FOLDER="<scratch>/usual/MechWarrior 3" MW3_PREF_ROOT=<scratch>/pref MW3_SOURCES_FILE=<it>
   mw3launcher --launcher-shot <file>.bmp --nosound --write-dir <scratch>/wd`
   (`MW3_LAUNCHER_LIST_Y=<px>` scrolls the list). The real key signs only
   what was looked at.
1. `MW3_SIGNING_KEY=<key file> python3 -I extern/re-kit/tools/list/publish_catalog.py <folder>`
   checks that it reads as a catalog, writes each game's newest release and
   the launcher's into it (`catalog_latest.py`, BT-97: each releases list read
   through `gh`, signed in; each release's `SHA256SUMS` checked against its
   `.sig` with the launcher's keys; every file of the release in it, or nothing
   is signed; the revision raised once when anything changed), writes each art's SHA-256 into it from
   `catalog/art` (`badge_sha256`; a stale one corrected and said; a named art
   missing from `catalog/art` refused), writes `catalog/games.json.sig`
   beside it, and stages `catalog.json`, `catalog.json.sig` and `art/` in
   `<folder>`. A badge's file changed means a new sum, so run it again.
   A release the list doesn't have yet is also looked into for how big each game is unpacked (BT-269; needs `7zz`):
   `MW3_RELEASE_FILES=<folder of the release's files>` on the same command reads them from there by their sums; without it
   they are downloaded from the release.
2. Commit `catalog/games.json` (with its sums) and `catalog/games.json.sig` together on the
   hub's main (GitHub's raw copy and the mirror's then carry both).
3. Copy `<folder>` to the site's `/launcher/` path, served as plain files by
   the web server (`MW3_CATALOG_DEST`, an rsync destination, does it in
   step 1; no address is kept in the repo). A server that caches open
   files (nginx's `open_file_cache`) is reloaded right after: until then it
   may serve the old `catalog.json` beside the new `.sig`, a pair that does
   not check, and launchers fall back to GitHub for that minute.
4. Check the live copy: byte-identical to the signed one, the new
   revision, its signature checking, served uncached; then a launcher's run
   logs `catalog: revision N, fetched`. Last of all, after every release:
   `python3 -I extern/re-kit/tools/list/catalog_latest.py --live` fetches each catalog
   address the launcher asks, checks its signature, and compares every
   `latest` entry with its repo's newest release; it fails naming each game
   (or the launcher) that a catalog lags, which players would not be offered. The site's own runbook (kept with the
   site, not here) has the server's side: where it goes and what is never
   touched there.

**The next launcher** (BT-206; docs/launcher.md, The next launcher). A launcher release with only the new file names
is never `latest`: publishing goes on naming the newest one with the old names. To offer it, commit
`catalog/launcher-next.json`:

    {"offer": true, "needs": {"windows": "10.0.17763", "mac": "13.0", "linux": "2.35"}}

`needs` and the installed sizes are read from the finished files, never written by hand: each platform's package leaves
`build-pkg/next-<system>.json`, and with all four in one place

    python3 -I extern/re-kit/tools/package/next_offer.py offer catalog/launcher-next.json next-windows.json next-linux.json next-mac-arm64.json next-mac-intel.json

writes them in, `"offer"` as it was (`false` in a new file). (`"repo"` when it isn't released on the launcher's own repo, `"tag"` to name one release instead of the newest, `"unpacked": {"mac-arm64.dmg": <bytes>, ...}` for the installed sizes the
launcher looks for room with), then
publish. It is refused without all its files, or while no home in the catalog has a `"downloads"` address. **To take it
back at once:** `"offer": false` (or the file removed), and publish: launchers that have not put it in place stop.
`catalog_latest.py --live` fails while a published catalog and the file differ.

**Its packages** (Deploying a release, 4) have the new names alone and no copies by older ones. `RE_SIGNED_CHROMIUM` is where the signed copy of Chromium's
framework is kept, the same folder for every release (the kit's docs/launcher-window.md, A package's Chromium). The Mac's
two are built one after the other; `MW3_BUILD_JOBS=2` holds a build to that many jobs.

A stop on the Mac loses nothing that is done: the same command with `--go-on` keeps a finished package, and an app that is
notarized. An image that fails with "Resource busy" is tried five times by itself.

Each build also makes the small packages (`.update`, docs/launcher.md, Small updates). Publish them with the whole files;
their sums come into `launcher-next.json` with `next_offer.py`, for that one tag: publishing refuses another release's, or a
missing file. A small update works only from a release with the same Chromium and, on the Mac, the same kept
framework. To see it with the last release's files, before publishing (else every player has the whole download):

    python3 -I extern/re-kit/tools/window/small_update.py check linux <new .update> <new .AppImage> <small-linux.json> <last .AppImage>

**Every player's way to it, before publishing** (BT-189; docs/launcher.md, The way to 3.0.0 rehearsed): on each system, with
its finished files in `<first>` and a next version's in `<next>` (without `--next` it ends at the first), and the released
2.3.0, 2.5.2 and 2.7.0 in `<old>/<tag>` by `gh release download`:

    python3 -I tools/package/rehearse_the_way.py --old <old> --first <first> --next <next> --stand <launcher_stand> --work <new folder>

With `--offer <launcher-next.json> --notes <release page>` the old launchers read the offer and the page to be published.
The Mac's takes `--not-started` with notarized files. The checkout needs the old releases' tags (Windows' twins).

**The homes' "downloads" addresses** (BT-206) go in after the step to the next launcher (2.7.0) is live, as a catalog
revision of their own. Launchers from 2.5.4 on then take their updates by the catalog alone. In `catalog/games.json`'s
`"homes"`, each after its `"releases"`:

    gh: "downloads": "https://github.com/telltaleatheist/{repo}/releases/download/{tag}/{name}"
    om: "downloads": "https://git.owenmorgan.com/telltaleatheist/{repo}/releases/download/{tag}/{name}"

Not in the built-in copy first: `check_catalog.py` refuses a package whose built-in homes differ from the live ones, and
there they do nothing (the newest releases are read only from a fetched catalog). `check_catalog.py --write` brings
them at the next launcher release. Both homes must hold every file of the releases the catalog names: the mirror has no
launcher before 2.6.1.

**The sources switch** (BT-63). A game's entry may carry `"downloads": true` or
`false`. Off, the public file holds no `original` and no `compact` for it at all:
its lists live in a private file outside every repo (`MW3_ORIGINAL_SOURCES`,
`{"<key>": {"original": [...], "compact": [...]}}`). To flip a game, change that
one word in `catalog/games.json` and run
`MW3_ORIGINAL_SOURCES=<file> python3 -I extern/re-kit/tools/list/catalog_switch.py`
(`publish_catalog.py` runs it first): off moves the lists into the private file
and takes them out of the entry; on brings them back (refused when the file has
none); either way `revision` goes up by one. Then sign and publish as above;
the built-in copy follows at the launcher's next release (`check_catalog.py --write`). A launcher takes
the new entry whole when its revision is higher, and a game with no sources
offers none. `check_catalog.py` refuses an entry whose switch and lists
disagree. The files a list pointed at on the site's own path are moved by hand.

A catalog that is not signed, or signed by a key the launcher does not know,
is passed over by every launcher from the next release on; released ones
(1.7.1 and older) read the hub's file unsigned, so it stays where it is.

**The keys.** The public keys are in `assets/launcher/family.json`'s
`"sources"` (`"keys"`, built into the launcher; `sign.py --public` prints them); CMake warns while it lists none,
and such a build takes no fetched catalog. The private key is kept by the
lead outside every repo, with a backup. To move to a new key: list it in a
signed catalog's `next_keys` and in family.json's sources at the next launcher
release, sign with both (`MW3_SIGNING_KEY=old:new`) until every launcher in
use has it, then drop the old one. A leaked key: publish a catalog signed by
a key that stays (with that key in `next_keys` of an earlier catalog, or in
family.json's sources) whose `revoked_keys` names the leaked one; every launcher that
takes it stops trusting the leaked key for good.

After a release: issue replies announcing it are the project owner's to
approve.

## Rules that keep it working

- The hub's Releases page stays the launcher's download and update source.
  Don't archive mw3-re (archiving locks its releases), and never create
  another repo named mw3-re.
- Every release carries `SHA256SUMS` and its `SHA256SUMS.sig`; neither the
  launcher nor a game is installed without its line, and a home other than
  GitHub is trusted only through the signature.
- The signing key never goes in a repo, a package or a log.
- The launcher package's file names are fixed (`BattleTech-Launcher-...`,
  with the `MW3-Rebuild-...` copies while old launchers fetch them), and only
  the hub's releases carry them.
- `catalog/games.json` stays on the hub's main (released launchers fetch it
  from there), its revision above the built-in one's when it should be used.
- Never delete a game's entry from `catalog/games.json`: set its `state` to
  `removed`. A removed game's panel stays for players who have it installed
  or linked (it plays and updates as before) and is hidden from everyone else.
  A deleted entry of a game that is only in the fetched catalog (not built
  into the launcher) is forgotten everywhere it is not on the computer;
  launchers from the next release on keep it where it is installed or
  linked (docs/launcher.md, The games catalog), older ones forget it.
- No original game files, ever, in a repo or a package.
- Launcher changes go to the hub; game changes go to the game repos.

More detail: `docs/launcher.md` (the launcher, the setup kit's contract,
updates, games on demand), `docs/launcher-split.md` (how the launcher left
mech3-re) and re-kit's `DESIGN.md`.
