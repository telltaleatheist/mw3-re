#!/usr/bin/env python3
"""pictures.py <launcher-window> <out folder> [--today FOLDER] [--only WORD ...] [--as-list]: a picture of every made-up
state (states.py) as the launcher's pages draw it, hidden. With --today, a folder of the old launcher's pictures (PNG, by
the states' names, tools/launcher/shots.sh), each also goes beside its own: out/beside/. Linux; beside needs Pillow.

--only: those whose name or file has the word. Ends with 1 when a page's script or stylesheet went wrong."""
import argparse, concurrent.futures, json, pathlib, sys
import states
from window import Window

ROOT = states.HERE.parents[1]
ART = ROOT / "assets" / "launcher"


def art():
    return {f"{f.stem.split('_', 1)[1]}/{kind}": f for word, kind in (("cover", "cover"), ("banner", "scene")) for f in ART.glob(f"{word}_*.png")}


def step(window, state, what):
    """One step of a state's `do`; gives the state as it is then."""
    kind, value = what
    if kind == "state":
        state = states.build(value, state)
        window.state(state)
    else:
        {"click": window.click, "key": window.key, "pad": window.pad}[kind](value)
    window.settle()
    return state


def come(window, entry):
    """The state as the window opens with it, and its steps done."""
    kept = json.loads((states.HERE / "answers.json").read_text(encoding="utf-8"))
    window.answers = {a: kept[v] if isinstance(v, str) else v for a, v in entry.get("answers", {}).items()}
    state = states.build(entry.get("patch", {}))
    window.state(state)
    for what in entry.get("do", []):
        state = step(window, state, what)
    if entry.get("question"):
        window.ask(entry["question"])
    return state


def beside(old, new, to):
    from PIL import Image
    a, b = Image.open(old).convert("RGB"), Image.open(new).convert("RGB")
    both = Image.new("RGB", (max(a.width, b.width), a.height + b.height + 6), (255, 0, 255))
    both.paste(a, (0, 0)), both.paste(b, (0, a.height + 6))
    to.parent.mkdir(exist_ok=True)
    both.save(to)


def moving(window):
    """What moves that shouldn't: anything while the window waits, and what makes the page be laid out or painted anew."""
    return window.eval("""(() => { const {front, quiet} = launcher.state.launcher, out = [];
      for (const a of document.getAnimations()) {
        const on = a.effect.target.className, props = a.effect.getKeyframes().flatMap(f => Object.keys(f)).filter(p => !["offset", "computedOffset", "easing", "composite", "opacity", "transform"].includes(p));
        if (a.effect.getComputedTiming().endTime !== Infinity) continue;
        if (!front || quiet) out.push(`${on} moves while the window waits`);
        if (props.length) out.push(`${on} animates ${props}`);
      }
      return out; })()""")


def picture(a, e):
    """Its pictures, a window for each size; whether something went wrong."""
    errors = []
    for size in [(1280, 720), *e.get("sizes", [])]:
        name = e["name"] + ("" if size == (1280, 720) else f"-{size[0]}x{size[1]}")
        window = Window(a.window, ART / "pages", art(), size, as_list=a.as_list)
        try:
            come(window, e)
            errors += [f"{name}: {why}" for why in moving(window)]
            window.eval("document.getAnimations().forEach(a => a.effect.getComputedTiming().endTime === Infinity && (a.pause(), a.currentTime = 1000)) ?? 1")  # each time the same
            window.eval("(document.documentElement.classList.remove('steered'), 1)"), window.settle()
            window.picture(a.out / f"{name}.png")
            if size == (1280, 720):  # with the keys at its button lit, as today's pictures are
                window.key("F1"), window.settle()
                window.picture(a.out / "lit" / f"{name}.png")
        except RuntimeError as why:
            window.errors.append(str(why))
        finally:
            window.close()
        errors += [f"{name}: {line}" for line in window.errors]
    old = a.today and a.today / f"{e.get('today', e['name'])}.png"
    if old and old.exists() and not errors:
        beside(old, a.out / "lit" / f"{e['name']}.png", a.out / "beside" / f"{e['name']}.png")
    print("\n".join(errors), end="\n" if errors else "")
    return bool(errors)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("window"), p.add_argument("out", type=pathlib.Path)
    p.add_argument("--today", type=pathlib.Path), p.add_argument("--only", nargs="+"), p.add_argument("--as-list", action="store_true")
    a = p.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    entries = [e for e in states.load().values() if not a.only or any(w == e["file"] or w in e["name"] for w in a.only)]
    if not entries:
        sys.exit("no such state")
    (a.out / "lit").mkdir(parents=True, exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(4) as several:
        wrong = sum(several.map(lambda e: picture(a, e), entries))
    print(f"{len(entries)} states, {wrong} with something wrong")
    return wrong > 0


if __name__ == "__main__":
    sys.exit(main())
