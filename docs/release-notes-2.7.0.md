# Launcher 2.7.0

## New

- **The launcher asks before it quits while something is installing or updating,** so a stray click no longer stops it.
  You can keep it going, or quit and stop it. If a game's own installer is already finishing its update or removal, the
  question says so: you can quit, and it finishes by itself.
- **A and B follow the letters printed on your controller.** On a Switch Pro or GameCube controller, A selects and B
  goes back. Xbox and PlayStation controllers work as before, and the games' setup screens and menus follow as I update
  each one.
- **Ready for the next launcher.** The next big version will have its own download for Apple silicon and Intel Macs, and
  the launcher now picks the right one for your computer. If your system is too old for it, the launcher tells you once
  and keeps working as it is.
- **An update picks up where it stopped.** If you quit the launcher or lose your connection while it downloads its own
  update, the next start goes on from there instead of starting over.
- **It checks for room first.** If your disk is too full for a launcher update, it says so before downloading anything.
- **The anonymous usage counts say which of my launchers sent them,** so I can count each one apart. They still have no
  ID and nothing personal.

## Fixed

- **UPDATE works on a game you installed with its own Windows installer.** The launcher refused to touch those copies.
  Now it runs the game's new installer for you, in the same folder, and your files stay. If the game was installed for
  everyone on the computer, Windows asks for permission first, so I left those out of UPDATE ALL.
- **An update that's cut off no longer breaks the launcher on Windows.** If Windows shut down while the launcher was
  updating itself, you could be left with a launcher that was missing files and thought it was up to date. Now the
  old launcher stays until everything else is in place, and it simply updates again. The next update also clears away
  what the stopped one left in the launcher's folder.
- **More of your own files stay.** I left this open in 2.6.1:
  - Uninstalling a game with its game files keeps the files you added to them, in a "kept files" folder beside them.
    So does the launcher when it clears away its own older copy because you now use another one.
  - On a Mac, files you put inside the launcher's app are kept when it updates, in "kept files" in its settings folder.
  - CHECK MY FILES can make a list of a game's files, and yours could be on it. The launcher no longer goes by such a
    list when it decides what to delete.
  - Setting up a game's original files again, and a Mac game updating itself, will keep yours too, as I update each
    game.
- **FIND THE GAME is no longer covered.** When the launcher offered to download a game's files, PICK A FILE and PICK A
  FOLDER lay over most of that button. Every button on that screen is now clear of the others.
- **A long folder path stays readable.** On the same screen, the folder in use is shortened in its middle, so you can
  still read its last name.
- **The green checkmark beside a game's linked files is centered in its circle.**
- **A stopped install leaves nothing behind.** If you stop an install, or it fails, the folder you picked is left as it
  was. Before, two small files stayed behind in it.
- **The launcher's log on Windows includes its error messages.** Before, they were lost in a normal start, so a log sent
  with a report could lack the reason for a problem.
- **On Linux, the message after a game crashes names that game's own log.**
