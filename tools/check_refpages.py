#!/usr/bin/env python3
"""Does each external's reference page say what its code does? One file, oldbus (2026-12-19).

    check_refpages.py FOLDER...      (a folder per external: NAME.maxref.xml beside the C sources)
    check_refpages.py --self-test

Compared with the sources (plain Max SDK, also the old API: setup, addmess, addint, addfloat, addbang, addinx, addftx):
  - every message the code registers is on the page and every message on the page is registered ("signal" for an
    object with dsp64; methods Max calls itself, A_CANT, are not messages);
  - the values of each message: A_LONG = int, A_FLOAT = float, A_SYM = symbol, A_DEF... = optional; A_GIMME takes any;
  - the object's arguments (setup / class_new), unless it takes A_GIMME;
  - the number of inlets (dsp_setup N, or 1 + inlet_new/proxy_new/intin/floatin) and outlets (outlet_new, ...out);
  - the page's object name is the folder's, the XML is valid, every message has a digest.
Exit status 1 if anything differs, 2 for wrong usage.
"""
import os, re, sys
import xml.etree.ElementTree as ET

TYPE = {'A_LONG': 'int', 'A_DEFLONG': 'int', 'A_FLOAT': 'float', 'A_DEFFLOAT': 'float',
        'A_SYM': 'symbol', 'A_DEFSYM': 'symbol'}
PLAIN = {'addbang': ('bang', []), 'addint': ('int', ['A_LONG']), 'addfloat': ('float', ['A_FLOAT']),
         'addinx': ('int', ['A_LONG']), 'addftx': ('float', ['A_FLOAT'])}


def strip(code):
    return re.sub(r'//[^\n]*|/\*.*?\*/', ' ', code, flags=re.S)


def args_of(code, start):
    depth, k, cur, out = 0, start, '', []
    while k < len(code):
        ch = code[k]
        if ch == '(':
            depth += 1
            if depth == 1:
                k += 1
                continue
        elif ch == ')':
            depth -= 1
            if depth == 0:
                out.append(cur.strip())
                return out
        if ch == ',' and depth == 1:
            out.append(cur.strip())
            cur = ''
        else:
            cur += ch
        k += 1
    return out


def from_code(code):
    """messages {name: [types]}, object argument types or None for A_GIMME, inlets, outlets, has dsp64."""
    code = strip(code)
    msgs, objargs, dsp = {}, [], False
    for m in re.finditer(r'(?<![\w.>])(class_addmethod|addmess|class_new|setup|addbang|addint|addfloat|addinx|addftx)\s*\(', code):
        a, call = args_of(code, m.end() - 1), m.group(1)
        if call in PLAIN:
            if a and re.match(r'\(\s*method\s*\)', a[0]):
                name, types = PLAIN[call]
                msgs[name] = types
            continue
        if call in ('class_new', 'setup'):
            if len(a) < 2 or not re.match(r'\(\s*method\s*\)', a[1]):
                continue
            types = [t for t in a[5:] if re.fullmatch(r'A_[A-Z]+', t)]
            objargs = None if 'A_GIMME' in types else types
            continue
        at = 2 if call == 'class_addmethod' else 1
        if len(a) <= at or not re.match(r'\(\s*method\s*\)', a[at - 1]):
            continue
        name = a[at].strip('"')
        types = [t for t in a[at + 1:] if re.fullmatch(r'A_[A-Z]+', t)]
        if 'A_CANT' in types:
            dsp = dsp or name == 'dsp64'
            continue
        msgs[name] = types
    if dsp:
        msgs['signal'] = ['A_GIMME']
    m = re.search(r'\bdsp_setup\s*\([^,]+,\s*(\d+)\s*\)', code)
    inlets = int(m.group(1)) if m else 1 + len(re.findall(r'\b(?:inlet_new|proxy_new|intin|floatin)\s*\(', code))
    outlets = len(re.findall(r'\b(?:outlet_new|bangout|intout|floatout|listout)\s*\(', code))
    return msgs, objargs, inlets, outlets


