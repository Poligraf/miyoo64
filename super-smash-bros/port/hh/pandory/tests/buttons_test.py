"""buttons_test.py <cabinet_test> [mutant]: the cabinet's keys (scancodes as SDL gives them) through the port's own event queue, pads,
menu and exit code, under qemu with the cabinet's libraries. cabinet_test.c prints each change of the two N64 pads. Exits with 1 on a failure."""
import concurrent.futures, os, re, shutil, subprocess, sys, tempfile
exe = os.path.abspath(sys.argv[1])
PDX = os.environ.get('PDX', '/opt/pandorydx')
P1 = dict(up=82, down=81, left=80, right=79, b1=4, b2=5, b3=6, b4=7, b5=8, b6=9, start=30, sel=12, sel_b=34)
P2 = dict(up=75, down=78, left=74, right=77, b1=14, b2=15, b3=16, b4=17, b5=18, b6=19, start=31, sel=38, sel_b=35)
A, B, CU, Z, R, L, START = 0x8000, 0x4000, 0x0008, 0x2000, 0x0010, 0x0020, 0x1000

def run(keys, ticks=200, data=None):
    d = data or tempfile.mkdtemp(prefix='ssb-btn-')
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='disk', SDL_DISKAUDIOFILE='/dev/null', TEST_TICKS=str(ticks), SSB64_DATA=d,
               SSB64_TESTKEYS=','.join(f'{t}:{sc}{"+" if dn else "-"}' for t, sc, dn in sorted(keys, key=lambda k: k[0])))
    try:
        p = subprocess.run(['qemu-arm-static', '-L', PDX + '/ports/.sysroot', '-E', f'LD_LIBRARY_PATH={PDX}/libraries_from_pandoradx', exe],
                           env=env, capture_output=True, text=True, timeout=12)
        out, rc = p.stdout + p.stderr, p.returncode
    except subprocess.TimeoutExpired as e:
        out, rc = (e.stdout or b'').decode() + '\nTIMEOUT', -1
    finally:
        if not data: shutil.rmtree(d, ignore_errors=True)
    ev = [(int(t), int(p), int(b, 16), int(x), int(y)) for t, p, b, x, y in re.findall(r'^ *(\d+) P(\d) ([0-9a-f]{4}) +(-?\d+) +(-?\d+)$', out, re.M)]
    return out, rc, ev

press = lambda sc, t, n=10: [(t, sc, 1), (t + n, sc, 0)]
tests = {}
def t(name):
    def w(f): tests[name] = f; return f
    return w

def one_key(player, key, want):
    """a single key, held 10 reads: its pad shows exactly `want`, once; the other pad nothing"""
    def f():
        out, rc, ev = run(press((P1, P2)[player - 1][key], 20))
        mine, other = [e[2:] for e in ev if e[1] == player], [e for e in ev if e[1] != player]
        if rc != 0: return f'exit code {rc}'
        if other: return f'the other player got {other}'
        if mine != [want, (0, 0, 0)]: return f'pad {mine}, wanted {want} and back'
    return f
for pl in (1, 2):
    for k, want in dict(up=(0, 0, 80), down=(0, 0, -80), left=(0, -80, 0), right=(0, 80, 0), b1=(A, 0, 0), b2=(B, 0, 0), b3=(CU, 0, 0),
                        b4=(Z, 0, 0), b5=(R, 0, 0), start=(START, 0, 0)).items():
        tests[f'P{pl} {k}'] = one_key(pl, k, want)

def b6(pl):
    m = (P1, P2)[pl - 1]
    out, rc, ev = run([(20, m['b6'], 1), (30, m['right'], 1), (40, m['right'], 0), (50, m['start'], 1), (70, m['start'], 0), (90, m['b6'], 0)])
    mine = [e[2:] for e in ev if e[1] == pl]
    if mine != [(0, 40, 0), (0, 0, 0), (L, 0, 0), (0, 0, 0)]: return f'pad {mine}'
