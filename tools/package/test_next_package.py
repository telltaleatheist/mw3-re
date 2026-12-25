"""next_offer.py and check_paths.py --known, on made-up files.

    python3 -I tools/package/test_next_package.py
"""
import getpass
import hashlib
import json
import pathlib
import plistlib
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent


def run(tool, *args):
    return subprocess.run([sys.executable, '-I', str(HERE / tool), *map(str, args)], capture_output=True, text=True)


class NextPackage(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.d = pathlib.Path(t.name)

    def test_offer(self):
        parts = []
        for n, needs, unpacked in (('w', {'windows': '10.0.17763'}, {'windows-setup.exe': 3, 'windows.zip': 3}), ('l', {'linux': '2.38'}, {}),
                                   ('a', {'mac': '13.0'}, {'mac-arm64.dmg': 1}), ('i', {'mac': '13.10'}, {'mac-intel.dmg': 2})):
            (self.d / n).write_text(json.dumps({'needs': needs, 'unpacked': unpacked}))
            parts.append(self.d / n)
        to = self.d / 'launcher-next.json'
        self.assertNotEqual(run('next_offer.py', 'offer', to, *parts[:3]).returncode, 0)
        self.assertFalse(to.exists())
        self.assertEqual(run('next_offer.py', 'offer', to, *parts).returncode, 0)
        said = json.loads(to.read_text())
        self.assertIs(said['offer'], False)  # writing it offers nothing
        self.assertEqual(said['needs'], {'windows': '10.0.17763', 'linux': '2.38', 'mac': '13.10'})
        self.assertEqual(said['unpacked'], {'windows-setup.exe': 3, 'windows.zip': 3, 'mac-arm64.dmg': 1, 'mac-intel.dmg': 2})
        to.write_text(json.dumps({**said, 'offer': True, 'tag': 'v3.0.0'}))
        run('next_offer.py', 'offer', to, *parts)
        self.assertEqual((json.loads(to.read_text())['offer'], json.loads(to.read_text())['tag']), (True, 'v3.0.0'))

    def test_windows(self):
        """What the games list says Windows needs is what the Setup refuses by."""
        (self.d / 'x').write_bytes(b'x')
        self.assertEqual(run('next_offer.py', 'measured', 'windows', self.d, self.d / 'to').returncode, 0)
        needs = json.loads((self.d / 'to').read_text())['needs']['windows']
        setup = (HERE.parent / 'windows/installer.iss').read_text(encoding='utf-8')
        self.assertEqual(setup.count(f'#define MinWindows "{needs}"'), 1)
        self.assertEqual(setup.count('\nMinVersion={#MinWindows}\n'), 1)
        sys.path.insert(0, str(HERE))
        self.addCleanup(sys.path.remove, str(HERE))
        import next_offer
        (self.d / 'x').write_text(setup.replace('#define MinWindows ', '#define Other '))
        with self.assertRaises(SystemExit):
            next_offer.windows(self.d / 'x')

    def test_small(self):
        """The small packages' sums, of one release and for every file or none."""
        out, one = self.d / 'out', {'keeps': 'a' * 64}
        out.mkdir()
        systems = {'windows': ('windows-setup.exe', 'windows.zip'), 'linux': ('linux.AppImage',), 'mac-arm64': ('mac-arm64.dmg',), 'mac-intel': ('mac-intel.dmg',)}
        needs = {'windows': {'windows': '10.0'}, 'linux': {'linux': '2.35'}}
        sys.path.insert(0, str(HERE))
        self.addCleanup(sys.path.remove, str(HERE))
        import next_offer
        parts = []
        for s, files in systems.items():
            for n in files:
                (out / f'BattleTech-Launcher-v3.0.1-{n}').write_bytes(b'')
                small = (out / f'BattleTech-Launcher-v3.0.1-{n}').with_suffix('.update')
                with self.assertRaisesRegex(SystemExit, 'no small package'):
                    (self.d / 'said').write_text(json.dumps({n: one for n in files}))
                    next_offer.small_of(s, self.d / 'said', out)
                small.write_bytes(b'')
            parts.append(self.d / s)
            parts[-1].write_text(json.dumps({'needs': needs.get(s, {'mac': '13.0'}), 'unpacked': {} if s == 'linux' else {n: 1 for n in files}, 'small': next_offer.small_of(s, self.d / 'said', out)}))
        to = self.d / 'launcher-next.json'
        self.assertEqual(run('next_offer.py', 'offer', to, *parts).returncode, 0)
        self.assertEqual(json.loads(to.read_text())['small'], {'tag': 'v3.0.1', 'files': {n: one for f in systems.values() for n in f}})
        said = json.loads(parts[0].read_text())
        parts[0].write_text(json.dumps({**said, 'small': {**said['small'], 'tag': 'v3.0.0'}}))
        self.assertIn('one release', run('next_offer.py', 'offer', to, *parts).stderr)
        parts[0].write_text(json.dumps({k: v for k, v in said.items() if k != 'small'}))
        self.assertIn('every file or none', run('next_offer.py', 'offer', to, *parts).stderr)
        for p in parts:  # a release without them leaves none of the last one's
            p.write_text(json.dumps({k: v for k, v in json.loads(p.read_text()).items() if k != 'small'}))
        self.assertEqual(run('next_offer.py', 'offer', to, *parts).returncode, 0)
        self.assertNotIn('small', json.loads(to.read_text()))

    @unittest.skipUnless(sys.platform == 'darwin', "reads a Mac's programs")
    def test_mac(self):
        app = self.d / 'A.app/Contents'
        (app / 'MacOS').mkdir(parents=True)
        shutil.copy('/bin/ls', app / 'MacOS/Helper (Renderer)')  # needs this Mac's macOS
        for says, code in (('99.0', 0), ('10.0', 1)):
            (app / 'Info.plist').write_bytes(plistlib.dumps({'LSMinimumSystemVersion': says}))
            r = run('next_offer.py', 'measured', 'mac-intel', self.d, self.d / 'to')
            self.assertEqual((r.returncode, 'needs' in r.stderr + r.stdout), (code, True), r.stderr)

    def test_paths(self):
        folder, known = self.d / 'package', self.d / 'known'
        folder.mkdir()
        web = b'https://example.com/' + b'home/wallpaper\0'
        (folder / 'libcef.so').write_bytes(web)
        check = lambda *a: run('../deps/check_paths.py', folder, *a).returncode
        known.write_text(f'{hashlib.sha256(web).hexdigest()}  libcef.so\n')
        self.assertEqual((check(), check('--known', known)), (1, 0))
        (folder / 'libcef.so').write_bytes(web + b'x')  # its name is worth nothing
        self.assertEqual(check('--known', known), 1)
        name = web + getpass.getuser().encode()
        (folder / 'libcef.so').write_bytes(name)
        known.write_text(f'{hashlib.sha256(name).hexdigest()}  libcef.so\n')
        self.assertEqual(check('--known', known), 1 if len(getpass.getuser()) >= 4 else 0)


if __name__ == '__main__':
    unittest.main()
