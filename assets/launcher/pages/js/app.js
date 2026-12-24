// Draws the state: the one screen that shows, whose it is, and where the keys are.

import {$, picture, show, text, usable} from "./dom.js";
import * as controls from "./controls.js";
import * as data from "./data.js";
import * as find from "./find.js";
import {fit} from "./fit.js";
import * as game from "./game.js";
import * as games from "./games.js";
import * as graphics from "./graphics.js";
import * as main from "./main.js";
import * as notes from "./notes.js";
import * as settings from "./settings.js";
import * as steer from "./steer.js";
import * as updates from "./updates.js";
import * as view from "./view.js";
import * as work from "./work.js";

const screens = {
  main: {draw: () => { main.draw(), updates.draw(), settings.draw(); }, back: mainBack},
  game: {draw: game.draw, back: game.back, focus: game.focus},
  find: {draw: find.drawFind, back: find.back},
  copies: {draw: find.drawCopies, back: find.back},
  data: {draw: data.draw, back: data.back},
  controls: {draw: controls.draw, back: controls.back},
  graphics: {draw: graphics.draw, back: graphics.back},
  work: {draw: work.draw, back: work.back},
};
let shown = "";
const left = {};  // by screen, the button the keys were at when it was left

function mainBack() {
  if (updates.open()) updates.back();
  else if (view.at.settings) settings.toggle();
  else games.ask("quit");
}

// Whose screen it is: the game's name under the launcher's, its cover beside them.
function head(name) {
  const {finder, controls: c, launcher: about} = launcher.state;
  const key = {game: view.at.game, find: finder?.game, copies: finder?.game, controls: c?.game, work: view.work()?.game}[name], g = games.of(key);
  text($("#head .name"), about.title), text($("#head .game"), g?.heading || "");
  $("#head .names").classList.toggle("with", !!g);
  const emblem = $("#head .emblem");
  emblem.className = `emblem${g ? g.art.cover ? " picture" : " small" : ""}`;
  picture(emblem, g?.art.cover || "art/emblem.png");
}

function focusFirst(name, came) {
  const wanted = view.at.focus;
  view.at.focus = "";
  if (!came && !wanted) return;
  const tries = [wanted, ...(came ? screens[name].focus?.() || [] : [])].filter(Boolean).map(s => $(s));
  const first = tries.find(usable) || (came && (usable(left[name]) ? left[name] : [...document.querySelectorAll("button")].find(usable)));
  if (first) first.focus();
}

function draw() {
  const {state} = launcher, name = view.screen(), came = name !== shown;
  if (came && shown) left[shown] = document.activeElement;
  view.settle(name);
  document.title = state.launcher.title;
  document.documentElement.classList.toggle("still", state.launcher.quiet || !state.launcher.front);
  show($("#main"), name === "main"), show($("#page"), name !== "main"), show($("#work-note"), name === "work");
  for (const part of document.querySelectorAll(".part")) show(part, part.id === name);
  shown = name;
  if (name !== "main") head(name), show($("#updates"), false), show($("#settings"), false);
  screens[name].draw();
  const picker = $("#picker");
  show(picker, state.picking), text(picker, view.at.picking === "folder" ? "Opening the folder picker..." : "Opening the file picker...");
  if (!state.picking) view.at.picking = "";
  fit(), main.edges();
  focusFirst(name, came);
}

steer.start(), main.start(), settings.start(), notes.start();
view.onDraw(draw);
launcher.on("change", draw);
launcher.on("back", () => void screens[shown].back());
launcher.on("move", way => shown === "game" && game.move(way));
launcher.on("tab", by => void (shown === "game" && game.openTab(by < 0 ? "settings" : "notes")));
addEventListener("keydown", e => { if (shown === "game" && game.key(e.key)) e.preventDefault(); });
addEventListener("resize", () => { fit(), main.edges(); });
draw();
Promise.all(["1em title", "1em body"].map(f => document.fonts.load(f))).then(() => { fit(), main.edges(); });
