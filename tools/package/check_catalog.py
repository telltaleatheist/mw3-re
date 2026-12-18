"""The release gate for the built-in games catalog (DEPLOY.md, A launcher release, step 1): the launcher's built-in
copy (src/upgrades/update/games.json) must be the live one (catalog/games.json, as published and signed), and every
cover and banner it names must ship with the launcher (assets/launcher/<name>, at its sha256). Since 2.5.0 the launcher
draws only those; the badges stay in the catalog and on the site for launchers before it, not in its package. A launcher built with an older
built-in shows an older list of games on any start that has no signed cache yet (2026-11-27: 1.8.0 shipped
revision 1, with no Revenge, while revision 4 was live).

The newest releases (BT-97, catalog_latest.py) are the exception: a launcher's own release can't be listed in the
catalog built into it, and every release raises the live revision. So the built-in copy is the live one less its
"latest" entries and its "launcher" line, at the live revision or one before it that differs only in those
(publish_catalog.py ran since). The launcher takes the newest releases from a fetched catalog only, one whose
revision is at least its built-in one's. `--write` writes the built-in copy so from the live one.

    python3 -I tools/package/check_catalog.py [<checkout>]           exit 0 when it holds; else 1, saying what to do
    python3 -I tools/package/check_catalog.py --write [<checkout>]   the built-in copy written from the live one first
"""
import hashlib
import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import catalog_latest  # noqa: E402

ART = ('cover', 'banner')  # what 2.5.0 draws


def main():
    args = sys.argv[1:]
    write = bool(args) and args[0] == '--write'
    root = pathlib.Path((args[1:] if write else args or ['.'])[0])
    built_in_path = root / 'src' / 'upgrades' / 'update' / 'games.json'
    live_path = root / 'catalog' / 'games.json'
    if write:
        built_in_path.write_text(catalog_latest.strip(live_path.read_text()), newline='\n')
        print(f'check_catalog: {built_in_path} written from {live_path}, less its latest entries')
    built_in = json.loads(built_in_path.read_text())
    live_full = json.loads(live_path.read_text())
    live = json.loads(catalog_latest.strip(live_path.read_text()))
    bad = []
    if any('latest' in g for g in live.get('games', [])) or 'launcher' in live:
        bad.append(f'{live_path}: a latest entry is not on a line of its own as catalog_latest.py writes it')
    if any('latest' in g for g in built_in.get('games', [])) or 'launcher' in built_in:
        bad.append(f'{built_in_path}: it carries latest entries: run check_catalog.py --write')
    rev_b, rev_l = built_in.get('revision', 0), live_full.get('revision', 0)
    same = {k: v for k, v in built_in.items() if k != 'revision'} == {k: v for k, v in live.items() if k != 'revision'}
    if not same or rev_b > rev_l or rev_b < rev_l - 1:
        bad.append(f'the built-in catalog (revision {rev_b}) is not the live one (revision {rev_l}) less its latest '
                   f'entries: run check_catalog.py --write (after publish_catalog.py has written its art sums) and '
                   f'commit it')
    # Launchers up to 2.2.0 leave out a game whose assets lack {tag} on any system; the release names from 2.3.0
    # go in "files" (docs/launcher.md, Release file names), each a plain name with {version} or {tag}.
    for name, cat in (('live', live), ('built-in', built_in)):
        for g in cat.get('games', []):
            assets = g.get('assets') or {}
            for p in ('windows', 'mac', 'linux'):
                if '{tag}' not in str(assets.get(p, '')):
                    bad.append(f'{name}: {g.get("key")}: assets {p} has no {{tag}}: launchers up to 2.2.0 would drop '
                               f'the game; put new names in "files"')
            files = g.get('files')
            if files is None:
                continue
            for p in ('windows', 'mac', 'linux', 'windows_setup'):
                n = files.get(p) if isinstance(files, dict) else None
                if n is None and p == 'windows_setup':
                    continue
                if (not isinstance(n, str) or not n or len(n) > 128 or '..' in n or any(c in n for c in '/\\:')
                        or any(ord(c) < 32 for c in n) or ('{version}' not in n and '{tag}' not in n)):
                    bad.append(f'{name}: {g.get("key")}: files {p} is not a plain file name with {{version}} or {{tag}}')
    for name, cat in (('live', live), ('built-in', built_in)):  # the switch (catalog_switch.py): off means no sources at all
        for g in cat.get('games', []):
            sw = g.get('downloads')
            if sw is not None and not isinstance(sw, bool):
                bad.append(f'{name}: {g.get("key")}: "downloads" is not true or false')
            elif sw is False and ('original' in g or 'compact' in g):
                bad.append(f'{name}: {g.get("key")}: "downloads" is off but the entry lists sources: run catalog_switch.py')
            elif sw is True and not (g.get('original') or g.get('compact')):
                bad.append(f'{name}: {g.get("key")}: "downloads" is on but the entry lists no sources: run catalog_switch.py')
    for name, cat in (('live', live), ('built-in', built_in)):  # BT-138: a home's downloads, {repo}, {tag} and {name} once each
        for h in cat.get('homes', []):
            d = h.get('downloads')
            if d is None:
                continue
            host = d[len('https://'):].split('/', 1)[0] if isinstance(d, str) and d.startswith('https://') else ''
            if (not host or any(not (c.isalnum() or c in '-.') for c in host) or '.' not in host or '..' in d or ' ' in d
                    or '\\' in d or any(d.count(m) != 1 for m in ('{repo}', '{tag}', '{name}'))):
                bad.append(f'{name}: homes {h.get("key")}: downloads {d!r} is not https:// and a plain host with {{repo}}, '
                           f'{{tag}} and {{name}} once each')
    carried = root / 'assets' / 'launcher'
    for g in built_in.get('games', []):
        for field in ART:
            name = g.get(field)
            if not name:
                continue
            f = carried / name
            if not f.is_file():
                bad.append(f'{g.get("key")}: its {field} {name} is not in {carried}: copy it from catalog/art')
                continue
            want = g.get(field + '_sha256')
            if want and hashlib.sha256(f.read_bytes()).hexdigest() != want:
                bad.append(f'{g.get("key")}: {carried / name} is not the catalog\'s {field}_sha256: copy it from catalog/art')
    if bad:
        for b in bad:
            print(f'check_catalog: {b}', file=sys.stderr)
        sys.exit(1)
    print(f'check_catalog: the built-in catalog is the live one less its latest entries (revision {rev_b}, live '
          f'{rev_l}), its covers and banners shipped')


if __name__ == '__main__':
    main()
