// PLAY found nothing to draw the game with: what the computer lacks, and PLAY again.

import {$, buttons, plate, text} from "./dom.js";
import * as games from "./games.js";
import {play} from "./main.js";
import * as view from "./view.js";

export const back = () => view.go("main");

export function draw() {
  text($("#graphics .words"), view.at.words);
  buttons($("#graphics .go"), [plate("again", "TRY AGAIN", "", () => play(games.of(view.at.game)))]);
  buttons($("#graphics .foot"), [plate("back", "BACK", "", back)]);
}
