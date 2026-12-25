// Updates that come by themselves: what is under way, what waits, what went wrong and what came in. They have no button
// but when the player is needed. The launcher's switch and the games' each rule their own part.

import * as games from "./games.js";

const on = key => launcher.state.settings.find(s => s.key === key)?.value === true;
export const gamesAlone = () => on("update_games_automatically");
export const launcherAlone = () => on("update_launcher_automatically");

// The newest job of an update that the launcher began itself; of the launcher's own without a game.
export const job = key => launcher.state.jobs.findLast(j => j.background && (key ? j.kind === "update" && j.game === key : j.kind === "launcher_update"));

// What the player has to do for it: null, or a button's word, why, and the action.
export function needs(g) {
  if (!gamesAlone() || !g.update || g.running) return null;
  return needed(job(g.key), () => games.ask("update", {game: g.key}));
}
export function launcherNeeds() {
  const {update} = launcher.state.launcher;
  return launcherAlone() && update ? needed(job(""), () => games.ask("update_launcher")) : null;
}
const forPlayer = j => j.code === "needs_permission" || j.code === "needs_player";
const kept = j => j?.status === "waiting" && j.code === "kept_version";  // an older one, put in by the player: it stays till UPDATE
function needed(j, click) {
  if (j?.status === "failed") return {word: "TRY AGAIN", why: j.error?.words || j.words, click};
  if (j?.status === "waiting" && forPlayer(j)) return {word: "UPDATE", why: j.words, click};
  if (kept(j)) return {word: "UPDATE", why: j.words, click, plain: true};
  return null;
}

const ended = words => words.replace(/\.$/, "");  // a sentence without its period: the line has several
const listing = all => all.length < 2 ? all.join("") : `${all.slice(0, -1).join(", ")} and ${all.at(-1)}`;

// The top bar's quiet line. What needs the player comes first, then what goes on, then what came in.
export function line() {
  const {jobs, launcher: about} = launcher.state;
  const name = j => j.game ? games.of(j.game)?.name || j.title : `${about.name}`, to = j => `${name(j)}${j.to ? ` ${j.to}` : ""}`;
  const mine = jobs.filter(j => j.background && (j.kind === "launcher_update" || j.kind === "update") && j === job(j.game));
  const by = status => mine.filter(j => j.status === status);
  const failed = by("failed"), work = by("working"), done = by("done"), waiting = by("waiting").filter(j => !kept(j)), said = [];
  if (failed.length) said.push(`Not updated: ${listing(failed.map(name))}${failed.length === 1 ? `. ${ended(failed[0].error?.words || failed[0].words)}` : ""}`);
  if (work.length) said.push(`Updating ${listing(work.map(to))}${work.length === 1 && work[0].fraction ? ` · ${games.percent(work[0].fraction)}` : ""}`);
  said.push(...waiting.map(j => j.code === "busy_elsewhere" ? `${name(j)}: another launcher is at work on it` : (forPlayer(j) ? `${name(j)}: ` : "") + ended(j.words)));
  if (done.length) said.push(`Updated ${listing(done.map(to))}`);
  if (!mine.some(j => !j.game) && launcherAlone() && about.update?.status === "restart") said.push(`${about.name} ${about.update.version} goes in the next time you open it`);
  return said.join(" · ");
}

// A game's own line for its page: how its update stands.
export function stands(g) {
  const {version} = g.update, j = job(g.key), does = needs(g);
  if (kept(j)) return `Version ${version} is out.`;
  if (does) return does.word === "UPDATE" ? `Version ${version} ${j.code === "needs_permission" ? "needs your permission" : "is ready"}.` : `Version ${version} couldn't be installed.`;
  if (j?.status === "working") return `Updating to ${version}${j.fraction ? `, ${games.percent(j.fraction)}` : ""}.`;
  if (j?.code === "busy_elsewhere") return `Version ${version} comes once the other launcher is done with the game.`;
  if (j?.status === "waiting" || g.update.held) return `Version ${version} goes in when the game closes.`;
  return `Version ${version} comes by itself.`;
}
