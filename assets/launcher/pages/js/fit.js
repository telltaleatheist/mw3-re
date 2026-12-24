// Keeps each .fit line inside its width: a pixel smaller at a time down to data-least (units of the layout), then cut
// in its middle, with its first data-keep letters and its end left whole ("C:\Games\...\MechWarrior 3").

const done = new WeakMap();  // what each was last fitted for
const unit = () => parseFloat(getComputedStyle(document.documentElement).fontSize) / 10;

function cut(e, words, keep) {
  const all = [...words], fits = n => {
    const start = Math.max(keep, Math.ceil(n / 2)), end = n - start;
    e.textContent = all.slice(0, start).join("") + "..." + (end > 0 ? all.slice(-end).join("") : "");
    return e.scrollWidth <= e.clientWidth;
  };
  let low = keep, high = all.length - 1;
  while (low < high) {
    const middle = Math.ceil((low + high) / 2);
    fits(middle) ? low = middle : high = middle - 1;
  }
  fits(low);
}

export function fit() {
  const u = unit(), fonts = document.fonts.check("1em title") && document.fonts.check("1em body"), waiting = [];
  for (const e of document.querySelectorAll(".fit")) {
    const width = e.clientWidth, words = e.dataset.words || "";
    if (!width) continue;  // not on the screen
    const key = `${words}|${width}|${u}|${fonts}|${e.parentElement.className}`;
    if (done.get(e) === key) continue;
    done.set(e, key);
    e.style.fontSize = "", e.textContent = words;
    waiting.push(e);
  }
  for (const e of waiting) {
    if (e.scrollWidth <= e.clientWidth) continue;
    const size = parseFloat(getComputedStyle(e).fontSize), least = Math.min(size, Math.ceil((e.dataset.least || 100) * u));
    for (let s = Math.floor(size); s >= least && e.scrollWidth > e.clientWidth; --s) e.style.fontSize = `${s}px`;
    if (e.scrollWidth > e.clientWidth) cut(e, e.dataset.words, Number(e.dataset.keep || 0));
  }
}
