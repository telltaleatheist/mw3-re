// The games: the top bar, the picked game's banner and the covers.

import {$, amber, buttons, fitted, flat, icon, make, part, picture, show, text, usable, words} from "./dom.js";
import * as games from "./games.js";
import * as quietly from "./quietly.js";
import * as settings from "./settings.js";
import {steered} from "./steer.js";
import * as strip from "./strip.js";
import * as updates from "./updates.js";
import * as view from "./view.js";

let starting = "";  // the game whose PLAY waits for its answer

export function play(g) {
  starting = g.key;
  view.go("main");
  games.ask("play", {game: g.key}).then(answer => {
    starting = "";
    // No graphics to draw with: what to install is more than a line, so it has a screen
    if (answer.error?.code === "graphics") return view.go("graphics", {game: g.key, words: answer.error.words});
    view.redraw();
  });
}

// The banner's one button. `next` is what the launcher offers first; another game's step, or files that can be
// downloaded, are on the game's page.
function first(g) {
  const {action, input, can} = g.next, on = can === true;
  const other = input.game && input.game !== g.key;
  const button = (label, click, lit = on) => amber("first", label, click, {on: lit});
  if (action === "cancel") return button("CANCEL", () => games.ask("cancel", input), on && launcher.state.jobs.find(j => j.id === input.job)?.can_cancel !== false);
  if (g.running) return button("RUNNING", null, false);
  if (starting === g.key) return button("CHECKING...", null, false);
  if (action === "play") return button("PLAY", () => play(g));
  if (other || action === "files_download") return button("SET UP", () => openPage(g, true));
  if (action === "files_open") return button("PLAY", () => games.ask("files_open", {game: g.key}));
  if (action === "install") return button("DOWNLOAD", () => games.ask("install", {game: g.key}));
  return button(games.soon(g) ? "COMING SOON" : "DOWNLOAD", null, false);
}

export function openPage(g, toMissing = false) {
  view.go("game", {game: g.key, tab: g.unseen_notes && !toMissing ? "notes" : "settings",
                   focus: toMissing ? '#game .file.missing button:not([aria-disabled="true"])' : ""});
}

function bannerButtons(g, off) {
  const all = [first(g)], coming = games.soon(g);
  const does = quietly.needs(g);
  if (does && g.next.action !== "cancel")
    all.push(flat("update", does.word, does.click, {kind: does.plain ? "flat want plain" : "flat want", on: g.can.update === true, "aria-label": `${does.word}: ${g.name} ${g.update.version}`}));
  if (g.update && !quietly.gamesAlone() && g.next.action !== "cancel") {
    all[0].kind += " split";
    all.push({key: "update", kind: "seg", "aria-label": `UPDATE TO ${g.update.version}`, on: g.can.update === true,
              draw: b => { icon("download")(b), text(part(b, "span", "word"), "UPDATE"); }, click: () => games.ask("update", {game: g.key})});
  }
  if (!coming && (g.installed || g.status !== "checking"))
    all.push({key: "gear", kind: "gear", "aria-label": `${g.name} SETTINGS`, on: !launcher.state.jobs.some(j => j.status === "working" && !j.background), draw: icon("cog"), click: () => openPage(g)});
  if (off) for (const b of all) b.on = false;
  return all;
}

function banner(g, off) {
  const box = $("#banner"), coming = games.soon(g);
  box.classList.toggle("soon", coming);
  picture($(".art", box), g.art.scene);
  const tag = $(".tag", box);
  show(tag, !!g.featured), text(tag, g.featured === "new" ? "NEW RELEASE" : "FEATURED");
  fitted($(".series", box), g.series || ""), fitted($(".title", box), g.title);
  const job = g.next.action === "cancel" && launcher.state.jobs.find(j => j.id === g.next.input.job), desc = $(".desc", box);
  const does = !job && quietly.needs(g);
  text($(".version", box), g.installed?.version || "");
  desc.classList.toggle("work", !!job || (does?.word === "UPDATE" && !does.plain)), desc.classList.toggle("failed", does?.word === "TRY AGAIN");
  text(desc, does && !does.plain ? `${quietly.stands(g)} ${does.why}` : job ? (job.words || "Getting its game files") + (job.fraction ? ` · ${games.percent(job.fraction)}` : "") : g.description);
  buttons($(".buttons", box), bannerButtons(g, off));
}

