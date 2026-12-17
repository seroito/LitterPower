#!/usr/bin/env python3
"""Check (compile, nothing kept) every external listed in CMakeLists.txt with the local C compiler.

Max externals can only be *built* on macOS and Windows, but the Max SDK headers also
parse on Linux, which makes this a quick first check before pushing to CI.

    tools/check.py                 check everything, print a summary
    tools/check.py lp.abbie ...    check the named externals and show their messages
"""
import os, re, subprocess, sys, shlex
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SDK = os.path.join(ROOT, 'max-sdk-base', 'c74support')
CC = os.environ.get('CC', 'gcc')
BASE = [CC, '-fsyntax-only', '-std=gnu11', '-DLINUX_VERSION', '-D__MAX_MSP_OBJECT__',
        '-DLITTER_USE_OBEX=1', '-D__LITTER_UB__=1', '-DDENORM_WANT_FIX=1',
        '-DNO_TRANSLATION_SUPPORT=1', '-DC74_NO_DEPRECATION',
        '-Wall', '-Wno-multichar', '-Wno-unknown-pragmas', '-Wno-unused',
        '-Wno-comment', '-Wno-parentheses', '-Wno-misleading-indentation',
        '-Werror=implicit-function-declaration', '-Werror=incompatible-pointer-types',
        '-Werror=int-conversion', '-Werror=return-type', '-Werror=implicit-int',
        '-Werror=c11-c23-compat', '-Werror=vla', '-Werror=pointer-arith',
        '-I', SDK, '-I', SDK + '/max-includes', '-I', SDK + '/msp-includes',
        '-I', SDK + '/jit-includes', '-I', ROOT + '/LitterLib', '-I', ROOT + '/Discrete',
        '-I', ROOT + '/Mutators', '-I', ROOT + '/Utils', '-I', ROOT + '/Jitter']
# Format strings of post()/error() checked against their arguments (tools/fmtcheck.h)
# -Wformat-security as on GitHub's Ubuntu gcc (on by default there, not on Debian)
FMT = ['-include', os.path.join(ROOT, 'tools', 'fmtcheck.h'), '-Werror=format',
       '-Wformat-security', '-Werror=format-security', '-Wno-format-zero-length']

# Faults that stood unseen in the Windows warnings until 2026-12-15 (lbj.titi): a statement
# without effect (CLIP() instead of CLIP_ASSIGN()) and a variable used before it is set.
# The second one needs real compiling with optimization, not -fsyntax-only.
STRICT = ['-Wunused-value', '-Werror=unused-value', '-O1', '-Werror=uninitialized', '-Werror=maybe-uninitialized']

def targets():
    cm = open(os.path.join(ROOT, 'CMakeLists.txt')).read()
    out = []
    for m in re.finditer(r'^litter_external\((\S+)\s+STRINGS\s+(\S+)\s+SOURCES\s+(.*?)\)\s*$', cm, re.M):
        name, strings, rest = m.groups()
        jitter = bool(re.search(r'\bJITTER\b', rest)); rest = re.sub(r'\bJITTER\b', '', rest)
        srcs, _, defs = rest.partition('DEFS')
        out.append(dict(name=name, strings=strings, srcs=srcs.split(), defs=defs.split(), jitter=jitter))
    lib = re.search(r'add_library\(litterlib STATIC(.*?)\)', cm, re.S).group(1).split()
    return out, lib

def compile_one(src, defs):
    base = [f for f in BASE if f != '-fsyntax-only']
    cmd = base + FMT + STRICT + ['-D' + d for d in defs] + [
        '-c', os.path.join(ROOT, src), '-o', os.devnull]
    r = subprocess.run(cmd, capture_output=True, text=True)
    return r.returncode, r.stderr

def check(t):
    defs = t['defs'] + (['__NEED_JITTER_HEADERS__=1'] if t['jitter'] else [])
    rc, err = 0, ''
    for src in t['srcs'] + ['LitterLib/Strings/%s.c' % t['strings']]:
        if not os.path.exists(os.path.join(ROOT, src)):
            rc, err = 1, err + 'MISSING FILE: %s\n' % src; continue
        c, e = compile_one(src, defs)
        rc |= c; err += e
    return t['name'], rc, err
# Microsoft's compiler takes bit fields of enum and plain integer types as signed, gcc takes enums as unsigned:
# a 2-bit field holding 2 reads as -2 on Windows only (lp.i, "lines 2" and "trigrams 2", found 2026-12-17).
BITFIELD = re.compile(r'^[ \t]*(?:enum\s+\w+|e[A-Z]\w*|(?:signed\s+)?(?:int|long|short|char)|t_int\d+|SInt\d+)\s+\w+\s*:\s*\d+\s*[,;]', re.M)

def signed_bitfields(text):
    code = re.sub(r'/\*.*?\*/', lambda m: '\n' * m.group(0).count('\n'), text, flags=re.S)
    return [code[:m.end()].count('\n') + 1 for m in BITFIELD.finditer(code)]

def check_bitfields():
    tests = {'\teLineOpts\tlineOpts\t: 2;': 1, '\tenum A b : 3;': 1, '\tint x : 4,': 1, '\tBoolean a : 1;': 0, '\tunsigned x : 4;': 0,
             '\tcase A: x;': 0, '\teTriOpts\ttriOpts;': 0}
    wrong = [t for t, n in tests.items() if len(signed_bitfields(t)) != n]
    if wrong:
        print('bit field rule: self-test failed:', wrong); return 1
    bad = 0
    for folder in ('Chaos', 'Continuous', 'Discrete', 'Jitter', 'LitterLib', 'Mutators', 'Signals', 'Utils'):
        for f in sorted(os.listdir(os.path.join(ROOT, folder))):
            if f.endswith(('.c', '.h')):
                for n in signed_bitfields(open(os.path.join(ROOT, folder, f), encoding='utf-8', errors='replace').read()):
                    print('%s/%s:%d: signed bit field on Windows; use a plain field' % (folder, f, n)); bad += 1
    return bad


def main():
    tg, lib = targets()
    want = sys.argv[1:]
    fields = 0 if want else check_bitfields()
    items = [dict(name='LitterLib/' + os.path.basename(s), strings='abbie', srcs=[s], defs=[], jitter=False) for s in lib] + tg
    if want:
        items = [t for t in items if t['name'] in want or any(w in t['name'] for w in want)]
    with ThreadPoolExecutor(os.cpu_count()) as ex:
        res = list(ex.map(check, items))
    bad = 0
    for name, rc, err in res:
        ne = len(re.findall(r'\berror\b', err)); nw = len(re.findall(r'\bwarning:', err))
        if rc: bad += 1
        if want:
            print('=====', name, 'FAIL' if rc else 'ok'); print(err)
        elif rc or nw:
            print('%-28s %s  errors=%d warnings=%d' % (name, 'FAIL' if rc else 'ok  ', ne, nw))
    print('%d of %d failed' % (bad, len(res)))
    return 1 if bad or fields else 0

if __name__ == '__main__':
    if any(a.startswith('-') for a in sys.argv[1:]):
        sys.exit('unknown option\n' + __doc__)
    sys.exit(main())
