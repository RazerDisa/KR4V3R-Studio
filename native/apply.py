"""Apply the Studio overlay only to a disposable OBS 32.1.2 checkout."""
import json
import sys
import zlib
from pathlib import Path

root = Path(sys.argv[1])
files = {}

def edit(name, old, new, n=1):
    path = root / name
    if path not in files:
        files[path] = path.read_text(encoding="utf-8")
    if files[path].count(old) != n:
        raise RuntimeError(f"Unexpected OBS revision at {name}: {old[:60]}")
    files[path] = files[path].replace(old, new)

# Windows resource compiler and Qt use different artwork.
brand = Path(__file__).with_name("branding")
for asset, target in [
    ('KR4V3R-Studio.ico', 'cmake/windows/obs-studio.ico'),
    ('KR4V3R-Studio.png', 'forms/images/obs.png'),
    ('live.png', 'forms/images/tray_active.png'),
    ('paused.png', 'forms/images/obs_paused.png'),
]:
    dest = root / 'frontend' / target
    if not dest.is_file():
        raise RuntimeError(f'Missing original icon: {dest}')
    dest.write_bytes((brand / asset).read_bytes())
edit('frontend/OBSApp.cpp', 'QIcon::fromTheme("obs", QIcon(":/res/images/obs.png"))', 'QIcon(":/res/images/obs.png")')
tray = 'frontend/widgets/OBSBasic_SysTray.cpp'
edit(tray, 'QIcon::fromTheme("obs-tray", trayIconFile)', 'trayIconFile')
edit(tray, 'trayIcon->setToolTip("OBS Studio")', 'trayIcon->setToolTip("KR4V3R Studio")')
edit(tray, 'trayIcon->showMessage("OBS Studio",', 'trayIcon->showMessage("KR4V3R Studio",')

s = "libobs/obs-source.c"
edit("libobs/obs-internal.h", "float user_volume;", "float user_volume;\n\tvolatile long studio_gain[3];\n\tvolatile long studio_duck[3];\n\tfloat studio_ducked[3];\n\tuint64_t studio_video_arrival;")
edit("libobs/obs.h", "EXPORT float obs_source_get_volume(const obs_source_t *source);", """
EXPORT float obs_source_get_volume(const obs_source_t *source);
EXPORT uint64_t studio_video_arrival(obs_source_t *source);
EXPORT void studio_set_gain(obs_source_t *source, int bus, int percent);
EXPORT int studio_get_gain(obs_source_t *source, int bus);
EXPORT void studio_set_duck(obs_source_t *source, int bus, int permille);
""")
edit(s, "da_push_back(source->async_frames, &output);",
     "da_push_back(source->async_frames, &output);\n\t\t\tsource->studio_video_arrival = os_gettime_ns() / 1000000;")
edit(s, "static void obs_source_output_video_internal(", """
uint64_t studio_video_arrival(obs_source_t *source)
{
    if (!source) return 0;
    pthread_mutex_lock(&source->async_mutex);
    uint64_t last = source->studio_video_arrival;
    pthread_mutex_unlock(&source->async_mutex);
    return last;
}
static void obs_source_output_video_internal(""")
edit(s, "source->user_volume = 1.0f;", """source->user_volume = 1.0f;
    for (int bus = 0; bus < 3; bus++) {
        studio_set_gain(source, bus, 100);
        studio_set_duck(source, bus, 1000);
        source->studio_ducked[bus] = 1.0f;
    }""")
edit(s, "new_source->user_volume = source->user_volume;", """new_source->user_volume = source->user_volume;
    for (int bus = 0; bus < 3; bus++)
        studio_set_gain(new_source, bus, studio_get_gain(source, bus));""")
