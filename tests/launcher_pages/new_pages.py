"""The launcher's pages updated on their own (docs/plan-launcher-pages.md of the kit, 3), in the whole launcher, hidden: the
list offers a package, it is fetched, the next start shows it; a bad one is passed over and taken back; and no address
answers. And what else the list alone says: how big a game is unpacked. On run.py's launcher, server and folders; the packages are the launcher's own pages with a number in them.
  new_pages.py <mw3launcher> <launcher_stand> [--only TEST[,TEST]] [--keep]
Needs Python's `cryptography`, for the kit's test key alone."""
import hashlib, importlib.util, json, pathlib, re, socket, subprocess, sys, time

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

import run
from run import HERE, check

OWN = HERE.parent.parent / "assets/launcher/pages"
KEY = Ed25519PrivateKey.from_private_bytes(bytes([1] * 32))   # extern/re-kit/tests/test_keys.h, seed 1
NAME = json.loads((OWN.parent / "family.json").read_text())["pages"]
spec = importlib.util.spec_from_file_location("pages", HERE.parent.parent / "extern/re-kit/tools/pages/pages.py")
pages = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pages)

PAGES = "launcher.state.launcher.pages"
BAD = "throw new Error('made to fail')"


def for_launcher():
    """The launcher the packages are for: this one, or a much newer one for a development build, which takes every package."""
    said = subprocess.run([sys.argv[1], "--version"], capture_output=True, text=True, timeout=30).stdout
    release = re.search(r" v?(\d+(?:\.\d+)+)$", said.strip())
    return release[1] if release else "99.0.0"


class Site:
    """What is out: the list with its packages, and their files on the first address that works."""
    def __init__(self, p):
        self.p, self.revision, self.entries = p, 10000, []
        (p.at / "pages").mkdir()
        p.env.update(MW3_PAGES_FETCH="1", MW3_CATALOG_START="late")   # as a player's start
        self.home, self.launcher = p.at / "wd", for_launcher()

    def pack(self, number, script=""):
        files = {f.relative_to(OWN).as_posix(): f.read_bytes() for f in OWN.rglob("*") if f.is_file() and not f.name.startswith(".")}
        files["page.json"] = json.dumps({**json.loads(files["page.json"]), "pages": NAME, "number": number, "launcher": self.launcher}).encode()
        files["js/number.js"] = f"window.number = {number}; {script}".encode()
        files["index.html"] = files["index.html"].replace(b"</head>", b'<script src="js/number.js"></script></head>')
        return pages.make_zip(files)

    def offer(self, number, data):
        file = f"{NAME}-pages-{number}.zip"
        (self.p.at / "pages" / file).write_bytes(data)
        self.entries.insert(0, {"number": number, "launcher": self.launcher, "file": file, "size": len(data), "sha256": hashlib.sha256(data).hexdigest(), "sig": [KEY.sign(data).hex()],
                                "urls": ["http://127.0.0.1:9/" + file, f"{self.p.web.url}/pages/{file}"]})
        self.write()

    def write(self, doc=None):
        self.revision += 1
        text = json.dumps({**(doc or json.loads((HERE / "run/catalog.json").read_text())), "revision": self.revision, "launcher": {"pages": self.entries}})
        (self.p.at / "catalog.json").write_text(text, newline="\n")
        (self.p.at / "catalog.json.sig").write_text(KEY.sign(text.encode()).hex() + "\n", newline="\n")

    def kept(self):
        """The packages in the data folder; a development build has a folder of its own."""
        return sorted(int(f.stem.rsplit("-", 1)[1]) for d in self.home.glob("pages*") for f in d.glob("*.zip"))

    def records(self):
        return {str(f.relative_to(self.home)): (f.read_bytes(), f.stat().st_mtime_ns) for d in self.home.glob("pages*") for f in d.rglob("*") if f.is_file()}


def wait(true, words, secs=20):
    end = time.time() + secs
    while not true():
        check(time.time() < end, words)
        time.sleep(.05)


