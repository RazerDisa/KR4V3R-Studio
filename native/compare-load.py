"""Compare the load of KR4V3R Studio and of the original OBS on the same Windows computer.

Both programs get the same portable profile and the same scene, and run in turn.
Usage: python compare-load.py <studio folder> <obs folder> <report folder>
Needs psutil, pillow and pywin32.
"""
import base64, io, json, os, shutil, statistics, subprocess, sys, time, uuid
from pathlib import Path
import psutil, win32con, win32gui, win32process
from PIL import Image, ImageDraw, ImageGrab

SETTLE, WINDOW, ROUNDS = 12, 12, 3
apps = {'studio': Path(sys.argv[1]).resolve(), 'obs': Path(sys.argv[2]).resolve()}
out = Path(sys.argv[3]).resolve()
out.mkdir(parents=True, exist_ok=True)
gif = out / 'motion.gif'
frames = []
modules = {}
for n in range(30):
    im = Image.new('RGB', (640, 360), '#14202b')
    ImageDraw.Draw(im).ellipse((n * 18, 60 + n * 4, n * 18 + 150, 210 + n * 4), fill='#4cecc8')
    frames.append(im)
frames[0].save(gif, save_all=True, append_images=frames[1:], duration=33, loop=0)


def configure(app):
    base = app / 'config/obs-studio'
    profile = base / 'basic/profiles/Load'
    profile.mkdir(parents=True, exist_ok=True)
    (base / 'basic/scenes').mkdir(parents=True, exist_ok=True)
    user = ('[General]\nFirstRun=true\nLastVersion=536936450\nEnableAutoUpdates=false\n'
            '[Basic]\nProfile=Load\nProfileDir=Load\nSceneCollection=Load\nSceneCollectionFile=Load\nConfigOnNewProfile=false\n')
    for name in ('global.ini', 'user.ini'):
        (base / name).write_text(user, encoding='utf-8')
    (profile / 'basic.ini').write_text(
        '[General]\nName=Load\n[Output]\nMode=Simple\n'
        f'[SimpleOutput]\nFilePath={str(out).replace(chr(92), "/")}\nRecFormat2=mkv\nVBitrate=2500\nStreamEncoder=x264\nRecQuality=Stream\n'
        '[Video]\nBaseCX=1280\nBaseCY=720\nOutputCX=1280\nOutputCY=720\nFPSType=0\nFPSCommon=30\n', encoding='utf-8')
    sources = [('color_source_v3', 'Back', {'color': 0xff2b2015, 'width': 1280, 'height': 720}, (0, 0)),
               ('image_source', 'Motion', {'file': str(gif)}, (320, 180)),
               ('text_gdiplus_v3', 'Title', {'text': 'Load test', 'font': {'face': 'Segoe UI', 'size': 72, 'flags': 0, 'style': 'Regular'}}, (60, 40))]
    rows, items = [], []
    for n, (kind, name, settings, pos) in enumerate(sources, 1):
        ident = str(uuid.uuid4())
        rows.append({'id': kind.rsplit('_v', 1)[0], 'versioned_id': kind, 'name': name, 'uuid': ident, 'settings': settings, 'enabled': True})
        items.append({'id': n, 'name': name, 'source_uuid': ident, 'visible': True, 'pos': {'x': pos[0], 'y': pos[1]}, 'scale': {'x': 1.0, 'y': 1.0}, 'bounds_type': 0, 'align': 5})
    rows.append({'id': 'scene', 'versioned_id': 'scene', 'name': 'Main', 'uuid': str(uuid.uuid4()), 'enabled': True,
                 'settings': {'id_counter': 3, 'custom_size': False, 'items': items}})
    (base / 'basic/scenes/Load.json').write_text(json.dumps(
        {'name': 'Load', 'current_scene': 'Main', 'current_program_scene': 'Main', 'scene_order': [{'name': 'Main'}], 'sources': rows}), encoding='utf-8')