edit(s, "static inline void multiply_output_audio(", """
void studio_set_gain(obs_source_t *source, int bus, int percent)
{
    if (source && bus >= 0 && bus < 3)
        os_atomic_set_long(&source->studio_gain[bus], percent < 0 ? 0 : (percent > 100 ? 100 : percent));
}

int studio_get_gain(obs_source_t *source, int bus)
{
    return source && bus >= 0 && bus < 3 ? (int)os_atomic_load_long(&source->studio_gain[bus]) : 100;
}

static inline void multiply_output_audio(""")
call = "apply_audio_volume(source, mixers, channels, sample_rate);"
# Lowering the music under speech is not the volume of the user: it is never saved and no slider moves.
edit(s, "static inline void multiply_vol_data(", """
void studio_set_duck(obs_source_t *source, int bus, int permille)
{
    if (source && bus >= 0 && bus < 3)
        os_atomic_set_long(&source->studio_duck[bus], permille < 0 ? 0 : (permille > 1000 ? 1000 : permille));
}

static void studio_apply_duck(obs_source_t *source, uint32_t mixers, size_t channels)
{
    for (size_t bus = 1; bus < 3; ++bus) {
        const float from = source->studio_ducked[bus];
        const float to = (float)os_atomic_load_long(&source->studio_duck[bus]) / 1000.0f;
        source->studio_ducked[bus] = to;
        if ((from == 1.0f && to == 1.0f) || !(mixers & source->audio_mixers & (1u << (bus - 1))))
            continue;
        for (size_t ch = 0; ch < channels; ch++) {
            float *out = source->audio_output_buf[bus - 1][ch];
            for (size_t i = 0; i < AUDIO_OUTPUT_FRAMES; i++)
                out[i] *= from + (to - from) * ((float)(i + 1) / (float)AUDIO_OUTPUT_FRAMES);
        }
    }
}

static inline void multiply_vol_data(""")
edit(s, call, call + "\n\tstudio_apply_duck(source, mixers, channels);", 2)
edit(s, call, call + """
    for (size_t track = 0; track < 2; ++track) {
        int percent = studio_get_gain(source, (int)track + 1);
        if (percent != 100 && (mixers & source->audio_mixers & (1u << track)))
            multiply_output_audio(source, track, channels, (float)percent / 100.0f);
    }""", 2)
edit("libobs/audio-monitoring/win32/wasapi-output.c", "float vol = source->user_volume;",
     "float vol = source->user_volume * ((float)studio_get_gain(source, 0) / 100.0f);")
for bus, name in enumerate(["monitor", "track1", "track2"]):
    key = f'"kr4v3r_{name}"'
    line = "obs_source_set_volume(source, (float)volume);"
    edit("libobs/obs.c", line, line + f"""
    obs_data_set_default_int(source_data, {key}, 100);
    studio_set_gain(source, {bus}, (int)obs_data_get_int(source_data, {key}));""")
    line = 'obs_data_set_double(source_data, "volume", volume);'
    edit("libobs/obs.c", line, line + f"""
    obs_data_set_int(source_data, {key}, studio_get_gain(source, {bus}));""")

ui = "frontend/widgets/OBSBasic.cpp"
edit(ui, "if (!first_run && !has_last_version && !Active())", 'if (!first_run && !has_last_version && !Active() && qEnvironmentVariable("KR4V3R_UI_CHECK") != "1")')
lang = 'const char *lang = config_get_string(userConfig, "General", "Language");'
edit("frontend/OBSApp.cpp", lang, 'if (!config_has_user_value(userConfig, "General", "Language"))\n\t\tconfig_set_string(userConfig, "General", "Language", "ru-RU");\n\t' + lang)
# Task Manager, the volume mixer and Windows settings show these names, so Studio is not taken for the original OBS.
edit('frontend/CMakeLists.txt', '$<IF:$<PLATFORM_ID:Windows>,obs64,obs>', '$<IF:$<PLATFORM_ID:Windows>,KR4V3R-Studio,obs>')
rc = 'frontend/cmake/windows/obs.rc.in'
# The emergency stop of the music is an ordinary hotkey of OBS: it works with any window in front and is kept in the profile.
keys = 'frontend/widgets/OBSBasic_Hotkeys.cpp'
edit(keys, 'LoadHotkey(screenshotHotkey, "OBSBasic.Screenshot");', '''LoadHotkey(screenshotHotkey, "OBSBasic.Screenshot");

	static obs_hotkey_id studioStop = OBS_INVALID_HOTKEY_ID;
	if (studioStop != OBS_INVALID_HOTKEY_ID)
		obs_hotkey_unregister(studioStop);
	studioStop = obs_hotkey_register_frontend(
		"KR4V3R.MusicStop", "Музыка: аварийная остановка",
		[](void *, obs_hotkey_id, obs_hotkey_t *, bool pressed) {
			if (!pressed)
				return;
			if (auto *stop = qApp->findChild<QAction *>("StudioMusicStop"))
				stop->trigger();
		},
		nullptr);
	LoadHotkey(studioStop, "KR4V3R.MusicStop");''')
