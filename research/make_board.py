"""Draws research/setups_board.html from setups/setups.ini: one card a setup, cells exactly as in the file.
Run: python research/make_board.py
Lines the mod ignores but the board uses, inside a [setup]:
  # what:   one line, what it is for        # covers: ...   # beats: what beats it   # tested: ...   # layout: from source | derived ...
"""
import html, os, re
LAB = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
E = html.escape


def read(path):
    out, d = [], None
    for l in open(path, encoding='utf-8'):
        l = l.strip()
        if l == '[setup]':
            d = {'order': [], 'notes': {}}; out.append(d); continue
        if d is None or not l: continue
        m = re.match(r'#\s*(\w+):\s*(.*)', l)
        if m: d['notes'][m[1]] = m[2]; continue
        if l[0] in '#;': continue
        k, v = [s.strip() for s in l.split('=', 1)]
        if k == 'do': d['order'].append(('do', v))
        elif k == 'cell':
            p = [s.strip() for s in v.split(',', 2)]
            d['order'].append(('cell', int(p[0]), int(p[1]), p[2] if len(p) > 2 else 'Block'))
        else: d[k] = v
    return out


def spot(v):   # anchor, dx, dy, ... -> anchor, x, y, rest
    p = [s.strip() for s in v.split(',')]
    return p[0], float(p[1]), float(p[2]), p[3:]


