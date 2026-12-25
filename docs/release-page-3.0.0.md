## Download

- **Windows:** [BattleTech-Launcher-v3.0.0-windows-setup.exe](https://github.com/telltaleatheist/mw3-re/releases/download/v3.0.0/BattleTech-Launcher-v3.0.0-windows-setup.exe)
- **Windows, portable:** [BattleTech-Launcher-v3.0.0-windows-portable.zip](https://github.com/telltaleatheist/mw3-re/releases/download/v3.0.0/BattleTech-Launcher-v3.0.0-windows-portable.zip) (keeps everything in its own folder)
- **Mac, Apple silicon (M1 or later):** [BattleTech-Launcher-v3.0.0-mac-arm64.dmg](https://github.com/telltaleatheist/mw3-re/releases/download/v3.0.0/BattleTech-Launcher-v3.0.0-mac-arm64.dmg)
- **Mac, Intel:** [BattleTech-Launcher-v3.0.0-mac-intel.dmg](https://github.com/telltaleatheist/mw3-re/releases/download/v3.0.0/BattleTech-Launcher-v3.0.0-mac-intel.dmg)
- **Linux:** [BattleTech-Launcher-v3.0.0-linux.AppImage](https://github.com/telltaleatheist/mw3-re/releases/download/v3.0.0/BattleTech-Launcher-v3.0.0-linux.AppImage)

This is the launcher (named BattleTech). It installs MechWarrior 3, MechWarrior 3: Pirate's Moon, MechWarrior 1 Remake,
MechWarrior 1 Rebuild, The Crescent Hawk's Inception, The Crescent Hawks' Revenge and MechCommander Gold for you and
keeps them up to date.

## Before you install

- **Upgrading:** launcher 2.7.0 updates itself as you close it or at its next start, unless you turned that off. Launchers
  2.5.4 to 2.6.2 do the same, but go to 2.7.0 first and then to this one. From an older one, a portable copy older than
  2.6.1, or a Windows install for all users, press the update button in your launcher, or install this one over it. Your
  pilots, saves, settings, mods and games are kept.
- **Windows:** you need 64-bit Windows 10, version 1809 or later, or Windows 11. The Setup installs just for you by
  default, in a BattleTech folder.
- **Mac:** you need macOS 13 or later. Not sure which one to get? Choose About This Mac in the Apple menu: if it names an
  Apple chip, take the Apple silicon one. Both are signed and notarized by Apple, so they open like any other app.
- **Linux:** you need Ubuntu 22.04, Debian 12 or something as new. The games still need Ubuntu 24.04 or something as new.
  Make the AppImage executable, then run it.
- **On an older system,** stay on [launcher 2.7.0](https://github.com/telltaleatheist/mw3-re/releases/tag/v2.7.0). It
  keeps working.

## What's new

The launcher's screens are rebuilt on Chromium, updates stay out of your way, and games are safer while they update.

### New

- **A new launcher underneath.** Every screen is rebuilt as a web page, drawn by Chromium, the engine behind many
  browsers. The screens look and work much as you know them. They're part of the launcher, so it still opens and plays
  your installed games without internet, and it never opens a website in its own window. Chromium makes it slower to
  start, by a second or a few, and it uses more memory than before.
- **Updates are quiet.** With automatic updates on, the UPDATE buttons are gone. A line at the top says what is being
  updated and what was. A button comes back only when an update failed or needs you, and CHECK FOR UPDATES is in the
  launcher's settings now. If you turned automatic updates off, everything still waits for you to press UPDATE.
- **New screens without a new launcher.** I can now improve the launcher's screens on their own. The launcher checks new
  ones against my signature and uses them from its next start.
- **Smaller updates after this one.** This download is big, about 110 to 170 MB, because Chromium is in it. After it, an
  update that doesn't change Chromium is about 10 MB, or a little over 20 on Linux.
- **It starts on more Linux systems:** Ubuntu 22.04, Debian 12 and newer. That goes for the launcher only: the games I
  have out now still need Ubuntu 24.04 or something as new. If your system lacks a library the launcher needs, it tells
  you which one.
- **Two Mac downloads,** one for Apple silicon and one for Intel, and both need macOS 13 or later. On an older Mac, your
  launcher stays at 2.7.0 and keeps working.

### Fixed

- **UPDATE no longer replaces a running game you started outside the launcher.** It asks you to close the game first.
- **Opening the launcher twice** brings the open one to the front. Before, you could have two, and they could work on
  the same game at once.
- **There's a check for room before a game downloads,** not only before a launcher update.
- **CANCEL works while a game is unpacking.** The version you had stays as it was.
- **A game you put back to an older version stays there** until you press UPDATE or a newer version comes out. Before, an
  automatic update could undo it.
- **A game you delete stays deleted,** even if you had pressed UPDATE while it was running.
- **A downloaded file that couldn't be installed is forgotten.** Before, the next DOWNLOAD offered that same file again.
- **On the CONTROLLERS screen, CANCEL works,** and holding a button to skip one skips it after a second, with a bar that
  shows how far along you are.
- **On a Mac, if macOS doesn't let the launcher update itself,** it says so and tells you where to allow it.