edit(keys, '#include "OBSBasic.hpp"', '#include "OBSBasic.hpp"\n#include <QAction>\n#include <QApplication>')
edit(rc, 'VALUE "CompanyName", "OBS"', 'VALUE "CompanyName", "KR4V3R"')
edit(rc, 'VALUE "FileDescription", "OBS Studio"', 'VALUE "FileDescription", "KR4V3R Studio"')
edit(rc, 'VALUE "InternalName", "obs"', 'VALUE "InternalName", "KR4V3R-Studio"')
edit(rc, 'VALUE "OriginalFilename", "obs"', 'VALUE "OriginalFilename", "KR4V3R-Studio.exe"')
edit(rc, 'VALUE "ProductName", "OBS Studio"', 'VALUE "ProductName", "KR4V3R Studio"')
edit(rc, 'Free and open source software for video recording and live streaming', 'Based on OBS Studio, free and open source software')
edit('plugins/win-dshow/virtualcam-module/virtualcam-filter.cpp', 'in_obs = !!wcsstr(file, obs_process);', 'in_obs = wcsstr(file, obs_process) || wcsstr(file, L"KR4V3R-Studio.exe");')
resources = Path(__file__).parent
def read(name):
    return (resources/name).read_text(encoding="utf-8")
locale_ru = root / "frontend/data/locale/ru-RU.ini"
locale_text = files.get(locale_ru) or locale_ru.read_text(encoding="utf-8")
existing_keys = {line.partition("=")[0] for line in locale_text.splitlines()}
files[locale_ru] = locale_text.rstrip()+"\n"+"".join(
    line+"\n" for line in read("Mixer.ru.ini").splitlines()
    if line.partition("=")[0] not in existing_keys)
def designs():
    # Every design is packed on its own: only the ones on the scene are unpacked.
    # qUncompress expects the size of the original in front of the zlib stream.
    import json, zlib
    def packed(value):
        raw = json.dumps(value, ensure_ascii=False, separators=(',', ':')).encode()
        return len(raw).to_bytes(4, 'big') + zlib.compress(raw, 9)
    def array(name, data):
        return f'static const unsigned char {name}[]={{\n' + ',\n'.join(','.join(map(str, data[i:i+32])) for i in range(0, len(data), 32)) + '};'
    every = json.loads((resources/'designs/designs.json').read_bytes())
    parts = [array(f'design{n}', packed([d])) for n, d in enumerate(every)]
    parts.append(array('designNames', packed([[d['id'], d['name']] for d in every])))
    parts.append('static const struct {const unsigned char *data;int size;} designParts[]={' + ','.join(f'{{design{n},int(sizeof(design{n}))}}' for n in range(len(every))) + '};')
    return 'namespace StudioDonate {\n' + '\n'.join(parts) + '\n}'
def clover():
    rows = []
    for name in ('clover', 'vine'):
        data = (resources/f'clover/{name}.png').read_bytes()
        lines = ',\n'.join(','.join(map(str, data[i:i+32])) for i in range(0, len(data), 32))
        rows.append(f'static const unsigned char {name}Png[]={{\n{lines}}};')
    return 'namespace StudioClover {\n' + '\n'.join(rows) + '\n}'
