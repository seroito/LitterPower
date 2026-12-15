#!/usr/bin/env python3
"""Download the Max package of a build, check it and put it into a folder for testing.

    tools/get_package.py RUN_ID TARGET_DIR    makes TARGET_DIR/LitterPower-package-RUN_ID with
                                              LitterPower/ (unpacked) and LitterPower.zip
    tools/get_package.py --self-test

Works in a new empty temporary folder: on 2026-12-15 an older LitterPower.zip left in the work
folder was unpacked instead of the new one. Checks before copying: sha256 against GitHub's
digest, tools/check_package.py, and help, docs and extras equal to the commit of the build;
after copying: every file again (copies straight onto the NTFS drive were damaged once).
Needs gh (logged in) and the commit of the build in the local repository. Never overwrites.
"""
import argparse, filecmp, hashlib, io, json, os, shutil, subprocess, sys, tarfile, tempfile, zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = 'seroito/LitterPower'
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


def get(run, target):
    if not os.path.isdir(target):
        sys.exit('no such folder: ' + target)
    out = os.path.join(target, 'LitterPower-package-%d' % run)
    if os.path.exists(out):
        sys.exit('exists already, nothing done: ' + out)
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
        if subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'check_package.py'), '--package', pkg]).returncode:
            sys.exit('check_package.py found problems')
        shutil.copytree(new, out)
        bad = differences(new, out)
        if bad:
            sys.exit('damaged copy in %s: %s' % (out, ', '.join(bad[:10])))
        ext = [f.rsplit('.', 1)[1] for f in files(pkg) if f.endswith('.mxe64')]
        mac = sum(d.endswith('.mxo') for _, ds, _ in os.walk(pkg) for d in ds)
    print('%s: commit %s, %d Windows and %d macOS externals, checked' % (out, info['head_sha'][:7], len(ext), mac))


def self_test():
    with tempfile.TemporaryDirectory() as tmp:
        for d, text in (('a', 'one'), ('b', 'one'), ('c', 'two'), ('d', 'one')):
            os.mkdir(os.path.join(tmp, d))
            open(os.path.join(tmp, d, 'f'), 'w').write(text)
        open(os.path.join(tmp, 'd', 'g'), 'w').close()
        got = [differences(os.path.join(tmp, 'a'), os.path.join(tmp, x)) for x in 'bcd']
    if got != [[], ['f'], ['g']]:
        sys.exit('self-test failed: %r' % got)
    print('self-test: ok')


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('run', type=int, nargs='?')
    ap.add_argument('target', nargs='?')
    ap.add_argument('--self-test', action='store_true')
    a = ap.parse_args()
    if a.self_test:
        self_test()
    elif a.run and a.target:
        get(a.run, a.target)
    else:
        ap.error('RUN_ID and TARGET_DIR are needed')
