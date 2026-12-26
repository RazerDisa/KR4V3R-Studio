# Atomic mode shared with the separately built browser module. No source reload.
edit("libobs/obs.h", "EXPORT uint32_t obs_get_lagged_frames(void);", """EXPORT uint32_t obs_get_lagged_frames(void);
EXPORT int studio_browser_limit(void);
EXPORT void studio_set_browser_limit(int fps);""")
anchor = 'void studio_set_gain(obs_source_t *source, int bus, int percent)'
edit("libobs/obs-source.c", anchor, """static volatile long studio_cap = 30;
int studio_browser_limit(void) { return (int)os_atomic_load_long(&studio_cap); }
void studio_set_browser_limit(int fps) { os_atomic_set_long(&studio_cap, fps == 15 || fps == 30 ? fps : 0); }

""" + anchor)
bs = "plugins/obs-browser/obs-browser-source.cpp"
if (root/bs).exists():
    edit(bs[:-3]+"hpp", "bool fps_custom = false;", """bool fps_custom = false;
    uint64_t studioPhase = 0;
    int studioApplied = -1;""")
    start = 'void BrowserSource::Tick()'
    end = 'extern void ProcessCef();'
    old = (root/bs).read_text(encoding="utf-8")
    tick = old[old.index(start):old.index(end,old.index(start))]
    assert 'SetWindowlessFrameRate' in tick and 'reset_frame = true;' in tick
    edit(bs, tick, """void BrowserSource::Tick()
{
    if (create_browser && CreateBrowser()) {
        create_browser = false;
        studioApplied = -1;
        studioPhase = 0;
    }
    const int cap = studio_browser_limit();
#if defined(ENABLE_BROWSER_SHARED_TEXTURE) && defined(BROWSER_EXTERNAL_BEGIN_FRAME_ENABLED)
    if (!fps_custom) {
        const uint64_t step = obs_get_frame_interval_ns() * (uint64_t)cap;
        if (!cap || step >= 999999950ULL) {
            reset_frame = true;
            studioPhase = 0;
        } else {
            studioPhase += step;
            if (studioPhase >= 999999950ULL) {
                reset_frame = true;
                studioPhase = studioPhase >= 1000000000ULL ? studioPhase - 1000000000ULL : 0;
            }
        }
        return;
    }
#endif
    int requested = fps;
#if defined(ENABLE_BROWSER_SHARED_TEXTURE) && !defined(BROWSER_EXTERNAL_BEGIN_FRAME_ENABLED)
    if (!fps_custom) {
        const uint64_t interval = obs_get_frame_interval_ns();
        if (!interval) return;
        requested = (int)(1000000000ULL / interval);
    }
#endif
    if (requested <= 0) return;
    const int target = cap && cap < requested ? cap : requested;
    if (studioApplied != target && GetBrowser()) {
        ExecuteOnBrowser([target](CefRefPtr<CefBrowser> browser) {
            browser->GetHost()->SetWindowlessFrameRate(target);
        }, true);
        studioApplied = target;
    }
}

""")
