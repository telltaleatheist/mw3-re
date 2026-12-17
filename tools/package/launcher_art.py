"""The launcher's covers and banners (docs/launcher.md, The covers), cut from real screenshots of the rebuilds.

catalog/art-sources.json lists every screenshot: the repo and commit it came from (and the tag, for a shot taken from a
release), its path there and its SHA-256. A screenshot not listed that way is refused, so nothing without provenance
gets in. Each listed screenshot is copied unchanged to catalog/art/shot_<game>_<name>.<ext> (the catalog's
"screenshots"); a cover is the square cut from a screenshot's full height (its left and right edges trimmed) and a
banner a wide box of one, each scaled to its size and written as PNG to catalog/art and assets/launcher (the launcher
carries them). catalog/art/PROVENANCE.json says where each file came from and how it was cut. No retouching.

    python3 -I tools/package/launcher_art.py [--repo NAME=DIR ...]

A screenshot already in catalog/art at its SHA-256 is read from there; another is read from its repo's commit: the
hub's own .git (its remotes) or the checkout given with --repo. The game's shot sources ("shot": true) must already
be in catalog/art. Needs Pillow.
"""
import hashlib
import io
import json
import pathlib
import re
import subprocess
import sys

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parent.parent
ART = REPO / 'catalog' / 'art'
CARRIED = REPO / 'assets' / 'launcher'
SOURCES = REPO / 'catalog' / 'art-sources.json'
COVER = 384            # px, square
BANNER = (960, 356)    # px, 2.7:1
NAME = re.compile(r'^[a-z0-9]+(-[a-z0-9]+)*$')
HEX40 = re.compile(r'^[0-9a-f]{40}$')
HEX64 = re.compile(r'^[0-9a-f]{64}$')


def sha(b):
    return hashlib.sha256(b).hexdigest()


def refuse(why):
    sys.exit(f'launcher_art: {why}')


def check_shot(key, s):
    where = f'{key}: shot {s.get("name")}'
    if not NAME.match(str(s.get('name', ''))):
        refuse(f'{where}: its name is not lower-case words joined by -')
    for field in ('repo', 'commit', 'path', 'sha256', 'what'):
        if not isinstance(s.get(field), str) or not s[field]:
            refuse(f'{where}: no {field}: every screenshot names its repo, commit, path, sha256 and what it shows')
    if not HEX40.match(s['commit']):
        refuse(f'{where}: commit {s["commit"]} is not a full 40-hex commit')
    if not HEX64.match(s['sha256']):
        refuse(f'{where}: sha256 is not 64 hex digits')
    if s.get('shot') and not (isinstance(s.get('tag'), str) and s['tag'] and isinstance(s.get('how'), str) and s['how']):
        refuse(f'{where}: a shot taken for the launcher names the release tag it was taken with and how')
    ext = '.png' if s.get('shot') else pathlib.PurePosixPath(s['path']).suffix.lower()
    if ext not in ('.png', '.jpg'):
        refuse(f'{where}: {s["path"]} is not a .png or .jpg')
    return f'shot_{key}_{s["name"]}{ext}'


def read_shot(key, s, file, repos):
    have = ART / file
    if have.is_file() and sha(have.read_bytes()) == s['sha256']:
        return have.read_bytes()
    if s.get('shot'):
        refuse(f'{key}: shot {s["name"]}: catalog/art/{file} is missing or not its sha256 (a game shot is added by hand, '
               f'then listed)')
    for d in [repos.get(s['repo'])] + [REPO]:
        if not d:
            continue
        r = subprocess.run(['git', '-C', str(d), 'show', f'{s["commit"]}:{s["path"]}'], capture_output=True)
        if r.returncode == 0:
            if sha(r.stdout) != s['sha256']:
                refuse(f'{key}: shot {s["name"]}: {s["repo"]} {s["commit"][:9]}:{s["path"]} is not its sha256')
            return r.stdout
    refuse(f'{key}: shot {s["name"]}: {s["commit"][:9]}:{s["path"]} not found: give its checkout with --repo {s["repo"]}=DIR')


