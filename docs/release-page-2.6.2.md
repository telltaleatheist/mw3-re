## Download

- **Windows:** [BattleTech-Launcher-Setup-v2.6.2.exe](https://github.com/telltaleatheist/mw3-re/releases/download/v2.6.2/BattleTech-Launcher-Setup-v2.6.2.exe)
- **Windows, portable:** [BattleTech-Launcher-v2.6.2-win64-portable.zip](https://github.com/telltaleatheist/mw3-re/releases/download/v2.6.2/BattleTech-Launcher-v2.6.2-win64-portable.zip) (keeps everything in its own folder)
- **Mac:** [BattleTech-Launcher-v2.6.2-mac.dmg](https://github.com/telltaleatheist/mw3-re/releases/download/v2.6.2/BattleTech-Launcher-v2.6.2-mac.dmg)
- **Linux:** [BattleTech-Launcher-v2.6.2-x86_64.AppImage](https://github.com/telltaleatheist/mw3-re/releases/download/v2.6.2/BattleTech-Launcher-v2.6.2-x86_64.AppImage)

This is the launcher (named BattleTech). It installs MechWarrior 3, MechWarrior 3: Pirate's Moon, MechWarrior 1 Remake,
MechWarrior 1 Rebuild, The Crescent Hawk's Inception, The Crescent Hawks' Revenge and MechCommander Gold for you and
keeps them up to date.

## Before you install

- **Upgrading:** launcher 2.5.4 or later updates itself as you close it or at its next start, unless you turned that
  off. From an older one, a portable copy older than 2.6.1, or a Windows install for all users, press UPDATE AVAILABLE in
  your launcher, or install over it. Your pilots, saves, settings, mods and games are kept.
- **Windows:** the Setup installs just for you by default, in a BattleTech folder.
- **Mac:** signed and notarized by Apple, so it opens like any other app.
- **Linux:** make the AppImage executable, then run it.

## What's new

A fix for MechWarrior 3: Pirate's Moon, which the launcher couldn't install on Windows since 2.5.0 came out.

### Fixed

- **Pirate's Moon can be installed on Windows again.** When 2.5.0 came out, I renamed the game in the launcher's list to
  "MechWarrior 3: Pirate's Moon". The launcher named its folder after that, and Windows doesn't allow a colon in a
  folder name, so the game couldn't be installed or updated from the launcher. Its folder is called "Pirate's Moon" again.
- **A Pirate's Moon you had already installed is found again.** The same change made the launcher look in the wrong
  folder, so a copy you installed earlier could show as not installed. Nothing was deleted: it's back when you start this
  version, with your pilots, saves and settings. If you installed it a second time in the meantime, on a Mac or Linux,
  the launcher uses the newer copy and leaves the other where it is.
- **A game you uninstalled with its own Setup can be installed from the launcher.** If your game files were still in the
  folder, the launcher said it was another game's folder and stopped. This could happen on Windows with MechWarrior 3,
  Pirate's Moon and MechWarrior 1 Remake.
- **Renaming a game can't do this again.** The launcher now recognizes a game's folder by what's in it, not by its name.

Thanks to the players who reported it.