def themes():
    # The list of templates and the task for ChatGPT, packed for qUncompress.
    def packed(name, raw):
        raw = len(raw).to_bytes(4, 'big') + zlib.compress(raw, 9)
        return f'static const unsigned char {name}[]={{\n' + ',\n'.join(','.join(map(str, raw[i:i+32])) for i in range(0, len(raw), 32)) + '};'
    starters = json.dumps(json.loads((resources/'chat-themes/starters.json').read_bytes()), ensure_ascii=False, separators=(',', ':')).encode()
    guide = (resources.parent/'docs/chat-theme-gpt.ru.md').read_text(encoding='utf-8').encode()
    alerts = json.dumps(json.loads((resources/'alert-themes/starters.json').read_bytes()), ensure_ascii=False, separators=(',', ':')).encode()
    alert_guide = (resources.parent/'docs/alert-theme-gpt.ru.md').read_text(encoding='utf-8').encode()
    return ('namespace StudioTheme {\n' + packed('starterData', starters) + '\n' + packed('guideData', guide) + '\n}\n' +
            'namespace StudioAlertTheme {\n' + packed('starterData', alerts) + '\n' + packed('guideData', alert_guide) + '\n}')
files[root/"frontend/StudioLook.hpp"] = read("StudioLook.hpp")
files[root/"frontend/StudioResize.hpp"] = read("Resize.hpp")
# Overlays of Studio get a real size from the handles on the scene, see Resize.hpp.
preview="frontend/widgets/OBSBasicPreview.cpp"
edit(preview,'#include <widgets/OBSBasic.hpp>\n','#include <widgets/OBSBasic.hpp>\n#include "../StudioResize.hpp"\n')
edit(preview,'\twrapper = obs_scene_save_transform_states(main->GetCurrentScene(), true);\n\tchanged = false;','\twrapper = obs_scene_save_transform_states(main->GetCurrentScene(), true);\n\tStudioResize::take(wrapper, stretchHandle != ItemHandle::None ? stretchItem.Get() : nullptr);\n\tchanged = false;')
edit(preview,'\t\tstretchItem = nullptr;\n\t\tstretchGroup = nullptr;\n\t\tmouseDown = false;','\t\tif (stretchItem && mouseMoved && !cropping)\n\t\t\tStudioResize::settle(stretchItem);\n\t\tstretchItem = nullptr;\n\t\tstretchGroup = nullptr;\n\t\tmouseDown = false;')
edit(preview,'\tOBSDataAutoRelease rwrapper = obs_scene_save_transform_states(main->GetCurrentScene(), true);\n\n\tauto undo_redo = [](const std::string &data) {','\tOBSDataAutoRelease rwrapper = obs_scene_save_transform_states(main->GetCurrentScene(), true);\n\tStudioResize::write(rwrapper);\n\n\tauto undo_redo = [](const std::string &data) {\n\t\tStudioResize::restore(data.c_str());')
edit(preview,'\t\tif (!shiftDown)\n\t\t\tClampAspect(tl, br, size, baseSize);\n\n\t\tvec2_div(&size, &size, &baseSize);\n\t\tobs_sceneitem_set_scale(stretchItem, &size);','''\t\tconst bool sides = stretchFlags & (ITEM_LEFT | ITEM_RIGHT), ends = stretchFlags & (ITEM_TOP | ITEM_BOTTOM);
\t\tconst bool layout = (shiftDown || sides != ends) && StudioResize::overlay(stretchItem);
\t\tif (layout && !StudioResize::web(source) && StudioResize::drag(stretchItem, size, sides, ends)) {
\t\t\tif (stretchFlags & ITEM_LEFT)
\t\t\t\ttl.x = br.x - size.x;
\t\t\telse
\t\t\t\tbr.x = tl.x + size.x;
\t\t\tif (stretchFlags & ITEM_TOP)
\t\t\t\ttl.y = br.y - size.y;
\t\t\telse
\t\t\t\tbr.y = tl.y + size.y;
\t\t} else {
\t\t\tif (!shiftDown && !layout)
\t\t\t\tClampAspect(tl, br, size, baseSize);

\t\t\tvec2_div(&size, &size, &baseSize);
\t\t\tobs_sceneitem_set_scale(stretchItem, &size);
\t\t}''')
edit("frontend/OBSApp_Themes.cpp",'#include "OBSApp.hpp"', '#include "OBSApp.hpp"\n#include "StudioLook.hpp"')
edit("frontend/OBSApp_Themes.cpp","setStyleSheet(stylesheet);",
     'StudioLook::applyApp(stylesheet, QStringLiteral(R"STUDIO(\n' + read("Studio.qss") + ')STUDIO"));')
