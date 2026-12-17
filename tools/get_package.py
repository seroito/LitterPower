#!/usr/bin/env python3
"""Download the Max package of a build, check it and put it into the build folder for testing.

    tools/get_package.py RUN_ID               the package of this GitHub run becomes the current one
    tools/get_package.py --self-test

The current package is always in the same place (user, 2026-12-17; as in JamomaCore, with the checks of this script):

    build/ci-package/LitterPower              copy this folder into "Max 9/Packages"
    build/ci-package/LitterPower.zip          the same for macOS (keeps the bundles' permissions)
    build/ci-package/STATUS.txt               which build it is, and that its checks passed
    build/ci-package/old/RUN_ID/              the packages before it; nothing is deleted

Works in a new empty temporary folder: on 2026-12-15 an older LitterPower.zip left in the work
folder was unpacked instead of the new one. Checks before copying: sha256 against GitHub's
digest, tools/run_checks.py PACKAGE, and help, docs and extras equal to the commit of the build;
after copying: every file again (copies straight onto the NTFS drive were damaged once). The
current package is only moved away when the new one has passed everything.
Needs gh (logged in) and the commit of the build in the local repository.
"""
import argparse, filecmp, hashlib, io, json, os, re, shutil, subprocess, sys, tarfile, tempfile, time, zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = 'seroito/LitterPower'
BASE = os.path.join(ROOT, 'build', 'ci-package')
PARTS = ('LitterPower', 'LitterPower.zip', 'STATUS.txt')
SAME = [('Litter Power Help', 'help'), ('docs', 'docs'),
        ('Litter Power Extras', 'extras/Litter Power Extras')]


def files(top):
    return {os.path.relpath(os.path.join(d, f), top) for d, _, fs in os.walk(top) for f in fs}


def differences(a, b):
    """Names of files missing on one side or with other contents."""
    fa, fb = files(a), files(b)
    return sorted(fa ^ fb) + [f for f in sorted(fa & fb)
                              if not filecmp.cmp(os.path.join(a, f), os.path.join(b, f), shallow=False)]


def gh(path):
    return subprocess.run(['gh', 'api', 'repos/%s/actions/%s' % (REPO, path)], check=True, capture_output=True).stdout


def current_run(base):
    """The run number in STATUS.txt, or None without a current package."""
    if not any(os.path.lexists(os.path.join(base, p)) for p in PARTS):
        return None
    try:
        with open(os.path.join(base, 'STATUS.txt'), encoding='utf-8') as f:
            return re.search(r'\brun (\d+)', f.read()).group(1)
    except (OSError, AttributeError):
        sys.exit('%s: a package without a readable STATUS.txt; nothing done' % base)


def place(new, base, status):
    """Make the checked package in `new` the current one; the one before goes to old/RUN_ID."""
    old = current_run(base)
    keep = os.path.join(base, 'old', old) if old else None
    if keep and os.path.exists(keep):
        sys.exit('exists already, nothing done: ' + keep)
    os.makedirs(base, exist_ok=True)
    incoming = tempfile.mkdtemp(prefix='incoming-', dir=base)
    try:
        shutil.copytree(new, incoming, dirs_exist_ok=True)
        bad = differences(new, incoming)
        if bad:
            sys.exit('damaged copy in %s: %s' % (base, ', '.join(bad[:10])))
        with open(os.path.join(incoming, 'STATUS.txt'), 'w', encoding='utf-8') as f:
            f.write(status + '\n')
        if keep:
            os.makedirs(keep)
            for p in PARTS:
                if os.path.lexists(os.path.join(base, p)):
                    os.rename(os.path.join(base, p), os.path.join(keep, p))
        for p in PARTS:
            os.rename(os.path.join(incoming, p), os.path.join(base, p))
    finally:
        shutil.rmtree(incoming)


