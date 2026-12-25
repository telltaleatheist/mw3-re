#!/usr/bin/env python3
"""The check that launchers already released take a catalog carrying a new field: "report" (BT-100), or the launcher's
"next" (BT-206), its "pages" (BT-258) or its "banner" (BT-247), or the games' files' "unpacked" (BT-269).

Each release's own Mac app (downloaded from its GitHub release, run from a copy, never installed) reads two catalogs
signed by a key made for this run: this checkout's catalog/games.json with every address's host made example.invalid
and its revision raised, once as it is and once with the field added. A launcher that took the plain one must take the
one with the field too: the same revision in use, and no catalog line in its log that the plain one's lacks. For
"next" both name a newer release under "latest", the releases lists hold it and each game's newest too, and the whole
log must be the same: that release offered and its file asked for, each game's release offered, nothing of the "next"
one said. "pages", "banner" and "unpacked" are checked the same way. That is done twice, with the homes as they are and with a "downloads" address, which 2.5.4 on needs to go
by the catalog alone. Mac only (hdiutil, ditto); headless, no sound,
no network but the downloads.

  python3 -I tools/package/check_old_launchers_take.py <work folder> [--field next|pages|banner|unpacked] [--tags v2.5.2,v2.4.3,...]
  (default: every launcher release from v2.3.0 on; the work folder must be empty or not exist)
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

REPO = 'telltaleatheist/mw3-re'
ROOT = Path(__file__).resolve().parents[2]
REVISION = 999
LATEST, NEXT = 'v98.0.0', 'v99.0.0'  # "next": what the catalogs name, newer than any release


def releases(first=(2, 3, 0)):
    out = subprocess.run(['gh', 'release', 'list', '-R', REPO, '--limit', '100', '--json', 'tagName,isDraft,isPrerelease'],
                         capture_output=True, text=True, check=True).stdout
    tags = []
    for r in json.loads(out):
        m = re.fullmatch(r'v(\d+)\.(\d+)\.(\d+)', r['tagName'])
        if m and not r['isDraft'] and not r['isPrerelease'] and tuple(map(int, m.groups())) >= first:
            tags.append(r['tagName'])
    return tags


def with_launcher(text, entry):
    """The catalog's text with its "launcher" line's value replaced."""
    new, n = re.subn(r'^  "launcher": .*,\n', lambda m: '  "launcher": ' + json.dumps(entry) + ',\n', text, count=1, flags=re.M)
    assert n == 1, 'no "launcher" line'
    return new


def next_catalogs(text):
    """The plain catalog (a newer release under "latest") and the one with "next" beside it, every field the plan has."""
    latest = json.loads(text)['launcher']['latest']
    old = latest['tag']
    latest = json.loads(json.dumps(latest).replace(old, LATEST))
    f = lambda name, size: {'name': name, 'size': size, 'sha256': 'ab' * 32, 'unpacked': size * 3}
    stem = f'BattleTech-Launcher-{NEXT}-'
    nxt = {'tag': NEXT, 'notes': '# The next one', 'repo': 'battletech-launcher-re',
           'needs': {'mac': '13.0', 'windows': '10.0.17763', 'linux': 'glibc 2.35', 'other': {'a': [1, None, True]}},
           'files': [f(stem + n, 150000000 + i) for i, n in enumerate((
               'mac-arm64.dmg', 'mac-intel.dmg', 'mac-arm64.update', 'mac-intel.update', 'windows-setup.exe', 'windows-setup.update',
               'windows.zip', 'windows.update', 'windows-portable.zip', 'linux.AppImage', 'linux.update', 'files.txt'))]}
    for e in nxt['files']:  # a whole file's small one (BT-206 c2)
        n = e['name'][:e['name'].rindex('.')] + '.update'
        if n != e['name'] and any(o['name'] == n for o in nxt['files']):
            e['small'] = {'name': n, 'keeps': 'cd' * 32, 'whole': 'ef' * 32}
    return with_launcher(text, {'latest': latest}), with_launcher(text, {'latest': latest, 'next': nxt, 'later': {'x': 1}})


def pages_catalogs(text):
    """The plain catalog as above, and the one with the pages' packages beside "latest", as pages.py writes them."""
    plain = next_catalogs(text)[0]
    about = json.loads((ROOT / 'catalog' / 'pages.json').read_text())
    entries = [{'number': n, 'launcher': NEXT[1:], 'file': f'{about["pages"]}-pages-{n}.zip', 'size': 700000, 'sha256': 'ab' * 32, 'sig': ['cd' * 64],
                'urls': [a.replace('{file}', f'{about["pages"]}-pages-{n}.zip') for a in about['addresses']]} for n in (15, 14)]
    return plain, with_launcher(plain, {'latest': json.loads(plain)['launcher']['latest'], 'pages': entries})


