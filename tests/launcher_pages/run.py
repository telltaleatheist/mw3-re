"""The whole launcher on its web pages, hidden: each test starts the real program with stand-in games and a server of its
own, presses the page's buttons in its window (a test build's, REKIT_WINDOW_TEST) and looks at the files that come of it.
  run.py <mw3launcher> <launcher_stand> [--only TEST[,TEST]] [--keep]
  run.py --sign
Everything is in a folder that is removed; nothing of the player's is read or written. Windows, Mac and Linux."""
import argparse, hashlib, http.server, json, os, pathlib, shutil, subprocess, sys, tempfile, threading, time, traceback, zipfile

EXE = ".exe" if os.name == "nt" else ""
HERE = pathlib.Path(__file__).resolve().parent
READY = {"kit": 1, "game": "btx", "files": {"state": "ready", "where": "."}, "first_run": {"pending": []}, "needs": []}


def sign():
    """run/catalog.json signed again by the kit's test key 1 (extern/re-kit/tests/test_keys.h), after a change to it."""
    key = subprocess.run(["openssl", "pkey", "-inform", "DER"], input=bytes.fromhex("302e020100300506032b657004220420") + bytes([1] * 32), capture_output=True, check=True).stdout
    with tempfile.TemporaryDirectory() as d:
        pem = pathlib.Path(d) / "key.pem"
        pem.write_bytes(key)
        sig = subprocess.run(["openssl", "pkeyutl", "-sign", "-inkey", pem, "-rawin", "-in", HERE / "run/catalog.json"], capture_output=True, check=True).stdout
        public = subprocess.run(["openssl", "pkey", "-in", pem, "-pubout", "-outform", "DER"], capture_output=True, check=True).stdout[-32:]
    (HERE / "run/catalog.json.sig").write_text(sig.hex() + "\n", newline="\n")
    (HERE / "run/sources.json").write_text(json.dumps({"sources": 1, "catalog": ["file:///nowhere/catalog.json"], "keys": [public.hex()]}) + "\n", newline="\n")


