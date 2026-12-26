#!/usr/bin/env python3
"""Every player's way to the web-page launcher, rehearsed: released launchers, unchanged, with games, settings and a save in
one player's folder, take v2.7.0, then the first web-page launcher whole, then the one after it by its small package.
docs/launcher.md, The way to 3.0.0 rehearsed, says what is checked, what stands in for what, and what no rehearsal shows.

  python3 -I tools/package/rehearse_the_way.py --old <folder> --first <folder> [--next <folder>] --stand <launcher_stand> --work <folder>
        [--kind appimage|portable|setup|app[,...]] [--from v2.3.0,v2.5.2,v2.7.0,button] [--live <folder>] [--offer <file>] [--notes <file>] [--not-started] [--keep]

  --old    <folder>/<tag>/ with each released launcher's files, SHA256SUMS and SHA256SUMS.sig (gh release download <tag> -D <folder>/<tag>)
  --first, --next   a release's finished files for this system, with what the build measured (small-*.json, next-*.json)
  --not-started   the first web-page launcher is put in place and never started (a notarized Mac app from a terminal)
  --offer  the first one's launcher-next.json as it is to be published ("offer": true); else one made from what the build measured
  --notes  the first one's release page
  --stand  the build's launcher_stand (extern/re-kit/launcher/tests/app/stand.cpp), the installed games' program
  --live   the lists as they are out today, kept there: fetched when the folder isn't there
  --work   a new folder; removed at the end but with --keep or after a failure

A run is hidden and silent, on one computer: everything the launchers ask for comes from a server here, by the real addresses.
The run fails when anything is asked for that isn't one of them. Needs openssl; Windows' Setups need Inno Setup."""
import argparse
import contextlib
import hashlib
import http.server
import json
import os
import pathlib
import re
import shutil
import ssl
import subprocess
import sys
import threading
import time
import traceback
import types
import urllib.parse
import urllib.request
import zipfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
KIT = ROOT / 'extern' / 're-kit'
sys.path[:0] = [str(HERE), str(ROOT / 'tests' / 'launcher_pages'), str(KIT / 'tools' / 'list'), str(KIT / 'tools' / 'package')]
from run import READY, signature  # noqa: E402  the kit's test key 1, and an installed game's word

TEST_KEY = '8a88e3dd7409f195fd52db2d3cba5d72ca6709bf1d94121bf3748801b40f6f5c'
WINDOWS, MAC = os.name == 'nt', sys.platform == 'darwin'
EXE = '.exe' if WINDOWS else ''
REPO, HUB = 'telltaleatheist/mw3-re', '/telltaleatheist/mw3-re/releases/download/'
STEP = 'v2.7.0'          # the last release with the old names: "latest" for good
NEEDS = {'windows': '10.0.17763', 'mac': '13.0', 'linux': '2.35'}
# The twins' stand-in AppIds, never a real one.
IDS = ('5EC0FFEE-B189-4000-8000-0000000000A1', '5EC0FFEE-B189-4000-8000-0000000000A2')
KINDS = {'appimage': ('linux.AppImage', '-x86_64.AppImage'), 'portable': ('windows.zip', '-win64.zip'),
         'setup': ('windows-setup.exe', '-win64.zip'), 'app': (None, '-mac.dmg')}
# What an update leaves in the data folder only while it is under way.
UNDER_WAY = ('launcher-staged.txt', 'staged-setup', 'launcher-download', 'launcher-update-failed.txt', 'launcher-reopen.txt', 'launcher-updated.txt')
QUIET = subprocess.CREATE_NO_WINDOW if WINDOWS else 0


class Failed(Exception):
    pass


def check(yes, words):
    if not yes:
        raise Failed(words)


def sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while b := f.read(1 << 20):
            h.update(b)
    return h.hexdigest()


def tree(folder, but=()):
    """{path: sum} of every file and link below it, less those whose first part is in `but`."""
    out, folder = {}, pathlib.Path(folder)
    for p in sorted(folder.rglob('*')):
        rel = p.relative_to(folder)
        if rel.parts[0] in but:
            continue
        if p.is_symlink():
            out[rel.as_posix()] = '-> ' + os.readlink(p)
        elif p.is_file():
            out[rel.as_posix()] = sha(p)
    return out


def differs(a, b, most=8):
    """What `b` has otherwise than `a`, in words; '' when they are the same."""
    said = [f'gone {k}' for k in a if k not in b] + [f'new {k}' for k in b if k not in a] + [f'other {k}' for k in a if k in b and a[k] != b[k]]
    return ', '.join(said[:most]) + (f' and {len(said) - most} more' if len(said) > most else '')


def remove(path):
    for _ in range(40):
        if path.is_dir() and not path.is_symlink():
            shutil.rmtree(path, ignore_errors=True)
        else:
            path.unlink(missing_ok=True)
        if not path.exists():
            return
        time.sleep(.25)  # Windows: until the last process has let go


# ---- what is out today, and what the web-page launcher adds to it ----

class Live:
    """The lists as they are out today, byte for byte, by address."""
    def __init__(self, at):
        self.at = at
        sources = json.loads((ROOT / 'assets/launcher/family.json').read_text('utf-8'))['sources']
        self.sources, self.files = sources, {}
        said = at / 'addresses.json'
        if not said.exists():
            at.mkdir(parents=True, exist_ok=True)
            first = sources['catalog'][0]
            urls = [first, first + '.sig']
            text = self.fetch(first).decode()
            for home in json.loads(text)['homes']:
                for repo in ['mw3-re'] + [g['repo'] for g in json.loads(text)['games']]:
                    urls.append(home['releases'].replace('{repo}', repo).replace('{count}', '40'))
            names = {}
            for n, u in enumerate(dict.fromkeys(urls)):
                try:
                    data = self.fetch(u)
                except urllib.error.HTTPError as e:
                    check(e.code == 404, f'{u}: {e}')
                    continue
                (at / f'{n}.dat').write_bytes(data)
                names[u] = f'{n}.dat'
            said.write_text(json.dumps(names, indent=1))
        for u, name in json.loads(said.read_text()).items():
            self.files[u] = (at / name).read_bytes()
        self.catalog = self.files[sources['catalog'][0]].decode()

    @staticmethod
    def fetch(url):
        with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'release-rehearsal'}), timeout=60) as r:
            return r.read()