def banner_catalogs(text):
    """The plain catalog as above, and the one with items of the launcher's banner beside "latest"."""
    plain = next_catalogs(text)[0]
    items = [{'key': 'news', 'title': 'Some news', 'words': 'One line about it.', 'link': 'https://example.invalid/news', 'until': '2099-12-31',
              'pictures': [{'name': 'wide', 'file': 'news.png', 'sha256': 'ab' * 32}]}, {'key': 'calm', 'title': 'Words alone'}]
    return plain, with_launcher(plain, {'latest': json.loads(plain)['launcher']['latest'], 'banner': items})


def unpacked_catalogs(text):
    """The plain catalog as above without a size, and the one where each game's files say theirs."""
    plain = re.sub(r', "unpacked": \d+', '', next_catalogs(text)[0])
    new, n = re.subn(r'("latest": \{[^\n]*)', lambda m: re.sub(r'("size": (\d+), "sha256": "[0-9a-f]+")', lambda f: f'{f[1]}, "unpacked": {int(f[2]) * 2}', m[1]),
                     plain[plain.index('\n  "games": '):])
    assert n and '"unpacked": ' in new
    return plain, plain[:plain.index('\n  "games": ')] + new


def lists(work, text):
    """The stand-in releases lists: each game's newest release and the launcher's, as the plain catalog names them."""
    cat = json.loads(text)
    for repo, latest in [('launcher', cat['launcher']['latest'])] + [(g['repo'], g['latest']) for g in cat['games'] if 'latest' in g]:
        files = latest['files'] + [{'name': n, 'size': 100} for n in ('SHA256SUMS', 'SHA256SUMS.sig')]
        (work / 'api' / f'{repo}.json').write_text(json.dumps([{
            'tag_name': latest['tag'], 'body': latest['notes'], 'html_url': 'https://example.invalid/r', 'draft': False, 'prerelease': False,
            'assets': [{'name': f['name'], 'size': f['size'], 'browser_download_url': f'https://example.invalid/{repo}/{latest["tag"]}/{f["name"]}'} for f in files]}]))


def catalogs(work, key, field, downloads=False):
    """The two signed catalogs and the sources file naming them."""
    text = (ROOT / 'catalog' / 'games.json').read_text()
    text = re.sub(r'^  "report": .*\n', '', text, count=1, flags=re.M)  # the plain one has none (in the catalog since revision 25)
    text = re.sub(r'https://[^/"\s]+', 'https://example.invalid', text)  # nothing an old launcher could fetch
    text = re.sub(r'"revision": \d+', f'"revision": {REVISION}', text, count=1)
    if downloads:
        text, n = re.subn(r'("releases": "https://example\.invalid/[^"]*")', r'\1, "downloads": "https://example.invalid/{repo}/{tag}/{name}"', text)
        assert n, 'no home'
    if field == 'next':
        text, with_field = next_catalogs(text)
    elif field == 'pages':
        text, with_field = pages_catalogs(text)
    elif field == 'banner':
        text, with_field = banner_catalogs(text)
    elif field == 'unpacked':
        text, with_field = unpacked_catalogs(text)
    else:
        with_field = text.replace('  "counts": ', '  "report": "https://example.invalid/launcher/report",\n  "counts": ', 1)
    assert with_field != text, 'no "counts" line to put "report" beside'
    files = {}
    if field != 'report':
        lists(work, text)
    for name, t in (('plain', text), (field, with_field)):
        f = work / f'catalog-{name}.json'
        f.write_text(t)
        Path(str(f) + '.sig').write_text(key.sign(t.encode()).hex() + '\n')
        files[name] = f
    pub = key.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw).hex()
    sources = work / 'sources.json'
    sources.write_text(json.dumps({'sources': 1, 'catalog': ['file:///nowhere/catalog.json'], 'keys': [pub]}))
    return files, sources


def app_of(tag, work):
    """The release's Mac app, copied out of its disk image."""
    d = work / tag
    d.mkdir()
    for pattern in ('BattleTech-Launcher-*-mac.dmg', 'MW3-Rebuild-*-mac.dmg'):
        r = subprocess.run(['gh', 'release', 'download', tag, '-R', REPO, '-p', pattern, '-D', str(d)], capture_output=True, text=True)
        if r.returncode == 0:
            break
    dmgs = list(d.glob('*.dmg'))
    if not dmgs:
        raise RuntimeError(f'{tag}: no Mac disk image')
    mnt = d / 'mnt'
    mnt.mkdir()
    subprocess.run(['hdiutil', 'attach', '-nobrowse', '-readonly', '-noverify', '-mountpoint', str(mnt), str(dmgs[0])], check=True, capture_output=True)
    try:
        apps = [p for p in mnt.rglob('*.app') if (p / 'Contents' / 'MacOS').is_dir()]
        if not apps:
            raise RuntimeError(f'{tag}: no app in its image')
        app = d / apps[0].name
        subprocess.run(['ditto', str(apps[0]), str(app)], check=True)
    finally:
        subprocess.run(['hdiutil', 'detach', str(mnt), '-quiet'], capture_output=True)
    exe = next((app / 'Contents' / 'MacOS').iterdir())
    return exe