# No system-wide changes. Only the embedded browser receives the optional PAC.
edit("frontend/OBSApp.cpp",lang,r'''const char *pacSetting = config_get_string(userConfig, "Studio", "MusicPAC");
    qunsetenv("KR4V3R_STUDIO_PAC");
    if (pacSetting && *pacSetting) {
        const QUrl u(QString::fromUtf8(pacSetting), QUrl::StrictMode);
        if (u.isValid() && u.scheme() == "https" && !u.host().isEmpty() && u.userInfo().isEmpty() &&
            !u.hasQuery() && !u.hasFragment() && u.path() == "/proxy.pac" && u.toEncoded().size() < 1024)
            qputenv("KR4V3R_STUDIO_PAC", u.toEncoded());
    }
    ''' + lang)
edit("frontend/OBSApp.cpp", "bool OBSApp::InitLocale()", '#include <QUrl>\nbool OBSApp::InitLocale()')
browser = "plugins/obs-browser/browser-app.cpp"
if (root/browser).exists():
    marker = 'command_line->AppendSwitchWithValue("autoplay-policy", "no-user-gesture-required");'
    edit(browser, marker, marker + "\n" + read("proxy.inc"))
elif sys.platform == 'win32':
    raise RuntimeError("Missing browser submodule")
exec(read("Bridge.py"))
exec(read("Performance.py"))
for unit in [ui,"frontend/OBSApp.cpp"]:
    marker='#include "OBSApp.hpp"' if unit!=ui else '#include "OBSBasic.hpp"'
    edit(unit,marker,marker+'\n'+read("Migration.hpp"))
edit("frontend/OBSApp.cpp","if (!InitGlobalConfig())","if (IsPortableMode()) StudioTransfer::beforeConfig();\n\tif (!InitGlobalConfig())")
edit(ui,'&& qEnvironmentVariable("KR4V3R_UI_CHECK") != "1")','&& qEnvironmentVariable("KR4V3R_UI_CHECK") != "1" && !QFileInfo::exists(StudioTransfer::standardPath()+"/basic"))')
# Subscribe to the internal event producer independently of any TCP clients.
plugin='plugins/obs-websocket/src/obs-websocket.cpp'
if (root/plugin).exists():
    anchor='_eventHandler->SetObsReadyCallback(OnObsReady);'
    edit(plugin,anchor,anchor+'''
    proc_handler_add(obs_get_proc_handler(), "void studio_panel_meters(in bool active)",
        [](void *, calldata_t *args) {
            if (_eventHandler)
                _eventHandler->ProcessSubscriptionChange(calldata_bool(args,"active"), EventSubscription::InputVolumeMeters);
        }, nullptr);''')
