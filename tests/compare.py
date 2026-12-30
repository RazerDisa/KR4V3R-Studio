"""Portable Windows A/B test. Uses only synthetic offline content."""
from pathlib import Path
import sys, time, subprocess, secrets, json, statistics, psutil
import obsws_python as obs
import imageio_ffmpeg
width,height=(640,360) if '--light' in sys.argv else (1280,720)
root=Path.cwd()
cores=psutil.cpu_count()
print('Logical CPUs',cores)
video=root/'clip.mp4'
subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(),'-loglevel','error','-y','-f','lavfi','-i',f'testsrc2=size={width}x{height}:rate=30','-f','lavfi','-i','sine=frequency=440:sample_rate=48000','-t','12','-c:v','libx264','-preset','veryfast','-crf','21','-c:a','aac',str(video)],check=True)
html=root/'overlay.html'
html.write_text('<style>body{background:transparent;color:cyan;font:36px Arial}div{animation:move 3s infinite alternate}@keyframes move{to{transform:translateX(160px)}}</style><div>Studio benchmark</div>')
def report(**data):
    line=json.dumps(data)
    print('RESULT',line)
    with open('results.jsonl','a') as f: f.write(line+'\n')
def sample(p):
    mem=private=0
    cpu={}
    names=[]
    for child in [p]+p.children(recursive=True):
        try:
            t=child.cpu_times()
            m=child.memory_info()
            names.append(child.name())
            cpu[child.pid]=t.system+t.user
            mem+=m.rss
            private+=m.private
        except psutil.NoSuchProcess: pass
    return time.perf_counter(),cpu,mem/2**20,private/2**20,sorted(names)
def measure(app,iteration,stage,p,c):
    time.sleep(12)
    a=c.get_stats()
    start=sample(p)
    samples=[]
    for _ in range(20):
        time.sleep(1)
        samples.append(sample(p))
    end=samples[-1]
    b=c.get_stats()
    # Accumulate each PID independently, including work before a child exits.
    last=start[1].copy()
    elapsed=0
    for row in samples:
        for pid,t in row[1].items():
            elapsed+=max(0,t-last.get(pid,0))
            last[pid]=t
    changes=sum(x[4]!=start[4] for x in samples)
    if stage!='empty':
        print('Overlay screenshot bytes (base64)',len(c.get_source_screenshot('Overlay','png',640,180,-1).image_data))
    report(width=width,app=app,run=iteration,stage=stage,cpu=round(100*elapsed/(end[0]-start[0])/cores,3),
           rss=round(statistics.mean(x[2] for x in samples),1),private=round(statistics.mean(x[3] for x in samples),1),
           fps=round(b.active_fps,2),renderMs=round(b.average_frame_render_time,3),
           missed=b.render_skipped_frames-a.render_skipped_frames,frames=b.render_total_frames-a.render_total_frames,
           skipped=b.output_skipped_frames-a.output_skipped_frames,encoded=b.output_total_frames-a.output_total_frames,
           changed=changes,processes=end[4])
def bench(app,i):
    folder='Candidate' if app in ['Eco','Balanced','Quality'] else app
    exe=next(p for name in ('KR4V3R-Studio.exe','obs64.exe') for p in (root/folder).rglob(name))
    if not (root/'.disposable-studio-test').exists():
        raise RuntimeError('Run in isolated CI directory only')
    cfg=exe.parents[2]/'config'/'obs-studio'
    plugin=cfg/'plugin_config'/'obs-websocket'
    plugin.mkdir(parents=True,exist_ok=True)
    (cfg/'global.ini').write_text('[General]\nBrowserHWAccel=false\n')
    if folder=='Candidate':
        mode={'Eco':0,'Balanced':1,'Quality':2}[app]
        (cfg.parent/'studio-deck.ini').write_text(f'[performance]\nmode={mode}\n')
    password=secrets.token_urlsafe(24)
    (plugin/'config.json').write_text(json.dumps(dict(server_enabled=True,auth_required=True,server_password=password,server_port=4455,first_load=False,alerts_enabled=False)))
    (cfg/'user.ini').write_text('[General]\nFirstRun=true\n[Basic]\nProfile=Bench\nProfileDir=Bench\n')
    profile=cfg/'basic'/'profiles'/'Bench'
    profile.mkdir(parents=True,exist_ok=True)
    (profile/'basic.ini').write_text(f'[General]\nName=Bench\n[Video]\nBaseCX={width}\nBaseCY={height}\nOutputCX={width}\nOutputCY={height}\nFPSType=0\nFPSCommon=30\n[Output]\nMode=Simple\n[SimpleOutput]\nStreamEncoder=x264\nRecQuality=Stream\nVBitrate=3500\nPreset=veryfast\nFilePath='+root.as_posix()+'\nRecFormat2=mkv\n')
    print('Starting',app,i,exe)
    proc=subprocess.Popen([str(exe),'--portable','--disable-updater','--disable-shutdown-check'],cwd=exe.parent,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    p=psutil.Process(proc.pid)
    try:
        time.sleep(10)
        c=obs.ReqClient(host='127.0.0.1',port=4455,password=password,timeout=8)
        print(c.get_version().obs_version,c.get_video_settings().base_width,c.get_video_settings().output_width)
        assert c.get_video_settings().output_width==width
        scene=c.get_current_program_scene().current_program_scene_name
        measure(app,i,'empty',p,c)
        c.create_input(scene,'Clip','ffmpeg_source',{'is_local_file':True,'local_file':str(video),'looping':True,'hw_decode':False},True)
        c.create_input(scene,'Overlay','browser_source',{'is_local_file':True,'local_file':str(html),'width':640,'height':180,'fps':60 if '--versions' in sys.argv else 30,'fps_custom':True},True)
        measure(app,i,'preview',p,c)
        print(c.get_media_input_status('Clip').media_state)
        c.start_record()
        measure(app,i,'record',p,c)
        out=Path(c.stop_record().output_path)
        print('Recording bytes',out.stat().st_size)
        assert out.stat().st_size>100000
        c.disconnect()
        time.sleep(2)
    finally:
        if p.is_running():
            children=p.children(recursive=True)
            p.kill()
            for child in children:
                try:child.kill()
                except psutil.NoSuchProcess:pass
            proc.wait()
        log=max((cfg/'logs').glob('*.txt'),key=lambda f:f.stat().st_mtime)
        for line in log.read_text(encoding='utf-8-sig',errors='replace').splitlines():
            if any(k in line.lower() for k in ['d3d11 on','base resolution','output resolution','fps:','startup complete','encoder:','total frames','lagged','skipped','listening','loaded scenes','source:','x264 encoder','bitrate:','preset:','failed to','browser process']): print(line)
        import shutil
        shutil.rmtree(cfg)
apps=['OBS','Studio','Studio','OBS','OBS','Studio']
if '--versions' in sys.argv:
    apps=['Studio','Eco','Balanced','Balanced','Studio','Eco','Eco','Balanced','Studio']
for i,app in enumerate(apps):
    bench(app,i)
