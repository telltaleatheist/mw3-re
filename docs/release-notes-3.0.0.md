# Launcher 3.0.0

## New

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

## Fixed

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