def widgets():
    """The same scene with the sources of Studio: chat, a running timer, a goal, donations and the common widget."""
    base = apps['studio'] / 'config'
    data = base / 'studio-services/panel/data'
    data.mkdir(parents=True, exist_ok=True)
    now = int(time.time() * 1000)
    (data / 'timers.json').write_text(json.dumps([{'id': f't{n}', 'name': f'Timer {n}', 'status': 'running', 'duration': 36000000, 'left': 36000000, 'endsAt': now + 36000000} for n in range(4)]), encoding='utf-8')
    (data / 'goals.json').write_text(json.dumps([{'id': f'g{n}', 'name': f'Goal {n}', 'kind': 'goal', 'source': 'manual', 'value': 10 * n, 'target': 100, 'createdAt': now} for n in range(4)]), encoding='utf-8')
    file = base / 'obs-studio/basic/scenes/Load.json'
    doc = json.loads(file.read_text(encoding='utf-8'))
    scene = doc['sources'][-1]['settings']
    for n, (kind, settings) in enumerate((('kr4v3r_board', {}), ('kr4v3r_timer', {'record': 't0'}), ('kr4v3r_goal', {'record': 'g1'}), ('kr4v3r_chat', {}), ('kr4v3r_fund', {})), 10):
        ident = str(uuid.uuid4())
        doc['sources'].insert(0, {'id': kind, 'versioned_id': kind, 'name': kind, 'uuid': ident, 'settings': settings, 'enabled': True})
        scene['items'].append({'id': n, 'name': kind, 'source_uuid': ident, 'visible': True, 'pos': {'x': 40.0 * (n - 9), 'y': 60.0 * (n - 9)}, 'scale': {'x': 0.5, 'y': 0.5}, 'bounds_type': 0, 'align': 5})
    scene['id_counter'] = 20
    file.write_text(json.dumps(doc), encoding='utf-8')


def performance(combat):
    # The autopilot would change the load in the middle of a measurement.
    deck = apps['studio'] / 'config/studio-deck.ini'
    text = deck.read_text(encoding='utf-8') if deck.exists() else ''
    lines = [x for x in text.splitlines() if not x.startswith(('autopilot=', 'combat='))]
    if '[performance]' not in lines:
        lines.append('[performance]')
    at = lines.index('[performance]') + 1
    lines[at:at] = ['autopilot=false', f'combat={str(combat).lower()}']
    deck.parent.mkdir(parents=True, exist_ok=True)
    deck.write_text('\n'.join(lines) + '\n', encoding='utf-8')


def family(root):
    try:
        return [root] + root.children(recursive=True)
    except psutil.NoSuchProcess:
        return []


def usage(root):
    cpu, private, names = 0.0, 0, []
    for p in family(root):
        try:
            t = p.cpu_times()
            cpu += t.user + t.system
            private += p.memory_info().private
            names.append(p.name())
        except psutil.Error:
            pass
    return cpu, private, sorted(names)


def windows(pid):
    found = []

    def visit(handle, _):
        if win32gui.IsWindowVisible(handle) and win32process.GetWindowThreadProcessId(handle)[1] == pid:
            left, top, right, bottom = win32gui.GetWindowRect(handle)
            found.append((handle, win32gui.GetWindowText(handle), right - left, bottom - top))
    win32gui.EnumWindows(visit, None)
    return found


