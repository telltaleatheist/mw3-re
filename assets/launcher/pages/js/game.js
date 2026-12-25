// A game's page: SETTINGS (the rebuild, the original games' files it needs) and WHAT'S NEW.

import {$, buttons, fitted, flat, make, part, picture, show, text} from "./dom.js";
import * as games from "./games.js";
import * as quietly from "./quietly.js";
import * as notes from "./notes.js";
import * as view from "./view.js";

const notesOpen = () => view.at.tab === "notes";
export function openTab(tab) {
  view.at.tab = tab, view.at.focus = "#game .tab[aria-current]";
  view.redraw();
}

// The rebuild's own line, after the question of whether it is here at all
function stands(g) {
  const {installed: here, update, newest, problem} = g;
  if (here) {
    const version = here.version ? `Version ${here.version}` : "";
    if (here.from === "package") return version ? `${version}, part of this package.` : "Part of this package.";
    if (here.from === "linked") return version ? `${version}, linked.` : "Linked.";
    return (version || "Installed") + (g.delisted ? ". Nothing newer comes: it is no longer in the games list." : !update ? ", up to date." : quietly.gamesAlone() ? `. ${quietly.stands(g)}` : `. Update ${update.version} is ready.`) + (g.linked_too ? " Another copy is linked too." : "");
  }
  if (g.status === "checking") return "Not installed. Checking GitHub for the newest version...";
  if (g.status === "coming") return "Not installed. Coming soon.";
  if (problem?.code === "offline") return "Not installed. GitHub can't be reached right now.";
  if (games.soon(g)) return "Not installed. No download for this computer yet.";
  return newest ? `Not installed. Version ${newest.version} is on GitHub.` : "Not installed.";
}

// The needed games whose files aren't here: they come before the download.
const lacking = g => g.files.filter(f => !f.own && games.missing(f)).map(f => games.of(f.game)?.name || f.name);
const listing = names => names.length < 2 ? names.join("") : `${names.slice(0, -1).join(", ")} and ${names.at(-1)}`;

function rebuild(g) {
  const box = $("#game .rebuild"), lacks = g.installed ? [] : lacking(g), does = quietly.needs(g), where = $(".where", box);
  const cover = $(".cover", box);
  show(cover, !!g.art.cover), picture(cover, g.art.cover);
  fitted($(".name", box), g.title), text($(".text", box), stands(g));
  where.classList.toggle("first", lacks.length > 0 || (!!does && !does.plain));
  fitted(where, does ? does.why : lacks.length ? `Locate ${listing(lacks)} below first.` : g.installed ? (g.installed.from === "package" ? "" : "Linked: ") + g.installed.folder : "");
  const from = g.installed?.from, all = [];
  if (does) all.push(flat("update", does.word, does.click, {kind: does.plain ? "flat want plain" : "flat want", on: g.can.update === true}));
  if (from !== "package") all.push(flat("locate", "LOCATE", () => games.ask("locate", {game: g.key}), {on: g.can.locate === true}));
  if (from === "launcher") all.push(flat("uninstall", "UNINSTALL", () => games.ask("uninstall", {game: g.key}), {on: g.can.uninstall === true}));
  else if (from === "linked") all.push(flat("unlink", "UNLINK", () => games.ask("unlink", {game: g.key}), {on: g.can.unlink === true}));
  else if (!from) all.push(flat("install", "DOWNLOAD", () => games.ask("install", {game: g.key}), {kind: "amber", on: g.can.install === true && !lacks.length}));
  buttons($(".buttons", box), all);
}

function fileRow(row, f) {
  const g = games.of(f.game), other = !f.own && !g?.installed;  // a needed game that isn't here: its own page has it
  row.className = games.missing(f) ? "file missing" : "file";
  const sign = part(row, "span", "sign");
  part(sign, "i", "icon check");
  const name = part(row, "span", "name fit"), words = part(row, "span", "words fit");
  name.dataset.least = 10, fitted(name, f.name);
  words.dataset.least = 9, words.dataset.keep = 10, fitted(words, f.words);
  const all = [flat("locate", "LOCATE", () => other ? view.go("game", {game: f.game, tab: "settings"}) : games.ask("files_open", {game: f.game}),
                    {on: other ? !!g : g?.can.files_open === true, "aria-label": `${f.name} LOCATE`})];
  if (f.download) all.push(flat("download", "DOWNLOAD", () => games.ask("files_download", {game: f.game}),
                                {kind: "flat want", on: games.missing(f) && g?.can.files_download === true, "aria-label": `${f.name} DOWNLOAD`}));
  buttons(part(row, "span", "buttons"), all);
}

function fileRows(g) {
  const box = $("#game .files");
  while (box.children.length > g.files.length) box.lastChild.remove();
  g.files.forEach((f, k) => fileRow(box.children[k] || box.appendChild(make("div")), f));
  show($("#game .files-head"), g.files.length > 0);
}

export const back = () => view.go("main");

export function draw() {
  const g = games.of(view.at.game), news = notesOpen();
  const tab = (key, label) => ({key, kind: "tab", "aria-current": view.at.tab === key ? "page" : undefined, draw: b => text(b, label), click: () => openTab(key)});
  buttons($("#game .tabs"), [tab("settings", "SETTINGS"), tab("notes", "WHAT'S NEW")]);
  $("#game").classList.toggle("new", news);
  show($("#game .rows"), !news), show($("#game .notes"), news);
  news ? notes.draw(g) : (rebuild(g), fileRows(g));
  view.status($("#game > .status"), view.message());

  const foot = [flat("back", "BACK", back, {kind: "plate"})];
  if (!news && g.can.controls_open) foot.unshift(flat("controls", "CONTROLLERS", () => games.ask("controls_open", {game: g.key}), {kind: "plate", on: g.can.controls_open === true}));
  if (!news && g.can.configure) foot.unshift(flat("configure", "CONFIGURE", () => games.ask("configure", {game: g.key}), {kind: "plate", on: g.can.configure === true}));
  buttons($("#game .foot"), foot);
}

// Up and down read the notes while they show; left and right go along the buttons.
export function move(way) {
  if (!notesOpen() || (way !== "up" && way !== "down")) return false;
  notes.scroll(way === "up" ? -1 : 1);
  return true;
}
export const key = name => notesOpen() && notes.key(name);
export const focus = () => ['#game .rebuild .amber:not([aria-disabled="true"])', "#game .tab[aria-current]"];