tests['P1 b6: half stick, taunt'] = lambda: b6(1)
tests['P2 b6: half stick, taunt'] = lambda: b6(2)

def menu(keys_open, name):
    def f():   # opens, and the same closes it; nothing reaches the game
        out, rc, ev = run(keys_open(20) + keys_open(60), 160)
        if 'menu was open' not in out: return 'the menu did not open'
        if ev: return f'the game got {ev}'
        if rc != 0: return f'exit code {rc} {out[-200:]}'
    tests[name] = f
menu(lambda s: press(P1['start'], s, 8) + press(P2['start'], s + 3, 8), 'menu: 1+2')
menu(lambda s: press(P2['start'], s, 8) + press(P1['start'], s + 3, 8), 'menu: 2+1')
for n, sc in (('P1 Select (I)', 12), ('P1 Select (5)', 34), ('P2 Select (9)', 38), ('P2 Select (6)', 35)):
    menu(lambda s, sc=sc: press(sc, s, 5), 'menu: ' + n)

@t('menu: B (either player) closes, and the held button does nothing in the game')
def _():
    for m in (P1, P2):
        out, rc, ev = run(press(12, 20, 4) + [(40, m['b2'], 1), (110, m['b2'], 0)], 200)
        if 'menu was open' not in out or ev or rc: return f'rc {rc}, game got {ev}'
@t('menu: volume down two steps, kept in volume.cfg')
def _():
    d = tempfile.mkdtemp(prefix='ssb-btn-')
    k = press(12, 20, 4)
    for i in range(4): k += press(P1['down'], 40 + i * 10, 4)
    k += press(P1['left'], 90, 4) + press(P2['left'], 100, 4) + press(P1['b2'], 110, 4)
    out, rc, ev = run(k, 200, d)
    v = open(d + '/volume.cfg').read().strip() if os.path.exists(d + '/volume.cfg') else None
    shutil.rmtree(d)
    if v != '60' or 'volume 60' not in out: return f'volume.cfg {v}, {out[-120:]}'
@t('menu: EXIT GAME asks once more, then ends with code 0')
def _():
    k = press(12, 20, 4) + press(P1['up'], 40, 4) + press(P1['b1'], 50, 4) + press(P1['b1'], 60, 4)
    out, rc, ev = run(k, 300)
    if 'exit asked' not in out or rc != 0 or ev: return f'rc {rc}, {ev}, {out[-200:]}'
def quit_(pl):
    m = (P1, P2)[pl - 1]
    out, rc, ev = run([(20, m['start'], 1), (50, m['b4'], 1), (55, m['b4'], 0), (60, m['start'], 0)], 300)
    if 'exit asked' not in out or rc != 0: return f'rc {rc}, {out[-200:]}'
    if any(e[2] & Z for e in ev): return f'the shield reached the game: {ev}'
tests['P1 hold Start, button 4: quits, code 0'] = lambda: quit_(1)
tests['P2 hold Start, button 4: quits, code 0'] = lambda: quit_(2)
@t('Start of one and button 4 of the other: no quit; 4 pressed before Start: no quit')
def _():
    out, rc, ev = run([(20, 30, 1), (50, 17, 1), (55, 17, 0), (60, 30, 0), (80, 7, 1), (90, 30, 1), (120, 30, 0), (125, 7, 0)], 200)
    if 'exit asked' in out: return 'it quit'
@t('keys the cabinet has no use for do nothing')
def _():
    out, rc, ev = run(press(20, 20) + press(40, 40) + press(44, 60))
    if ev or 'menu was open' in out or rc: return f'{ev} rc {rc}'

with concurrent.futures.ThreadPoolExecutor(max(4, (os.cpu_count() or 4) - 4)) as ex:
    res = {n: ex.submit(f) for n, f in tests.items()}
    bad = 0
    for n, r in res.items():
        why = r.result()
        if why: bad += 1; print(f'FAIL {n}: {why}')
print(f'buttons {"FAILED: " + str(bad) + " of" if bad else "ok:"} {len(tests)} checks')
sys.exit(1 if bad else 0)
