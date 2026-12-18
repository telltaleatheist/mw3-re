"""Each game's newest release, and the launcher's, written into catalog/games.json (BT-97, docs/launcher.md, The
newest release in the catalog), so a launcher start asks no releases list and a download checks against the signed
catalog. publish_catalog.py runs it before signing.

For each released game (and the launcher: repo mw3-re, tags vX.Y.Z) the newest release whose tag is the prefix and a
dotted version, no draft or prerelease, is read from its releases list; its SHA256SUMS must check against its
SHA256SUMS.sig with a key the launcher knows (assets/launcher/family.json's "sources"), and every other file of the release
must have a line in it, or nothing is written (a file's own <name>.sha256 beside it is passed over). Each game's entry gets one line, "latest": {"tag", "notes", "files":
[{"name", "size", "sha256"}]}, after its last field; the launcher's is a top line, "launcher": {"latest": ...}. The
rest of the text is kept as it is. A game with no release yet has none.

The releases lists come from `gh api` (signed in: GitHub's hourly limit does not apply); MW3_RELEASES_STANDIN=<dir>
(checks) reads <dir>/<repo>.json instead, and its assets' addresses may be file://.

    python3 -I tools/package/catalog_latest.py [--check]   write them (or only say what would change)
    python3 -I tools/package/catalog_latest.py --live [<address or file>...]
        the live check, the last step of every release: each catalog address the launcher asks (family.json's "sources"
        "catalog", or those named) fetched with its .sig, the signature checked, and every latest entry compared
        with the repo's newest release; fails naming each game (or the launcher) it lags or lists other files for.
        Notes that differ (a release page edited later) are said, not failed.
"""
import json
import os
import pathlib
import re
import subprocess
import sys
import tempfile
import urllib.request

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import sign  # noqa: E402

OWNER = 'telltaleatheist'
LAUNCHER_REPO, LAUNCHER_PREFIX = 'mw3-re', 'v'
MAX_FILES, MAX_NOTES = 24, 16000  # the launcher's limits (games.h kMaxLatestFiles, kMaxLatestNotes)


class Refused(Exception):
    pass


def version_of(tag, prefix):
    """(1, 2, 3) for prefix + "1.2.3"; None for anything else."""
    if not tag.startswith(prefix):
        return None
    v = tag[len(prefix):]
    if not re.fullmatch(r'\d+(\.\d+)*', v) or len(v) > 24:
        return None
    return tuple(int(p) for p in v.split('.'))


def releases(repo):
    standin = os.environ.get('MW3_RELEASES_STANDIN')
    if standin:
        f = pathlib.Path(standin) / f'{repo}.json'
        return json.loads(f.read_text()) if f.is_file() else []
    out = subprocess.run(['gh', 'api', f'repos/{OWNER}/{repo}/releases?per_page=40'], capture_output=True, text=True)
    if out.returncode != 0:
        raise Refused(f'{repo}: its releases list was not read: {out.stderr.strip()}')
    return json.loads(out.stdout)


def fetch(url):
    if url.startswith('file://'):
        if not os.environ.get('MW3_RELEASES_STANDIN'):
            raise Refused(f'{url}: file:// only with MW3_RELEASES_STANDIN')
        return pathlib.Path(url[len('file://'):]).read_bytes()
    if not url.startswith('https://'):
        raise Refused(f'{url}: not https://')
    with urllib.request.urlopen(url, timeout=60) as r:  # a public release file (github.com, not the API)
        return r.read()


def sums_of(text):
    """{name: sha256} from SHA256SUMS's lines ("<64 hex>  <name>" or " *<name>")."""
    out = {}
    for line in text.decode('utf-8', 'replace').splitlines():
        m = re.fullmatch(r'([0-9a-fA-F]{64}) [ *]?(.+)', line.rstrip('\r'))
        if m:
            out[m.group(2)] = m.group(1).lower()
    return out


