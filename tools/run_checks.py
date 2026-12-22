#!/usr/bin/env python3
"""Every check and test of this repository in one command: before each push here, and on GitHub (build.yml).

    tools/run_checks.py               sources, help files, tools, then all test programs
    tools/run_checks.py --quick       without the test programs (about a minute)
    tools/run_checks.py PACKAGE       only the checks of a built package (get_package.py runs these)
    tools/run_checks.py --self-test   what_failed() finds the fault line in a long output

Prints one line per command and the output of those that fail; exit status 1 if any fails. A script in tools/ with
a "--self-test" is found by itself; a new check goes into CHECKS, TESTS or PACKAGE. (User, 2026-12-16: all
checks, also the security check, are used always. Pattern: ag.granular.suite's scripts/run_checks.py.)
"""
import os, re, subprocess, sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOURCES = ['Chaos', 'Continuous', 'Discrete', 'Jitter', 'LitterLib', 'Mutators', 'Signals', 'Utils']
PATCHERS = ['Litter Power Help', 'Litter Power Extras', 'Litter Power Clippings', 'patchers']
CHECKS = [
    ['tools/check_injection.py'],                           # hidden instructions, planted commands, unpinned actions
    ['tools/check.py'],                                     # every unit compiles; format strings; bit fields
    ['tools/check_methods.py'],                             # handlers take what Max passes
    ['tools/check_argc.py'] + SOURCES,                      # no argument is read that was not sent
    ['tools/check_alloc_pairs.py'] + SOURCES,               # memory is freed by the family that allocated it
    ['tools/check_package.py'],                             # objects, files, menus, help and reference pages
    ['tools/check_docs.py'],                                # reference pages say what the code does
    ['tools/check_patcher_structure.py'] + PATCHERS,        # box ids, cords, text behind a panel
    ['tools/check_fonts.py'] + PATCHERS,                    # no Mac-only fonts (Geneva, Helvetica, ...)
    ['tools/check_media_refs.py', '--paths-only', 'Litter Power Help'],     # no path from someone's computer
    ['tools/check_links.py', 'Litter Power Help', 'Litter Power Extras', 'Litter Power Documentation', 'docs', 'patchers', 'notes'],
    ['tools/check_workflow.py', '.github/workflows/build.yml'],
    ['tools/check_restart_prompt.py'],
    ['tools/check_cli.py', 'tools', 'tests'],               # unknown options are refused
    ['tools/run_checks.py', '--self-test'],
]
TESTS = [
    ['tests/run_tests.py', '--self-test'],
    ['tests/every_object.py', '--self-test'],
    ['tests/run_tests.py'],
    ['tests/run_tests.py', '--sanitize'],                   # memory errors, undefined behaviour
    ['tests/every_object.py'],                              # create, run, delete each object: memory, leaks
    ['tests/fuzz.py', '--sanitize'],                        # extreme values: inf/NaN, memory
]
PACKAGE = [['tools/check_package.py', '--package'], ['tools/check_patcher_structure.py'], ['tools/check_links.py']]


def what_failed(text):
    """The end of the output; before it the lines that name the fault (a build prints many warnings after it).
    From TapTools-Max scripts/run_checks.py (2026-12-17)."""
    lines = text.splitlines()
    at = [i for i, line in enumerate(lines) if re.search(r'\berror:|FAILED|Failed\b|undefined reference|ERROR: |WRONG|FAIL\b', line)]
    near = sorted({j for i in at[:20] for j in range(i, min(i + 4, len(lines)))})
    return '\n'.join([lines[j][:400] for j in near] + ['...'] * bool(near)) + '\n' + text[-3000:]


def run(args):
    start = time.time()
    r = subprocess.run([sys.executable] + args, cwd=ROOT, stdin=subprocess.DEVNULL, capture_output=True, text=True, errors='replace')
    print('%s %4d s  %s' % ('ok  ' if r.returncode == 0 else 'FAIL', time.time() - start, ' '.join(args)[:100]), flush=True)
    if r.returncode:
        print(what_failed(r.stdout + r.stderr), flush=True)
    return r.returncode != 0


def self_tests():
    for name in sorted(os.listdir(os.path.join(ROOT, 'tools'))):
        if name.endswith('.py') and name != os.path.basename(__file__):
            with open(os.path.join(ROOT, 'tools', name), encoding='utf-8') as f:
                if "'--self-test'" in f.read().replace('"', "'"):
                    yield ['tools/' + name, '--self-test']


def self_test():
    long_tail = '\n'.join('warning %d' % i for i in range(3000))
    out = what_failed('start\nFAILED test_i: 3 wrong\n' + long_tail)
    ok = 'FAILED test_i' in out and len(out) < 5000 and not what_failed(long_tail).startswith('warning')
    print('self-test: %s' % ('ok' if ok else 'WRONG'))
    return 0 if ok else 1


def main(argv):
    if argv == ['--self-test']:
        return self_test()
    quick = argv == ['--quick']
    if not quick and (len(argv) > 1 or any(a.startswith('-') or not os.path.isdir(a) for a in argv)):
        print(__doc__)
        return 2
    if argv and not quick:
        todo = [c + [os.path.abspath(argv[0])] for c in PACKAGE]
    else:
        todo = list(self_tests()) + CHECKS + ([] if quick else TESTS)
    failed = sum([run(c) for c in todo])
    print('%d commands, %d failed' % (len(todo), failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