def cell_xy(anchor, start_x, c, r):   # the cell's left and bottom
    if anchor == 'ledge': return c * 10.0, r * 10.0            # (Final Destination's ledge is on a grid line)
    return (start_x // 10 + c) * 10.0, r * 10.0


def steve(x, y, face):
    f = 1 if face == 'out' else -1
    return ('<g class="steve" transform="translate(%g %g) scale(%d 1)">'
            '<rect x="-2.6" y="-6" width="5.2" height="6" class="s-leg"/><rect x="-3" y="-12.4" width="6" height="6.4" class="s-body"/>'
            '<rect x="-2.7" y="-18" width="5.4" height="5.4" class="s-head"/><rect x="0.9" y="-15.8" width="1" height="1" class="s-eye"/>'
            '<path d="M4.6 -9.4 l3.4 0 m-1.3 -1.3 l1.3 1.3 l-1.3 1.3" class="dir"/></g>') % (x, -y, f)


def foe(x, y, what):
    kind = what.split(':')[0]
    g = '<g class="foe" transform="translate(%g %g)">' % (x, -y)
    if kind == 'hang':   # (drawn holding the edge, where a hanging fighter is, whatever point the game drops him from)
        return ('<g class="foe"><path d="M0.2 0.4 L3.6 5.6" class="arm"/><circle cx="5" cy="2.6" r="2.9"/>'
                '<rect x="2.6" y="5.2" width="5" height="6.4" rx="2"/><path d="M4 11 V15.4 M6.3 11 V15.4" class="arm"/></g>')
    else:
        g += '<circle cx="0" cy="-13" r="3"/><rect x="-2.8" y="-10" width="5.6" height="6.2" rx="2"/><path d="M-1.4 -4 V0 M1.4 -4 V0" class="arm"/>'
    if kind == 'launch':
        p = what.split(':'); vx, vy = float(p[1]), float(p[2]); n = max((vx * vx + vy * vy) ** .5, .01); dx, dy = vx / n * 12, -vy / n * 12
        g += '<path d="M%.1f %.1f l%.1f %.1f" class="go" marker-end="url(#tip)"/>' % (4 if vx > 0 else -4, -8, dx, dy)
    if kind == 'fall': g += '<path d="M6 -10 v7" class="go" marker-end="url(#tip)"/>'
    return g + '</g>'


def card(n, d):
    anchor, sx, sy, rest = spot(d['start']); face = rest[0] if rest else 'out'
    cells = [(i, *cell_xy(anchor, sx, o[1], o[2])) for i, o in enumerate(o for o in d['order'] if o[0] == 'cell')]
    op = spot(d['opponent']) if 'opponent' in d else None
    high = op[2] if op and op[2] > 40 else 0
    if high: op = (op[0], op[1], 26.0, op[3])   # (far up: drawn lower, with the real height beside him)
    xs = [sx - 8, sx + 8] + [c[1] - 4 for c in cells] + [c[1] + 14 for c in cells]
    ys = [sy + 20, -12] + [c[2] - 4 for c in cells] + [c[2] + 13 for c in cells]
    if op: xs += [op[1] - 10, op[1] + 10]; ys += [op[2] - 6, op[2] + 25 if high else op[2] + 18]
    if anchor == 'ledge': xs += [-32, 14]
    x0, x1, y0, y1 = min(xs) - 2, max(xs) + 2, min(ys), max(ys)
    w, h = x1 - x0, y1 - y0
    if w < h * 1.7: x0 -= (h * 1.7 - w) / 2; x1 += (h * 1.7 - w) / 2; w = x1 - x0
    if w > h * 1.7: y1 += w / 1.7 - h; h = w / 1.7
    s = ['<svg viewBox="%.1f %.1f %.1f %.1f" role="img" aria-label="%s">' % (x0, -y1, w, h, E('Side view of ' + d['name']))]
    gx = int(x0 // 10) * 10
    s.append('<g class="grid">' + ''.join('<path d="M%d %.1f V%.1f"/>' % (g, -y1, -y0) for g in range(gx, int(x1) + 10, 10))
             + ''.join('<path d="M%.1f %d H%.1f"/>' % (x0, -g, x1) for g in range(int(y0 // 10) * 10, int(y1) + 10, 10)) + '</g>')
    if anchor == 'ledge':
        s.append('<path class="stage" d="M%.1f 0 H0 L-1.5 -0 L-1.5 4 L-9 12 L-20 %.1f H%.1f Z"/><path class="lip" d="M%.1f 0 H0"/>' % (x0 - 1, max(14, -y0 + 1), x0 - 1, x0 - 1))
    else:
        s.append('<rect class="stage" x="%.1f" y="0" width="%.1f" height="%.1f"/><path class="lip" d="M%.1f 0 H%.1f"/>' % (x0 - 1, w + 2, -y0 + 2, x0 - 1, x1 + 1))
    s.append(steve(sx, sy, face))
    steps, k, total = [], 0, len(d['order']) + 2
    for i, o in enumerate(d['order']):
        a = 100.0 * (i + .4) / total
        css.append('@keyframes k%d_%d{0%%,%.1f%%{opacity:0}%.1f%%,93%%{opacity:1}99%%,100%%{opacity:0}}' % (n, i, a, a + 4))
        css.append('@keyframes t%d_%d{0%%,%.1f%%{background:transparent}%.1f%%,%.1f%%{background:var(--now)}%.1f%%,100%%{background:transparent}}'
                   % (n, i, a, a + 2, a + 100.0 / total - 2, a + 100.0 / total))
        an = 'animation-name:%s%d_%d;animation-duration:%.1fs' % ('%s', n, i, total * .95)
        if o[0] == 'cell':
            _, x, y = cells[k]; k += 1
            s.append('<rect class="ghost" x="%g" y="%g" width="10" height="10"/>' % (x, -y - 10))
            s.append('<g class="blk" style="%s"><rect x="%g" y="%g" width="10" height="10"/></g>' % (an % 'k', x, -y - 10))
            s.append('<text class="num" x="%g" y="%g">%d</text>' % (x + 5, -y - 3.1, k))
            steps.append('<li style="%s"><b>%d</b>%s <span class="at">%d, %d</span></li>' % (an % 't', k, E(o[3]), o[1], o[2]))
        else:
            steps.append('<li class="do" style="%s"><b>&rsaquo;</b>%s</li>' % (an % 't', E(o[1])))
    if op: s.append(foe(op[1], op[2], op[3][1] if len(op[3]) > 1 else 'stand'))
    if high: s.append('<text class="up" x="%g" y="%g">from %g up</text>' % (op[1], -op[2] - 18, high))
    s.append('</svg>')
    t = d['notes']
    tm = '%d frames (%.1f s)' % (int(d['target']), int(d['target']) / 60) if 'target' in d else 'no time set'
    foe_text = ''
    if op: foe_text = '%s, %s%%' % ({'hang': 'hanging', 'fall': 'falling', 'stand': 'standing', 'launch': 'launched', 'shield': 'shielding'}[op[3][1].split(':')[0]], op[3][0])
    src = ' '.join('<a href="%s">%s</a>' % (E(u), E(re.sub(r'^https?://(www\.)?([^/]+).*', r'\2', u))) for u in d.get('source', '').split())
    return ('<article id="s%d"><header><span class="no">%d</span><div><h2>%s</h2><p class="sub">%s &middot; %s%s</p></div></header>'
            '<div class="pic">%s</div><ol>%s</ol><div class="txt"><p class="what">%s</p><p><i>Covers</i> %s</p><p><i>Beaten by</i> %s</p>'
            '<p><i>Tested</i> %s</p><p><i>Layout</i> %s %s</p></div></article>') % (
        n, n, E(d['name']), E(d['group']), tm, ' &middot; opponent ' + foe_text if foe_text else '', ''.join(s), ''.join(steps),
        E(t.get('what', d.get('hint', ''))), E(t.get('covers', '')), E(t.get('beats', '')), E(t.get('tested', '')), E(t.get('layout', '')), src)


CSS = '''
:root{--bg:#f3f4ef;--card:#fff;--ink:#20261f;--dim:#626b5f;--line:#d9ddd2;--stage:#8b9384;--lip:#3f6d2c;--sky:#eaf0f2;--blk:rgba(122,84,48,.62);--edge:#7a5430;--num:#241508;--foe:#c2413a;--steve:#14857f;--leg:#3d3f9c;--now:rgba(122,84,48,.16)}
@media(prefers-color-scheme:dark){:root{--bg:#151914;--card:#1e231d;--ink:#e9ece4;--dim:#9ea799;--line:#343b32;--stage:#4c5449;--lip:#7fbf5f;--sky:#171f24;--blk:rgba(201,150,98,.6);--edge:#d6a672;--num:#fff;--foe:#ef7c74;--steve:#3fb8b0;--leg:#7577d6;--now:rgba(214,166,114,.2)}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.5 system-ui,"Segoe UI",sans-serif}
main{max-width:1240px;margin:0 auto;padding:36px 20px 64px}h1{font-size:30px;line-height:1.15;margin:0 0 8px;text-wrap:balance}.lead{max-width:70ch;margin:0 0 8px;color:var(--dim)}
h3{margin:36px 0 12px;font-size:20px}.cards{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,380px),1fr));gap:18px;align-items:start}
article{background:var(--card);border:1px solid var(--line);border-radius:6px;overflow:hidden}header{display:flex;gap:12px;align-items:center;padding:14px 16px}
.no{flex:none;min-width:42px;height:42px;padding:0 6px;display:grid;place-items:center;background:var(--edge);color:var(--card);font-weight:700;font-size:21px;border-radius:3px}
h2{font-size:18px;line-height:1.25;margin:0}.sub{margin:2px 0 0;font-size:14px;color:var(--dim)}.pic{background:var(--sky);border-block:1px solid var(--line)}svg{display:block;width:100%;height:auto}
.grid path{stroke:var(--line);stroke-width:.25;fill:none}.stage{fill:var(--stage)}.lip{stroke:var(--lip);stroke-width:1.2}
.ghost{fill:none;stroke:var(--edge);stroke-width:.5;stroke-dasharray:1.4 1}.blk rect{fill:var(--blk);stroke:var(--edge);stroke-width:.6}.num{font:700 6px system-ui,"Segoe UI",sans-serif;text-anchor:middle;fill:var(--ink)}
.s-leg{fill:var(--leg)}.s-body{fill:var(--steve)}.s-head{fill:#b98563}.s-eye{fill:#222}.dir{stroke:var(--ink);stroke-width:.7;fill:none}
.up{font:600 4.4px system-ui,"Segoe UI",sans-serif;text-anchor:middle;fill:var(--ink)}.foe{fill:var(--foe)}.arm{stroke:var(--foe);stroke-width:1.7;fill:none;stroke-linecap:round}.go{stroke:var(--foe);stroke-width:.9;fill:none;stroke-dasharray:1.8 1.1}
.blk,li{animation-iteration-count:infinite;animation-timing-function:ease-out}
ol{list-style:none;margin:0;padding:10px 12px 4px;font-size:15px}li{padding:2px 6px;border-radius:3px;display:flex;gap:8px}li b{min-width:1.1em;text-align:center;color:var(--edge)}.do{color:var(--dim)}.at{margin-left:auto;color:var(--dim);font-variant-numeric:tabular-nums;font-size:13px}
.txt{padding:6px 18px 16px;font-size:15px}.txt p{margin:7px 0}.what{font-weight:600}.txt i{font-style:normal;color:var(--dim)}a{color:inherit}
@media(prefers-reduced-motion:reduce){.blk,li{animation:none!important}}
'''
css = []


def main():
    items = read(os.path.join(LAB, 'setups', 'setups.ini'))
    groups = []
    for d in items:
        if d['group'] not in groups: groups.append(d['group'])
    body = ''
    for g in groups:
        body += '<h3>%s</h3><div class="cards">%s</div>' % (E(g), ''.join(card(i + 1, d) for i, d in enumerate(items) if d['group'] == g))
    page = ('<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Steve block setups to choose from</title>'
            '<style>%s%s</style><svg width="0" height="0" style="position:absolute" aria-hidden="true"><marker id="tip" viewBox="0 0 6 6" refX="4" refY="3" markerWidth="4" markerHeight="4" orient="auto"><path d="M0 0L6 3L0 6Z" fill="var(--foe)"/></marker></svg>'
            '<main><h1>Steve block setups to choose from</h1><p class="lead">%d candidates on Final Destination. Blocks fill in playing order. Each grid square is one block; the numbers at the right of a step are its column and row in setups.ini. Teal is Steve, red is the opponent. Tell me the numbers to keep, change or drop.</p>%s</main></html>'
            ) % (CSS, ''.join(css), len(items), body)
    open(os.path.join(LAB, 'research', 'setups_board.html'), 'w', encoding='utf-8', newline='\n').write(page)
    print('%d setups drawn' % len(items))


main()
