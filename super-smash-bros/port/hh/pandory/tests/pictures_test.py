"""pictures_test.py <exe A> <exe B> <folder with romdata.bin> [ticks] [stages] [env for B: NAME=value ...]
The same fights (four computer players, every stage), the opening, the menus and a 1P fight by two builds or two settings, under qemu: every picture and the sound must be
the same, byte for byte. With the same exe twice and SSB64_THREADS=1 for B: two cores against one."""
import concurrent.futures, hashlib, os, shutil, subprocess, sys, tempfile
a, b, data = map(os.path.abspath, sys.argv[1:4])
rest = [x for x in sys.argv[4:] if '=' not in x]; envb = dict(x.split('=', 1) for x in sys.argv[4:] if '=' in x)
ticks = int(rest[0]) if rest else 1200
# a stage 0-8, or: opening (the attract mode from the start), menus (the pad's own pushes through the menus), 1p (a 1P game fight)
SCENES = dict(opening=(4000, 40, {}), menus=(2600, 20, {'SSB64_AUTO': '1'}), onep=(1500, 20, {'SSB64_START_SCENE': '52', 'SSB64_SPGAME_STAGE': '10', 'SSB64_SPGAME_FKIND': '2'}))
stages = [int(c) if c.isdigit() else c for c in rest[1].split(',')] if len(rest) > 1 else [*range(9), *SCENES]
PDX = os.environ.get('PDX', '/opt/pandorydx')
def run(exe, stage, extra):
    d = tempfile.mkdtemp(prefix='ssb-pic-', dir=os.environ.get('WORK'))
    os.symlink(data + '/romdata.bin', d + '/romdata.bin'); os.mkdir(d + '/p')
    e = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='disk', SDL_DISKAUDIOFILE='/dev/null', SSB64_DATA=d, SSB64_FREERUN='1', SSB64_TESTCLOCK='1', SSB64_PIN='0',
             SSB64_FRAMES=str(ticks), SSB64_RENDER_EVERY='20', SSB64_DUMP=d + '/p', SSB64_DUMP_EVERY='1', SSB64_PCM=d + '/pcm', SSB64_AUDIOAIM='0')
    if stage in SCENES: e['SSB64_FRAMES'], e['SSB64_RENDER_EVERY'] = str(SCENES[stage][0]), str(SCENES[stage][1]); e.update(SCENES[stage][2])
    else: e['SSB64_BENCH'] = str(stage)
    e.update(extra)
    r = subprocess.run(['qemu-arm-static', '-L', PDX + '/ports/.sysroot', '-E', f'LD_LIBRARY_PATH={PDX}/libraries_from_pandoradx', exe], env=e, capture_output=True, text=True, timeout=300)
    h = {f: hashlib.md5(open(f'{d}/p/{f}', 'rb').read()).hexdigest() for f in sorted(os.listdir(d + '/p'))}
    pcm = hashlib.md5(open(d + '/pcm', 'rb').read()).hexdigest() if os.path.exists(d + '/pcm') else None
    keep = os.environ.get('KEEP')
    if keep: shutil.copytree(d + '/p', f'{keep}/{stage}-{"B" if extra or exe != a else "A"}', dirs_exist_ok=True)
    shutil.rmtree(d)
    return r.returncode, h, pcm, r.stdout + r.stderr
bad = 0
with concurrent.futures.ThreadPoolExecutor(max(2, (os.cpu_count() or 4) // 2)) as ex:
    A = {s: ex.submit(run, a, s, {}) for s in stages}; B = {s: ex.submit(run, b, s, dict(envb)) for s in stages}
    for s in stages:
        (ra, ha, pa, la), (rb, hb, pb, lb) = A[s].result(), B[s].result()
        diff = [f for f in sorted(set(ha) | set(hb)) if ha.get(f) != hb.get(f)]
        ok = ra == 0 and rb == 0 and len(ha) > 10 and len(set(ha.values())) > 10 and not diff and pa and pa == pb
        bad += not ok
        print(f'{"ok  " if ok else "FAIL"} stage {s}: {len(ha)} pictures ({len(set(ha.values()))} different ones), {len(diff)} not the same{" from " + diff[0] if diff else ""}, sound {"same" if pa == pb else "NOT the same"}, exit {ra}/{rb}')
print('pictures ok' if not bad else 'pictures FAILED'); sys.exit(1 if bad else 0)
