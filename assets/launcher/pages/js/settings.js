// The launcher's settings, dropped down from the top bar's gear. Each is kept at once.

import {$, buttons, fitted, flat, part, show, text} from "./dom.js";
import * as games from "./games.js";
import * as view from "./view.js";

export function toggle() {
  view.at.settings = !view.at.settings;
  view.at.focus = view.at.settings ? "#settings .switch" : "#top .gear";
  view.redraw();
}

// CHECK FOR UPDATES, here and in the top bar
export const check = (more = {}) => launcher.state.launcher.checking ? flat("updates", "CHECKING...", null, {...more, on: false})
  : flat("updates", "CHECK FOR UPDATES", () => games.ask("check_updates"), more);

export function start() {
  $("#settings .shade").addEventListener("click", toggle);
}

export function draw() {
  show($("#settings"), view.at.settings);
  if (!view.at.settings) return;
  buttons($("#settings .switches"), launcher.state.settings.filter(s => s.kind === "switch").map(s => ({
    key: s.key, kind: "switch", role: "switch", "aria-checked": String(s.value === true),
    draw: b => {
      const words = part(b, "span", "words"), label = part(words, "span", "label fit"), sub = part(words, "span", "sub fit");
      label.dataset.least = 11, fitted(label, s.name), sub.dataset.least = 9, fitted(sub, s.brief || s.words);
      const toggle = part(b, "span", "toggle");
      text(part(toggle, "span", "yes"), "ON"), text(part(toggle, "span", "no"), "OFF");
    },
    click: () => games.ask("setting_set", {key: s.key, value: !s.value}),
  })));
  const {name, version, update, online} = launcher.state.launcher;
  text($("#settings .hand .words"), `${name} ${version}` + (update ? `. Version ${update.version} is ready${update.status !== "restart" && games.size(update) ? ` (${games.size(update)})` : ""}.` : online === false ? ". Can't connect to the internet." : ""));
  buttons($("#settings .hand .buttons"), [check()]);
}
