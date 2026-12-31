# Atomic mode shared with the separately built browser module. No source reload.
edit("libobs/obs.h", "EXPORT uint32_t obs_get_lagged_frames(void);", """EXPORT uint32_t obs_get_lagged_frames(void);
EXPORT int studio_browser_limit(void);
EXPORT void studio_set_browser_limit(int fps);
/* Frames per second of the displays marked below, 0 is no limit. Outputs are not touched. */
EXPORT int studio_preview_limit(void);
EXPORT void studio_set_preview_limit(int fps);
EXPORT void studio_limit_display(obs_display_t *display);""")
edit("libobs/obs-internal.h", "	bool use_clear_workaround;\n\n	struct obs_display *next;", """	bool use_clear_workaround;
	bool studio_limited;
	uint64_t studio_drawn;

	struct obs_display *next;""")
edit("libobs/obs-display.c", "static inline bool render_display_begin(", """static volatile long studio_preview_cap = 0;
int studio_preview_limit(void) { return (int)os_atomic_load_long(&studio_preview_cap); }
void studio_set_preview_limit(int fps) { os_atomic_set_long(&studio_preview_cap, fps > 0 ? fps : 0); }
void studio_limit_display(obs_display_t *display)
{
	if (display)
		display->studio_limited = true;
}

/* A resized window is drawn at once. The window keeps the last picture between the frames. */
static bool studio_display_due(struct obs_display *display, uint64_t now, uint64_t frame)
{
	const long cap = os_atomic_load_long(&studio_preview_cap);
	if (display->studio_limited && cap > 0 && display->cx == display->next_cx && display->cy == display->next_cy &&
	    now - display->studio_drawn + frame / 2 < 1000000000ULL / (uint64_t)cap)
		return false;
	display->studio_drawn = now;
	return true;
}

static inline bool render_display_begin(""")
edit("libobs/obs-display.c", """	pthread_mutex_lock(&display->draw_info_mutex);

	cx = display->next_cx;""", """	pthread_mutex_lock(&display->draw_info_mutex);
	if (!studio_display_due(display, os_gettime_ns(), obs_get_frame_interval_ns())) {
		pthread_mutex_unlock(&display->draw_info_mutex);
		return;
	}

	cx = display->next_cx;""")
edit("libobs/obs-display.c", '#include "obs-internal.h"', '#include "obs-internal.h"\n#include <util/platform.h>')
edit("frontend/widgets/OBSBasic.cpp", "obs_display_add_draw_callback(window->GetDisplay(), OBSBasic::RenderMain, this);", "obs_display_add_draw_callback(window->GetDisplay(), OBSBasic::RenderMain, this);\n\t\tstudio_limit_display(window->GetDisplay());")
edit("frontend/widgets/OBSBasic_StudioMode.cpp", "obs_display_add_draw_callback(window->GetDisplay(), OBSBasic::RenderProgram, this);", "obs_display_add_draw_callback(window->GetDisplay(), OBSBasic::RenderProgram, this);\n\t\tstudio_limit_display(window->GetDisplay());")
anchor = 'void studio_set_gain(obs_source_t *source, int bus, int percent)'
edit("libobs/obs-source.c", anchor, """static volatile long studio_cap = 30;
int studio_browser_limit(void) { return (int)os_atomic_load_long(&studio_cap); }
void studio_set_browser_limit(int fps) { os_atomic_set_long(&studio_cap, fps == 15 || fps == 30 ? fps : 0); }

""" + anchor)
bs = "plugins/obs-browser/obs-browser-source.cpp"
if (root/bs).exists():
    edit(bs[:-3]+"hpp", "bool fps_custom = false;", """bool fps_custom = false;
    uint64_t studioPhase = 500000000ULL;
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
        studioPhase = 500000000ULL;
    }
    const int cap = studio_browser_limit();
#if defined(ENABLE_BROWSER_SHARED_TEXTURE) && defined(BROWSER_EXTERNAL_BEGIN_FRAME_ENABLED)
    if (!fps_custom) {
        const uint64_t step = obs_get_frame_interval_ns() * (uint64_t)cap;
        if (!cap || step >= 999999950ULL) {
            reset_frame = true;
            studioPhase = 500000000ULL;
        } else {
            studioPhase += step;
            if (studioPhase >= 1000000000ULL) {
                reset_frame = true;
                studioPhase -= 1000000000ULL;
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
