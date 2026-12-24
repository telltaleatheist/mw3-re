// WHAT'S NEW: a game's release notes, asked for when they are opened and again when its version changes.

import {$, make, show} from "./dom.js";
import * as games from "./games.js";

const kept = new Map();  // by game: what they were asked for with, and the answer
let drawn = null;

function fill(box, answer) {
  const line = (kind, words) => box.append(make("p", kind, words));
  box.replaceChildren();
  if (answer.credit) line("credit", answer.credit), line("blank", "");
  if (!answer.versions.length) line("text", answer.words);
  answer.versions.forEach((v, k) => {
    if (k) line("blank", "");
    line("version", `VERSION ${v.version}${v.installed ? " (INSTALLED)" : ""}`);
    if (!v.lines.length) line("text", "(No notes with this release.)");
    for (const l of v.lines) line(["heading", "item", "blank"].includes(l.kind) ? l.kind : "text", l.text);
  });
  box.scrollTop = 0;
}

export function draw(g) {
  const box = $("#game .notes"), asked = `${g.installed?.version}|${g.newest?.version}|${launcher.state.launcher.online}`;
  if (kept.get(g.key)?.asked !== asked) {
    const mine = {asked, answer: {versions: [], words: ""}};
    kept.set(g.key, mine);
    games.ask("notes_get", {game: g.key}).then(a => {
      mine.answer = {credit: a.credit || "", versions: a.notes || [], words: a.words || a.error?.words || ""};
      if (drawn?.key === g.key) draw(g);
    });
  }
  const {answer} = kept.get(g.key);
  if (drawn?.answer !== answer) drawn = {key: g.key, answer}, fill(box, answer);
  more();
}

function more() {
  const box = $("#game .notes");
  show($("#game .scroll-more"), !box.hidden && box.scrollTop < box.scrollHeight - box.clientHeight - .5);
}
export const start = () => $("#game .notes").addEventListener("scroll", more);

const lineHeight = () => parseFloat(getComputedStyle($("#game .notes")).lineHeight);
export const scroll = lines => $("#game .notes").scrollBy({top: lines * 2 * lineHeight()});
export function key(name) {
  const box = $("#game .notes"), to = {PageUp: -8, PageDown: 8}[name];
  if (to) return scroll(to / 2), true;
  if (name !== "Home" && name !== "End") return false;
  box.scrollTop = name === "Home" ? 0 : box.scrollHeight;
  return true;
}