def png(im):
    out = io.BytesIO()
    im.save(out, 'PNG', optimize=True)
    return out.getvalue()


def main():
    repos = {}
    args = sys.argv[1:]
    while args:
        if args[0] != '--repo' or len(args) < 2 or '=' not in args[1]:
            sys.exit(__doc__)
        n, d = args[1].split('=', 1)
        repos[n] = pathlib.Path(d)
        args = args[2:]
    doc = json.loads(SOURCES.read_text())
    out, provenance = {}, []
    for key, g in sorted(doc['games'].items()):
        if not NAME.match(key):
            refuse(f'{key}: not a game key')
        shots = {}
        for s in g.get('shots', []):
            file = check_shot(key, s)
            if s['name'] in shots:
                refuse(f'{key}: shot {s["name"]} twice')
            data = read_shot(key, s, file, repos)
            shots[s['name']] = (s, file, data)
            out[file] = data
            provenance.append({'file': file, 'sha256': s['sha256'], 'game': key, 'what': s['what'], 'repo': s['repo'],
                               'commit': s['commit'], **({'tag': s['tag']} if s.get('tag') else {}), 'path': s['path'],
                               **({'how': s['how']} if s.get('how') else {}), 'processing': 'none: the file as committed'})
        for role in ('cover', 'banner'):
            c = g.get(role)
            if not c:
                refuse(f'{key}: no {role}')
            if c.get('shot') not in shots:
                refuse(f'{key}: its {role} names shot {c.get("shot")}, which is not listed')
            s, file, data = shots[c['shot']]
            im = Image.open(io.BytesIO(data)).convert('RGB')
            w, h = im.size
            if role == 'cover':
                x = int(c.get('x', (w - h) // 2))
                if not 0 <= x <= w - h:
                    refuse(f'{key}: cover x {x} is outside 0..{w - h}')
                box, size = (x, 0, x + h, h), (COVER, COVER)
            else:
                bx, by, bw, bh = (int(v) for v in c['box'])
                if bx < 0 or by < 0 or bx + bw > w or by + bh > h or abs(bw / bh - BANNER[0] / BANNER[1]) > 0.06:
                    refuse(f'{key}: banner box {c["box"]} is outside {w}x{h} or not about {BANNER[0]}:{BANNER[1]}')
                box, size = (bx, by, bx + bw, by + bh), BANNER
            name = f'{role}_{key}.png'
            out[name] = png(im.crop(box).resize(size, Image.LANCZOS))
            provenance.append({'file': name, 'sha256': sha(out[name]), 'game': key, 'from': file,
                               'processing': f'cropped to {list(box)} of {w}x{h} (x0, y0, x1, y1), scaled to '
                                             f'{size[0]}x{size[1]} (Lanczos), PNG; no retouching'})
    ART.mkdir(exist_ok=True)
    for name, data in out.items():
        for d in ([ART, CARRIED] if not name.startswith('shot_') else [ART]):
            f = d / name
            if not f.is_file() or f.read_bytes() != data:
                f.write_bytes(data)
                print(f'launcher_art: {f.relative_to(REPO)} written ({len(data) // 1024} KB)')
    # The banner's fade (drawn, not a screenshot): white, its alpha rising left to right; the stylesheet tints it.
    fade = Image.new('RGBA', (256, 1))
    fade.putdata([(255, 255, 255, x) for x in range(256)])
    data = png(fade)
    if not (CARRIED / 'fade.png').is_file() or (CARRIED / 'fade.png').read_bytes() != data:
        (CARRIED / 'fade.png').write_bytes(data)
        print('launcher_art: assets/launcher/fade.png written')
    (ART / 'PROVENANCE.json').write_text(json.dumps({'images': provenance}, indent=2) + '\n', newline='\n')
    print(f'launcher_art: {len(out)} files, catalog/art/PROVENANCE.json')


if __name__ == '__main__':
    main()
