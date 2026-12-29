"""fight_test.py <build/pandory-probe/ssb64> <folder with romdata.bin>: the real game under qemu, driven only by the cabinet's keys
(their scancodes, through SDL's queue): title, VS mode, both players pick a fighter, a stage, and then every button in the fight, for
both players, checked by what the fighter does (state_probe.c). Then the pause, the menu, quitting in the fight and going on from there."""
import concurrent.futures, os, re, shutil, subprocess, sys, tempfile
exe, data = map(os.path.abspath, sys.argv[1:3])
PDX = os.environ.get('PDX', '/opt/pandorydx')
P = {1: dict(up=82, down=81, left=80, right=79, b1=4, b2=5, b3=6, b4=7, b5=8, b6=9, start=30),
     2: dict(up=75, down=78, left=74, right=77, b1=14, b2=15, b3=16, b4=17, b5=18, b6=19, start=31)}
hold = lambda t, sc, n=4: [(t, sc, 1), (t + n, sc, 0)]
TO_FIGHT = (hold(100, 30, 8) + hold(250, 30, 8) + hold(330, 81) + hold(350, 4) + hold(480, 4) + hold(560, 82, 16) + hold(561, 75, 16) + hold(563, 79, 9)
            + hold(590, 4) + hold(600, 14) + hold(700, 30, 8) + hold(880, 4))
GO = 1300   # the fight runs from tick 1239

def play(keys, ticks, d=None, **env):
    own = d is None
    d = d or tempfile.mkdtemp(prefix='ssb-fight-', dir=os.environ.get('WORK'))
    if not os.path.exists(d + '/romdata.bin'): os.symlink(data + '/romdata.bin', d + '/romdata.bin')
    e = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='disk', SDL_DISKAUDIOFILE='/dev/null', SSB64_DATA=d, SSB64_FREERUN='1', SSB64_TESTCLOCK='1', SSB64_PIN='0',
             SSB64_RENDER_EVERY='100', SSB64_FRAMES=str(ticks), SSB64_TESTKEYS=','.join(f'{t}:{s}{"+" if dn else "-"}' for t, s, dn in sorted(keys, key=lambda k: k[0])), **env)
    try:
        r = subprocess.run(['qemu-arm-static', '-L', PDX + '/ports/.sysroot', '-E', f'LD_LIBRARY_PATH={PDX}/libraries_from_pandoradx', exe], env=e, capture_output=True, text=True, timeout=45)
        out, rc = r.stdout + r.stderr, r.returncode
    except subprocess.TimeoutExpired as x: out, rc = (x.stdout or b'').decode() + (x.stderr or b'').decode() + '\nTIMEOUT', -1
    if own: shutil.rmtree(d)
    st = [(int(a), int(b), c, int(x), int(y)) for a, b, c, x, y in re.findall(r'^STATE (\d+) P(\d) (\w+) x (-?\d+) y (-?\d+)', out, re.M)]
    return out, rc, st
seen = lambda st, p, a, b: [s for s in st if s[1] == p and a <= s[0] <= b]

tests = {}
def button(p, name, keys, want, never=(), rise=False, moved=0):
    def f():
        out, rc, st = play(TO_FIGHT + keys, GO + 60)
        me, other = seen(st, p, GO, GO + 50), seen(st, 3 - p, GO, GO + 50)
        did = [s[2] for s in me]
        if rc: return f'exit code {rc}: {out[-300:]}'
        if not me: return 'no fight'
        if want not in did: return f'did {sorted(set(did))}, not {want}'
        if any(n in did for n in never): return f'did {sorted(set(did))}'
        if rise and max(s[4] for s in me) < me[0][4] + 100: return 'did not leave the ground'
        if moved and (me[-1][3] - me[0][3]) * moved <= 0: return f'moved from {me[0][3]} to {me[-1][3]}'
        if any(s[2] not in ('stand', 'other') for s in other): return f'the other player did {sorted(set(s[2] for s in other))}'
    tests[f'P{p} {name}'] = f