def run(exe, work, catalog, sources, name):
    wd, games, tmp = work / f'wd-{name}', work / f'games-{name}', work / f'tmp-{name}'
    for p in (wd, games, tmp, work / 'api'):
        p.mkdir(exist_ok=True)
    env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', TMPDIR=str(tmp), MW3_NO_IMPORT='1',
               MW3_LAUNCHER_FRAMES='60', MW3_LAUNCHER_FRAMES_HOLD='checks', MW3_CATALOG_URL=catalog.as_uri(), MW3_SOURCES_FILE=str(sources),
               MW3_GAMES_API=(work / 'api').as_uri() + '/{repo}.json', MW3_GAMES_DIR=str(games),
               MW3_UPDATE_API=(work / 'api' / 'launcher.json').as_uri(), MW3_COUNTS_TO='http://127.0.0.1:9/hit',
               MW3_USUAL_FOLDER=str(work / f'usual-{name}' / 'MechWarrior 3'), MW3_PREF_ROOT=str(work / f'pref-{name}'), MW3_REPORT_TO='http://127.0.0.1:9/report')
    log = work / f'{exe.parent.parent.parent.parent.name}-{name}.log'
    with open(log, 'wb') as out:
        r = subprocess.run([str(exe), '--write-dir', str(wd), '--window', '640x480', '--nosound', '--hidden'], env=env,
                           stdout=out, stderr=subprocess.STDOUT, timeout=180)
    text = log.read_text(errors='replace').replace(str(catalog), 'CATALOG')
    for p in (wd, games, tmp, work / f'usual-{name}', work / f'pref-{name}'):
        text = text.replace(str(p), 'FOLDER')
    lines = [l for l in text.splitlines() if 'catalog' in l]
    return r.returncode, text, lines


def untimed(text):
    """The log's lines in no order (threads), without times and a program start tried again."""
    return sorted(set(l for l in text.splitlines() if not re.search(r'\d ms\b|frames, |did not start .*tried again', l)))


def take(tag, exe, work, files, sources, field, downloads):
    for d in ('wd', 'games', 'tmp', 'usual', 'pref'):  # nothing of the run before: a cached catalog, an offer waited with
        for name in ('plain', field):
            shutil.rmtree(work / f'{d}-{name}', ignore_errors=True)
    said = {}
    for name in ('plain', field):
        code, text, lines = run(exe, work, files[name], sources, name)
        said[name] = (code, f'revision {REVISION}, fetched' in text, lines, text)
    extra = [l for l in said[field][2] if l not in said['plain'][2]]
    if field != 'report':
        plain, with_field = (untimed(said[n][3]) for n in ('plain', field))
        extra = [f'only {"without" if l in plain else "with"} it: {l}' for l in sorted(set(plain) ^ set(with_field))]
        log = said[field][3]
        by_catalog = f'update check: {LATEST} from the catalog, nothing asked' in log
        if f'UPDATE AVAILABLE {LATEST[1:]}' not in log or NEXT in log or NEXT[1:] in log:
            extra.append(f'{LATEST} is not what it offers')
        if by_catalog != (downloads and tuple(map(int, tag[1:].split('.'))) >= (2, 5, 4)):  # BT-97, in 2.5.4
            extra.append(f'the offer came from the {"catalog" if by_catalog else "releases lists"}')
        games = [l for l in log.splitlines() if ' can be installed.' in l]
        if len(games) < 7:
            extra.append(f'only {len(games)} games offered')
    ok = said['plain'][1] and said[field][1] and said[field][0] == 0 and not extra
    print(f'{tag}{" (homes with downloads)" if downloads else ""}: {"ok" if ok else "FAILED"}: plain taken {said["plain"][1]} '
          f'(exit {said["plain"][0]}), with "{field}" taken {said[field][1]} (exit {said[field][0]})', flush=True)
    if not ok:
        for l in extra[:12]:
            print(f'    {l}')
    return ok


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('work')
    ap.add_argument('--tags')
    ap.add_argument('--field', choices=('report', 'next', 'pages', 'banner', 'unpacked'), default='report')
    a = ap.parse_args()
    work = Path(a.work).resolve()
    if work.exists() and any(work.iterdir()):
        sys.exit(f'{work} is not empty')
    work.mkdir(parents=True, exist_ok=True)
    (work / 'api').mkdir()
    for repo in ('mech3-re', 'mech3-pm-re', 'mech1-remake-re', 'mech1-re', 'inception-re', 'inception-remake-re', 'revenge-re', 'mechcommander-re', 'launcher'):
        (work / 'api' / f'{repo}.json').write_text('[]')
    key = Ed25519PrivateKey.generate()
    tags = a.tags.split(',') if a.tags else releases()
    failed = 0
    apps = {tag: app_of(tag, work) for tag in tags}
    for downloads in (False, True) if a.field != 'report' else (False,):
        files, sources = catalogs(work, key, a.field, downloads)
        for tag in tags:
            failed += not take(tag, apps[tag], work, files, sources, a.field, downloads)
    print(f'{len(tags)} launchers, {failed} failed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
