"""An update of the launcher's pages from end to end, with nothing of it put out: the kit's pages.py on this repo's own
catalog/pages.json and games.json, folders in place of the site, GitHub and the mirror, and then the whole launcher, hidden,
on the list that pages.py wrote. Packed, checked, signed, published; shown at the launcher's next start; a bad one published
and taken back. The launcher's test key signs.
  rehearse_pages.py <mw3launcher> <launcher_stand> [--keep]
RUN_LAUNCHERS=<folder>: pages.py's check tries the packages' launchers in <folder>/<version>/<system>, as for a real one.
Without it a Mac tries this very launcher, and the other systems' checks are only noted down."""
import contextlib, io, json, os, pathlib, re, shutil, subprocess, sys, unittest.mock

from cryptography.hazmat.primitives import serialization

import new_pages, run
from new_pages import BAD, KEY, NAME, OWN, PAGES, for_launcher, number, pages
from run import HERE, check

REPO = HERE.parent.parent


class World:
    def __init__(self, p):
        self.p, self.repo, self.version = p, p.at / "repo", for_launcher()
        for d in ("repo/catalog", "repo/tools/package", "repo/assets/launcher", "out", "0", "1", "2", "launchers"):
            (p.at / d).mkdir(parents=True)
        for f in ("catalog/games.json", "catalog/pages.json", "tools/package/sign.py"):
            shutil.copy(REPO / f, self.repo / f)
        family = json.loads((REPO / "assets/launcher/family.json").read_text("utf-8"))
        family["sources"]["keys"] = [KEY.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw).hex()]
        (self.repo / "assets/launcher/family.json").write_text(json.dumps(family))
        (p.at / "key.pem").write_bytes(KEY.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
        self.addresses = json.loads((self.repo / "catalog/pages.json").read_text())["addresses"]   # the site's, GitHub's, the mirror's: 0, 1, 2
        self.launchers = pathlib.Path(os.environ.get("RUN_LAUNCHERS", p.at / "launchers"))
        if "RUN_LAUNCHERS" not in os.environ and sys.platform == "darwin":
            to = self.launchers / self.version / pages.this_system()
            to.mkdir(parents=True)
            subprocess.run(["cp", "-cR", str(p.launcher.parent.parent.parent), str(to / "MechWarrior 3.app")], check=True)
        sync = f'"{pathlib.Path(sys.executable).as_posix()}" -c "import shutil; shutil.copytree({(p.at / "1").as_posix()!r}, {(p.at / "2").as_posix()!r}, dirs_exist_ok=True)"'
        self.env = {"MW3_SIGNING_KEY": str(p.at / "key.pem"), "PAGES_SITE_DEST": str(p.at / "0"), "PAGES_MIRROR_SYNC": sync}
        p.env.update(MW3_PAGES_FETCH="1", MW3_CATALOG_START="late")   # as a player's start

    # ---- what stands in for GitHub and the network ----
    def gh(self, *a):
        doc = json.loads((self.repo / "catalog/pages.json").read_text())
        if a[:2] == ("release", "upload"):
            check(a[2] == doc["tag"] and a[-2:] == ("--repo", doc["repo"]), f"gh {a}")
            for f in a[3:-2]:
                shutil.copy(f, self.p.at / "1")
            return ""
        if a == ("api", f"repos/{doc['repo']}/releases/tags/{doc['tag']}"):
            return json.dumps({"prerelease": True, "draft": False, "immutable": False, "assets": [{"name": f.name} for f in (self.p.at / "1").iterdir()]})
        if "/git/ref/tags/" in a[1]:
            return json.dumps({"object": {"type": "commit", "sha": "first"}})
        check(a == ("api", f"repos/{doc['repo']}/commits/first"), f"gh {a}")
        return json.dumps({"parents": []})

    def place(self, url):
        """The folder that stands for an address of pages.json."""
        file = url.rsplit("/", 1)[1]
        return next(str(i) for i, a in enumerate(self.addresses) if a.replace("{file}", file) == url) + "/" + file

    def fetch(self, url):
        return (self.p.at / self.place(url)).read_bytes()

    # ---- the tool, as it is run for a real package ----
    def tool(self, *a, code=0):
        out = io.StringIO()
        with unittest.mock.patch.multiple(pages, gh=self.gh, fetch=self.fetch, WAIT_FOR_MIRROR=0), unittest.mock.patch.dict(os.environ, self.env), contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            got = pages.main(["--repo", str(self.repo), *map(str, a)])
        check(got == code, f"pages.py {a[0]}: {got}\n{out.getvalue()}")
        return out.getvalue()

    def folder(self, n, script=""):
        to = self.p.at / f"pages-{n}"
        shutil.copytree(OWN, to, ignore=shutil.ignore_patterns(".*"))
        about = json.loads((to / "page.json").read_text())
        (to / "page.json").write_text(json.dumps({**about, "pages": NAME, "number": n, "launcher": self.version}))
        (to / "js/number.js").write_text(f"window.number = {n}; {script}")
        index = (to / "index.html").read_text("utf-8")
        (to / "index.html").write_text(index.replace("</head>", '<script src="js/number.js"></script></head>'), "utf-8")
        return to

    def zip(self, n):
        return self.p.at / "out" / f"{NAME}-pages-{n}.zip"

    def checked(self, n):
        """Tried in the launchers where that can be done here; the other systems' checks are noted as if they had been."""
        here = pages.this_system()
        tried = (self.launchers / self.version / here).is_dir()
        if tried:
            check("good on" in self.tool("check", self.zip(n), "--launchers", self.launchers), "the check")
        at = pages.beside(self.zip(n))
        note = json.loads(at.read_text())
        for system in ("windows", "mac-arm64", "linux"):
            if not (tried and system == here):
                note["checks"].setdefault(system, {})[self.version] = "not tried here"
        at.write_text(json.dumps(note))
        print(f"     package {n}: " + (f"tried on {here}, the others noted" if tried else "no check tried here"))

    def publish(self, n):
        self.checked(n)
        self.tool("publish", self.zip(n), code=1)   # not signed yet
        self.tool("sign", self.zip(n))
        was = (self.repo / "catalog/games.json").read_bytes()
        self.tool("publish", self.zip(n), "--dry-run")
        check((self.repo / "catalog/games.json").read_bytes() == was and not (self.p.at / "0" / self.zip(n).name).exists(), "--dry-run put something out")
        self.tool("publish", self.zip(n))
        self.serve()

    def serve(self):
        """The list as pages.py wrote it, its addresses turned to the stand-ins, all others to nowhere."""
        text = (self.repo / "catalog/games.json").read_text("utf-8")
        for e in json.loads(text)["launcher"]["pages"]:
            for u in e["urls"]:
                text = text.replace(f'"{u}"', f'"{self.p.web.url}/{self.place(u)}"')
        text = re.sub(r"https://[^/\"\s]+", "https://example.invalid", text)
        (self.p.at / "catalog.json").write_text(text, "utf-8", newline="\n")
        (self.p.at / "catalog.json.sig").write_text(KEY.sign(text.encode()).hex() + "\n", newline="\n")

    def shown(self, start, now, waits=None):
        """A start that shows these pages, and fetches those for the next."""
        l = start()
        check(number(l) == now, f"it shows {number(l)}, not {now}")
        if waits:
            l.until(f"{PAGES}.waiting === {waits} && !{PAGES}.coming")
        l.quit()
        return l


def test_rehearsal(p, start):
    w = World(p)
    page = w.folder(13)
    w.tool("released", w.version, page / "page.json")

    w.tool("pack", w.folder(14), "--out", p.at / "out")
    w.publish(14)
    (p.at / "0" / w.zip(14).name).unlink()   # the site is down: GitHub's is taken
    w.shown(start, 0, waits=14)
    l = w.shown(start, 14)
    check(l.said(", pages 14"), "the log")

    w.tool("pack", w.folder(15), "--out", p.at / "out")
    w.publish(15)
    for i in "01":
        (p.at / i / w.zip(15).name).write_bytes(b"something else")   # the mirror's is taken
    w.shown(start, 14, waits=15)
    w.shown(start, 15)

    # A bad one that no check has seen, as one that fails only at a player's.
    w.tool("pack", w.folder(16, BAD), "--out", p.at / "out")
    if (w.launchers / w.version / pages.this_system()).is_dir():
        check("made to fail" in w.tool("check", w.zip(16), "--launchers", w.launchers, code=1), "the check lets a bad one through")
    at = pages.beside(w.zip(16))
    at.write_text(json.dumps({**json.loads(at.read_text()), "checks": {s: {w.version: "made up"} for s in ("windows", "mac-arm64", "linux")}}))
    w.tool("sign", w.zip(16)), w.tool("publish", w.zip(16)), w.serve()
    w.shown(start, 15, waits=16)
    l = w.shown(start, 15)
    check(l.said("passed over 16: "), "the log doesn't say that 16 was passed over")

    w.tool("take-back", 16, "--packages", p.at / "out", "--out", p.at / "out")
    w.publish(17)
    w.shown(start, 15, waits=17)
    l = w.shown(start, 15)   # 15's files under a newer number
    check(l.said(", pages 17"), "the log doesn't say 17")
    listed = [e["number"] for e in json.loads((w.repo / "catalog/games.json").read_text("utf-8"))["launcher"]["pages"]]
    check(listed == [17], f"the list has {listed}")


run.TESTS = {"rehearsal": test_rehearsal}
if __name__ == "__main__":
    sys.exit(run.main())