def measure(name, mode, turn):
    app = apps[name]
    folder = app / 'bin/64bit'
    logs = app / 'config/obs-studio/logs'
    before = set(logs.glob('*.txt')) if logs.exists() else set()
    videos = set(out.glob('*.mkv'))
    # The previous run was stopped by force, without this both programs ask about it at the start.
    shutil.rmtree(app / 'config/obs-studio/.sentinel', ignore_errors=True)
    program = folder / 'KR4V3R-Studio.exe'
    args = [str(program if program.exists() else folder / 'obs64.exe'), '--portable', '--disable-updater', '--disable-shutdown-check', '--disable-missing-files-check']
    if mode == 'record':
        args.append('--startrecording')
    env = {k: v for k, v in os.environ.items() if not k.startswith('KR4V3R')}
    env['APPDATA'] = str(out / 'empty')
    began = time.perf_counter()
    child = subprocess.Popen(args, cwd=folder, env=env)
    try:
        ready = None
        while time.perf_counter() - began < 30:
            if child.poll() is not None:
                raise RuntimeError(f'{name} stopped with code {child.returncode}')
            big = [w for w in windows(child.pid) if w[2] > 700 and w[3] > 400]
            if big:
                ready = time.perf_counter() - began
                break
            time.sleep(0.05)
        if ready is None:
            ImageGrab.grab().save(out / f'{name}-{mode}-failed.png')
            print([w[1:] for w in windows(child.pid)], [p.name() for p in family(psutil.Process(child.pid))])
            for log in sorted(set(logs.glob('*.txt')) - before):
                print(log.read_text(encoding='utf-8', errors='replace')[-6000:])
            raise RuntimeError(f'{name} has no main window')
        handle = big[0][0]
        time.sleep(1)
        if mode == 'minimized':
            win32gui.ShowWindow(handle, win32con.SW_MINIMIZE)
        else:
            win32gui.ShowWindow(handle, win32con.SW_SHOWNORMAL)
            win32gui.SetWindowPos(handle, 0, 0, 0, 1024, 720, win32con.SWP_NOZORDER)
        time.sleep(SETTLE)
        root = psutil.Process(child.pid)
        shown = windows(child.pid)
        if turn <= 0:
            shot = ImageGrab.grab().convert('RGB')
            shot.save(out / f'{name}-{mode}.png')
            if turn < 0:
                small = io.BytesIO()
                shot.save(small, 'JPEG', quality=60)
                print(f'picture {name} ' + base64.b64encode(small.getvalue()).decode())
        cpu0, private0, _ = usage(root)
        busy0 = psutil.cpu_times()
        t0 = time.perf_counter()
        while (left := t0 + WINDOW - time.perf_counter()) > 0:
            time.sleep(min(left, 300))
            if WINDOW > 300:
                _, now, _ = usage(root)
                print(f'{name} {(time.perf_counter() - t0) / 60:.0f} min: {now / 1048576:.1f} MB, {root.num_threads()} threads, {root.num_handles()} handles', flush=True)
        cpu1, private, names = usage(root)
        spent = time.perf_counter() - t0
        busy1 = psutil.cpu_times()
        if turn < 0:
            modules[name] = {Path(m.path).name.lower() for m in root.memory_maps() if m.path.lower().endswith(('.dll', '.exe', '.drv'))}
        total = sum(busy1) - sum(busy0)
        row = {'app': name, 'mode': mode, 'turn': turn, 'window_s': round(ready, 2),
               'cpu_percent': round(100 * (cpu1 - cpu0) / spent / psutil.cpu_count(), 2),
               'system_percent': round(100 * (1 - (busy1.idle - busy0.idle) / total), 1),
               'private_mb': round(private / 1048576), 'growth_kb': (private - private0) // 1024, 'threads': root.num_threads(), 'processes': names,
               'windows': [f'{w[1]} {w[2]}x{w[3]}' for w in shown]}
    finally:
        for p in family(psutil.Process(child.pid)) if child.poll() is None else []:
            try:
                p.kill()
            except psutil.Error:
                pass
        child.wait(20)
    time.sleep(1)
    log = max(set(logs.glob('*.txt')) - before, key=lambda p: p.stat().st_mtime).read_text(encoding='utf-8', errors='replace')
    (out / f'{name}-{mode}.log').write_text(log, encoding='utf-8')
    for source in ('Motion', 'Title', 'Back'):
        if f"- source: '{source}'" not in log:
            raise RuntimeError(f'{name}: the test scene was not loaded')
    made = set(out.glob('*.mkv')) - videos
    row['recorded_kb'] = sum(f.stat().st_size for f in made) // 1024
    if (mode == 'record') != bool(row['recorded_kb']):
        raise RuntimeError(f'{name}: unexpected recording state in {mode}')
    for f in made:
        f.unlink()
    print(json.dumps(row), flush=True)
    return row