for p in (1, 2):
    k = P[p]
    button(p, 'button 1: attack', hold(GO, k['b1']), 'attack', ('special', 'jump', 'shield', 'grab'))
    button(p, 'button 2: special', hold(GO, k['b2']), 'special', ('attack', 'shield', 'grab'))
    button(p, 'button 3: jump', hold(GO, k['b3']), 'jump', ('attack', 'special'), rise=True)
    button(p, 'button 4: shield', hold(GO, k['b4'], 20), 'shield', ('attack', 'grab', 'jump'))
    button(p, 'button 5: grab', hold(GO, k['b5']), 'grab', ('special', 'jump'))
    button(p, 'button 6 + stick: walks', [(GO - 5, k['b6'], 1), (GO + 40, k['b6'], 0)] + hold(GO, k['left'], 15), 'walk', ('run',), moved=-1)
    button(p, 'button 6 + Start: taunt', [(GO - 5, k['b6'], 1), (GO + 40, k['b6'], 0)] + hold(GO, k['start'], 12), 'taunt')
    button(p, 'stick left: runs', hold(GO, k['left'], 15), 'run', moved=-1)
    button(p, 'stick right: runs', hold(GO, k['right'], 15), 'run', moved=1)
    button(p, 'stick up: jumps', hold(GO, k['up'], 8), 'jump', rise=True)
def pause(p):
    out, rc, st = play(TO_FIGHT + hold(GO, P[p]['start'], 10) + hold(GO + 60, P[p]['start'], 10), GO + 120)
    w = re.findall(r'^STATE \d+ game (\w+)', out, re.M)   # ("waits": the countdown, and the moment after a pause)
    if rc or w != ['waits', 'runs', 'paused', 'waits', 'runs']: return f'rc {rc}, {w}'
tests['P1 Start: pause and on'] = lambda: pause(1)
tests['P2 Start: pause and on'] = lambda: pause(2)
def menu():
    # the menu's own loop polls too: its key times go on counting there
    out, rc, st = play(TO_FIGHT + hold(GO, 30, 8) + hold(GO + 3, 31, 8) + hold(GO + 40, 30, 8) + hold(GO + 43, 31, 8), GO + 60)
    if rc or 'paused' in out: return f'rc {rc}; the game was paused by it' if not rc else f'rc {rc}'
tests['1+2 opens and closes the menu, the fight is not paused'] = menu
def quit_and_go_on(p):
    d = tempfile.mkdtemp(prefix='ssb-fight-', dir=os.environ.get('WORK'))
    out, rc, st = play(TO_FIGHT + [(GO, P[p]['start'], 1), (GO + 30, P[p]['b4'], 1), (GO + 34, P[p]['b4'], 0), (GO + 40, P[p]['start'], 0)], GO + 300, d)
    if rc or 'Start + button 4: quit' not in out: return f'rc {rc}, no quit: {out[-300:]}'
    if f'exit after {GO + 300}' in out: return 'it did not end'
    if not os.path.exists(d + '/state_quick.sav'): return 'no auto save'
    out, rc, st = play(hold(5, P[p]['b1']), 200, d)
    shutil.rmtree(d)
    if rc or 'loaded' not in out or not re.search(r'^STATE \d+ scene 22', out, re.M): return f'rc {rc}, not back in the fight: {out[-400:]}'
tests['P1 hold Start + 4 in the fight: quits, RESUME goes on'] = lambda: quit_and_go_on(1)
tests['P2 hold Start + 4 in the fight: quits, RESUME goes on'] = lambda: quit_and_go_on(2)

with concurrent.futures.ThreadPoolExecutor(max(2, (os.cpu_count() or 4) // 2)) as ex:
    res = {n: ex.submit(f) for n, f in tests.items()}; bad = 0
    for n, r in res.items():
        why = r.result()
        if why: bad += 1; print(f'FAIL {n}: {why}')
        elif os.environ.get('V'): print('ok  ', n)
print(f'fight {"FAILED: " + str(bad) + " of" if bad else "ok:"} {len(tests)} checks'); sys.exit(1 if bad else 0)
