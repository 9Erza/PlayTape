// A-01: startup wiring of PlayTapeWorkspace::initialize: screen / tray / single-instance signals,
// startup prompts and the command-line automation flags, moved out of playtape_workspace.cpp.

#include "playtape_workspace.hpp"
#include "frontend/overlay_toast.hpp"
#include "frontend/ui_tour.hpp"
#include "no_sources_dialog.hpp"
#include "tray_manager.hpp"
#include "clip_editor_widget.hpp"
#include "clip_library_widget.hpp"
#include "clip_timeline_widget.hpp"
#include "views/games_view.hpp"
#include "views/settings/diagnostics_page.hpp"
#include "views/settings/smart_clips_page.hpp"
#include "../core/clip_index_manager.hpp"
#include "../core/config.hpp"
#include "../core/encoder_manager.hpp"
#include "../core/logger.hpp"
#include "../core/notification_manager.hpp"
#include "../core/release_check.hpp"
#include "../platform/windows/single_instance_manager.hpp"

#include <obs-frontend-api.h>
#include <util/bmem.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QScreen>
#include <QStandardPaths>
#include <QTimer>
#include <algorithm>
#include <functional>
#include <initializer_list>

namespace playtape::frontend {

namespace {

// --tab-editor: open the newest recording, or the empty editor page when there is none.
void open_newest_recording_in_editor(PlayTapeWorkspace &workspace)
{
	char *rec_path_c = obs_frontend_get_current_record_output_path();
	QString rec_path = rec_path_c ? QString::fromUtf8(rec_path_c) : QString();
	if (rec_path_c) bfree(rec_path_c);
	if (rec_path.isEmpty() || !QDir(rec_path).exists()) {
		rec_path = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
	}
	const QFileInfoList files = QDir(rec_path).entryInfoList({"*.mp4", "*.mkv"}, QDir::Files, QDir::Time);
	if (files.isEmpty()) {
		workspace.switch_to_tab(4);
	} else {
		workspace.open_clip_editor(files.first().absoluteFilePath());
	}
}

using FlagAction = std::function<void(PlayTapeWorkspace &)>;

void run_later(int delay_ms, FlagAction action)
{
	QTimer::singleShot(delay_ms, [action]() {
		if (auto *workspace = PlayTapeWorkspace::instance()) action(*workspace);
	});
}

// Runs action on the workspace after delay_ms when any of the flags is on the command line.
// Lambdas written inside PlayTapeWorkspace members keep access to its private state.
void run_for_flag(const QStringList &args, std::initializer_list<const char *> flags, int delay_ms, FlagAction action)
{
	const bool wanted = std::any_of(flags.begin(), flags.end(), [&](const char *flag) { return args.contains(flag); });
	if (wanted) run_later(delay_ms, std::move(action));
}

// UX-02: first run, or no hardware encoder configured although one is available.
bool wants_first_run_wizard()
{
	const auto &encoders = EncoderManager::instance();
	return !Config::instance().data().first_run_completed ||
	       (!encoders.hardware_recording_configured() && encoders.best_recommended_encoder());
}

// REL-04 / DEC-6: opt-in, at most once a day, notification only.
void schedule_update_check()
{
	if (!core::ReleaseChecker::instance().should_check_on_start()) return;
	QObject::connect(&core::ReleaseChecker::instance(), &core::ReleaseChecker::finished,
			 [](int result, const QString &version, const QString &url, const QString &) {
				 if (result == static_cast<int>(core::ReleaseCheckResult::NewerAvailable)) {
					 core::NotificationManager::instance().notify_update_available(version.toStdString(),
												       url.toStdString());
				 }
			 });
	QTimer::singleShot(15000, []() { core::ReleaseChecker::instance().check_now(); });
}

// T-06: --ui-tour [dir] takes automatic screenshots of every view, then exits cleanly.
QString ui_tour_output_dir(const QStringList &args)
{
	const int next = args.indexOf("--ui-tour") + 1;
	const bool has_dir = next > 0 && next < args.size() && !args.at(next).startsWith("--");
	return has_dir ? args.at(next) : QDir::currentPath() + "/ui-tour";
}

} // namespace

void PlayTapeWorkspace::connect_screen_signals(QMainWindow *mainWindow)
{
	// Multi-Monitor dynamic hot-plug handling
	QObject::connect(qGuiApp, &QGuiApplication::screenAdded, mainWindow, [](QScreen *) {
		Logger::info("Multi-monitor: screen added. Refreshing display list.");
		if (s_instance) {
			QMetaObject::invokeMethod(s_instance, "refresh_display_settings", Qt::QueuedConnection);
		}
	});
	QObject::connect(qGuiApp, &QGuiApplication::screenRemoved, mainWindow, [](QScreen *) {
		Logger::info("Multi-monitor: screen removed. Refreshing display list and verifying bounds.");
		if (s_instance) {
			QMetaObject::invokeMethod(s_instance, "refresh_display_settings", Qt::QueuedConnection);
			s_instance->validate_window_geometry();
		}
	});
	QObject::connect(qGuiApp, &QGuiApplication::primaryScreenChanged, mainWindow, [](QScreen *) {
		Logger::info("Multi-monitor: primary screen changed.");
		if (s_instance) {
			QMetaObject::invokeMethod(s_instance, "refresh_display_settings", Qt::QueuedConnection);
		}
	});
}

void PlayTapeWorkspace::connect_shell_signals(QMainWindow *mainWindow, const QStringList &args)
{
	// M3-E: single instance (bypassed with --multi), then the tray, which must own the
	// PlayTape host window, never the hidden OBS engine window.
	platform::SingleInstanceManager::instance().check_and_claim_instance(args.contains("--multi"));
	QMainWindow *tray_owner = s_host_window ? s_host_window.data() : mainWindow;
	frontend::TrayManager::instance().initialize(tray_owner);
	core::NotificationManager::instance().set_tray_icon(frontend::TrayManager::instance().tray_icon());
	if (s_instance) {
		s_instance->watch_window_for_power_save(tray_owner);
	}
	connect_tray_signals();
	connect_instance_signals();
	connect_notification_signals();
}

void PlayTapeWorkspace::connect_tray_signals()
{
	QObject::connect(&frontend::TrayManager::instance(), &frontend::TrayManager::window_hidden, []() {
		if (s_instance) s_instance->on_window_hidden_to_tray();
	});
	QObject::connect(&frontend::TrayManager::instance(), &frontend::TrayManager::window_restored, []() {
		if (s_instance) s_instance->on_window_restored_from_tray();
	});
}

void PlayTapeWorkspace::connect_instance_signals()
{
	auto &instance = platform::SingleInstanceManager::instance();
	QObject::connect(&instance, &platform::SingleInstanceManager::activation_requested, []() {
		if (s_instance) {
			s_instance->show_and_activate_window();
		} else if (s_main_window) {
			s_main_window->showNormal();
			s_main_window->activateWindow();
			s_main_window->raise();
		}
	});
	QObject::connect(&instance, &platform::SingleInstanceManager::quit_requested, []() {
		Logger::info("PlayTapeWorkspace: IPC quit requested, initiating clean exit via TrayManager.");
		frontend::TrayManager::instance().request_exit();
	});
}

void PlayTapeWorkspace::connect_notification_signals()
{
	auto &notifications = core::NotificationManager::instance();
	QObject::connect(&notifications, &core::NotificationManager::toast_requested,
			 [](const QString &text) { OverlayToast::show_message(text); });
	QObject::connect(&notifications, &core::NotificationManager::notification_clicked,
			 [](const QString &action_type, const QString &target_path) {
				 if (s_instance) s_instance->on_notification_clicked(action_type, target_path);
			 });
}

void PlayTapeWorkspace::schedule_tab_flags(const QStringList &args)
{
	// Automation & testing helpers: open one tab shortly after the window is up (first flag wins).
	const auto has = [&args](std::initializer_list<const char *> flags) {
		return std::any_of(flags.begin(), flags.end(), [&](const char *flag) { return args.contains(flag); });
	};
	if (has({"--tab-settings", "--settings"})) {
		run_for_flag(args, {"--tab-settings", "--settings"}, 150, [](PlayTapeWorkspace &w) { w.switch_to_tab(3); });
	} else if (has({"--tab-clips"})) {
		run_for_flag(args, {"--tab-clips"}, 150, [](PlayTapeWorkspace &w) { w.switch_to_tab(1); });
	} else if (has({"--tab-studio"})) {
		run_for_flag(args, {"--tab-studio"}, 150, [](PlayTapeWorkspace &w) { w.switch_to_tab(2); });
	} else {
		run_for_flag(args, {"--tab-editor", "--editor"}, 150, open_newest_recording_in_editor);
	}
}

// DEC-9: once, and only where it can be read.
void PlayTapeWorkspace::show_pending_smart_clips_notice()
{
	if (!isVisible()) return;
	show_smart_clips_notice();
	Config::instance().update([](ConfigData &d) { d.smart_clips_notice_pending = false; });
}

void PlayTapeWorkspace::schedule_startup_prompts(const QStringList &args)
{
	if (args.contains("--ui-tour")) return; // screenshots must not meet dialogs or network checks

	schedule_update_check();
	if (wants_first_run_wizard()) {
		run_later(1200, [](PlayTapeWorkspace &w) { w.run_first_run_wizard(); }); // once, after the window is up
	}
	if (Config::instance().data().smart_clips_notice_pending) {
		run_later(2500, [](PlayTapeWorkspace &w) { w.show_pending_smart_clips_notice(); });
	}
}

void PlayTapeWorkspace::schedule_launch_flags(const QStringList &args)
{
	const QString tour_dir = ui_tour_output_dir(args);
	run_for_flag(args, {"--ui-tour"}, 1500, [tour_dir](PlayTapeWorkspace &w) {
		QMainWindow *window = s_host_window ? s_host_window.data() : s_main_window.data();
		if (window) run_ui_tour(&w, window, tour_dir);
	});
	run_for_flag(args, {"--open-about"}, 350, [](PlayTapeWorkspace &w) { w.on_about_playtape_clicked(); });
	run_for_flag(args, {"--simulate-crash", "--show-crash-banner"}, 200, [](PlayTapeWorkspace &w) {
		if (w.m_crash_recovery_banner) w.m_crash_recovery_banner->setVisible(true);
	});
	run_for_flag(args, {"--open-export-dialog"}, 350, [](PlayTapeWorkspace &w) {
		if (w.m_diagnostics_page) w.m_diagnostics_page->export_diagnostics_dialog();
	});
	run_for_flag(args, {"--open-no-sources"}, 350, [](PlayTapeWorkspace &w) {
		NoSourcesDialog dlg(&w);
		dlg.exec();
	});
	run_for_flag(args, {"--open-crash-dialog"}, 350, [](PlayTapeWorkspace &w) { w.on_crash_details_clicked(); });
}

#ifdef PLAYTAPE_DEV_TOOLS
// U-03: demo / screenshot flags exist only in builds with -DPLAYTAPE_DEV_TOOLS=ON.
void PlayTapeWorkspace::schedule_dev_demo_flags(const QStringList &args)
{
	schedule_dev_smart_status_flags(args);
	schedule_dev_editor_demo_flag(args);
	const auto after = [&args](const char *flag, int delay_ms, FlagAction action) {
		run_for_flag(args, {flag}, delay_ms, std::move(action));
	};
	after("--simulate-update-available", 250, [](PlayTapeWorkspace &w) {
		if (!w.m_diagnostics_page) return;
		w.switch_tab(WorkspaceTab::Settings);
		w.m_diagnostics_page->simulate_update_found();
	});
	after("--demo-smart-settings", 250, [](PlayTapeWorkspace &w) {
		w.switch_tab(WorkspaceTab::Settings);
		if (w.m_smart_clips_page) w.m_smart_clips_page->simulate_active_status();
	});
	after("--demo-smart-event", 250, [](PlayTapeWorkspace &w) {
		w.switch_tab(WorkspaceTab::Games);
		w.show_notification("⚡ Smart Clip wykryty: CS2: Potrójne zabójstwo (Triple Kill)! Zapisywanie za 8s...",
				    false, "Szczegóły zdarzenia");
	});
	after("--demo-smart-library", 250, [](PlayTapeWorkspace &w) {
		w.switch_tab(WorkspaceTab::Clips);
		if (w.m_clip_library) w.m_clip_library->select_source_filter_for_demo(1);
	});
}

void PlayTapeWorkspace::schedule_dev_smart_status_flags(const QStringList &args)
{
	static const struct {
		const char *flag;
		const char *text;
		const char *style;
	} kStatuses[] = {
		{"--demo-smart-cs2", "⚡ Smart Clips: Połączono z CS2 GSI • Oczekiwanie na zdarzenia",
		 "color: #4ade80; font-size: 12px; font-weight: 700;"},
		{"--demo-smart-lol", "⚡ Smart Clips: Połączono z Riot Live Client API (Eryk) • Oczekiwanie na zdarzenia",
		 "color: #8178FF; font-size: 12px; font-weight: 700;"},
		{"--demo-smart-scheduled", "⚡ Smart Clips: Zdarzenie zarejestrowane! Trwa zbieranie materiału post-roll (5s)...",
		 "color: #facc15; font-size: 12px; font-weight: 700;"},
	};
	for (const auto &status : kStatuses) {
		run_for_flag(args, {status.flag}, 250, [status](PlayTapeWorkspace &w) {
			w.switch_tab(WorkspaceTab::Games);
			if (w.m_games_view_page) w.m_games_view_page->set_smart_status(status.text, status.style);
		});
	}
}

void PlayTapeWorkspace::schedule_dev_editor_demo_flag(const QStringList &args)
{
	run_for_flag(args, {"--demo-smart-editor"}, 350, [](PlayTapeWorkspace &w) {
		if (!w.m_clip_editor_widget) return;
		const auto clips = core::ClipIndexManager::instance().get_all_clips();
		const QString clip_path = clips.empty() ? QString() : QString::fromStdString(clips.front().file_path);
		w.switch_tab(WorkspaceTab::ClipEditor);
		if (!clip_path.isEmpty() && QFile::exists(clip_path)) {
			w.m_clip_editor_widget->load_clip(clip_path);
		}
		if (w.m_clip_editor_widget->timeline()) {
			w.m_clip_editor_widget->timeline()->set_highlight_marker(42500);
			w.m_clip_editor_widget->timeline()->set_position(42500);
		}
	});
}
#endif

} // namespace playtape::frontend
