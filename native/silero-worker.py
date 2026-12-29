import sys, json, io, base64, hashlib, wave, re
from pathlib import Path
import torch

torch.set_num_threads(2)
model_path=Path(sys.executable).parents[1]/'v4_ru.pt'
if hashlib.sha256(model_path.read_bytes()).hexdigest() != '896ab96347d5bd781ab97959d4fd6885620e5aab52405d3445626eb7c1414b00':
    raise ValueError('Model checksum')
model=torch.package.PackageImporter(str(model_path)).load_pickle('tts_models','model')
def speak(text,speaker):
    if speaker not in ('aidar','baya','kseniya','xenia','eugene'):
        raise ValueError()
    buf=io.BytesIO()
    with wave.open(buf,'wb') as out, torch.inference_mode():
        out.setparams((1,2,24000,0,'NONE',''))
        for part in re.findall(r'.{1,160}(?:\s+|$)|.{160}', ' '.join(text.split())):
            audio=model.apply_tts(text=part.strip(),speaker=speaker,sample_rate=24000)
            out.writeframes((audio.clamp(-1,1)*32767).short().numpy().tobytes())
    return base64.b64encode(buf.getvalue()).decode()
for line in sys.stdin.buffer:
    try:
        job=json.loads(line)
        print(speak(job['text'],job['voice']),flush=True)
    except Exception:
        print('ERROR',flush=True)
