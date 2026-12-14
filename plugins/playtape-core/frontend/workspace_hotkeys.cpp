#include "frontend/workspace_hotkeys.hpp"

#include "playtape_workspace.hpp"
#include "audio_mixer_card.hpp"
#include "clip_editor_widget.hpp"
#include "clip_library_widget.hpp"
#include "../core/config.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>
#include <util/bmem.h>

#include <QDir>
#include <QFileInfo>
#include <QListWidget>
#include <QStandardPaths>

#include <cstdint>
#include <vector>

namespace playtape::frontend {

namespace {

// OBS calls these on its hotkey thread: only queue work to the main thread here.
// Tab index travels in the callback `data` pointer (registered below).
void on_hk_switch_tab(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	auto *ws = PlayTapeWorkspace::instance();
	if (pressed && ws) {
		const int tab = static_cast<int>(reinterpret_cast<intptr_t>(data));
		QMetaObject::invokeMethod(ws, "switch_to_tab", Qt::QueuedConnection, Q_ARG(int, tab));
	}
}

// Newest recording in the current record folder (fallback: Movies). Main thread only:
// reads the OBS frontend record path.
QString newest_recording_path()
{
	char *rec_path_c = obs_frontend_get_current_record_output_path();
	QString rec_path = rec_path_c ? QString::fromUtf8(rec_path_c) : QString();
	if (rec_path_c) bfree(rec_path_c);

	if (rec_path.isEmpty()) {
		rec_path = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
	}
	if (!QDir(rec_path).exists()) {
		rec_path = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
	}
	const QStringList filters{"*.mp4", "*.mkv"};
	const QFileInfoList files = QDir(rec_path).entryInfoList(filters, QDir::Files, QDir::Time);
	return files.isEmpty() ? QString() : files.first().absoluteFilePath();
}

void on_hk_open_editor(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	auto *ws = PlayTapeWorkspace::instance();
	if (!pressed || !ws) {
		return;
	}
	QMetaObject::invokeMethod(ws, []() {
		auto *ws = PlayTapeWorkspace::instance();
		if (!ws) return;
		const QString path = newest_recording_path();
		if (!path.isEmpty()) {
			ws->open_clip_editor(path);
		}
	}, Qt::QueuedConnection);
}

#ifdef PLAYTAPE_DEV_TOOLS
// DEV-01: demo/screenshot hotkeys and the Composition Doctor exist only in developer builds.
// The target is fetched again on the main thread inside the queued call, like the
// per-hotkey lambdas did before.
template <typename GetTarget, typename Action>
void run_on_demo_target(bool pressed, GetTarget get_target, Action action)
{
	if (!pressed) {
		return;
	}
	auto *ws = PlayTapeWorkspace::instance();
	if (!ws) {
		return;
	}
	if (!get_target(ws)) {
		return;
	}
	QMetaObject::invokeMethod(get_target(ws), [get_target, action]() mutable {
		auto *ws = PlayTapeWorkspace::instance();
		auto *target = ws ? get_target(ws) : nullptr;
		if (target) {
			action(target);
		}
	}, Qt::QueuedConnection);
}

void on_hk_demo_trim(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	run_on_demo_target(pressed, [](PlayTapeWorkspace *ws) { return ws->clip_editor(); },
			   [](ClipEditorWidget *ed) {
				   ed->set_trim_range_for_demo(1500, 5500);
				   ed->set_export_preset_index(1);
			   });
}

void on_hk_demo_progress(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	run_on_demo_target(pressed, [](PlayTapeWorkspace *ws) { return ws->clip_editor(); },
			   [](ClipEditorWidget *ed) { ed->simulate_progress_for_screenshot(62); });
}

void on_hk_demo_search(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	run_on_demo_target(pressed, [](PlayTapeWorkspace *ws) { return ws->clip_library(); },
			   [](ClipLibraryWidget *lib) { lib->set_search_query_for_demo("Replay"); });
}

void on_hk_demo_filter_fav(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	run_on_demo_target(pressed, [](PlayTapeWorkspace *ws) { return ws->clip_library(); },
			   [](ClipLibraryWidget *lib) { lib->toggle_favorites_for_demo(true); });
}

void on_hk_demo_filter_game(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	run_on_demo_target(pressed, [](PlayTapeWorkspace *ws) { return ws->clip_library(); },
			   [](ClipLibraryWidget *lib) { lib->select_game_filter_for_demo(1); });
}

void on_hk_doctor(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance(), "on_composition_doctor_clicked", Qt::QueuedConnection);
	}
}