class Server:
    """Serves a folder. A file named in `held` stops half way until it is let go."""
    def __init__(self, root):
        self.root, self.held, self.asked = root, set(), []
        outer = self

        class One(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                outer.asked.append(self.path)
                file = outer.root / self.path.lstrip("/")
                if not file.is_file():
                    return self.send_error(404)
                data = file.read_bytes()
                self.send_response(200), self.send_header("Content-Length", str(len(data))), self.end_headers()
                half = len(data) // 2
                try:
                    self.wfile.write(data[:half]), self.wfile.flush()
                    while file.name in outer.held:
                        time.sleep(.02)
                    self.wfile.write(data[half:])
                except OSError:
                    pass   # it was stopped: the launcher let go

            def log_message(self, *a):
                pass
        self.web = http.server.ThreadingHTTPServer(("127.0.0.1", 0), One)
        self.url = f"http://127.0.0.1:{self.web.server_port}"
        threading.Thread(target=self.web.serve_forever, daemon=True).start()

    def close(self):
        self.held.clear()
        self.web.shutdown()


class Launcher:
    """One start of it, in the folder `at`."""
    def __init__(self, at, program, env, args=()):
        self.at, self.n = at, 0
        self.talk = at / "talk"
        shutil.rmtree(self.talk, ignore_errors=True)
        self.talk.mkdir()
        self.log = at / "wd" / "mw3launcher.log"
        self.out = open(at / "out.txt", "ab")
        env = {**env, "MW3_LAUNCHER_PAGE_TEST": str(self.talk)}
        self.started = time.time()
        self.program = subprocess.Popen([str(program), "--write-dir", str(at / "wd"), "--window", "1280x720", "--nosound", "--hidden", *args],
                                        env=env, stdin=subprocess.DEVNULL, stdout=self.out, stderr=self.out)

    def test(self, what, rest="", secs=30):
        self.n += 1
        with open(self.talk / "do", "ab") as f:
            f.write(f"{what} {self.n} {rest}".rstrip().encode() + b"\n")
        said, mark = self.talk / "said", f"{self.n} "
        end = time.time() + secs
        while time.time() < end:
            if said.exists():
                for line in said.read_text("utf-8").splitlines():
                    if line.startswith(mark):
                        if line[len(mark):].startswith("threw"):
                            raise RuntimeError(f"{what} {rest}: {line}")
                        return line[len(mark):]
            if self.program.poll() is not None:
                raise RuntimeError(f"the launcher ended ({self.program.returncode}) at: {what} {rest}")
            time.sleep(.01)
        raise RuntimeError(f"no answer to: {what} {rest}")

    def eval(self, js):
        return json.loads(self.test("eval", js))

    def until(self, js, secs=30):
        """Waits until `js` is true on the page."""
        end = time.time() + secs
        while not self.eval(f"!!({js})"):
            if time.time() > end:
                raise RuntimeError(f"never true: {js}\n  " + json.dumps(self.eval("launcher.state"))[:1200])
            time.sleep(.05)

    def press(self, key, within="body"):
        """The button `key` (js/dom.js), once it can be pressed."""
        button = f"{within} button[data-key='{key}']:not([aria-disabled=true])"
        self.until(f"document.querySelector(\"{button}\")?.checkVisibility()")
        self.test("click", button)

    def pick(self, game="btx"):
        """Its cover, so that the banner is its."""
        self.press(game, "#list")
        self.until(f"launcher.state.store.picked === '{game}'")

    def answer(self, choice, question):
        """The question over the page, by one of its choices."""
        self.until("launcher.state.asking")
        self.test("ready-over")
        self.at_over()
        shown = self.eval("document.body.innerText")
        time.sleep(.5)   # its first 0.4 seconds don't count
        self.test("click", f"button[data-choice='{choice}']")
        self.at_page()
        return shown

    def at_over(self):
        self._plain("at over")

    def at_page(self):
        self._plain("at page")

    def _plain(self, line):
        with open(self.talk / "do", "ab") as f:
            f.write(line.encode() + b"\n")

    def ended(self, secs=20):
        code = self.program.wait(secs)
        self.out.close()
        if code:
            raise RuntimeError(f"the launcher ended with {code}")

    def quit(self):
        try:
            self.press("quit")
        except RuntimeError:   # it ended before it could say that it was pressed
            if self.program.poll() is None:
                raise
        self.ended()

    def kill(self):
        if self.program.poll() is None:
            self.program.kill(), self.program.wait()   # ours, started above
        self.out.close()

    def said(self, words):
        return words in self.log.read_text("utf-8", "replace")


class Place:
    """A launcher's whole world: its data folder, its games' folder, a catalog with one game, its releases."""
    def __init__(self, at, stand, installed=None):
        self.at, self.stand = at, stand
        for d in ("api", "games", "wd", "usual", "pref", "pmwd", "tmp", "rel", "home"):
            (at / d).mkdir()
        self.web = Server(at)
        (at / "games/rebuild-games.txt").write_text("# the launcher's games folder\n")
        for repo in ("mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re", "mechcommander-re", "launcher", "btx-re"):
            (at / f"api/{repo}.json").write_text("[]")
        for file in ("catalog.json", "catalog.json.sig", "sources.json"):
            shutil.copy(HERE / "run" / file, at)
        self.game = at / "games" / "Game X"
        if installed:
            self.game.mkdir()
            (self.game / "rebuild-game-folder.txt").write_text("game=btx\n")
            (self.game / "rebuild-game.txt").write_text(f"game=btx\ntag=btx-v{installed}\nfrom=github\n")
            shutil.copy(stand, self.game / f"btx{EXE}")
            (self.game / "status").write_text(json.dumps({**READY, "version": installed}))
        nowhere = "http://127.0.0.1:9/"
        keep = {k: os.environ[k] for k in ("PATH", "SystemRoot", "SYSTEMROOT", "WINDIR", "COMSPEC", "PATHEXT", "LANG", "ProgramData", "ProgramFiles", "NUMBER_OF_PROCESSORS") if k in os.environ}
        home = str(at / "home")
        self.env = {**keep, "HOME": home, "USERPROFILE": home, "APPDATA": home, "LOCALAPPDATA": home, "CFFIXED_USER_HOME": home, "XDG_CACHE_HOME": home, "XDG_CONFIG_HOME": home, "XDG_DATA_HOME": home,
                    "TMPDIR": str(at / "tmp"), "TMP": str(at / "tmp"), "TEMP": str(at / "tmp"), "SDL_VIDEO_DRIVER": "dummy", "SDL_AUDIO_DRIVER": "dummy",
                    "MW3_GAMES_API": self.web.url + "/api/{repo}.json", "MW3_GAMES_DIR": str(at / "games"), "MW3_CATALOG_URL": (at / "catalog.json").as_uri(),
                    "MW3_UPDATE_API": self.web.url + "/api/launcher.json", "MW3_USUAL_FOLDER": str(at / "usual"), "MW3_PREF_ROOT": str(at / "pref"), "MW3_PM_WRITE_DIR": str(at / "pmwd"),
                    "MW3_SOURCES_FILE": str(at / "sources.json"), "MW3_VULKAN_CHECK": "ok", "MW3_NO_IMPORT": "1", "MW3_DOWNLOAD_LOCAL_HTTP": "1", "MW3_COUNTS_TO": nowhere + "hit", "MW3_REPORT_TO": nowhere + "report",
                    **{f"MW3_{g}_BIN": "" for g in ("PM", "MW1", "MW1R", "CHI", "CHIRM")}}

    def release(self, version, pad=0):
        name = f"btx-v{version}-test.zip"
        with zipfile.ZipFile(self.at / "rel" / name, "w") as z:
            program = zipfile.ZipInfo(f"btx{EXE}")
            program.external_attr = 0o755 << 16
            program.create_system = 3
            z.writestr(program, self.stand.read_bytes())
            z.writestr("status", json.dumps({**READY, "version": version}))
            z.writestr("pad.bin", b"\0" * pad)
        data = (self.at / "rel" / name).read_bytes()
        (self.at / "rel/SHA256SUMS").write_text(f"{hashlib.sha256(data).hexdigest()}  {name}\n")
        (self.at / "api/btx-re.json").write_text(json.dumps([{"tag_name": f"btx-v{version}", "draft": False, "prerelease": False, "body": "x", "assets": [
            {"name": n, "size": s, "browser_download_url": f"{self.web.url}/rel/{n}"} for n, s in ((name, len(data)), ("SHA256SUMS", 10))]}]))
        return name

    def version(self):
        """What is on the disk: the installed game's own word for its version, None when it isn't there."""
        file = self.game / "status"
        return json.loads(file.read_text())["version"] if file.exists() and (self.game / f"btx{EXE}").exists() else None


GAME = "launcher.state.games.find(g => g.key === 'btx')"


def check(yes, words):
    if not yes:
        raise RuntimeError(words)


def test_start(p, start):
    """It comes up, shows its game, and QUIT ends it."""
    p.release("0.2.0")
    l = start()
    l.until(f"{GAME}?.status === 'available' && {GAME}.next.action === 'install'")
    l.pick()
    l.until("document.querySelector('#banner').innerText.includes('GAME X')")
    check(l.eval("launcher.state.launcher.version") != "", "no version")
    l.quit()
    check(l.said("its pages have come up (1)"), "the log doesn't say that the pages came up")
    check(not l.said("the page: "), "the page had an error: " + str([x for x in l.log.read_text().splitlines() if "the page: " in x]))


def test_install(p, start):
    """DOWNLOAD, the question where, its bar, and the game on the disk, ready."""
    held = p.release("0.2.0", pad=2 << 20)
    p.web.held.add(held)
    l = start()
    l.pick(), l.press("first")
    words = l.answer("yes", "where")
    check("Game X" in words, f"the question: {words}")
    l.until("launcher.state.jobs.some(j => j.status === 'working' && j.fraction > 0.2)")
    check(p.version() is None, "there before its download is over")
    p.web.held.clear()
    l.until(f"{GAME}.status === 'ready' && {GAME}.next.action === 'play'")
    check(p.version() == "0.2.0", f"on the disk: {p.version()}")
    check("tag=btx-v0.2.0" in (p.game / "rebuild-game.txt").read_text(), "its record")
    l.quit()


def test_press_to_action(p, start):
    """With nothing at work: a press reaches the launcher, and what it changed the page, at once."""
    p.release("0.2.0")
    l = start()
    l.pick()
    time.sleep(3)
    took = l.eval("(async () => { const all = []; for (let i = 0; i < 20; i++) { await new Promise(d => setTimeout(d, 150)); const t = performance.now(); "
                  "await launcher.ask('store_set', {key: 'x', value: i}); if (launcher.state.store.x !== i) return 'not there with its answer'; all.push(performance.now() - t); } return all.sort((a, b) => a - b); })()")
    check(isinstance(took, list), str(took))
    print(f"     from the press to its answer: half within {took[10]:.1f} ms, the slowest {took[-1]:.1f} ms")
    check(took[10] < 20, f"slow: {took}")
    l.quit()


def test_loaded_again(p, start):
    """A page loaded again has the whole state, also what changed while it was away or got lost on the way."""
    p.release("0.2.0")
    l = start()
    l.pick()
    l._plain("lose")
    l.eval("launcher.ask('setting_set', {key: launcher.state.settings[0].key, value: false}).then(a => a.ok)")
    l.eval("launcher.ask('store_set', {key: 'x', value: 1}).then(a => a.ok)")   # the next change shows that one is missing
    l.until("launcher.state.settings.some(s => !s.value)")
    before = l.eval("launcher.state")
    l.eval("setTimeout(() => location.reload(), 50), window.old = 1")
    l.until("!window.old && launcher.state && document.querySelector('#banner')")
    after = l.eval("launcher.state")
    check(before == after, "not the same: " + str([k for k in before if before[k] != after.get(k)]))
    l.quit()


TESTS = {k[5:]: v for k, v in list(globals().items()) if k.startswith("test_")}


def run(name, a):
    at = pathlib.Path(tempfile.mkdtemp(prefix=f"launcher-run-{name}-")).resolve()
    all_, p = [], None
    try:
        needs = TESTS[name].__annotations__
        p = Place(at, a.stand, installed=needs.get("p"))

        def start(*args, **env):
            all_.append(Launcher(at, a.launcher, {**p.env, **env}, args))
            all_[-1].test("ready")
            return all_[-1]
        TESTS[name](p, start)
        why = ""
    except Exception as e:
        why = f"{e}" + ("" if isinstance(e, RuntimeError) else "\n" + traceback.format_exc())
        log = at / "wd/mw3launcher.log"
        lines = (log if log.exists() else at / "out.txt").read_text("utf-8", "replace").splitlines()
        why += "\n    " + "\n    ".join([x for x in lines if "dbus" not in x and "api/" not in x and "No release" not in x and "not sent" not in x][-45:])
    for l in all_:
        l.kill()
    if p:
        p.web.close()
    if why and a.keep:
        print(f"kept: {at}")
    else:
        for _ in range(20):
            shutil.rmtree(at, ignore_errors=True)
            if not at.exists():
                break
            time.sleep(.2)   # Windows: until Chromium's last process has let go
    return why


def main():
    if sys.argv[1:] == ["--sign"]:
        return sign()
    ap = argparse.ArgumentParser()
    ap.add_argument("launcher", type=lambda s: pathlib.Path(s).resolve()), ap.add_argument("stand", type=lambda s: pathlib.Path(s).resolve())
    ap.add_argument("--only", type=lambda s: s.split(","), default=list(TESTS)), ap.add_argument("--keep", action="store_true")
    a = ap.parse_args()
    failed = 0
    for name in a.only:
        t = time.time()
        why = run(name, a)
        failed += bool(why)
        print(f"{'FAIL' if why else 'ok  '} {name} ({time.time() - t:.1f} s)" + (f": {why}" if why else ""), flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
