#!/usr/bin/env python3
"""Range mode menu on the main page of the lp.qvvv~ and lp.qvvvl~ help (2026-12-16).

The messages stet, clip, wrap and reflect were only in See also > "More Messages", so the
user did not find them (test T4-09). Adds a visible menu left of the object and a line of
text; windows refitted. Safe to rerun (does nothing if the menu is there).
tools/make_help64.py runs it for lp.qvvvl~.

    tools/add_range_menu.py [files...]     default: both help files
"""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fix_patchers                                             # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FILES = [os.path.join(ROOT, 'Litter Power Help', n + '.maxhelp') for n in ('lp.qvvv~', 'lp.qvvvl~')]
ITEMS = ['stet', ',', 'clip', ',', 'wrap', ',', 'reflect']
TEXT = 'Range: stet (default) can exceed +/-1; clip, wrap and reflect keep the signal within it.'


def add(path):
    with open(path, encoding='utf-8') as f:
        d = json.load(f)
    p = d['patcher']
    boxes = [e['box'] for e in p['boxes']]
    name = os.path.basename(path)[:-len('.maxhelp')]
    if any(b['maxclass'] == 'umenu' and b.get('items') == ITEMS for b in boxes):
        return False
    obj = next(b for b in boxes if b['maxclass'] == 'newobj' and b.get('text') == name)
    nn = next(b for b in boxes if b['maxclass'] == 'comment' and 'NN factor' in b.get('text', '')
              and b['patching_rect'][1] < obj['patching_rect'][1])
    ids = [int(b['id'][4:]) for b in boxes if b['id'][4:].isdigit()]
    menu, label, note = ('obj-%d' % (max(ids) + k) for k in (1, 2, 3))
    y = obj['patching_rect'][1]
    font = dict(fontname='Arial', fontsize=13.0)
    look = {k: nn[k] for k in ('textcolor',) if k in nn}
    nx, _, nw, _ = nn['patching_rect']
    p['boxes'] += [
        {'box': dict(font, id=menu, maxclass='umenu', numinlets=1, numoutlets=3, items=ITEMS,
                     outlettype=['int', '', ''], types=[], labelclick=1, parameter_enable=0,
                     patching_rect=[20.0, y - 48.0, 100.0, 24.0])},
        {'box': dict(font, id=label, maxclass='comment', numinlets=1, numoutlets=0,
                     text='Range mode:', patching_rect=[18.0, y - 73.0, 110.0, 23.0], **look)},
        {'box': dict(font, id=note, maxclass='comment', numinlets=1, numoutlets=0, text=TEXT,
                     # below the NN text, above the cord to the scopes (39 px below the object's top)
                     patching_rect=[nx, y + 13.0, nw, 23.0], **look)}]
    p['lines'].append({'patchline': {'source': [menu, 1], 'destination': [obj['id'], 0]}})
    fix_patchers.fit_windows(d)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(d, f, indent='\t', ensure_ascii=False)
        f.write('\n')
    return True


if __name__ == '__main__':
    if any(a.startswith('-') for a in sys.argv[1:]):
        sys.exit('usage: add_range_menu.py [files...]')
    for path in sys.argv[1:] or FILES:
        print('%-24s %s' % (os.path.basename(path), 'menu added' if add(path) else 'has the menu'))
