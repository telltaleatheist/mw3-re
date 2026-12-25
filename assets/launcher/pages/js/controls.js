// A game's controllers and keyboard: a plate each, and what to press while one is set up.

import {$, buttons, plate, show, text} from "./dom.js";
import * as games from "./games.js";
import * as view from "./view.js";

export function back() {
  games.ask(launcher.state.controls.setting_up ? "controls_cancel" : "controls_close");
}

export function draw() {
  const {controls} = launcher.state, {setting_up: up, devices} = controls, g = games.of(controls.game);
  const capital = d => (d?.name || "").toUpperCase();
  if (up) {
    const d = devices.find(d => d.id === up.device), keys = d === devices[0];
    text($("#controls .words"), `Setting up ${keys ? "THE KEYBOARD" : capital(d)}${up.layout ? ": its layout first, then the game's buttons." : "."}` +
      (up.words ? ` Step ${up.step} of ${up.steps}.${up.can_skip ? ` Hold any ${keys ? "key" : "button"} to skip this one.` : ""}` : "") + ` ${up.stop}`);
    text($("#controls .ask"), up.words || "");
  } else {
    text($("#controls .words"), `Set up a controller or the keyboard for ${g?.name || ""}: press each button it asks for. Hold a button to skip one ` +
      "that can be skipped. In the game, the controller's hotkey and its top button open the menu; the hotkey and Start held a second quit.");
    text($("#controls .ask"), "");
  }
  const held = $("#controls .hold");
  show(held, !!up?.hold), held.style.setProperty("--held", up?.hold || 0);
  const none = !up && devices.length < 2, run = !!g?.running;
  buttons($("#controls .plates"), up ? [] : devices.map(d => plate(d.id, `SET UP ${capital(d)}`, run ? "Close the game first" : d.words, () => games.ask("controls_start", {game: controls.game, device: d.id}), {on: !run})));
  show($("#controls .none"), none);
  view.status($("#controls > .status"), view.message());
  buttons($("#controls .foot"), [plate("back", up ? "CANCEL" : "BACK", "", back)]);
}
