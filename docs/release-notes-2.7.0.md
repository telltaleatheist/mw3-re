# Launcher 2.7.0

## New

- **Ready for the next launcher.** The next big version will have its own download for Apple silicon and Intel Macs, and
  the launcher now picks the right one for your computer. If your system is too old for it, the launcher tells you once
  and keeps working as it is.
- **An update picks up where it stopped.** If you quit the launcher or lose your connection while it downloads its own
  update, the next start goes on from there instead of starting over.
- **It checks for room first.** If your disk is too full for a launcher update, it says so before downloading anything.

## Fixed

- **An update that's cut off no longer breaks the launcher on Windows.** If Windows shut down while the launcher was
  updating itself, you could be left with a launcher that was missing files and thought it was up to date. Now the
  old launcher stays until everything else is in place, and it simply updates again. The next update also clears away
  what the stopped one left in the launcher's folder.
- **UPDATE works on a game you installed with its own Windows installer.** The launcher refused to touch those copies.
  Now it runs the game's new installer for you, in the same folder, and your files stay. If the game was installed for
  everyone on the computer, Windows asks for permission first, so I left those out of UPDATE ALL.
