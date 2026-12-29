"""check_shot.py <shot.ppm> <WxH> <the log's display line> <expected "n:WxH" | "fit:WxH" | "stretch:WxH">"""
import sys
path, size, line, want = sys.argv[1:5]
W, H = map(int, size.split('x'))
kind, dst = want.split(':')
dw, dh = map(int, dst.split('x'))
try:
    d = open(path, 'rb').read()
except OSError as e:
    print(f'FAIL {size} {kind}: no picture ({e}); log: {line}'); sys.exit(1)
head, d = d[:d.index(b'255\n') + 4], d[d.index(b'255\n') + 4:]
bad = []
if head.split()[1:3] != [str(W).encode(), str(H).encode()]: bad.append(f'picture is {head.split()[1:3]}')
if f'({dw}x{dh})' not in line: bad.append(f'log says "{line}"')
x0, y0 = (W - dw) // 2, (H - dh) // 2
px = lambda x, y: d[(y * W + x) * 3:(y * W + x) * 3 + 3]
src = lambda x, y: bytes(((x * 7 + y * 3) & 255, (x ^ y) & 255, (y * 5 + 40) & 255))   # panel_test.c's picture
if not bad:
    if kind.isdigit():
        n = int(kind); wrong = 0
        for y in range(H):
            sy = (y - y0) // n
            for x in range(W):
                inside = x0 <= x < x0 + dw and y0 <= y < y0 + dh
                if px(x, y) != (src((x - x0) // n, sy) if inside else b'\0\0\0'): wrong += 1
        if wrong: bad.append(f'{wrong} pixels are not the {n} x {n} blocks')
    else:   # the edges are where they should be, the outside is black
        for x, y in ((x0 + dw // 2, y0), (x0 + dw // 2, y0 + dh - 1), (x0, y0 + dh // 2), (x0 + dw - 1, y0 + dh // 2)):
            if px(x, y) == b'\0\0\0': bad.append(f'black at {x},{y}')
        if x0 > 0 and px(x0 - 1, H // 2) != b'\0\0\0': bad.append('not black beside it')
print(('FAIL ' if bad else 'ok   ') + f'{size}: {line}' + (' | ' + '; '.join(bad) if bad else ''))
sys.exit(1 if bad else 0)
