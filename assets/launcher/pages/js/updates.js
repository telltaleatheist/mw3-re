// UPDATE ALL: a box over the games that asks which, then shows how each goes and how it ended.

import {$, amber, buttons, fitted, flat, grow, icon, make, part, show, text} from "./dom.js";
import * as games from "./games.js";
import * as quietly from "./quietly.js";
import * as view from "./view.js";

const kArrow = " → ";
let left = [];  // unticked at the last press: they aren't among the jobs

// Every update the player puts in (js/quietly.js has the others), the launcher's own last: it restarts.
export function waiting() {
  const {launcher: about} = launcher.state;
  const all = (quietly.gamesAlone() ? [] : games.listed()).filter(g => g.update).map(g => ({
    key: g.key, name: g.name, version: (g.installed?.version ? g.installed.version + kArrow : "") + g.update.version,
    can: !g.running && g.can.update === true, how: g.running ? "running: close it to update" : g.can.update === true ? games.size(g.update) : g.can.update || ""}));
  if (quietly.launcherAlone()) return all;
  if (about.update) all.push({key: "", name: about.name, version: about.version.split("-")[0] + kArrow + about.update.version, can: true, how: ["last: it restarts", games.size(about.update)].filter(Boolean).join(" · ")});
  else if (about.pages?.offered) all.push({key: "", name: about.name, version: "new screens", can: !about.pages.coming, how: about.pages.coming ? "on their way" : "from its next start"});
  return all;
}

export const open = () => !!view.at.updates || games.batch().length > 0;
export function askWhich() {
  view.at.updates = {off: new Set()}, view.at.settings = false, view.at.focus = "#updates .amber";
  view.redraw();
}
const close = () => { view.at.updates = null, view.at.focus = "#top .check", view.redraw(); };

function begin(rows) {
  const go = rows.filter(r => r.can && !view.at.updates.off.has(r.key));
  left = rows.filter(r => !go.includes(r)).map(r => ({...r, how: r.how.startsWith("running") ? "skipped: it's running" : "left for now"}));
  games.askedForAll(true);
  games.ask("update_all", {games: go.filter(r => r.key).map(r => r.key), launcher: go.some(r => !r.key)}).then(a => {
    view.at.updates = null;
    if (!a.ok) games.askedForAll(false);
    view.redraw();
  });
}

async function closeEnded() {
  const jobs = games.batch().map(j => j.id);
  games.askedForAll(false), left = [], view.at.focus = "#top .check";
  for (const job of jobs) await games.ask("job_close", {job});
  view.redraw();
}

export function back() {
  if (view.at.updates) return close();
  const rows = games.batch();
  if (rows.some(j => j.status === "working")) games.ask("cancel", {group: rows[0].group});
  else closeEnded();
}

function asking() {
  const {off} = view.at.updates, rows = waiting(), any = rows.some(r => r.can && !off.has(r.key));
  text($("#updates .title"), "UPDATE ALL?");
  text($("#updates .note"), "Untick any you want to leave for now.");
  buttons($("#updates .ticks"), rows.map(r => ({
    key: r.key || "launcher", kind: "tick", role: "checkbox", "aria-checked": String(r.can && !off.has(r.key)), on: r.can,
    draw: b => {
      icon("check")(part(b, "span", "mark"));
      const label = part(b, "span", "label fit");
      label.dataset.least = 11, fitted(label, r.name);
      text(part(b, "span", "version"), r.version), text(part(b, "span", "how"), r.how);
    },
    click: () => { off.has(r.key) ? off.delete(r.key) : off.add(r.key), view.redraw(); },
  })));
  buttons($("#updates .buttons"), [amber("go", "UPDATE ALL", () => begin(rows), {on: any}), flat("cancel", "CANCEL", close)]);
}

function going(rows) {
  const over = rows.every(j => j.status !== "working" && (j.status !== "waiting" || rows.some(o => o.status === "failed")));
  const waits = over && rows.some(j => j.kind === "launcher_update" && j.status === "waiting");
  text($("#updates .title"), over ? "UPDATES" : "UPDATING");
  text($("#updates .note"), waits ? "One didn't update, so the launcher waits for you: it restarts." : "");
  const box = $("#updates .items"), all = [
    ...rows.map(j => ({name: j.title, version: (j.from ? j.from + kArrow : "") + (j.to || ""), how: j.words || j.error?.words || j.status, status: j.status})),
    ...left.map(r => ({name: r.name, version: r.version, how: r.how, status: "left"}))];
  while (box.children.length > all.length) box.lastChild.remove();
  all.forEach((r, k) => {
    const row = box.children[k] || box.appendChild(make("div", "item"));
    text(part(row, "span", "name"), r.name), text(part(row, "span", "version"), r.version);
    const how = part(row, "span", "how fit");
    how.className = `how fit ${r.status}`, how.dataset.least = 10, fitted(how, r.how);
  });
  const group = launcher.state.groups.find(g => g.id === rows[0].group);
  grow($("#updates .bar i"), group?.fraction);
  buttons($("#updates .buttons"), !over ? [flat("cancel", "CANCEL", back, {on: group?.can_cancel !== false})]
    : waits ? [amber("launcher", "UPDATE LAUNCHER", () => games.ask("update_launcher")), flat("close", "CLOSE", closeEnded)]
    : [amber("close", "CLOSE", closeEnded)]);
  return over;
}

export function draw() {
  const rows = games.batch(), ask = view.at.updates && !rows.length, on = !!ask || rows.length > 0;
  show($("#updates"), on);
  if (!on) return;
  const over = ask ? (asking(), true) : going(rows);
  show($("#updates .ticks"), !!ask), show($("#updates .items"), !ask), show($("#updates .bar"), !over);
  show($("#updates .note"), !!$("#updates .note").textContent);
}