class Pack:
    """A release's finished files in a folder of the rehearsal's own: every name a release needs is there, one of another
    system as a few bytes, and SHA256SUMS over them, signed by the test key unless the folder has a signed one."""
    def __init__(self, folder, at, instead=None):
        import catalog_latest
        names = {m[2]: p for p in sorted(folder.iterdir()) if (m := re.fullmatch(r'BattleTech-Launcher-(.+?)-((?:windows|linux|mac)[-.].+)', p.name))}
        check(names, f'{folder}: no web-page launcher in it')
        self.tag = re.fullmatch(r'BattleTech-Launcher-(.+?)-(?:windows|linux|mac)[-.].+', next(iter(names.values())).name)[1]
        check(re.fullmatch(r'v\d+\.\d+\.\d+', self.tag), f"{folder}: {self.tag} is no release's tag: no launcher would take it")
        self.version, self.at, self.notes = self.tag[1:], at / self.tag, 'What is new in it.'
        self.at.mkdir(parents=True)
        names.update(instead or {})
        self.own = {k: self.at / f'BattleTech-Launcher-{self.tag}-{k}' for k in names}
        for k, p in names.items():
            shutil.copyfile(p, self.own[k])
        self.small, self.needs = {}, dict(NEEDS)
        for f in sorted(folder.glob('*.json')):
            said = json.loads(f.read_text())
            self.needs.update(said.get('needs', {}))
            small = said['small']['files'] if 'small' in said else {k: v for k, v in said.items() if k in catalog_latest.NEXT_FILES}
            self.small.update({k: v for k, v in small.items() if k[:k.rindex('.')] + '.update' in names})
        for k in catalog_latest.NEXT_FILES:
            if k not in names:
                (self.at / f'BattleTech-Launcher-{self.tag}-{k}').write_text(f'not in this rehearsal: {k}\n')
        sums = folder / 'SHA256SUMS'
        if instead or not (folder / 'SHA256SUMS.sig').exists() or not set(catalog_latest.NEXT_FILES) <= names.keys():
            sums = self.at / 'SHA256SUMS'
            sums.write_text(''.join(f'{sha(p)}  {p.name}\n' for p in sorted(self.at.iterdir()) if p != sums), newline='\n')
            (self.at / 'SHA256SUMS.sig').write_text(signature(sums.read_bytes()).hex() + '\n', newline='\n')
        else:
            shutil.copyfile(sums, self.at / 'SHA256SUMS'), shutil.copyfile(folder / 'SHA256SUMS.sig', self.at / 'SHA256SUMS.sig')

    def release(self, host):
        return {'tag_name': self.tag, 'name': self.tag, 'body': self.notes, 'draft': False, 'prerelease': False, 'html_url': f'https://{host}/{REPO}/releases/tag/{self.tag}',
                'assets': [{'name': p.name, 'size': p.stat().st_size, 'browser_download_url': f'https://{host}{HUB}{self.tag}/{p.name}'} for p in sorted(self.at.iterdir())]}


def pages_release(host):
    """The standing prerelease of the pages' packages (the kit's docs/plan-launcher-pages.md), first in every list."""
    return {'tag_name': 'launcher-pages', 'name': 'The pages of the launcher', 'body': '', 'draft': False, 'prerelease': True, 'html_url': f'https://{host}/{REPO}/releases/tag/launcher-pages',
            'assets': [{'name': n, 'size': 700000, 'browser_download_url': f'https://{host}{HUB}launcher-pages/{n}'} for n in ('battletech-pages-1.zip', 'SHA256SUMS', 'SHA256SUMS.sig')]}


def with_next(live, pack, more, given=None):
    """The list out today with what the web-page launcher's release adds, as catalog_latest.py writes it."""
    import catalog_latest as c
    import settings
    c.use(settings.Settings(ROOT))
    text = live.catalog
    c.releases = lambda repo: [pack.release('github.com')]
    c.fetch = lambda url: (pack.at / url.rsplit('/', 1)[1]).read_bytes()
    if '"downloads"' not in text.split('"games"')[0]:
        for key, host in (('gh', 'github.com'), ('om', 'git.owenmorgan.com')):
            text, n = re.subn(r'(\{"key": "%s", "releases": "[^"]*")' % key, lambda m: f'{m[1]}, "downloads": "https://{host}/telltaleatheist/{{repo}}/releases/download/{{tag}}/{{name}}"', text)
            check(n == 1, f'the list has no home {key}')
    doc = json.loads(text)
    latest = doc['launcher']['latest']
    check(latest['tag'] == STEP, f"the list's latest is {latest['tag']}, not {STEP}")
    offer = {'offer': True, 'needs': pack.needs, **({'small': {'tag': pack.tag, 'files': pack.small}} if pack.small else {})}
    if given:  # the release's own launcher-next.json, read and checked as publishing does
        offer = c.read_offer(given / 'catalog/launcher-next.json')
        check(offer, 'the launcher-next.json given does not offer anything')
    text = c.set_launcher(text, latest, c.next_entry(offer, doc, latest, [TEST_KEY, *live.sources['keys']]))
    return re.sub(r'"revision": (\d+)', lambda m: f'"revision": {int(m[1]) + more}', text, count=1)