def number(l):
    return l.eval("window.number ?? 0")


def up_ms(l):
    line = [x for x in l.log.read_text("utf-8", "replace").splitlines() if "its pages have come up (" in x][-1]
    return int(line.split(") ")[1].split(" ms")[0])


def test_new_pages(p, start):
    """The list, the fetch, the next start; then a bad package, and the one that takes it back."""
    site = Site(p)
    site.offer(14, site.pack(14))
    l = start()
    l.until(f"{PAGES}.waiting === 14 && !{PAGES}.coming")
    check(number(l) == 0 and l.eval(f"{PAGES}.number") is None, "shown in the start that fetched it")
    check(l.said("pages without a number"), "the log doesn't say which pages")
    l.quit()

    site.offer(15, site.pack(15, BAD))
    l = start()
    check(number(l) == 14 and l.eval(f"{PAGES}.number") == 14 and l.said(", pages 14"), f"the next start shows {number(l)}")
    l.until(f"{PAGES}.waiting === 15")
    l.quit()

    l = start()
    check(number(l) == 14, f"after the bad one: {number(l)}")
    passed = l.eval(f"{PAGES}.passed")
    check([x["number"] for x in passed] == [15] and "made to fail" in passed[0]["why"], f"passed over: {passed}")
    check(l.said("pages 14; passed over 15: "), "the log")
    l.quit()

    site.entries = []   # as pages.py takes one back: 14 again, by a newer number
    site.offer(16, site.pack(16))
    l = start()
    check(number(l) == 14, "the bad one again")
    l.until(f"{PAGES}.waiting === 16")
    l.quit()
    l = start()
    check(number(l) == 16 and l.eval(f"{PAGES}.passed") == [], "taken back")
    check(site.kept() == [14, 16], f"kept: {site.kept()}")
    l.quit()


def test_room_by_the_list(p, start):
    """The list says how big a game is unpacked (BT-269): the room asked for is that and the download, and the kit's spare."""
    name, unpacked, spare = p.release("0.2.0"), 300 << 20, 64 << 20
    data = (p.at / "rel" / name).read_bytes()
    there = p.at / "rel/btx-re/btx-v0.2.0"
    there.mkdir(parents=True), (there / name).write_bytes(data)
    site = Site(p)
    doc = json.loads((HERE / "run/catalog.json").read_text())
    doc["homes"] = [{"key": "gh", "releases": (p.at / "api").as_uri() + "/{repo}.json", "downloads": (p.at / "rel").as_uri() + "/{repo}/{tag}/{name}", "order": 1}]
    doc["games"][0]["latest"] = {"tag": "btx-v0.2.0", "notes": "x", "files": [{"name": name, "size": len(data), "sha256": hashlib.sha256(data).hexdigest(), "unpacked": unpacked}]}
    site.write(doc)
    del p.env["MW3_CATALOG_START"]   # the list is there before the game is looked at
    needs = len(data) + unpacked + spare
    for free, fits in ((needs - 1, False), (needs, True)):
        l = start(MW3_FREE_SPACE=str(free))
        l.pick(), l.press("first"), l.answer("yes", "where")
        if fits:
            l.until(f"{run.GAME}.status === 'ready'")
        else:
            wait(lambda: l.said(f"{needs} bytes wanted, {free} free"), "the room it needs isn't the list's")
            shown = f"It needs {(needs + (1 << 19)) >> 20} MB"
            l.until(f"JSON.stringify(launcher.state).includes({json.dumps(shown)})")
        check((p.version() == "0.2.0") == fits, f"on the disk with {free} bytes free: {p.version()}")
        l.quit()