def from_page(path):
    root = ET.parse(path).getroot()
    msgs = {}
    for m in root.iter('method'):
        msgs[m.get('name')] = ([(a.get('type'), a.get('optional') == '1') for a in m.iter('arg')],
                               (m.findtext('digest') or '').strip())
    objargs = [(a.get('type'), a.get('optional') == '1') for a in root.iter('objarg')]
    return root.get('name'), msgs, objargs, len(list(root.iter('inlet'))), len(list(root.iter('outlet')))


def compare(name, code, page):
    """Problems as text."""
    out = []
    msgs, objargs, inlets, outlets = from_code(code)
    pname, pmsgs, pobjargs, pinlets, poutlets = page
    if pname != name:
        out.append('the page is for "%s", the folder for "%s"' % (pname, name))
    for m in sorted(set(msgs) - set(pmsgs)):
        out.append('message "%s" is not on the page' % m)
    for m in sorted(set(pmsgs) - set(msgs)):
        out.append('message "%s" is on the page but the code has no such message' % m)
    for m in sorted(set(msgs) & set(pmsgs)):
        args, digest = pmsgs[m]
        if not digest:
            out.append('message "%s" has no digest' % m)
        types = msgs[m]
        if 'A_GIMME' in types:
            continue
        want = [(TYPE.get(t, t), t.startswith('A_DEF')) for t in types]
        if [t for t, _ in args] != [t for t, _ in want]:
            out.append('message "%s": the page says %s, the code takes %s'
                       % (m, ' '.join(t for t, _ in args) or 'no values', ' '.join(t for t, _ in want) or 'no values'))
        elif [o for _, o in args] != [o for _, o in want]:
            out.append('message "%s": optional values differ from the code' % m)
    if objargs is not None:
        want = [(TYPE.get(t, t), t.startswith('A_DEF')) for t in objargs]
        if [t for t, _ in pobjargs] != [t for t, _ in want]:
            out.append('arguments: the page says %s, the code takes %s'
                       % (' '.join(t for t, _ in pobjargs) or 'none', ' '.join(t for t, _ in want) or 'none'))
    if pinlets != inlets:
        out.append('the page lists %d inlet(s), the code makes %d' % (pinlets, inlets))
    if poutlets != outlets:
        out.append('the page lists %d outlet(s), the code makes %d' % (poutlets, outlets))
    return out


def check_folder(folder):
    name = os.path.basename(os.path.normpath(folder))
    page = os.path.join(folder, name + '.maxref.xml')
    if not os.path.isfile(page):
        return ['%s: no reference page %s.maxref.xml' % (folder, name)]
    code = ''
    for f in sorted(os.listdir(folder)):
        if f.endswith(('.c', '.cpp')):
            with open(os.path.join(folder, f), encoding='latin-1') as h:
                code += h.read() + '\n'
    if not code:
        return ['%s: no C source beside the page' % folder]
    try:
        parsed = from_page(page)
    except ET.ParseError as e:
        return ['%s: not valid XML: %s' % (page, e)]
    return ['%s: %s' % (page, p) for p in compare(name, code, parsed)]


SELF_CODE = '''void ext_main(void *r) {
    setup((t_messlist **) &c, (method) F_new, (method) F_free, (short) sizeof(F), 0L, A_LONG, A_DEFLONG, 0);
    addmess((method) F_assist, "assist", A_CANT, 0);
    addint((method) F_num); addbang((method) F_bang);
    addmess((method) F_speed, "speed", A_FLOAT, 0);
    addmess((method) F_rect, "flyrect", A_GIMME, 0);
    // addmess((method) F_old, "old", 0);
}
void *F_new(long n, long m) { x->o2 = outlet_new(x, 0L); x->o1 = outlet_new(x, 0L); }'''
SELF_PAGE = '''<c74object name="f"><inletlist><inlet id="0"/></inletlist><outletlist><outlet id="0"/><outlet id="1"/></outletlist>
<objarglist><objarg type="int" optional="0"/><objarg type="int" optional="1"/></objarglist><methodlist>
<method name="bang"><digest>b</digest></method><method name="int"><arglist><arg type="int" optional="0"/></arglist><digest>i</digest></method>
<method name="speed"><arglist><arg type="float" optional="0"/></arglist><digest>s</digest></method>
<method name="flyrect"><arglist><arg type="float" optional="0"/></arglist><digest>r</digest></method></methodlist></c74object>'''


