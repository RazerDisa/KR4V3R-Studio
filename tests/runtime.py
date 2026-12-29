"""Run the packaged native worker against a disposable Studio tree."""
import json, os, shutil, subprocess, sys, tempfile
from pathlib import Path

exe = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)/'Studio'
    dest = root/'bin/64bit'/exe.name
    dest.parent.mkdir(parents=True)
    shutil.copyfile(exe, dest)
    dest.chmod(0o755)
    env = dict(os.environ, PATH=str(exe.parent)+os.pathsep+os.environ['PATH'])
    def call(cmd, request=None):
        answer = subprocess.run([str(dest),cmd],input=json.dumps(request).encode(),capture_output=True,env=env,check=True,timeout=30)
        return json.loads(answer.stdout)
    assert call('test') == {'ok':True}
    source = Path(tmp)/'obs-studio'
    profile = source/'basic/profiles/A'
    profile.mkdir(parents=True)
    (profile/'basic.ini').write_text('[General]\nName=Тест\nToken=secret\n[Video]\nFPS=60\n[Hotkeys]\na=1\n',encoding='utf8')
    (profile/'service.json').write_text('{"key":"secret"}')
    scenes = source/'basic/scenes'
    scenes.mkdir()
    scene = scenes/'game.json'
    scene.write_text('{"name":"Main","modules":{},"sources":[{"id":"other","settings":{},"volume":0.1,"hotkeys":{}}]}')
    (source/'user.ini').write_text('[BasicWindow]\nExtraBrowserDocks=[{"title":"Test","url":"https://example.com"}]\n')
    opt = dict(action='scan',source=str(source),types=['input'])
    scan = call('transfer',opt)
    assert scan['profiles']==['Тест'] and scan['unknown']==['other'] and scan['docks']==1, scan
    opt.update(action='apply',digest=scan['digest'],profiles=[0],scenes=[0],docks=True)
    initial = scene.read_bytes()
    scene.write_bytes(initial+b' ')
    assert 'error' in call('transfer',opt)
    scene.write_bytes(initial)
    base = root/'config/obs-studio'
    for _ in range(2):
        result=call('transfer',opt)
        assert 'message' in result,result
    assert 'OBS 1' in (base/'user.ini').read_text(encoding='utf8')
    for f in (base/'basic/profiles').glob('*/basic.ini'):
        data=f.read_text(encoding='utf8')
        assert 'FPS=60' in data and 'secret' not in data and 'Hotkeys' not in data
        assert not (f.parent/'service.json').exists()
    for f in (base/'basic/scenes').glob('*.json'):
        data=json.loads(f.read_bytes())
        assert 'modules' not in data and data['sources']==[{'id':'other','settings':{}}],data
    for remaining in (1,0):
        assert 'message' in call('transfer',{'action':'undo'})
        assert len(list((base/'basic/scenes').glob('*.json')))==remaining
        assert len(list((base/'basic/profiles').glob('*')))==remaining
    assert 'example.com' not in (base/'user.ini').read_text()
    assert scene.read_bytes()==initial
    print('Native worker, import validation, duplicates, filtering and rollback OK')
