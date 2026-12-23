# Launcher 2.6.0

## New

- **A game's page can open its settings without starting the game.** A game that supports it has a CONFIGURE button at
  the bottom of its page. MechCommander Gold is the first, from its version 1.1.1: its screen shape, window or
  fullscreen (once the game is set up), what the mouse wheel does, and a reset. What you choose takes effect when the
  game next starts, and the button is dim while the game is running. The other games don't have it yet.

## Changed

- **A controller or the arrow keys now go where you point.** They used to step through the buttons one after another
  in a fixed order. Now they move to the nearest button in the direction you press. The left stick works as well as
  the d-pad, and holding a direction on either keeps moving. A or Start presses a button and B or Back goes back; on a
  game's page LB and RB switch between SETTINGS and WHAT'S NEW. Tab still steps through the buttons in order, and
  Shift+Tab now steps back. Choosing a file or a folder still opens your system's own window,
  which a controller can't use.
- **A game's page opens ready for a controller or the keyboard.** Opened that way, its main button is already picked:
  DOWNLOAD when the game can be downloaded, otherwise the SETTINGS or WHAT'S NEW tab that's showing.
- **The anonymous usage counts I announced in 2.5.4 are only sent from this version on.** In 2.5.4 I wrote that the
  launcher tells my site how many people use it and each game. Because of a bug, it never did. From 2.6.0 it does: at
  each start it sends its version, which system you use (Windows, Mac or Linux) and which games you have installed with
  their versions, plus whether this is its first start today, this week and this month. When you press PLAY it sends
  its version, your system, the game and its version, and whether this is that game's first play today, this week and
  this month. There is no ID and nothing that says who you are, so two reports can't be tied together. What's sent and
  what's kept is on [the privacy page](https://reverse-engineered.com/privacy/). To turn it off, press the gear at the
  top of the launcher and turn off "Send anonymous usage counts": then none of this is sent, and no install or update
  counts either. If you already turned it off, it stays off.
