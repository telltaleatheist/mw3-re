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
