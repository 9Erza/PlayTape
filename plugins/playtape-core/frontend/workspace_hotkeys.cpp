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

#include <vector>

namespace playtape::frontend {

namespace {

// OBS calls these on its hotkey thread: only queue work to the main thread here.
void on_hk_games(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance(), "switch_to_tab", Qt::QueuedConnection, Q_ARG(int, 0));
	}
}

void on_hk_clips(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance(), "switch_to_tab", Qt::QueuedConnection, Q_ARG(int, 1));
	}
}

void on_hk_studio(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance(), "switch_to_tab", Qt::QueuedConnection, Q_ARG(int, 2));
	}
}

void on_hk_settings(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance(), "switch_to_tab", Qt::QueuedConnection, Q_ARG(int, 3));
	}
}

void on_hk_open_editor(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance(), []() {
			auto *ws = PlayTapeWorkspace::instance();
			if (!ws) return;
			char *rec_path_c = obs_frontend_get_current_record_output_path();
			QString rec_path = rec_path_c ? QString::fromUtf8(rec_path_c) : QString();
			if (rec_path_c) bfree(rec_path_c);

			if (rec_path.isEmpty() || !QDir(rec_path).exists()) {
				rec_path = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
			}
			QDir dir(rec_path);
			QStringList filters{"*.mp4", "*.mkv"};
			QFileInfoList files = dir.entryInfoList(filters, QDir::Files, QDir::Time);
			if (!files.isEmpty()) {
				ws->open_clip_editor(files.first().absoluteFilePath());
			}
		}, Qt::QueuedConnection);
	}
}

#ifdef PLAYTAPE_DEV_TOOLS
// DEV-01: demo/screenshot hotkeys and the Composition Doctor exist only in developer builds.
void on_hk_demo_trim(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance() && PlayTapeWorkspace::instance()->clip_editor()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance()->clip_editor(), []() {
			auto *ed = PlayTapeWorkspace::instance()->clip_editor();
			if (ed) {
				ed->set_trim_range_for_demo(1500, 5500);
				ed->set_export_preset_index(1);
			}
		}, Qt::QueuedConnection);
	}
}

void on_hk_demo_progress(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance() && PlayTapeWorkspace::instance()->clip_editor()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance()->clip_editor(), []() {
			auto *ed = PlayTapeWorkspace::instance()->clip_editor();
			if (ed) {
				ed->simulate_progress_for_screenshot(62);
			}
		}, Qt::QueuedConnection);
	}
}

void on_hk_demo_search(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance() && PlayTapeWorkspace::instance()->clip_library()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance()->clip_library(), []() {
			auto *lib = PlayTapeWorkspace::instance()->clip_library();
			if (lib) lib->set_search_query_for_demo("Replay");
		}, Qt::QueuedConnection);
	}
}

void on_hk_demo_filter_fav(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance() && PlayTapeWorkspace::instance()->clip_library()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance()->clip_library(), []() {
			auto *lib = PlayTapeWorkspace::instance()->clip_library();
			if (lib) lib->toggle_favorites_for_demo(true);
		}, Qt::QueuedConnection);
	}
}

void on_hk_demo_filter_game(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed && PlayTapeWorkspace::instance() && PlayTapeWorkspace::instance()->clip_library()) {
		QMetaObject::invokeMethod(PlayTapeWorkspace::instance()->clip_library(), []() {
			auto *lib = PlayTapeWorkspace::instance()->clip_library();
			if (lib) lib->select_game_filter_for_demo(1);
		}, Qt::QueuedConnection);
	}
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
			if (w && w->sources_list() && w->sources_list()->count() > 0) {
				int next = (w->sources_list()->currentRow() + 1) % w->sources_list()->count();
				w->sources_list()->setCurrentRow(next);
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
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.NavGames", "PlayTape: Go to Games Tab", on_hk_games, nullptr));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.NavClips", "PlayTape: Go to Clips Tab", on_hk_clips, nullptr));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.NavStudio", "PlayTape: Go to Studio Tab", on_hk_studio, nullptr));
	s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.NavSettings", "PlayTape: Go to Settings Tab", on_hk_settings, nullptr));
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
