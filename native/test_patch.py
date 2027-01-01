"""Compile the actual Studio gain blocks extracted from patched libobs with a minimal PCM fixture."""
from pathlib import Path
import tempfile
import subprocess
import sys
lib = Path(sys.argv[1]) / 'libobs'
src = (lib / 'obs-source.c').read_text(encoding="utf-8")
monitor = (lib / 'audio-monitoring/win32/wasapi-output.c').read_text(encoding="utf-8")
functions = src[src.index('void studio_set_gain('):src.index('static inline void multiply_vol_data(')]
start = src.index('for (size_t track = 0; track < 2; ++track)')
loop = src[start:src.index('\n    }',start)+6]
assert src.count(loop) == 2
assert src.count('}\n\tstudio_apply_duck(source, mixers, channels);') == 2
vol = next(l for l in monitor.splitlines() if 'float vol = source->user_volume' in l)
fixture = """
#include <stdint.h>
#include <stddef.h>
#include <assert.h>
#include <stdatomic.h>
#define AUDIO_OUTPUT_FRAMES 4
#define os_atomic_set_long atomic_store
#define os_atomic_load_long atomic_load
typedef struct {
    _Atomic long studio_gain[3];
    _Atomic long studio_duck[3];
    float studio_ducked[3];
    float user_volume;
    float *audio_output_buf[3][2];
    unsigned audio_mixers;
} obs_source_t;
""" + functions + """
static float render(obs_source_t *source, unsigned mixers, size_t channels) {
""" + loop + vol + """
    return vol;
}
int main(void) {
    float pcm[3][8];
    obs_source_t s = {.user_volume=0.5f,.audio_mixers=7};
    for(int t=0;t<3;t++)s.audio_output_buf[t][0]=pcm[t];
    studio_set_gain(&s,1,60);
    studio_set_gain(&s,2,-1);
    for(int h=0;h<=100;h++) {
        studio_set_gain(&s,0,h);
        for(int t=0;t<3;t++) for(int i=0;i<8;i++) pcm[t][i]=i%2 ? -1.f : 1.f;
        assert(render(&s,7,2)==0.5f*((float)h/100.f));
        for(int i=0;i<8;i++) {
            assert(pcm[0][i]==(i%2 ? -.6f : .6f));
            assert(pcm[1][i]==0.f);
            assert(pcm[2][i]==(i%2 ? -1.f : 1.f));
        }
    }
    studio_set_gain(&s,2,150);
    assert(studio_get_gain(&s,2)==100);
    studio_set_gain(&s,1,0);
    render(&s,2,2);
    assert(pcm[0][0]==.6f);
    // Lowering under speech: a ramp over one block, then a steady level; the other tracks are untouched.
    for(int t=0;t<3;t++)s.audio_output_buf[t][1]=pcm[t]+4;
    for(int b=0;b<3;b++){studio_set_duck(&s,b,1000);s.studio_ducked[b]=1.f;}
    studio_set_duck(&s,1,500);
    for(int pass=0;pass<2;pass++){
        for(int t=0;t<3;t++)for(int i=0;i<8;i++)pcm[t][i]=1.f;
        studio_apply_duck(&s,7,2);
        for(int i=0;i<8;i++){
            assert(pcm[0][i]==(pass?.5f:1.f-.125f*(float)(i%4+1)));
            assert(pcm[1][i]==1.f&&pcm[2][i]==1.f);
        }
    }
    studio_set_duck(&s,1,5000);studio_set_duck(&s,9,0);
    for(int i=0;i<8;i++)pcm[0][i]=1.f;
    s.audio_mixers=6;studio_apply_duck(&s,7,2);
    assert(pcm[0][0]==1.f&&s.studio_ducked[1]==1.f);
}
"""
with tempfile.TemporaryDirectory() as d:
    p = Path(d)/'pcm.c'
    p.write_text(fixture)
    subprocess.run(['gcc','-std=c11','-Wall','-Werror',str(p),'-o',str(p.with_suffix(''))],check=True)
    subprocess.run([str(p.with_suffix(''))],check=True)
print('101 monitor levels, stereo, track isolation and clamps passed')
