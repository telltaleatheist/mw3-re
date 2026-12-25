#!/usr/bin/env python3
"""The check that launchers already released don't take the release that holds the launcher's pages for a newer launcher
(catalog/pages.json's "tag"; the kit's docs/plan-launcher-pages.md, 3).

Each release's own Mac app (check_old_launchers_take.py fetches it) asks a stand-in list of releases, twice: with a newer
launcher in it, and with the pages' release put before that one. It must offer the same launcher both times and name
nothing of the pages. A third list has the pages' release alone: nothing may be offered. Mac only; no window, no sound, a
home of its own, no network but the downloads.

  python3 tools/package/check_old_launchers_pages_release.py <work folder> [--tags v1.1.0,v2.7.0] [--newer v3.0.0]
"""
import argparse
import json
import os
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_old_launchers_take import ROOT, app_of  # noqa: E402

NOWHERE = 'https://example.invalid/'


def release(tag, names, prerelease=False):
    return {'tag_name': tag, 'name': tag, 'body': f'Notes of {tag}', 'html_url': NOWHERE + tag, 'draft': False, 'prerelease': prerelease,
            'assets': [{'name': n, 'size': 1000, 'browser_download_url': f'{NOWHERE}{tag}/{n}'} for n in names]}


def lists(newer):
    # Named as the launchers from 1.1.0 on look for them, and as the next ones are.
    files = [f'{stem}-{newer}-{end}' for stem in ('MW3-Rebuild', 'BattleTech-Launcher') for end in ('mac.dmg', 'win64.zip', 'x86_64.AppImage')]
    files += [f'MW3-Rebuild-Setup-{newer}.exe', f'BattleTech-Launcher-Setup-{newer}.exe', 'SHA256SUMS', 'SHA256SUMS.sig']
    about = json.loads((ROOT / 'catalog/pages.json').read_text())
    pages = release(about['tag'], [f'{about["pages"]}-pages-{n}.zip{e}' for n in (1, 2) for e in ('', '.sig')], prerelease=True)
    return about, {'plain': [release(newer, files)], 'pages first': [pages, release(newer, files)], 'pages alone': [pages]}


def run(exe, work, name, releases, asks):
    at = work / name.replace(' ', '-')
    for d in ('home', 'wd', 'tmp', 'games'):
        (at / d).mkdir(parents=True)
    (at / 'releases.json').write_text(json.dumps(releases))
    (at / 'none.json').write_text('[]')
    home, none = str(at / 'home'), 'http://127.0.0.1:9/'
    env = {k: v for k, v in os.environ.items() if not k.startswith('MW3_')}
    env.update(HOME=home, CFFIXED_USER_HOME=home, TMPDIR=str(at / 'tmp'), SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', MW3_NO_IMPORT='1',
               MW3_LAUNCHER_FRAMES='300', MW3_LAUNCHER_FRAMES_HOLD='checks', MW3_UPDATE_API=(at / 'releases.json').as_uri(), MW3_GAMES_API=(at / 'none.json').as_uri(),
               MW3_UPDATE_TARGET=str(at / 'target'), MW3_UPDATE_NO_RESTART='1', MW3_GAMES_DIR=str(at / 'games'), MW3_CATALOG_URL='file:///nowhere/catalog.json',
               MW3_COUNTS_TO=none, MW3_REPORT_TO=none, MW3_USUAL_FOLDER=str(at / 'home/usual'), MW3_PREF_ROOT=str(at / 'home/pref'))
    r = subprocess.run([str(exe), '--write-dir', str(at / 'wd'), '--window', '640x480', '--nosound', '--hidden', *asks], env=env, stdin=subprocess.DEVNULL,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=180)
    text = r.stdout.decode('utf-8', 'replace') + ''.join(p.read_text('utf-8', 'replace') for p in sorted((at / 'wd').glob('*.log')))
    (at / 'said.txt').write_text(text)
    return r.returncode, text


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('work')
    ap.add_argument('--tags', default='v1.1.0,v2.7.0')
    ap.add_argument('--newer', default='v98.0.0')
    a = ap.parse_args()
    work = Path(a.work).resolve()
    if work.exists() and any(work.iterdir()):
        sys.exit(f'{work} is not empty')
    work.mkdir(parents=True, exist_ok=True)
    about, all_ = lists(a.newer)
    failed = 0
    for tag in a.tags.split(','):
        exe, wrong, asks = app_of(tag, work), [], []
        for name, releases in all_.items():
            code, text = run(exe, work / tag, name, releases, asks)
            if 'answered' not in text and not asks:   # an early one asks when UPDATES is pressed: a picture of that screen, drawn to a file, asks too
                asks = ['--launcher-shot', str(work / tag / 'shot.png'), '--launcher-screen', 'update']
                code, text = run(exe, work / tag, name + ' again', releases, asks)
            if 'answered' not in text:
                wrong.append(f'{name}: it never asked')
            offers = a.newer[1:] in text
            if code:
                wrong.append(f'{name}: ended with {code}')
            if offers != (name != 'pages alone'):
                wrong.append(f'{name}: {a.newer} is {"" if offers else "not "}offered')
            wrong += [f'{name}: {l}' for l in text.splitlines() if about['tag'] in l or f'{about["pages"]}-pages-' in l][:5]
        failed += bool(wrong)
        print(f'{tag}: ' + ('FAILED\n    ' + '\n    '.join(wrong) if wrong else 'ok'), flush=True)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
