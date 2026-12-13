// A-01: tab navigation and the Studio-only video preview, moved out of playtape_workspace.cpp.

#include "playtape_workspace.hpp"
#include "clip_editor_widget.hpp"
#include "audio_mixer_card.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "views/studio_view.hpp"
#include "clip_library_widget.hpp"
#include "../core/config.hpp"
#include "../core/logger.hpp"

#include <obs-frontend-api.h>
#include <util/bmem.h>

#include <QDir>
#include <QFileInfo>
#include <QMainWindow>
#include <QStandardPaths>
#include <QPushButton>
#include <QToolButton>
#include <QStackedWidget>
#include <string>

namespace playtape::frontend {

namespace {

const QColor kNavActive("#FFFFFF");
const QColor kNavIdle("#8F8AB0");

// Indexed by WorkspaceTab.
QString view_title(WorkspaceTab tab)
{
	const QString titles[] = {
		tr_text("PlayTape.Nav.Capture", "Przechwytywanie"), tr_text("PlayTape.Nav.Clips", "Klipy"),
		tr_text("PlayTape.Nav.Studio", "Studio"), tr_text("PlayTape.Nav.Settings", "Ustawienia"),
		tr_text("PlayTape.Editor.TitleDefault", "Edytor klipów"),
		tr_text("PlayTape.Player.Title", "Odtwarzacz nagrań PlayTape"),
		tr_text("PlayTape.Nav.MixerPage", "Mikser audio"),
	};
	return titles[static_cast<int>(tab)];
}

// Audio peak meters are drawn on the Studio and Mixer pages only (no idle polling elsewhere).
bool meters_run_on(WorkspaceTab tab)
{
	return tab == WorkspaceTab::Studio || tab == WorkspaceTab::Mixer;
}

QString preview_toggle_text(bool enabled)
{
	return enabled ? tr_text("PlayTape.Header.PreviewEnabled", "Podgląd wideo: Wł")
		       : tr_text("PlayTape.Header.PreviewDisabled", "Podgląd wideo: Wył");
}

// Rail index for a tab (Games, Clips, Studio, Settings, Editor); the override wins (rail shortcuts).
int nav_active_index(WorkspaceTab tab, int override)
{
	if (override >= 0) return override;
	constexpr int by_tab[] = {0, 1, 3, 6, 1, 1, 4}; // Mixer tab highlights the mixer rail button
	const int idx = static_cast<int>(tab);
	return (idx >= 0 && idx < 7) ? by_tab[idx] : 0;
}

} // namespace

// Checks the rail button of the active tab (the editor belongs to Clips) and tints its icon.
void PlayTapeWorkspace::update_nav_rail(WorkspaceTab tab)
{
	const int active = nav_active_index(tab, m_nav_highlight_index);
	const struct {
		QToolButton *button;
		QIcon (*icon)(int, const QColor &);
	} items[] = {
		{m_nav_games_btn, IconHelper::home_icon},
		{m_nav_clips_btn, IconHelper::film_icon},
		{m_nav_games_discovery_btn, IconHelper::gamepad_icon},
		{m_nav_studio_btn, IconHelper::studio_icon},
		{m_nav_mixer_btn, IconHelper::audio_icon},
		{m_nav_diagnostics_btn, IconHelper::activity_icon},
		{m_nav_settings_btn, IconHelper::settings_icon},
	};
	for (int i = 0; i < 7; ++i) {
		if (!items[i].button) continue;
		items[i].button->setChecked(i == active);
		items[i].button->setIcon(items[i].icon(20, i == active ? kNavActive : kNavIdle));
	}
}

// Preview rendering and audio peak meters only run on the Studio tab (saves CPU and GPU).
// The preview is opt-in for every visit: it never stays enabled in the background.
void PlayTapeWorkspace::apply_studio_tab_state(bool meters_screen)
{
	if (auto *mixer = audio_mixer()) {
		mixer->set_meter_updates_enabled(meters_screen);
	}
	set_preview_display_enabled(false);
	if (meters_screen) {
		if (m_studio_view) m_studio_view->set_preview_enabled(false);
	} else if (s_canvas_editor) {
		s_canvas_editor->setVisible(false);
	}
}

void PlayTapeWorkspace::refresh_tab_content(WorkspaceTab tab)
{
	switch (tab) {
	case WorkspaceTab::Clips:
		refresh_clips_library();
		break;
	case WorkspaceTab::Studio:
		refresh_profiles_list();
		refresh_scenes_list();
		refresh_sources_list();
		break;
	case WorkspaceTab::ClipEditor:
		if (m_clip_editor_widget) m_clip_editor_widget->setFocus();
		break;
	case WorkspaceTab::Mixer:
		if (auto *mixer = audio_mixer()) mixer->refresh_mixer_state();
		break;
	default:
		break;
	}
}

void PlayTapeWorkspace::on_tab_left(WorkspaceTab tab)
{
	if (m_view_stack->currentIndex() == static_cast<int>(WorkspaceTab::Player) && tab != WorkspaceTab::Player) {
		if (auto *library = clip_library()) library->resume_previews();
	}
	if (tab != WorkspaceTab::ClipEditor && m_clip_editor_widget) m_clip_editor_widget->unload_clip();
}

void PlayTapeWorkspace::on_tab_shown(WorkspaceTab tab)
{
	apply_studio_tab_state(meters_run_on(tab));
	refresh_tab_content(tab);
	if (tab == WorkspaceTab::Settings) update_settings_library_card(); // AP-07a library mini-card
}

void PlayTapeWorkspace::switch_tab(WorkspaceTab tab)
{
	Logger::info("PlayTapeWorkspace: switching to tab " + std::to_string(static_cast<int>(tab)));
	m_nav_highlight_index = -1;
	on_tab_left(tab);
	update_nav_rail(tab);
	// AP-02: the replay pill stays visible on every tab (header cluster is the single capture status).
	m_header_view_title->setText(view_title(tab));
	m_header_view_title->setToolTip(view_title(tab)); // AP-08a: full title when compact-clipped
	m_view_stack->setCurrentIndex(static_cast<int>(tab));
	on_tab_shown(tab);
}

void PlayTapeWorkspace::open_clip_editor(const QString &file_path)
{
	if (m_clip_editor_widget) {
		m_clip_editor_widget->load_clip(file_path);
		switch_tab(WorkspaceTab::ClipEditor);
	}
}

// F6 and --tab-editor: opens the newest recording of the OBS output folder, or the empty editor.
void PlayTapeWorkspace::open_newest_recording_in_editor()
{
	char *rec_path_c = obs_frontend_get_current_record_output_path();
	QString rec_path = rec_path_c ? QString::fromUtf8(rec_path_c) : QString();
	if (rec_path_c) bfree(rec_path_c);
	if (rec_path.isEmpty() || !QDir(rec_path).exists()) {
		rec_path = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
	}
	const QFileInfoList files = QDir(rec_path).entryInfoList({"*.mp4", "*.mkv"}, QDir::Files, QDir::Time);
	if (files.isEmpty()) {
		switch_tab(WorkspaceTab::ClipEditor);
	} else {
		open_clip_editor(files.first().absoluteFilePath());
	}
}

// The preview is a Studio-only mode: needs a visible, non-minimised window on the Studio tab.
bool PlayTapeWorkspace::studio_preview_possible() const
{
	QMainWindow *surface = s_host_window ? s_host_window.data() : s_main_window.data();
	if (!isVisible() || !surface) return false;
	if (!surface->isVisible() || surface->isMinimized()) return false;
	return m_view_stack && m_view_stack->currentIndex() == static_cast<int>(WorkspaceTab::Studio);
}

void PlayTapeWorkspace::show_preview_in_obs(bool enable)
{
	if (s_main_window) {
		QMetaObject::invokeMethod(s_main_window, "EnablePreviewDisplay", Q_ARG(bool, enable));
		if (enable) QMetaObject::invokeMethod(s_main_window, "setPreviewScalingWindow");
	}
	if (!s_canvas_editor) return;
	s_canvas_editor->setVisible(enable);
	if (enable) {
		s_canvas_editor->raise();
		s_canvas_editor->update();
	}
}

void PlayTapeWorkspace::update_preview_toggle(bool enable)
{
	if (m_preview_toggle_btn) {
		m_preview_toggle_btn->setChecked(enable);
		m_preview_toggle_btn->setText(preview_toggle_text(enable));
		m_preview_toggle_btn->setIcon(IconHelper::eye_icon(enable, 14, enable ? kNavActive : kNavIdle));
	}
	if (m_studio_view) m_studio_view->set_preview_enabled(enable);
}

void PlayTapeWorkspace::set_preview_display_enabled(bool enable)
{
	enable = enable && studio_preview_possible();
	show_preview_in_obs(enable);
	Config::instance().data().preview_enabled = enable;
	update_preview_toggle(enable);
}

bool PlayTapeWorkspace::is_preview_display_enabled() const
{
	return Config::instance().data().preview_enabled;
}

} // namespace playtape::frontend
