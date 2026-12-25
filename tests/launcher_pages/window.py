"""Drives the kit's launcher window (a test build, hidden) as the launcher does: the lines of the kit's
docs/launcher-window.md through a pair of sockets, and its `test` lines. Linux only."""
import json, os, pathlib, socket, subprocess, tempfile, time


class Window:
    def __init__(self, program, pages, art, size=(1280, 720), as_list=False):
        """as_list: the kit's windows from BT-258 on take a list of pages, those before it one folder."""
        self.data = tempfile.TemporaryDirectory(prefix="launcher-pages-", ignore_cleanup_errors=True)
        mine, its = socket.socketpair()
        env = {**os.environ, "HOME": self.data.name, "XDG_CACHE_HOME": self.data.name, "XDG_CONFIG_HOME": self.data.name}
        self.log = open(pathlib.Path(self.data.name) / "log.txt", "w+")
        self.program = subprocess.Popen([program, f"--launcher-link={its.fileno()}"], pass_fds=(its.fileno(),), env=env, stdin=subprocess.DEVNULL, stdout=self.log, stderr=self.log)
        its.close()
        self.link, self.rest = mine, b""
        self.errors, self.actions, self.answered = [], [], []
        self.answers = {}   # by action: what to answer, else a bare ok
        self.bare = {"ok": True}
        self.on_action = None
        self.n, self.opened, self.known = 0, False, {}
        self.say("hello 1 " + json.dumps({"pages": [{"at": str(pages), "sha256": ""}] if as_list else str(pages), "data": self.data.name + "/window", "title": "Test", "app_id": "test", "icon": "", "drop": "Let go",
                                          "width": size[0], "height": size[1], "hidden": True}))
        for name, file in art.items():
            self.say(f"picture {name} {json.dumps(str(file))}")

    def say(self, line):
        self.link.sendall(line.encode() + b"\n")

    def _lines(self, until):
        """Takes in what the window says until `until(line)` is true, or 20 s."""
        end = time.time() + 20
        while time.time() < end:
            while b"\n" in self.rest:
                line, self.rest = self.rest.split(b"\n", 1)
                line = line.decode()
                self._take(line)
                if until(line):
                    return line
            self.link.settimeout(max(.05, end - time.time()))
            try:
                more = self.link.recv(1 << 16)
            except socket.timeout:
                continue
            except ConnectionResetError:
                more = b""
            if not more:
                self.log.seek(0)
                raise RuntimeError(f"the window ended ({self.program.poll()}): {self.errors} {self.log.read()[-1500:]}")
            self.rest += more
        raise RuntimeError("the window didn't answer")

    def _take(self, line):
        what, _, rest = line.partition(" ")
        if what == "action":
            number, name, given = rest.split(" ", 2)
            given = json.loads(given)
            self.actions.append((name, given))
            answer = self.answers.get(name, self.bare)
            if self.on_action:
                self.on_action(name, given)
            self.say(f"answer {number} {json.dumps(answer)}")
        elif what in ("error", "failed") or (what == "log" and "page:" in rest and "Slow network is detected" not in rest):
            self.errors.append(line)
        elif what == "answered":
            self.answered.append(rest)

    def state(self, state):
        """The whole state; only the parts that changed are sent. The first one opens the page."""
        for part, value in state.items():
            if self.known.get(part) != value or not self.opened:
                self.say(f"state {part} {json.dumps(value)}")
        self.known = json.loads(json.dumps(state))
        if not self.opened:
            self.opened = True
            self.say("begin")
            self.test("ready")
        self.settle()

    def ask(self, question):
        """Asks over the page, and waits until the box is drawn."""
        self.say(f"ask {self.n + 1} {json.dumps(question)}")
        self.test("ready-over")

    def test(self, what, rest=""):
        self.n += 1
        mark = f"test {self.n} "
        self.say(f"test {what} {self.n} {rest}".rstrip())
        answer = self._lines(lambda l: l.startswith(mark))[len(mark):]
        if answer.startswith("threw"):
            raise RuntimeError(f"{what} {rest}: {answer}")
        return answer

    def eval(self, js):
        return json.loads(self.test("eval", " ".join(js.split("\n"))))

    def settle(self):
        """Two frames, then the fades that began: what was sent is drawn."""
        self.eval("new Promise(done => requestAnimationFrame(() => requestAnimationFrame(async () => {"
                  "await Promise.all(document.getAnimations().filter(a => a.effect.getComputedTiming().endTime !== Infinity).map(a => a.finished.catch(() => 0))); done(true); })))")

    def click(self, selector):
        self.test("click", selector)

    def key(self, name):
        self.test("key", name)

    def pad(self, name, held=False):
        self.say(f"input {name} {'true' if held else 'false'}")
        self.settle()

    def picture(self, file):
        if self.test("picture", str(file)) != "true":
            raise RuntimeError(f"no picture {file}")

    def close(self):
        try:
            self.say("close")
            self.link.shutdown(socket.SHUT_WR)
            self.program.wait(5)
        except (OSError, subprocess.TimeoutExpired):
            self.program.kill()   # ours: started above
            self.program.wait()
        self.link.close()
        self.log.close()
        self.data.cleanup()
