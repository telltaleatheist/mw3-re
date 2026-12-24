// What is being done, over everything until it ends: one bar for the whole press.

import {$, buttons, fitted, plate, text} from "./dom.js";
import * as games from "./games.js";
import * as view from "./view.js";

const cancel = () => {
  const job = view.work();
  if (job?.can_cancel) games.ask("cancel", {job: job.id});
};
export {cancel as back};

export function draw() {
  const job = view.work(), group = launcher.state.groups.find(g => g.id === job.group), of = group || job;
  fitted($("#work .title"), job.title);
  $("#work .bar i").style.width = games.percent(of.fraction);
  text($("#work .percent"), games.percent(of.fraction));
  text($("#work .stage"), of.words || ""), text($("#work .message"), of.part || "");
  buttons($("#work .foot"), [plate("cancel", "CANCEL", "", cancel, {on: job.can_cancel})]);
}
