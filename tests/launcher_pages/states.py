"""The made-up states: base.json with each entry's own changes. An entry of states/*.json:
  name, about     what it shows
  patch           laid over base.json's state: objects are merged, anything else is put in its place. `games` goes by
                  key; "is" in a game's patch lays one of base.json's `kinds` first; "no_games": true leaves none listed
  do              steps once it is drawn: ["click", selector], ["key", name], ["pad", name] or ["state", a further patch]
  answers         what an action is answered, by its name; else a bare ok
  question        asked over the page: the kit's Question
  sizes           other window sizes to make its picture at
  today           the name of today's picture beside it, where it isn't the state's own"""
import copy, json, pathlib

HERE = pathlib.Path(__file__).resolve().parent
BASE = json.loads((HERE / "base.json").read_text(encoding="utf-8"))


def lay(over, on):
    """`over` laid on `on`."""
    if not isinstance(over, dict) or not isinstance(on, dict):
        return copy.deepcopy(over)
    out = dict(on)
    for key, value in over.items():
        out[key] = lay(value, on.get(key))
    return out


def game(patch, on):
    if "is" in patch:
        on = game(BASE["kinds"][patch["is"]], on)
        patch = {k: v for k, v in patch.items() if k != "is"}
    can = patch.get("can", {})
    if "only" in can:  # nothing else can be done with it
        on = {**on, "can": {a: a in can["only"] for a in BASE["can"]}}
        patch = {**patch, "can": {k: v for k, v in can.items() if k != "only"}}
    out = lay({k: v for k, v in patch.items() if k != "files"}, on)
    if "files" in patch:  # a set by its place: a list, or {"0": changes}
        files = patch["files"]
        out["files"] = files if isinstance(files, list) else [lay(files.get(str(i), {}), f) for i, f in enumerate(on["files"])]
    return out


def whole(g):
    """A game with all that is said of every one."""
    out = lay(g, {**BASE["game"], "can": BASE["can"]})
    out["files"] = [lay(f, BASE["file"]) for f in out["files"]]
    return out


def build(patch, on=None):
    on = on or {**BASE["state"], "games": [whole(g) for g in BASE["state"]["games"]]}
    games = [game(patch.get("games", {}).get(g["key"], {}), g) for g in on["games"]]
    if "by_hand" in patch:  # which switches are off: updates wait for a press
        off = {f"update_{what}_automatically" for what in patch["by_hand"]}
        on = {**on, "settings": [{**s, "value": False} if s["key"] in off else s for s in on["settings"]]}
    if patch.get("no_games"):
        games = [{**g, "listed": False} for g in games]
    out = lay({k: v for k, v in patch.items() if k not in ("games", "no_games", "by_hand")}, on)
    return {**out, "games": games}


def load():
    """Every entry, by name."""
    out = {}
    for file in sorted((HERE / "states").glob("*.json")):
        for entry in json.loads(file.read_text(encoding="utf-8")):
            assert entry["name"] not in out, entry["name"]
            out[entry["name"]] = {**entry, "file": file.stem}
    return out
