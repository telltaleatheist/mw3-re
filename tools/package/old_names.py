"""Byte copies of a release's files under the old names released copies still ask for (tools/package/old_names.txt;
docs/release.md, Old names). Run on a release folder before extern/re-kit/tools/list/sums.py, so SHA256SUMS lists both names.

    python3 -I tools/package/old_names.py <folder>          make the copies
    python3 -I tools/package/old_names.py --check <folder>  after sums.py: every new name has its old-name copy, the
                                                            same bytes, both listed in SHA256SUMS (exit 1 otherwise)

A portable zip (<zip>-portable.zip) takes no old name: it is for people, and no released copy asks for it.
"""
import hashlib
import pathlib
import shutil
import sys


def digest(p):
    h = hashlib.sha256()
    with p.open('rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def pairs(list_file):
    out = []
    for line in list_file.read_text(encoding='utf-8').splitlines():
        line = line.strip()
        if not line or line.startswith('#'):
            continue
        new, old = line.split()
        out.append((new, old))
    return out


def takes_old_name(p):
    """A release file that gets an old-name copy: every file but the portable zip (docs/windows.md, Packaging)."""
    return p.is_file() and not p.name.endswith('-portable.zip')


def check(folder):
    sums = {}
    listed = folder / 'SHA256SUMS'
    if listed.is_file():
        for line in listed.read_text(encoding='utf-8').splitlines():
            if '  ' in line:
                h, n = line.split('  ', 1)
                sums[n] = h
    bad = []
    for new, old in pairs(pathlib.Path(__file__).with_name('old_names.txt')):
        found = sorted(p for p in folder.iterdir() if takes_old_name(p) and p.name.startswith(new))
        if not found:
            bad.append(f'no file named {new}*')
        for f in found:
            copy = folder / (old + f.name[len(new):])
            h = digest(f)
            if not copy.is_file():
                bad.append(f'{copy.name} is missing (the old name of {f.name})')
            elif digest(copy) != h:
                bad.append(f'{copy.name} differs from {f.name}')
            for n in (f.name, copy.name):
                if sums.get(n) != h:
                    bad.append(f'SHA256SUMS does not list {n} with its sum')
    for b in bad:
        print(b)
    print(f'{folder}: old names ' + ('ok' if not bad else f'{len(bad)} problems'))
    return not bad


def main():
    if len(sys.argv) == 3 and sys.argv[1] == '--check':
        sys.exit(0 if check(pathlib.Path(sys.argv[2])) else 1)
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    folder = pathlib.Path(sys.argv[1])
    made = 0
    for new, old in pairs(pathlib.Path(__file__).with_name('old_names.txt')):
        for f in sorted(p for p in folder.iterdir() if takes_old_name(p) and p.name.startswith(new)):
            copy = folder / (old + f.name[len(new):])
            shutil.copyfile(f, copy)
            if digest(copy) != digest(f):
                sys.exit(f'{copy}: the copy does not match {f.name}')
            print(f'{copy.name}: a copy of {f.name}')
            made += 1
    print(f'{folder}: {made} old-name copies')


if __name__ == '__main__':
    main()
