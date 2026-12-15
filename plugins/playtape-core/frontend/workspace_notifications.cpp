// A-01: banner notifications of the workspace (save feedback, output errors, tray clicks),
// moved out of playtape_workspace.cpp.

#include "playtape_workspace.hpp"
#include "frontend/game_icon_cache.hpp"
#include "frontend/output_error_text.hpp"
#include "frontend/short_clip_trimmer.hpp"
#include "tr_text.hpp"
#include "pt_style.hpp"
#include "icon_helper.hpp"
#include "workspace_theme.hpp"
#include "../core/clip_save_pipeline.hpp"
#include "../core/logger.hpp"
#include "../core/notification_manager.hpp"

#include <obs-frontend-api.h>

#include <QDesktopServices>
#include <QFrame>
#include <QLabel>
#include <QListWidget>
#include <QPointer>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <memory>

namespace playtape::frontend {

void PlayTapeWorkspace::show_smart_clips_notice()
{
	show_notification(tr_text("PlayTape.Smart.MigrationNotice",
		"Smart Clips zostały wyłączone: to funkcja eksperymentalna. Włącz je ponownie w Ustawienia → Smart Clips."));
}

namespace {

// OBS output errors the user can fix in the recording settings; anything else points to diagnostics.
bool is_settings_error(int code)
{
	switch (code) {
	case OBS_OUTPUT_BAD_PATH:
	case OBS_OUTPUT_NO_SPACE:
	case OBS_OUTPUT_UNSUPPORTED:
	case OBS_OUTPUT_ENCODE_ERROR:
		return true;
	default:
		return false;
	}
}


} // namespace

void PlayTapeWorkspace::show_output_error(bool replay, bool starting, int code)
{
	const QString message = output_error_text(replay, starting, code);
	if (message.isEmpty()) return;

	const QString banner = titled_error(message);
	const bool repeated = !m_notification_banner->isHidden() && m_notification_label->text() == banner_markup(banner);
	const auto open_settings = [this](int row) {
		switch_tab(WorkspaceTab::Settings);
		m_settings_nav_list->setCurrentRow(row);
	};
	show_notification(banner, true, tr_text("PlayTape.Output.OpenDiagnostics", "Diagnostyka"),
			  [open_settings]() { open_settings(5); });
	if (is_settings_error(code)) {
		set_banner_link(tr_text("PlayTape.Output.OpenRecording", "Ustawienia nagrywania"),
				[open_settings]() { open_settings(0); });
	}
	m_notification_timer->stop(); // Keep the recovery action available on return from the tray.

	// Without a visible window nobody sees the banner: tell the tray once per message.
	const bool window_hidden = !window()->isVisible() || window()->isMinimized();
	if (!repeated && window_hidden) core::NotificationManager::instance().notify_output_error(message);
}

void PlayTapeWorkspace::style_banner(bool is_error)
{
	set_pt_class(m_notification_banner, is_error ? "ptBannerErr" : "ptBannerOk");
	set_pt_class(m_notification_label, is_error ? "ptBannerErrText" : "ptBannerOkText");
	set_pt_class(m_notification_action_btn, is_error ? "PlayTapeSecondaryBtn" : "PlayTapePrimaryBtn");
	m_notification_icon->setVisible(is_error);
	m_notification_icon->setPixmap(IconHelper::alert_icon(18, theme_color("@danger@")).pixmap(18, 18));
}

void PlayTapeWorkspace::set_banner_link(const QString &text, std::function<void()> action)
{
	m_notification_link = std::move(action);
	m_notification_link_btn->setText(text);
	m_notification_link_btn->setVisible(true);
}

void PlayTapeWorkspace::show_notification(const QString &text, bool is_error, const QString &action_text, std::function<void()> action)
{
	if (!m_notification_banner || !m_notification_label) return;

	m_notification_label->setText(banner_markup(text));
	m_notification_action = action;
	m_notification_link = nullptr;
	m_notification_link_btn->setVisible(false);
	style_banner(is_error);

	const bool has_action = !action_text.isEmpty() && action;
	if (has_action) m_notification_action_btn->setText(action_text);
	m_notification_action_btn->setVisible(has_action);

	m_notification_banner->setVisible(true);
	if (m_notification_timer) m_notification_timer->start(6000);
}

void PlayTapeWorkspace::on_notification_close_clicked()
{
	if (m_notification_banner) {
		m_notification_banner->setVisible(false);
	}
	if (m_notification_timer) {
		m_notification_timer->stop();
	}
	m_notification_action = nullptr;
}

namespace {

QString saved_notification_text(const core::ClipSaveResult &result)
{
	if (!result.is_smart_clip) {
		return QString(tr_text("PlayTape.Ws.ReplaySaved", "Powtórka zapisana pomyślnie (%1)!"))
			.arg(QString::fromStdString(result.file_name));
	}
	const std::string &what = result.smart_event_description.empty() ? result.file_name : result.smart_event_description;
	return QString(tr_text("PlayTape.Ws.SmartSaved", "⚡ Smart Clip zapisany: %1!")).arg(QString::fromStdString(what));
}

// What the user sees after the save, shared with the "library cleaned" callback of the pipeline.
struct SavedClipFeedback {
	QString text;
	QString clip_path;
};

} // namespace

void PlayTapeWorkspace::show_library_cleaned(const QString &saved_text, const QString &clip_path, int moved)
{
	const QString note =
		tr_text("PlayTape.Ws.LibraryCleaned", "Limit biblioteki: %1 najstarszych klipów przeniesiono do Kosza.").arg(moved);
	show_notification(saved_text + " " + note, false, "Edytuj klip", [self = QPointer<PlayTapeWorkspace>(this), clip_path]() {
		if (self) self->open_clip_editor(clip_path);
	});
}

// A-02b: rename/move, registration, marker, short clip, library limit and tray notification live in
// core/clip_save_pipeline; the workspace only shows the result.
void PlayTapeWorkspace::handle_replay_saved_feedback()
{
	core::ClipSaveHooks hooks;
	hooks.remember_game_icon = [](const GameIdentity &identity) {
		remember_game_icon(QString::fromStdString(identity.game_name), QString::fromStdWString(identity.exe_path));
	};
	hooks.trim_short_clip = [](const core::ClipMetadata &probed, int keep, const GameIdentity &identity,
				   double mark_before_end) {
		trim_saved_clip_to_last_seconds(QString::fromStdString(probed.file_path), probed.duration_seconds, keep,
						 identity, mark_before_end);
	};
	const auto feedback = std::make_shared<SavedClipFeedback>();
	hooks.library_cleaned = [self = QPointer<PlayTapeWorkspace>(this), feedback](int moved) {
		if (self) self->show_library_cleaned(feedback->text, feedback->clip_path, moved);
	};

	const auto result = core::handle_replay_buffer_saved(hooks);
	if (!result) return;
	feedback->clip_path = QString::fromStdString(result->clip_path);
	feedback->text = saved_notification_text(*result);

	update_recent_clip_display();
	show_notification(feedback->text, false, "Edytuj klip", [this, path = feedback->clip_path]() { open_clip_editor(path); });
}

namespace {

void open_release_page(const QString &url)
{
	if (url.startsWith("https://github.com/")) QDesktopServices::openUrl(QUrl(url));
}

void open_folder(const QString &path)
{
	if (!path.isEmpty()) QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

} // namespace

void PlayTapeWorkspace::on_notification_clicked(const QString &action_type, const QString &target_path)
{
	Logger::info(QString("PlayTapeWorkspace: Notification clicked, action=%1, target=%2").arg(action_type, target_path).toStdString());
	show_and_activate_window();

	if (action_type == "replay_saved") {
		switch_tab(WorkspaceTab::Clips);
		if (!target_path.isEmpty() && m_clip_editor_widget) open_clip_editor(target_path);
	} else if (action_type == "update_available") {
		open_release_page(target_path);
	} else if (action_type == "session_summary") {
		switch_tab(WorkspaceTab::Clips); // S-01: newest clips are first in the library
	} else if (action_type == "low_disk") {
		open_folder(target_path);
	}
}

} // namespace playtape::frontend
