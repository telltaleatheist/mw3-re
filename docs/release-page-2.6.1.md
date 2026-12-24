## Download

- **Windows:** [BattleTech-Launcher-Setup-v2.6.1.exe](https://github.com/telltaleatheist/mw3-re/releases/download/v2.6.1/BattleTech-Launcher-Setup-v2.6.1.exe)
- **Windows, portable:** [BattleTech-Launcher-v2.6.1-win64-portable.zip](https://github.com/telltaleatheist/mw3-re/releases/download/v2.6.1/BattleTech-Launcher-v2.6.1-win64-portable.zip) (keeps everything in its own folder)
- **Mac:** [BattleTech-Launcher-v2.6.1-mac.dmg](https://github.com/telltaleatheist/mw3-re/releases/download/v2.6.1/BattleTech-Launcher-v2.6.1-mac.dmg)
- **Linux:** [BattleTech-Launcher-v2.6.1-x86_64.AppImage](https://github.com/telltaleatheist/mw3-re/releases/download/v2.6.1/BattleTech-Launcher-v2.6.1-x86_64.AppImage)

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

Fixes, the most important one for the files you keep in a game's folder.

### Fixed

- **Updating or uninstalling a game no longer deletes your own files.** If an uninstall failed, or an update was cut
  off part way, the launcher could delete files of your own from the game's folder at its next start. Files you had put
  inside one of the game's own folders were lost at every update. Now the launcher removes only the files that came
  with the game. Yours stay where they were, or go to a "kept files" folder inside the game's
  folder when their old place is gone or taken. If an older launcher left a game half updated or half removed, this
  one puts it right.
- **An uninstalled game stays uninstalled.** Uninstalling a game while its update was downloading in the background
  brought it back a moment later. And a game you started outside the launcher is no longer uninstalled while it's
  running: the launcher asks you to close it first.
- **UPDATE ALL works while a game is updating in the background.** It said that game's update had failed, and the
  launcher's own update was held back. Now it waits for the background update, then goes on.
- **The launcher opens again after it updates itself.** On a Mac or Linux, the new version closed as soon as it started,
  and you had to open it a second time. That's fixed from this version on, the update to it included.
- **The portable launcher updates itself.** It downloaded each new version, then deleted it at its next start and
  downloaded it again, so it only ever updated when you pressed the button. An older portable copy needs UPDATE
  AVAILABLE pressed once more to get this version. After that it keeps itself up to date.
- **An update that can't be installed isn't downloaded again at every start.** The launcher now waits a day before it
  tries that version again, and longer each time, up to a week. I also gave a new version more time to answer when it's
  checked, for slower Macs.
- **A full disk is called a full disk.** A download that ran out of room told you to check your internet connection,
  and a completely full Mac disk was taken for one with plenty of room. Now the launcher says there is no room, or that
  the folder can't be written.
- **Your settings survive a full disk.** Saving them on a full disk could empty the file that holds them. Now the old
  one stays until the new one is complete.
- **If the launcher can't read its settings file, it sends no usage counts.** If you had turned them off by editing the
  file yourself and left a small slip in it, such as an extra comma, the launcher ignored the file and sent them
  anyway.
- **The portable launcher keeps its list of games up to date.** It fetched each new list but never used it, so new
  games and news only came with a new launcher.
- **Clicking twice in the same spot works.** The second click did nothing until you moved the mouse.
- **Controllers and the keyboard:**
  - The button you picked stays picked when something finishes in the background.
  - B, Back or Escape cancels a download or an install, or you can pick CANCEL and press it.
  - A controller works whenever you plug it in, also during a download or while a game starts.
  - LB and RB leave the tab they open picked.
- **MechCommander Gold and The Crescent Hawks' Revenge show their download size,** and their progress in UPDATE ALL.
  On Windows, the launcher also finds them when their own Setup put them in a folder you chose.
- **A game's release file dropped on its page is installed,** the same as with LOCATE. It was refused.
- **WHAT'S NEW no longer crashes on a line of only # signs.** None of the notes so far have one.
- **Long folder names in other alphabets are shortened cleanly.** One could be cut in the middle of a letter.

### Still open

- Files you add inside a Mac game's app can still be lost when the game updates itself, and files you add among a
  game's original files can still be lost when those are replaced. Keep your own copies somewhere else.