const banners = () => $("#banner .buttons");

function covers(all, now, off) {
  buttons($("#covers"), all.map(g => ({
    key: g.key, kind: games.soon(g) ? "cover soon" : "cover", "aria-current": g === now ? "true" : undefined, on: !off,
    draw: b => {
      const pic = part(b, "span", "pic");
      picture(pic.firstChild || pic.appendChild(make("img")), g.art.cover);
      const tag = g.featured ? part(b, "span", "tag") : b.querySelector(":scope > .tag");
      if (tag) g.featured ? text(tag, "FEATURED") : tag.remove();
      text(part(b, "span", "name"), g.title);
      const foot = part(b, "span", "foot"), series = part(foot, "span", "series fit");
      series.dataset.least = 7, fitted(series, g.series || "");
      const version = part(foot, "span", "version");
      text(version, g.installed?.version || ""), version.classList.toggle("needs", !!quietly.needs(g) && !quietly.needs(g).plain);
    },
    // The mouse stays on the cover; keys and a controller go on to the banner's button.
    click: () => {
      games.ask("store_set", {key: "picked", value: g.key});
      if (steered()) view.at.focus = "#banner .buttons button";
    },
  })));
}

export function start() {
  $("#covers").addEventListener("dblclick", e => {
    const cover = e.target.closest(".cover"), go = $("button", banners());
    if (cover?.dataset.key === games.picked()?.key && usable(go)) go.click();
  });
  const list = $("#list");
  list.addEventListener("scroll", edges);
}

// More above or below: a shadow at that edge
export function edges() {
  const list = $("#list"), most = list.scrollHeight - list.clientHeight;
  $("#more-up").classList.toggle("on", list.scrollTop > .5);
  $("#more-down").classList.toggle("on", list.scrollTop < most - .5);
}

export function draw() {
  const {launcher: about} = launcher.state, all = games.listed(), now = games.picked();
  const box = updates.open(), over = box || view.at.settings;  // the games wait
  text($("#top .name"), about.title);
  view.status($("#top .status"), view.message());
  const line = quietly.line();
  show($("#top .quiet"), !!line), fitted($("#top .quiet"), line);
  $("#view").inert = over, $("#top").inert = box;

  strip.draw(over);
  show($("#banner"), !!now), show($("#library"), !!now);
  if (now) banner(now, over);
  covers(all, now, over);
  text($("#legal .package"), `${about.name} ${about.version}`);
  const empty = $("#empty"), none = !all.length;
  show(empty, none);
  if (none)
    text(empty, about.online === false ? "Can't connect to the internet, and no game is installed yet.\n\nCheck your connection or firewall, then press CHECK FOR UPDATES to try again." : "");

  const waits = updates.waiting(), count = waits.length, own = quietly.launcherNeeds(), alone = quietly.gamesAlone();
  buttons($("#top .buttons"), [
    {key: "settings", kind: "gear", "aria-label": "LAUNCHER SETTINGS", "aria-expanded": String(view.at.settings), draw: icon("cog"), on: !box, click: settings.toggle},
    ...own ? [flat("launcher", own.word, own.click, {kind: "flat check want", "aria-label": `${own.word}: ${about.name} ${about.update.version}`, on: !over})] : [],
    ...about.checking && !(alone && !none) ? [settings.check({kind: "flat check"})]
      : count && alone ? [amber("updates", "UPDATE LAUNCHER", () => games.ask("update_launcher"), {kind: "amber check breathing", on: !over && waits[0].can})]
      : count ? [amber("updates", `UPDATE ALL (${count})`, updates.askWhich, {kind: "amber check breathing", on: !over})]
      : alone && !none ? []  // the settings have it
      : [settings.check({kind: "flat check", on: !over})],
    flat("quit", "QUIT", () => games.ask("quit"), {on: !over}),
  ]);
}