def self_test():
    def run(code, page):
        root = ET.fromstring(page)
        msgs = {m.get('name'): ([(a.get('type'), a.get('optional') == '1') for a in m.iter('arg')],
                                (m.findtext('digest') or '').strip()) for m in root.iter('method')}
        parsed = (root.get('name'), msgs, [(a.get('type'), a.get('optional') == '1') for a in root.iter('objarg')],
                  len(list(root.iter('inlet'))), len(list(root.iter('outlet'))))
        return compare('f', code, parsed)
    cases = [   # (code, page, number of problems)
        (SELF_CODE, SELF_PAGE, 0),
        (SELF_CODE, SELF_PAGE.replace('<method name="bang"><digest>b</digest></method>', ''), 1),     # missing
        (SELF_CODE, SELF_PAGE.replace('</methodlist>', '<method name="old"><digest>o</digest></method></methodlist>'), 1),
        (SELF_CODE, SELF_PAGE.replace('<arg type="float" optional="0"/></arglist><digest>s', '<arg type="int" optional="0"/></arglist><digest>s'), 1),
        (SELF_CODE, SELF_PAGE.replace('<objarg type="int" optional="1"/>', ''), 1),                    # arguments
        (SELF_CODE, SELF_PAGE.replace('<outlet id="1"/>', ''), 1),                                     # outlets
        (SELF_CODE, SELF_PAGE.replace('<digest>i</digest>', '<digest></digest>'), 1),
        (SELF_CODE, SELF_PAGE.replace('name="f"', 'name="g"'), 1),
        ('void ext_main(void *r) { t_class *c = class_new("f~", (method)N, (method)dsp_free, 8, 0L, A_GIMME, 0);\n'
         'class_addmethod(c, (method)D, "dsp64", A_CANT, 0); class_addmethod(c, (method)C, "clear", 0); }\n'
         'void *N(t_symbol *s, long ac, t_atom *av) { dsp_setup((t_pxobject *)x, 3); outlet_new((t_object *)x, "signal"); }',
         '<c74object name="f"><inletlist><inlet/><inlet/><inlet/></inletlist><outletlist><outlet/></outletlist><methodlist>'
         '<method name="signal"><digest>s</digest></method><method name="clear"><digest>c</digest></method></methodlist></c74object>', 0),
        ('void ext_main(void *r) { t_class *c = class_new("f~", (method)N, (method)dsp_free, 8, 0L, A_GIMME, 0);\n'
         'class_addmethod(c, (method)D, "dsp64", A_CANT, 0); }\n'
         'void *N(t_symbol *s, long ac, t_atom *av) { dsp_setup((t_pxobject *)x, 3); outlet_new((t_object *)x, "signal"); }',
         '<c74object name="f"><inletlist><inlet/></inletlist><outletlist><outlet/></outletlist><methodlist>'
         '</methodlist></c74object>', 2),                                                              # signal, inlets
    ]
    wrong = 0
    for code, page, n in cases:
        got = run(code, page)
        if len(got) != n:
            wrong += 1
            print('WRONG (expected %d): %s' % (n, got))
    print('self-test: %d examples, %d wrong' % (len(cases), wrong))
    return 1 if wrong else 0


def main(args):
    if args == ['--self-test']:
        return self_test()
    if not args or any(a.startswith('-') or not os.path.isdir(a) for a in args):
        print(__doc__)
        return 2
    problems = [p for folder in args for p in check_folder(folder)]
    for p in problems:
        print(p)
    print('%d folder(s), %d problem(s)' % (len(args), len(problems)))
    return 1 if problems else 0


if __name__ == '__main__':
    sys.stdout.reconfigure(errors='replace')
    sys.exit(main(sys.argv[1:]))
