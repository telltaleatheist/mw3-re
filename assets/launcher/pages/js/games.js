// What the state says of the games, in the words the screens use.

export const of = key => launcher.state.games.find(g => g.key === key);
export const listed = () => launcher.state.games.filter(g => g.listed);
export const picked = () => {
  const all = listed();
  return all.find(g => g.key === launcher.state.store.picked) || all.find(g => g.featured) || all[0];
};

// No download of it yet: it shows as one to come.
export const soon = g => g.status === "coming" || (g.status === "unavailable" && ["no_build", "no_release"].includes(g.problem?.code));
export const missing = file => file.status === "missing" || file.status === "unknown";
export const percent = fraction => `${Math.round((fraction || 0) * 100)}%`;

const kMb = 1e6;
export const megabytes = bytes => `${bytes / kMb < 10 ? (bytes / kMb).toFixed(1) : Math.round(bytes / kMb)} MB`;
export const size = update => update.download_bytes ? megabytes(update.download_bytes) : "";

// UPDATE ALL's jobs: the updates of one press. A game's own UPDATE is one too, until the page or a second job says
// it is more than that.
let asked = false;
export const askedForAll = on => { asked = on; };
export function batch() {
  const all = launcher.state.jobs.filter(j => ["update", "launcher_update"].includes(j.kind) && j.group && !j.background);
  const rows = all.filter(j => j.group === all.at(-1).group);
  const over = rows.every(j => !["waiting", "working"].includes(j.status));
  return rows.length > 1 || asked || over ? rows : [];
}

// An action asked for. What goes wrong is a message in the state, so nothing is done with the answer here.
export const ask = (action, input) => launcher.ask(action, input);
