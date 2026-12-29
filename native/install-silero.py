"""Install into an isolated copy of Studio's runtime. Never modify the shared voice tools."""
import tarfile, re
import base64, hashlib, io, json, os, shutil, subprocess, sys, tempfile, urllib.request, wave
from pathlib import Path

root = Path(os.environ['LOCALAPPDATA'])
target = root / 'KR4V3R-Silero'
services = Path(__file__).resolve().parent
worker = services / 'panel/lib/tts/silero-worker.py'
model_hash = '896ab96347d5bd781ab97959d4fd6885620e5aab52405d3445626eb7c1414b00'

def download(url, dest, sha):
    with urllib.request.urlopen(url,timeout=120) as res, dest.open('wb') as out:
        shutil.copyfileobj(res,out)
    if hashlib.sha256(dest.read_bytes()).hexdigest()!=sha:
        raise ValueError('Package checksum mismatch: '+dest.name)

def install(stage):
    runtime = stage/'Scripts'
    runtime.mkdir()
    for pattern in ('*.exe','*.dll','*.pyd','python312.zip'):
        for src in (services/'voice').glob(pattern):
            shutil.copyfile(src,runtime/src.name)
    exe=runtime/'python.exe'
    with urllib.request.urlopen('https://pypi.org/pypi/pip/25.1.1/json',timeout=40) as response:
        wheel=next(x for x in json.load(response)['urls'] if x['filename']=='pip-25.1.1-py3-none-any.whl')
    download(wheel['url'],runtime/'pip.whl',wheel['digests']['sha256'])
    config=runtime/'python312._pth'
    config.write_text('python312.zip\n.\npip.whl\nLib/site-packages\nimport site\n',encoding='ascii')
    packages=runtime/'Lib/site-packages'
    packages.mkdir(parents=True)
    # antlr4 4.9.3 ships as source only. Copy the pure Python package without a build backend.
    with urllib.request.urlopen('https://pypi.org/pypi/antlr4-python3-runtime/4.9.3/json',timeout=40) as response:
        antlr=next(x for x in json.load(response)['urls'] if x['packagetype']=='sdist')
    download(antlr['url'],stage/'antlr.tar.gz',antlr['digests']['sha256'])
    with tarfile.open(stage/'antlr.tar.gz') as archive:
        for member in archive:
            parts=member.name.split('/')
            if 'antlr4' not in parts:continue
            parts=parts[parts.index('antlr4'):]
            if member.isfile() and member.name.endswith('.py') and all(re.fullmatch(r'[A-Za-z0-9_]+(?:[.]py)?',p) for p in parts):
                dest=packages.joinpath(*parts)
                dest.parent.mkdir(parents=True,exist_ok=True)
                dest.write_bytes(archive.extractfile(member).read())
    (stage/'antlr.tar.gz').unlink()
    if not (packages/'antlr4/__init__.py').is_file():raise RuntimeError('Missing antlr4')
    subprocess.run([exe,'-I','-m','pip','--isolated','install','--only-binary=:all:','--no-cache-dir',
        '--target',packages,'--extra-index-url','https://download.pytorch.org/whl/cpu',
        'torch==2.8.0+cpu','numpy==2.2.6','pyyaml==6.0.2'],check=True)
    subprocess.run([exe,'-I','-m','pip','--isolated','install','--no-deps','--target',packages,'omegaconf==2.3.0'],check=True)
    config.write_text('python312.zip\n.\nLib/site-packages\nimport site\n',encoding='ascii')
    (runtime/'pip.whl').unlink()
    if (target/'v4_ru.pt').is_file() and hashlib.sha256((target/'v4_ru.pt').read_bytes()).hexdigest()==model_hash:
        shutil.copyfile(target/'v4_ru.pt',stage/'v4_ru.pt')
    else:
        download('https://models.silero.ai/models/tts/ru/v4_ru.pt',stage/'v4_ru.pt',model_hash)
    voices=('aidar','baya','kseniya','xenia','eugene')
    jobs=''.join(json.dumps(dict(text='Проверка голоса',voice=v))+'\n' for v in voices)
    audio=subprocess.run([exe,'-I','-u',worker],input=jobs.encode(),stdout=subprocess.PIPE,timeout=240,check=True)
    lines=audio.stdout.splitlines()
    if len(lines)!=len(voices):raise RuntimeError('No speech response')
    for voice,line in zip(voices,lines):
        with wave.open(io.BytesIO(base64.b64decode(line,validate=True))) as file:
            if file.getframerate()!=24000 or file.getnchannels()!=1 or file.getsampwidth()!=2 or file.getnframes()<1000 or not any(file.readframes(file.getnframes())):
                raise RuntimeError('Invalid speech output: '+voice)
        print(voice,'verified')

with tempfile.TemporaryDirectory(dir=root,prefix='studio-voices-') as tmp:
    stage=Path(tmp)/'new'
    stage.mkdir()
    install(stage)
    old=Path(tmp)/'previous'
    if target.exists():target.rename(old)
    try:stage.rename(target)
    except BaseException:
        if old.exists():old.rename(target)
        raise