headers = "optional QTextDocument QTextCursor QTextBlockFormat QTextCharFormat QScreen QKeyEvent QWheelEvent QMouseEvent QTabBar QAbstractSpinBox QMap QDrag QMimeData QMouseEvent QDropEvent QtEndian QCryptographicHash QSslSocket QStyle QClipboard QGuiApplication QResizeEvent QRadialGradient QCursor QBoxLayout QStyle QColorDialog QPointer QDataStream media-io/audio-io.h QMenu QSpinBox QPainterPath QImageReader QFontMetricsF QRandomGenerator QDesktopServices QFileDialog QJsonDocument QJsonObject QTransform limits thread mutex condition_variable atomic chrono algorithm QSet QImage QMutex QMutexLocker QDir QDateTime QSaveFile QTemporaryDir QProcessEnvironment cmath QFormLayout QJsonArray QListWidget QProgressBar QDoubleSpinBox QAbstractButton QStackedWidget QFrame QLinearGradient QHash functional QScrollBar QPlainTextEdit QTabWidget QEvent memory util/platform.h util/source-profiler.h QAction QVariant vector QPainter QIcon QPen QPixmap QTimer QElapsedTimer QToolBar QToolButton QButtonGroup QRegularExpression QHBoxLayout QFont QProcess QScrollArea QCoreApplication QSettings QDialog QDialogButtonBox QCheckBox QComboBox QDockWidget QGridLayout QInputDialog QLabel QLineEdit QMessageBox QPushButton QSignalBlocker QSlider QUrl QUrlQuery QUuid QVBoxLayout"
edit(ui, '#include "OBSBasic.hpp"', '#include "OBSBasic.hpp"\n' +
     '\n'.join(f'#include <{h}>' for h in headers.split()) + '\n' + '#include "../StudioLook.hpp"\n#include "../StudioResize.hpp"\n' + read('Gpu.inc') + '\n' + read('Guard.hpp') + '\n' + read('GuardView.hpp') + '\n' + read('MusicKit.hpp') + '\n' + read('Routing.hpp') + '\n' + read('MusicRules.hpp') + '\n' + read('MusicLink.hpp') + '\n' + read('Displays.hpp') + '\n' + read('Votes.hpp') + '\n' + read('Designs.hpp') + '\n' + read('DonateView.hpp') + '\n' + designs() + '\n' + read('DonateSource.hpp') + '\n' + clover() + '\n' + read('Clover.hpp') + '\n' + read('ChatArt.hpp') + '\n' + read('ChatTheme.hpp').replace('#include "TavernData.inc"', read('TavernData.inc')) + '\n' + read('ChatFilter.hpp') + '\n' + read('Chat.hpp') + '\n' + themes() + '\n' + read('ThemeEditor.hpp') + '\n' + read('SignalGuard.hpp') + '\n' + read('Link.hpp') + '\n' + read('Engine.hpp').replace('namespace StudioEngine {','namespace StudioEngine {\n'+read('Counters.hpp') + '\n' + read('ServiceCards.hpp'),1).replace('// DIRECT_CONTROL',read('DirectControl.hpp')) + '\n' + read('Pane.hpp') + '\n' + read('ChatScreen.hpp') + '\n' + read('Realtime.hpp') + '\n' + read('Centrifugo.hpp') + '\n' + read('Funds.hpp') + '\n' + read('ChatBot.hpp') + '\n' + read('Voices.hpp') + '\n' + read('Mp3.hpp') + '\n' + read('Speech.hpp') + '\n' + read('AlertTheme.hpp') + '\n' + read('Alerts.hpp') + '\n' + read('AlertSource.hpp') + '\n' + read('AlertEditor.hpp') + '\n' + read('Channel.hpp') + '\n' + read('Category.hpp') + '\n' + read('Moments.hpp') + '\n' + read('Stats.hpp') + '\n' + read('LocalMusic.hpp') + '\n' + read('Events.hpp') + '\n' + read('Automation.hpp') + '\n' + read('Voice.hpp') + '\n' + read('DockPolicy.hpp') + '\n' + read('Startup.hpp') + '\n' + read('DeckTile.hpp'))
edit(ui, "App()->loadAppModules(mfi);", r'''{
        QSettings prefs(QCoreApplication::applicationDirPath()+"/../../config/studio-deck.ini",QSettings::IniFormat);
        const bool standalone=qEnvironmentVariable("KR4V3R_NATIVE_ONLY")=="1";
        const bool browserOff=standalone||!QFileInfo::exists(QCoreApplication::applicationDirPath()+"/../../obs-plugins/64bit/obs-browser.dll")||prefs.value("runtime/noBrowser",false).toBool();
        qApp->setProperty("studioNoBrowser",browserOff);
        qApp->setProperty("studioNoNode",standalone||prefs.value("runtime/noNode",false).toBool()||!QFileInfo::exists(QCoreApplication::applicationDirPath()+"/../../services/node.exe"));
        if(browserOff)obs_add_disabled_module("obs-browser");
    }
    App()->loadAppModules(mfi);''')
