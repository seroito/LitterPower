#!/usr/bin/env python3
"""Change the text of a comment in a patcher without overlaps (2026-11-26).

set_comment_text(patcher, box, text, widen_to=None) gives the comment its new text,
optionally widens it (up to the x coordinate widen_to), and recomputes its height from the
number of lines. If the comment grows, every visible box below it whose horizontal extent
overlaps the comment's moves down by the same amount, and so does a panel that encloses
the comment (it grows instead). A label standing in the row of a moved box, left or right of
it, moves too (lp.messages: the label "tell" stayed behind its text, user's finding TU-18).
Callers refit the windows afterwards
(fix_patchers.fit_windows). `tools/help_text.py --self-test` checks the rules.
"""
import math
import sys

ROW = 6.0                                                # boxes whose tops differ by less stand in one row


def lines_needed(text, width, size):
    per_line = max(1, int((width - 8.0) / (size * 0.55)))     # Arial: about 0.5-0.55 em per character
    return sum(max(1, math.ceil(len(par) / per_line))
               for par in text.replace('\r', '\n').split('\n'))


def set_comment_text(p, box, text, widen_to=None):
    x, y, w, h = box['patching_rect']
    size = float(box.get('fontsize') or p.get('default_fontsize') or 13.0)
    old_lines = box.get('linecount') or lines_needed(box.get('text', ''), w, size)
    line_h = max(size * 1.2, (h - 4.0) / old_lines)
    if widen_to and widen_to > x + w:
        w = widen_to - x
    n = lines_needed(text, w, size)
    nh = round(max(h if n <= old_lines else 0.0, n * line_h + 4.0), 3)
    box['text'] = text
    box['patching_rect'] = [x, y, w, nh]
    if n > 1 or 'linecount' in box:
        box['linecount'] = n
    delta = nh - h
    if delta <= 0:
        return 0.0
    bottom = y + h
    moved, still = [], []                                # boxes below: original y of the moved ones
    for e in p['boxes']:
        b = e['box']
        if b is box:
            continue
        bx, by, bw, bh = b['patching_rect']
        overlaps_x = bx < x + w and bx + bw > x
        if b['maxclass'] == 'panel' and bx <= x and by <= y and bx + bw >= x + w and by + bh >= bottom - 8:
            b['patching_rect'] = [bx, by, bw, bh + delta]          # enclosing panel grows
        elif overlaps_x and by >= bottom - 2:
            b['patching_rect'] = [bx, by + delta, bw, bh]
            if b['maxclass'] != 'panel':
                moved.append(by)
        elif b['maxclass'] == 'comment' and by >= bottom - 2 and not b.get('hidden'):
            still.append(b)
    for b in still:                                      # labels in the row of a moved box
        bx, by, bw, bh = b['patching_rect']
        if any(abs(by - my) <= ROW for my in moved):
            b['patching_rect'] = [bx, by + delta, bw, bh]
    return delta


def overlaps(p):
    """Pairs of box ids in this patcher level whose rectangles overlap (visible boxes, not
    panels, lines or the title's click area). Compare before and after a change: only new
    pairs are a problem, some overlaps are by design."""
    boxes = [e['box'] for e in p['boxes'] if not e['box'].get('hidden')
             and e['box']['maxclass'] not in ('panel', 'live.line', 'ubutton')]
    out = set()
    for i, a in enumerate(boxes):
        ax, ay, aw, ah = a['patching_rect']
        for b in boxes[i + 1:]:
            bx, by, bw, bh = b['patching_rect']
            if ax < bx + bw - 2 and bx < ax + aw - 2 and ay < by + bh - 2 and by < ay + ah - 2:
                out.add((a['id'], b['id']))
    return out


def self_test():
    def box(id, x, y, w, h, cls='comment', **more):
        return {'box': dict(id=id, maxclass=cls, patching_rect=[x, y, w, h], text='x', fontsize=13.0, **more)}
    p = {'boxes': [box('text', 100, 10, 200, 20), box('below', 100, 60, 200, 20), box('label', 10, 58, 50, 20),
                   box('other row', 10, 90, 50, 20), box('panel', 100, 55, 210, 30, 'panel'), box('above', 10, 10, 50, 20)]}
    d = set_comment_text(p, p['boxes'][0]['box'], 'word ' * 40)
    y = {e['box']['id']: e['box']['patching_rect'][1] for e in p['boxes']}
    want = {'text': 10, 'below': 60 + d, 'label': 58 + d, 'other row': 90, 'panel': 55 + d, 'above': 10}
    print('self-test: %s' % ('ok' if d > 0 and y == want else 'WRONG %s, expected %s' % (y, want)))
    return 0 if d > 0 and y == want else 1


if __name__ == '__main__':
    if sys.argv[1:] != ['--self-test']:
        print('usage: help_text.py --self-test (otherwise imported by other tools)', file=sys.stderr)
        sys.exit(2)
    sys.exit(self_test())
