# Launcher 2.6.2

A fix for MechWarrior 3: Pirate's Moon, which the launcher couldn't install on Windows since 2.5.0 came out.

## Fixed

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
