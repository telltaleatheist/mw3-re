// Which screen shows. The player's own steps (a game's page, its tab, the open boxes) are kept here; the finder, the
// controllers and the work under way are the launcher's, so their screens come and go with the state.

import * as games from "./games.js";

export const at = {
  screen: "main",       // main | game | data | graphics
  game: "", tab: "settings",
  settings: false,      // the launcher's settings, over the games
  updates: null,        // UPDATE ALL's box while it asks: {off: names left out}
  focus: "",            // the button to pick once drawn: a selector
};
let draw = () => {}, from = 0, newest = 0, shown = "";
export const onDraw = fn => { draw = fn; };
export const redraw = () => draw();

export function go(screen, more = {}) {
  Object.assign(at, {screen, settings: false, updates: null, focus: ""}, more);
  draw();
}

// The player's job that covers everything: not one of UPDATE ALL's, nor a game's files coming by themselves.
export function work() {
  const {jobs} = launcher.state;
  if (games.batch().length) return null;
  const own = jobs.find(j => j.status === "working" && !j.background);
  return own && games.of(own.game)?.next.action !== "cancel" ? own : null;
}

export function screen() {
  const {finder, controls, asking} = launcher.state;
  if (work()) return "work";
  if (controls) return "controls";
  if (at.screen === "data" || at.screen === "graphics") return at.screen;
  if (finder) return finder.found.some(f => f.folder) && !asking ? "copies" : "find";
  return at.screen === "game" && games.of(at.game) ? "game" : "main";
}

// The newest message since the screen came up: another screen doesn't repeat it, one that came with the screen shows.
export function message() {
  const m = launcher.state.messages.findLast(m => m.id > from);
  return m ? {words: m.words, kind: m.kind === "bad" ? "bad" : "good"} : {words: "", kind: "good"};
}
export function settle(name) {
  if (shown && shown !== name) from = newest;
  shown = name;
  newest = Math.max(newest, 0, ...launcher.state.messages.map(m => m.id));
}
export function status(e, {words, kind}) {
  e.className = `status ${kind}`;
  if (e.textContent !== words) e.textContent = words;
}
