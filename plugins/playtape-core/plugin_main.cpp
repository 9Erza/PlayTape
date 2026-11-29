#include <obs-module.h>
#include <obs-frontend-api.h>
#include <QApplication>
#include <QPointer>
#include <QDockWidget>
#include <QMainWindow>
#include <QSystemTrayIcon>

#include "core/logger.hpp"
#include "core/config.hpp"
#include "core/service_manager.hpp"
#include "core/audio_manager.hpp"
#include "core/crash_recovery_manager.hpp"
#include "frontend/obs_frontend_gateway.hpp"
#include "frontend/foundation_dock.hpp"
#include "frontend/playtape_workspace.hpp"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("playtape-core", "en-US")

namespace {

QPointer<playtape::frontend::FoundationDockWidget> s_foundation_widget;
bool s_ui_initialized = false;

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
		playtape::frontend::PlayTapeWorkspace::initialize(main_win);
		qApp->setProperty("playtapeUiReady", true);
		const bool start_hidden =
			(playtape::Config::instance().data().start_minimized_to_tray ||
			 QCoreApplication::arguments().contains(QStringLiteral("--minimize-to-tray"))) &&
			QSystemTrayIcon::isSystemTrayAvailable();
		if (!start_hidden) {
			main_win->show();
			main_win->raise();
			main_win->activateWindow();
		}
	}

	s_ui_initialized = true;
}

void cleanup_playtape_ui()
{
	if (!s_ui_initialized) {
		return;
	}

	playtape::Logger::info("Cleaning up PlayTape Foundation UI...");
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