def newest(repo, prefix, publics):
    """The newest usable release's latest entry, or None when the repo has no release with the prefix yet."""
    best = None
    for r in releases(repo):
        v = version_of(str(r.get('tag_name', '')), prefix)
        if v is None or r.get('draft') or r.get('prerelease'):
            continue
        if best is None or v > best[0]:
            best = (v, r)
    if best is None:
        return None
    r = best[1]
    tag = r['tag_name']
    assets = {a['name']: a for a in r.get('assets', [])}
    if 'SHA256SUMS' not in assets or 'SHA256SUMS.sig' not in assets:
        raise Refused(f'{repo} {tag}: no SHA256SUMS and SHA256SUMS.sig')
    sums_bytes = fetch(assets['SHA256SUMS']['browser_download_url'])
    sig_bytes = fetch(assets['SHA256SUMS.sig']['browser_download_url'])
    with tempfile.TemporaryDirectory() as d:
        p = pathlib.Path(d) / 'SHA256SUMS'
        p.write_bytes(sums_bytes)
        pathlib.Path(str(p) + '.sig').write_bytes(sig_bytes)
        if not sign.check(p, publics):
            raise Refused(f'{repo} {tag}: its SHA256SUMS.sig does not check against the launcher\'s keys')
    sums = sums_of(sums_bytes)
    files = []
    for name in sorted(assets):
        if name in ('SHA256SUMS', 'SHA256SUMS.sig') or (name.endswith('.sha256') and name[:-len('.sha256')] in assets):
            continue  # the sums, and a file's own sum beside it (MechCommander's releases), are not downloads
        if name not in sums:
            raise Refused(f'{repo} {tag}: {name} has no line in its SHA256SUMS')
        size = int(assets[name].get('size') or 0)
        if size <= 0:
            raise Refused(f'{repo} {tag}: {name} has no size')
        files.append({'name': name, 'size': size, 'sha256': sums[name]})
    if not files or len(files) > MAX_FILES:
        raise Refused(f'{repo} {tag}: {len(files)} files (1 to {MAX_FILES} are listed)')
    notes = str(r.get('body') or '')
    if len(notes) > MAX_NOTES:
        raise Refused(f'{repo} {tag}: its notes are longer than {MAX_NOTES} characters')
    return {'tag': tag, 'notes': notes, 'files': files}


def line(entry):
    return json.dumps(entry, ensure_ascii=False, separators=(', ', ': '))


def game_block(text, key):
    """(start, end) of the game entry with this key: from its line's "{" to the "    }" that closes it."""
    m = re.search(r'\n    \{\n      "key": "%s",' % re.escape(key), text)
    if not m:
        raise Refused(f'games ({key}): its entry is not laid out as "    {{" then "      \\"key\\": ..." lines')
    end = text.find('\n    }', m.end())
    return m.start() + 1, end


def set_game(text, key, entry):
    start, end = game_block(text, key)
    block = text[start:end]
    block = re.sub(r',\n      "latest": [^\n]*$', '', block)  # an old one out
    if entry is not None:
        block += ',\n      "latest": ' + line(entry)
    return text[:start] + block + text[end:]


def set_launcher(text, entry):
    text = re.sub(r'\n  "launcher": [^\n]*,(?=\n)', '', text)
    if entry is None:
        return text
    m = re.search(r'\n  "catalog_sources": ', text) or re.search(r'\n  "families": ', text)
    if not m:
        raise Refused('the catalog has no "catalog_sources" or "families" line to put "launcher" before')
    return text[:m.start()] + '\n  "launcher": ' + line({'latest': entry}) + ',' + text[m.start():]


def strip(text):
    """The text less every latest entry (check_catalog.py: the built-in catalog is the live one less these)."""
    text = re.sub(r',\n      "latest": [^\n]*(?=\n    \})', '', text)
    return re.sub(r'\n  "launcher": [^\n]*,(?=\n)', '', text)


def apply(text, publics):
    """`text` with every latest entry written; (text, what changed, in words)."""
    doc = json.loads(text)
    said = []
    for g in doc.get('games', []):
        if g.get('state') != 'released' or not g.get('repo') or not g.get('tag_prefix'):
            continue
        entry = newest(g['repo'].split('/')[-1], g['tag_prefix'], publics)
        if entry != g.get('latest'):
            said.append(f'{g["key"]}: latest ' + (entry['tag'] if entry else 'none'))
        text = set_game(text, g['key'], entry)
    entry = newest(LAUNCHER_REPO, LAUNCHER_PREFIX, publics)
    if entry != (doc.get('launcher') or {}).get('latest'):
        said.append('launcher: latest ' + (entry['tag'] if entry else 'none'))
    text = set_launcher(text, entry)
    back = json.loads(text)  # what will be signed says exactly that
    for g in back.get('games', []):
        if g.get('state') == 'released' and g.get('latest') is not None and version_of(g['latest']['tag'], g['tag_prefix']) is None:
            raise Refused(f'games ({g["key"]}): its latest could not be written')
    return text, said


