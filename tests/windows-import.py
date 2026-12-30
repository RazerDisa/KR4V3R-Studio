"""Integration check in a disposable, freshly installed Windows runner only."""
import ctypes as ct
from ctypes import wintypes as wt
from pathlib import Path
import json, os, subprocess, time
assert os.environ.get('GITHUB_ACTIONS')=='true'
app=Path(os.environ['RUNNER_TEMP'])/'Studio'
root=app/'config'
cfg=root/'obs-studio'
source=app.parent/'sample-obs'/'obs-studio'
def write(p,data):
    p.parent.mkdir(parents=True,exist_ok=True)
    p.write_text(data,encoding='utf8')
def create():
    assert not source.exists()
    write(source/'basic/profiles/Portable/basic.ini','[General]\nName=Канал для теста\n[Audio]\nSampleRate=48000\n[Video]\nBaseCX=640\nBaseCY=360\nOutputCX=640\nOutputCY=360\n')
    write(source/'basic/scenes/Test.json',json.dumps({'name':'Игровая коллекция','current_scene':'MigratedScene','current_program_scene':'MigratedScene','scene_order':[{'name':'MigratedScene'}],'sources':[{'id':'scene','versioned_id':'scene','name':'MigratedScene','settings':{'items':[]}}]}))
    write(source/'user.ini','[BasicWindow]\nExtraBrowserDocks=[{"title":"Test","url":"https://example.invalid"}]\n')
def request(op):
    return json.loads(subprocess.run([str(app/'services/node.exe'),str(app/'services/migrate.mjs')],input=json.dumps(op).encode(),capture_output=True,check=True).stdout)
def launch(plan):
    write(root/'studio-transfer.json',json.dumps(plan))
    exe=app/'bin/64bit/KR4V3R-Studio.exe'
    seen={log.name for log in (cfg/'logs').glob('*.txt')}
    p=subprocess.Popen([str(exe),'--portable','--disable-updater','--disable-shutdown-check'],cwd=exe.parent)
    user=ct.windll.user32
    titles=set()
    @ct.WINFUNCTYPE(wt.BOOL,wt.HWND,wt.LPARAM)
    def dismiss(hwnd,param):
        pid=wt.DWORD()
        user.GetWindowThreadProcessId(hwnd,ct.byref(pid))
        if pid.value==p.pid:
            name=ct.create_unicode_buffer(256)
            user.GetWindowTextW(hwnd,name,256)
            if name.value and name.value not in titles:
                titles.add(name.value)
                print(ascii(name.value),flush=True)
            if name.value=='Перенос из OBS':
                user.PostMessageW(hwnd,0x10,0,0)
        return True
    try:
        for i in range(90):
            time.sleep(.5)
            assert p.poll() is None
            user.EnumWindows(dismiss,0)
            for log in (cfg/'logs').glob('*.txt'):
                if log.name not in seen:
                    content=log.read_text(encoding='utf8',errors='replace')
                    if 'Startup complete' in content:
                        print('WIZARD',plan['action'], 'loaded', 'MigratedScene' in content)
                        assert ('MigratedScene' in content)==(plan['action']=='apply')
                        return
        print('pending', (root/'studio-transfer.json').exists(), 'has backup', (root/'studio-migrations/latest.json').exists())
        for log in (cfg/'logs').glob('*.txt'):
            if log.name not in seen: print(ascii(log.read_text(encoding='utf8',errors='replace')[-1600:]))
        raise RuntimeError('No startup log')
    finally:
        if p.poll() is None:
            subprocess.run(['powershell','-NoProfile','-Command',f'(Get-Process -Id {p.pid}).CloseMainWindow()'])
            try: p.wait(timeout=8)
            except subprocess.TimeoutExpired: pass
        if p.poll() is None: subprocess.run(['taskkill','/PID',str(p.pid),'/T','/F'],check=False)
        p.wait()
if __name__=='__main__':
    if not source.exists():
        create()
        raise SystemExit
    initial={p:p.read_bytes() for p in source.rglob('*') if p.is_file()}
    scan=request({'action':'scan','source':str(source)})
    assert scan['profiles']==['Канал для теста'] and scan['docks']==1
    launch({'action':'apply','source':str(source),'digest':scan['digest'],'profiles':[0],'scenes':[0],'audio':True})
    assert (root/'studio-migrations/latest.json').exists()
    assert 'Profile=Канал для теста' in (cfg/'user.ini').read_text(encoding='utf-8-sig')
    time.sleep(2)
    launch({'action':'undo'})
    assert not (root/'studio-migrations/latest.json').exists()
    assert not list((cfg/'basic/scenes').glob('Imported_*.json'))
    assert not list((cfg/'basic/profiles').glob('Imported_*'))
    assert initial=={p:p.read_bytes() for p in source.rglob('*') if p.is_file()}
    print('Applied, loaded, rolled back and verified original files')
