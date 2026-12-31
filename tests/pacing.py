"""Compile the actual patched Tick against lightweight CEF and clock stand-ins."""
from pathlib import Path
import tempfile, subprocess, sys
p=Path(sys.argv[1])/'plugins/obs-browser/obs-browser-source.cpp'
s=p.read_text(encoding="utf-8")
tick=s[s.index('void BrowserSource::Tick()'):s.index('extern void ProcessCef();',s.index('void BrowserSource::Tick()'))]
fixture=r"""
#include <cassert>
#include <cstdint>
int cap=30;
uint64_t interval=0;
int studio_browser_limit(){return cap;}
uint64_t obs_get_frame_interval_ns(){return interval;}
template<class T> using CefRefPtr=T*;
struct CefBrowser {
    int rate=0,updates=0;
    CefBrowser *GetHost(){return this;}
    void SetWindowlessFrameRate(int fps){rate=fps;updates++;}
};
struct BrowserSource {
    CefBrowser b;
    int fps=60,studioApplied=-1;
    uint64_t studioPhase=500000000ULL;
    bool reset_frame=false,create_browser=false,fps_custom=false;
    bool CreateBrowser(){assert(false);return false;}
    CefBrowser *GetBrowser(){return &b;}
    template<class T> void ExecuteOnBrowser(T func,bool){func(&b);}
    void Tick();
};
""" + tick + r"""
int main(){
    for (int canvas : {24,30,50,60,120}) {
        for(int limit : {0,15,30}) {
            cap=limit;
            interval=1000000000ULL/canvas;
            BrowserSource s;
            s.fps=canvas;
            int frames=0;
            for(int i=0;i<canvas*10;i++){s.Tick();frames+=s.reset_frame;s.reset_frame=false;}
            int expected=limit && limit<canvas ? limit : canvas;
#ifdef BROWSER_EXTERNAL_BEGIN_FRAME_ENABLED
            assert(frames==expected*10);
#else
            assert(s.b.rate==expected && s.b.updates==1);
#endif
        }
    }
    BrowserSource custom;
    custom.fps_custom=true;
    for(int limit : {30,15,0}) {
        cap=limit;
        custom.Tick();
        assert(custom.b.rate==(limit ? limit : 60));
    }
    custom.fps=10;
    cap=15;
    custom.Tick();
    assert(custom.b.rate==10);
}
"""
with tempfile.TemporaryDirectory() as d:
    source=Path(d)/'rate.cpp'
    source.write_text('#include <initializer_list>\n'+fixture)
    for flags in [[],['-DENABLE_BROWSER_SHARED_TEXTURE'],['-DENABLE_BROWSER_SHARED_TEXTURE','-DBROWSER_EXTERNAL_BEGIN_FRAME_ENABLED']]:
        subprocess.run(['g++','-std=c++17','-Wall','-Werror',*flags,str(source),'-o',str(source.with_suffix(''))],check=True)
        subprocess.run([str(source.with_suffix(''))],check=True)
print('All three browser paths passed')

# The preview limit: the function from the patched libobs against several frame rates.
d=(Path(sys.argv[1])/'libobs/obs-display.c').read_text(encoding='utf-8')
due=d[d.index('static volatile long studio_preview_cap'):d.index('static inline bool render_display_begin(')]
check=r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define os_atomic_load_long(p) (*(p))
#define os_atomic_set_long(p,v) (*(p)=(v))
struct obs_display {bool studio_limited;uint64_t studio_drawn;uint32_t cx,cy,next_cx,next_cy;};
typedef struct obs_display obs_display_t;
""" + due + r"""
int main(void){
    const int canvas[]={24,30,50,60,120,144},limit[]={0,15,30};
    for(int c=0;c<6;c++)for(int l=0;l<3;l++){
        struct obs_display d={0};
        studio_limit_display(&d);studio_limit_display(NULL);
        studio_set_preview_limit(limit[l]);assert(studio_preview_limit()==limit[l]);
        const uint64_t frame=1000000000ULL/canvas[c];
        int drawn=0;
        for(int i=0;i<canvas[c]*10;i++)drawn+=studio_display_due(&d,1000000000000ULL+i*frame,frame);
        const int most=limit[l]&&limit[l]<canvas[c]?limit[l]:canvas[c];
        if(drawn>most*10*115/100||drawn<most*10*80/100){printf("canvas %d limit %d: %d\n",canvas[c],limit[l],drawn);return 1;}
        if(most==canvas[c])assert(drawn==canvas[c]*10);
        d.next_cx=5;assert(studio_display_due(&d,d.studio_drawn+1,frame));
        struct obs_display projector={0};
        for(int i=0;i<100;i++)assert(studio_display_due(&projector,1000000000000ULL+i*frame,frame));
    }
    return 0;
}
"""
with tempfile.TemporaryDirectory() as d:
    source=Path(d)/'display.c'
    source.write_text(check)
    subprocess.run(['gcc','-std=c11','-Wall','-Werror',str(source),'-o',str(source.with_suffix(''))],check=True)
    subprocess.run([str(source.with_suffix(''))],check=True)
print('Preview limit passed')