# ---- the server that stands for every address ----

class Server:
    def __init__(self, at, live, old):
        self.live, self.old, self.lists, self.packs = live, old, {}, []
        self.asked, self.outside, self.lock = [], [], threading.Lock()
        self.not_started, self.given, self.at = False, None, at
        self.step = {}   # a file of v2.7.0's that is another here: its Setup's twin
        openssl = shutil.which('openssl') or r'C:\Program Files\Git\usr\bin\openssl.exe'
        subprocess.run([openssl, 'req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '2', '-subj', '/CN=rehearsal', '-keyout', str(at / 'server.key'), '-out', str(at / 'server.pem')],
                       check=True, capture_output=True, creationflags=QUIET)
        outer = self

        class One(http.server.BaseHTTPRequestHandler):
            protocol_version = 'HTTP/1.1'

            def log_message(self, *a):
                pass

            def do_GET(self):
                host = self.headers.get('Host', '').split(':')[0]
                got = outer.answer(host, self.path)
                with outer.lock:
                    outer.asked.append(f'https://{host}{self.path}')
                    if got is None:
                        outer.outside.append(f'https://{host}{self.path}')
                if got is None or got == b'':
                    self.send_response(404 if got is None else 204), self.send_header('Content-Length', '0'), self.end_headers()
                    return
                size = len(got) if isinstance(got, bytes) else got.stat().st_size
                m = re.fullmatch(r'bytes=(\d+)-', self.headers.get('Range', ''))
                start = int(m[1]) if m and int(m[1]) < size else 0
                self.send_response(206 if m else 200)
                if m:
                    self.send_header('Content-Range', f'bytes {start}-{size - 1}/{size}')
                self.send_header('Content-Length', str(size - start)), self.end_headers()
                with contextlib.suppress(OSError):  # it was stopped: the launcher let go
                    if isinstance(got, bytes):
                        self.wfile.write(got[start:])
                    else:
                        with open(got, 'rb') as f:
                            f.seek(start)
                            shutil.copyfileobj(f, self.wfile, 1 << 20)
            do_POST = do_HEAD = do_GET

        class Web(http.server.ThreadingHTTPServer):
            def handle_error(self, request, client_address):
                pass
        self.web = Web(('127.0.0.1', 0), One)
        c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        c.load_cert_chain(at / 'server.pem', at / 'server.key')
        self.web.socket = c.wrap_socket(self.web.socket, server_side=True, do_handshake_on_connect=False)
        threading.Thread(target=self.web.serve_forever, daemon=True).start()

    def offer(self, *packs):
        """From now on the last of them is what the list offers, and all are out."""
        self.packs = packs
        text = with_next(self.live, packs[-1], 1000 + len(packs), self.given if len(packs) == 1 else None).encode()
        (self.at / f'catalog-{len(packs)}.json').write_bytes(text)  # what the launchers read, to look at
        self.lists = {}
        for u in self.live.sources['catalog']:
            self.lists[u], self.lists[u + '.sig'] = text, signature(text).hex().encode() + b'\n'

    def answer(self, host, path):
        """What an address of ours has: bytes, a file, b'' for one only told something; None for any other."""
        url, bare = f'https://{host}{path}', f'https://{host}{path}'.split('?')[0]
        if url in self.lists:
            return self.lists[url]
        for u, data in self.live.files.items():
            if u.split('?')[0] == bare and '/releases' in u:
                if bare.endswith(f'{REPO}/releases'):  # what is out today, after what the new ones add
                    page = 'github.com' if host == 'api.github.com' else host
                    more = [pages_release(page)] + [p.release(page) for p in reversed(self.packs)]
                    if self.step:  # the twin's size
                        out = json.loads(data)
                        for f in next(r for r in out if r['tag_name'] == STEP)['assets']:
                            f['size'] = self.step[f['name']].stat().st_size if f['name'] in self.step else f['size']
                        data = json.dumps(out).encode()
                    return b'[' + ''.join(json.dumps(r) + ',' for r in more).encode() + data.lstrip()[1:]
                return data
        if host in ('github.com', 'git.owenmorgan.com') and path.startswith(HUB):
            tag, _, name = urllib.parse.unquote(path[len(HUB):]).partition('/')
            if tag == STEP and name in self.step:
                return self.step[name]
            for at in [p.at for p in self.packs if p.tag == tag] + ([self.old / STEP] if tag == STEP else []):
                if name in os.listdir(at):
                    return at / name
        if bare in (json.loads(self.live.catalog)[k] for k in ('counts', 'report')):
            return b''
        for u in self.live.sources['catalog']:
            if bare.startswith(u.rsplit('/', 1)[0] + '/art/') and re.fullmatch(r'[\w.-]+', name := bare.rsplit('/', 1)[1]) and (ROOT / 'catalog/art' / name).is_file():
                return ROOT / 'catalog/art' / name
        return None


# ---- one player's folder, and the launcher in it ----

class Player:
    def __init__(self, at, kind, server, stand, updates=True):
        self.at, self.kind, self.server, self.n, self.said = at, kind, server, 0, []
        for d in ('home', 'wd/saves/pilots', 'games', 'usual', 'pref', 'pmwd', 'pins', 'tmp', 'app', 'logs'):
            (at / d).mkdir(parents=True)
        port = server.web.server_port
        rc = ['insecure', f'connect-to = "::127.0.0.1:{port}"'] + (['ssl-no-revoke'] if WINDOWS else [])
        for name in ('.curlrc', '_curlrc'):
            (at / 'home' / name).write_text('\n'.join(rc) + '\n')
        (at / 'sources.json').write_text(json.dumps({**server.live.sources, 'keys': [*server.live.sources['keys'], TEST_KEY]}))
        # what the player has: saves, changed settings, two games
        (at / 'wd/saves/pilots/one.plt').write_bytes(bytes(range(256)) * 9)
        (at / 'wd/saves/campaign.sav').write_bytes(b'a save\0' * 500)
        (at / 'wd/launcher-settings.json').write_text(json.dumps({'sums_seconds': 77, **({} if updates else {'update_launcher_automatically': 0})}) + '\n')
        (at / 'wd/mw3.cfg').write_text('joystick_deadzone=0.17\nmine=a line no launcher knows\n')
        self.cfg = (at / 'wd/mw3.cfg').read_text().splitlines()
        (at / 'games/rebuild-games.txt').write_text("# the launcher's games folder\n")
        self.games = {}
        for g in json.loads(server.live.catalog)['games']:
            if g['key'] in ('mw1r', 'chr'):
                to, tag = at / 'games' / g['name'], g['latest']['tag']
                to.mkdir()
                (to / 'rebuild-game-folder.txt').write_text(f'game={g["key"]}\n')
                (to / 'rebuild-game.txt').write_text(f'game={g["key"]}\ntag={tag}\nfrom=github\n')
                shutil.copy(stand, to / (g['program'] + EXE)), (to / (g['program'] + EXE)).chmod(0o755)
                (to / 'status').write_text(json.dumps({**READY, 'game': g['key'], 'version': tag[len(g['tag_prefix']):]}))
                (to / 'save.dat').write_bytes(g['key'].encode() * 700)
                self.games[g['key']] = tag
        check(len(self.games) == 2, "the list lacks the rehearsal's two games")
        self.mine, self.portable, self.before, self.dropped, self.answers = self.files(), None, {}, {}, set()
        home, keep = str(at / 'home'), ('PATH', 'SystemRoot', 'SYSTEMROOT', 'WINDIR', 'COMSPEC', 'PATHEXT', 'ProgramData', 'ProgramFiles', 'NUMBER_OF_PROCESSORS')
        self.env = {**{k: os.environ[k] for k in keep if k in os.environ}, 'LANG': 'en_US.UTF-8' if MAC else 'C.UTF-8',
                    **{k: home for k in ('HOME', 'USERPROFILE', 'APPDATA', 'LOCALAPPDATA', 'CFFIXED_USER_HOME', 'CURL_HOME', 'XDG_CACHE_HOME', 'XDG_CONFIG_HOME', 'XDG_DATA_HOME')},
                    **{k: str(at / 'tmp') for k in ('TMPDIR', 'TMP', 'TEMP')}, 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy', 'REKIT_OWN_TRAFFIC': '1',
                    **{f'SDL_{d}': '0' for d in ('JOYSTICK_HIDAPI', 'JOYSTICK_RAWINPUT', 'JOYSTICK_DIRECTINPUT', 'JOYSTICK_WGI', 'JOYSTICK_GAMEINPUT', 'JOYSTICK_MFI', 'JOYSTICK_IOKIT', 'XINPUT_ENABLED', 'HIDAPI_UDEV')},
                    'SDL_JOYSTICK_DISABLE_UDEV': '1', 'SDL_MAC_BACKGROUND_APP': '1', 'MW3_VULKAN_CHECK': 'ok', 'MW3_NO_IMPORT': '1', 'MW3_LIVE_CHECK': '1', 'MW3_SOURCES_FILE': str(at / 'sources.json'), 'MW3_GAMES_DIR': str(at / 'games'),
                    'MW3_USUAL_FOLDER': str(at / 'usual' / 'MechWarrior 3'), 'MW3_PREF_ROOT': str(at / 'pref'), 'MW3_PM_WRITE_DIR': str(at / 'pmwd'), 'MW3_PINS_DIR': str(at / 'pins'),
                    'MW3_LAUNCHER_APP_ID': IDS[0], **({} if server.not_started else {'MW3_UPDATE_STAGE': '1'}), 'MW3_LAUNCHER_PAGE_TEST': str(at / 'talk')}

        # A Setup without a window, into this folder, and without /RELAUNCH: the launcher is started again by the rehearsal.
        self.silent = ['/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/CURRENTUSER', f'/DIR={at / "app" / "BattleTech"}']
        if kind == 'setup':
            self.env['MW3_UPDATE_SETUP_ARGS'] = '\n'.join(self.silent)

    # ---- what is the player's ----
    def files(self):
        got = {f'saves/{k}': v for k, v in tree(self.at / 'wd/saves').items()}
        got['launcher-settings.json'] = sha(self.at / 'wd/launcher-settings.json') if (self.at / 'wd/launcher-settings.json').exists() else 'gone'
        return {**got, **{f'games/{k}': v for k, v in tree(self.at / 'games').items() if not k.endswith('/asked')}}

    def kept(self):
        d = differs(self.mine, self.files())
        check(not d, f"the player's files: {d}")
        lines = (self.at / 'wd/mw3.cfg').read_text().splitlines()
        check(all(l in lines for l in self.cfg), f"a line of the player's mw3.cfg went: {lines}")

    # ---- the launcher ----
    @property
    def program(self):
        a = self.at / 'app'
        if self.kind == 'app':
            return next(a.glob('*.app')) / 'Contents/MacOS/mw3launcher'
        return a / 'BattleTech.AppImage' if self.kind == 'appimage' else a / 'BattleTech' / 'mw3launcher.exe'

    def version(self):
        r = subprocess.run([str(self.program), '--version'], env=self.env, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=120, creationflags=QUIET)
        m = re.search(r' v?(\d+\.\d+\.\d+\S*)\s*$', r.stdout.splitlines()[0] if r.stdout else '')
        check(m, f'--version says {r.stdout!r} {r.stderr[-300:]!r}')
        return m[1]

    def running(self):
        """The ids of what runs from this player's folder: the launcher, its Chromium, a Setup."""
        me, at = os.getpid(), str(self.at)
        if WINDOWS:
            q = "Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -and $_.ExecutablePath.StartsWith('%s', 'OrdinalIgnoreCase') } | ForEach-Object { $_.ProcessId }" % at.replace("'", "''")
            return [int(n) for n in subprocess.run(['powershell', '-NoProfile', '-Command', q], capture_output=True, text=True, creationflags=QUIET).stdout.split()]
        if MAC:
            out = subprocess.run(['ps', '-axo', 'pid=,command='], capture_output=True, text=True).stdout
            return [int(l.split()[0]) for l in out.splitlines() if at + '/' in l and int(l.split()[0]) != me]
        got = []
        for p in pathlib.Path('/proc').glob('[0-9]*'):
            with contextlib.suppress(OSError):
                if f'HOME={at}/home'.encode() in (p / 'environ').read_bytes().split(b'\0'):
                    got.append(int(p.name))
        return got

    def log(self):
        got = [self.at / 'out.txt', *sorted((self.at / 'wd').glob('*launcher*.log'))]
        return '\n'.join(f.read_text('utf-8', 'replace') for f in got if f.exists())

    def talk(self, *lines, rest=.5):
        for l in lines:
            with open(self.at / 'talk/do', 'ab') as f:
                f.write(l.encode() + b'\n')
            time.sleep(rest)

    def start(self, wait=None, press=None, secs=150, **env):
        """One start of it, to its end: a launcher of before ends by itself, one with pages once they are up, `wait` is said
        and it is closed as a player does. Its whole log."""
        self.n += 1
        remove(self.at / 'talk')
        (self.at / 'talk').mkdir(), (self.at / 'talk/do').touch(), (self.at / 'out.txt').write_bytes(b'')
        old = env.pop('old', False)
        env = {**self.env, 'MW3_LAUNCHER_FRAMES': '300', 'MW3_LAUNCHER_FRAMES_HOLD': 'checks' if old else 'checks,background', **env}
        env = {k: v for k, v in env.items() if v is not None}
        with open(self.at / 'out.txt', 'ab') as out:
            p = subprocess.Popen([str(self.program), '--write-dir', str(self.at / 'wd'), '--window', '640x480', '--nosound', '--hidden'], cwd=self.program.parent,
                                 env=env, stdin=subprocess.DEVNULL, stdout=out, stderr=out, creationflags=QUIET)
        end, up, closed = time.time() + secs, None, 0
        while p.poll() is None or self.running():
            check(time.time() < end, f'start {self.n}: still there after {secs} s\n' + self.log()[-3000:])
            text = self.log()
            up = up or ('its pages have come up' in text and time.time())
            if up and time.time() - up > 3 and (not wait or re.search(wait, text)):
                if press:
                    self.talk('front true', 'pad on'), press(), self.settle(r'update: .*(starts again|is installing|Setup is running)', 60)
                    press = None
                elif closed < 3:
                    closed += 1
                    self.talk('front true', 'pad on', 'pad 1 down', 'pad 1 up', 'pad 0 down', 'pad 0 up', rest=.6)
                    time.sleep(3)
            time.sleep(.3)
            if self.kind == 'setup' and p.poll() is not None:
                time.sleep(2)  # a Setup that waited for its end
        text = self.log()
        check(p.returncode == 0, f'start {self.n}: it ended with {p.returncode}\n{text[-3000:]}')
        to = self.at / 'logs' / str(self.n)
        to.mkdir()
        for f in [self.at / 'out.txt', *(self.at / 'wd').glob('*launcher*.log')]:
            shutil.move(str(f), to / f.name)
        self.asked(text)
        if old:  # an answer it was reading as it ended: no launcher clears them
            self.answers |= {n for n in os.listdir(self.at / 'tmp') if re.fullmatch(r'mw3-update-\d+-\d+\.json', n)}
        return text

    def settle(self, words, secs):
        end = time.time() + secs
        while not re.search(words, self.log()) and time.time() < end:
            time.sleep(.3)

    def asked(self, text):
        """Anything the player would have had to answer: a box, a question over the page, an older launcher's other screen."""
        boxes = re.findall(r'launcher: box: (.*)', text)
        over = [f'{q}: {a}' for q, a in re.findall(r'launcher: page: ([\w-]+): ([\w-]+)$', text, re.M) if q != 'quit']
        screens = [s for s in re.findall(r'launcher: screen ([\w ]+):', text) if s not in ('main', 'work', 'update')]
        self.said += [f'start {self.n}: {x}' for x in boxes + over + screens]
        check(not boxes + over + screens, f'start {self.n}: the player is asked: {boxes + over + screens}')
        check('launcher: the page: ' not in text, f'start {self.n}: the page had an error: ' + str(re.findall(r'launcher: the page: .*', text)[:3]))

    def an_hour_later(self):
        """A download in the temp folder is cleared at the first start an hour after it."""
        for f in (self.at / 'tmp').rglob('*'):
            os.utime(f, (time.time() - 7200,) * 2)

    def lists_games(self, text):
        for key, tag in self.games.items():
            check(f'games: {key}: installed {tag} ' in text and f'games: {key}: status ready' in text, f'{key} is not listed as installed and ready:\n' + '\n'.join(re.findall(rf'.*games: {key}: .*', text)))

    def clean(self, want):
        """Nothing of the version before is left, in its folder, beside it, in the data folder or in the temp folder."""
        a = self.at / 'app'
        if self.kind == 'appimage':
            check(sha(self.program) == sha(want), "it isn't the release's file, byte for byte")
        else:
            at = self.program.parents[1] if self.kind == 'app' else self.program.parent
            mark = at / 'portable.txt'  # what makes a copy a portable one: the player's, never an update's
            check((sha(mark) if mark.exists() else None) == self.portable, 'its portable.txt went, came or changed')
            now, new = tree(at, but=('user-data', 'portable.txt')), tree(want, but=('portable.txt',))
            # An old launcher's update on Windows keeps the files a newer release has dropped: named, not a failure.
            self.dropped = {k: v for k, v in now.items() if k not in new and self.before.get(k) == v} if self.kind in ('portable', 'setup') else {}
            d = differs(new, {k: v for k, v in now.items() if k not in self.dropped and not re.fullmatch(r'unins\d+\.(exe|dat|msg)', k)})
            check(not d, f"its folder isn't the release's: {d}")
        check(len(os.listdir(a)) == 1, f'beside it: {os.listdir(a)}')
        left = [n for n in UNDER_WAY if (self.at / 'wd' / n).exists()]
        check(not left, f'left in the data folder: {left}')
        left = sorted(set(os.listdir(self.at / 'tmp')) - self.answers - {n for n in os.listdir(self.at / 'tmp') if re.fullmatch(r'Setup Log .*\.txt', n)})  # Inno's own logs stay
        check(not left, f'left in the temp folder: {left}')


# ---- the ways ----

class Way:
    """One player's way, link by link."""
    def __init__(self, a, name, kind, server, first, then, wants):
        self.a, self.name, self.kind, self.first, self.then, self.wants, self.server = a, name, kind, first, then, wants, server
        self.tag = STEP if name == 'button' else name
        # After UPDATE no launcher is started by another: it would have a window. A Setup starts none here (no /RELAUNCH), and
        # needs the launcher closed, as a player's closes.
        self.stays = {} if kind == 'setup' else {'MW3_UPDATE_NO_RESTART': '1'}
        server.offer(first)
        self.p = Player(a.work / f'{kind}-{name}', kind, server, a.stand, updates=name != 'button')

    def link(self, words, do):
        t = time.time()
        try:
            do()
        finally:
            check(not self.server.outside, f'asked for outside the stand-ins: {sorted(set(self.server.outside))}')
        print(f'ok    {self.kind}, {self.name}: {words} ({time.time() - t:.0f} s)', flush=True)
        if self.kind == 'app':
            print(f'      the app in place has {self.signature()}', flush=True)
        if self.p.answers and words.startswith('it finds'):
            print(f'      {self.tag} left {len(self.p.answers)} small files in the temp folder, answers it was reading as it ended')
        if self.p.dropped:
            print(f'      still there from {self.tag}, and in no newer release: {", ".join(self.p.dropped)}', flush=True)

    def arrived(self, version, text, want):
        p = self.p
        check(p.version() == version, f'it is {p.version()}, not {version}')
        check('its pages have come up' in text or version == STEP[1:], 'its pages did not come up')
        p.lists_games(text), p.kept(), p.clean(want)

    def install(self):
        p, f = self.p, self.wants[self.tag]
        if self.kind == 'appimage':
            shutil.copyfile(f, p.program), p.program.chmod(0o755)
        elif self.kind == 'app':
            subprocess.run(['ditto', str(f.parent), str(p.at / 'app' / f.parent.name)], check=True)
            self.adhoc()
        elif self.kind == 'portable':
            shutil.copytree(f, p.at / 'app/BattleTech')
            p.before = tree(f) if self.tag != STEP else {}
            p.portable = sha(f / 'portable.txt') if (f / 'portable.txt').exists() else None
        else:
            self.setup(self.a.twins[self.tag])
            p.before = tree(f) if self.tag != STEP else {}
        text = p.start(old=self.tag != STEP, MW3_UPDATE_STAGE=None)
        check(p.version() == self.tag[1:], f'it is {p.version()}')
        p.lists_games(text), p.kept()

    def adhoc(self):
        """macOS lets nothing a terminal started change a notarized app: the program stays, its signature is replaced."""
        subprocess.run(['codesign', '--force', '--sign', '-', str(next((self.p.at / 'app').glob('*.app')))], check=True, capture_output=True)

    def signature(self):
        said = subprocess.run(['codesign', '-dv', str(next((self.p.at / 'app').glob('*.app')))], capture_output=True, text=True).stderr
        return 'an ad hoc signature' if 'Signature=adhoc' in said else 'its Developer ID signature' if 'TeamIdentifier=' in said else 'no signature'

    def setup(self, file):
        p = self.p
        r = subprocess.run([str(file), *p.silent], env=p.env, creationflags=QUIET, timeout=300)
        check(r.returncode == 0, f'the Setup ended with {r.returncode}')

    def by_button(self, old):
        """UPDATE pressed in an SDL launcher, which then stays open (a check's launcher starts no other one)."""
        env = {'MW3_LAUNCHER_UPDATE_GO': '1', **self.stays}
        if old == 'v2.3.0':
            env['MW3_LAUNCHER_PRESS'] = 'CHECK FOR UPDATES'
        return self.p.start(old=old != STEP, **env)

    def to_step(self):
        text = self.by_button(self.tag)
        check(f'{STEP[1:]} is out' in text or f'UPDATE AVAILABLE {STEP[1:]}' in text, 'it is not offered ' + STEP)
        check(self.first.tag not in text and self.first.version not in text and 'launcher-pages' not in text, 'it speaks of what it must not know')
        check(self.p.version() == STEP[1:], f'it is {self.p.version()} after UPDATE\n{text[-2500:]}')
        self.server_said(STEP, 1)

    def in_place(self):
        p = self.p
        if self.kind == 'app':
            self.adhoc()   # an old launcher's update brought the notarized one
        text = self.by_button(STEP)
        check(re.search(r'update: Installed\.', text), 'not put in place:\n' + '\n'.join(re.findall(r'.*update: .*', text)[-12:]))
        note = p.at / 'wd/launcher-updated.txt'
        check(note.exists(), 'no note for the new one of what it was updated from')
        note.unlink(), p.an_hour_later()   # both are its first start's to clear, and it has none here
        for f in (p.at / 'tmp').glob('MW3-Rebuild-update'):
            remove(f)
        p.kept(), p.clean(self.wants[self.first.tag])

    def to_first(self):
        if self.name == 'button':
            text = self.p.start()
            check('is off)' in text and self.p.version() == STEP[1:], 'it updated itself with the setting off')
            self.by_button(STEP)
        else:
            text = self.p.start()
            check(re.search(rf'update: {re.escape(self.first.tag)} staged', text), 'not staged:\n' + '\n'.join(re.findall(r'.*update.*', text)))
        text = self.p.start()
        self.p.an_hour_later()
        text = self.p.start()   # the start after: what an update leaves is cleaned up
        self.arrived(self.first.version, text, self.wants[self.first.tag])

    def to_next(self):
        self.server.offer(self.first, self.then)
        self.server.asked.clear()
        if self.name == 'button':
            text = self.p.start(wait=r'update: not staged')
            check('is off)' in text and self.p.version() == self.first.version, 'it updated itself with the setting off')
            self.p.start(wait=r'update: not staged', press=self.press_update, **self.stays)
        else:
            self.p.start(wait=rf'update: (not staged|{re.escape(self.then.tag)} staged)')
        self.p.start(), self.p.an_hour_later()
        text = self.p.start()
        self.arrived(self.then.version, text, self.wants[self.then.tag])
        got = [u.rsplit('/', 1)[1] for u in self.server.asked if f'{HUB}{self.then.tag}/' in u and not u.endswith(('SHA256SUMS', '.sig'))]
        check(got and all(n.endswith('.update') for n in got), f'not by its small package: {got}')

    def uninstall(self):
        for f in self.p.program.parent.glob('unins*.exe'):
            subprocess.run([str(f), '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART'], env=self.p.env, creationflags=QUIET, timeout=120)
        end = time.time() + 30
        while list(self.p.program.parent.glob('unins*.exe')) and time.time() < end:
            time.sleep(.5)

    def press_update(self):
        """The launcher's own UPDATE on its page, by controller: up to the top bar's gear, right to UPDATE LAUNCHER, A."""
        for button in 11, 14, 0:
            self.p.talk(f'pad {button} down', rest=.09), self.p.talk(f'pad {button} up', rest=.7)

    def server_said(self, tag, least):
        check(sum(f'{HUB}{tag}/' in u for u in self.server.asked) >= least, f'nothing of {tag} was asked for')

    def go(self):
        self.link(f'{self.tag} with two games, settings and saves starts', self.install)
        if self.tag != STEP:
            self.link(f'it finds {STEP} past the new releases, and UPDATE brings it', self.to_step)
        if self.a.not_started:
            self.link(f'{STEP} puts {self.first.tag} in place whole, by UPDATE; not started', self.in_place)
        else:
            self.link(f'{STEP} takes {self.first.tag} whole' + (', by the button alone' if self.name == 'button' else ' by itself'), self.to_first)
        if self.then and not self.a.not_started:
            self.link(f'{self.first.tag}, then {self.then.tag}' + ' by its small package' + (', by the button alone' if self.name == 'button' else ''), self.to_next)


def unpacked(kind, file, to):
    """What a release's file holds, to compare an updated launcher with."""
    if kind == 'appimage':
        return file
    to.mkdir(parents=True)
    if kind == 'app':
        mnt = to / 'mnt'
        mnt.mkdir()
        subprocess.run(['hdiutil', 'attach', '-quiet', '-nobrowse', '-readonly', '-noautoopen', '-mountpoint', str(mnt), str(file)], check=True)
        try:
            app = next(mnt.glob('*.app'))
            subprocess.run(['ditto', str(app), str(to / app.name)], check=True)
        finally:
            subprocess.run(['hdiutil', 'detach', '-quiet', str(mnt)])
        return to / app.name / 'Contents'
    with zipfile.ZipFile(file) as z:
        z.extractall(to)
    return next(to.iterdir())


def powershell(*args):
    r = subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', str(HERE / 'rehearse_twins.ps1'), *map(str, args)], capture_output=True, text=True, creationflags=QUIET)
    check(r.returncode == 0, f'rehearse_twins.ps1 {args[0]}: {r.stdout[-1500:]}{r.stderr[-1500:]}')
    return r.stdout.strip().splitlines()


def watch(to):
    """Every real place a run could reach, a line for each file: compared before and after."""
    if MAC:
        lib, out = pathlib.Path.home() / 'Library', []
        for d in ('Application Support', 'Caches', 'Preferences', 'Saved Application State', 'HTTPStorages', 'WebKit'):
            for top in (lib / d).glob('*'):
                if re.search(r'battletech|microprose|mw3|chromium|^cef$', top.name, re.I):
                    out += [f'{f}|{f.lstat().st_size}|{f.lstat().st_mtime_ns}' for f in [top, *top.rglob('*')]]
        return sorted(out)
    powershell('watch', to)
    return to.read_text('utf-8').splitlines()


def twin(tag, folder, at, small=False, iss=None):
    """A release's Setup with stand-in AppIds, from its own installer.iss (before the kit had it) and its own files."""
    f = at / f'{tag}.iss'
    if iss is None:
        f.write_bytes(subprocess.run(['git', '-C', str(ROOT), 'show', f'{tag}:tools/windows/installer.iss'], check=True, capture_output=True, creationflags=QUIET).stdout)
    return pathlib.Path(powershell('build', iss or f, folder, tag, at / 'twins' / (tag + '-small' * small), 'small' if small else '')[-1])


def step_with(folder, setup, at):
    """v2.7.0's files where the twin differs: the Setup, and the sums over it, signed by the test key."""
    at.mkdir()
    name, sums = f'BattleTech-Launcher-Setup-{STEP}.exe', at / 'SHA256SUMS'
    text, n = re.subn(rf'^[0-9a-f]{{64}}( [ *]?{re.escape(name)})$', lambda m: sha(setup) + m[1], (folder / 'SHA256SUMS').read_text(), flags=re.M)
    check(n == 1, f'{folder}/SHA256SUMS names no {name}')
    sums.write_text(text, newline='\n')
    (at / 'SHA256SUMS.sig').write_text(signature(sums.read_bytes()).hex() + '\n', newline='\n')
    return {name: setup, 'SHA256SUMS': sums, 'SHA256SUMS.sig': at / 'SHA256SUMS.sig'}


def twins_of(pack, folder, at):
    """The web-page launcher's Setups, whole and small, as twins in the names' place."""
    iss = at / 'joined.iss'
    r = subprocess.run([sys.executable, '-I', str(KIT / 'tools/package/installer.py'), str(iss)], cwd=ROOT, capture_output=True, text=True, creationflags=QUIET)
    check(r.returncode == 0, f'installer.py: {r.stderr}')
    out = {'windows-setup.exe': twin(pack.tag, folder, at, iss=iss)}
    if 'windows.update' in pack.own:
        out['windows-setup.update'] = twin(pack.tag, unpacked('portable', pack.own['windows.update'], at / f'{pack.tag}-small-in'), at, small=True, iss=iss)
    return out


def main():
    ap = argparse.ArgumentParser()
    path = lambda s: pathlib.Path(s).resolve()
    ap.add_argument('--old', type=path, required=True), ap.add_argument('--first', type=path, required=True), ap.add_argument('--next', type=path)
    ap.add_argument('--stand', type=path, required=True), ap.add_argument('--work', type=path, required=True), ap.add_argument('--live', type=path)
    ap.add_argument('--kind', default='app' if MAC else 'portable,setup' if WINDOWS else 'appimage')
    ap.add_argument('--from', dest='ways', default='v2.3.0,v2.5.2,v2.7.0,button'), ap.add_argument('--keep', action='store_true')
    ap.add_argument('--offer', type=path), ap.add_argument('--notes', type=path)
    ap.add_argument('--not-started', action='store_true', help="up to the first web-page launcher in place, by UPDATE; it is never started, not even for its --version")
    a = ap.parse_args()
    check(not a.work.exists(), f'{a.work} is there already')
    a.work.mkdir(parents=True)
    live, failed = Live(a.live or a.work / 'live'), 0
    sys.modules.setdefault('sign', types.SimpleNamespace(check=lambda path, publics: True)) if not importable('cryptography') else None
    ways = a.ways.split(',')
    if MAC:
        KINDS['app'] = ('mac-arm64.dmg' if subprocess.run(['sysctl', '-n', 'hw.optional.arm64'], capture_output=True, text=True).stdout.strip() == '1' else 'mac-intel.dmg', '-mac.dmg')
    server = Server(a.work, live, a.old)
    server.not_started = a.not_started
    if a.offer:
        server.given = a.work / 'offer'
        (server.given / 'catalog').mkdir(parents=True)
        shutil.copyfile(a.offer, server.given / 'catalog/launcher-next.json')
    for kind in a.kind.split(','):
        name, ending = KINDS[kind]
        at = a.work / 'packs' / kind
        packs = [Pack(f, at) for f in (a.first, a.next) if f]
        notes = a.notes.read_text('utf-8') if a.notes else packs[0].notes
        wants = {p.tag: unpacked(kind, p.own['windows.zip' if kind == 'setup' else name], at / f'{p.tag}-in') for p in packs}
        real = None
        for tag in {STEP, *(w for w in ways if w != 'button')}:
            files = [a.old / tag / f'BattleTech-Launcher-{tag}{e}' for e in (ending.replace('.zip', '-portable.zip'), ending)]
            wants[tag] = unpacked(kind, files[0] if kind == 'portable' and files[0].exists() else files[1], at / f'{tag}-in')
        if kind in ('setup', 'app'):
            real = watch(a.work / 'real-before.txt')
        if kind == 'setup':
            a.twins = {tag: twin(tag, wants[tag], at) for tag in wants if tag not in [p.tag for p in packs]}
            packs = [Pack(f, a.work / 'packs/twins', twins_of(p, wants[p.tag], at)) for f, p in zip((a.first, a.next), packs)]
            server.step = step_with(a.old / STEP, a.twins[STEP], at / 'step')
        packs[0].notes = notes
        for way in ways:
            w = None
            try:
                server.asked.clear(), server.outside.clear()
                w = Way(a, way, kind, server, packs[0], packs[1] if a.next else None, wants)
                w.go()
            except Exception as e:
                failed += 1
                print(f'FAIL  {kind}, {way}: {e}' + ('' if isinstance(e, Failed) else '\n' + traceback.format_exc()), flush=True)
            finally:
                if w:
                    for pid in w.p.running():  # its own, by the folder they run from
                        with contextlib.suppress(OSError):
                            os.kill(pid, 15)
                    if kind == 'setup':
                        w.uninstall()
        if real is not None:
            d = differs(dict.fromkeys(real, ''), dict.fromkeys(watch(a.work / 'real-after.txt'), ''))
            failed += bool(d)
            print(f"FAIL  the real places changed: {d}" if d else f'ok    the real places are as they were ({len(real)} lines)')
    server.web.shutdown()
    if not failed and not a.keep:
        remove(a.work)
    print('the way is clear' if not failed else f'{failed} of the ways failed: {a.work} is kept')
    return 1 if failed else 0


def importable(name):
    import importlib.util
    return importlib.util.find_spec(name) is not None


if __name__ == '__main__':
    sys.exit(main())
