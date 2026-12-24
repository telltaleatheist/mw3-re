#!/usr/bin/env python3
"""BT-100's check that launchers already released take a catalog carrying the new "report" field.

Each release's own Mac app (downloaded from its GitHub release, run from a copy, never installed) reads two catalogs
signed by a key made for this run: this checkout's catalog/games.json with every address's host made example.invalid
and its revision raised, once as it is and once with "report" added. A launcher that took the plain one must take the
one with "report" too: the same revision in use, and no catalog line in its log that the plain one's lacks. Mac only (hdiutil, ditto); headless, no sound, no
network but the downloads.

  python3 -I tools/package/check_old_launchers_take_report.py <work folder> [--tags v2.5.2,v2.4.3,...]
  (default: every launcher release from v2.3.0 on; the work folder must be empty or not exist)
"""
import argparse
import json
import os
import re
import subprocess
import sys
from pathlib import Path

from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

REPO = 'telltaleatheist/mw3-re'
ROOT = Path(__file__).resolve().parents[2]
REVISION = 999


def releases(first=(2, 3, 0)):
    out = subprocess.run(['gh', 'release', 'list', '-R', REPO, '--limit', '100', '--json', 'tagName,isDraft,isPrerelease'],
                         capture_output=True, text=True, check=True).stdout
    tags = []
    for r in json.loads(out):
        m = re.fullmatch(r'v(\d+)\.(\d+)\.(\d+)', r['tagName'])
        if m and not r['isDraft'] and not r['isPrerelease'] and tuple(map(int, m.groups())) >= first:
            tags.append(r['tagName'])
    return tags


def catalogs(work, key):
    """The two signed catalogs and the sources file naming them."""
    text = (ROOT / 'catalog' / 'games.json').read_text()
    text = re.sub(r'^  "report": .*\n', '', text, count=1, flags=re.M)  # the plain one has none (in the catalog since revision 25)
    text = re.sub(r'https://[^/"\s]+', 'https://example.invalid', text)  # nothing an old launcher could fetch
    text = re.sub(r'"revision": \d+', f'"revision": {REVISION}', text, count=1)
    with_report = text.replace('  "counts": ', '  "report": "https://example.invalid/launcher/report",\n  "counts": ', 1)
    assert with_report != text, 'no "counts" line to put "report" beside'
    files = {}
    for name, t in (('plain', text), ('report', with_report)):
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
               MW3_LAUNCHER_FRAMES='60', MW3_CATALOG_URL=catalog.as_uri(), MW3_SOURCES_FILE=str(sources),
               MW3_GAMES_API=(work / 'api').as_uri() + '/{repo}.json', MW3_GAMES_DIR=str(games),
               MW3_UPDATE_API=(work / 'api' / 'launcher.json').as_uri(), MW3_COUNTS_TO='http://127.0.0.1:9/hit',
               MW3_USUAL_FOLDER=str(work / f'usual-{name}' / 'MechWarrior 3'), MW3_PREF_ROOT=str(work / f'pref-{name}'))
    log = work / f'{exe.parent.parent.parent.parent.name}-{name}.log'
    with open(log, 'wb') as out:
        r = subprocess.run([str(exe), '--write-dir', str(wd), '--window', '640x480', '--nosound', '--hidden'], env=env,
                           stdout=out, stderr=subprocess.STDOUT, timeout=180)
    text = log.read_text(errors='replace').replace(str(catalog), 'CATALOG')
    lines = [l for l in text.splitlines() if 'catalog' in l]
    return r.returncode, text, lines


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('work')
    ap.add_argument('--tags')
    a = ap.parse_args()
    work = Path(a.work).resolve()
    if work.exists() and any(work.iterdir()):
        sys.exit(f'{work} is not empty')
    work.mkdir(parents=True, exist_ok=True)
    (work / 'api').mkdir()
    for repo in ('mech3-re', 'mech3-pm-re', 'mech1-remake-re', 'mech1-re', 'inception-re', 'inception-remake-re', 'revenge-re', 'mechcommander-re', 'launcher'):
        (work / 'api' / f'{repo}.json').write_text('[]')
    files, sources = catalogs(work, Ed25519PrivateKey.generate())
    tags = a.tags.split(',') if a.tags else releases()
    failed = 0
    for tag in tags:
        exe = app_of(tag, work)
        said = {}
        for name in ('plain', 'report'):
            code, text, lines = run(exe, work, files[name], sources, name)
            said[name] = (code, f'revision {REVISION}, fetched' in text, lines)
        extra = [l for l in said['report'][2] if l not in said['plain'][2]]
        ok = said['plain'][1] and said['report'][1] and said['report'][0] == 0 and not extra
        failed += not ok
        print(f'{tag}: {"ok" if ok else "FAILED"}: plain taken {said["plain"][1]} (exit {said["plain"][0]}), '
              f'with "report" taken {said["report"][1]} (exit {said["report"][0]})')
        if not ok:
            for l in extra[:8]:
                print(f'    only with "report": {l}')
    print(f'{len(tags)} launchers, {failed} failed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
