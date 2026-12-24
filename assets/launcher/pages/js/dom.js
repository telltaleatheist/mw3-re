// The page's small tools for its elements. Words only ever go in as text.

export const $ = (selector, within = document) => within.querySelector(selector);

export function make(tag, name = "", words) {
  const e = document.createElement(tag);
  if (name) e.className = name;
  if (words !== undefined) e.textContent = words;
  return e;
}

export const text = (e, words) => { if (e.textContent !== words) e.textContent = words; };
// A bar's filled part, 0 to 1.
export const grow = (e, fraction) => { e.style.transform = `scaleX(${Math.min(1, Math.max(0, fraction || 0))})`; };
export const show = (e, on) => { e.hidden = !on; };

// A line of js/fit.js: its whole words are kept beside it, as it may be drawn cut.
export const fitted = (e, words) => { e.dataset.words = words; };

// A picture of the state's; none: the place stays empty.
export function picture(img, src) {
  if ((img.getAttribute("src") || "") !== (src || "")) src ? img.setAttribute("src", src) : img.removeAttribute("src");
  img.style.visibility = src ? "" : "hidden";
}

// A box's buttons brought up to what `specs` says. One with the same key stays the same element, so that it keeps the
// focus and the mouse while the state changes under it.
//   {key, kind, draw(button), on, click, name}
//   kind: its classes; draw: fills it when made, and again at each change; on: false for dim; name: said to a reader
export function buttons(box, specs) {
  const old = new Map([...box.children].map(b => [b.dataset.key, b])), had = document.activeElement;
  let before = box.firstElementChild;
  for (const s of specs) {
    let b = old.get(s.key);
    old.delete(s.key);
    if (!b) {
      b = make("button");
      b.type = "button", b.dataset.key = s.key;
      b.addEventListener("click", e => b.getAttribute("aria-disabled") === "true" || b.spec.click?.(e));
    }
    b.spec = s;
    if (b.className !== s.kind) b.className = s.kind;
    dim(b, s.on === false);
    for (const name of ["aria-current", "aria-checked", "aria-expanded", "aria-label", "role"]) {
      const value = s[name];
      value === undefined ? b.removeAttribute(name) : b.setAttribute(name, value);
    }
    s.draw(b);
    if (b === before) before = before.nextElementSibling;
    else box.insertBefore(b, before);
  }
  const lost = [...old.values()].includes(had);
  for (const b of old.values()) b.remove();
  if (lost) box.querySelector('button:not([aria-disabled="true"])')?.focus();  // its button is gone: the first beside it
}

// Dim: the keys pass over it, but one that goes dim while they are at it keeps them.
export function dim(b, off) {
  b.setAttribute("aria-disabled", off ? "true" : "false");
  b.tabIndex = off ? -1 : 0;
}

export const usable = b => !!b && b.getAttribute("aria-disabled") !== "true" && !b.closest("[inert]") && b.checkVisibility();

// A part of a button or a row, made once and found again by its class.
export function part(e, tag, name) {
  return e.querySelector(`:scope > .${name.split(" ")[0]}`) || e.appendChild(make(tag, name));
}

// The usual insides: a word, with a line under it when there is one. `least`: how small the word may get.
export const words = (label, sub = "", {least = 11, keep = 0} = {}) => b => {
  const l = part(b, "span", "label fit");
  l.dataset.least = least, fitted(l, label);
  b.classList.toggle("two", !!sub);
  const s = sub ? part(b, "span", "sub fit") : b.querySelector(":scope > .sub");
  if (!s) return;
  if (!sub) return s.remove();
  s.dataset.least = 10, s.dataset.keep = keep, fitted(s, sub);
};
export const plate = (key, label, sub, click, more = {}) => ({key, kind: "plate", draw: words(label, sub, {least: 13, keep: more.keep}), click, ...more});
export const flat = (key, label, click, more = {}) => ({key, kind: "flat", draw: words(label), click, ...more});
export const amber = (key, label, click, more = {}) => ({key, kind: "amber", draw: words(label), click, ...more});
export const icon = name => b => part(b, "i", `icon ${name}`);
