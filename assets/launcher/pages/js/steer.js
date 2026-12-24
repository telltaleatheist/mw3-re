// Which one is lit: while keys or a controller are used, the one they are at; else the one under the mouse. The base
// moves the focus and presses (docs/launcher-window.md in the kit); this only shows it.

const root = document.documentElement;
export const steered = () => root.classList.contains("steered");
const set = on => root.classList.toggle("steered", on);

export function start() {
  addEventListener("mousemove", e => (e.movementX || e.movementY) && set(false), true);
  addEventListener("mousedown", () => set(false), true);
  addEventListener("keydown", () => set(true), true);
  for (const event of ["move", "press", "tab", "back"]) launcher.on(event, () => void set(true));
}