def get(run):
    if current_run(BASE) == str(run):
        sys.exit('run %d is the current package already, nothing done' % run)
    info = json.loads(gh('runs/%d' % run))
    if info['conclusion'] != 'success':
        sys.exit('run %d: %s' % (run, info['conclusion'] or info['status']))
    art = [a for a in json.loads(gh('runs/%d/artifacts' % run))['artifacts'] if a['name'] == 'LitterPower-package']
    if len(art) != 1 or not art[0].get('digest'):
        sys.exit('run %d: no LitterPower-package artifact with a digest' % run)
    data = gh('artifacts/%d/zip' % art[0]['id'])
    if 'sha256:' + hashlib.sha256(data).hexdigest() != art[0]['digest']:
        sys.exit('checksum differs from GitHub\'s; download again')
    with tempfile.TemporaryDirectory() as tmp:
        new, src = os.path.join(tmp, 'new'), os.path.join(tmp, 'src')
        os.makedirs(os.path.join(new, 'x'))
        zipfile.ZipFile(io.BytesIO(data)).extract('LitterPower.zip', new)
        zipfile.ZipFile(os.path.join(new, 'LitterPower.zip')).extractall(os.path.join(new, 'x'))
        os.rename(os.path.join(new, 'x', 'LitterPower'), os.path.join(new, 'LitterPower'))
        os.rmdir(os.path.join(new, 'x'))
        pkg = os.path.join(new, 'LitterPower')
        tar = subprocess.run(['git', '-C', ROOT, 'archive', info['head_sha']] + [s for s, _ in SAME],
                             check=True, capture_output=True).stdout
        tarfile.open(fileobj=io.BytesIO(tar)).extractall(src, filter='data')
        for s, p in SAME:
            bad = differences(os.path.join(src, s), os.path.join(pkg, p))
            if bad:
                sys.exit('%s: not those of commit %s: %s' % (p, info['head_sha'][:7], ', '.join(bad[:10])))
        if subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'run_checks.py'), pkg]).returncode:
            sys.exit('the checks of the package found problems; the current package stays')
        win = sum(f.endswith('.mxe64') for f in files(pkg))
        mac = sum(d.endswith('.mxo') for _, ds, _ in os.walk(pkg) for d in ds)
        status = 'READY: run %d, commit %s, %d Windows and %d macOS externals, all checks passed, downloaded %s' % (
            run, info['head_sha'][:7], win, mac, time.strftime('%Y-%m-%d'))
        place(new, BASE, status)
    print('%s\n%s' % (os.path.join(BASE, 'LitterPower'), status))


def self_test():
    with tempfile.TemporaryDirectory() as tmp:
        for d, text in (('a', 'one'), ('b', 'one'), ('c', 'two'), ('d', 'one')):
            os.mkdir(os.path.join(tmp, d))
            open(os.path.join(tmp, d, 'f'), 'w').write(text)
        open(os.path.join(tmp, 'd', 'g'), 'w').close()
        got = [differences(os.path.join(tmp, 'a'), os.path.join(tmp, x)) for x in 'bcd']
        # Two builds one after the other: the first one ends up in old/, the second one is current
        base = os.path.join(tmp, 'ci-package')
        for run in (111, 222):
            new = os.path.join(tmp, 'new%d' % run)
            os.makedirs(os.path.join(new, 'LitterPower'))
            for f in ('LitterPower/x', 'LitterPower.zip'):
                open(os.path.join(new, f), 'w').write(str(run))
            place(new, base, 'READY: run %d, test' % run)
        seen = {f: open(os.path.join(base, f)).read()[:15] for f in sorted(files(base))}
    if got != [[], ['f'], ['g']]:
        sys.exit('self-test failed: %r' % got)
    want = {'LitterPower.zip': '222', 'LitterPower/x': '222', 'STATUS.txt': 'READY: run 222,', 'old/111/LitterPower.zip': '111',
            'old/111/LitterPower/x': '111', 'old/111/STATUS.txt': 'READY: run 111,'}
    if seen != want:
        sys.exit('self-test failed: %r' % seen)
    print('self-test: ok')


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('run', type=int, nargs='?')
    ap.add_argument('--self-test', action='store_true')
    a = ap.parse_args()
    if a.self_test:
        self_test()
    elif a.run:
        get(a.run)
    else:
        ap.error('RUN_ID is needed')
