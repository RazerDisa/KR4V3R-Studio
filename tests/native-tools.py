from pathlib import Path
import tempfile,runpy,json,sys
base=Path(sys.argv[1])
m=runpy.run_path(str(base/'studio-import.py'))
u=runpy.run_path(str(base/'studio-update.py'))
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)/'config'
    src=Path(tmp)/'obs-studio'
    root.mkdir()
    folder=src/'basic/profiles/A'
    folder.mkdir(parents=True)
    (folder/'basic.ini').write_text('[General]\nName=Source\nToken=secret\n[Hotkeys]\nKey=x\n[Video]\nFPS=30\n')
    scenes=src/'basic/scenes'
    scenes.mkdir()
    (scenes/'A.json').write_text('{"name":"Main","modules":{"script":"unused"},"sources":[{"id":"input","settings":{},"hotkeys":{},"volume":0.5}]}')
    opt=dict(action='scan',source=str(src),types=['input'])
    summary=m['migrate'](root,opt)
    assert summary['profiles']==['Source'] and summary['scenes']==['Main']
    opt.update(action='apply',digest=summary['digest'],profiles=[0],scenes=[0])
    m['migrate'](root,opt)
    profile=next((root/'obs-studio/basic/profiles').glob('*/basic.ini')).read_text()
    assert 'FPS=30' in profile and 'secret' not in profile and 'Hotkeys' not in profile
    data=json.loads(next((root/'obs-studio/basic/scenes').glob('*.json')).read_text())
    assert 'modules' not in data and 'volume' not in data['sources'][0]
    m['migrate'](root,dict(action='undo'))
    assert not list((root/'obs-studio/basic/scenes').glob('*.json'))
    (folder/'basic.ini').write_text('[General]\nName=Changed')
    try:m['migrate'](root,opt)
    except ValueError:pass
    else:raise AssertionError('stale input')
asset=dict(id=1,name=u['NAME'],size=100,state='uploaded',digest='sha256:'+'1'*64)
rows=[dict(tag_name='v99.1.1',assets=[asset]),dict(tag_name='v100.1.1',prerelease=True)]
assert u['select'](rows)['id']==1
asset['digest']='invalid'
try:u['select'](rows)
except u['Failure']:pass
else:raise AssertionError('invalid asset')
print('Studio import rollback and updater validation OK')