def test_pages_with_the_switch_off(p, start):
    """No package without the player; UPDATE ALL and its box fetch it."""
    site = Site(p)
    l = start()
    check(l.eval("launcher.ask('setting_set', {key: 'update_launcher_automatically', value: false}).then(a => a.ok)"), "the switch")
    check(l.eval("launcher.ask('setting_set', {key: 'update_games_automatically', value: false}).then(a => a.ok)"), "the games' switch")   # else UPDATE LAUNCHER, without a box
    l.quit()
    site.offer(14, site.pack(14))
    l = start()
    l.until(f"{PAGES}.offered === 14")
    time.sleep(1)
    check(site.kept() == [] and not [x for x in p.web.asked if "/pages/" in x], "fetched by itself")
    l.press("updates", "#top")
    l.until("document.querySelector('#updates').innerText.includes('new screens')")
    l.press("go", "#updates")
    l.until(f"{PAGES}.waiting === 14 && {PAGES}.offered === null && launcher.state.messages.some(m => m.kind === 'good')")
    l.until("!document.querySelector('#top').innerText.includes('UPDATE ALL')")
    l.quit()
    l = start()
    check(number(l) == 14, "the next start")
    l.quit()


def test_own_pages(p, start):
    """--own-pages: the pages it came with, nothing fetched, and what is kept left exactly as it was."""
    site = Site(p)
    site.offer(14, site.pack(14))
    l = start()
    l.until(f"{PAGES}.waiting === 14")
    l.quit()
    site.offer(15, site.pack(15))
    before = site.records()
    l = start("--own-pages")
    check(number(l) == 0 and l.eval(f"{PAGES}.waiting") == 14, "not its own")
    time.sleep(1.5)
    l.quit()
    check(site.records() == before, f"changed: {[k for k in site.records() if site.records()[k] != before.get(k)]}")
    l = start()
    check(number(l) == 14, "the start after")
    l.quit()


def test_crash_says_its_pages(p, start):
    """The log of a crash has the pages' number and what was passed over."""
    import os, signal
    if sys.platform == "darwin":
        return print("     not on the Mac, where a program that crashes may never be let go: the kit's window_leaves_the_crash_handlers looks there")
    p.env["MW3_LAUNCHER_WATCHES"] = "1"   # no box
    l = start()
    if os.name == "nt":   # no signal can be sent there: a thread of it that starts where nothing is
        import ctypes
        k = ctypes.WinDLL("kernel32", use_last_error=True)
        k.CreateRemoteThread.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_ulong, ctypes.c_void_p]
        k.CreateRemoteThread.restype = ctypes.c_void_p
        check(k.CreateRemoteThread(int(l.program._handle), None, 0, 0x10, None, 0, None), f"no thread: {ctypes.get_last_error()}")
    else:
        l.program.send_signal(signal.SIGABRT)
    l.program.wait(20)
    check(l.said("crashed with (") and l.said(", pages without a number)"), "the log")


def test_check_pages(p, start):
    """--check-pages says what it found where another program can read it, and leaves the player's folders alone."""
    site = Site(p)
    p.env.pop("MW3_CATALOG_URL"), p.env.pop("MW3_SOURCES_FILE")
    good, bad = p.at / f"{NAME}-pages-14.zip", p.at / f"{NAME}-pages-15.zip"
    good.write_bytes(site.pack(14)), bad.write_bytes(site.pack(15, BAD))

    def look():   # but what the system itself keeps there for whatever opens a window: Linux's list of fonts, Windows' own
        return {f for f in p.at.rglob("*") if p.at / "tmp" not in f.parents and not {"fontconfig", "Microsoft"} & set(f.parts)}
    # macOS makes this one, empty, for whatever program opens a window: it looks there for the program's last crash.
    system = {p.at / "home" / d for d in ("Library", "Library/Application Support", "Library/Application Support/CrashReporter")} if sys.platform == "darwin" else set()
    before = look()

    def one(*args):
        r = subprocess.run([str(pathlib.Path(sys.argv[1]).resolve()), "--check-pages", *map(str, args)], env=p.env, cwd=p.at, stdin=subprocess.DEVNULL, capture_output=True, text=True, encoding="utf-8", timeout=300)
        return r.returncode, r.stdout.strip()
    code, names = one("--names")
    check(code == 0 and "update_all" in names.split(), f"--names: {code} {names}")
    code, said = one(good.name)   # from the folder it is started in
    check(code == 0 and said.endswith("\ngood"), f"the good one: {code} {said}")
    code, said = one(bad)
    check(code == 1 and "made to fail" in said and said.endswith("\nnot good"), f"the bad one: {code} {said}")
    after = look()
    made = after - before - system
    check(not made and not before - after and not list((p.at / "tmp").iterdir()), f"made: {made} {list((p.at / 'tmp').iterdir())}")


