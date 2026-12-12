// A-01: tab navigation and the Studio-only video preview, moved out of playtape_workspace.cpp.

#include "playtape_workspace.hpp"
#include "clip_editor_widget.hpp"
#include "audio_mixer_card.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "views/studio_view.hpp"
#include "../core/config.hpp"
#include "../core/logger.hpp"

#include <obs-frontend-api.h>
#include <util/bmem.h>

#include <QDir>
#include <QFileInfo>
#include <QMainWindow>
#include <QStandardPaths>
#include <QPushButton>
#include <QStackedWidget>
#include <string>

namespace playtape::frontend {

namespace {

const QColor kNavActive("#8178FF");
const QColor kNavIdle("#B0BACC");

// Indexed by WorkspaceTab.
QString view_title(WorkspaceTab tab)
{
	const QString titles[] = {
		tr_text("PlayTape.Nav.Capture", "Przechwytywanie"), tr_text("PlayTape.Nav.Clips", "Klipy"),
		tr_text("PlayTape.Nav.Studio", "Studio"), tr_text("PlayTape.Nav.Settings", "Ustawienia"),
		tr_text("PlayTape.Editor.TitleDefault", "Edytor klipów"),
	};
	return titles[static_cast<int>(tab)];
}

QString preview_toggle_text(bool enabled)
{
	return enabled ? tr_text("PlayTape.Header.PreviewEnabled", "Podgląd wideo: Wł")
		       : tr_text("PlayTape.Header.PreviewDisabled", "Podgląd wideo: Wył");
}

} // namespace

// Checks the rail button of the active tab (the editor belongs to Clips) and tints its icon.
void PlayTapeWorkspace::update_nav_rail(WorkspaceTab tab)
{
	const bool clips = tab == WorkspaceTab::Clips || tab == WorkspaceTab::ClipEditor;
	const struct {
		QPushButton *button;
		QIcon (*icon)(int, const QColor &);
		bool active;
	} items[] = {
		{m_nav_games_btn, IconHelper::gamepad_icon, tab == WorkspaceTab::Games},
		{m_nav_clips_btn, IconHelper::film_icon, clips},
		{m_nav_studio_btn, IconHelper::studio_icon, tab == WorkspaceTab::Studio},
		{m_nav_settings_btn, IconHelper::settings_icon, tab == WorkspaceTab::Settings},
	};
	for (const auto &item : items) {
		item.button->setChecked(item.active);
		item.button->setIcon(item.icon(18, item.active ? kNavActive : kNavIdle));
	}
}

// Preview rendering and audio peak meters only run on the Studio tab (saves CPU and GPU).
// The preview is opt-in for every visit: it never stays enabled in the background.
void PlayTapeWorkspace::apply_studio_tab_state(bool studio)
{
	if (auto *mixer = audio_mixer()) {
		mixer->set_meter_updates_enabled(studio);
	}
	set_preview_display_enabled(false);
	if (studio) {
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
	default:
		break;
	}
}

void PlayTapeWorkspace::switch_tab(WorkspaceTab tab)
{
	Logger::info("PlayTapeWorkspace: switching to tab " + std::to_string(static_cast<int>(tab)));

	if (tab != WorkspaceTab::ClipEditor && m_clip_editor_widget) {
		m_clip_editor_widget->unload_clip();
	}
	update_nav_rail(tab);
	if (m_replay_status_pill) {
		m_replay_status_pill->setVisible(tab != WorkspaceTab::Games); // the page itself shows the state
	}
	m_header_view_title->setText(view_title(tab));
	m_view_stack->setCurrentIndex(static_cast<int>(tab));
	apply_studio_tab_state(tab == WorkspaceTab::Studio);
	refresh_tab_content(tab);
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
