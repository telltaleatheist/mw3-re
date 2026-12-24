// Which one is lit: until the mouse moves, and while keys or a controller are used, the one they are at; else the one
// under the mouse. The base moves the focus and presses (docs/launcher-window.md in the kit); this only shows it.

const root = document.documentElement;
export const steered = () => root.classList.contains("steered");
const set = on => root.classList.toggle("steered", on);

export function start() {
  set(true);
  addEventListener("mousemove", e => (e.movementX || e.movementY) && set(false), true);
  addEventListener("mousedown", () => set(false), true);
  addEventListener("keydown", e => e.key === "Enter" || e.key === " " || set(true), true);
  // After the mouse nothing shows where the keys are: the first press shows it and does no more.
  launcher.on("press", () => { const seen = steered(); return set(true), !seen; });
  for (const event of ["move", "tab", "back"]) launcher.on(event, () => void set(true));
}
