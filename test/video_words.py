"""The recorder's reading of sequences, clip files and index lines, without the game: python test/video_words.py"""
import os, sys, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools', 'record'))
import record as r
assert r.presses_of('0:X/5 4:Y+B/4 100 # end\n 10:A') == [(0, 5, ['X']), (9, 4, ['Y', 'B']), (123, 8, ['A'])]
for bad in ('@fight 0:X', '100', '0:X/'):
    try: r.presses_of(bad); raise SystemExit('taken: ' + bad)
    except r.Fail: pass
assert r.index_line('nil2 | 1 | nil2.seq', None) == ('nil2', '1', 'nil2.seq', '')
assert r.index_line('a/b.seq, 3', None) == ('b', '3', 'a/b.seq', '')
assert r.index_line('x\tNIL 4\tx.seq\t--quality 60', None) == ('x', 'NIL 4', 'x.seq', '--quality 60') and r.drill_number('nil 4', None) == 3
with tempfile.TemporaryDirectory() as d:
    open(d + '/a.seq', 'w').write('20:SRIGHT+A/3 100 0:X/5 4:Y+B/4')
    open(d + '/a.txt', 'w').write('title = T\nfirst = 2\nlabel B = Special\nat 9 =\nat 16 = Landed\nbar = left\n')
    c = r.Clip(d + '/a.seq', d + '/a.txt')
    assert (c.zero, c.rows, c.holds, c.caps, c.last_key) == (123, ['Jump', 'Special'], [(0, 0, 5), (0, 9, 4), (1, 9, 4)], {0: 'Jump, held 5 frames', 16: 'Landed'}, 13), vars(c)
    assert r.Clip(d + '/a.seq', None).rows == ['Stick right', 'Attack', 'Jump', 'Block']
print('ok')