#endif // PLAYTAPE_DEV_TOOLS

void on_hk_preview(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance(), []() {
			bool curr = Config::instance().data().preview_enabled;
			PlayTapeWorkspace::instance()->set_preview_display_enabled(!curr);
		}, Qt::QueuedConnection);
	}
}

void on_hk_classic(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance(), []() {
			PlayTapeWorkspace::set_playtape_mode(!PlayTapeWorkspace::is_playtape_mode());
		}, Qt::QueuedConnection);
	}
}

void on_hk_toggle_mixer(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance(), []() {
			auto *w = PlayTapeWorkspace::instance();
			if (w && w->audio_mixer()) {
				w->audio_mixer()->toggle_collapsed();
			}
		}, Qt::QueuedConnection);
	}
}

void on_hk_select_source(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance(), []() {
			auto *w = PlayTapeWorkspace::instance();
			auto *list = w ? w->sources_list() : nullptr;
			if (list && list->count() > 0) {
				const int next = (list->currentRow() + 1) % list->count();
				list->setCurrentRow(next);
			}
		}, Qt::QueuedConnection);
	}
}

} // namespace

static std::vector<obs_hotkey_id> s_nav_hotkeys;

void register_workspace_hotkeys()
{
	if (!s_nav_hotkeys.empty()) {
		return;
	}
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.NavGames", "PlayTape: Go to Games Tab", on_hk_switch_tab,
							     reinterpret_cast<void *>(static_cast<intptr_t>(0))));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.NavClips", "PlayTape: Go to Clips Tab", on_hk_switch_tab,
							     reinterpret_cast<void *>(static_cast<intptr_t>(1))));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.NavStudio", "PlayTape: Go to Studio Tab", on_hk_switch_tab,
							     reinterpret_cast<void *>(static_cast<intptr_t>(2))));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.NavSettings", "PlayTape: Go to Settings Tab", on_hk_switch_tab,
							     reinterpret_cast<void *>(static_cast<intptr_t>(3))));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.TogglePreview", "PlayTape: Toggle Video Preview", on_hk_preview, nullptr));
#ifdef PLAYTAPE_DEV_TOOLS
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.ToggleClassicMode", "PlayTape: Toggle Classic Mode", on_hk_classic, nullptr));
#endif
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.ToggleMixer", "PlayTape: Toggle Audio Mixer", on_hk_toggle_mixer, nullptr));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.SelectNextSource", "PlayTape: Select Next Source", on_hk_select_source, nullptr));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.OpenEditor", "PlayTape: Open Clip Editor", on_hk_open_editor, nullptr));
#ifdef PLAYTAPE_DEV_TOOLS
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.DemoTrim", "PlayTape: Demo Trim", on_hk_demo_trim, nullptr));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.DemoProgress", "PlayTape: Demo Progress", on_hk_demo_progress, nullptr));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.DemoSearch", "PlayTape: Demo Search", on_hk_demo_search, nullptr));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.DemoFilterFav", "PlayTape: Demo Filter Fav", on_hk_demo_filter_fav, nullptr));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.DemoFilterGame", "PlayTape: Demo Filter Game", on_hk_demo_filter_game, nullptr));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.OpenDoctor", "PlayTape: Open Composition Doctor", on_hk_doctor, nullptr));
#endif
}

void unregister_workspace_hotkeys()
{
	for (auto id : s_nav_hotkeys) {
		obs_hotkey_unregister(id);
	}
	s_nav_hotkeys.clear();
}

} // namespace playtape::frontend