def no_connection(p, start, site, dead):
    """`dead`: an address that doesn't answer, whatever is asked for."""
    def cut():
        p.env.update(MW3_CATALOG_URL=f"{dead}/catalog.json", MW3_GAMES_API=dead + "/api/{repo}.json", MW3_UPDATE_API=f"{dead}/api/launcher.json", MW3_COUNTS_TO=f"{dead}/hit", MW3_REPORT_TO=f"{dead}/report")

    def one(shows):
        since = time.time()
        l = start()
        check(number(l) == shows, f"it shows {number(l)}, not {shows}")
        print(f"     up after {up_ms(l)} ms, with pages {shows or 'of its own'}")
        check(time.time() - since < 15 and up_ms(l) < 10000, "it waited for an address")
        check(not l.eval("launcher.state.asking") and not l.eval("launcher.state.launcher.online"), "a question, or it says it is connected")
        l.pick("mcg"), l.press("first")
        wait(lambda: (p.game / "asked").exists() and "PLAY" in (p.game / "asked").read_text(), "the game wasn't started")
        (p.game / "stop").write_text("x")
        l.test("ready")   # the page rests while a game runs
        l.until("!launcher.state.games.find(g => g.key === 'mcg').running")
        (p.game / "stop").unlink(), (p.game / "asked").unlink()
        if dead == REFUSED:
            l.until("launcher.state.launcher.online === false", 60)
        l.quit()   # says when it took long
        return l

    p.game.rename(p.game.with_name("MechCommander Gold Rebuild"))   # a game the built-in list has: no other list ever came
    p.game = p.game.with_name("MechCommander Gold Rebuild")
    (p.game / f"btx{run.EXE}").rename(p.game / f"mcg{run.EXE}")
    (p.game / "rebuild-game-folder.txt").write_text("game=mcg\n"), (p.game / "rebuild-game.txt").write_text("game=mcg\ntag=mcg-v0.1.0\nfrom=github\n")
    (p.game / "status").write_text(json.dumps({**run.READY, "game": "mcg", "version": "0.1.0"}))
    given = dict(p.env)
    cut()
    one(0)   # a first start
    p.env.update(given)
    site.offer(14, site.pack(14))
    l = start()
    l.until(f"{PAGES}.waiting === 14")
    l.quit()
    data = site.pack(15)
    site.offer(15, data)
    site.entries[0]["urls"] = [f"{dead}/{site.entries[0]['file']}"]
    site.write()
    l = start()   # the list comes, the package doesn't
    check(number(l) == 14, "what was kept")
    wait(lambda: l.eval(f"{PAGES}.coming") or l.said("pages 15 from"), "never asked for")
    since = time.time()
    l.quit()
    check(time.time() - since < 5, "the quit waited for it")
    cut()
    one(14)


REFUSED = "http://127.0.0.1:9"


def test_every_address_refused(p: "0.1.0", start):
    """From a first start on: the window is there at once, the game can be played, no box."""
    no_connection(p, start, Site(p), REFUSED)


def test_every_address_silent(p: "0.1.0", start):
    """The same with addresses that take the connection and never answer."""
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0)), s.listen(200)
        no_connection(p, start, Site(p), f"http://127.0.0.1:{s.getsockname()[1]}")


if __name__ == "__main__":
    run.TESTS = {k[5:]: v for k, v in list(globals().items()) if k.startswith("test_")}
    sys.exit(run.main())
