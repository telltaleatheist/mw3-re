"""The whole launcher on its web pages, hidden: each test starts the real program with stand-in games and a server of its
own, presses the page's buttons in its window (a test build's, REKIT_WINDOW_TEST) and looks at the files that come of it.
  run.py <mw3launcher> <launcher_stand> [--only TEST[,TEST]] [--keep]
  run.py --sign
RUN_VIDEO_DRIVER=cocoa (a Mac): SDL with its own application object, as a player's start has it; still no window.
RUN_SCREEN=:97 (Linux): the real window on that screen, an Xvfb's, never the player's; with RUN_VIDEO_DRIVER=x11 and
xdotool, import (ImageMagick) and zenity, test_shown has the real file window too.
MW3_VULKAN_CHECK=ok is set, for WSL has no Vulkan and the launcher's box about it would come before every screen; the ledger's
launcher tests need it there too.
Everything is in a folder that is removed; nothing of the player's is read or written. Windows, Mac and Linux."""
import argparse, contextlib, hashlib, http.server, json, os, pathlib, shutil, subprocess, sys, tempfile, threading, time, traceback, zipfile, zlib

EXE = ".exe" if os.name == "nt" else ""
HERE = pathlib.Path(__file__).resolve().parent
SCREEN = os.environ.get("RUN_SCREEN")   # ":97": a screen of the test's own, for test_shown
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


class Other:
    """A process that isn't a child of ours, as far as Launcher needs subprocess.Popen."""
    def __init__(self, pid):
        self.pid, self.returncode = pid, "it isn't ours to ask"

    def poll(self):
        if os.name == "nt":
            import ctypes
            k = ctypes.windll.kernel32
            h = k.OpenProcess(0x100000, False, self.pid)   # SYNCHRONIZE
            runs = bool(h) and k.WaitForSingleObject(h, 0) == 258
            k.CloseHandle(h)
            return None if runs else 0
        try:
            os.kill(self.pid, 0)
        except OSError:
            return 0

    def wait(self, secs=20):
        end = time.time() + secs
        while self.poll() is None:
            check(time.time() < end, "it doesn't end")
            time.sleep(.05)
        return 0

    def kill(self):
        os.kill(self.pid, 15)