edit(ui, "cef = obs_browser_init_panel();", 'cef = qApp->property("studioNoBrowser").toBool()?nullptr:obs_browser_init_panel();')
import shutil
shutil.copytree(resources/"runtime", root/"frontend/studio-runtime", dirs_exist_ok=True)
edit("frontend/CMakeLists.txt", "add_executable(obs-studio)", "add_executable(obs-studio)\nfind_package(Qt6 REQUIRED COMPONENTS Network)\ntarget_link_libraries(obs-studio PRIVATE Qt6::Network)\nadd_subdirectory(studio-runtime)\nif(MSVC)\n  set_source_files_properties(widgets/OBSBasic.cpp PROPERTIES COMPILE_OPTIONS /bigobj)\nendif()\nadd_dependencies(obs-studio studio-runtime)")
edit(ui, "InitOBSCallbacks();", "StudioNative::registerDisplays(); StudioDonate::install(); StudioChat::install(); StudioSpeech::install(); StudioAlerts::install(); StudioLibrary::install(); StudioVotes::install();\n\tQTimer::singleShot(3000, this, [] { StudioChat::screenOn(StudioChat::Screen::load()); });\n\tInitOBSCallbacks();")
edit(ui, 'setWindowTitle(QT_UTF8(name.str().c_str()));',
     'setWindowTitle(QStringLiteral("KR4V3R Studio  •  ") + QT_UTF8(name.str().c_str()));')
settings = 'frontend/settings/OBSBasicSettings.cpp'
edit(settings,'#include "OBSBasicSettings.hpp"', '#include "OBSBasicSettings.hpp"\n#include "../StudioLook.hpp"\n#include <QScreen>\n#include <QFileInfo>\n#include <QTimer>\n#include <QFormLayout>\n#include <QSettings>\n#include <QCheckBox>\n#include <QPushButton>\n#include <QHBoxLayout>')
edit(settings,'ui->setupUi(this);','ui->setupUi(this);\n'+read('Settings.inc'))
edit(settings,'void OBSBasicSettings::SaveSettings()\n{','''void OBSBasicSettings::SaveSettings()
{
    if(auto *box=findChild<QCheckBox *>("StudioKeepDocks")){
        QSettings cfg(QCoreApplication::applicationDirPath()+"/../../config/studio-deck.ini",QSettings::IniFormat);
        cfg.setValue("workspace/keepDocks",box->isChecked());
        if(auto *noBrowser=findChild<QCheckBox *>("StudioNoBrowser"))cfg.setValue("runtime/noBrowser",noBrowser->isChecked());
        if(auto *noNode=findChild<QCheckBox *>("StudioNoNode"))cfg.setValue("runtime/noNode",noNode->isChecked());
        cfg.sync();
        qApp->setProperty("studioKeepDocks",box->isChecked());
    }''')
dock = Path(__file__).with_name("Studio.inc").read_text(encoding="utf-8")
dock = dock.replace("// STUDIO_OVERLAY", read("Overlay.inc"))
dock = 'studio_mark("window");\n' + dock
dock = dock.replace("// MUSIC_PROVIDERS", 'studio_mark("before music");\n'+read("Music.inc")+'\nstudio_mark("after music");\n')
dock = dock.replace("// MUSIC_PAC_UI", read("ProxyUI.inc"))
dock = dock.replace("// MUSIC_ACTIONS", read("MusicActions.inc")+"\n"+read("MusicManage.inc")+"\n"+read("MusicLink.inc")+"\n"+read("LocalMusic.inc"))
dock = dock.replace("layoutStudio->addStretch();", Path(__file__).with_name("Services.inc").read_text(encoding="utf-8") + "\nstudio_mark(\"after services\");\n" + read("Link.inc") + "\nlayoutStudio->addStretch();")
dock += '\nstudio_mark("before deck");\n' + Path(__file__).with_name("Deck.inc").read_text(encoding="utf-8")
dock += '\nstudio_mark("after deck");\n' + Path(__file__).with_name("Workspace.inc").read_text(encoding="utf-8")
dock = dock.replace("auto showDockStudio =",read("BroadcastUI.inc")+"\nauto showDockStudio =")
dock = dock.replace("// NATIVE_CONTROLS",read("Sections.inc")+'\nstudio_mark("Sections");')
dock = dock.replace("// STUDIO_ICONS", Path(__file__).with_name("Icons.inc").read_text(encoding="utf-8"))
dock = dock.replace("// PERFORMANCE_UI", read("Performance.inc").replace("// STUDIO_GUARD",read("Guard.inc"))+'\nstudio_mark("Performance");')
dock += '\nstudio_mark("after workspace");QTimer::singleShot(100,this,[](){studio_mark("first event");});QTimer::singleShot(4000,this,[](){studio_mark("4 seconds");});QTimer::singleShot(12000,this,[](){studio_mark("ready",true);HEAP_OPTIMIZE_RESOURCES_INFORMATION trim{HEAP_OPTIMIZE_RESOURCES_CURRENT_VERSION,0};if(qEnvironmentVariableIsSet("STUDIO_PROFILE")){HeapSetInformation(nullptr,HeapOptimizeResources,&trim,sizeof(trim));HeapCompact(GetProcessHeap(),0);}studio_mark("trimmed");});'
dock += "\n" + read("Migration.inc") + "\n" + read("AppUpdate.inc")
for name in ["Pages","Editor","Layout","Thumbs","Preview"]:
    dock = dock.replace("// STUDIO_"+name.upper(),read(name+".inc")+'\nstudio_mark("'+name+'");')
