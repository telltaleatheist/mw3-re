// Where the player's settings, pilots, saved games and movies are, and moving them.

import {$, buttons, fitted, plate} from "./dom.js";
import * as games from "./games.js";
import * as view from "./view.js";

export const back = () => view.go("main");

export function draw() {
  const d = launcher.state.launcher.data_folders.find(f => !f.game);  // the launcher's own: the only one it can move
  fitted($("#data .path"), d?.folder || "");
  const all = [plate("pick", "MOVE IT TO ANOTHER FOLDER", "Copied, checked, then switched. The old copy goes only if you say so", () => games.ask("data_move", {to: "pick"}), {on: !!d?.movable})];
  if (d?.elsewhere) all.push(plate("usual", "MOVE IT BACK TO THE USUAL FOLDER", "", () => games.ask("data_move", {to: "usual"}), {on: d.movable}));
  $("#data").classList.toggle("two", all.length > 1);
  buttons($("#data .plates"), all);
  view.status($("#data > .status"), view.message());
  buttons($("#data .foot"), [plate("back", "BACK", "", back)]);
}
