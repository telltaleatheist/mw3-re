// The strip over the picked game: the first item of the launcher's banner that the player hasn't put away. None: it isn't
// there, and nothing else moves.

import {$, buttons, fitted, icon, part, picture, show} from "./dom.js";
import * as games from "./games.js";
import {steered} from "./steer.js";
import * as view from "./view.js";

function inside(i) {
  return b => {
    const pic = i.art.small ? part(b, "img", "pic") : b.querySelector(":scope > .pic");
    if (pic) i.art.small ? (pic.alt = "", picture(pic, i.art.small)) : pic.remove();
    const title = part(b, "span", "title fit"), words = part(b, "span", "text fit"), go = part(b, "span", "go");
    title.dataset.least = 10, fitted(title, i.title);
    words.dataset.least = 9, fitted(words, i.words), show(words, !!i.words);
    go.textContent = "VISIT", show(go, !!i.link);
  };
}

export function draw(off) {
  const {hidden, items} = launcher.state.banner, i = !hidden && items.find(i => !i.hidden);
  show($("#strip"), !!i);
  buttons($("#strip"), !i ? [] : [
    {key: "news", kind: "news", "aria-label": `${i.title}. ${i.words}`, on: !off && !!i.link, draw: inside(i), click: () => games.ask("open_link", {item: i.id, link: i.link})},
    {key: "hide", kind: "gear", "aria-label": `HIDE: ${i.title}`, on: !off, draw: icon("cross"), click: () => {
      games.ask("banner_hide", {hidden: true, item: i.id});
      if (steered()) view.at.focus = "#banner .buttons button";
    }},
  ]);
}