# A long recording of one program: does the memory grow?
if os.environ.get('SOAK_MINUTES'):
    app = os.environ['SOAK_APP']
    configure(apps[app])
    if app == 'studio':
        widgets()
    WINDOW = int(os.environ['SOAK_MINUTES']) * 60
    measure(app, 'record', 0)
    sys.exit()
for app in apps.values():
    configure(app)
performance(False)
# The first start reads everything from the disk and fills the caches of both programs. It is not counted.
for app in apps:
    os.environ['STUDIO_PROFILE'] = '1'
    measure(app, 'idle', -1)
    del os.environ['STUDIO_PROFILE']
for line in (out / 'studio-idle.log').read_text(encoding='utf-8').splitlines():
    if 'Studio profile' in line:
        print(line)
for app, other in (('studio', 'obs'), ('obs', 'studio')):
    print(f'modules only in {app}: ' + ', '.join(sorted(modules[app] - modules[other])))
rows = []
for turn in range(ROUNDS):
    order = list(apps) if turn % 2 == 0 else list(apps)[::-1]
    for mode in ('idle', 'record', 'minimized'):
        for app in order:
            rows.append(measure(app, mode, turn))
widgets()
for turn in range(ROUNDS):
    for mode in ('idle', 'record'):
        rows.append(dict(measure('studio', mode, turn), mode=mode + ' + widgets'))
# The same with the combat mode: preview and web sources at 15 FPS, rare indicators.
for turn in range(ROUNDS):
    for mode in ('idle', 'record'):
        performance(True)
        rows.append(dict(measure('studio', mode, turn), mode=mode + ' + widgets + combat'))
performance(False)
WINDOW = 90
soak = measure('studio', 'idle', ROUNDS)
lines = [f'CPU: {psutil.cpu_count()} threads. Median of {ROUNDS} runs, the range is in brackets. No graphics card: the picture is drawn by the processor.', '',
         '| Mode | Measure | KR4V3R Studio | OBS |', '|---|---|---|---|']
for mode in ('idle', 'record', 'minimized'):
    for key in ('cpu_percent', 'system_percent', 'private_mb', 'threads', 'window_s'):
        cells = []
        for app in apps:
            v = [r[key] for r in rows if r['app'] == app and r['mode'] == mode]
            cells.append(f'{statistics.median(v)} ({min(v)}–{max(v)})')
        lines.append(f'| {mode} | {key} | ' + ' | '.join(cells) + ' |')
for mode in ('idle + widgets', 'record + widgets', 'idle + widgets + combat', 'record + widgets + combat'):
    for key in ('cpu_percent', 'private_mb', 'threads'):
        v = [r[key] for r in rows if r['mode'] == mode]
        lines.append(f'| {mode} | {key} | {statistics.median(v)} ({min(v)}–{max(v)}) | |')
lines.append(f"| widgets for {WINDOW} s | memory growth, KB | {soak['growth_kb']} | |")
for app in apps:
    size = sum(f.stat().st_size for f in apps[app].rglob('*') if f.is_file() and f.suffix != '.pdb' and 'config' not in f.relative_to(apps[app]).parts)
    lines.append(f'| disk | size_mb | {app} | {size // 1048576} |')
report = '\n'.join(lines)
print(report)
(out / 'report.md').write_text(report, encoding='utf-8')
(out / 'rows.json').write_text(json.dumps(rows, indent=1), encoding='utf-8')
if os.environ.get('GITHUB_STEP_SUMMARY'):
    with open(os.environ['GITHUB_STEP_SUMMARY'], 'a', encoding='utf-8') as f:
        f.write(report + '\n')
