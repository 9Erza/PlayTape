#include <obs-module.h>
#include <obs-frontend-api.h>
#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QDockWidget>
#include <QMainWindow>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QUrl>

#include "core/logger.hpp"
#include "core/config.hpp"
#include "core/service_manager.hpp"
#include "core/audio_manager.hpp"
#include "core/crash_recovery_manager.hpp"
#include "frontend/obs_frontend_gateway.hpp"
#include "frontend/foundation_dock.hpp"
#include "frontend/playtape_workspace.hpp"
#include "frontend/startup_recovery_window.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/tray_manager.hpp"
#include "core/diagnostics_service.hpp"

#ifdef _WIN32
#include <windows.h>
#endif

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("playtape-core", "en-US")

namespace {

QPointer<playtape::frontend::FoundationDockWidget> s_foundation_widget;
QPointer<playtape::frontend::StartupRecoveryWindow> s_startup_recovery;
bool s_ui_initialized = false;

// Whether the window should stay in the tray after start (setting, --minimize-to-tray or legacy flag).
bool start_hidden_requested(bool initialized, bool tray_icon_visible)
{
	playtape::frontend::PlayTapeWorkspace::StartVisibility in;
	in.initialized = initialized;
	in.tray_available = QSystemTrayIcon::isSystemTrayAvailable();
	in.tray_icon_visible = tray_icon_visible;
	in.start_minimized_setting = playtape::Config::instance().data().start_minimized_to_tray;
	in.minimize_argument = QCoreApplication::arguments().contains(QStringLiteral("--minimize-to-tray"));
	in.legacy_hide = qApp->property("playtapeLegacyHideOnStart").toBool();
	return playtape::frontend::PlayTapeWorkspace::should_start_hidden(in);
}

bool is_portable_launch()
{
	if (QCoreApplication::arguments().contains(QStringLiteral("--portable"))) {
		return true;
	}
	// Portable builds also use a marker next to bin/64bit.
	const QDir app_dir(QCoreApplication::applicationDirPath());
	return QFileInfo(app_dir.filePath(QStringLiteral("../../portable_mode.txt"))).exists();
}

void show_foundation_dock(void *)
{
	if (s_foundation_widget && s_foundation_widget->parentWidget()) {
		QWidget *dock = s_foundation_widget->parentWidget();
		dock->setVisible(true);
		dock->raise();
		dock->activateWindow();
	}
}

void setup_playtape_ui()
{
	if (s_ui_initialized) {
		return;
	}

	playtape::Logger::info("Initializing PlayTape Foundation UI...");

	auto *widget = new playtape::frontend::FoundationDockWidget();
	s_foundation_widget = widget;

	const char *dock_id = "playtape_foundation";
	const char *dock_title = obs_module_text("PlayTape.Foundation.Title");

	bool added = obs_frontend_add_dock_by_id(dock_id, dock_title, widget);
	if (added) {
		playtape::Logger::info("Successfully registered dock 'playtape_foundation' with OBS Frontend API.");
		if (widget->parentWidget()) {
			auto *dock = qobject_cast<QDockWidget *>(widget->parentWidget());
			if (dock) {
				dock->setFloating(false);
				dock->setVisible(true);
				dock->raise();
			} else {
				widget->parentWidget()->setVisible(true);
				widget->parentWidget()->raise();
			}
		}
	} else {
		playtape::Logger::error("Failed to register dock 'playtape_foundation'.");
	}

	obs_frontend_add_tools_menu_item(dock_title, show_foundation_dock, nullptr);

	auto *main_win = static_cast<QMainWindow *>(obs_frontend_get_main_window());
	if (main_win) {
		const bool initialized = playtape::frontend::PlayTapeWorkspace::initialize(main_win);
		qApp->setProperty("playtapeUiReady", initialized);
		if (!initialized) {
			qApp->setProperty("playtapeUiReady", true);
			const QString log_dir = QString::fromStdString(
				playtape::core::DiagnosticsService::instance().log_directory());
			const QString detail = playtape::frontend::tr_text(
				"PlayTape.Startup.InitDetail",
				"Nie udało się zainicjalizować interfejsu PlayTape. Logi: %1")
				.arg(log_dir.isEmpty() ? QCoreApplication::applicationDirPath() : log_dir);
			s_startup_recovery = new playtape::frontend::StartupRecoveryWindow(detail);
			QObject::connect(s_startup_recovery, &playtape::frontend::StartupRecoveryWindow::retry_requested,
					 s_startup_recovery, [main_win]() {
				if (!s_startup_recovery) return;
				playtape::frontend::PlayTapeWorkspace::teardown();
				if (playtape::frontend::PlayTapeWorkspace::initialize(main_win)) {
					qApp->setProperty("playtapeUiReady", true);
					s_startup_recovery->accept();
					auto &tray = playtape::frontend::TrayManager::instance();
					const bool tray_icon_visible = tray.tray_icon() && tray.tray_icon()->isVisible();
					const bool start_hidden = start_hidden_requested(true, tray_icon_visible);
					if (start_hidden) {
						tray.hide_to_tray();
					} else if (auto *host = playtape::frontend::PlayTapeWorkspace::host_window()) {
						host->show();
						host->raise();
						host->activateWindow();
					} else {
						main_win->show();
						main_win->raise();
						main_win->activateWindow();
					}
				} else {
					const QString retry_log_dir = QString::fromStdString(
						playtape::core::DiagnosticsService::instance().log_directory());
					s_startup_recovery->set_detail(playtape::frontend::tr_text(
						"PlayTape.Startup.InitDetail",
						"Nie udało się zainicjalizować interfejsu PlayTape. Logi: %1")
						.arg(retry_log_dir.isEmpty() ? QCoreApplication::applicationDirPath()
									    : retry_log_dir));
				}
			});
			QObject::connect(s_startup_recovery, &playtape::frontend::StartupRecoveryWindow::open_logs_requested,
					 s_startup_recovery, []() {
				QString dir = QString::fromStdString(
					playtape::core::DiagnosticsService::instance().log_directory());
				if (dir.isEmpty()) dir = QCoreApplication::applicationDirPath();
				QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
			});
			QObject::connect(s_startup_recovery, &QDialog::rejected, s_startup_recovery,
					 []() { QCoreApplication::quit(); });
			s_startup_recovery->show();
			s_ui_initialized = true;
			return;
		}
		auto &tray = playtape::frontend::TrayManager::instance();
		const bool tray_icon_visible = tray.tray_icon() && tray.tray_icon()->isVisible();
		const bool start_hidden = start_hidden_requested(initialized, tray_icon_visible);
		if (start_hidden) {
			tray.hide_to_tray();
		} else if (auto *host = playtape::frontend::PlayTapeWorkspace::host_window()) {
			host->show();
			host->raise();
			host->activateWindow();
		} else {
			main_win->show();
			main_win->raise();
			main_win->activateWindow();
		}
	}

	s_ui_initialized = true;

#ifdef PLAYTAPE_DEV_TOOLS
#ifdef _WIN32
	// U-04: exercise the PlayTape filter and the OBS crash handler from a
	// developer build. The OBS handler is chained through the previous
	// unhandled-exception filter, so both the OBS crash log and the PlayTape
	// minidump must appear.
	if (QCoreApplication::arguments().contains(QStringLiteral("--playtape-test-crash"))) {
		if (!is_portable_launch()) {
			// Never let a developer-only crash test touch a normal profile.
			playtape::Logger::warning("U-04: --playtape-test-crash ignored outside portable mode");
			return;
		}
		playtape::Logger::info("U-04: forcing an access violation in 2.5 s");
		QTimer::singleShot(2500, []() {
			RaiseException(EXCEPTION_ACCESS_VIOLATION, EXCEPTION_NONCONTINUABLE, 0, nullptr);
		});
	}
#endif
#endif
}

void cleanup_playtape_ui()
{
	if (!s_ui_initialized) {
		return;
	}

	playtape::Logger::info("Cleaning up PlayTape Foundation UI...");
	if (s_startup_recovery) {
		s_startup_recovery->disconnect();
		s_startup_recovery->close();
		s_startup_recovery = nullptr;
	}
	playtape::frontend::PlayTapeWorkspace::teardown();
	s_foundation_widget = nullptr;
	s_ui_initialized = false;
}

void on_frontend_event(enum obs_frontend_event event, void *)
{
	if (event == OBS_FRONTEND_EVENT_FINISHED_LOADING) {
		setup_playtape_ui();
		playtape::core::AudioManager::instance().ensure_sources();
	} else if (event == OBS_FRONTEND_EVENT_SCENE_COLLECTION_CLEANUP ||
	           event == OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGING) {
		playtape::core::AudioManager::instance().release_sources();
	} else if (event == OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED) {
		playtape::core::AudioManager::instance().ensure_sources();
	} else if (event == OBS_FRONTEND_EVENT_EXIT) {
		cleanup_playtape_ui();
		playtape::core::CrashRecoveryManager::instance().shutdown_cleanly();
		playtape::ServiceManager::instance().shutdown();
	}
}

} // namespace

bool obs_module_load(void)
{
	playtape::Logger::init();
	playtape::Logger::info("Loading PlayTape Core Module (M1-A Foundation)...");

	playtape::ServiceManager::instance().initialize();
	playtape::frontend::ObsFrontendGateway::instance().init();

	obs_frontend_add_event_callback(on_frontend_event, nullptr);

	playtape::Logger::info("PlayTape Core Module loaded successfully.");
	return true;
}

void obs_module_unload(void)
{
	playtape::Logger::info("Unloading PlayTape Core Module...");

	obs_frontend_remove_event_callback(on_frontend_event, nullptr);
	cleanup_playtape_ui();

	playtape::frontend::ObsFrontendGateway::instance().shutdown();
	playtape::ServiceManager::instance().shutdown();

	playtape::Logger::info("PlayTape Core Module unloaded cleanly.");
}
