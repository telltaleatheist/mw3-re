## Download

- **Windows:** [BattleTech-Launcher-Setup-v2.5.4.exe](https://github.com/telltaleatheist/mw3-re/releases/download/v2.5.4/BattleTech-Launcher-Setup-v2.5.4.exe)
- **Windows, portable:** [BattleTech-Launcher-v2.5.4-win64-portable.zip](https://github.com/telltaleatheist/mw3-re/releases/download/v2.5.4/BattleTech-Launcher-v2.5.4-win64-portable.zip) (keeps everything in its own folder)
- **Mac:** [BattleTech-Launcher-v2.5.4-mac.dmg](https://github.com/telltaleatheist/mw3-re/releases/download/v2.5.4/BattleTech-Launcher-v2.5.4-mac.dmg)
- **Linux:** [BattleTech-Launcher-v2.5.4-x86_64.AppImage](https://github.com/telltaleatheist/mw3-re/releases/download/v2.5.4/BattleTech-Launcher-v2.5.4-x86_64.AppImage)

This is the launcher (named BattleTech). It installs MechWarrior 3, MechWarrior 3: Pirate's Moon, MechWarrior 1 Remake,
MechWarrior 1 Rebuild, The Crescent Hawk's Inception, The Crescent Hawks' Revenge and MechCommander Gold for you and
keeps them up to date.

## Before you install

- **Upgrading:** press UPDATE AVAILABLE in your launcher, or install over it. Your pilots, saves, settings, mods and
  games are kept.
- **Windows:** the Setup installs just for you by default, in a BattleTech folder.
- **Mac:** signed and notarized by Apple, so it opens like any other app.
- **Linux:** make the AppImage executable, then run it.

## What's new

Game files on each game's page.

### Changed

- **The launcher keeps itself and your games up to date on its own.** A new version of the launcher downloads in the
  background while it's open and goes in at its next start (on Windows, as you close it). A game's update downloads in
  the background too and goes in once the game isn't running, so it never stops you playing. Either can be turned off
  in the launcher's settings: [LABEL: "Update the launcher automatically" and "Update games automatically", final once
  the settings screen is]. A Windows install for all users, which needs an administrator to update, keeps its UPDATE
  button as before.
- **On Windows, the launcher's update goes in quietly as you close it.** If you start the launcher again while it's
  going in, the launcher opens by itself as soon as the update is done. Nothing of the launcher runs from a temporary
  folder, so security software has nothing to flag.
- **The launcher starts faster.** The signed games list now names each game's newest version, so the launcher no
  longer asks GitHub for every game's releases at each start, and each download is checked against that signed list.
- **Installs and updates check files faster** on the Mac and Windows: the launcher uses the system's own checksum
  code.
- **Finding MechWarrior 3, Pirate's Moon or the MechWarrior 1 Remake looks in Downloads too.** When no installed copy
  or disc is found, the game looks for the disc images and zips it's usually downloaded as, by name or size, in
  Downloads (on Windows and Linux also the Desktop and Documents). On the Mac it reads only Downloads, so macOS asks you once at most.
- **The launcher tells my site, without anything about you, how many people use it and each game.** At each start it
  sends its version, your system and which games you have installed with their versions, plus whether this is its
  first start today, this week and this month; pressing PLAY sends which game and the same three yes-or-no answers.
  There is no ID, so two reports can't be tied together. What's sent and what's kept is on the privacy page:
  [link to the privacy page, BT-147]. In the launcher's settings, turn off [LABEL: "Send anonymous usage counts", final
  once the settings screen is] and it sends nothing, install and update counts included.