dock += "\n" + read("Check.inc")
line = "OnEvent(OBS_FRONTEND_EVENT_FINISHED_LOADING);"
edit(ui, line, "{\n" + dock + "\n}\n\t" + line)
stream = 'frontend/widgets/OBSBasic_Streaming.cpp'
edit('frontend/widgets/OBSBasic.hpp','OBSService service;', '''OBSService service;
    bool studioTwitchBusy = false;
    QString StudioTwitchSlot() const;
    QJsonObject StudioTwitchCall(QString action,QString slot,QString client);''')
edit(stream,'#include <qt-wrappers.hpp>', '#include <qt-wrappers.hpp>\n'+read('Broadcast.inc'))
edit(stream,'if (auth && auth->broadcastFlow()) {','''if (studioTwitchBusy) return;
    OBSService destination=service;
    const auto slot=StudioTwitchSlot();
    if(!slot.isEmpty()){
        if(auth){
            QMessageBox::warning(this,"Twitch",QStringLiteral("Сначала отключите другой аккаунт в настройках трансляции профиля."));
            return;
        }
        const auto key=StudioTwitchCall("stream",slot,{}).value("key").toString();
        if(key.isEmpty()||slot!=StudioTwitchSlot()||disableOutputsRef||outputHandler->StreamingActive())return;
        OBSDataAutoRelease cfg=obs_data_create();
        obs_data_set_string(cfg,"service","Twitch");
        obs_data_set_string(cfg,"server","auto");
        obs_data_set_string(cfg,"key",key.toUtf8().constData());
        OBSServiceAutoRelease session=obs_service_create("rtmp_common","Twitch Studio",cfg,nullptr);
        if(!session){DisplayStreamStartError();return;}
        destination=static_cast<obs_service_t *>(session);
    }
    if (auth && auth->broadcastFlow()) {''')
edit(stream,'auto finish_stream_setup = [&](bool setupStreamingResult)', 'auto finish_stream_setup = [this,destination](bool setupStreamingResult)')
edit(stream,'outputHandler->StartStreaming(service)', 'outputHandler->StartStreaming(destination)')
edit(stream,'outputHandler->SetupStreaming(service,', 'outputHandler->SetupStreaming(destination,')
edit(stream,'auto action = (auth && auth->external())', 'auto action = (!StudioTwitchSlot().isEmpty() || (auth && auth->external()))')

edit('frontend/widgets/OBSBasic_Docks.cpp','\taddDockWidget(area, dock);','''    if(extraBrowser && property("studioCreateInline").toBool()){
        dock->hide();
        dock->setParent(this,Qt::Widget);
    }else addDockWidget(area,dock);''')
for path, content in files.items():
    path.write_text(content, encoding="utf-8")
print("Studio overlay installed", len(files), "files")
