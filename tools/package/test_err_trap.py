"""BT-109, BT-168: the release scripts never stop unsaid (tools/package/err_trap.sh; docs/launcher.md, When a build
stops). combined.sh, make_app.sh and make-appimage.sh are copied into a scratch tree and run with a stand-in git, cmake and signer on PATH, so
nothing is built, signed or notarized; each is made to fail inside a step:

- combined.sh: `git worktree add` fails (exit 3). Its log says the step and "combined.sh:<line>: stopped, exit 3".
- make_app.sh: the signer's check refuses (exit 1). Its log says "make_app.sh:<line>: stopped, exit 1".
- make_app.sh: the launcher's build fails with Ninja's words on stdout only (2.5.1's silent stop). Its log says the
  step, the build's last lines and the stop.
- make-appimage.sh: the launcher's build fails (exit 1). Its log says the step and "make-appimage.sh:<line>: stopped".

    python3 -I tools/package/test_err_trap.py
"""
import os
import shutil
import stat
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FAILS = []


def check(ok, what):
    print(('ok    ' if ok else 'FAIL  ') + what)
    if not ok:
        FAILS.append(what)


def tool(path, body):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text('#!/bin/bash\n' + body)
    path.chmod(path.stat().st_mode | stat.S_IXUSR)


def tree(t):
    for rel in ('tools/package/combined.sh', 'tools/package/err_trap.sh', 'tools/macos/make_app.sh',
                'tools/linux/make-appimage.sh'):
        (t / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / rel, t / rel)
    bin_ = t / 'bin'
    tool(bin_ / 'git', 'case "$1 $2" in "worktree add") echo "fatal: forced" >&2; exit 3 ;; esac\nexit 0\n')
    tool(bin_ / 'cmake', 'b=""; build=0\nwhile [ $# -gt 0 ]; do case "$1" in -B) b="$2"; shift ;; --build) build=1 ;; esac; shift; done\n'
                         'if [ "$build" = 1 ]; then echo "FAILED: src/frontend/forced.cpp.o"; echo "forced.cpp:1: error: forced"; '
                         'echo "ninja: build stopped: subcommand failed."; exit 1; fi\nmkdir -p "$b"\n')
    tool(t / 'extern/re-kit/tools/macos/sign_notarize.sh',
         '[ -n "${REFUSE:-}" ] && { echo "refused: forced" >&2; exit 1; }\n[ "$1" = check ] && { echo unsigned; exit 0; }\nexit 9\n')
    tool(t / 'tools/linux/get_appimage_tools.sh', 'exit 0\n')
    (t / 'prefix').mkdir(exist_ok=True)
    return bin_


def run(t, bin_, args, **more):
    env = dict(os.environ, PATH=f'{bin_}:/usr/bin:/bin', RE_ALLOW_UNSIGNED='1', **more)
    for k in ('RE_SIGN_IDENTITY', 'RE_NOTARY_PROFILE', 'MW3_SIGN_IDENTITY', 'MW3_NOTARY_PROFILE'):
        env.pop(k, None)
    return subprocess.run(['/bin/bash'] + args, cwd=t, env=env, capture_output=True, text=True, timeout=60)


def line_of(rel, text):
    for n, l in enumerate((ROOT / rel).read_text().splitlines(), 1):
        if text in l:
            return n
    raise SystemExit(f'{text!r} not in {rel}')


with tempfile.TemporaryDirectory() as d:
    t = Path(d)
    bin_ = tree(t)

    r = run(t, bin_, ['tools/package/combined.sh', 'mac', 'v9.9.9'])
    n = line_of('tools/package/combined.sh', 'git worktree add --detach')
    print(r.stderr, end='')
    check(r.returncode == 3, f'combined.sh exits with the failed command\'s 3 (got {r.returncode})')
    check('combined.sh: a clean worktree at v9.9.9\n' in r.stderr, 'combined.sh logs the step it was in')
    check(f'combined.sh:{n}: stopped, exit 3: git worktree add --detach' in r.stderr,
          f'combined.sh says its line {n} and the command that stopped it')

    r = run(t, bin_, ['tools/macos/make_app.sh'])
    print(r.stderr, end='')
    check(r.returncode != 0, f'make_app.sh fails (got {r.returncode})')
    check("make_app.sh: the launcher's build\n" in r.stderr, 'make_app.sh logs the step it was in')
    check('forced.cpp:1: error: forced' in r.stderr, "make_app.sh prints the build's own error")
    check("make_app.sh: the launcher's build failed (build-mac-pkg/build.log)" in r.stderr, 'make_app.sh says the build failed')
    check('make_app.sh: the app\n' not in r.stderr, 'make_app.sh stops at the build')

    r = run(t, bin_, ['tools/macos/make_app.sh'], REFUSE='1')
    n = line_of('tools/macos/make_app.sh', 'MODE=$("$SIGNER" check)')
    print(r.stderr, end='')
    check(r.returncode == 1, f'make_app.sh exits 1 when the signer refuses (got {r.returncode})')
    check(f'make_app.sh:{n}: stopped, exit 1: MODE=' in r.stderr, f'make_app.sh says its line {n} and the command that stopped it')

    r = run(t, bin_, ['tools/linux/make-appimage.sh', 'prefix', 'deps'])
    n = line_of('tools/linux/make-appimage.sh', 'cmake --build build-linux-pkg --target mw3launcher')
    print(r.stderr, end='')
    check(r.returncode == 1, f'make-appimage.sh exits with the build\'s 1 (got {r.returncode})')
    check("make-appimage.sh: the launcher's build\n" in r.stderr, 'make-appimage.sh logs the step it was in')
    check(f'make-appimage.sh:{n}: stopped, exit 1: cmake --build build-linux-pkg --target mw3launcher' in r.stderr,
          f'make-appimage.sh says its line {n} and the command that stopped it')
    check('make-appimage.sh: the AppDir\n' not in r.stderr, 'make-appimage.sh stops at the build')

print(f'{len(FAILS)} failed')
sys.exit(1 if FAILS else 0)
