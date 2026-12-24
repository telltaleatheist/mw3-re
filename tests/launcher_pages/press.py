"""Presses every button of the pages by mouse, keys and controller, in a hidden window, and compares the action asked for
and its input with presses.json. Linux only.
  press.py <launcher-window> [--as-list] [--only WORD...] [--write | --refuse]
Each state of states/*.json is opened (questions aside: their buttons are the kit's). For each way in, each button that
can be pressed is pressed in a window of its own; a dim one must ask for nothing. --write takes what happens as right:
read the difference before keeping it. --refuse answers every action with a refusal and looks for script errors alone."""
import argparse, concurrent.futures, json, pathlib, sys

import states
from pictures import art, come, ART
from window import Window

KEPT = states.HERE / "presses.json"
kButtons = """[...document.querySelectorAll("button")].filter(b => b.checkVisibility() && !b.closest("[inert]"))"""
# Named by its box and key, as js/dom.js makes them; the covers and rows by their game.
kNames = kButtons + """.map(b => { const box = b.parentElement, row = box.closest(".file");
  return {name: [b.closest("section, header, #list")?.id || "", box.className || box.id, row ? [...row.parentElement.children].indexOf(row) : "", b.dataset.key].join("/"),
          dim: b.getAttribute("aria-disabled") === "true"}; })"""
kAt = kButtons + "[%d]"


def lit(window):
    """The focused button is plainly lit: its colors differ from what it has at rest."""
    return window.eval("""(async () => { const b = document.activeElement, look = () => { const c = getComputedStyle(b); return [c.backgroundColor, c.borderColor, c.outlineColor, c.outlineStyle].join() + getComputedStyle(b, "::after").opacity; };
      const on = look(), root = document.documentElement; root.classList.remove("steered"); await new Promise(d => setTimeout(d, 200));
      const off = look(); root.classList.add("steered"); return on !== off; })()""")


def go_to(window, k, press):
    """The focus moved to button k with Tab (keys) or the four ways (controller); whether it came there."""
    if press == "keys":
        for _ in range(60):
            window.key("Tab"), window.settle()
            if window.eval(f"document.activeElement === {kAt % k}"):
                return True
        return False
    if not window.eval("document.documentElement.classList.contains('steered')"):
        window.pad("press")  # after the mouse the first press only shows where it is
    # A search over the buttons with the pad's four ways: the way to any of them must exist
    seen, open_ = {window.eval(f"{kButtons}.indexOf(document.activeElement)"): []}, None
    open_ = list(seen)
    while open_:
        at = open_.pop(0)
        if at == k:
            window.eval(f"({kAt % at}.focus(), 1)")
            window.settle()
            return True
        for way in ("down", "right", "up", "left"):
            window.eval(f"({at} >= 0 ? {kAt % max(at, 0)}.focus() : document.activeElement.blur(), 1)")
            window.pad(way)
            to = window.eval(f"{kButtons}.indexOf(document.activeElement)")
            if to not in seen:
                seen[to] = [*seen[at], way]
                open_.append(to)
    return False


def pressed(a, entry, k, dim, way):
    """What button k asks for, pressed this way: [[action, input], ...], or a word on what went wrong."""
    window = Window(a.window, ART / "pages", art(), as_list=a.as_list)
    try:
        if a.refuse:
            window.bare = {"ok": False, "error": {"code": "not_now", "values": {}, "words": "Not now.", "next": []}}
        come(window, entry)
        window.actions.clear()
        if way == "mouse":
            window.eval(f"({kAt % k}.id = 'this-one', 1)")
            window.click("#this-one")
        else:
            if dim:
                return []  # the keys pass over it, which the mouse's press of it has shown asks for nothing
            if not go_to(window, k, way):
                return f"{way}: can't get there"
            if not lit(window):
                return f"{way}: not lit"
            window.key("Enter") if way == "keys" else window.pad("press")
        window.settle()
        if window.errors:
            return f"{way}: {window.errors}"
        return [list(x) for x in window.actions]
    except RuntimeError as why:
        return f"{way}: {why}"
    finally:
        window.close()


def look(a, entry):
    window = Window(a.window, ART / "pages", art(), as_list=a.as_list)
    try:
        come(window, entry)
        return window.eval(kNames)
    finally:
        window.close()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("window", type=pathlib.Path)
    p.add_argument("--as-list", action="store_true")
    p.add_argument("--only", nargs="+", default=[])
    p.add_argument("--write", action="store_true")
    p.add_argument("--refuse", action="store_true")
    a = p.parse_args()
    entries = {n: e for n, e in states.load().items() if "question" not in e and (not a.only or any(w in n for w in a.only))}
    if not entries:
        sys.exit("no such state")
    kept = json.loads(KEPT.read_text(encoding="utf-8")) if KEPT.exists() else {}
    wrong, known, count = [], set(), 0
    with concurrent.futures.ThreadPoolExecutor(6) as several:
        jobs = {}
        for name, buttons in zip(entries, several.map(lambda e: look(a, e), entries.values())):
            now = {}
            for k, b in enumerate(buttons):
                # The same button in another state is pressed again only where it does something else there
                same = (entries[name]["file"], b["name"], b["dim"], json.dumps(kept.get(name, {}).get(b["name"])))
                if a.refuse and (same in known or b["dim"]):
                    continue
                ways = ["mouse"] if a.refuse or same in known or b["dim"] else ["mouse", "keys", "pad"]
                known.add(same)
                now[b["name"]] = {w: several.submit(pressed, a, entries[name], k, b["dim"], w) for w in ways}
            jobs[name] = now
        for name, now in jobs.items():
            found = {}
            for button, ways in now.items():
                got = {w: f.result() for w, f in ways.items()}
                count += len(got)
                first = got["mouse"]
                found[button] = first
                wrong += [f"{name}: {button}: {g}" for g in got.values() if isinstance(g, str)]
                wrong += [f"{name}: {button}: {w} asks {g}, the mouse {first}" for w, g in got.items() if not isinstance(g, str) and g != first]
            if a.write:
                kept[name] = found
            elif not a.refuse and found != kept.get(name):
                want = kept.get(name, {})
                wrong += [f"{name}: {b}: asks {found.get(b, 'nothing: no such button')}, not {want.get(b, 'known')}" for b in sorted({*found, *want}) if found.get(b) != want.get(b)]
    if a.write:
        KEPT.write_text("{\n" + ",\n".join(f" {json.dumps(n)}: {json.dumps(kept[n], ensure_ascii=False)}" for n in sorted(kept)) + "\n}\n", encoding="utf-8")
    print("\n".join(wrong))
    print(f"{len(entries)} states, {count} presses, {len(wrong)} wrong")
    return bool(wrong)


if __name__ == "__main__":
    sys.exit(main())
