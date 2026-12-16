#!/usr/bin/env python3
"""Does every message handler take what Max sends it? (2026-12-16)

Max calls a handler with the types it was registered with: A_FLOAT/A_DEFFLOAT arrive as a
double, A_LONG as a 64-bit integer, A_SYM as a pointer, A_GIMME as (symbol, count, atoms).
The (method) cast hides a wrong parameter type from the compiler. Found that way: the
Mutators' "rel" message, registered A_DEFFLOAT with a handler that took a float and so read
half of a double (delta emphasis 0.5 arrived as 0); earlier lp.norm's inlets and
lp.crabelms' set.

    tools/check_methods.py [-v] [names...]      default: every external in CMakeLists.txt
    tools/check_methods.py --self-test

The rules are in check_method_types.py (one file for all Max projects); this runs them on each
external's own sources, preprocessed with its defines. A_GIMME with a short count is only a
warning here (changing it was postponed by the user, see CLAUDE.md "Method signatures").
Warnings are listed with -v. Exit code 1 for errors.
"""
import os, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from check import ROOT, targets                            # noqa: E402
from check_method_types import check_code, self_test       # noqa: E402
from refpage_extract import PRE                            # noqa: E402



def own_code(src, defs):
    """Preprocessed text without the SDK's and the system's headers."""
    cmd = PRE + ['-E'] + ['-D' + d for d in defs] + [os.path.join(ROOT, src)]
    out, mine = [], False
    for line in subprocess.run(cmd, capture_output=True, text=True).stdout.splitlines():
        m = re.match(r'#\s*\d+\s+"([^"]+)"', line)
        if m:
            p = os.path.abspath(m.group(1))
            mine = p.startswith(ROOT + os.sep) and 'max-sdk-base' not in p
        elif mine and not line.startswith('#'):
            out.append(line)
    return '\n'.join(out)


def main():
    args = sys.argv[1:]
    if args == ['--self-test']:
        return self_test()
    verbose, args = '-v' in args, [a for a in args if a != '-v']
    if any(a.startswith('-') for a in args):
        print('unknown option: ' + ' '.join(args), file=sys.stderr)
        return 2
    tg, _ = targets()
    unknown = set(args) - {t['name'] for t in tg}
    if unknown:
        print('not in CMakeLists.txt: ' + ' '.join(sorted(unknown)), file=sys.stderr)
        return 2
    count, handlers = {'ERROR': 0, 'WARN': 0}, 0
    empty = []
    for t in tg:
        if args and t['name'] not in args:
            continue
        defs = t['defs'] + (['__NEED_JITTER_HEADERS__=1'] if t['jitter'] else [])
        problems, n, missing = check_code('\n'.join(own_code(s, defs) for s in t['srcs']), short_argc='WARN')
        handlers += n
        if n == 0:
            empty.append(t['name'])
        for level, _, text in problems:
            count[level] += 1
            if level == 'ERROR' or verbose:
                print('%-5s %s: %s' % (level, t['name'], text))
        for _, text in missing if verbose else []:
            print('note  %s: %s: handler not found, not checked' % (t['name'], text))
    if empty:
        print('no handlers found (check the sources by hand): ' + ' '.join(empty))
    print('%d handlers, %d error(s), %d warning(s)' % (handlers, count['ERROR'], count['WARN']))
    return 1 if count['ERROR'] or empty else 0


if __name__ == '__main__':
    sys.exit(main())
