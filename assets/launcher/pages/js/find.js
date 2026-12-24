// Finding the player's own copy of a game: the find screen, and the copies found on this computer.

import {$, buttons, fitted, plate, text} from "./dom.js";
import * as games from "./games.js";
import * as view from "./view.js";

const back = () => games.ask("files_close", {game: launcher.state.finder.game});
export {back};
const pick = kind => () => { view.at.picking = kind, games.ask("files_pick", {kind}); };
const own = g => g?.files.find(f => f.own);
// The launcher's own folder holds this game's settings and saves: the catalog says so, in the game's `look`.
export const keepsData = g => g?.look.data_folder === "launcher" && launcher.state.launcher.data_folders.some(d => !d.game);

function status(finder, f) {
  if (finder.refused) return {words: finder.refused.words, kind: "bad"};
  const said = view.message();
  if (said.words || !f?.folder) return said;
  const lacks = f.lacks.length ? `. No ${f.lacks.join(" or ")}.` : "";
  return {words: `In use: ${f.folder}${lacks}`, kind: "use"};
}

export function drawFind() {
  const {finder} = launcher.state, g = games.of(finder.game), f = own(g);
  text($("#find .words"), finder.words);
  view.status($("#find .status"), status(finder, f));
  const first = [];
  if (finder.can_download && f?.download)
    first.push(plate("download", g.problem?.next.includes("files_download") ? "RETRY THE DOWNLOAD" : "DOWNLOAD THE GAME FILES",
                     `${f.download.from} · ${games.megabytes(f.download.bytes)}`, () => games.ask("files_download", {game: g.key})));
  first.push(plate("search", "FIND THE GAME", finder.pick_words, () => games.ask("files_search"), {on: !finder.searching}));
  buttons($("#find .first"), first);
  const pair = [plate("file", "PICK A FILE", "", pick("file"))];
  if (finder.takes_folder) pair.push(plate("folder", "PICK A FOLDER", "", pick("folder")));
  if (keepsData(g)) pair.push(plate("data", "MY DATA FOLDER", "", () => view.go("data")));
  buttons($("#find .pair"), pair);
  buttons($("#find .disc"), finder.can_add.length ? [plate("add", "ADD FROM MY DISC", "A disc in a drive, its image, a download (.zip) or any file of it", () => games.ask("files_add", {kind: "file"}))] : []);
  buttons($("#find .foot"), [plate("back", "BACK", "", back)]);
}

export function drawCopies() {
  const {finder} = launcher.state, g = games.of(finder.game);
  fitted($("#copies .title"), `${g?.heading || ""} ON THIS COMPUTER`);
  buttons($("#copies .found"), finder.found.map(c => plate(c.id, c.folder,
    `${c.in_use ? "IN USE · " : ""}${c.words} · ${c.lacks.length ? `missing: ${c.lacks.join(", ")}` : "nothing missing"}`, () => games.ask("files_use", {found: c.id}), {on: !c.in_use, keep: 3})));
  const pair = [plate("file", "PICK A FILE", finder.pick_words, pick("file"))];
  if (finder.takes_folder) pair.push(plate("folder", "PICK A FOLDER", "An installed copy's, or the disc's", pick("folder")));
  buttons($("#copies .pair"), pair);
  buttons($("#copies .foot"), [plate("back", "BACK", "", back)]);
}
