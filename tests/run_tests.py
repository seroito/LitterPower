#!/usr/bin/env python3
"""Build and run the test programs in tests/ (Linux or macOS, gcc or clang; no Max needed).

    tests/run_tests.py              every tests/test_*.c
    tests/run_tests.py poppy        the tests whose file name contains "poppy"
    tests/run_tests.py --sanitize   the same with AddressSanitizer and UndefinedBehaviorSanitizer:
                                    reading or writing outside memory, signed overflow, ... fail the test
                                    (2026-12-17; found the faults of lp.i). Counter-test: --self-test

A test program #includes the real source of one external (so it reaches its static
functions) and starts with a line naming that external:

    // object: lp.poppy~

The runner takes the external's string table and defines from CMakeLists.txt, compiles the
test with LitterLib and tests/maxstubs.c (simple stand-ins for the Max functions the tests
need) and generates aborting stubs for every other Max function the code refers to; a test
that reaches one of those stops with "max stub called: <name>". Exit status 0 if every test
program returned 0.

Idea from JamomaMax3 (2026-11-26): keep the test programs in the repository and run them on
CI, instead of throw-away programs in a scratch folder.
"""
import os, re, signal, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import check                                                    # noqa: E402  (flags, CMake parser)

CC = os.environ.get('CC', 'gcc')
FLAGS = [f for f in check.BASE[1:] if f != '-fsyntax-only'] + [
    '-O1', '-g', '-fno-strict-aliasing', '-I', HERE, '-I', ROOT]
UNDEF = re.compile(r"undefined reference to [`']([^'`]+)'|\"_?([A-Za-z_]\w*)\", referenced from")
LINK = []

# A report ends the program with an error (no-recover): in the first trial the undefined behaviour messages
# stood in the output of tests that passed, and nobody saw them.
SANITIZE = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']


def sanitize():
    """Build everything from now on with the memory and undefined behaviour checks."""
    FLAGS.extend(SANITIZE)
    LINK.extend(SANITIZE)


def options(doc, known):
    """The command line: (set of options, names). Unknown options end the program."""
    opts = {a for a in sys.argv[1:] if a.startswith('-')}
    if opts - set(known):
        sys.exit('unknown option: %s\n%s' % (' '.join(sorted(opts - set(known))), doc))
    return opts, [a for a in sys.argv[1:] if not a.startswith('-')]


def build(test, target, lib, work):
    exe = os.path.join(work, os.path.basename(test)[:-2])
    defs = ['-D' + d for d in target['defs']] + (
        ['-D__NEED_JITTER_HEADERS__=1'] if target['jitter'] else [])
    objs = []
    # The object's further sources (e.g. imLib.c, scampLib.c); the first one is included by
    # the test program itself
    extra = [os.path.join(ROOT, s) for s in target['srcs'][1:]]
    for src in [test, os.path.join(HERE, 'maxstubs.c'),
                os.path.join(ROOT, 'LitterLib', 'Strings', target['strings'] + '.c')] + \
            extra + [os.path.join(ROOT, s) for s in lib]:
        obj = os.path.join(work, '%d_%s.o' % (len(objs), os.path.basename(src)))
        r = subprocess.run([CC, '-c'] + FLAGS + defs + [src, '-o', obj],
                           capture_output=True, text=True)
        if r.returncode:
            return None, r.stderr
        objs.append(obj)
    stubs_c = os.path.join(work, 'autostubs.c')
    names = set()
    for _ in range(3):                              # link; stub what is missing; link again
        with open(stubs_c, 'w') as f:
            f.write('#include <stdio.h>\n#include <stdlib.h>\n')
            for n in sorted(names):
                f.write('void %s(void) { fprintf(stderr, "max stub called: %s\\n"); abort(); }\n'
                        % (n, n))
        stubs_o = stubs_c[:-2] + '.o'
        subprocess.run([CC, '-c', stubs_c, '-o', stubs_o], check=True)
        r = subprocess.run([CC] + LINK + objs + [stubs_o, '-o', exe, '-lm'],
                           capture_output=True, text=True)
        if r.returncode == 0:
            return exe, ''
        missing = {a or b for a, b in UNDEF.findall(r.stderr)} - names
        if not missing:
            return None, r.stderr
        names |= missing
    return None, r.stderr


def run_one(test, by_name, lib, work):
    """(passed, output) of one test program."""
    with open(test, encoding='utf-8') as f:
        m = re.search(r'^//\s*object:\s*(\S+)', f.read(), re.M)
    if not m or m.group(1) not in by_name:
        return False, 'no "// object: <external from CMakeLists.txt>" line'
    work = tempfile.mkdtemp(dir=work)
    exe, err = build(test, by_name[m.group(1)], lib, work)
    if exe is None:
        return False, 'build\n' + err[-3000:]
    # Tests do not free their objects; leaks are the subject of every_object.py
    env = dict(os.environ, ASAN_OPTIONS='detect_leaks=0')
    try:
        r = subprocess.run([exe], capture_output=True, text=True, errors='replace', timeout=300, env=env)
    except subprocess.TimeoutExpired:
        return False, 'did not end within 300 seconds'
    out = (r.stdout + r.stderr).strip()
    if r.returncode < 0:
        out += '\nstopped by signal %d (%s)' % (-r.returncode, signal.strsignal(-r.returncode))
    return r.returncode == 0, out


def self_test():
    """The memory checks must find planted faults, or their "ok" means nothing."""
    sanitize()
    plants = {'fine': 'return a[c + 6] = 0;', 'past the end': 'return a[c + 7];',
              'signed overflow': 'return (2147483647 + c) == 5;', 'shift of a negative value': 'return (-c << 3) == 5;'}
    bad = 0
    with tempfile.TemporaryDirectory() as work:
        for name, code in plants.items():
            src, exe = os.path.join(work, 'p.c'), os.path.join(work, 'p')
            with open(src, 'w') as f:
                f.write('#include <stdlib.h>\nint main(int c, char** v) { int* a = calloc(8, sizeof(int)); (void) v; (void) a; %s }\n' % code)
            subprocess.run([CC] + LINK + ['-std=gnu11', '-w', src, '-o', exe], check=True)
            found = subprocess.run([exe], capture_output=True, env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0')).returncode != 0
            if found != (name != 'fine'):
                print('self-test FAILED:', name)
                bad += 1
    print('self-test: %d of %d wrong' % (bad, len(plants)))
    return 1 if bad else 0


def main():
    opts, want = options(__doc__, ['--sanitize', '--self-test'])
    if '--self-test' in opts:
        return self_test()
    if '--sanitize' in opts:
        sanitize()
    tests = sorted(os.path.join(HERE, f) for f in os.listdir(HERE)
                   if f.startswith('test_') and f.endswith('.c')
                   and (not want or any(w in f for w in want)))
    if not tests:
        print('no test program of that name')
        return 1
    targets, lib = check.targets()
    by_name = {t['name']: t for t in targets}
    failed = 0
    with tempfile.TemporaryDirectory() as work, ThreadPoolExecutor(os.cpu_count()) as ex:
        for test, (ok, out) in zip(tests, ex.map(lambda t: run_one(t, by_name, lib, work), tests)):
            failed += not ok
            print('%-5s %s' % ('ok' if ok else 'FAIL', os.path.basename(test)), flush=True)
            if out and (not ok or want):
                print('      ' + out[-6000:].replace('\n', '\n      '))
    print('%d of %d test programs failed' % (failed, len(tests)))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