def signature(data):
    """Ed25519 (RFC 8032) with the kit's test key 1, so that no openssl is needed."""
    q, order = 2**255 - 19, 2**252 + 27742317777372353535851937790883648493
    d = -121665 * pow(121666, -1, q) % q

    def add(a, b):
        t = d * a[0] * b[0] * a[1] * b[1]
        return (a[0] * b[1] + b[0] * a[1]) * pow(1 + t, -1, q) % q, (a[1] * b[1] + a[0] * b[0]) * pow(1 - t, -1, q) % q

    def times(n):
        at, p = (0, 1), (15112221349535400772501151409588531511454012693041857206046113283949847762202, 46316835694926478169428394003475163141307993866256225615783033603165251855960)
        while n:
            if n & 1:
                at = add(at, p)
            p, n = add(p, p), n >> 1
        return (at[1] | (at[0] & 1) << 255).to_bytes(32, "little")
    key = hashlib.sha512(bytes([1] * 32)).digest()
    a = int.from_bytes(key[:32], "little") & ((1 << 254) - 8) | 1 << 254
    number = lambda *parts: int.from_bytes(hashlib.sha512(b"".join(parts)).digest(), "little")
    r = number(key[32:], data)
    return times(r) + ((r + number(times(r), times(a), data) * a) % order).to_bytes(32, "little")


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
        self.program = subprocess.Popen([str(program), "--write-dir", str(at / "wd"), "--window", "1280x720", "--nosound", *([] if "DISPLAY" in env else ["--hidden"]), *args],
                                        env=env, stdin=subprocess.DEVNULL, stdout=self.out, stderr=self.out)

    def next(self, talk="talk", secs=40):
        """The one that this one started in its place, once this one has ended."""
        self.ended(secs)
        new = Launcher.__new__(Launcher)
        new.at, new.n, new.talk, new.log, new.out = self.at, self.n, self.at / talk, self.log, open(self.at / "out.txt", "ab")
        end = time.time() + secs
        while not (said := (new.talk / "pid").read_text() if (new.talk / "pid").exists() else "").endswith("\n") or int(said) == self.program.pid:
            check(time.time() < end, "no new one came")
            time.sleep(.05)
        new.program = Other(int(said))
        return new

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

    def drop(self, path):
        """Dragged over the window from elsewhere, and let go of there."""
        self.test("drag", str(path)), self.test("ready-over")
        self.at_over(), self.test("drop"), self.at_page()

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
        since = time.time()
        try:
            self.press("quit")
        except RuntimeError:   # it ended before it could say that it was pressed
            if self.program.poll() is None:
                raise
        self.ended()
        if (took := time.time() - since) > 2:
            print(f"     slow to quit: {took:.1f} s")

    def kill(self):
        if self.program.poll() is None:
            self.program.kill(), self.program.wait()   # ours, started above
        self.out.close()

    def said(self, words):
        return self.log.exists() and words in self.log.read_text("utf-8", "replace")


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
        keep = {k: os.environ[k] for k in ("PATH", "SystemRoot", "SYSTEMROOT", "WINDIR", "COMSPEC", "PATHEXT", "LANG", "ProgramData", "ProgramFiles", "NUMBER_OF_PROCESSORS", "DYLD_INSERT_LIBRARIES", "SDL_MAC_BACKGROUND_APP") if k in os.environ}
        home = str(at / "home")
        self.env = {**keep, "HOME": home, "USERPROFILE": home, "APPDATA": home, "LOCALAPPDATA": home, "CFFIXED_USER_HOME": home, "XDG_CACHE_HOME": home, "XDG_CONFIG_HOME": home, "XDG_DATA_HOME": home,
                    "TMPDIR": str(at / "tmp"), "TMP": str(at / "tmp"), "TEMP": str(at / "tmp"), "SDL_VIDEO_DRIVER": os.environ.get("RUN_VIDEO_DRIVER", "dummy"), "SDL_AUDIO_DRIVER": "dummy",
                    "MW3_GAMES_API": self.web.url + "/api/{repo}.json", "MW3_GAMES_DIR": str(at / "games"), "MW3_CATALOG_URL": (at / "catalog.json").as_uri(),
                    "MW3_UPDATE_API": self.web.url + "/api/launcher.json", "MW3_USUAL_FOLDER": str(at / "usual"), "MW3_PREF_ROOT": str(at / "pref"), "MW3_PM_WRITE_DIR": str(at / "pmwd"),
                    "MW3_SOURCES_FILE": str(at / "sources.json"), "MW3_VULKAN_CHECK": "ok", "MW3_NO_IMPORT": "1", "MW3_DOWNLOAD_LOCAL_HTTP": "1", "MW3_COUNTS_TO": nowhere + "hit", "MW3_REPORT_TO": nowhere + "report",
                    **({"DISPLAY": SCREEN} if SCREEN else {}),
                    **{f"SDL_{d}": "0" for d in ("JOYSTICK_HIDAPI", "JOYSTICK_RAWINPUT", "JOYSTICK_DIRECTINPUT", "JOYSTICK_WGI", "JOYSTICK_GAMEINPUT", "JOYSTICK_MFI", "JOYSTICK_IOKIT", "XINPUT_ENABLED")},  # never a real controller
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

    def newer_launcher(self):
        """Version 98 of the launcher: what comes in is this one again, as the system's package brings it."""
        name = "BattleTech-Launcher-98.1.0" + {"nt": "", "posix": "-x86_64.AppImage"}[os.name]
        env, talk = {}, self.at / "talk2"
        talk.mkdir()
        args = ["--write-dir", str(self.at / "wd"), "--window", "1280x720", "--nosound", "--hidden"]
        run = f"#!/bin/sh\nunset MW3_LAUNCHER_BOX MW3_UPDATE_TARGET\nexport MW3_LAUNCHER_PAGE_TEST='{talk}'\nexec '{self.launcher}' " + " ".join(f"'{a}'" for a in args) + "\n"
        if os.name == "nt":
            name = "BattleTech-Launcher-98.1.0-win64.zip"   # a copy with no uninstaller beside it counts as portable
            env["MW3_UPDATE_PORTABLE"] = str(self.at / "portable")
            (self.at / "rel/BattleTech-Launcher-Setup-98.1.0.exe").write_text("never started")   # without one it is no release for Windows
            (self.at / "portable").mkdir(), (self.at / "portable/mw3launcher.exe").write_text("old")
            with zipfile.ZipFile(self.at / "rel" / name, "w") as z:
                z.writestr("mw3launcher.exe", self.stand.read_bytes())
                z.writestr("start", "\n".join(["MW3_LAUNCHER_BOX=", "MW3_UPDATE_PORTABLE=", f"MW3_LAUNCHER_PAGE_TEST={talk}", str(self.launcher), *args]))
        elif sys.platform == "darwin":
            name = "BattleTech-Launcher-98.1.0-mac.dmg"
            env["MW3_UPDATE_TARGET"] = str(self.at / "Applications/MW3 Rebuild.app")
            for app, words in ((pathlib.Path(env["MW3_UPDATE_TARGET"]), "#!/bin/sh\n"), (self.at / "dmg/MW3 Rebuild.app", run)):
                (app / "Contents/MacOS").mkdir(parents=True)
                (app / "Contents/Info.plist").write_text("<plist/>\n")
                (app / "Contents/MacOS/mw3launcher").write_text(words), (app / "Contents/MacOS/mw3launcher").chmod(0o755)
            subprocess.run(["/usr/bin/hdiutil", "create", "-quiet", "-fs", "HFS+", "-volname", "MW3 Rebuild", "-srcfolder", self.at / "dmg", "-format", "UDZO", self.at / "rel" / name], check=True)
        else:
            env["MW3_UPDATE_TARGET"] = str(self.at / "BattleTech.AppImage")
            (self.at / "BattleTech.AppImage").write_text("#!/bin/sh\n"), (self.at / "rel" / name).write_text(run)
        data = (self.at / "rel" / name).read_bytes()
        sums = f"{hashlib.sha256(data).hexdigest()}  {name}\n".encode()
        (self.at / "rel/SHA256SUMS").write_bytes(sums), (self.at / "rel/SHA256SUMS.sig").write_text(signature(sums).hex() + "\n")
        (self.at / "api/launcher.json").write_text(json.dumps([{"tag_name": "v98.1.0", "draft": False, "prerelease": False, "body": "x", "assets": [
            {"name": n, "size": (self.at / "rel" / n).stat().st_size, "browser_download_url": f"{self.web.url}/rel/{n}"} for n in sorted(os.listdir(self.at / "rel"))]}]))
        return env

    def wait(self, true, words, secs=20):
        end = time.time() + secs
        while not true():
            check(time.time() < end, words)
            time.sleep(.05)

    def second(self, *args):
        """Another start on this data folder, to its end: what it ended with."""
        with open(self.at / "second.txt", "wb") as out:
            return subprocess.run([str(self.launcher), "--write-dir", str(self.at / "wd"), "--nosound", "--hidden", *args], env={k: v for k, v in self.env.items() if k != "DISPLAY"}, stdin=subprocess.DEVNULL, stdout=out, stderr=out, timeout=40).returncode

    @contextlib.contextmanager
    def held_window(self, state):
        """Another launcher's window lock, as core/locks.cpp takes it, with nobody behind it."""
        locks = self.at / "wd/locks"
        locks.mkdir()
        (locks / "window.txt").write_text(state)
        with open(locks / "window.lock", "a+b") as f:
            if os.name == "nt":
                import ctypes, msvcrt
                at = (ctypes.c_uint32 * 8)(*([0] * 8))
                at[5 if ctypes.sizeof(ctypes.c_void_p) == 8 else 3] = 0x40000000
                check(ctypes.windll.kernel32.LockFileEx(ctypes.c_void_p(msvcrt.get_osfhandle(f.fileno())), 3, 0, 1, 0, at), "not locked")
            else:
                import fcntl
                fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
            yield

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


def test_update(p: "0.1.0", start):
    """With automatic updates off UPDATE in its banner brings the new version, and the player's own files stay."""
    l = start()
    check(l.eval("launcher.ask('setting_set', {key: 'update_games_automatically', value: false}).then(a => a.ok)"), "the switch")
    l.quit()
    p.release("0.2.0")
    (p.at / "wd/mine.txt").write_text("a pilot")
    l = start(MW3_GAMES_AUTO_UPDATE="1")   # a check updates none by itself without it
    l.pick()
    l.until(f"{GAME}.update")
    time.sleep(1)
    check(p.version() == "0.1.0", "it was updated by itself")
    l.press("update", "#banner")
    l.until(f"{GAME}.installed.version === '0.2.0' && {GAME}.next.action === 'play'")
    check(p.version() == "0.2.0" and "tag=btx-v0.2.0" in (p.game / "rebuild-game.txt").read_text(), f"on the disk: {p.version()}")
    l.quit()
    check((p.at / "wd/mine.txt").read_text() == "a pilot", "the player's file")


def test_updates_by_itself(p: "0.1.0", start):
    """With automatic updates on, as it comes, nobody presses anything."""
    p.release("0.2.0")
    l = start(MW3_GAMES_AUTO_UPDATE="1")
    p.wait(lambda: p.version() == "0.2.0", "it wasn't updated")
    l.until(f"{GAME}.installed.version === '0.2.0' && {GAME}.next.action === 'play'")
    l.quit()


def test_uninstall(p, start):
    """UNINSTALL asks first: KEEP IT keeps the game, UNINSTALL takes what the launcher installed and nothing else."""
    p.release("0.1.0")
    other = p.at / "games/Another"
    other.mkdir(), (other / "save.txt").write_text("mine")
    l = start()
    l.pick(), l.press("first"), l.answer("yes", "where")
    l.until(f"{GAME}.next.action === 'play'")
    (p.game / "mine.txt").write_text("mine")
    l.press("gear", "#banner"), l.press("uninstall", "#game")
    words = l.answer("no", "uninstall")
    check("UNINSTALL GAME X?" in words, f"the question: {words}")
    l.until("!launcher.state.asking")
    check(p.version() == "0.1.0", "KEEP IT took it")
    l.press("uninstall", "#game"), l.answer("yes", "uninstall")
    l.until(f"!{GAME}.installed")
    left = sorted(os.listdir(p.game))
    check("mine.txt" in left and not {f"btx{EXE}", "status", "pad.bin", "rebuild-game.txt"} & set(left), f"left: {left}")
    check((other / "save.txt").read_text() == "mine" and (p.at / "games/rebuild-games.txt").exists(), "something beside it went")
    l.press("back", "#game")
    l.quit()


def test_files_found(p: "0.1.0", start):
    """A game whose files are missing: FIND THE GAME finds a copy, USE sets it up, and the game can be played."""
    ready_game(p, setup=1, describe={"done": True, "ok": True, "title": "Game X", "find_words": "Show us.", "pick_words": "a file"},
               search={"done": True, "ok": True, "path": str(p.at / "copy")}, look={"done": True, "ok": True, "words": "A copy."}, install={"done": True, "ok": True, "where": str(p.at / "copy"), "summary": "Game X is set up."})
    status = json.loads((p.game / "status").read_text())
    (p.game / "status").write_text(json.dumps({**status, "files": {"state": "missing"}}))
    l = start()
    l.pick(), l.press("gear", "#banner"), l.press("locate", "#game .files")
    l.until("launcher.state.finder?.words === 'Show us.'")
    l.press("search", "#find")
    l.until("launcher.state.asking")
    (p.game / "status").write_text(json.dumps(status))
    words = l.answer("yes", "use_files")
    check("copy" in words, f"the question: {words}")
    l.until(f"{GAME}.next.action === 'play'")
    asked = (p.game / "asked").read_text()
    check("--setup --search" in asked and "--setup --install" in asked, asked)
    l.press("back", "#game")
    l.quit()


def test_quit_during_install(p, start):
    """The window closed while a game comes: KEEP GOING goes on, QUIT AND STOP ends it with nothing half installed, and the next start can install."""
    held = p.release("0.2.0", pad=2 << 20)
    p.web.held.add(held)
    l = start()
    l.pick(), l.press("first"), l.answer("yes", "where")
    l.until("launcher.state.jobs.some(j => j.status === 'working' && j.fraction > 0.2)")
    # What is in, of how much, how fast and how long still; then nothing comes, so the last two aren't known.
    group = "launcher.state.groups[0]"
    l.until(f"{group}.bytes_a_second > 0 && {group}.seconds_left > 0")
    done, whole = l.eval(f"[{group}.bytes_done, {group}.bytes_all]")
    check(0 < done < whole and whole == (p.at / "rel" / held).stat().st_size, f"{done} of {whole} bytes")
    l.until(f"{group}.bytes_a_second === null && {group}.seconds_left === null && {group}.bytes_done === {done}")
    quit = "void launcher.ask('quit') || 1"   # as the window's own X: the screen of the work has no QUIT
    l.eval(quit)
    words = l.answer("no", "quit")
    check("QUIT NOW?" in words, f"the question: {words}")
    l.until("!launcher.state.asking && launcher.state.jobs.some(j => j.status === 'working')")
    l.eval(quit)
    try:
        l.answer("yes", "quit")
    except RuntimeError:   # it ended before it could say that it was pressed
        if l.program.poll() is None:
            raise
    l.ended()
    check(p.version() is None and not (p.game / f"btx{EXE}").exists(), "a half installed game")
    p.web.held.clear()
    l = start()
    l.pick(), l.press("first"), l.answer("yes", "where")
    l.until(f"{GAME}.next.action === 'play'")
    check(p.version() == "0.2.0", f"on the disk: {p.version()}")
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
    l.until("!window.old && window.launcher?.state && document.querySelector('#banner')")
    after = l.eval("launcher.state")
    check(before == after, "not the same: " + str([k for k in before if before[k] != after.get(k)]))
    l.quit()


def ready_game(p, **more):
    """The installed game, which serves what `more` answers."""
    (p.game / "status").write_text(json.dumps({**READY, "version": "0.1.0", **{k: 1 for k in more}}))
    for name, answer in more.items():
        (p.game / name).write_text(json.dumps(answer) + "\n")


def test_play_and_back(p: "0.1.0", start):
    """PLAY starts the game and the page rests; a second start brings it back; the game's end does too."""
    ready_game(p)
    l = start()
    l.pick(), l.press("first")
    p.wait(lambda: (p.game / "asked").exists() and "PLAY" in (p.game / "asked").read_text(), "the game wasn't started")
    p.wait(lambda: l.said("the page rests: a game runs"), "the page doesn't rest")
    check(p.second() == 0, "the second start")
    check(l.said("started again: this one comes to the front"), "the first wasn't asked")
    l.test("ready")
    l.until(f"{GAME}.running")
    (p.game / "stop").write_text("x")
    l.until(f"!{GAME}.running && {GAME}.next.action === 'play'")
    l.quit()


def test_keys(p: "0.1.0", start):
    """The keyboard set up for a game: its keys go to the launcher and into the game's file."""
    file = p.game / "controls.toml"
    ready_game(p, controls={"kit": 1, "controls": {"file": file.as_posix(), "entries": [{"id": "fire", "label": "Fire", "kind": "button"}, {"id": "jump", "label": "Jump", "kind": "button"}]}})
    l = start()
    l.eval("launcher.ask('controls_open', {game: 'btx'}).then(a => a.ok)")
    l.press("d0", "#controls")
    for key in ("A", "Left"):
        l.until("launcher.state.controls.setting_up?.words")
        l.test("key", key + " down"), l.test("key", key + " up")
        time.sleep(.4)
    p.wait(file.exists, "nothing written")
    text = file.read_text()
    check('"A"' in text and "Left" in text, text)
    l.press("back", "#controls")
    l.quit()


def test_controller(p, start):
    """A controller's button moves on the page, and the page says so with the controller's own words."""
    l = start()
    l.until("document.querySelector('#banner').innerText.length > 0")
    l._plain("front true"), l._plain("pad on")
    time.sleep(.5)
    was = l.eval("document.activeElement?.dataset?.key || ''")
    for b in (12, 14, 12):   # down, right, down
        l._plain(f"pad {b} down"), time.sleep(.1), l._plain(f"pad {b} up"), time.sleep(.15)
    l.until("launcher.state.input.using === 'pad'")
    now = l.eval("document.activeElement?.dataset?.key || ''")
    check(now and now != was, f"it didn't move: {was!r} {now!r}")
    l.quit()


def test_file_picked(p, start):
    """A game's own download picked in the file window: put in place."""
    name = p.release("0.3.0")
    l = start(MW3_LAUNCHER_PICKER=f"path:{p.at / 'rel' / name}")
    l.until(f"{GAME}?.status === 'available'")
    l.eval("void launcher.ask('install_file', {game: 'btx'}) || 1")
    l.answer("yes", "is this the one")
    l.until(f"{GAME}.status === 'ready'")
    check(p.version() == "0.3.0", f"on the disk: {p.version()}")
    l.quit()


def test_shown(p, start):
    """The real window and the system's real file window over it, on the screen RUN_SCREEN alone (an Xvfb's)."""
    x = {**p.env, "PATH": os.environ["PATH"]}

    def ask(*command):
        return subprocess.run(command, env=x, capture_output=True, text=True).stdout.split("\n")[0]
    file = p.at / "notes.zip"
    file.write_bytes(b"no game")
    l = start()
    p.wait(lambda: ask("xdotool", "search", "--onlyvisible", "--name", "BattleTech"), "no window")
    window = ask("xdotool", "search", "--onlyvisible", "--name", "BattleTech")
    l.eval("void launcher.ask('install_file', {game: 'mcg'}) || 1")
    l.until("launcher.state.picking_what === 'file'")
    p.wait(lambda: ask("xdotool", "search", "--onlyvisible", "--class", "zenity"), "no file window")
    files = ask("xdotool", "search", "--onlyvisible", "--class", "zenity")
    told = [c.read_bytes() for c in pathlib.Path("/proc").glob("[0-9]*/cmdline") if os.access(c, os.R_OK)]   # zenity 4 doesn't use it any more
    check(any(b"--file-selection" in c and f"--attach\0{int(window):#x}\0".encode() in c for c in told), "the file window wasn't told whose it is: " + str([c for c in told if b"file-selection" in c]))
    time.sleep(2), ask("xdotool", "windowfocus", files)
    if to := os.environ.get("RUN_PICTURES"):
        subprocess.run(["import", "-window", "root", f"{to}/file_window.png"], env=x)
    ask("xdotool", "type", str(file)), time.sleep(.5), ask("xdotool", "key", "Return")
    l.until("!launcher.state.picking")
    p.wait(lambda: l.said("the picker answered (a pick)"), "the pick didn't come back")
    if to:
        time.sleep(2), subprocess.run(["import", "-window", "root", f"{to}/after.png"], env=x)
    l.quit()


def test_dropped(p: "0.1.0", start):
    """A file let go of over the window goes to the game's files screen; elsewhere the page says where it belongs."""
    ready_game(p, setup=1, describe={"done": True, "ok": True, "title": "Game X", "find_words": "Show us.", "pick_words": "a file"}, look={"done": True, "ok": False, "summary": "Not here."})
    disc = p.at / "a disc"
    disc.mkdir()
    l = start()
    l.pick()
    l.drop(disc)
    l.until("launcher.state.messages.some(m => m.words.includes('GAME FILES'))")
    l.eval("void launcher.ask('files_open', {game: 'btx'}) || 1")
    l.until("launcher.state.finder")
    l.drop(disc)
    p.wait(lambda: sum("dropped: " in x and "nothing asked" not in x for x in l.log.read_text("utf-8").splitlines()) == 1, "it wasn't taken")
    l.press("back", "#find")
    l.quit()


def test_second_start(p, start):
    """What a second start was asked to play is handed over, and it ends."""
    l = start()
    since = time.time()
    check(p.second("--launcher-play") == 0, "the second start")
    check(time.time() - since < 5, "it took long")
    p.wait(lambda: l.said('mw3 asked for on the command line: {"ok":false'), "the game wasn't handed over")
    l.until("launcher.state.messages.length")
    l.quit()


def test_first_killed(p, start):
    """The first one gone without a word: the next one opens at once."""
    l = start()
    l.kill()
    start().quit()


def test_waits_for_the_old_one(p, start):
    """One that still ends (after an update) is waited for, longer than one that is only silent."""
    with p.held_window("ending"):
        l = start(ready=False)
        time.sleep(11)
        check(l.program.poll() is None, "it gave up")
    l.test("ready")
    l.quit()


def test_first_is_silent(p, start):
    """The first one hangs: the second says so and never ends unsaid."""
    with p.held_window("open"):
        check(p.second() == 3, "how it ended")
    check("is open already, but it doesn't answer" in (p.at / "second.txt").read_text("utf-8", "replace"), "it said nothing")
    check(not list((p.at / "wd/locks").glob("come-*")), "its wish is still there")


def test_new_version_opens(p, start):
    """UPDATE LAUNCHER: the new one opens once the old one has ended."""
    env = p.newer_launcher()
    l = start(**env)
    l.eval("launcher.ask('setting_set', {key: 'update_launcher_automatically', value: false}).then(a => a.ok)")
    l.until("launcher.state.launcher.update?.version === '98.1.0'")
    l.press("updates")
    new = l.next("talk2")
    try:
        new.test("ready")
        new.quit()
    finally:
        new.kill()


def test_box_update(p, start):
    """The window can't go on: UPDATE in the system's box puts the new launcher in with no window."""
    env = p.newer_launcher()
    l = start(MW3_LAUNCHER_BOX="update", **env)
    l._plain("fail graphics")
    new = l.next("talk2")
    try:
        new.test("ready")
        new.quit()
    finally:
        new.kill()


def test_box_again(p, start):
    """The last start ended while the window was opening: the box says so, and TRY AGAIN opens it."""
    (p.at / "wd/window").mkdir(), (p.at / "wd/window/window-opening").write_text("pages\n")
    l = start(ready=False, MW3_LAUNCHER_BOX="again")
    if sys.platform == "darwin":
        l = l.next()   # Chromium starts once in a process there: the launcher starts anew
    p.wait(lambda: l.said("(last_time): again") or l.said("have come up"), "no box")
    try:
        l.test("ready")
        l.quit()
    finally:
        l.kill()
    said = (p.at / "out.txt").read_text("utf-8", "replace") + l.log.read_text("utf-8", "replace")   # Windows: the log alone
    check("ended while its window was opening" in said, "the box didn't say why")


def test_box_quit(p, start):
    """No update can be had: the box says so and comes again. QUIT ends the launcher."""
    l = start(MW3_LAUNCHER_BOX="update,quit")
    l._plain("fail sandbox")
    l.ended()
    said = l.log.read_text("utf-8")
    check("The protection its pages run in" in said and "Couldn't check the launcher. Check your connection and try again. (quit)" in said, "not said")


def test_window_by_hand(p, start):
    """Windows: the window's program started by hand, or by a pin to it, starts the launcher in the folder above; with none there it says what it is."""
    window = next(p.launcher.parent.rglob("chromium-*/launcher-window.exe"))
    pack = p.at / "pack"
    there = pack / window.parent.name
    there.mkdir(parents=True)
    for f in ("launcher-window.exe", "launcher-window.dll", "libcef.dll", "chrome_elf.dll"):
        shutil.copy(window.parent / f, there)

    def by_hand(*args):
        with open(p.at / "by-hand.txt", "wb") as f:   # a file: a pipe would stay open as long as what it starts runs
            r = subprocess.run([str(there / window.name), *args], env=p.env, stdin=subprocess.DEVNULL, stdout=f, stderr=f, timeout=30)
        return r.returncode, (p.at / "by-hand.txt").read_text("utf-8", "replace")
    code, said = by_hand()
    check(code == 2 and "not a program of its own" in said, f"with no launcher there: {code} {said}")
    shutil.copy(p.stand, pack / p.launcher.name)
    code, said = by_hand("--url=x")
    check(code == 2 and not (pack / "asked").exists(), f"with words it doesn't know: {code} {said}")
    code, said = by_hand()
    end = time.time() + 10
    while not (pack / "asked").exists() and time.time() < end:
        time.sleep(.05)
    asked = (pack / "asked").read_text() if (pack / "asked").exists() else "nothing"
    (pack / "stop").write_text("")
    check(code == 0 and asked == "PLAY\n", f"the launcher wasn't started, alone: {code} {said} {asked}")   # the stand-in's word for no arguments


def with_banner(p, items, signed=True):
    """The place's list with these items of the launcher's banner."""
    text = json.dumps({**json.loads((HERE / "run/catalog.json").read_text()), "launcher": {"banner": items}}).encode()
    (p.at / "catalog.json").write_bytes(text)
    if signed:
        (p.at / "catalog.json.sig").write_text(signature(text).hex() + "\n")


def test_banner(p, start):
    """The signed list's banner items: words, a checked picture, a link that opens in the player's browser (a hidden
    launcher only says so), and what is put away stays away. Of a list nobody signed: nothing."""
    small = lambda color: b"\x89PNG\r\n\x1a\n" + b"".join(len(d).to_bytes(4, "big") + k + d + zlib.crc32(k + d).to_bytes(4, "big") for k, d in (
        (b"IHDR", bytes([0, 0, 0, 1, 0, 0, 0, 1, 8, 2, 0, 0, 0])), (b"IDAT", zlib.compress(b"\0" + color)), (b"IEND", b"")))
    (p.at / "art").mkdir()
    (p.at / "art/kites.png").write_bytes(small(b"abc")), (p.at / "art/other.png").write_bytes(small(b"xyz"))
    sum_ = hashlib.sha256(small(b"abc")).hexdigest()
    items = [{"key": "kites", "title": "Kites", "words": "One line.", "link": "https://example.invalid/kites", "pictures": [{"name": "small", "file": "kites.png", "sha256": sum_}]},
             {"key": "changed", "title": "Its picture isn't the list's", "pictures": [{"name": "small", "file": "other.png", "sha256": sum_}]},
             {"key": "plain", "title": "No https", "link": "http://example.invalid/plain"}]
    with_banner(p, items, signed=False)
    l = start()
    l.until("launcher.state.games.length > 0")
    check(l.eval("launcher.state.banner.items.length") == 0 and l.eval(f"!{GAME}"), "it took a list that isn't signed")
    check(not l.eval("document.querySelector('#strip').checkVisibility()"), "a strip with nothing in it")
    l.quit()
    with_banner(p, items)
    l = start()
    l.until("launcher.state.banner.items.length === 2")
    of = "launcher.state.banner.items[%d]"
    check(l.eval("launcher.state.banner.items.map(i => i.id).join()") == "kites,changed", "the item without https is there")
    check(l.eval(f"Object.keys({of % 1}.art).length") == 0, "a picture with a wrong sum is shown")
    check(not list((p.at / "wd").rglob("other.png")), "a picture with a wrong sum was kept")
    l.until("document.querySelector('#strip .pic').naturalWidth === 1")
    check(l.eval("(document.querySelector('#strip .news').click(), launcher.ask('open_link', {item: 'kites', link: 'web'}).then(a => a.error?.code))") == "no_press", "it opens with no press")
    check(not l.said("launcher: opens "), "it opened something by itself")
    l.until("[...document.querySelectorAll('#strip .news > .title, #strip .news > .text')].every(e => e.textContent === e.dataset.words && e.clientWidth > 20)")
    l.press("news", "#strip")
    p.wait(lambda: l.said("launcher: opens https://example.invalid/kites\n"), "it didn't open the link")
    l.press("hide", "#strip")
    l.until("document.querySelector('#strip .title')?.dataset.words.startsWith('Its picture')")
    l.quit()
    l = start()
    l.until("launcher.state.banner.items.map(i => i.hidden).join() === 'true,false'")
    l.press("hide", "#strip")
    l.until("!document.querySelector('#strip').checkVisibility()")
    l.quit()


ONLY = {"test_shown": bool(SCREEN), "test_window_by_hand": os.name == "nt"}
TESTS = {k[5:]: v for k, v in list(globals().items()) if k.startswith("test_") and ONLY.get(k, True)}


def run(name, a):
    at = pathlib.Path(tempfile.mkdtemp(prefix=f"launcher-run-{name}-")).resolve()
    all_, p = [], None
    try:
        needs = TESTS[name].__annotations__
        p = Place(at, a.stand, installed=needs.get("p"))

        p.launcher = a.launcher

        def start(*args, ready=True, **env):
            all_.append(Launcher(at, a.launcher, {**p.env, **env}, args))
            if ready:
                all_[-1].test("ready")
            return all_[-1]
        TESTS[name](p, start)
        why = ""
    except Exception as e:
        why = f"{e}" + ("" if isinstance(e, RuntimeError) else "\n" + traceback.format_exc())
        log = at / "wd/mw3launcher.log"
        lines = next((f for f in (log, at / "out.txt") if f.exists()), pathlib.Path(os.devnull)).read_text("utf-8", "replace").splitlines()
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