def raise_revision(text):
    m = re.search(r'"revision": (\d+)', text)
    if not m:
        raise Refused('the catalog has no "revision"')
    return text[:m.start(1)] + str(int(m.group(1)) + 1) + text[m.end(1):]


def fetch_catalog(where, publics):
    """The catalog at an https address or a local file, its .sig checked; refused when it does not check."""
    if where.startswith('https://'):
        data, sig = fetch(where), fetch(where + '.sig')
    else:
        data, sig = pathlib.Path(where).read_bytes(), pathlib.Path(where + '.sig').read_bytes()
    with tempfile.TemporaryDirectory() as d:
        p = pathlib.Path(d) / 'catalog.json'
        p.write_bytes(data)
        pathlib.Path(str(p) + '.sig').write_bytes(sig)
        if not sign.check(p, publics):
            raise Refused(f'{where}: its .sig does not check against the launcher\'s keys')
    return json.loads(data)


def lags(doc, publics, known=None):
    """(failures, remarks): each latest entry of a catalog against its repo's newest release. `known` caches newest()
    by (repo, prefix) across addresses."""
    known = {} if known is None else known
    fails, remarks = [], []

    def want(repo, prefix):
        if (repo, prefix) not in known:
            try:
                known[(repo, prefix)] = newest(repo, prefix, publics)
            except Refused as e:
                known[(repo, prefix)] = e
        return known[(repo, prefix)]

    entries = [(g['key'], g['repo'].split('/')[-1], g['tag_prefix'], g.get('latest')) for g in doc.get('games', [])
               if g.get('state') == 'released' and g.get('repo') and g.get('tag_prefix')]
    entries.append(('launcher', LAUNCHER_REPO, LAUNCHER_PREFIX, (doc.get('launcher') or {}).get('latest')))
    for key, repo, prefix, have in entries:
        w = want(repo, prefix)
        if isinstance(w, Refused):
            fails.append(f'{key}: {w}')
        elif w is None:
            if have is not None:
                fails.append(f'{key}: lists {have.get("tag")}, but {repo} has no release')
        elif have is None:
            fails.append(f'{key}: no latest entry; the newest release is {w["tag"]}')
        elif have.get('tag') != w['tag']:
            fails.append(f'{key}: lists {have.get("tag")}; the newest release is {w["tag"]}')
        elif have.get('files') != w['files']:
            fails.append(f'{key}: {w["tag"]} listed with other files, sizes or sums than the release has')
        elif have.get('notes') != w['notes']:
            remarks.append(f'{key}: {w["tag"]}: its notes differ from the release page (edited since)')
    return fails, remarks


def live(addresses, publics):
    """The live check; the exit status: 0 when every address's every latest is current."""
    known, bad = {}, False
    for where in addresses:
        try:
            doc = fetch_catalog(where, publics)
        except (Refused, OSError, ValueError) as e:
            print(f'catalog_latest: {where}: not read: {e}')
            bad = True
            continue
        fails, remarks = lags(doc, publics, known)
        for r in remarks:
            print(f'catalog_latest: {where}: {r}')
        for f in fails:
            print(f'catalog_latest: {where}: LAGS: {f}')
        if not fails:
            print(f'catalog_latest: {where}: revision {doc.get("revision")}, every latest entry current')
        bad = bad or bool(fails)
    return 1 if bad else 0


def launcher_sources(repo):
    return json.loads((repo / 'assets' / 'launcher' / 'family.json').read_text())['sources']


def launcher_keys(repo):
    return launcher_sources(repo).get('keys', [])


def main():
    repo = HERE.parent.parent
    if sys.argv[1:2] == ['--live']:
        addresses = sys.argv[2:] or launcher_sources(repo).get('catalog', [])
        sys.exit(live(addresses, launcher_keys(repo)))
    check_only = sys.argv[1:] == ['--check']
    if sys.argv[1:] and not check_only:
        sys.exit(__doc__)
    cat = repo / 'catalog' / 'games.json'
    before = cat.read_text()
    try:
        text, said = apply(before, launcher_keys(repo))
    except Refused as e:
        sys.exit(f'catalog_latest: {e}: nothing written')
    for s in said:
        print(f'catalog_latest: {s}')
    if not said:
        print('catalog_latest: every latest entry is current')
        return
    if not check_only:
        cat.write_text(raise_revision(text), newline='\n')


if __name__ == '__main__':
    main()
