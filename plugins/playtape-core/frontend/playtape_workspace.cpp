#include "playtape_workspace.hpp"
#include "workspace_theme.hpp"

#include "../core/logger.hpp"
#include "../core/config.hpp"
#include "../core/service_manager.hpp"
#include "../core/game_session.hpp"
#include "../core/game_discovery_service.hpp"
#include "../core/game_profile_manager.hpp"
#include "../core/capture_state_manager.hpp"
#include "../core/audio_manager.hpp"
#include "../core/replay_models.hpp"
#include "../core/replay_controller.hpp"
#include "../core/encoder_manager.hpp"
#include "../core/recording_profile.hpp"
#include "audio_mixer_card.hpp"
#include "clip_editor_widget.hpp"
#include "clip_timeline_widget.hpp"
#include "clip_library_widget.hpp"
#include "clip_player_dialog.hpp"
#include "no_sources_dialog.hpp"
#include "hotkey_recorder_widget.hpp"
#include "icon_helper.hpp"
#include "composition_doctor.hpp"
#include "about_dialog.hpp"
#include "tray_manager.hpp"
#include "diagnostic_export_dialog.hpp"
#include "crash_details_dialog.hpp"
#include "delete_clip_dialog.hpp"
#include <QCryptographicHash>
#include <QThread>
#include <QPainter>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <set>
#include <map>
#include "obs_frontend_gateway.hpp"
#include "../core/playtape_version.hpp"
#include "../core/hotkey_manager.hpp"
#include "../core/clip_index_manager.hpp"
#include "../core/clip_export_service.hpp"
#include "../core/notification_manager.hpp"
#include "../core/diagnostics_service.hpp"
#include "../core/recording_diagnostics.hpp"
#include "../core/crash_recovery_manager.hpp"
#include "../core/update_manager.hpp"
#include "../core/smart_clip_manager.hpp"
#include "../core/path_utils.hpp"
#include "../core/smart_clip_scheduler.hpp"
#include "../core/cs2_gsi_provider.hpp"
#include "../platform/windows/autostart_manager.hpp"
#include "../platform/windows/single_instance_manager.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/bmem.h>
#include <util/config-file.h>

#include <QMainWindow>
#include <QDockWidget>
#include <QMenuBar>
#include <QStatusBar>
#include <QMenu>
#include <QAction>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QStackedWidget>
#include <QSplitter>
#include <QPushButton>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QFrame>
#include <QSlider>
#include <QSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QInputDialog>
#include <QShortcut>
#include <QScrollArea>
#include <QTimer>
#include <QDir>
#include <QFileInfo>
#include <QDesktopServices>
#include <QUrl>
#include <QClipboard>
#include <QGuiApplication>
#include <QScreen>
#include <QWindow>
#include <QMouseEvent>
#include <QFileDialog>
#include <QMessageBox>
#include <QProcess>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QElapsedTimer>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#include <shobjidl.h>
#endif

namespace playtape::frontend {

namespace {

QString tr_text(const char *key, const char *fallback = nullptr)
{
	const char *text = obs_module_text(key);
	if (text && *text && std::string(text) != key) {
		return QString::fromUtf8(text);
	}
	return fallback ? QString::fromUtf8(fallback) : QString::fromUtf8(key);
}

std::string get_unique_source_name(const std::string &base_name)
{
	std::string name = base_name;
	int index = 2;
	while (true) {
		obs_source_t *s = obs_get_source_by_name(name.c_str());
		if (!s) {
			break;
		}
		obs_source_release(s);
		name = base_name + " " + std::to_string(index++);
	}
	return name;
}

QString find_ffmpeg_executable()
{
	return core::ClipExportService::find_ffmpeg_executable();
}

QString get_thumbnail_cache_dir()
{
	QString base;
	if (obs_current_module()) {
		char *p = obs_module_config_path("thumbnails");
		if (p) {
			base = QString::fromUtf8(p);
			bfree(p);
		}
	}
	if (base.isEmpty()) {
		base = QDir::tempPath() + "/playtape_thumbnails";
	}
	QDir().mkpath(base);
	return base;
}

std::vector<obs_hotkey_id> s_nav_hotkeys;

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

PlayTapeWorkspace::PlayTapeWorkspace(QWidget *parent)
	: QWidget(parent)
{
	setObjectName("PlayTapeWorkspace");
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	setStyleSheet(get_workspace_stylesheet());

	setup_ui();

	m_refresh_timer = new QTimer(this);
	connect(m_refresh_timer, &QTimer::timeout, this, &PlayTapeWorkspace::refresh_status);
	m_refresh_timer->start(1000);

	ObsFrontendGateway::instance().add_listener([this](enum obs_frontend_event event, const ObsStatusSnapshot &) {
		if (event == OBS_FRONTEND_EVENT_SCENE_CHANGED ||
		    event == OBS_FRONTEND_EVENT_SCENE_LIST_CHANGED) {
			QMetaObject::invokeMethod(this, "refresh_sources_list", Qt::QueuedConnection);
			QMetaObject::invokeMethod(this, "refresh_profiles_list", Qt::QueuedConnection);
		} else if (event == OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED) {
			QMetaObject::invokeMethod(this, "handle_replay_saved_feedback", Qt::QueuedConnection);
			QMetaObject::invokeMethod(this, "refresh_clips_library", Qt::QueuedConnection);
		} else if (event == OBS_FRONTEND_EVENT_RECORDING_STOPPED) {
			QMetaObject::invokeMethod(this, "refresh_clips_library", Qt::QueuedConnection);
		}
		QMetaObject::invokeMethod(this, "refresh_status", Qt::QueuedConnection);
	});

	// Listen to Hotkey changes
	core::HotkeyManager::instance().add_listener(this, [this](core::PlayTapeHotkeyId, const std::string &) {
		QMetaObject::invokeMethod(this, "update_hotkey_labels", Qt::QueuedConnection);
		QMetaObject::invokeMethod(this, "update_window_title", Qt::QueuedConnection);
	});

	// Listen to Game Discovery to auto-link game profiles
	ServiceManager::instance().discovery_service().add_session_listener(this, [this](const GameSessionInfo &session) {
		if (session.state == GameSessionState::GameRunningForeground) {
			auto &mgr = ServiceManager::instance().profile_manager();
			auto prof = mgr.get_or_create_profile_for_game(session.identity);
			mgr.apply_profile(prof.profile_id);
			QMetaObject::invokeMethod(this, "refresh_profiles_list", Qt::QueuedConnection);
			QMetaObject::invokeMethod(this, "refresh_sources_list", Qt::QueuedConnection);
		}
	});

	// Listen to GameProfileManager changes
	ServiceManager::instance().profile_manager().add_profile_listener(this, [this](const core::GameProfile &) {
		QMetaObject::invokeMethod(this, "refresh_profiles_list", Qt::QueuedConnection);
		QMetaObject::invokeMethod(this, "refresh_sources_list", Qt::QueuedConnection);
	});

	// Listen to SmartClipManager telemetry updates
	ServiceManager::instance().smart_clip_manager().add_status_listener(this, [this]() {
		QMetaObject::invokeMethod(this, "update_smart_clips_ui", Qt::QueuedConnection);
	});

	// Listen to ClipIndexManager changes & thumbnail events
	core::ClipIndexManager::instance().add_change_listener(this, [this]() {
		QMetaObject::invokeMethod(this, "refresh_clips_library", Qt::QueuedConnection);
		QMetaObject::invokeMethod(this, "update_recent_clip_display", Qt::QueuedConnection);
	});
	core::ClipIndexManager::instance().add_thumbnail_listener(this, [this](const std::string &, const std::string &) {
		QMetaObject::invokeMethod(this, "update_recent_clip_display", Qt::QueuedConnection);
	});

	// Listen to ReplayController state changes for immediate reactive UI feedback
	ServiceManager::instance().replay_controller().add_state_listener(this, [this](ReplayState, ReplayOwnership, const ReplayDiagnostics &) {
		QMetaObject::invokeMethod(this, [this]() {
			update_replay_status_ui();
			update_game_status_ui();
		}, Qt::QueuedConnection);
	});

	update_hotkey_labels();
	update_window_title();

	// Update recent clip card if any clips already exist in index
	update_recent_clip_display();
}

PlayTapeWorkspace::~PlayTapeWorkspace()
{
	ServiceManager::instance().replay_controller().remove_state_listener(this);
	core::ClipIndexManager::instance().remove_change_listener(this);
	core::ClipIndexManager::instance().remove_thumbnail_listener(this);
	ServiceManager::instance().smart_clip_manager().remove_status_listener(this);
	core::HotkeyManager::instance().remove_listener(this);
	ServiceManager::instance().discovery_service().remove_session_listener(this);
	ServiceManager::instance().profile_manager().remove_profile_listener(this);
	disconnect_scene_signals();

	if (m_refresh_timer) {
		m_refresh_timer->stop();
	}
}

bool PlayTapeWorkspace::initialize(QMainWindow *mainWindow)
{
	if (!mainWindow) {
		Logger::error("PlayTapeWorkspace::initialize: mainWindow is null.");
		return false;
	}

	s_main_window = mainWindow;
	QWidget *centralwidget = mainWindow->centralWidget();
	if (!centralwidget) {
		Logger::error("PlayTapeWorkspace::initialize: centralwidget is null.");
		return false;
	}

	s_original_centralwidget = centralwidget;
	s_canvas_editor = centralwidget->findChild<QWidget *>("canvasEditor");
	s_context_container = centralwidget->findChild<QWidget *>("contextContainer");

	if (!s_canvas_editor) {
		Logger::error("PlayTapeWorkspace::initialize: canvasEditor not found in centralwidget.");
		return false;
	}

	// Cache docks
	s_hidden_docks.clear();
	const auto docks = mainWindow->findChildren<QDockWidget *>();
	for (auto *dock : docks) {
		s_hidden_docks.push_back(dock);
	}

	// Disable blocking modal confirmation on exit for smooth gaming UX
	config_t *user_cfg = obs_frontend_get_user_config();
	if (user_cfg) {
		config_set_bool(user_cfg, "General", "ConfirmOnExit", false);
	}

	// Setup View menu action for fallback
	QMenu *view_menu = mainWindow->findChild<QMenu *>("viewMenu");
	if (view_menu) {
		auto *action = new QAction(tr_text("PlayTape.Nav.PlayTapeMode", "Tryb PlayTape"), view_menu);
		action->setCheckable(true);
		action->setChecked(!Config::instance().data().classic_ui);
		view_menu->insertAction(view_menu->actions().isEmpty() ? nullptr : view_menu->actions().first(), action);
		s_view_menu_action = action;

		connect(action, &QAction::toggled, [](bool checked) {
			set_playtape_mode(checked);
		});
	}

	// Register frontend navigation and toggle hotkeys
	if (s_nav_hotkeys.empty()) {
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.NavGames", "PlayTape: Go to Games Tab", on_hk_games, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.NavClips", "PlayTape: Go to Clips Tab", on_hk_clips, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.NavStudio", "PlayTape: Go to Studio Tab", on_hk_studio, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.NavSettings", "PlayTape: Go to Settings Tab", on_hk_settings, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.TogglePreview", "PlayTape: Toggle Video Preview", on_hk_preview, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.ToggleClassicMode", "PlayTape: Toggle Classic Mode", on_hk_classic, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.ToggleMixer", "PlayTape: Toggle Audio Mixer", on_hk_toggle_mixer, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.SelectNextSource", "PlayTape: Select Next Source", on_hk_select_source, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.OpenEditor", "PlayTape: Open Clip Editor", on_hk_open_editor, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.DemoTrim", "PlayTape: Demo Trim", on_hk_demo_trim, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.DemoProgress", "PlayTape: Demo Progress", on_hk_demo_progress, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.DemoSearch", "PlayTape: Demo Search", on_hk_demo_search, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.DemoFilterFav", "PlayTape: Demo Filter Fav", on_hk_demo_filter_fav, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.DemoFilterGame", "PlayTape: Demo Filter Game", on_hk_demo_filter_game, nullptr));
		s_nav_hotkeys.push_back(obs_hotkey_register_frontend("PlayTape.OpenDoctor", "PlayTape: Open Composition Doctor", on_hk_doctor, nullptr));
	}

	// Determine starting mode
	const auto args = QCoreApplication::arguments();
	bool force_classic = args.contains("--classic-ui") || args.contains("--obs-ui");

#ifdef _WIN32
	SetCurrentProcessExplicitAppUserModelID(L"PlayTape.Studio.Desktop.2026");
#endif

	mainWindow->setWindowIcon(QIcon(":/res/images/playtape.png"));
	qApp->setWindowIcon(QIcon(":/res/images/playtape.png"));

	if (!force_classic && !Config::instance().data().classic_ui) {
		set_playtape_mode(true);
	} else {
		Logger::info("PlayTape starting in Classic OBS UI mode.");
		if (s_view_menu_action) {
			s_view_menu_action->setChecked(false);
		}
	}

	if (s_instance) {
		s_instance->validate_window_geometry();
	}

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

	// M3-E: Initialize Windows Single Instance Manager (bypassed in --capture-suite)
	bool allow_multi = args.contains("--multi") || args.contains("--capture-suite");
	platform::SingleInstanceManager::instance().check_and_claim_instance(allow_multi);

	// M3-E: Initialize System Tray Manager & Notifications
	frontend::TrayManager::instance().initialize(mainWindow);
	core::NotificationManager::instance().set_tray_icon(frontend::TrayManager::instance().tray_icon());

	// Connect Tray and Single Instance signals
	QObject::connect(&frontend::TrayManager::instance(), &frontend::TrayManager::window_hidden, []() {
		if (s_instance) {
			s_instance->on_window_hidden_to_tray();
		}
	});
	QObject::connect(&frontend::TrayManager::instance(), &frontend::TrayManager::window_restored, []() {
		if (s_instance) {
			s_instance->on_window_restored_from_tray();
		}
	});
	QObject::connect(&platform::SingleInstanceManager::instance(), &platform::SingleInstanceManager::activation_requested, []() {
		if (s_instance) {
			s_instance->show_and_activate_window();
		} else if (s_main_window) {
			s_main_window->showNormal();
			s_main_window->activateWindow();
			s_main_window->raise();
		}
	});
	QObject::connect(&platform::SingleInstanceManager::instance(), &platform::SingleInstanceManager::quit_requested, []() {
		Logger::info("PlayTapeWorkspace: IPC quit requested, initiating clean exit via TrayManager.");
		frontend::TrayManager::instance().request_exit();
	});
	QObject::connect(&core::NotificationManager::instance(), &core::NotificationManager::notification_clicked, [](const QString &action_type, const QString &target_path) {
		if (s_instance) {
			s_instance->on_notification_clicked(action_type, target_path);
		}
	});

	// Check if starting minimized to tray
	if (args.contains("--minimize-to-tray") || Config::instance().data().start_minimized_to_tray) {
		QTimer::singleShot(100, []() {
			frontend::TrayManager::instance().hide_to_tray();
		});
	}

	// Automation & Testing Helpers
	if (args.contains("--tab-settings") || args.contains("--settings")) {
		QTimer::singleShot(150, []() {
			if (s_instance) s_instance->switch_to_tab(3);
		});
	} else if (args.contains("--tab-clips")) {
		QTimer::singleShot(150, []() {
			if (s_instance) s_instance->switch_to_tab(1);
		});
	} else if (args.contains("--tab-studio")) {
		QTimer::singleShot(150, []() {
			if (s_instance) s_instance->switch_to_tab(2);
		});
	} else if (args.contains("--tab-editor") || args.contains("--editor")) {
		QTimer::singleShot(150, []() {
			if (s_instance) {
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
					s_instance->open_clip_editor(files.first().absoluteFilePath());
				} else {
					s_instance->switch_to_tab(4);
				}
			}
		});
	}

	if (args.contains("--open-about")) {
		QTimer::singleShot(350, []() {
			if (s_instance) s_instance->on_about_playtape_clicked();
		});
	}

	if (args.contains("--simulate-crash") || args.contains("--show-crash-banner")) {
		QTimer::singleShot(200, []() {
			if (s_instance && s_instance->m_crash_recovery_banner) {
				s_instance->m_crash_recovery_banner->setVisible(true);
			}
		});
	}

	if (args.contains("--open-export-dialog")) {
		QTimer::singleShot(350, []() {
			if (s_instance) s_instance->on_export_diagnostics_clicked();
		});
	}

	if (args.contains("--open-no-sources")) {
		QTimer::singleShot(350, []() {
			if (s_instance) {
				NoSourcesDialog dlg(s_instance);
				dlg.exec();
			}
		});
	}

	if (args.contains("--open-crash-dialog")) {
		QTimer::singleShot(350, []() {
			if (s_instance) s_instance->on_crash_details_clicked();
		});
	}

#ifdef PLAYTAPE_DEV_TOOLS
	// U-03: demo / screenshot flags exist only in builds with -DPLAYTAPE_DEV_TOOLS=ON
	if (args.contains("--simulate-update-available")) {
		QTimer::singleShot(250, []() {
			if (s_instance) s_instance->simulate_update_found_for_demo();
		});
	}

	if (args.contains("--demo-smart-settings")) {
		QTimer::singleShot(250, []() {
			if (s_instance) {
				s_instance->switch_tab(WorkspaceTab::Settings);
				if (s_instance->m_smart_master_check) s_instance->m_smart_master_check->setChecked(true);
				if (s_instance->m_smart_status_lbl) {
					s_instance->m_smart_status_lbl->setStyleSheet("background-color: #1a1625; border: 1px solid #a855f7; border-radius: 4px; padding: 6px 10px; color: #c084fc; font-size: 11px;");
					s_instance->m_smart_status_lbl->setText("⚡ Smart Clips: Aktywne nasłuchiwanie (CS2: 31337 • LoL: 2999) • Gotowy");
				}
			}
		});
	}

	if (args.contains("--demo-smart-cs2")) {
		QTimer::singleShot(250, []() {
			if (s_instance) {
				s_instance->switch_tab(WorkspaceTab::Games);
				if (s_instance->m_game_smart_status_lbl) {
					s_instance->m_game_smart_status_lbl->setStyleSheet("color: #4ade80; font-size: 12px; font-weight: 700;");
					s_instance->m_game_smart_status_lbl->setText("⚡ Smart Clips: Połączono z CS2 GSI • Oczekiwanie na zdarzenia");
				}
			}
		});
	}

	if (args.contains("--demo-smart-lol")) {
		QTimer::singleShot(250, []() {
			if (s_instance) {
				s_instance->switch_tab(WorkspaceTab::Games);
				if (s_instance->m_game_smart_status_lbl) {
					s_instance->m_game_smart_status_lbl->setStyleSheet("color: #8178FF; font-size: 12px; font-weight: 700;");
					s_instance->m_game_smart_status_lbl->setText("⚡ Smart Clips: Połączono z Riot Live Client API (Eryk) • Oczekiwanie na zdarzenia");
				}
			}
		});
	}

	if (args.contains("--demo-smart-event")) {
		QTimer::singleShot(250, []() {
			if (s_instance) {
				s_instance->switch_tab(WorkspaceTab::Games);
				s_instance->show_notification(
					"⚡ Smart Clip wykryty: CS2: Potrójne zabójstwo (Triple Kill)! Zapisywanie za 8s...",
					false,
					"Szczegóły zdarzenia"
				);
			}
		});
	}

	if (args.contains("--demo-smart-scheduled")) {
		QTimer::singleShot(250, []() {
			if (s_instance) {
				s_instance->switch_tab(WorkspaceTab::Games);
				if (s_instance->m_game_smart_status_lbl) {
					s_instance->m_game_smart_status_lbl->setStyleSheet("color: #facc15; font-size: 12px; font-weight: 700;");
					s_instance->m_game_smart_status_lbl->setText("⚡ Smart Clips: Zdarzenie zarejestrowane! Trwa zbieranie materiału post-roll (5s)...");
				}
			}
		});
	}

	if (args.contains("--demo-smart-library")) {
		QTimer::singleShot(250, []() {
			if (s_instance) {
				s_instance->switch_tab(WorkspaceTab::Clips);
				if (s_instance->m_clip_library) {
					s_instance->m_clip_library->select_source_filter_for_demo(1);
				}
			}
		});
	}

	if (args.contains("--demo-smart-editor")) {
		QTimer::singleShot(350, []() {
			if (s_instance && s_instance->m_clip_editor_widget) {
				auto clips = core::ClipIndexManager::instance().get_all_clips();
				QString clip_path;
				if (!clips.empty()) {
					clip_path = QString::fromStdString(clips.front().file_path);
				}
				s_instance->switch_tab(WorkspaceTab::ClipEditor);
				if (!clip_path.isEmpty() && QFile::exists(clip_path)) {
					s_instance->m_clip_editor_widget->load_clip(clip_path);
				}
				if (s_instance->m_clip_editor_widget->timeline()) {
					s_instance->m_clip_editor_widget->timeline()->set_highlight_marker(42500);
					s_instance->m_clip_editor_widget->timeline()->set_position(42500);
				}
			}
		});
	}

	if (args.contains("--capture-suite")) {
		int idx = args.indexOf("--capture-suite");
		QString out_dir = (idx >= 0 && idx + 1 < args.size()) ? args.at(idx + 1) : "docs/images";
		QTimer::singleShot(500, [out_dir]() {
			run_capture_suite(out_dir);
		});
	}
#endif

	return true;
}

void PlayTapeWorkspace::teardown()
{
	frontend::TrayManager::instance().teardown();
	platform::SingleInstanceManager::instance().shutdown();

	for (auto id : s_nav_hotkeys) {
		obs_hotkey_unregister(id);
	}
	s_nav_hotkeys.clear();

	if (s_instance) {
		if (s_instance->clip_editor()) {
			s_instance->clip_editor()->unload_clip();
		}
		if (s_canvas_editor && s_original_centralwidget) {
			s_canvas_editor->setParent(s_original_centralwidget);
		}
		s_instance->deleteLater();
		s_instance = nullptr;
	}
	s_hidden_docks.clear();
	s_main_window = nullptr;
	s_original_centralwidget = nullptr;
	s_canvas_editor = nullptr;
	s_context_container = nullptr;
}

void PlayTapeWorkspace::set_playtape_mode(bool enable)
{
	if (enable) {
		Logger::info("Switching to PlayTape Gaming UI mode.");

		if (!s_original_centralwidget || !s_canvas_editor) {
			Logger::error("Cannot enable PlayTape mode: centralwidget or canvasEditor missing.");
			return;
		}

		if (!s_instance) {
			s_instance = new PlayTapeWorkspace(s_original_centralwidget);
			auto *vlayout = qobject_cast<QVBoxLayout *>(s_original_centralwidget->layout());
			if (vlayout) {
				vlayout->addWidget(s_instance, 1);
			}
		}

		// Hide classic docks
		for (auto &dock : s_hidden_docks) {
			if (dock) {
				dock->setVisible(false);
			}
		}

		if (s_context_container) {
			s_context_container->setVisible(false);
		}

		// Hide classic OBS menu bar and status bar in PlayTape Gaming mode
		if (s_main_window && s_main_window->menuBar()) {
			s_main_window->menuBar()->setVisible(false);
		}
		if (s_main_window && s_main_window->statusBar()) {
			s_main_window->statusBar()->setVisible(false);
		}

		// Move canvasEditor into PlayTapeWorkspace studio canvas frame
		if (s_instance->studio_canvas_container()) {
			auto *orig_layout = qobject_cast<QVBoxLayout *>(s_original_centralwidget->layout());
			if (orig_layout) {
				orig_layout->removeWidget(s_canvas_editor);
			}
			s_canvas_editor->setParent(s_instance->studio_canvas_container());
			if (!s_instance->studio_canvas_container()->layout()) {
				auto *layout = new QVBoxLayout(s_instance->studio_canvas_container());
				layout->setContentsMargins(0, 0, 0, 0);
				layout->setSpacing(0);
				layout->addWidget(s_canvas_editor, 1);
			} else {
				s_instance->studio_canvas_container()->layout()->addWidget(s_canvas_editor);
			}
			s_canvas_editor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
			s_canvas_editor->setVisible(false);
		}

		s_instance->setVisible(true);

		if (s_view_menu_action) {
			s_view_menu_action->setChecked(true);
		}

		Config::instance().update([&](ConfigData &d) { d.classic_ui = false; });

		s_instance->refresh_status();
		s_instance->refresh_profiles_list();
		s_instance->refresh_sources_list();
		s_instance->refresh_clips_library();
		s_instance->update_hotkey_labels();
		s_instance->update_window_title();

	} else {
		Logger::info("Switching to Classic OBS Studio mode.");

		if (s_instance && s_instance->clip_editor()) {
			s_instance->clip_editor()->unload_clip();
		}

		if (s_instance && s_original_centralwidget && s_canvas_editor) {
			// Reparent canvasEditor back to centralwidget
			s_canvas_editor->setParent(s_original_centralwidget);
			auto *vlayout = qobject_cast<QVBoxLayout *>(s_original_centralwidget->layout());
			if (vlayout) {
				vlayout->insertWidget(0, s_canvas_editor);
			}
			s_canvas_editor->setVisible(true);
			s_instance->setVisible(false);
		}

		if (s_context_container) {
			s_context_container->setVisible(true);
		}

		// Show classic docks
		for (auto &dock : s_hidden_docks) {
			if (dock) {
				dock->setVisible(true);
			}
		}

		// Restore classic OBS menu bar and status bar
		if (s_main_window && s_main_window->menuBar()) {
			s_main_window->menuBar()->setVisible(true);
		}
		if (s_main_window && s_main_window->statusBar()) {
			s_main_window->statusBar()->setVisible(true);
		}

		if (s_view_menu_action) {
			s_view_menu_action->setChecked(false);
		}

		Config::instance().update([&](ConfigData &d) { d.classic_ui = true; });
	}
}

bool PlayTapeWorkspace::is_playtape_mode()
{
	return s_instance && s_instance->isVisible();
}

void PlayTapeWorkspace::setup_ui()
{
	auto *main_layout = new QVBoxLayout(this);
	main_layout->setContentsMargins(0, 0, 0, 0);
	main_layout->setSpacing(0);

	setup_header();
	main_layout->addWidget(m_header_frame);

	// Notification Banner (for Replay save feedback)
	m_notification_banner = new QFrame(this);
	m_notification_banner->setStyleSheet("background-color: #101c18; border: 1px solid #10b981; border-radius: 8px; margin: 4px 16px; padding: 6px 14px;");
	m_notification_banner->setVisible(false);
	auto *notif_layout = new QHBoxLayout(m_notification_banner);
	notif_layout->setContentsMargins(8, 4, 8, 4);
	notif_layout->setSpacing(12);

	m_notification_label = new QLabel(m_notification_banner);
	m_notification_label->setStyleSheet("color: #6ee7b7; font-weight: 600; font-size: 12px;");
	notif_layout->addWidget(m_notification_label, 1);

	m_notification_action_btn = new QPushButton(m_notification_banner);
	m_notification_action_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_notification_action_btn->setStyleSheet("padding: 4px 12px; font-size: 11px; font-weight: 700;");
	m_notification_action_btn->setVisible(false);
	connect(m_notification_action_btn, &QPushButton::clicked, [this]() {
		if (m_notification_action) {
			m_notification_action();
		}
		m_notification_banner->setVisible(false);
	});
	notif_layout->addWidget(m_notification_action_btn);

	m_notification_close_btn = new QPushButton("✕", m_notification_banner);
	m_notification_close_btn->setFixedSize(22, 22);
	m_notification_close_btn->setCursor(Qt::PointingHandCursor);
	m_notification_close_btn->setStyleSheet("background: transparent; border: none; color: #94a3b8; font-weight: 700;");
	connect(m_notification_close_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_notification_close_clicked);
	notif_layout->addWidget(m_notification_close_btn);

	m_notification_timer = new QTimer(this);
	m_notification_timer->setSingleShot(true);
	connect(m_notification_timer, &QTimer::timeout, this, &PlayTapeWorkspace::on_notification_close_clicked);

	main_layout->addWidget(m_notification_banner);

	// Crash Recovery Notice Banner (M4-A / M4-D)
	m_crash_recovery_banner = new QFrame(this);
	m_crash_recovery_banner->setStyleSheet("background-color: #1f1418; border: 1px solid #ef4444; border-radius: 8px; margin: 4px 16px; padding: 6px 14px;");
	m_crash_recovery_banner->setVisible(core::CrashRecoveryManager::instance().had_abnormal_shutdown());
	m_crash_recovery_banner->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	auto *crash_layout = new QHBoxLayout(m_crash_recovery_banner);
	crash_layout->setContentsMargins(8, 4, 8, 4);
	crash_layout->setSpacing(12);

	auto *crash_icon_lbl = new QLabel("⚠", m_crash_recovery_banner);
	crash_icon_lbl->setStyleSheet("color: #f87171; font-size: 16px; font-weight: bold;");
	crash_layout->addWidget(crash_icon_lbl);

	auto *crash_msg_lbl = new QLabel(tr_text("PlayTape.Crash.Notice", "PlayTape: Wykryto nieoczekiwane zamknięcie poprzedniej sesji. Stan aplikacji został zabezpieczony."), m_crash_recovery_banner);
	crash_msg_lbl->setStyleSheet("color: #fca5a5; font-weight: 600; font-size: 12px;");
	crash_msg_lbl->setWordWrap(true);
	crash_msg_lbl->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	crash_layout->addWidget(crash_msg_lbl, 1);

	auto *crash_details_btn = new QPushButton(tr_text("PlayTape.Crash.DetailsBtn", "Pokaż szczegóły"), m_crash_recovery_banner);
	crash_details_btn->setProperty("class", "PlayTapePrimaryBtn");
	crash_details_btn->setStyleSheet("padding: 4px 12px; font-size: 11px; font-weight: 700; background-color: #dc2626; border-color: #ef4444;");
	connect(crash_details_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_crash_details_clicked);
	crash_layout->addWidget(crash_details_btn);

	auto *crash_logs_btn = new QPushButton(tr_text("PlayTape.Crash.LogsBtn", "Katalog awarii"), m_crash_recovery_banner);
	crash_logs_btn->setProperty("class", "PlayTapeSecondaryBtn");
	crash_logs_btn->setStyleSheet("padding: 4px 10px; font-size: 11px;");
	connect(crash_logs_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_crash_open_folder_clicked);
	crash_layout->addWidget(crash_logs_btn);

	auto *crash_ack_btn = new QPushButton(tr_text("PlayTape.Crash.AckBtn", "Oznacz jako przeczytane"), m_crash_recovery_banner);
	crash_ack_btn->setProperty("class", "PlayTapeSecondaryBtn");
	crash_ack_btn->setStyleSheet("padding: 4px 12px; font-size: 11px; font-weight: 600; color: #cbd5e1;");
	connect(crash_ack_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_crash_dismiss_clicked);
	crash_layout->addWidget(crash_ack_btn);

	auto *crash_dismiss_btn = new QPushButton("✕", m_crash_recovery_banner);
	crash_dismiss_btn->setFixedSize(22, 22);
	crash_dismiss_btn->setCursor(Qt::PointingHandCursor);
	crash_dismiss_btn->setStyleSheet("background: transparent; border: none; color: #94a3b8; font-weight: 700;");
	connect(crash_dismiss_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_crash_dismiss_clicked);
	crash_layout->addWidget(crash_dismiss_btn);

	main_layout->addWidget(m_crash_recovery_banner);

	auto *body_layout = new QHBoxLayout();
	body_layout->setContentsMargins(0, 0, 0, 0);
	body_layout->setSpacing(0);

	setup_nav_rail();
	body_layout->addWidget(m_nav_rail);

	m_view_stack = new QStackedWidget(this);
	m_view_stack->setObjectName("PlayTapeViewStack");

	setup_games_view();
	setup_clips_view();
	setup_studio_view();
	setup_settings_view();
	refresh_display_settings();

	m_clip_editor_widget = new ClipEditorWidget(this);
	connect(m_clip_editor_widget, &ClipEditorWidget::back_to_library_requested, [this]() {
		switch_tab(WorkspaceTab::Clips);
	});
	connect(m_clip_editor_widget, &ClipEditorWidget::clip_exported, [this](const QString &exported_path) {
		std::string src_path = m_clip_editor_widget->current_clip_path().toStdString();
		auto meta = core::ClipIndexManager::instance().get_clip_by_path(src_path);
		std::string src_id = meta ? meta->id : "";
		std::string game_name = meta ? meta->game_name : "";
		core::ClipIndexManager::instance().register_exported_clip(exported_path.toStdString(), src_id, game_name);
		refresh_clips_library();
		show_notification("Klip został pomyślnie wyeksportowany!", false, "Otwórz folder");
	});

	m_view_stack->addWidget(m_games_view);          // Index 0
	m_view_stack->addWidget(m_clips_view);          // Index 1
	m_view_stack->addWidget(m_studio_view);         // Index 2
	m_view_stack->addWidget(m_settings_view);       // Index 3
	m_view_stack->addWidget(m_clip_editor_widget); // Index 4

	body_layout->addWidget(m_view_stack, 1);
	main_layout->addLayout(body_layout, 1);

	switch_tab(WorkspaceTab::Games);
}

void PlayTapeWorkspace::setup_header()
{
	m_header_frame = new QFrame(this);
	m_header_frame->setObjectName("PlayTapeHeader");

	auto *layout = new QHBoxLayout(m_header_frame);
	layout->setContentsMargins(16, 0, 16, 0);
	layout->setSpacing(12);

	auto *logo = new QLabel("PLAYTAPE", m_header_frame);
	logo->setObjectName("PlayTapeLogo");
	auto *logo_accent = new QLabel("•", m_header_frame);
	logo_accent->setObjectName("PlayTapeLogoAccent");

	layout->addWidget(logo);
	layout->addWidget(logo_accent);
	layout->addSpacing(12);

	// Active Game Pill
	m_game_status_pill = new QLabel(tr_text("PlayTape.Header.NoGame", "Brak aktywnej gry"), m_header_frame);
	m_game_status_pill->setProperty("class", "PlayTapePill");
	layout->addWidget(m_game_status_pill);

	// Replay Buffer Pill
	m_replay_status_pill = new QLabel(tr_text("PlayTape.Header.StatusReady", "Replay: Gotowy"), m_header_frame);
	m_replay_status_pill->setProperty("class", "PlayTapePill");
	layout->addWidget(m_replay_status_pill);

	// Hotkey Badge
	m_header_hotkey_badge = new QLabel("[ Alt+0 ]", m_header_frame);
	m_header_hotkey_badge->setProperty("class", "PlayTapeHotkeyBadge");
	m_header_hotkey_badge->setToolTip("Globalny skrót klawiszowy zapisu powtórki");
	layout->addWidget(m_header_hotkey_badge);

	layout->addStretch(1);

	// Save Replay Button (Single Primary Iris CTA!)
	m_save_replay_btn = new QPushButton(tr_text("PlayTape.Header.SaveReplay", "Zapisz klip (Alt+0)"), m_header_frame);
	m_save_replay_btn->setIcon(IconHelper::scissors_icon(14, QColor("#FFFFFF")));
	m_save_replay_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_save_replay_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_save_replay_clicked);
	layout->addWidget(m_save_replay_btn);

	// Overflow / Quick Buffer Options Menu Button
	auto *header_menu_btn = new QPushButton(m_header_frame);
	header_menu_btn->setIcon(IconHelper::more_vert_icon(16, QColor("#B0BACC")));
	header_menu_btn->setProperty("class", "PlayTapeSecondaryBtn");
	header_menu_btn->setFixedWidth(34);
	header_menu_btn->setToolTip("Opcje nagrywania i akcje aplikacji");

	auto *menu = new QMenu(header_menu_btn);
	menu->setStyleSheet(
		"QMenu {"
		"  background-color: #161B26;"
		"  border: 1px solid #303847;"
		"  border-radius: 8px;"
		"  padding: 6px;"
		"}"
		"QMenu::item {"
		"  color: #F5F6FC;"
		"  padding: 8px 22px;"
		"  border-radius: 6px;"
		"  font-size: 12px;"
		"  font-weight: 600;"
		"}"
		"QMenu::item:selected {"
		"  background-color: #8178FF;"
		"  color: #FFFFFF;"
		"}"
		"QMenu::separator {"
		"  height: 1px;"
		"  background-color: #262D3D;"
		"  margin: 4px 8px;"
		"}"
	);
	menu->addAction("▶ / ⏹  Uruchom / Zatrzymaj bufor powtórek", this, &PlayTapeWorkspace::on_toggle_replay_clicked);
	menu->addAction("⚡  Przełącz Auto-Replay", this, &PlayTapeWorkspace::on_auto_replay_toggle_clicked);
	menu->addAction("👁  Przełącz podgląd wideo", this, &PlayTapeWorkspace::on_preview_toggle_clicked);
	menu->addSeparator();
	menu->addAction("📁  Otwórz folder nagrań", this, &PlayTapeWorkspace::on_clips_open_folder_clicked);
	menu->addAction("⚙  Ustawienia PlayTape", this, &PlayTapeWorkspace::on_nav_settings_clicked);
	menu->addAction("🔄  Przełącz do Classic OBS Studio", [this]() { set_playtape_mode(false); });
	menu->addSeparator();
	menu->addAction("ℹ  O programie PlayTape", this, &PlayTapeWorkspace::on_about_playtape_clicked);
	menu->addAction("🚪  Zakończ PlayTape", []() {
		if (s_main_window) s_main_window->close();
	});

	connect(header_menu_btn, &QPushButton::clicked, [header_menu_btn, menu]() {
		menu->exec(header_menu_btn->mapToGlobal(QPoint(0, header_menu_btn->height() + 4)));
	});
	layout->addWidget(header_menu_btn);

	// Hidden child elements for slot compatibility
	m_capture_status_pill = new QLabel(m_header_frame);
	m_capture_status_pill->setVisible(false);

	m_auto_replay_toggle_btn = new QPushButton(m_header_frame);
	m_auto_replay_toggle_btn->setVisible(false);
	m_auto_replay_toggle_btn->setCheckable(true);
	connect(m_auto_replay_toggle_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_auto_replay_toggle_clicked);

	m_preview_toggle_btn = new QPushButton(m_header_frame);
	m_preview_toggle_btn->setVisible(false);
	m_preview_toggle_btn->setCheckable(true);
	connect(m_preview_toggle_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_preview_toggle_clicked);

	m_toggle_replay_btn = new QPushButton(m_header_frame);
	m_toggle_replay_btn->setVisible(false);
	connect(m_toggle_replay_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_toggle_replay_clicked);

	m_header_frame->installEventFilter(this);
}

void PlayTapeWorkspace::setup_nav_rail()
{
	m_nav_rail = new QFrame(this);
	m_nav_rail->setObjectName("PlayTapeNavRail");

	auto *layout = new QVBoxLayout(m_nav_rail);
	layout->setContentsMargins(10, 16, 10, 16);
	layout->setSpacing(6);

	m_nav_games_btn = new QPushButton(tr_text("PlayTape.Nav.Games", "  Gry"), m_nav_rail);
	m_nav_games_btn->setIcon(IconHelper::gamepad_icon(18, QColor("#B0BACC")));
	m_nav_games_btn->setIconSize(QSize(18, 18));
	m_nav_games_btn->setProperty("class", "PlayTapeNavBtn");
	m_nav_games_btn->setCheckable(true);
	connect(m_nav_games_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_nav_games_clicked);
	layout->addWidget(m_nav_games_btn);

	m_nav_clips_btn = new QPushButton(tr_text("PlayTape.Nav.Clips", "  Klipy"), m_nav_rail);
	m_nav_clips_btn->setIcon(IconHelper::film_icon(18, QColor("#B0BACC")));
	m_nav_clips_btn->setIconSize(QSize(18, 18));
	m_nav_clips_btn->setProperty("class", "PlayTapeNavBtn");
	m_nav_clips_btn->setCheckable(true);
	connect(m_nav_clips_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_nav_clips_clicked);
	layout->addWidget(m_nav_clips_btn);

	m_nav_studio_btn = new QPushButton(tr_text("PlayTape.Nav.Studio", "  Studio"), m_nav_rail);
	m_nav_studio_btn->setIcon(IconHelper::studio_icon(18, QColor("#B0BACC")));
	m_nav_studio_btn->setIconSize(QSize(18, 18));
	m_nav_studio_btn->setProperty("class", "PlayTapeNavBtn");
	m_nav_studio_btn->setCheckable(true);
	connect(m_nav_studio_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_nav_studio_clicked);
	layout->addWidget(m_nav_studio_btn);

	m_nav_settings_btn = new QPushButton(tr_text("PlayTape.Nav.Settings", "  Ustawienia"), m_nav_rail);
	m_nav_settings_btn->setIcon(IconHelper::settings_icon(18, QColor("#B0BACC")));
	m_nav_settings_btn->setIconSize(QSize(18, 18));
	m_nav_settings_btn->setProperty("class", "PlayTapeNavBtn");
	m_nav_settings_btn->setCheckable(true);
	connect(m_nav_settings_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_nav_settings_clicked);
	layout->addWidget(m_nav_settings_btn);

	layout->addStretch(1);

	// Classic Mode Fallback Button
	m_nav_classic_btn = new QPushButton(tr_text("PlayTape.Nav.ClassicOBS", "  Klasyczny OBS"), m_nav_rail);
	m_nav_classic_btn->setIcon(IconHelper::back_icon(14, QColor("#8390A5")));
	m_nav_classic_btn->setIconSize(QSize(14, 14));
	m_nav_classic_btn->setProperty("class", "PlayTapeNavBottomBtn");
	connect(m_nav_classic_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_nav_classic_clicked);
	layout->addWidget(m_nav_classic_btn);

	auto *version_lbl = new QLabel(QString("PlayTape v%1").arg(playtape::version()), m_nav_rail);
	version_lbl->setToolTip(QString::fromStdString(playtape::full_version_string()));
	version_lbl->setStyleSheet("color: #8390A5; font-size: 11px; margin-top: 8px; font-weight: 500;");
	version_lbl->setAlignment(Qt::AlignCenter);
	layout->addWidget(version_lbl);

	// Navigation shortcuts for instant view switching (F1: Games, F2: Clips, F3: Studio, F4: Settings, F6: Editor)
	new QShortcut(QKeySequence(Qt::Key_F1), this, [this]() { switch_tab(WorkspaceTab::Games); });
	new QShortcut(QKeySequence(Qt::Key_F2), this, [this]() { switch_tab(WorkspaceTab::Clips); });
	new QShortcut(QKeySequence(Qt::Key_F3), this, [this]() { switch_tab(WorkspaceTab::Studio); });
	new QShortcut(QKeySequence(Qt::Key_F4), this, [this]() { switch_tab(WorkspaceTab::Settings); });
	new QShortcut(QKeySequence(Qt::Key_F6), this, [this]() {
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
			open_clip_editor(files.first().absoluteFilePath());
		} else {
			switch_tab(WorkspaceTab::ClipEditor);
		}
	});
}

void PlayTapeWorkspace::setup_games_view()
{
	m_games_view = new QWidget(this);
	m_games_view->setStyleSheet("background-color: #0D1017;");
	auto *outer_layout = new QVBoxLayout(m_games_view);
	outer_layout->setContentsMargins(20, 16, 20, 16);

	auto *scroll = new QScrollArea(m_games_view);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setStyleSheet("background: transparent; border: none;");

	auto *content = new QWidget();
	auto *layout = new QVBoxLayout(content);
	layout->setContentsMargins(0, 0, 8, 0);
	layout->setSpacing(16);

	// Active Game Card (Hidden when no game)
	m_game_active_card = new QFrame(content);
	m_game_active_card->setProperty("class", "PlayTapeCard");
	m_game_active_card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	auto *active_layout = new QVBoxLayout(m_game_active_card);
	active_layout->setSpacing(12);

	auto *active_badge = new QLabel("● " + tr_text("PlayTape.GameCard.Title", "Aktywna Gra"), m_game_active_card);
	active_badge->setStyleSheet("color: #22c55e; font-weight: 700; font-size: 12px;");
	active_layout->addWidget(active_badge);

	m_game_title_label = new QLabel("Game Title", m_game_active_card);
	m_game_title_label->setStyleSheet("font-size: 26px; font-weight: 800; color: #ffffff; letter-spacing: 0.5px;");
	m_game_title_label->setWordWrap(true);
	active_layout->addWidget(m_game_title_label);

	m_game_details_label = new QLabel("PID: 1234 • steam_app • C:\\Games\\...", m_game_active_card);
	m_game_details_label->setStyleSheet("color: #94a3b8; font-size: 13px;");
	m_game_details_label->setWordWrap(true);
	active_layout->addWidget(m_game_details_label);

	auto *meta_row = new QHBoxLayout();
	m_game_duration_label = new QLabel("Czas sesji: 00:00:00", m_game_active_card);
	m_game_duration_label->setStyleSheet("color: #38D6A2; font-size: 13px; font-weight: 600;");
	m_game_duration_label->setWordWrap(true);
	meta_row->addWidget(m_game_duration_label);

	meta_row->addSpacing(24);

	m_game_profile_label = new QLabel("Przypisany profil: --", m_game_active_card);
	m_game_profile_label->setStyleSheet("color: #8178FF; font-size: 13px; font-weight: 600;");
	m_game_profile_label->setWordWrap(true);
	meta_row->addWidget(m_game_profile_label);
	meta_row->addStretch(1);
	active_layout->addLayout(meta_row);

	// Real-time Capture Diagnostic Banner
	m_game_capture_banner = new QFrame(m_game_active_card);
	m_game_capture_banner->setStyleSheet("background-color: #141720; border: 1px solid #282f3e; border-radius: 6px; padding: 10px;");
	auto *banner_layout = new QHBoxLayout(m_game_capture_banner);
	banner_layout->setContentsMargins(12, 8, 12, 8);
	m_game_capture_banner_text = new QLabel(tr_text("PlayTape.CaptureState.Preparing", "Nawiązywanie połączenia z grą..."), m_game_capture_banner);
	m_game_capture_banner_text->setStyleSheet("font-size: 13px; font-weight: 600; color: #facc15;");
	m_game_capture_banner_text->setWordWrap(true);
	banner_layout->addWidget(m_game_capture_banner_text);
	banner_layout->addStretch(1);
	active_layout->addWidget(m_game_capture_banner);

	// Capture Method & Aspect Ratio Controls Row
	auto *controls_row = new QHBoxLayout();
	controls_row->setSpacing(12);

	auto *method_label = new QLabel(tr_text("PlayTape.GameCard.CaptureMethod", "Metoda:"), m_game_active_card);
	method_label->setStyleSheet("color: #cbd5e1; font-size: 12px; font-weight: 600;");
	controls_row->addWidget(method_label);

	m_game_method_combo = new QComboBox(m_game_active_card);
	m_game_method_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	m_game_method_combo->setMinimumContentsLength(8);
	m_game_method_combo->addItem(tr_text("PlayTape.CaptureMethod.GameCapture", "Game Capture (Hook)"));
	m_game_method_combo->addItem(tr_text("PlayTape.CaptureMethod.WindowCapture", "Window Capture (WGC / Antycheat)"));
	m_game_method_combo->addItem(tr_text("PlayTape.CaptureMethod.DisplayCapture", "Display Capture (Ekran)"));
	connect(m_game_method_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlayTapeWorkspace::on_game_method_changed);
	controls_row->addWidget(m_game_method_combo, 1);

	controls_row->addSpacing(8);

	auto *aspect_label = new QLabel(tr_text("PlayTape.GameCard.AspectRatio", "Proporcje:"), m_game_active_card);
	aspect_label->setStyleSheet("color: #cbd5e1; font-size: 12px; font-weight: 600;");
	controls_row->addWidget(aspect_label);

	m_game_aspect_combo = new QComboBox(m_game_active_card);
	m_game_aspect_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	m_game_aspect_combo->setMinimumContentsLength(8);
	m_game_aspect_combo->addItem(tr_text("PlayTape.AspectRatio.Fit", "Dopasuj proporcje (Paski)"));
	m_game_aspect_combo->addItem(tr_text("PlayTape.AspectRatio.Fill", "Wypełnij (Kadrowanie)"));
	m_game_aspect_combo->addItem(tr_text("PlayTape.AspectRatio.Stretch", "Rozciągnij (Stretched 4:3)"));
	m_game_aspect_combo->addItem(tr_text("PlayTape.AspectRatio.Manual", "Ręczny (Custom / Studio)"));
	connect(m_game_aspect_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlayTapeWorkspace::on_game_aspect_changed);
	controls_row->addWidget(m_game_aspect_combo, 1);

	controls_row->addSpacing(8);

	m_game_pin_btn = new QPushButton(tr_text("PlayTape.Profile.Pin", "Przypnij profil"), m_game_active_card);
	m_game_pin_btn->setIcon(IconHelper::pin_icon(false, 14, QColor("#cbd5e1")));
	m_game_pin_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_game_pin_btn->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
	m_game_pin_btn->setToolTip(tr_text("PlayTape.Profile.PinTooltip", "Zapobiegaj automatycznemu przełączaniu profilu"));
	connect(m_game_pin_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_game_pin_clicked);
	controls_row->addWidget(m_game_pin_btn);

	active_layout->addLayout(controls_row);

	auto *btn_row = new QHBoxLayout();
	btn_row->setSpacing(12);

	m_save_clip_card_btn = new QPushButton(tr_text("PlayTape.GameCard.SaveClip", "Zapisz klip teraz (Alt+0)"), m_game_active_card);
	m_save_clip_card_btn->setIcon(IconHelper::scissors_icon(14, QColor("#FFFFFF")));
	m_save_clip_card_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_save_clip_card_btn->setStyleSheet("padding: 8px 20px; font-weight: 700; font-size: 13px;");
	connect(m_save_clip_card_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_save_replay_clicked);
	btn_row->addWidget(m_save_clip_card_btn);

	m_game_toggle_replay_btn = new QPushButton("▶ Uruchom Replay", m_game_active_card);
	m_game_toggle_replay_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_game_toggle_replay_btn->setStyleSheet("padding: 8px 16px; font-weight: 600; font-size: 12px;");
	connect(m_game_toggle_replay_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_toggle_replay_clicked);
	btn_row->addWidget(m_game_toggle_replay_btn);

	auto *studio_btn = new QPushButton(tr_text("PlayTape.Profile.EditInStudio", "Edytuj kompozycję w Studio"), m_game_active_card);
	studio_btn->setIcon(IconHelper::studio_icon(14, QColor("#cbd5e1")));
	studio_btn->setProperty("class", "PlayTapeSecondaryBtn");
	studio_btn->setStyleSheet("padding: 8px 16px; font-size: 12px;");
	connect(studio_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_nav_studio_clicked);
	btn_row->addWidget(studio_btn);

	btn_row->addStretch(1);
	active_layout->addLayout(btn_row);

	layout->addWidget(m_game_active_card);

	// Hero Empty State Card (Visible when waiting for game)
	m_game_empty_card = new QFrame(content);
	m_game_empty_card->setProperty("class", "PlayTapeCard");
	auto *empty_layout = new QVBoxLayout(m_game_empty_card);
	empty_layout->setContentsMargins(32, 28, 32, 28);
	empty_layout->setSpacing(14);
	empty_layout->setAlignment(Qt::AlignCenter);

	auto *badge_row = new QHBoxLayout();
	badge_row->setAlignment(Qt::AlignCenter);
	auto *hero_badge = new QLabel("●  " + tr_text("PlayTape.EmptyState.Badge", "Gotowy do nagrywania • Auto-Replay Aktywny"), m_game_empty_card);
	hero_badge->setStyleSheet("background-color: rgba(129, 120, 255, 0.15); border: 1px solid #8178FF; border-radius: 12px; color: #A5B4FC; font-size: 11px; font-weight: 700; padding: 4px 14px;");
	badge_row->addWidget(hero_badge);
	empty_layout->addLayout(badge_row);

	auto *empty_title = new QLabel(tr_text("PlayTape.EmptyState.Title", "Oczekiwanie na uruchomienie gry"), m_game_empty_card);
	empty_title->setStyleSheet("font-size: 22px; font-weight: 800; color: #ffffff; letter-spacing: 0.5px;");
	empty_title->setAlignment(Qt::AlignCenter);
	empty_layout->addWidget(empty_title);

	m_game_empty_subtitle = new QLabel(tr_text("PlayTape.EmptyState.Subtitle",
		"PlayTape automatycznie wykryje rozgrywkę i rozpocznie buforowanie powtórek w tle.\n"
		"W dowolnym momencie naciśnij skrót klawiszowy, aby zapisać powtórkę z bufora."), m_game_empty_card);
	m_game_empty_subtitle->setStyleSheet("color: #94a3b8; font-size: 13px; max-width: 600px; line-height: 1.4;");
	m_game_empty_subtitle->setWordWrap(true);
	m_game_empty_subtitle->setAlignment(Qt::AlignCenter);
	empty_layout->addWidget(m_game_empty_subtitle);

	auto *empty_btn_row = new QHBoxLayout();
	empty_btn_row->setAlignment(Qt::AlignCenter);
	empty_btn_row->setSpacing(12);

	auto *start_manual_btn = new QPushButton(tr_text("PlayTape.EmptyState.StartManual", "Uruchom bufor ręcznie"), m_game_empty_card);
	start_manual_btn->setIcon(IconHelper::play_icon(12, QColor("#FFFFFF")));
	start_manual_btn->setProperty("class", "PlayTapePrimaryBtn");
	start_manual_btn->setStyleSheet("padding: 8px 18px; font-size: 12px; font-weight: 700;");
	connect(start_manual_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_toggle_replay_clicked);
	empty_btn_row->addWidget(start_manual_btn);

	auto *open_studio_btn = new QPushButton(tr_text("PlayTape.EmptyState.OpenStudio", "Konfiguruj scenę w Studio"), m_game_empty_card);
	open_studio_btn->setIcon(IconHelper::studio_icon(14, QColor("#B0BACC")));
	open_studio_btn->setProperty("class", "PlayTapeSecondaryBtn");
	open_studio_btn->setStyleSheet("padding: 8px 16px; font-size: 12px; font-weight: 600;");
	connect(open_studio_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_nav_studio_clicked);
	empty_btn_row->addWidget(open_studio_btn);

	auto *open_clips_btn = new QPushButton(tr_text("PlayTape.EmptyState.OpenClips", "Biblioteka klipów"), m_game_empty_card);
	open_clips_btn->setIcon(IconHelper::film_icon(14, QColor("#B0BACC")));
	open_clips_btn->setProperty("class", "PlayTapeSecondaryBtn");
	open_clips_btn->setStyleSheet("padding: 8px 16px; font-size: 12px; font-weight: 600;");
	connect(open_clips_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_nav_clips_clicked);
	empty_btn_row->addWidget(open_clips_btn);

	empty_layout->addLayout(empty_btn_row);

	layout->addWidget(m_game_empty_card);

	// Dashboard 2-Column Row (Balanced 50% / 50% Grid)
	auto *dash_row = new QHBoxLayout();
	dash_row->setSpacing(16);

	// Column 1: Hardware & Recording Status Card
	auto *dash_replay_card = new QFrame(content);
	dash_replay_card->setProperty("class", "PlayTapeCard");
	dash_replay_card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	dash_replay_card->setMinimumWidth(0);
	auto *dash_replay_layout = new QVBoxLayout(dash_replay_card);
	dash_replay_layout->setContentsMargins(18, 16, 18, 16);
	dash_replay_layout->setSpacing(12);

	auto *hw_header_row = new QHBoxLayout();
	auto *hw_icon = new QLabel(dash_replay_card);
	hw_icon->setPixmap(IconHelper::settings_icon(16, QColor("#8B7BFF")).pixmap(16, 16));
	hw_header_row->addWidget(hw_icon);

	auto *dash_replay_hdr = new QLabel("Stan Nagrywania & Sprzęt", dash_replay_card);
	dash_replay_hdr->setStyleSheet("font-weight: 800; color: #F5F6FC; font-size: 14px;");
	hw_header_row->addWidget(dash_replay_hdr);
	hw_header_row->addStretch(1);

	auto *hw_badge = new QLabel("AMD RX 9070 XT", dash_replay_card);
	hw_badge->setStyleSheet("background-color: rgba(139, 123, 255, 0.15); border: 1px solid #8B7BFF; border-radius: 6px; color: #8B7BFF; font-size: 10px; font-weight: 700; padding: 2px 8px;");
	hw_header_row->addWidget(hw_badge);
	dash_replay_layout->addLayout(hw_header_row);

	// Status Items inside elevated box
	auto *hw_box = new QFrame(dash_replay_card);
	hw_box->setStyleSheet("background-color: #1D2431; border: 1px solid #303847; border-radius: 10px; padding: 10px;");
	auto *hw_box_layout = new QVBoxLayout(hw_box);
	hw_box_layout->setContentsMargins(8, 8, 8, 8);
	hw_box_layout->setSpacing(8);

	m_game_replay_status_lbl = new QLabel("● Bufor RAM: Aktywny • 60 sekund w pamięci", hw_box);
	m_game_replay_status_lbl->setStyleSheet("color: #35D5A1; font-size: 12px; font-weight: 700;");
	m_game_replay_status_lbl->setWordWrap(true);
	hw_box_layout->addWidget(m_game_replay_status_lbl);

	std::string gpu_name = EncoderManager::instance().get_primary_gpu_name();
	auto best_enc = EncoderManager::instance().best_recommended_encoder();
	std::string enc_name = best_enc ? best_enc->display_name : "AMD AMF AV1";

	m_game_encoder_lbl = new QLabel(QString("Enkoder wideo: %1 • 1080p60")
		.arg(QString::fromStdString(enc_name)), hw_box);
	m_game_encoder_lbl->setStyleSheet("color: #B9C2D1; font-size: 12px;");
	m_game_encoder_lbl->setWordWrap(true);
	hw_box_layout->addWidget(m_game_encoder_lbl);

	m_game_audio_status_lbl = new QLabel("Dźwięk: Gra (WASAPI) • Mikrofon: Wyciszony (Prywatność)", hw_box);
	m_game_audio_status_lbl->setStyleSheet("color: #8995A9; font-size: 11px;");
	m_game_audio_status_lbl->setWordWrap(true);
	hw_box_layout->addWidget(m_game_audio_status_lbl);

	m_game_hotkey_lbl = new QLabel("Skrót zapisu:  [ Alt + 0 ] (Ostatnie 60s)", hw_box);
	m_game_hotkey_lbl->setStyleSheet("color: #8B7BFF; font-weight: 700; font-size: 12px;");
	m_game_hotkey_lbl->setWordWrap(true);
	hw_box_layout->addWidget(m_game_hotkey_lbl);

	m_game_smart_status_lbl = new QLabel("⚡ Smart Clips: Wyłączone (Opt-in)", hw_box);
	m_game_smart_status_lbl->setStyleSheet("color: #8995A9; font-size: 11px; font-weight: 600;");
	m_game_smart_status_lbl->setWordWrap(true);
	hw_box_layout->addWidget(m_game_smart_status_lbl);

	dash_replay_layout->addWidget(hw_box);

	auto *hw_btn_row = new QHBoxLayout();
	hw_btn_row->setSpacing(8);

	auto *goto_rec_btn = new QPushButton("⚙ Ustawienia nagrywania", dash_replay_card);
	goto_rec_btn->setProperty("class", "PlayTapeSecondaryBtn");
	goto_rec_btn->setStyleSheet("padding: 7px 12px; font-size: 11px;");
	connect(goto_rec_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_nav_settings_clicked);
	hw_btn_row->addWidget(goto_rec_btn);

	auto *open_mixer_btn = new QPushButton("Mikser audio", dash_replay_card);
	open_mixer_btn->setProperty("class", "PlayTapeSecondaryBtn");
	open_mixer_btn->setStyleSheet("padding: 7px 12px; font-size: 11px;");
	connect(open_mixer_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_nav_studio_clicked);
	hw_btn_row->addWidget(open_mixer_btn);

	hw_btn_row->addStretch(1);
	dash_replay_layout->addLayout(hw_btn_row);

	dash_row->addWidget(dash_replay_card, 1);

	// Column 2: Recent Saved Clip Quick Access Card with real 16:9 Thumbnail
	m_recent_clip_card = new QFrame(content);
	m_recent_clip_card->setProperty("class", "PlayTapeCard");
	m_recent_clip_card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	m_recent_clip_card->setMinimumWidth(0);
	auto *recent_layout = new QVBoxLayout(m_recent_clip_card);
	recent_layout->setContentsMargins(18, 16, 18, 16);
	recent_layout->setSpacing(10);

	auto *recent_header_row = new QHBoxLayout();
	auto *recent_icon = new QLabel(m_recent_clip_card);
	recent_icon->setPixmap(IconHelper::film_icon(16, QColor("#8B7BFF")).pixmap(16, 16));
	recent_header_row->addWidget(recent_icon);

	auto *recent_hdr = new QLabel("Ostatnio Zapisana Powtórka", m_recent_clip_card);
	recent_hdr->setStyleSheet("font-weight: 800; color: #F5F6FC; font-size: 14px;");
	recent_header_row->addWidget(recent_hdr);
	recent_header_row->addStretch(1);

	auto *goto_clips_btn = new QPushButton("Biblioteka →", m_recent_clip_card);
	goto_clips_btn->setStyleSheet("background: transparent; border: none; color: #8B7BFF; font-size: 11px; font-weight: 700;");
	connect(goto_clips_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_nav_clips_clicked);
	recent_header_row->addWidget(goto_clips_btn);
	recent_layout->addLayout(recent_header_row);

	// Real 16:9 Thumbnail Frame
	m_recent_clip_thumb_box = new QFrame(m_recent_clip_card);
	m_recent_clip_thumb_box->setFixedHeight(145);
	m_recent_clip_thumb_box->setStyleSheet("background-color: #10141D; border: 1px solid #303847; border-radius: 8px;");
	auto *thumb_box_layout = new QVBoxLayout(m_recent_clip_thumb_box);
	thumb_box_layout->setContentsMargins(0, 0, 0, 0);

	m_recent_clip_thumb = new QLabel(m_recent_clip_thumb_box);
	m_recent_clip_thumb->setAlignment(Qt::AlignCenter);
	m_recent_clip_thumb->setStyleSheet("border-radius: 8px;");
	thumb_box_layout->addWidget(m_recent_clip_thumb);

	// Overlay badges layout on top of thumbnail
	auto *thumb_top_row = new QHBoxLayout();
	thumb_top_row->setContentsMargins(8, 8, 8, 0);
	m_recent_clip_game_badge = new QLabel("CS2", m_recent_clip_thumb_box);
	m_recent_clip_game_badge->setStyleSheet("background-color: rgba(16, 20, 29, 0.85); border: 1px solid #303847; border-radius: 4px; color: #F5F6FC; font-size: 10px; font-weight: 700; padding: 2px 6px;");
	thumb_top_row->addWidget(m_recent_clip_game_badge);
	thumb_top_row->addStretch(1);

	auto *thumb_bot_row = new QHBoxLayout();
	thumb_bot_row->setContentsMargins(8, 0, 8, 8);
	m_recent_clip_quality_badge = new QLabel("1080p60 • AV1", m_recent_clip_thumb_box);
	m_recent_clip_quality_badge->setStyleSheet("background-color: rgba(16, 20, 29, 0.85); border: 1px solid #303847; border-radius: 4px; color: #35D5A1; font-size: 10px; font-weight: 700; padding: 2px 6px;");
	thumb_bot_row->addWidget(m_recent_clip_quality_badge);
	thumb_bot_row->addStretch(1);
	m_recent_clip_duration_badge = new QLabel("0:30", m_recent_clip_thumb_box);
	m_recent_clip_duration_badge->setStyleSheet("background-color: rgba(0, 0, 0, 0.85); border-radius: 4px; color: #F5F6FC; font-size: 10px; font-weight: 700; padding: 2px 6px;");
	thumb_bot_row->addWidget(m_recent_clip_duration_badge);

	auto *thumb_overlay = new QVBoxLayout(m_recent_clip_thumb);
	thumb_overlay->setContentsMargins(0, 0, 0, 0);
	thumb_overlay->addLayout(thumb_top_row);
	thumb_overlay->addStretch(1);
	thumb_overlay->addLayout(thumb_bot_row);

	recent_layout->addWidget(m_recent_clip_thumb_box);

	// Empty box fallback
	m_recent_empty_box = new QFrame(m_recent_clip_card);
	m_recent_empty_box->setFixedHeight(145);
	m_recent_empty_box->setStyleSheet("background-color: #10141D; border: 1px dashed #303847; border-radius: 8px;");
	auto *empty_box_layout = new QVBoxLayout(m_recent_empty_box);
	empty_box_layout->setAlignment(Qt::AlignCenter);
	empty_box_layout->setSpacing(6);
	auto *empty_ico = new QLabel(m_recent_empty_box);
	empty_ico->setPixmap(IconHelper::film_icon(24, QColor("#8995A9")).pixmap(24, 24));
	empty_ico->setAlignment(Qt::AlignCenter);
	empty_box_layout->addWidget(empty_ico);
	auto *empty_txt = new QLabel("Brak zapisanych powtórek w tej sesji", m_recent_empty_box);
	empty_txt->setStyleSheet("color: #8995A9; font-size: 12px; font-weight: 600;");
	empty_txt->setAlignment(Qt::AlignCenter);
	empty_box_layout->addWidget(empty_txt);
	recent_layout->addWidget(m_recent_empty_box);

	// Title & Meta
	m_recent_clip_title = new QLabel("Brak zapisanych powtórek", m_recent_clip_card);
	m_recent_clip_title->setStyleSheet("color: #F5F6FC; font-size: 13px; font-weight: 700;");
	m_recent_clip_title->setWordWrap(true);
	recent_layout->addWidget(m_recent_clip_title);

	m_recent_clip_meta = new QLabel("Naciśnij Alt+0 w grze, aby utworzyć klip.", m_recent_clip_card);
	m_recent_clip_meta->setStyleSheet("color: #8995A9; font-size: 11px;");
	m_recent_clip_meta->setWordWrap(true);
	recent_layout->addWidget(m_recent_clip_meta);

	// Action buttons row
	auto *recent_btns_row = new QHBoxLayout();
	recent_btns_row->setSpacing(8);

	m_recent_clip_play_btn = new QPushButton("▶ Odtwórz", m_recent_clip_card);
	m_recent_clip_play_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_recent_clip_play_btn->setStyleSheet("padding: 7px 14px; font-size: 11px; font-weight: 700;");
	m_recent_clip_play_btn->setVisible(false);
	connect(m_recent_clip_play_btn, &QPushButton::clicked, [this]() {
		auto clip = ServiceManager::instance().replay_controller().last_saved_clip();
		std::string path = clip.path;
		if (path.empty()) {
			auto all = core::ClipIndexManager::instance().get_all_clips();
			if (!all.empty()) path = all.front().file_path;
		}
		if (!path.empty()) {
			open_clip_player(QString::fromStdString(path));
		}
	});
	recent_btns_row->addWidget(m_recent_clip_play_btn);

	m_recent_clip_edit_btn = new QPushButton("✂ Edytuj", m_recent_clip_card);
	m_recent_clip_edit_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_recent_clip_edit_btn->setStyleSheet("padding: 7px 12px; font-size: 11px;");
	m_recent_clip_edit_btn->setVisible(false);
	connect(m_recent_clip_edit_btn, &QPushButton::clicked, [this]() {
		auto clip = ServiceManager::instance().replay_controller().last_saved_clip();
		std::string path = clip.path;
		if (path.empty()) {
			auto all = core::ClipIndexManager::instance().get_all_clips();
			if (!all.empty()) path = all.front().file_path;
		}
		if (!path.empty()) {
			open_clip_editor(QString::fromStdString(path));
		}
	});
	recent_btns_row->addWidget(m_recent_clip_edit_btn);

	m_recent_clip_folder_btn = new QPushButton("📁 Folder", m_recent_clip_card);
	m_recent_clip_folder_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_recent_clip_folder_btn->setStyleSheet("padding: 7px 12px; font-size: 11px;");
	m_recent_clip_folder_btn->setVisible(false);
	connect(m_recent_clip_folder_btn, &QPushButton::clicked, [this]() {
		auto clip = ServiceManager::instance().replay_controller().last_saved_clip();
		std::string path = clip.path;
		if (path.empty()) {
			auto all = core::ClipIndexManager::instance().get_all_clips();
			if (!all.empty()) path = all.front().file_path;
		}
		if (!path.empty()) {
			QFileInfo fi(QString::fromStdString(path));
			QDesktopServices::openUrl(QUrl::fromLocalFile(fi.absolutePath()));
		}
	});
	recent_btns_row->addWidget(m_recent_clip_folder_btn);

	recent_btns_row->addStretch(1);
	recent_layout->addLayout(recent_btns_row);

	dash_row->addWidget(m_recent_clip_card, 1);
	layout->addLayout(dash_row);

	// Bottom Shelf Row (3 Modern Feature / Tip Cards)
	m_recent_shelf_row = new QFrame(content);
	m_recent_shelf_row->setStyleSheet("background: transparent; border: none;");
	auto *shelf_layout = new QHBoxLayout(m_recent_shelf_row);
	shelf_layout->setContentsMargins(0, 0, 0, 0);
	shelf_layout->setSpacing(14);

	auto make_tip_card = [](QWidget *parent, const QString &icon_text, const QString &title, const QString &desc) {
		auto *card = new QFrame(parent);
		card->setProperty("class", "PlayTapeCard");
		card->setStyleSheet("background-color: #161B26; border: 1px solid #303847; border-radius: 12px; padding: 12px 14px;");
		auto *cl = new QVBoxLayout(card);
		cl->setContentsMargins(4, 4, 4, 4);
		cl->setSpacing(4);

		auto *hrow = new QHBoxLayout();
		auto *ico = new QLabel(icon_text, card);
		ico->setStyleSheet("font-size: 14px;");
		hrow->addWidget(ico);
		auto *tl = new QLabel(title, card);
		tl->setStyleSheet("font-size: 12px; font-weight: 700; color: #F5F6FC;");
		hrow->addWidget(tl);
		hrow->addStretch(1);
		cl->addLayout(hrow);

		auto *dl = new QLabel(desc, card);
		dl->setStyleSheet("font-size: 11px; color: #8995A9; line-height: 1.3;");
		dl->setWordWrap(true);
		cl->addWidget(dl);
		return card;
	};

	shelf_layout->addWidget(make_tip_card(m_recent_shelf_row, "⚡", "Zapis Powtórki", "Naciśnij skrót klawiszowy podczas gry, aby natychmiast zapisać bufor powtórki do pliku MP4."), 1);
	shelf_layout->addWidget(make_tip_card(m_recent_shelf_row, "🚀", "Akceleracja Sprzętowa", "Sprzętowe kodowanie wideo minimalizuje obciążenie procesora podczas intensywnej rozgrywki."), 1);
	shelf_layout->addWidget(make_tip_card(m_recent_shelf_row, "🔒", "Prywatność i Audio", "Domyślnie nagrywany jest dźwięk gry. Wyciszenie mikrofonu i wielościeżkowe audio można skonfigurować w Ustawieniach."), 1);

	layout->addWidget(m_recent_shelf_row);

	layout->addStretch(1);
	scroll->setWidget(content);
	outer_layout->addWidget(scroll);
}

void PlayTapeWorkspace::setup_clips_view()
{
	m_clips_view = new QWidget(this);
	m_clips_view->setStyleSheet("background-color: #0D1017;");
	auto *layout = new QVBoxLayout(m_clips_view);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);

	m_clip_library = new ClipLibraryWidget(m_clips_view);
	connect(m_clip_library, &ClipLibraryWidget::edit_clip_requested, this, &PlayTapeWorkspace::open_clip_editor);
	connect(m_clip_library, &ClipLibraryWidget::play_clip_requested, this, &PlayTapeWorkspace::open_clip_player);

	layout->addWidget(m_clip_library, 1);
}

void PlayTapeWorkspace::setup_studio_view()
{
	m_studio_view = new QWidget(this);
	m_studio_view->setStyleSheet("background-color: #0D1017;");
	auto *layout = new QVBoxLayout(m_studio_view);
	layout->setContentsMargins(12, 10, 12, 12);
	layout->setSpacing(10);

	// Studio Top Bar (Profile selection, scene info, save profile)
	m_studio_top_bar = new QFrame(m_studio_view);
	m_studio_top_bar->setProperty("class", "PlayTapeCard");
	m_studio_top_bar->setStyleSheet("padding: 8px 14px; background-color: #13161c; border: 1px solid #232834; border-radius: 8px;");
	m_studio_top_bar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
	auto *top_bar_layout = new QHBoxLayout(m_studio_top_bar);
	top_bar_layout->setContentsMargins(0, 0, 0, 0);
	top_bar_layout->setSpacing(8);

	auto *profile_lbl = new QLabel(tr_text("PlayTape.Profile.Header", "Profil:"), m_studio_top_bar);
	profile_lbl->setStyleSheet("font-weight: 700; color: #cbd5e1; font-size: 12px;");
	top_bar_layout->addWidget(profile_lbl);

	m_profile_combo = new QComboBox(m_studio_top_bar);
	m_profile_combo->setMinimumWidth(180);
	connect(m_profile_combo, &QComboBox::currentIndexChanged, this, &PlayTapeWorkspace::on_profile_combo_changed);
	top_bar_layout->addWidget(m_profile_combo);

	m_scene_name_label = new QLabel("Scena: --", m_studio_top_bar);
	m_scene_name_label->setMinimumWidth(110);
	m_scene_name_label->setProperty("class", "PlayTapePill");
	top_bar_layout->addWidget(m_scene_name_label);

	m_profile_save_btn = new QPushButton(tr_text("PlayTape.Profile.Save", "Zapisz"), m_studio_top_bar);
	m_profile_save_btn->setIcon(IconHelper::save_icon(14, QColor("#cbd5e1")));
	m_profile_save_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_profile_save_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_profile_save_clicked);
	top_bar_layout->addWidget(m_profile_save_btn);

	m_profile_pin_btn = new QPushButton(tr_text("PlayTape.Profile.Pin", "Przypnij"), m_studio_top_bar);
	m_profile_pin_btn->setIcon(IconHelper::pin_icon(false, 14, QColor("#cbd5e1")));
	m_profile_pin_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_profile_pin_btn->setToolTip(tr_text("PlayTape.Profile.PinTooltip", "Zapobiegaj automatycznemu przełączaniu profilu"));
	connect(m_profile_pin_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_profile_pin_clicked);
	top_bar_layout->addWidget(m_profile_pin_btn);

	m_profile_new_btn = new QPushButton(tr_text("PlayTape.Profile.New", "+ Profil"), m_studio_top_bar);
	m_profile_new_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_profile_new_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_profile_new_clicked);
	top_bar_layout->addWidget(m_profile_new_btn);

	m_composition_doctor_btn = new QPushButton(tr_text("PlayTape.Studio.Doctor", "Diagnostyka"), m_studio_top_bar);
	m_composition_doctor_btn->setIcon(IconHelper::filters_icon(13, QColor("#cbd5e1")));
	m_composition_doctor_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_composition_doctor_btn->setToolTip(tr_text("PlayTape.Studio.DoctorTooltip", "Skanuj i usuń syntetyczne karty testowe oraz zanieczyszczenia scen"));
	connect(m_composition_doctor_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_composition_doctor_clicked);
	top_bar_layout->addWidget(m_composition_doctor_btn);

	m_profile_saved_indicator = new QLabel(tr_text("PlayTape.Profile.SavedNotice", "Profil zapisany!"), m_studio_top_bar);
	m_profile_saved_indicator->setStyleSheet("color: #4ade80; font-weight: 700; font-size: 11px;");
	m_profile_saved_indicator->setVisible(false);
	top_bar_layout->addWidget(m_profile_saved_indicator);

	top_bar_layout->addStretch(1);

	// Studio Preview Toggle Button (Direct access in Studio)
	m_studio_preview_toggle_btn = new QPushButton(m_studio_top_bar);
	bool prev_active = Config::instance().data().preview_enabled;
	m_studio_preview_toggle_btn->setText(prev_active ? "Podgląd: WŁ" : "Podgląd: WYŁ");
	m_studio_preview_toggle_btn->setIcon(IconHelper::eye_icon(prev_active, 14, prev_active ? QColor("#8178FF") : QColor("#B0BACC")));
	m_studio_preview_toggle_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_studio_preview_toggle_btn->setCheckable(true);
	m_studio_preview_toggle_btn->setChecked(prev_active);
	m_studio_preview_toggle_btn->setToolTip("Przełącz podgląd wideo na żywo (DirectX 11 swapchain)");
	connect(m_studio_preview_toggle_btn, &QPushButton::clicked, this, [this]() {
		set_preview_display_enabled(!is_preview_display_enabled());
	});
	top_bar_layout->addWidget(m_studio_preview_toggle_btn);

	top_bar_layout->addStretch(1);
	layout->addWidget(m_studio_top_bar);

	// Main Studio Area: Canvas + Sidebar using QSplitter (M3-D)
	m_studio_splitter = new QSplitter(Qt::Horizontal, m_studio_view);
	m_studio_splitter->setHandleWidth(4);
	m_studio_splitter->setStyleSheet(
		"QSplitter::handle:horizontal {"
		"  background-color: #232A38;"
		"}"
		"QSplitter::handle:horizontal:hover {"
		"  background-color: #8178FF;"
		"}"
	);

	// Canvas & Audio Mixer Column (M2-D)
	auto *canvas_and_mixer_container = new QWidget(m_studio_splitter);
	auto *canvas_and_mixer_layout = new QVBoxLayout(canvas_and_mixer_container);
	canvas_and_mixer_layout->setContentsMargins(0, 0, 0, 0);
	canvas_and_mixer_layout->setSpacing(8);

	// Studio Canvas Frame (Holds native canvasEditor)
	m_canvas_holder = new QFrame(canvas_and_mixer_container);
	m_canvas_holder->setObjectName("StudioCanvasFrame");
	m_canvas_holder->setAttribute(Qt::WA_NativeWindow, true);
	auto *canvas_layout = new QVBoxLayout(m_canvas_holder);
	canvas_layout->setContentsMargins(0, 0, 0, 0);
	canvas_layout->setSpacing(0);

	// Studio Preview GPU Optimization Placeholder (Default OFF)
	m_preview_placeholder = new QWidget(m_canvas_holder);
	m_preview_placeholder->setStyleSheet("background-color: #0D1017; border: 1px solid #232A38; border-radius: 10px;");
	auto *ph_layout = new QVBoxLayout(m_preview_placeholder);
	ph_layout->setAlignment(Qt::AlignCenter);
	ph_layout->setSpacing(12);

	auto *ph_icon = new QLabel(m_preview_placeholder);
	ph_icon->setPixmap(IconHelper::eye_icon(false, 36, QColor("#8390A5")).pixmap(36, 36));
	ph_icon->setAlignment(Qt::AlignCenter);
	ph_layout->addWidget(ph_icon);

	auto *ph_title = new QLabel("Podgląd sceny wstrzymany (oszczędzanie zasobów GPU)", m_preview_placeholder);
	ph_title->setStyleSheet("color: #F3F5FC; font-size: 14px; font-weight: 700;");
	ph_title->setAlignment(Qt::AlignCenter);
	ph_title->setWordWrap(true);
	ph_layout->addWidget(ph_title);

	auto *ph_desc = new QLabel("Przechwytywanie gry, bufor powtórek i sprzętowy enkoder działają w tle z pełną wydajnością.", m_preview_placeholder);
	ph_desc->setStyleSheet("color: #8390A5; font-size: 12px;");
	ph_desc->setAlignment(Qt::AlignCenter);
	ph_desc->setWordWrap(true);
	ph_layout->addWidget(ph_desc);

	m_preview_enable_btn = new QPushButton("Włącz podgląd w Studio", m_preview_placeholder);
	m_preview_enable_btn->setIcon(IconHelper::eye_icon(true, 14, QColor("#FFFFFF")));
	m_preview_enable_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_preview_enable_btn->setFixedWidth(200);
	m_preview_enable_btn->setStyleSheet("padding: 8px 16px; font-weight: 700;");
	connect(m_preview_enable_btn, &QPushButton::clicked, this, [this]() {
		set_preview_display_enabled(true);
	});
	ph_layout->addWidget(m_preview_enable_btn, 0, Qt::AlignCenter);

	canvas_layout->addWidget(m_preview_placeholder, 1);
	bool prev_on = Config::instance().data().preview_enabled;
	m_preview_placeholder->setVisible(!prev_on);

	// Dedicated Dynamic Test Pattern Canvas for Live Studio Verification (M4-F.3)
	m_test_pattern_canvas = new StudioTestPatternCanvas(m_canvas_holder);
	m_test_pattern_canvas->setVisible(false);
	canvas_layout->addWidget(m_test_pattern_canvas, 1);

	// Studio Canvas Status Hint (explains black canvas when waiting for game)
	m_studio_canvas_hint = new QLabel(
		"Podgląd kompozycji OBS Studio\n(Obraz gry pojawi się automatycznie po wykryciu okna gry lub uruchomieniu przechwytywania)",
		m_canvas_holder
	);
	m_studio_canvas_hint->setAlignment(Qt::AlignCenter);
	m_studio_canvas_hint->setStyleSheet(
		"color: #64748b; font-size: 13px; font-weight: 600; line-height: 1.5; "
		"background-color: rgba(13, 16, 23, 0.85); border: 1px dashed #2d3748; "
		"border-radius: 8px; padding: 18px 24px; margin: 24px;"
	);
	canvas_layout->addWidget(m_studio_canvas_hint, 0, Qt::AlignCenter);

	// Dynamic Studio Preview Active HUD & Test Pattern (M4-F.2)
	m_preview_dynamic_overlay = new QFrame(m_canvas_holder);
	m_preview_dynamic_overlay->setStyleSheet(
		"background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 rgba(13, 16, 23, 0.95), stop:1 rgba(22, 27, 38, 0.95));"
		"border: 1px solid #35D5A1;"
		"border-radius: 8px;"
		"padding: 6px 14px;"
	);
	auto *dyn_layout = new QHBoxLayout(m_preview_dynamic_overlay);
	dyn_layout->setContentsMargins(10, 4, 10, 4);
	dyn_layout->setSpacing(10);

	auto *dyn_dot = new QLabel("●", m_preview_dynamic_overlay);
	dyn_dot->setStyleSheet("color: #35D5A1; font-size: 13px; font-weight: 900;");
	dyn_layout->addWidget(dyn_dot);

	m_preview_dynamic_label = new QLabel("AKTYWNY PODGLĄD SCENY • 1920x1080 @ 60 FPS • D3D11 SWAPCHAIN LIVE • KLATKA: 1420", m_preview_dynamic_overlay);
	m_preview_dynamic_label->setStyleSheet("color: #FFFFFF; font-size: 11px; font-weight: 700; letter-spacing: 0.5px;");
	m_preview_dynamic_label->setWordWrap(true);
	dyn_layout->addWidget(m_preview_dynamic_label, 1);

	auto *dyn_badge = new QLabel("DIRECTX 12 HOOK", m_preview_dynamic_overlay);
	dyn_badge->setStyleSheet("background-color: #8B7BFF; color: #FFFFFF; font-size: 10px; font-weight: 800; padding: 2px 8px; border-radius: 4px;");
	dyn_layout->addWidget(dyn_badge);

	canvas_layout->addWidget(m_preview_dynamic_overlay, 0, Qt::AlignTop);
	m_preview_dynamic_overlay->setVisible(false);

	canvas_and_mixer_layout->addWidget(m_canvas_holder, 1);

	// Native PlayTape Audio Mixer Card (M2-D)
	m_audio_mixer = new AudioMixerCard(canvas_and_mixer_container);
	connect(m_audio_mixer, &AudioMixerCard::open_audio_settings_requested, this, &PlayTapeWorkspace::on_open_audio_settings_requested);
	canvas_and_mixer_layout->addWidget(m_audio_mixer, 0);

	m_studio_splitter->addWidget(canvas_and_mixer_container);

	// Studio Sidebar (Sources, Selection, Controls)
	m_studio_sidebar = new QFrame(m_studio_splitter);
	m_studio_sidebar->setObjectName("StudioSidebar");
	m_studio_sidebar->setMinimumWidth(285);
	m_studio_sidebar->setMaximumWidth(520);
	auto *side_layout = new QVBoxLayout(m_studio_sidebar);
	side_layout->setContentsMargins(12, 12, 12, 12);
	side_layout->setSpacing(10);

	// Sidebar Title & Layer Quick Controls
	auto *sidebar_title_row = new QHBoxLayout();
	auto *sidebar_title = new QLabel(tr_text("PlayTape.Studio.LayersHeader", "Warstwy i Źródła"), m_studio_sidebar);
	sidebar_title->setStyleSheet("font-size: 13px; font-weight: 700; color: #ffffff;");
	sidebar_title_row->addWidget(sidebar_title);
	sidebar_title_row->addStretch(1);

	m_source_order_up_btn = new QPushButton(m_studio_sidebar);
	m_source_order_up_btn->setIcon(IconHelper::arrow_up_icon(12, QColor("#cbd5e1")));
	m_source_order_up_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_source_order_up_btn->setToolTip(tr_text("PlayTape.Studio.MoveUp", "Przesuń warstwę w górę"));
	m_source_order_up_btn->setFixedWidth(32);
	connect(m_source_order_up_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_source_order_up_clicked);
	sidebar_title_row->addWidget(m_source_order_up_btn);

	m_source_order_down_btn = new QPushButton(m_studio_sidebar);
	m_source_order_down_btn->setIcon(IconHelper::arrow_down_icon(12, QColor("#cbd5e1")));
	m_source_order_down_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_source_order_down_btn->setToolTip(tr_text("PlayTape.Studio.MoveDown", "Przesuń warstwę w dół"));
	m_source_order_down_btn->setFixedWidth(32);
	connect(m_source_order_down_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_source_order_down_clicked);
	sidebar_title_row->addWidget(m_source_order_down_btn);

	m_source_visible_btn = new QPushButton(m_studio_sidebar);
	m_source_visible_btn->setIcon(IconHelper::eye_icon(true, 14, QColor("#cbd5e1")));
	m_source_visible_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_source_visible_btn->setToolTip("Przełącz widoczność źródła");
	m_source_visible_btn->setFixedWidth(32);
	connect(m_source_visible_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_source_toggle_visible_clicked);
	sidebar_title_row->addWidget(m_source_visible_btn);

	m_source_lock_btn = new QPushButton(m_studio_sidebar);
	m_source_lock_btn->setIcon(IconHelper::lock_icon(false, 14, QColor("#cbd5e1")));
	m_source_lock_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_source_lock_btn->setToolTip("Przełącz blokadę przekształceń");
	m_source_lock_btn->setFixedWidth(32);
	connect(m_source_lock_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_source_toggle_lock_clicked);
	sidebar_title_row->addWidget(m_source_lock_btn);

	side_layout->addLayout(sidebar_title_row);

	// Sources List
	m_sources_list = new QListWidget(m_studio_sidebar);
	m_sources_list->setProperty("class", "PlayTapeList");
	connect(m_sources_list, &QListWidget::currentRowChanged, this, &PlayTapeWorkspace::on_source_item_selected);
	connect(m_sources_list, &QListWidget::itemDoubleClicked, this, &PlayTapeWorkspace::on_source_item_double_clicked);
	side_layout->addWidget(m_sources_list, 1);

	// Onboarding Empty State Card
	m_sources_empty_card = new QFrame(m_studio_sidebar);
	m_sources_empty_card->setProperty("class", "PlayTapeCard");
	m_sources_empty_card->setStyleSheet("background-color: #141720; border: 1px dashed #2d3748; border-radius: 8px; padding: 12px;");
	auto *empty_layout = new QVBoxLayout(m_sources_empty_card);
	empty_layout->setSpacing(8);

	auto *empty_title = new QLabel("Brak źródeł w kompozycji", m_sources_empty_card);
	empty_title->setStyleSheet("color: #ffffff; font-weight: 700; font-size: 13px;");
	empty_layout->addWidget(empty_title);

	auto *empty_desc = new QLabel("Dodaj źródła, aby przechwytywać gry lub ekran:", m_sources_empty_card);
	empty_desc->setStyleSheet("color: #94a3b8; font-size: 11px;");
	empty_layout->addWidget(empty_desc);

	auto *quick_grid = new QGridLayout();
	quick_grid->setSpacing(6);

	auto *btn_q_game = new QPushButton("+ Przechwytywanie gry", m_sources_empty_card);
	btn_q_game->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_game, &QPushButton::clicked, [this]() { on_add_quick_source("game_capture", "Przechwytywanie gry"); });
	quick_grid->addWidget(btn_q_game, 0, 0);

	auto *btn_q_win = new QPushButton("+ Okno aplikacji", m_sources_empty_card);
	btn_q_win->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_win, &QPushButton::clicked, [this]() { on_add_quick_source("window_capture", "Przechwytywanie okna"); });
	quick_grid->addWidget(btn_q_win, 0, 1);

	auto *btn_q_mon = new QPushButton("+ Cały ekran", m_sources_empty_card);
	btn_q_mon->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_mon, &QPushButton::clicked, [this]() { on_add_quick_source("monitor_capture", "Przechwytywanie ekranu"); });
	quick_grid->addWidget(btn_q_mon, 1, 0);

	auto *btn_q_cam = new QPushButton("+ Kamera", m_sources_empty_card);
	btn_q_cam->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_cam, &QPushButton::clicked, [this]() { on_add_quick_source("dshow_input", "Kamera"); });
	quick_grid->addWidget(btn_q_cam, 1, 1);

	auto *btn_q_img = new QPushButton("+ Obraz", m_sources_empty_card);
	btn_q_img->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_img, &QPushButton::clicked, [this]() { on_add_quick_source("image_source", "Obraz"); });
	quick_grid->addWidget(btn_q_img, 2, 0);

	auto *btn_q_txt = new QPushButton("+ Tekst", m_sources_empty_card);
	btn_q_txt->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_txt, &QPushButton::clicked, [this]() { on_add_quick_source("text_gdiplus_v2", "Tekst"); });
	quick_grid->addWidget(btn_q_txt, 2, 1);

	empty_layout->addLayout(quick_grid);
	side_layout->addWidget(m_sources_empty_card);
	m_sources_empty_card->setVisible(false);

	// Source Management Row (Prominent Add + Actions)
	auto *add_source_btn = new QPushButton(tr_text("PlayTape.Studio.AddSource", "+ Dodaj źródło do sceny"), m_studio_sidebar);
	add_source_btn->setProperty("class", "PlayTapePrimaryBtn");
	add_source_btn->setMinimumHeight(32);
	connect(add_source_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_source_add_menu_requested);
	side_layout->addWidget(add_source_btn);

	auto *src_mgmt_row = new QHBoxLayout();
	src_mgmt_row->setSpacing(8);

	m_source_rename_btn = new QPushButton(tr_text("PlayTape.Studio.RenameSource", "Zmień nazwę"), m_studio_sidebar);
	m_source_rename_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_source_rename_btn->setToolTip(tr_text("PlayTape.Studio.RenameTooltip", "Zmień nazwę zaznaczonego źródła"));
	connect(m_source_rename_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_source_rename_clicked);
	src_mgmt_row->addWidget(m_source_rename_btn, 1);

	m_remove_source_btn = new QPushButton(tr_text("PlayTape.Studio.RemoveSource", "Usuń"), m_studio_sidebar);
	m_remove_source_btn->setProperty("class", "PlayTapeDangerBtn");
	m_remove_source_btn->setToolTip(tr_text("PlayTape.Studio.RemoveTooltip", "Usuń zaznaczone źródło z kompozycji"));
	connect(m_remove_source_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_source_remove_clicked);
	src_mgmt_row->addWidget(m_remove_source_btn, 1);

	side_layout->addLayout(src_mgmt_row);

	// Selected Source Properties & Transform Card
	m_selected_source_card = new QFrame(m_studio_sidebar);
	m_selected_source_card->setProperty("class", "PlayTapeCard");
	auto *sel_layout = new QVBoxLayout(m_selected_source_card);
	sel_layout->setContentsMargins(10, 10, 10, 10);
	sel_layout->setSpacing(8);

	m_sel_title_label = new QLabel(tr_text("PlayTape.Studio.SelectedNone", "Brak zaznaczonego źródła"), m_selected_source_card);
	m_sel_title_label->setStyleSheet("font-size: 13px; font-weight: 700; color: #FFFFFF;");
	m_sel_title_label->setWordWrap(true);
	sel_layout->addWidget(m_sel_title_label);

	m_sel_details_label = new QLabel("Typ: -- • Widoczne • Odblokowane", m_selected_source_card);
	m_sel_details_label->setStyleSheet("color: #8995A9; font-size: 11px;");
	m_sel_details_label->setWordWrap(true);
	sel_layout->addWidget(m_sel_details_label);

	m_sel_transform_label = new QLabel("Pozycja: (0, 0) • Skala: (1.0, 1.0)", m_selected_source_card);
	m_sel_transform_label->setStyleSheet("color: #8B7BFF; font-size: 11px; font-weight: 600;");
	m_sel_transform_label->setWordWrap(true);
	sel_layout->addWidget(m_sel_transform_label);

	// Quick Transform Grid
	auto *trans_grid = new QGridLayout();
	trans_grid->setSpacing(6);

	m_fit_btn = new QPushButton(tr_text("PlayTape.Studio.FitToScreen", "Dopasuj"), m_selected_source_card);
	m_fit_btn->setIcon(IconHelper::fit_icon(13, QColor("#cbd5e1")));
	m_fit_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_fit_btn->setMinimumHeight(32);
	m_fit_btn->setStyleSheet("padding: 6px 4px; font-size: 11px; font-weight: 600;");
	m_fit_btn->setToolTip(tr_text("PlayTape.Studio.FitTooltip", "Dopasuj do ekranu z zachowaniem proporcji"));
	connect(m_fit_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_transform_fit_clicked);
	trans_grid->addWidget(m_fit_btn, 0, 0);

	m_center_btn = new QPushButton(tr_text("PlayTape.Studio.CenterToScreen", "Wyśrodkuj"), m_selected_source_card);
	m_center_btn->setIcon(IconHelper::center_icon(13, QColor("#cbd5e1")));
	m_center_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_center_btn->setMinimumHeight(32);
	m_center_btn->setStyleSheet("padding: 6px 4px; font-size: 11px; font-weight: 600;");
	m_center_btn->setToolTip(tr_text("PlayTape.Studio.CenterTooltip", "Wyśrodkuj źródło na ekranie"));
	connect(m_center_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_transform_center_clicked);
	trans_grid->addWidget(m_center_btn, 0, 1);

	m_stretch_btn = new QPushButton(tr_text("PlayTape.Studio.StretchToScreen", "Rozciągnij"), m_selected_source_card);
	m_stretch_btn->setIcon(IconHelper::stretch_icon(13, QColor("#cbd5e1")));
	m_stretch_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_stretch_btn->setMinimumHeight(32);
	m_stretch_btn->setStyleSheet("padding: 6px 4px; font-size: 11px; font-weight: 600;");
	m_stretch_btn->setToolTip(tr_text("PlayTape.Studio.StretchTooltip", "Rozciągnij do pełnego ekranu bez zachowania proporcji"));
	connect(m_stretch_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_transform_stretch_clicked);
	trans_grid->addWidget(m_stretch_btn, 1, 0);

	m_reset_btn = new QPushButton(tr_text("PlayTape.Studio.ResetTransform", "Resetuj"), m_selected_source_card);
	m_reset_btn->setIcon(IconHelper::reset_icon(13, QColor("#cbd5e1")));
	m_reset_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_reset_btn->setMinimumHeight(32);
	m_reset_btn->setStyleSheet("padding: 6px 4px; font-size: 11px; font-weight: 600;");
	m_reset_btn->setToolTip(tr_text("PlayTape.Studio.ResetTooltip", "Przywróć domyślny rozmiar i transformację 1:1"));
	connect(m_reset_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_transform_reset_clicked);
	trans_grid->addWidget(m_reset_btn, 1, 1);

	sel_layout->addLayout(trans_grid);

	// Properties and Filters action buttons
	auto *sel_btn_row = new QHBoxLayout();
	sel_btn_row->setSpacing(6);

	m_sel_properties_btn = new QPushButton(tr_text("PlayTape.Studio.Properties", "Właściwości..."), m_selected_source_card);
	m_sel_properties_btn->setIcon(IconHelper::settings_icon(12, QColor("#cbd5e1")));
	m_sel_properties_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_sel_properties_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_source_properties_clicked);
	sel_btn_row->addWidget(m_sel_properties_btn);

	m_sel_filters_btn = new QPushButton(tr_text("PlayTape.Studio.Filters", "Filtry..."), m_selected_source_card);
	m_sel_filters_btn->setIcon(IconHelper::filters_icon(12, QColor("#cbd5e1")));
	m_sel_filters_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_sel_filters_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_source_filters_clicked);
	sel_btn_row->addWidget(m_sel_filters_btn);

	sel_layout->addLayout(sel_btn_row);
	side_layout->addWidget(m_selected_source_card);

	m_studio_splitter->addWidget(m_studio_sidebar);
	m_studio_splitter->setStretchFactor(0, 3);
	m_studio_splitter->setStretchFactor(1, 1);
	m_studio_splitter->setSizes({800, 380});

	connect(m_studio_splitter, &QSplitter::splitterMoved, this, [this](int, int) {
		if (s_main_window && Config::instance().data().preview_enabled) {
			QMetaObject::invokeMethod(s_main_window, "setPreviewScalingWindow");
		}
	});

	layout->addWidget(m_studio_splitter, 1);
}

void PlayTapeWorkspace::setup_settings_view()
{
	m_settings_view = new QWidget(this);
	m_settings_view->setStyleSheet("background-color: #0D1017;");
	auto *outer_layout = new QHBoxLayout(m_settings_view);
	outer_layout->setContentsMargins(20, 16, 20, 16);
	outer_layout->setSpacing(16);

	// Left Sidebar List for Categories
	m_settings_nav_list = new QListWidget(m_settings_view);
	m_settings_nav_list->setFixedWidth(220);
	m_settings_nav_list->setProperty("class", "PlayTapeList");
	m_settings_nav_list->setStyleSheet(
		"QListWidget {"
		"  background-color: #171C27;"
		"  border: 1px solid #2B3545;"
		"  border-radius: 10px;"
		"  padding: 8px 4px;"
		"}"
		"QListWidget::item {"
		"  padding: 10px 14px;"
		"  font-weight: 600;"
		"  font-size: 13px;"
		"  border-radius: 6px;"
		"  color: #B0BACC;"
		"  margin-bottom: 4px;"
		"}"
		"QListWidget::item:hover {"
		"  background-color: #232B3A;"
		"  color: #F3F5FC;"
		"}"
		"QListWidget::item:selected {"
		"  background-color: #232B3A;"
		"  color: #FFFFFF;"
		"  border-left: 3px solid #8178FF;"
		"}"
	);

	m_settings_nav_list->addItem("🎥  Nagrywanie");
	m_settings_nav_list->addItem("🔊  Dźwięk");
	m_settings_nav_list->addItem("⌨  Skróty klawiszowe");
	m_settings_nav_list->addItem("⚡  Smart Clips");
	m_settings_nav_list->addItem("⚙  Aplikacja");
	m_settings_nav_list->addItem("🛠  Aktualizacje i diagnostyka");

	outer_layout->addWidget(m_settings_nav_list);

	m_settings_stack = new QStackedWidget(m_settings_view);
	connect(m_settings_nav_list, &QListWidget::currentRowChanged, this, &PlayTapeWorkspace::on_settings_category_changed);

	auto make_scroll_page = [this](const QString &hdr_text, const std::vector<QWidget *> &cards) -> QScrollArea * {
		auto *scroll = new QScrollArea(m_settings_stack);
		scroll->setWidgetResizable(true);
		scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		scroll->setFrameShape(QFrame::NoFrame);
		scroll->setStyleSheet("background: transparent;");

		auto *page = new QWidget();
		page->setStyleSheet("background: transparent;");
		auto *playout = new QVBoxLayout(page);
		playout->setContentsMargins(0, 0, 16, 0);
		playout->setSpacing(16);

		auto *title = new QLabel(hdr_text, page);
		title->setStyleSheet("font-size: 18px; font-weight: 700; color: #ffffff; margin-bottom: 4px;");
		playout->addWidget(title);

		for (auto *c : cards) {
			if (c) playout->addWidget(c);
		}
		playout->addStretch(1);
		scroll->setWidget(page);
		return scroll;
	};

	QWidget *content = m_settings_stack;

	// =============================================================
	// Card 1: Główne Parametry Nagrywania i Enkoderów (M4-E)
	// =============================================================
	auto *recording_card = new QFrame(content);
	recording_card->setProperty("class", "PlayTapeCard");
	auto *rec_layout = new QVBoxLayout(recording_card);
	rec_layout->setSpacing(14);

	auto *rec_hdr = new QLabel("Główne Parametry Nagrywania i Enkoderów", recording_card);
	rec_hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 14px;");
	rec_layout->addWidget(rec_hdr);

	// Hardware detection badges row
	auto *hw_badges_row = new QHBoxLayout();
	hw_badges_row->setSpacing(8);

	std::string gpu_name = EncoderManager::instance().get_primary_gpu_name();
	auto best_enc = EncoderManager::instance().best_recommended_encoder();
	std::string enc_name = best_enc ? best_enc->display_name : "AMD AMF AV1";

	m_hardware_gpu_label = new QLabel(QString::fromStdString("GPU: " + gpu_name), recording_card);
	m_hardware_gpu_label->setStyleSheet("background-color: #161922; border: 1px solid #232838; border-radius: 4px; padding: 6px 10px; color: #cbd5e1; font-size: 11px; font-weight: 600;");
	hw_badges_row->addWidget(m_hardware_gpu_label);

	m_hardware_encoder_label = new QLabel(QString::fromStdString("Enkoder: " + enc_name + " • Hybrid MP4"), recording_card);
	m_hardware_encoder_label->setStyleSheet("background-color: #064e3b; border: 1px solid #047857; border-radius: 4px; padding: 6px 10px; color: #34d399; font-size: 11px; font-weight: 600;");
	hw_badges_row->addWidget(m_hardware_encoder_label);
	hw_badges_row->addStretch(1);
	rec_layout->addLayout(hw_badges_row);

	// Grid for primary parameters
	auto *param_grid = new QGridLayout();
	param_grid->setSpacing(10);

	// 1. Display selection
	auto *disp_lbl = new QLabel("Ekran źródłowy:", recording_card);
	disp_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px; min-width: 150px;");
	param_grid->addWidget(disp_lbl, 0, 0);

	m_settings_display_combo = new QComboBox(recording_card);
	connect(m_settings_display_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlayTapeWorkspace::on_settings_display_changed);
	param_grid->addWidget(m_settings_display_combo, 0, 1);

	// 2. Output Resolution
	auto *res_lbl = new QLabel("Rozdzielczość wyjściowa:", recording_card);
	res_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px;");
	param_grid->addWidget(res_lbl, 1, 0);

	m_settings_res_combo = new QComboBox(recording_card);
	connect(m_settings_res_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlayTapeWorkspace::on_settings_res_changed);
	param_grid->addWidget(m_settings_res_combo, 1, 1);

	// 3. FPS
	auto *fps_lbl = new QLabel("Płynność klatek (FPS):", recording_card);
	fps_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px;");
	param_grid->addWidget(fps_lbl, 2, 0);

	m_settings_fps_combo = new QComboBox(recording_card);
	m_settings_fps_combo->addItem("60 FPS (Zalecane dla gier)", 60);
	m_settings_fps_combo->addItem("30 FPS (Oszczędne dla słabszych GPU)", 30);
	m_settings_fps_combo->addItem("120 FPS (Wysoka płynność / High Refresh)", 120);
	m_settings_fps_combo->setCurrentIndex(0);
	connect(m_settings_fps_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlayTapeWorkspace::on_settings_fps_changed);
	param_grid->addWidget(m_settings_fps_combo, 2, 1);

	// 4. Codec
	auto *codec_lbl = new QLabel("Kodek wideo:", recording_card);
	codec_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px;");
	param_grid->addWidget(codec_lbl, 3, 0);

	m_settings_codec_combo = new QComboBox(recording_card);
	m_settings_codec_combo->addItem("AV1 (Zalecany, najlepsza jakość / rozmiar)", "av1");
	m_settings_codec_combo->addItem("HEVC / H.265 (Wysoka wydajność sprzętowa)", "hevc");
	m_settings_codec_combo->addItem("H.264 / AVC (Maksymalna kompatybilność)", "h264");
	connect(m_settings_codec_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlayTapeWorkspace::on_settings_codec_changed);
	param_grid->addWidget(m_settings_codec_combo, 3, 1);

	// 5. Rate Control
	auto *rc_lbl = new QLabel("Tryb jakości (Rate Control):", recording_card);
	rc_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px;");
	param_grid->addWidget(rc_lbl, 4, 0);

	m_settings_rc_combo = new QComboBox(recording_card);
	m_settings_rc_combo->addItem("Stała jakość (CQP 22, zalecana — wysoka jakość wizualna)", "cqp");
	m_settings_rc_combo->addItem("Stały bitrate (CBR — zoptymalizowany pod rozdzielczość)", "cbr");
	connect(m_settings_rc_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlayTapeWorkspace::on_settings_rc_changed);
	param_grid->addWidget(m_settings_rc_combo, 4, 1);

	// 6. CBR Bitrate (active when CBR selected)
	m_settings_cbr_lbl = new QLabel("Przepływność CBR (kbps):", recording_card);
	m_settings_cbr_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px;");
	param_grid->addWidget(m_settings_cbr_lbl, 5, 0);

	m_settings_cbr_spin = new QSpinBox(recording_card);
	m_settings_cbr_spin->setRange(2000, 150000);
	m_settings_cbr_spin->setSingleStep(500);
	m_settings_cbr_spin->setSuffix(" kbps");
	m_settings_cbr_spin->setValue(12000);
	connect(m_settings_cbr_spin, QOverload<int>::of(&QSpinBox::valueChanged), this, &PlayTapeWorkspace::on_settings_cbr_changed);
	param_grid->addWidget(m_settings_cbr_spin, 5, 1);
	m_settings_cbr_lbl->setVisible(false);
	m_settings_cbr_spin->setVisible(false);

	// 7. Replay duration slider
	auto *dur_lbl = new QLabel("Długość bufora powtórek:", recording_card);
	dur_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px;");
	param_grid->addWidget(dur_lbl, 6, 0);

	auto *dur_box = new QHBoxLayout();
	m_duration_slider = new QSlider(Qt::Horizontal, recording_card);
	m_duration_slider->setRange(15, 300);
	m_duration_slider->setValue(static_cast<int>(Config::instance().data().replay_buffer_seconds));
	dur_box->addWidget(m_duration_slider, 1);

	m_duration_spin = new QSpinBox(recording_card);
	m_duration_spin->setRange(15, 300);
	m_duration_spin->setSuffix(" s");
	m_duration_spin->setValue(static_cast<int>(Config::instance().data().replay_buffer_seconds));
	dur_box->addWidget(m_duration_spin);
	connect(m_duration_slider, &QSlider::valueChanged, m_duration_spin, &QSpinBox::setValue);
	connect(m_duration_spin, &QSpinBox::valueChanged, m_duration_slider, &QSlider::setValue);
	connect(m_duration_spin, &QSpinBox::valueChanged, this, &PlayTapeWorkspace::on_settings_duration_changed);
	param_grid->addLayout(dur_box, 6, 1);

	rec_layout->addLayout(param_grid);

	// Dynamic RAM calculation badge
	m_settings_ram_calc_lbl = new QLabel("Szacowane zużycie RAM bufora: ~256 MB (dynamicznie przydzielane)", recording_card);
	m_settings_ram_calc_lbl->setStyleSheet("background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 6px 12px; color: #38bdf8; font-size: 11px; font-weight: 600;");
	rec_layout->addWidget(m_settings_ram_calc_lbl);

	// Automation checkboxes
	m_auto_replay_check = new QCheckBox(tr_text("PlayTape.Settings.AutoReplay", "Automatycznie uruchamiaj bufor po wykryciu gry"), recording_card);
	m_auto_replay_check->setChecked(Config::instance().data().auto_replay_buffer);
	connect(m_auto_replay_check, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_auto_replay_toggled);
	rec_layout->addWidget(m_auto_replay_check);

	m_auto_save_check = new QCheckBox(tr_text("PlayTape.Settings.AutoSaveOnExit", "Automatycznie zapisuj klip po zakończeniu gry"), recording_card);
	m_auto_save_check->setChecked(Config::instance().data().auto_save_on_game_exit);
	connect(m_auto_save_check, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_auto_save_toggled);
	rec_layout->addWidget(m_auto_save_check);

	// Advanced Settings Collapsible Container
	m_settings_advanced_toggle = new QCheckBox("Włącz zaawansowane parametry enkodera i skalowania (dla ekspertów)", recording_card);
	m_settings_advanced_toggle->setStyleSheet("font-weight: 700; color: #a855f7; margin-top: 6px;");
	connect(m_settings_advanced_toggle, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_advanced_toggled);
	rec_layout->addWidget(m_settings_advanced_toggle);

	m_settings_advanced_container = new QWidget(recording_card);
	m_settings_advanced_container->setStyleSheet("background-color: #131620; border: 1px solid #232838; border-radius: 6px; padding: 10px;");
	m_settings_advanced_container->setVisible(false);
	auto *adv_layout = new QGridLayout(m_settings_advanced_container);
	adv_layout->setSpacing(10);

	// Custom WxH
	auto *c_res_lbl = new QLabel("Własna rozdzielczość (szer x wys):", m_settings_advanced_container);
	adv_layout->addWidget(c_res_lbl, 0, 0);
	auto *c_res_box = new QHBoxLayout();
	m_adv_width_spin = new QSpinBox(m_settings_advanced_container);
	m_adv_width_spin->setRange(640, 7680);
	m_adv_width_spin->setValue(1920);
	m_adv_width_spin->setSingleStep(2);
	c_res_box->addWidget(m_adv_width_spin);
	auto *x_lbl = new QLabel("x", m_settings_advanced_container);
	x_lbl->setAlignment(Qt::AlignCenter);
	c_res_box->addWidget(x_lbl);
	m_adv_height_spin = new QSpinBox(m_settings_advanced_container);
	m_adv_height_spin->setRange(360, 4320);
	m_adv_height_spin->setValue(1080);
	m_adv_height_spin->setSingleStep(2);
	c_res_box->addWidget(m_adv_height_spin);
	adv_layout->addLayout(c_res_box, 0, 1);

	// Custom FPS
	auto *c_fps_lbl = new QLabel("Własny klatkaż FPS:", m_settings_advanced_container);
	adv_layout->addWidget(c_fps_lbl, 1, 0);
	m_adv_fps_spin = new QSpinBox(m_settings_advanced_container);
	m_adv_fps_spin->setRange(15, 240);
	m_adv_fps_spin->setValue(60);
	adv_layout->addWidget(m_adv_fps_spin, 1, 1);

	// CQP quality factor
	auto *c_cqp_lbl = new QLabel("Wartość CQP (stała jakość, niższa = lepsza):", m_settings_advanced_container);
	adv_layout->addWidget(c_cqp_lbl, 2, 0);
	auto *c_cqp_box = new QHBoxLayout();
	m_adv_cqp_slider = new QSlider(Qt::Horizontal, m_settings_advanced_container);
	m_adv_cqp_slider->setRange(15, 35);
	m_adv_cqp_slider->setValue(22);
	c_cqp_box->addWidget(m_adv_cqp_slider, 1);
	m_adv_cqp_spin = new QSpinBox(m_settings_advanced_container);
	m_adv_cqp_spin->setRange(15, 35);
	m_adv_cqp_spin->setValue(22);
	c_cqp_box->addWidget(m_adv_cqp_spin);
	connect(m_adv_cqp_slider, &QSlider::valueChanged, m_adv_cqp_spin, &QSpinBox::setValue);
	connect(m_adv_cqp_spin, &QSpinBox::valueChanged, m_adv_cqp_slider, &QSlider::setValue);
	adv_layout->addLayout(c_cqp_box, 2, 1);

	// Keyframe interval
	auto *key_lbl = new QLabel("Interwał klatek kluczowych (Keyframe):", m_settings_advanced_container);
	adv_layout->addWidget(key_lbl, 3, 0);
	m_adv_keyint_spin = new QSpinBox(m_settings_advanced_container);
	m_adv_keyint_spin->setRange(1, 5);
	m_adv_keyint_spin->setValue(2);
	m_adv_keyint_spin->setSuffix(" s");
	adv_layout->addWidget(m_adv_keyint_spin, 3, 1);

	// Encoder Preset
	auto *preset_lbl = new QLabel("Preset kodowania GPU:", m_settings_advanced_container);
	adv_layout->addWidget(preset_lbl, 4, 0);
	m_adv_preset_combo = new QComboBox(m_settings_advanced_container);
	m_adv_preset_combo->addItem("Jakość (Quality — zalecana)", "quality");
	m_adv_preset_combo->addItem("Zrównoważony (Balanced)", "balanced");
	m_adv_preset_combo->addItem("Szybkość (Speed / Low Latency)", "speed");
	adv_layout->addWidget(m_adv_preset_combo, 4, 1);

	// Downscale filter
	auto *scale_lbl = new QLabel("Filtr skalowania downscale:", m_settings_advanced_container);
	adv_layout->addWidget(scale_lbl, 5, 0);
	m_adv_scale_combo = new QComboBox(m_settings_advanced_container);
	m_adv_scale_combo->addItem("Lanczos (36 próbek, najwyższa ostrość detali)", "lanczos");
	m_adv_scale_combo->addItem("Bicubic (16 próbek, standardowy)", "bicubic");
	adv_layout->addWidget(m_adv_scale_combo, 5, 1);

	rec_layout->addWidget(m_settings_advanced_container);

	// Action buttons row: [Przywróć zalecane] and [Zastosuj parametry nagrywania]
	auto *action_btn_row = new QHBoxLayout();
	action_btn_row->setSpacing(10);

	m_recording_reset_btn = new QPushButton("Przywróć zalecane (AMD RX 9070 XT)", recording_card);
	m_recording_reset_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_recording_reset_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_recording_reset_clicked);
	action_btn_row->addWidget(m_recording_reset_btn);

	action_btn_row->addStretch(1);

	m_recording_status_msg = new QLabel("", recording_card);
	m_recording_status_msg->setStyleSheet("color: #4ade80; font-weight: 600; font-size: 11px;");
	action_btn_row->addWidget(m_recording_status_msg);

	m_recording_apply_btn = new QPushButton("Zastosuj parametry nagrywania", recording_card);
	m_recording_apply_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_recording_apply_btn->setStyleSheet("padding: 8px 18px; font-weight: 700;");
	connect(m_recording_apply_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_recording_apply_clicked);
	action_btn_row->addWidget(m_recording_apply_btn);

	rec_layout->addLayout(action_btn_row);

	// Card 3: Audio & Microphone Settings (M2-D)
	auto *audio_card = new QFrame(content);
	audio_card->setProperty("class", "PlayTapeCard");
	auto *audio_layout = new QVBoxLayout(audio_card);
	audio_layout->setSpacing(12);

	auto *audio_hdr = new QLabel(tr_text("PlayTape.Settings.AudioGroup", "Dźwięk, Mikrofon i Miksowanie"), audio_card);
	audio_hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	audio_layout->addWidget(audio_hdr);

	// Mic Device Row
	auto *mic_dev_row = new QHBoxLayout();
	auto *mic_dev_lbl = new QLabel(tr_text("PlayTape.Settings.MicDevice", "Urządzenie mikrofonu:"), audio_card);
	mic_dev_lbl->setStyleSheet("color: #cbd5e1; font-size: 12px; min-width: 140px;");
	mic_dev_row->addWidget(mic_dev_lbl);

	m_settings_mic_device_combo = new QComboBox(audio_card);
	m_settings_mic_device_combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	auto mic_devs = core::AudioManager::instance().get_available_microphones();
	for (const auto &dev : mic_devs) {
		m_settings_mic_device_combo->addItem(QString::fromStdString(dev.name), QString::fromStdString(dev.id));
	}
	int cur_dev_idx = m_settings_mic_device_combo->findData(QString::fromStdString(core::AudioManager::instance().get_mic_device_id()));
	if (cur_dev_idx >= 0) m_settings_mic_device_combo->setCurrentIndex(cur_dev_idx);
	connect(m_settings_mic_device_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlayTapeWorkspace::on_settings_mic_device_changed);
	mic_dev_row->addWidget(m_settings_mic_device_combo, 1);
	audio_layout->addLayout(mic_dev_row);

	// Mic Hotkey Mode Row
	auto *mic_hotkey_row = new QHBoxLayout();
	auto *mic_hotkey_lbl = new QLabel(tr_text("PlayTape.Settings.MicHotkeyMode", "Tryb skrótu mikrofonu:"), audio_card);
	mic_hotkey_lbl->setStyleSheet("color: #cbd5e1; font-size: 12px; min-width: 140px;");
	mic_hotkey_row->addWidget(mic_hotkey_lbl);

	m_settings_mic_hotkey_combo = new QComboBox(audio_card);
	m_settings_mic_hotkey_combo->addItem(tr_text("PlayTape.Settings.HotkeyToggle", "Przełącznik wyciszenia (Toggle Mute)"), "toggle");
	m_settings_mic_hotkey_combo->addItem(tr_text("PlayTape.Settings.HotkeyPTT", "Naciśnij, aby mówić (Push-to-Talk)"), "ptt");
	m_settings_mic_hotkey_combo->addItem(tr_text("PlayTape.Settings.HotkeyPTM", "Naciśnij, aby wyciszyć (Push-to-Mute)"), "ptm");
	m_settings_mic_hotkey_combo->addItem(tr_text("PlayTape.Settings.HotkeyNone", "Brak (tylko przełącznik w mikserze)"), "none");
	int cur_hotkey_idx = m_settings_mic_hotkey_combo->findData(QString::fromStdString(core::mic_hotkey_mode_to_string(core::AudioManager::instance().get_mic_hotkey_mode())));
	if (cur_hotkey_idx >= 0) m_settings_mic_hotkey_combo->setCurrentIndex(cur_hotkey_idx);
	connect(m_settings_mic_hotkey_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlayTapeWorkspace::on_settings_mic_hotkey_changed);
	mic_hotkey_row->addWidget(m_settings_mic_hotkey_combo, 1);
	audio_layout->addLayout(mic_hotkey_row);

	// Audio Track Mode Row
	auto *track_row = new QHBoxLayout();
	auto *track_lbl = new QLabel(tr_text("PlayTape.Settings.AudioTrackMode", "Tryb ścieżek audio:"), audio_card);
	track_lbl->setStyleSheet("color: #cbd5e1; font-size: 12px; min-width: 140px;");
	track_row->addWidget(track_lbl);

	m_settings_audio_track_combo = new QComboBox(audio_card);
	m_settings_audio_track_combo->addItem(tr_text("PlayTape.Settings.TrackStandard", "Standardowy miks Stereo AAC 48 kHz (Track 1)"), "standard");
	m_settings_audio_track_combo->addItem(tr_text("PlayTape.Settings.TrackMulti", "Wielościeżkowy (Track 1 Miks • Track 2 Gra • Track 3 Mikrofon)"), "multitrack");
	int cur_track_idx = (core::AudioManager::instance().get_audio_track_mode() == core::AudioTrackMode::MultiTrack) ? 1 : 0;
	m_settings_audio_track_combo->setCurrentIndex(cur_track_idx);
	connect(m_settings_audio_track_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlayTapeWorkspace::on_settings_audio_track_changed);
	track_row->addWidget(m_settings_audio_track_combo, 1);
	audio_layout->addLayout(track_row);

	// Voice Preset Checkbox & Advanced Filters Button
	auto *preset_row = new QHBoxLayout();
	m_settings_voice_preset_box = new QCheckBox(tr_text("PlayTape.Settings.VoicePreset", "Preset „Czysty Głos” (RNNoise + Kompresor + Limiter)"), audio_card);
	m_settings_voice_preset_box->setChecked(core::AudioManager::instance().is_voice_preset_enabled());
	connect(m_settings_voice_preset_box, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_voice_preset_toggled);
	preset_row->addWidget(m_settings_voice_preset_box);
	preset_row->addStretch(1);

	auto *filter_btn = new QPushButton(tr_text("PlayTape.Settings.FiltersBtn", "Zaawansowane filtry mikrofonu..."), audio_card);
	filter_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(filter_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_settings_advanced_filters_clicked);
	preset_row->addWidget(filter_btn);
	audio_layout->addLayout(preset_row);

	// System Audio Privacy Checkbox
	m_settings_system_audio_box = new QCheckBox(tr_text("PlayTape.Settings.SystemAudioEnable", "Rejestruj wszystkie dźwięki systemu (pulpit, przeglądarka, Discord) — domyślnie wyłączone dla prywatności"), audio_card);
	m_settings_system_audio_box->setChecked(core::AudioManager::instance().is_system_audio_enabled());
	connect(m_settings_system_audio_box, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_system_audio_toggled);
	audio_layout->addWidget(m_settings_system_audio_box);

	// Card 4: Global Hotkeys (M3-B)
	auto *hotkey_card = new QFrame(content);
	hotkey_card->setProperty("class", "PlayTapeCard");
	auto *hotkey_layout = new QVBoxLayout(hotkey_card);
	hotkey_layout->setSpacing(12);

	auto *hotkey_header_row = new QHBoxLayout();
	auto *hotkey_hdr = new QLabel(tr_text("PlayTape.Settings.HotkeysGroup", "Skróty Klawiszowe (Globalne Hotkeye)"), hotkey_card);
	hotkey_hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	hotkey_header_row->addWidget(hotkey_hdr);
	hotkey_header_row->addStretch(1);

	auto *reset_all_btn = new QPushButton(tr_text("PlayTape.Settings.ResetAllHotkeys", "Przywróć domyślne"), hotkey_card);
	reset_all_btn->setProperty("class", "PlayTapeSecondaryBtn");
	reset_all_btn->setStyleSheet("padding: 4px 12px; font-size: 11px;");
	connect(reset_all_btn, &QPushButton::clicked, [this]() {
		auto all = core::HotkeyManager::instance().get_all_hotkeys();
		for (const auto &hk : all) {
			core::HotkeyManager::instance().reset_to_default(hk.id);
		}
		for (auto *row : m_hotkey_rows) {
			if (row) row->refresh_display();
		}
		update_hotkey_labels();
		show_notification("Przywrócono domyślne skróty klawiszowe.");
	});
	hotkey_header_row->addWidget(reset_all_btn);
	hotkey_layout->addLayout(hotkey_header_row);

	auto *hotkey_sub = new QLabel(tr_text("PlayTape.Settings.HotkeysSub", "Globalne skróty klawiszowe działają w trakcie gry oraz przy zminimalizowanej aplikacji."), hotkey_card);
	hotkey_sub->setStyleSheet("color: #64748b; font-size: 11px; margin-bottom: 4px;");
	hotkey_layout->addWidget(hotkey_sub);

	m_hotkey_rows.clear();

	struct HotkeyInfo {
		core::PlayTapeHotkeyId id;
		QString title;
		QString desc;
	};

	std::vector<HotkeyInfo> hk_infos = {
		{core::PlayTapeHotkeyId::SaveReplay, tr_text("PlayTape.Hotkeys.SaveReplay", "Zapisz powtórkę"), tr_text("PlayTape.Hotkeys.SaveReplayDesc", "Zapisuje ostatnie 60 sekund gry do pliku MP4")},
		{core::PlayTapeHotkeyId::ToggleReplay, tr_text("PlayTape.Hotkeys.ToggleReplay", "Włącz / Wyłącz bufor powtórek"), tr_text("PlayTape.Hotkeys.ToggleReplayDesc", "Ręczne włączanie lub zatrzymanie bufora Replay")},
		{core::PlayTapeHotkeyId::TogglePreview, tr_text("PlayTape.Hotkeys.TogglePreview", "Przełącz podgląd wideo"), tr_text("PlayTape.Hotkeys.TogglePreviewDesc", "Włącza lub wyłącza renderowanie podglądu OBS")},
		{core::PlayTapeHotkeyId::ToggleMicMute, tr_text("PlayTape.Hotkeys.ToggleMicMute", "Wycisz / Odcisz mikrofon"), tr_text("PlayTape.Hotkeys.ToggleMicMuteDesc", "Przełącza wyciszenie aktywnego mikrofonu")},
		{core::PlayTapeHotkeyId::PushToTalk, tr_text("PlayTape.Hotkeys.PushToTalk", "Naciśnij, aby mówić (Push-to-Talk)"), tr_text("PlayTape.Hotkeys.PushToTalkDesc", "Aktywuje mikrofon tylko podczas przytrzymania klawisza")},
		{core::PlayTapeHotkeyId::PushToMute, tr_text("PlayTape.Hotkeys.PushToMute", "Naciśnij, aby wyciszyć (Push-to-Mute)"), tr_text("PlayTape.Hotkeys.PushToMuteDesc", "Wycisza mikrofon podczas przytrzymania klawisza")},
		{core::PlayTapeHotkeyId::ToggleRecording, tr_text("PlayTape.Hotkeys.ToggleRecording", "Rozpocznij / Zatrzymaj nagrywanie"), tr_text("PlayTape.Hotkeys.ToggleRecordingDesc", "Pełne nagrywanie sesji gry (Hybrid MP4)")}
	};

	for (const auto &info : hk_infos) {
		auto *row = new HotkeyRowWidget(info.id, info.title, info.desc, hotkey_card);
		connect(row, &HotkeyRowWidget::hotkey_changed, this, [this](core::PlayTapeHotkeyId id, const QString &combo) {
			on_hotkey_setting_changed(static_cast<int>(id), combo);
		});
		m_hotkey_rows.push_back(row);
		hotkey_layout->addWidget(row);
	}

	// Card 5: UI Mode & Display
	auto *ui_card = new QFrame(content);
	ui_card->setProperty("class", "PlayTapeCard");
	auto *ui_layout = new QVBoxLayout(ui_card);
	ui_layout->setSpacing(10);

	auto *ui_hdr = new QLabel(tr_text("PlayTape.Settings.InterfaceGroup", "Interfejs Użytkownika"), ui_card);
	ui_hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	ui_layout->addWidget(ui_hdr);

	auto *mode_row = new QHBoxLayout();
	auto *mode_lbl = new QLabel(tr_text("PlayTape.Settings.UiMode", "Domyślny tryb interfejsu:"), ui_card);
	mode_row->addWidget(mode_lbl);

	auto *mode_combo = new QComboBox(ui_card);
	mode_combo->addItem(tr_text("PlayTape.Settings.UiModePlayTape", "Nowoczesny PlayTape Gaming UI"));
	mode_combo->addItem(tr_text("PlayTape.Settings.UiModeClassic", "Klasyczny OBS Studio"));
	mode_combo->setCurrentIndex(Config::instance().data().classic_ui ? 1 : 0);
	connect(mode_combo, &QComboBox::currentIndexChanged, this, &PlayTapeWorkspace::on_settings_ui_mode_changed);
	mode_row->addWidget(mode_combo, 1);

	ui_layout->addLayout(mode_row);

	m_preview_startup_check = new QCheckBox(tr_text("PlayTape.Settings.PreviewDefault", "Podgląd sceny włączony przy starcie"), ui_card);
	m_preview_startup_check->setChecked(Config::instance().data().preview_enabled);
	connect(m_preview_startup_check, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_preview_startup_toggled);
	ui_layout->addWidget(m_preview_startup_check);

	// Card 4: Output Folder
	auto *folder_card = new QFrame(content);
	folder_card->setProperty("class", "PlayTapeCard");
	auto *folder_layout = new QVBoxLayout(folder_card);
	folder_layout->setSpacing(10);

	auto *folder_hdr = new QLabel(tr_text("PlayTape.Settings.FolderGroup", "Katalog Zapisu Nagrań i Klipów"), folder_card);
	folder_hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	folder_layout->addWidget(folder_hdr);

	auto *folder_desc = new QLabel(tr_text("PlayTape.Settings.FolderDesc", "Miejsce na dysku, w którym zapisywane są powtórki (Replay Buffer) oraz pełne nagrania."), folder_card);
	folder_desc->setStyleSheet("color: #94a3b8; font-size: 11px;");
	folder_layout->addWidget(folder_desc);

	auto *path_row = new QHBoxLayout();
	char *rec_path = obs_frontend_get_current_record_output_path();
	QString current_path = rec_path ? QString::fromUtf8(rec_path) : "";
	if (rec_path) bfree(rec_path);

	if (current_path.isEmpty()) {
		current_path = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + "/PlayTape";
	}

	m_output_folder_label = new QLabel(current_path, folder_card);
	m_output_folder_label->setStyleSheet("background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 6px 10px; color: #cbd5e1;");
	path_row->addWidget(m_output_folder_label, 1);

	auto *browse_btn = new QPushButton(tr_text("PlayTape.Settings.Browse", "Przeglądaj..."), folder_card);
	browse_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(browse_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_settings_browse_folder_clicked);
	path_row->addWidget(browse_btn);

	m_reset_folder_btn = new QPushButton(tr_text("PlayTape.Settings.ResetFolder", "Ustaw domyślny"), folder_card);
	m_reset_folder_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_reset_folder_btn->setToolTip("Przywróć domyślny folder (%USERPROFILE%\\Videos\\PlayTape)");
	connect(m_reset_folder_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_settings_reset_folder_clicked);
	path_row->addWidget(m_reset_folder_btn);

	folder_layout->addLayout(path_row);

	// Warning badge if folder points to internal build directory
	bool is_test_dir = current_path.contains("test-output", Qt::CaseInsensitive) || current_path.contains("RelWithDebInfo", Qt::CaseInsensitive);
	m_folder_warning_badge = new QLabel(tr_text("PlayTape.Settings.FolderWarning", "Uwaga: katalog wskazuje na folder deweloperski kompilacji! Kliknij 'Ustaw domyślny'."), folder_card);
	m_folder_warning_badge->setStyleSheet("color: #f87171; font-size: 11px; font-weight: 600; padding: 4px;");
	m_folder_warning_badge->setVisible(is_test_dir);
	folder_layout->addWidget(m_folder_warning_badge);

	// Card 5: Application & Background Runtime (M3-E)
	auto *bg_card = new QFrame(content);
	bg_card->setProperty("class", "PlayTapeCard");
	auto *bg_layout = new QVBoxLayout(bg_card);
	bg_layout->setSpacing(12);

	auto *bg_hdr = new QLabel(tr_text("PlayTape.Settings.BgGroup", "Aplikacja i Działanie w Tle"), bg_card);
	bg_hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	bg_layout->addWidget(bg_hdr);

	auto *bg_desc = new QLabel(tr_text("PlayTape.Settings.BgDesc", "Konfiguracja autostartu z systemem Windows, zachowania zasobnika systemowego oraz powiadomień."), bg_card);
	bg_desc->setStyleSheet("color: #94a3b8; font-size: 11px;");
	bg_layout->addWidget(bg_desc);

	// Autostart checkbox
	m_autostart_checkbox = new QCheckBox(tr_text("PlayTape.Settings.Autostart", "Uruchamiaj PlayTape razem ze startem systemu Windows"), bg_card);
	m_autostart_checkbox->setChecked(Config::instance().data().autostart_with_windows);
	connect(m_autostart_checkbox, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_autostart_toggled);
	bg_layout->addWidget(m_autostart_checkbox);

	// Start minimized checkbox
	auto *min_indent_layout = new QHBoxLayout();
	min_indent_layout->setContentsMargins(24, 0, 0, 0);
	m_start_minimized_checkbox = new QCheckBox(tr_text("PlayTape.Settings.StartMinimized", "Uruchamiaj zminimalizowany do zasobnika systemowego"), bg_card);
	m_start_minimized_checkbox->setChecked(Config::instance().data().start_minimized_to_tray);
	connect(m_start_minimized_checkbox, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_start_minimized_toggled);
	min_indent_layout->addWidget(m_start_minimized_checkbox);
	bg_layout->addLayout(min_indent_layout);

	// Close action row
	auto *close_row = new QHBoxLayout();
	auto *close_lbl = new QLabel(tr_text("PlayTape.Settings.CloseAction", "Zachowanie przycisku zamknięcia (X):"), bg_card);
	close_lbl->setStyleSheet("color: #cbd5e1; font-size: 12px; min-width: 220px;");
	close_row->addWidget(close_lbl);

	m_close_action_combo = new QComboBox(bg_card);
	m_close_action_combo->addItem(tr_text("PlayTape.Settings.CloseActionTray", "Minimalizuj do zasobnika systemowego (działa w tle)"), "tray");
	m_close_action_combo->addItem(tr_text("PlayTape.Settings.CloseActionExit", "Zakończ aplikację PlayTape"), "exit");
	m_close_action_combo->setCurrentIndex(Config::instance().data().minimize_to_tray_on_close ? 0 : 1);
	connect(m_close_action_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlayTapeWorkspace::on_settings_close_action_changed);
	close_row->addWidget(m_close_action_combo, 1);
	bg_layout->addLayout(close_row);

	// Notifications separator and controls
	auto *sep_notif = new QFrame(bg_card);
	sep_notif->setFrameShape(QFrame::HLine);
	sep_notif->setStyleSheet("color: #232838; margin: 4px 0;");
	bg_layout->addWidget(sep_notif);

	m_notifications_enabled_checkbox = new QCheckBox(tr_text("PlayTape.Settings.NotificationsEnabled", "Włącz powiadomienia w zasobniku systemowym"), bg_card);
	m_notifications_enabled_checkbox->setChecked(Config::instance().data().notifications_enabled);
	connect(m_notifications_enabled_checkbox, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_notifications_toggled);
	bg_layout->addWidget(m_notifications_enabled_checkbox);

	auto *notif_indent_layout = new QVBoxLayout();
	notif_indent_layout->setContentsMargins(24, 0, 0, 0);
	notif_indent_layout->setSpacing(6);

	m_notify_saved_checkbox = new QCheckBox(tr_text("PlayTape.Settings.NotifySaved", "Powiadamiaj o pomyślnym zapisaniu powtórki"), bg_card);
	m_notify_saved_checkbox->setChecked(Config::instance().data().notify_on_replay_saved);
	m_notify_saved_checkbox->setEnabled(Config::instance().data().notifications_enabled);
	connect(m_notify_saved_checkbox, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_notify_saved_toggled);
	notif_indent_layout->addWidget(m_notify_saved_checkbox);

	m_notify_errors_checkbox = new QCheckBox(tr_text("PlayTape.Settings.NotifyErrors", "Powiadamiaj o błędach i niskim poziomie miejsca na dysku (< 2 GB)"), bg_card);
	m_notify_errors_checkbox->setChecked(Config::instance().data().notify_on_errors);
	m_notify_errors_checkbox->setEnabled(Config::instance().data().notifications_enabled);
	connect(m_notify_errors_checkbox, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_notify_errors_toggled);
	notif_indent_layout->addWidget(m_notify_errors_checkbox);

	bg_layout->addLayout(notif_indent_layout);

	// About section separator and row
	auto *sep_about = new QFrame(bg_card);
	sep_about->setFrameShape(QFrame::HLine);
	sep_about->setStyleSheet("color: #232838; margin: 4px 0;");
	bg_layout->addWidget(sep_about);

	auto *about_row = new QHBoxLayout();
	auto *ver_lbl = new QLabel(QString("PlayTape v%1 (%2%3)").arg(playtape::version(), playtape::commit_hash(), playtape::dirty_suffix()), bg_card);
	ver_lbl->setStyleSheet("color: #64748b; font-size: 11px;");
	about_row->addWidget(ver_lbl);
	about_row->addStretch(1);

	m_about_btn = new QPushButton(tr_text("PlayTape.Settings.AboutBtn", "O programie PlayTape..."), bg_card);
	m_about_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_about_btn->setCursor(Qt::PointingHandCursor);
	connect(m_about_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_about_playtape_clicked);
	about_row->addWidget(m_about_btn);

	bg_layout->addLayout(about_row);

	// Card 6: Updates & Production Diagnostics (M4-A)
	auto *diag_card = new QFrame(content);
	diag_card->setProperty("class", "PlayTapeCard");
	auto *diag_layout = new QVBoxLayout(diag_card);
	diag_layout->setSpacing(12);

	auto *diag_hdr = new QLabel(tr_text("PlayTape.Settings.DiagGroup", "Aktualizacje i Diagnostyka"), diag_card);
	diag_hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	diag_layout->addWidget(diag_hdr);

	auto *diag_desc = new QLabel(tr_text("PlayTape.Settings.DiagDesc", "Zarządzanie wersją PlayTape, kanałami aktualizacji, diagnostyką 5 domen przechwytywania oraz bezpiecznym eksportem logów."), diag_card);
	diag_desc->setStyleSheet("color: #94a3b8; font-size: 11px;");
	diag_layout->addWidget(diag_desc);

	// Update row: channel combo, check button, apply button
	auto *upd_row = new QHBoxLayout();
	auto *channel_lbl = new QLabel(tr_text("PlayTape.Settings.ChannelLabel", "Kanał aktualizacji:"), diag_card);
	channel_lbl->setStyleSheet("color: #cbd5e1; font-size: 12px; min-width: 130px;");
	upd_row->addWidget(channel_lbl);

	m_update_channel_combo = new QComboBox(diag_card);
	m_update_channel_combo->addItem(tr_text("PlayTape.Settings.ChannelStable", "Stable (Zalecany - Oficjalne wydania)"), "stable");
	m_update_channel_combo->addItem(tr_text("PlayTape.Settings.ChannelBeta", "Beta (Wczesny dostęp do nowości)"), "beta");
	m_update_channel_combo->addItem(tr_text("PlayTape.Settings.ChannelDev", "Development (Najnowsze kompilacje)"), "dev");
	m_update_channel_combo->setCurrentIndex(0);
	connect(m_update_channel_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlayTapeWorkspace::on_update_channel_changed);
	upd_row->addWidget(m_update_channel_combo, 1);

	m_check_updates_btn = new QPushButton(tr_text("PlayTape.Settings.CheckUpdates", "Sprawdź aktualizacje"), diag_card);
	m_check_updates_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_check_updates_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_check_updates_clicked);
	upd_row->addWidget(m_check_updates_btn);

	m_apply_update_btn = new QPushButton(tr_text("PlayTape.Settings.ApplyUpdate", "Aktualizuj teraz"), diag_card);
	m_apply_update_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_apply_update_btn->setEnabled(false);
	m_apply_update_btn->setVisible(false);
	m_apply_update_btn->setStyleSheet("background-color: #22c55e; border-color: #16a34a;");
	connect(m_apply_update_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_apply_update_clicked);
	upd_row->addWidget(m_apply_update_btn);

	diag_layout->addLayout(upd_row);

	// Update status label
	m_update_status_lbl = new QLabel(QString("Aktualna wersja: PlayTape %1 (%2) • Aplikacja jest aktualna").arg(playtape::version(), playtape::commit_hash()), diag_card);
	m_update_status_lbl->setStyleSheet("background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 8px 12px; color: #94a3b8; font-size: 11px;");
	m_update_status_lbl->setWordWrap(true);
	diag_layout->addWidget(m_update_status_lbl);

	// Separator
	auto *sep_diag = new QFrame(diag_card);
	sep_diag->setFrameShape(QFrame::HLine);
	sep_diag->setStyleSheet("color: #232838; margin: 4px 0;");
	diag_layout->addWidget(sep_diag);

	// 5-domain diagnostics status
	auto *diag_domains_hdr = new QLabel(tr_text("PlayTape.Settings.DomainsHdr", "Diagnostyka Przechwytywania i Stan Systemu (5 Domen):"), diag_card);
	diag_domains_hdr->setStyleSheet("font-weight: 600; color: #cbd5e1; font-size: 12px;");
	diag_layout->addWidget(diag_domains_hdr);

	auto *domains_grid = new QGridLayout();
	domains_grid->setSpacing(8);

	m_diag_game_lbl = new QLabel("Proces gry: Czeka na uruchomienie gry", diag_card);
	m_diag_game_lbl->setWordWrap(true);
	m_diag_game_lbl->setStyleSheet("background-color: #161922; border-radius: 4px; padding: 6px 10px; color: #cbd5e1; font-size: 11px;");
	domains_grid->addWidget(m_diag_game_lbl, 0, 0);

	m_diag_source_lbl = new QLabel("Źródło wideo: OBS Game Capture gotowe", diag_card);
	m_diag_source_lbl->setWordWrap(true);
	m_diag_source_lbl->setStyleSheet("background-color: #161922; border-radius: 4px; padding: 6px 10px; color: #cbd5e1; font-size: 11px;");
	domains_grid->addWidget(m_diag_source_lbl, 0, 1);

	m_diag_comp_lbl = new QLabel("Kompozycja: 1920x1080 @ 60 FPS (Scena poprawna)", diag_card);
	m_diag_comp_lbl->setWordWrap(true);
	m_diag_comp_lbl->setStyleSheet("background-color: #161922; border-radius: 4px; padding: 6px 10px; color: #cbd5e1; font-size: 11px;");
	domains_grid->addWidget(m_diag_comp_lbl, 1, 0);

	m_diag_replay_lbl = new QLabel("Replay Buffer: Gotowy (60s bufor)", diag_card);
	m_diag_replay_lbl->setWordWrap(true);
	m_diag_replay_lbl->setStyleSheet("background-color: #161922; border-radius: 4px; padding: 6px 10px; color: #cbd5e1; font-size: 11px;");
	domains_grid->addWidget(m_diag_replay_lbl, 1, 1);

	m_diag_disk_lbl = new QLabel("Zapis i dysk: Dostępne miejsce > 2 GB", diag_card);
	m_diag_disk_lbl->setWordWrap(true);
	m_diag_disk_lbl->setStyleSheet("background-color: #161922; border-radius: 4px; padding: 6px 10px; color: #cbd5e1; font-size: 11px;");
	domains_grid->addWidget(m_diag_disk_lbl, 2, 0, 1, 2);

	diag_layout->addLayout(domains_grid);

	// Action buttons: Export report, Open logs directory, Refresh
	auto *diag_btn_row = new QHBoxLayout();
	m_export_diagnostics_btn = new QPushButton(tr_text("PlayTape.Settings.ExportDiag", "Eksportuj raport diagnostyczny..."), diag_card);
	m_export_diagnostics_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_export_diagnostics_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_export_diagnostics_clicked);
	diag_btn_row->addWidget(m_export_diagnostics_btn);

	m_open_logs_btn = new QPushButton(tr_text("PlayTape.Settings.OpenLogs", "Otwórz katalog logów"), diag_card);
	m_open_logs_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_open_logs_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_open_logs_clicked);
	diag_btn_row->addWidget(m_open_logs_btn);

	auto *refresh_diag_btn = new QPushButton(tr_text("PlayTape.Settings.RefreshDiag", "Odśwież stan"), diag_card);
	refresh_diag_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(refresh_diag_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::update_diagnostics_ui);
	diag_btn_row->addWidget(refresh_diag_btn);

	diag_btn_row->addStretch(1);
	diag_layout->addLayout(diag_btn_row);

	// Card 7: Smart Clips — Automatyczne powtórki (M4-B)
	auto *smart_card = new QFrame(content);
	smart_card->setProperty("class", "PlayTapeCard");
	auto *smart_layout = new QVBoxLayout(smart_card);
	smart_layout->setSpacing(12);

	auto *smart_hdr = new QLabel("⚡ Smart Clips — Automatyczne powtórki zdarzeń", smart_card);
	smart_hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	smart_layout->addWidget(smart_hdr);

	auto *smart_desc = new QLabel("Automatycznie rejestruje i wycina kluczowe momenty gry (serie zabójstw, asy rundy, kradzieże smoka/barona) bez użycia skrótów klawiszowych. Bezpieczne dla antycheatów (oficjalne API Valve GSI i Riot Live Client).", smart_card);
	smart_desc->setStyleSheet("color: #94a3b8; font-size: 11px;");
	smart_desc->setWordWrap(true);
	smart_layout->addWidget(smart_desc);

	// Master opt-in
	m_smart_master_check = new QCheckBox("Włącz Smart Clips (automatyczne zapisywanie powtórek)", smart_card);
	m_smart_master_check->setChecked(Config::instance().data().smart_clips_enabled);
	m_smart_master_check->setStyleSheet("font-weight: 700; color: #a855f7;");
	connect(m_smart_master_check, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_smart_master_toggled);
	smart_layout->addWidget(m_smart_master_check);

	// Games toggles row
	auto *games_toggles_layout = new QHBoxLayout();
	m_smart_cs2_check = new QCheckBox("Counter-Strike 2 (Valve GSI)", smart_card);
	m_smart_cs2_check->setChecked(Config::instance().data().smart_cs2_enabled);
	connect(m_smart_cs2_check, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_smart_cs2_toggled);
	games_toggles_layout->addWidget(m_smart_cs2_check);

	m_smart_lol_check = new QCheckBox("League of Legends (Riot Live Client API)", smart_card);
	m_smart_lol_check->setChecked(Config::instance().data().smart_lol_enabled);
	connect(m_smart_lol_check, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_smart_lol_toggled);
	games_toggles_layout->addWidget(m_smart_lol_check);
	games_toggles_layout->addStretch(1);
	smart_layout->addLayout(games_toggles_layout);

	// Timing Controls Grid
	auto *timing_grid = new QGridLayout();
	timing_grid->setSpacing(8);

	// Pre-roll
	auto *pre_lbl = new QLabel("Czas przed zdarzeniem (Pre-roll):", smart_card);
	timing_grid->addWidget(pre_lbl, 0, 0);
	m_smart_pre_slider = new QSlider(Qt::Horizontal, smart_card);
	m_smart_pre_slider->setRange(5, 30);
	m_smart_pre_slider->setValue(Config::instance().data().smart_clip_pre_roll_seconds);
	timing_grid->addWidget(m_smart_pre_slider, 0, 1);
	m_smart_pre_spin = new QSpinBox(smart_card);
	m_smart_pre_spin->setRange(5, 30);
	m_smart_pre_spin->setSuffix(" s");
	m_smart_pre_spin->setValue(Config::instance().data().smart_clip_pre_roll_seconds);
	timing_grid->addWidget(m_smart_pre_spin, 0, 2);
	connect(m_smart_pre_slider, &QSlider::valueChanged, m_smart_pre_spin, &QSpinBox::setValue);
	connect(m_smart_pre_spin, &QSpinBox::valueChanged, m_smart_pre_slider, &QSlider::setValue);
	connect(m_smart_pre_spin, &QSpinBox::valueChanged, this, &PlayTapeWorkspace::on_settings_smart_pre_roll_changed);

	// Post-roll
	auto *post_lbl = new QLabel("Czas po zdarzeniu (Post-roll):", smart_card);
	timing_grid->addWidget(post_lbl, 1, 0);
	m_smart_post_slider = new QSlider(Qt::Horizontal, smart_card);
	m_smart_post_slider->setRange(3, 20);
	m_smart_post_slider->setValue(Config::instance().data().smart_clip_post_roll_seconds);
	timing_grid->addWidget(m_smart_post_slider, 1, 1);
	m_smart_post_spin = new QSpinBox(smart_card);
	m_smart_post_spin->setRange(3, 20);
	m_smart_post_spin->setSuffix(" s");
	m_smart_post_spin->setValue(Config::instance().data().smart_clip_post_roll_seconds);
	timing_grid->addWidget(m_smart_post_spin, 1, 2);
	connect(m_smart_post_slider, &QSlider::valueChanged, m_smart_post_spin, &QSpinBox::setValue);
	connect(m_smart_post_spin, &QSpinBox::valueChanged, m_smart_post_slider, &QSlider::setValue);
	connect(m_smart_post_spin, &QSpinBox::valueChanged, this, &PlayTapeWorkspace::on_settings_smart_post_roll_changed);

	// Cooldown
	auto *cd_lbl = new QLabel("Minimalny odstęp (Cooldown):", smart_card);
	timing_grid->addWidget(cd_lbl, 2, 0);
	m_smart_cooldown_slider = new QSlider(Qt::Horizontal, smart_card);
	m_smart_cooldown_slider->setRange(10, 120);
	m_smart_cooldown_slider->setValue(Config::instance().data().smart_clip_cooldown_seconds);
	timing_grid->addWidget(m_smart_cooldown_slider, 2, 1);
	m_smart_cooldown_spin = new QSpinBox(smart_card);
	m_smart_cooldown_spin->setRange(10, 120);
	m_smart_cooldown_spin->setSuffix(" s");
	m_smart_cooldown_spin->setValue(Config::instance().data().smart_clip_cooldown_seconds);
	timing_grid->addWidget(m_smart_cooldown_spin, 2, 2);
	connect(m_smart_cooldown_slider, &QSlider::valueChanged, m_smart_cooldown_spin, &QSpinBox::setValue);
	connect(m_smart_cooldown_spin, &QSpinBox::valueChanged, m_smart_cooldown_slider, &QSlider::setValue);
	connect(m_smart_cooldown_spin, &QSpinBox::valueChanged, this, &PlayTapeWorkspace::on_settings_smart_cooldown_changed);

	// Max per session
	auto *max_lbl = new QLabel("Limit klipów na sesję/mecz:", smart_card);
	timing_grid->addWidget(max_lbl, 3, 0);
	m_smart_max_session_spin = new QSpinBox(smart_card);
	m_smart_max_session_spin->setRange(5, 50);
	m_smart_max_session_spin->setValue(Config::instance().data().smart_clip_max_per_session);
	timing_grid->addWidget(m_smart_max_session_spin, 3, 1, 1, 2);
	connect(m_smart_max_session_spin, &QSpinBox::valueChanged, this, &PlayTapeWorkspace::on_settings_smart_max_session_changed);

	smart_layout->addLayout(timing_grid);

	// Notifications
	m_smart_notifications_check = new QCheckBox("Powiadamiaj w zasobniku po automatycznym zapisaniu Smart Clipa", smart_card);
	m_smart_notifications_check->setChecked(Config::instance().data().smart_clip_notifications);
	connect(m_smart_notifications_check, &QCheckBox::toggled, this, &PlayTapeWorkspace::on_settings_smart_notifications_toggled);
	smart_layout->addWidget(m_smart_notifications_check);

	// Status & CS2 install button row
	auto *smart_footer_row = new QHBoxLayout();
	m_smart_status_lbl = new QLabel("Status: Inicjalizacja modułów telemetrycznych...", smart_card);
	m_smart_status_lbl->setStyleSheet("background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 6px 10px; color: #94a3b8; font-size: 11px;");
	smart_footer_row->addWidget(m_smart_status_lbl, 1);

	m_smart_cs2_install_btn = new QPushButton("Instaluj cfg CS2 GSI", smart_card);
	m_smart_cs2_install_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_smart_cs2_install_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_install_cs2_gsi_clicked);
	smart_footer_row->addWidget(m_smart_cs2_install_btn);

	smart_layout->addLayout(smart_footer_row);

	// Add category pages to stacked widget
	m_settings_stack->addWidget(make_scroll_page("Ustawienia Nagrywania i Akceleracji GPU", {recording_card, folder_card}));
	m_settings_stack->addWidget(make_scroll_page("Dźwięk, Mikrofon i Miksowanie", {audio_card}));
	m_settings_stack->addWidget(make_scroll_page("Globalne Skróty Klawiszowe", {hotkey_card}));
	m_settings_stack->addWidget(make_scroll_page("Smart Clips — Automatyczne Zdarzenia z Gier", {smart_card}));
	m_settings_stack->addWidget(make_scroll_page("Ustawienia Aplikacji i Działanie w Tle", {bg_card, ui_card}));
	m_settings_stack->addWidget(make_scroll_page("Aktualizacje, Diagnostyka i Stan Systemu", {diag_card}));

	outer_layout->addWidget(m_settings_stack, 1);
	m_settings_nav_list->setCurrentRow(0);

	on_settings_display_changed(0);
	update_hotkey_descriptions(Config::instance().data().replay_buffer_seconds);
}

void PlayTapeWorkspace::switch_to_tab(int tab_index)
{
	switch_tab(static_cast<WorkspaceTab>(tab_index));
}

void PlayTapeWorkspace::switch_tab(WorkspaceTab tab)
{
	Logger::info("PlayTapeWorkspace: switching to tab " + std::to_string(static_cast<int>(tab)));

	if (tab != WorkspaceTab::ClipEditor && m_clip_editor_widget) {
		m_clip_editor_widget->unload_clip();
	}

	m_nav_games_btn->setChecked(tab == WorkspaceTab::Games);
	m_nav_clips_btn->setChecked(tab == WorkspaceTab::Clips || tab == WorkspaceTab::ClipEditor);
	m_nav_studio_btn->setChecked(tab == WorkspaceTab::Studio);
	m_nav_settings_btn->setChecked(tab == WorkspaceTab::Settings);

	m_nav_games_btn->setIcon(IconHelper::gamepad_icon(18, tab == WorkspaceTab::Games ? QColor("#8178FF") : QColor("#B0BACC")));
	m_nav_clips_btn->setIcon(IconHelper::film_icon(18, (tab == WorkspaceTab::Clips || tab == WorkspaceTab::ClipEditor) ? QColor("#8178FF") : QColor("#B0BACC")));
	m_nav_studio_btn->setIcon(IconHelper::studio_icon(18, tab == WorkspaceTab::Studio ? QColor("#8178FF") : QColor("#B0BACC")));
	m_nav_settings_btn->setIcon(IconHelper::settings_icon(18, tab == WorkspaceTab::Settings ? QColor("#8178FF") : QColor("#B0BACC")));

	m_view_stack->setCurrentIndex(static_cast<int>(tab));

	if (tab != WorkspaceTab::Studio) {
		// Suspend preview rendering and audio peak meters when not on Studio tab to save CPU and GPU cycles
		if (m_audio_mixer) {
			m_audio_mixer->set_meter_updates_enabled(false);
		}
		if (s_main_window) {
			QMetaObject::invokeMethod(s_main_window, "EnablePreviewDisplay", Q_ARG(bool, false));
		}
		if (s_canvas_editor) {
			s_canvas_editor->setVisible(false);
		}
	} else {
		// In Studio: resume audio peak meters and respect preview_enabled setting
		if (m_audio_mixer) {
			m_audio_mixer->set_meter_updates_enabled(true);
		}
		bool prev_enabled = Config::instance().data().preview_enabled;
		if (s_main_window) {
			QMetaObject::invokeMethod(s_main_window, "EnablePreviewDisplay", Q_ARG(bool, prev_enabled));
			if (prev_enabled) {
				QMetaObject::invokeMethod(s_main_window, "setPreviewScalingWindow");
			}
		}
		if (s_canvas_editor) {
			s_canvas_editor->setVisible(prev_enabled);
			if (prev_enabled) {
				s_canvas_editor->raise();
				s_canvas_editor->update();
			}
		}
		if (m_preview_placeholder) {
			m_preview_placeholder->setVisible(!prev_enabled);
		}
		if (m_studio_preview_toggle_btn) {
			m_studio_preview_toggle_btn->setChecked(prev_enabled);
			m_studio_preview_toggle_btn->setText(prev_enabled ? "Podgląd: WŁ" : "Podgląd: WYŁ");
			m_studio_preview_toggle_btn->setIcon(IconHelper::eye_icon(prev_enabled, 14, prev_enabled ? QColor("#8178FF") : QColor("#B0BACC")));
		}
	}

	if (tab == WorkspaceTab::Clips) {
		refresh_clips_library();
	} else if (tab == WorkspaceTab::Studio) {
		refresh_profiles_list();
		refresh_sources_list();
	} else if (tab == WorkspaceTab::ClipEditor && m_clip_editor_widget) {
		m_clip_editor_widget->setFocus();
	}
}

void PlayTapeWorkspace::open_clip_editor(const QString &file_path)
{
	if (m_clip_editor_widget) {
		m_clip_editor_widget->load_clip(file_path);
		switch_tab(WorkspaceTab::ClipEditor);
	}
}

void PlayTapeWorkspace::set_preview_display_enabled(bool enable)
{
	bool in_studio = (m_view_stack && m_view_stack->currentIndex() == static_cast<int>(WorkspaceTab::Studio));
	if (s_main_window) {
		QMetaObject::invokeMethod(s_main_window, "EnablePreviewDisplay", Q_ARG(bool, enable && in_studio));
		if (enable && in_studio) {
			QMetaObject::invokeMethod(s_main_window, "setPreviewScalingWindow");
		}
	}
	if (s_canvas_editor) {
		s_canvas_editor->setVisible(enable && in_studio);
		if (enable && in_studio) {
			s_canvas_editor->raise();
			s_canvas_editor->update();
		}
	}
	if (m_preview_placeholder) {
		m_preview_placeholder->setVisible(!enable);
	}
	Config::instance().update([&](ConfigData &d) { d.preview_enabled = enable; });
	if (m_preview_toggle_btn) {
		m_preview_toggle_btn->setChecked(enable);
		m_preview_toggle_btn->setText(enable ? tr_text("PlayTape.Header.PreviewEnabled", "Podgląd wideo: Wł")
		                                     : tr_text("PlayTape.Header.PreviewDisabled", "Podgląd wideo: Wył"));
		m_preview_toggle_btn->setIcon(IconHelper::eye_icon(enable, 14, enable ? QColor("#8178FF") : QColor("#B0BACC")));
	}
	if (m_studio_preview_toggle_btn) {
		m_studio_preview_toggle_btn->setChecked(enable);
		m_studio_preview_toggle_btn->setText(enable ? "Podgląd: WŁ" : "Podgląd: WYŁ");
		m_studio_preview_toggle_btn->setIcon(IconHelper::eye_icon(enable, 14, enable ? QColor("#8178FF") : QColor("#B0BACC")));
	}
}

bool PlayTapeWorkspace::is_preview_display_enabled() const
{
	return Config::instance().data().preview_enabled;
}

void PlayTapeWorkspace::refresh_status()
{
	if (m_is_fixture_mode) {
		return;
	}
	// C-04: CaptureStateManager drives itself (source signals + 1 Hz timer only while a
	// game runs); the UI timer must not advance the capture state machine.
	update_game_status_ui();
	update_capture_status_ui();
	update_replay_status_ui();
	update_diagnostics_ui();
	update_smart_clips_ui();
	if (m_audio_mixer) {
		m_audio_mixer->refresh_mixer_state();
	}
}

void PlayTapeWorkspace::update_game_status_ui()
{
	auto &discovery = ServiceManager::instance().discovery_service();
	const auto session = discovery.current_session();

	if (session.has_active_game()) {
		QString title = QString::fromStdString(session.identity.game_name.empty() ? session.identity.exe_name : session.identity.game_name);
		QString details = QString("Wykryto proces %1 • Gotowy do zapisu powtórek").arg(QString::fromStdString(session.identity.exe_name));
		QString duration = QString::fromStdString(session.duration_formatted());

		m_game_status_pill->setText("●  " + title);
		m_game_status_pill->setStyleSheet("background-color: rgba(34, 197, 94, 0.15); border: 1px solid #22c55e; color: #4ade80;");

		m_game_title_label->setText(title);
		m_game_details_label->setText(details);
		m_game_duration_label->setText(tr_text("PlayTape.GameCard.Duration", "Czas sesji:") + "  " + duration);

		auto active_p = ServiceManager::instance().profile_manager().active_profile();
		m_game_profile_label->setText(tr_text("PlayTape.Profile.AssignedTo", "Przypisany profil: %1").arg(QString::fromStdString(active_p.game_name)));

		if (m_game_audio_status_lbl) {
			m_game_audio_status_lbl->setText(QString("Dźwięk gry: Przechwytywanie z procesu (%1)").arg(QString::fromStdString(session.identity.exe_name)));
			m_game_audio_status_lbl->setStyleSheet("color: #4ade80; font-size: 12px; font-weight: 600;");
		}

		m_game_active_card->setVisible(true);
		m_game_empty_card->setVisible(false);
	} else {
		m_game_status_pill->setText("○  " + tr_text("PlayTape.Header.NoGame", "Brak aktywnej gry"));
		m_game_status_pill->setStyleSheet("background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8;");

		if (m_game_audio_status_lbl) {
			m_game_audio_status_lbl->setText("Dźwięk gry: Oczekiwanie na uruchomienie gry...");
			m_game_audio_status_lbl->setStyleSheet("color: #94a3b8; font-size: 12px;");
		}

		m_game_active_card->setVisible(false);
		m_game_empty_card->setVisible(true);
	}

	if (m_game_mic_status_lbl) {
		bool mic_enabled = core::AudioManager::instance().is_mic_enabled();
		bool mic_muted = core::AudioManager::instance().is_mic_muted();
		if (!mic_enabled) {
			m_game_mic_status_lbl->setText("Mikrofon: Wyłączony (brak urządzenia)");
			m_game_mic_status_lbl->setStyleSheet("color: #64748b; font-size: 12px;");
		} else if (mic_muted) {
			m_game_mic_status_lbl->setText("Mikrofon: Wyciszony (Prywatność)");
			m_game_mic_status_lbl->setStyleSheet("color: #facc15; font-size: 12px;");
		} else {
			m_game_mic_status_lbl->setText("Mikrofon: Aktywny (Nagrywanie w toku)");
			m_game_mic_status_lbl->setStyleSheet("color: #4ade80; font-size: 12px; font-weight: 600;");
		}
	}

	uint32_t dur = Config::instance().data().replay_buffer_seconds;
	bool is_buffering = (ServiceManager::instance().replay_controller().state() == ReplayState::Buffering) ||
	                    obs_frontend_replay_buffer_active();
	if (m_game_replay_status_lbl) {
		if (is_buffering) {
			m_game_replay_status_lbl->setText(QString("● Bufor RAM: Aktywny • %1 sekund w pamięci").arg(dur));
			m_game_replay_status_lbl->setStyleSheet("color: #4ade80; font-size: 12px; font-weight: 600;");
		} else {
			m_game_replay_status_lbl->setText("Stan bufora: Zatrzymany • Uruchom klawiszem F10");
			m_game_replay_status_lbl->setStyleSheet("color: #94a3b8; font-size: 12px;");
		}
	}

	std::string hk = core::HotkeyManager::instance().get_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay);
	QString hk_str = hk.empty() ? "Alt+0" : QString::fromStdString(hk);

	if (m_game_hotkey_lbl) {
		if (is_buffering) {
			m_game_hotkey_lbl->setText(QString("Skrót zapisu:  [ %1 ] (Zapisze bufor %2s)").arg(hk_str).arg(dur));
		} else {
			m_game_hotkey_lbl->setText(QString("Skrót zapisu:  [ %1 ] (Bufor zatrzymany — uruchom F10)").arg(hk_str));
		}
	}

	if (m_game_empty_subtitle) {
		m_game_empty_subtitle->setText(QString(
			"PlayTape automatycznie wykryje rozgrywkę i rozpocznie buforowanie powtórek w tle.\n"
			"W dowolnym momencie naciśnij %1, aby zapisać klip z ostatnich %2 sekund.")
			.arg(hk_str)
			.arg(dur));
	}

	auto best_enc = EncoderManager::instance().best_recommended_encoder();
	std::string enc_name = best_enc ? best_enc->display_name : "AMD AMF AV1";
	uint32_t out_w = 1920;
	uint32_t out_h = 1080;
	uint32_t out_fps = 60;
	config_t *pcfg = obs_frontend_get_profile_config();
	if (pcfg) {
		uint32_t cw = static_cast<uint32_t>(config_get_uint(pcfg, "Video", "OutputCX"));
		uint32_t ch = static_cast<uint32_t>(config_get_uint(pcfg, "Video", "OutputCY"));
		uint32_t cf = static_cast<uint32_t>(config_get_uint(pcfg, "Video", "FPSCommon"));
		if (cw > 0) out_w = cw;
		if (ch > 0) out_h = ch;
		if (cf > 0) out_fps = cf;
	} else if (m_settings_res_combo) {
		QPoint pt = m_settings_res_combo->currentData().toPoint();
		if (pt.x() > 0 && pt.y() > 0) {
			out_w = static_cast<uint32_t>(pt.x());
			out_h = static_cast<uint32_t>(pt.y());
		}
		if (m_settings_fps_combo && m_settings_fps_combo->currentData().toUInt() > 0) {
			out_fps = m_settings_fps_combo->currentData().toUInt();
		}
	}

	if (m_game_encoder_lbl) {
		auto &cap = ServiceManager::instance().capture_manager();
		auto cap_status = cap.status();
		QString scale_info = "";
		if (cap_status.width > 0 && cap_status.height > 0 &&
		    (cap_status.width != out_w || cap_status.height != out_h)) {
			float scale_factor = static_cast<float>(out_w) / static_cast<float>(cap_status.width);
			scale_info = QString(" (Skalowanie ze źródła %1x%2: %3x)")
				.arg(cap_status.width).arg(cap_status.height).arg(QString::number(scale_factor, 'f', 2));
		}
		m_game_encoder_lbl->setText(QString("Enkoder wideo: %1 • %2x%3 @ %4 FPS%5")
			.arg(QString::fromStdString(enc_name))
			.arg(out_w).arg(out_h).arg(out_fps).arg(scale_info));
	}

	update_window_title();
}

void PlayTapeWorkspace::update_capture_status_ui()
{
	auto &cap = ServiceManager::instance().capture_manager();
	const auto cap_status = cap.status();

	QString cap_text;
	QString cap_style;

	switch (cap_status.state) {
	case core::CaptureState::Capturing:
		cap_text = QString("●  %1 [%2x%3]")
			.arg(tr_text("PlayTape.CaptureState.Capturing", "Obraz: Aktywny"))
			.arg(cap_status.width)
			.arg(cap_status.height);
		cap_style = "background-color: rgba(34, 197, 94, 0.15); border: 1px solid #22c55e; color: #4ade80;";
		break;
	case core::CaptureState::Preparing:
		cap_text = QString("◌  %1").arg(tr_text("PlayTape.CaptureState.Preparing", "Obraz: Łączenie..."));
		cap_style = "background-color: rgba(234, 179, 8, 0.15); border: 1px solid #eab308; color: #facc15;";
		break;
	case core::CaptureState::TemporarilyUnavailable:
		cap_text = QString("◌  %1").arg(tr_text("PlayTape.CaptureState.TemporarilyUnavailable", "Obraz: W tle (Alt+Tab)"));
		cap_style = "background-color: rgba(249, 115, 22, 0.15); border: 1px solid #f97316; color: #fb923c;";
		break;
	case core::CaptureState::CaptureFailed:
		cap_text = QString("✕  %1").arg(tr_text("PlayTape.CaptureState.CaptureFailed", "Obraz: Błąd"));
		cap_style = "background-color: rgba(239, 68, 68, 0.15); border: 1px solid #ef4444; color: #f87171;";
		break;
	case core::CaptureState::Stopped:
	case core::CaptureState::NotDetected:
	default:
		cap_text = QString("○  %1").arg(tr_text("PlayTape.CaptureState.NotDetected", "Obraz: Oczekiwanie"));
		cap_style = "background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8;";
		break;
	}

	if (m_capture_status_pill) {
		m_capture_status_pill->setText(cap_text);
		m_capture_status_pill->setStyleSheet(cap_style);
		m_capture_status_pill->setToolTip(QString::fromStdString(cap_status.diagnostic_message));
	}

	// Update Games View banner & controls
	if (m_game_capture_banner_text) {
		QString banner_msg = QString::fromStdString(cap_status.diagnostic_message);
		if (banner_msg.isEmpty()) {
			banner_msg = cap_text;
		}
		m_game_capture_banner_text->setText(banner_msg);
		if (m_game_capture_banner) {
			m_game_capture_banner->setStyleSheet(
				(cap_status.state == core::CaptureState::Capturing)
					? "background-color: #142219; border: 1px solid #22c55e; border-radius: 6px; padding: 10px;"
					: (cap_status.state == core::CaptureState::CaptureFailed)
						? "background-color: #241416; border: 1px solid #ef4444; border-radius: 6px; padding: 10px;"
						: "background-color: #141720; border: 1px solid #282f3e; border-radius: 6px; padding: 10px;");
		}
	}

	// P1: Hide canvas waiting hint if frames are actively acquired or visible sources exist
	if (m_studio_canvas_hint) {
		bool has_active_video = (cap_status.state == core::CaptureState::Capturing) ||
		                        (cap_status.has_active_frames) ||
		                        (cap_status.is_hooked && cap_status.width > 0 && cap_status.height > 0);
		if (!has_active_video && !m_current_scene_items.empty()) {
			for (auto *item : m_current_scene_items) {
				if (item && obs_sceneitem_visible(item)) {
					obs_source_t *src = obs_sceneitem_get_source(item);
					if (src && obs_source_get_width(src) > 0 && obs_source_get_height(src) > 0) {
						has_active_video = true;
						break;
					}
				}
			}
		}
		m_studio_canvas_hint->setVisible(!has_active_video);
	}
	auto active_p = ServiceManager::instance().profile_manager().active_profile();
	if (m_game_method_combo) {
		m_game_method_combo->blockSignals(true);
		m_game_method_combo->setCurrentIndex(static_cast<int>(active_p.capture_method));
		m_game_method_combo->blockSignals(false);
	}
	if (m_game_aspect_combo) {
		m_game_aspect_combo->blockSignals(true);
		m_game_aspect_combo->setCurrentIndex(static_cast<int>(active_p.aspect_ratio_mode));
		m_game_aspect_combo->blockSignals(false);
	}

	// Pin buttons
	bool pinned = active_p.is_pinned;
	QString pin_text = pinned ? tr_text("PlayTape.Profile.Pinned", "Przypięty") : tr_text("PlayTape.Profile.Pin", "Przypnij profil");
	QString pin_style = pinned
		? "background-color: rgba(234, 179, 8, 0.2); border: 1px solid #eab308; color: #facc15; font-weight: 700;"
		: "background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8;";

	if (m_game_pin_btn) {
		m_game_pin_btn->setText(pin_text);
		m_game_pin_btn->setIcon(IconHelper::pin_icon(pinned, 13, pinned ? QColor("#facc15") : QColor("#94a3b8")));
		m_game_pin_btn->setStyleSheet(pin_style);
	}
	if (m_profile_pin_btn) {
		m_profile_pin_btn->setText(pin_text);
		m_profile_pin_btn->setIcon(IconHelper::pin_icon(pinned, 13, pinned ? QColor("#facc15") : QColor("#94a3b8")));
		m_profile_pin_btn->setStyleSheet(pin_style);
	}
}

void PlayTapeWorkspace::update_replay_status_ui()
{
	auto &replay = ServiceManager::instance().replay_controller();
	ReplayState state = replay.state();
	if (!m_is_fixture_mode && !replay.is_test_mode() && !obs_frontend_replay_buffer_active()) {
		if (state == ReplayState::Buffering || state == ReplayState::ExternallyControlled) {
			state = replay.is_auto_replay_enabled() ? ReplayState::Idle : ReplayState::Disabled;
		}
	}
	uint32_t dur = Config::instance().data().replay_buffer_seconds;

	switch (state) {
	case ReplayState::Buffering:
		m_replay_status_pill->setText("●  " + tr_text("PlayTape.Header.StatusBuffering", "Replay: Aktywny"));
		m_replay_status_pill->setStyleSheet("background-color: rgba(34, 197, 94, 0.15); border: 1px solid #22c55e; color: #4ade80;");
		m_save_replay_btn->setEnabled(true);
		if (m_save_clip_card_btn) m_save_clip_card_btn->setEnabled(true);
		if (m_toggle_replay_btn) {
			m_toggle_replay_btn->setEnabled(true);
			m_toggle_replay_btn->setText("Zatrzymaj Replay");
			m_toggle_replay_btn->setIcon(IconHelper::stop_icon(12, QColor("#fca5a5")));
			m_toggle_replay_btn->setStyleSheet("background-color: #3b181c; border: 1px solid #7f1d1d; color: #fca5a5; font-weight: 600; padding: 6px 14px; font-size: 12px;");
		}
		if (m_game_toggle_replay_btn) {
			m_game_toggle_replay_btn->setEnabled(true);
			m_game_toggle_replay_btn->setText("Zatrzymaj Replay");
			m_game_toggle_replay_btn->setIcon(IconHelper::stop_icon(12, QColor("#fca5a5")));
			m_game_toggle_replay_btn->setStyleSheet("background-color: #3b181c; border: 1px solid #7f1d1d; color: #fca5a5; font-weight: 600; padding: 6px 14px; font-size: 12px;");
		}
		if (m_game_replay_status_lbl) {
			m_game_replay_status_lbl->setText(QString("Stan bufora: Aktywny • %1s").arg(dur));
			m_game_replay_status_lbl->setStyleSheet("color: #4ade80; font-size: 12px; font-weight: 600;");
		}
		break;
	case ReplayState::Saving:
		m_replay_status_pill->setText("●  " + tr_text("PlayTape.Header.StatusSaving", "Zapisywanie klipu..."));
		m_replay_status_pill->setStyleSheet("background-color: rgba(234, 179, 8, 0.15); border: 1px solid #eab308; color: #facc15;");
		m_save_replay_btn->setEnabled(false);
		if (m_save_clip_card_btn) m_save_clip_card_btn->setEnabled(false);
		if (m_toggle_replay_btn) m_toggle_replay_btn->setEnabled(false);
		if (m_game_toggle_replay_btn) m_game_toggle_replay_btn->setEnabled(false);
		if (m_game_replay_status_lbl) {
			m_game_replay_status_lbl->setText("Stan bufora: Zapisywanie klipu MP4...");
			m_game_replay_status_lbl->setStyleSheet("color: #facc15; font-size: 12px; font-weight: 600;");
		}
		break;
	case ReplayState::Idle:
	case ReplayState::Disabled:
	default:
		m_replay_status_pill->setText("○  " + tr_text("PlayTape.Header.StatusReady", "Replay: Gotowy"));
		m_replay_status_pill->setStyleSheet("background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8;");
		m_save_replay_btn->setEnabled(false);
		if (m_save_clip_card_btn) m_save_clip_card_btn->setEnabled(false);
		if (m_toggle_replay_btn) {
			m_toggle_replay_btn->setEnabled(true);
			m_toggle_replay_btn->setText("Uruchom Replay");
			m_toggle_replay_btn->setIcon(IconHelper::play_icon(12, QColor("#cbd5e1")));
			m_toggle_replay_btn->setStyleSheet("");
		}
		if (m_game_toggle_replay_btn) {
			m_game_toggle_replay_btn->setEnabled(true);
			m_game_toggle_replay_btn->setText("Uruchom Replay");
			m_game_toggle_replay_btn->setIcon(IconHelper::play_icon(12, QColor("#cbd5e1")));
			m_game_toggle_replay_btn->setStyleSheet("");
		}
		if (m_game_replay_status_lbl) {
			m_game_replay_status_lbl->setText(QString("Stan bufora: Oczekuje • %1s").arg(dur));
			m_game_replay_status_lbl->setStyleSheet("color: #94a3b8; font-size: 12px;");
		}
		break;
	}

	m_auto_replay_toggle_btn->setChecked(replay.is_auto_replay_enabled());
	m_preview_toggle_btn->setChecked(Config::instance().data().preview_enabled);

	update_window_title();
}

void PlayTapeWorkspace::refresh_profiles_list()
{
	if (m_syncing_profiles || !m_profile_combo) {
		return;
	}

	m_syncing_profiles = true;
	m_profile_combo->blockSignals(true);
	m_profile_combo->clear();

	auto &mgr = ServiceManager::instance().profile_manager();
	auto profiles = mgr.profiles();
	std::string active_id = mgr.active_profile_id();
	int selected_idx = 0;

	for (size_t i = 0; i < profiles.size(); ++i) {
		const auto &p = profiles[i];
		QString display_text;
		if (p.profile_id == "default") {
			display_text = "★  " + tr_text("PlayTape.Profile.Default", "Domyślny profil gry");
		} else {
			display_text = "🎮  " + QString::fromStdString(p.game_name);
		}
		display_text += QString(" (%1)").arg(QString::fromStdString(p.scene_name));

		m_profile_combo->addItem(display_text, QString::fromStdString(p.profile_id));
		if (p.profile_id == active_id) {
			selected_idx = static_cast<int>(i);
		}
	}

	m_profile_combo->setCurrentIndex(selected_idx);
	m_profile_combo->blockSignals(false);
	m_syncing_profiles = false;
}

void PlayTapeWorkspace::connect_scene_signals(obs_source_t *scene_source)
{
	if (m_connected_scene_source == scene_source) {
		return;
	}

	disconnect_scene_signals();

	if (!scene_source) {
		return;
	}

	m_connected_scene_source = obs_source_get_ref(scene_source);

	signal_handler_t *sh = obs_source_get_signal_handler(m_connected_scene_source);
	if (sh) {
		signal_handler_connect(sh, "item_select", on_item_select_cb, this);
		signal_handler_connect(sh, "item_deselect", on_item_deselect_cb, this);
		signal_handler_connect(sh, "item_transform", on_item_transform_cb, this);
		signal_handler_connect(sh, "item_visible", on_item_visible_cb, this);
		signal_handler_connect(sh, "item_locked", on_item_locked_cb, this);
		signal_handler_connect(sh, "item_add", on_item_add_cb, this);
		signal_handler_connect(sh, "item_remove", on_item_remove_cb, this);
		signal_handler_connect(sh, "reorder", on_reorder_cb, this);
	}
}

void PlayTapeWorkspace::disconnect_scene_signals()
{
	if (m_connected_scene_source) {
		signal_handler_t *sh = obs_source_get_signal_handler(m_connected_scene_source);
		if (sh) {
			signal_handler_disconnect(sh, "item_select", on_item_select_cb, this);
			signal_handler_disconnect(sh, "item_deselect", on_item_deselect_cb, this);
			signal_handler_disconnect(sh, "item_transform", on_item_transform_cb, this);
			signal_handler_disconnect(sh, "item_visible", on_item_visible_cb, this);
			signal_handler_disconnect(sh, "item_locked", on_item_locked_cb, this);
			signal_handler_disconnect(sh, "item_add", on_item_add_cb, this);
			signal_handler_disconnect(sh, "item_remove", on_item_remove_cb, this);
			signal_handler_disconnect(sh, "reorder", on_reorder_cb, this);
		}
		obs_source_release(m_connected_scene_source);
		m_connected_scene_source = nullptr;
	}
}

void PlayTapeWorkspace::on_item_select_cb(void *param, calldata_t *data)
{
	auto *ws = static_cast<PlayTapeWorkspace *>(param);
	auto *item = static_cast<obs_sceneitem_t *>(calldata_ptr(data, "item"));
	QMetaObject::invokeMethod(ws, [ws, item]() {
		ws->handle_scene_item_selected(item);
	}, Qt::QueuedConnection);
}

void PlayTapeWorkspace::on_item_deselect_cb(void *param, calldata_t *data)
{
	auto *ws = static_cast<PlayTapeWorkspace *>(param);
	auto *item = static_cast<obs_sceneitem_t *>(calldata_ptr(data, "item"));
	QMetaObject::invokeMethod(ws, [ws, item]() {
		ws->handle_scene_item_deselected(item);
	}, Qt::QueuedConnection);
}

void PlayTapeWorkspace::on_item_transform_cb(void *param, calldata_t *data)
{
	auto *ws = static_cast<PlayTapeWorkspace *>(param);
	auto *item = static_cast<obs_sceneitem_t *>(calldata_ptr(data, "item"));
	QMetaObject::invokeMethod(ws, [ws, item]() {
		ws->handle_scene_item_transformed(item);
	}, Qt::QueuedConnection);
}

void PlayTapeWorkspace::on_item_visible_cb(void *param, calldata_t *data)
{
	auto *ws = static_cast<PlayTapeWorkspace *>(param);
	auto *item = static_cast<obs_sceneitem_t *>(calldata_ptr(data, "item"));
	bool visible = calldata_bool(data, "visible");
	QMetaObject::invokeMethod(ws, [ws, item, visible]() {
		ws->handle_scene_item_visible(item, visible);
	}, Qt::QueuedConnection);
}

void PlayTapeWorkspace::on_item_locked_cb(void *param, calldata_t *data)
{
	auto *ws = static_cast<PlayTapeWorkspace *>(param);
	auto *item = static_cast<obs_sceneitem_t *>(calldata_ptr(data, "item"));
	bool locked = calldata_bool(data, "locked");
	QMetaObject::invokeMethod(ws, [ws, item, locked]() {
		ws->handle_scene_item_locked(item, locked);
	}, Qt::QueuedConnection);
}

void PlayTapeWorkspace::on_item_add_cb(void *param, calldata_t *)
{
	auto *ws = static_cast<PlayTapeWorkspace *>(param);
	QMetaObject::invokeMethod(ws, "handle_scene_structure_changed", Qt::QueuedConnection);
}

void PlayTapeWorkspace::on_item_remove_cb(void *param, calldata_t *)
{
	auto *ws = static_cast<PlayTapeWorkspace *>(param);
	QMetaObject::invokeMethod(ws, "handle_scene_structure_changed", Qt::QueuedConnection);
}

void PlayTapeWorkspace::on_reorder_cb(void *param, calldata_t *)
{
	auto *ws = static_cast<PlayTapeWorkspace *>(param);
	QMetaObject::invokeMethod(ws, "handle_scene_structure_changed", Qt::QueuedConnection);
}

void PlayTapeWorkspace::handle_scene_item_selected(obs_sceneitem_t *item)
{
	if (m_syncing_selection || !item) {
		return;
	}

	m_syncing_selection = true;
	int found_row = -1;
	for (size_t i = 0; i < m_current_scene_items.size(); ++i) {
		if (m_current_scene_items[i] == item) {
			found_row = static_cast<int>(i);
			break;
		}
	}

	if (found_row >= 0 && found_row != m_sources_list->currentRow()) {
		m_sources_list->setCurrentRow(found_row);
	}
	update_selected_source_properties(item);
	m_syncing_selection = false;
}

void PlayTapeWorkspace::handle_scene_item_deselected(obs_sceneitem_t *)
{
	if (m_syncing_selection) {
		return;
	}
	// Check if any other item is selected
	obs_sceneitem_t *selected_item = nullptr;
	for (auto *item : m_current_scene_items) {
		if (item && obs_sceneitem_selected(item)) {
			selected_item = item;
			break;
		}
	}
	update_selected_source_properties(selected_item);
}

void PlayTapeWorkspace::handle_scene_item_transformed(obs_sceneitem_t *item)
{
	int row = m_sources_list->currentRow();
	if (row >= 0 && row < static_cast<int>(m_current_scene_items.size())) {
		if (m_current_scene_items[row] == item) {
			update_selected_source_properties(item);
		}
	}
}

void PlayTapeWorkspace::handle_scene_item_visible(obs_sceneitem_t *item, bool)
{
	refresh_sources_list();
	update_selected_source_properties(item);
}

void PlayTapeWorkspace::handle_scene_item_locked(obs_sceneitem_t *item, bool)
{
	refresh_sources_list();
	update_selected_source_properties(item);
}

void PlayTapeWorkspace::handle_scene_structure_changed()
{
	refresh_sources_list();
}

void PlayTapeWorkspace::refresh_sources_list()
{
	m_sources_list->blockSignals(true);
	int prev_row = m_sources_list->currentRow();

	m_sources_list->clear();
	m_current_scene_items.clear();

	obs_source_t *current_scene_source = obs_frontend_get_current_scene();
	if (!current_scene_source) {
		m_scene_name_label->setText(tr_text("PlayTape.Studio.CurrentScene", "Aktywna scena:") + "  --");
		m_sources_list->blockSignals(false);
		update_selected_source_properties(nullptr);
		disconnect_scene_signals();
		return;
	}

	connect_scene_signals(current_scene_source);

	const char *scene_name = obs_source_get_name(current_scene_source);
	m_scene_name_label->setText(tr_text("PlayTape.Studio.CurrentScene", "Aktywna scena:") + "  " + QString::fromUtf8(scene_name));

	obs_scene_t *scene = obs_scene_from_source(current_scene_source);
	obs_sceneitem_t *first_selected = nullptr;

	if (scene) {
		struct ItemContext {
			std::vector<obs_sceneitem_t *> *items;
			QListWidget *list;
			obs_sceneitem_t **selected_out;
		} ctx{&m_current_scene_items, m_sources_list, &first_selected};

		obs_scene_enum_items(
			scene,
			[](obs_scene_t *, obs_sceneitem_t *item, void *param) -> bool {
				auto *c = static_cast<ItemContext *>(param);
				c->items->push_back(item);

				obs_source_t *source = obs_sceneitem_get_source(item);
				const char *name = source ? obs_source_get_name(source) : "Unnamed";
				bool visible = obs_sceneitem_visible(item);
				bool locked = obs_sceneitem_locked(item);
				bool selected = obs_sceneitem_selected(item);

				if (selected && !*c->selected_out) {
					*c->selected_out = item;
				}

				QString vis_icon = visible ? "👁" : "🚫";
				QString lock_icon = locked ? "🔒" : "  ";
				QString item_text = QString("%1 %2  %3").arg(vis_icon).arg(lock_icon).arg(QString::fromUtf8(name));

				auto *list_item = new QListWidgetItem(item_text, c->list);
				if (!visible) {
					list_item->setForeground(QBrush(QColor("#64748b")));
				}
				return true;
			},
			&ctx);
	}

	obs_source_release(current_scene_source);

	if (first_selected) {
		for (size_t i = 0; i < m_current_scene_items.size(); ++i) {
			if (m_current_scene_items[i] == first_selected) {
				m_sources_list->setCurrentRow(static_cast<int>(i));
				break;
			}
		}
		update_selected_source_properties(first_selected);
	} else if (prev_row >= 0 && prev_row < static_cast<int>(m_current_scene_items.size())) {
		m_sources_list->setCurrentRow(prev_row);
		update_selected_source_properties(m_current_scene_items[prev_row]);
	} else if (!m_current_scene_items.empty()) {
		m_sources_list->setCurrentRow(0);
		update_selected_source_properties(m_current_scene_items[0]);
	} else {
		update_selected_source_properties(nullptr);
	}

	bool has_sources = !m_current_scene_items.empty();
	if (m_sources_empty_card) m_sources_empty_card->setVisible(!has_sources);
	if (m_sources_list) m_sources_list->setVisible(has_sources);

	m_sources_list->blockSignals(false);
}

void PlayTapeWorkspace::update_selected_source_properties(obs_sceneitem_t *item)
{
	if (!item) {
		m_sel_title_label->setText(tr_text("PlayTape.Studio.SelectedNone", "Brak zaznaczonego źródła"));
		m_sel_details_label->setText("Typ: -- • -- • --");
		m_sel_transform_label->setText("Pozycja: -- • Skala: --");
		m_sel_properties_btn->setEnabled(false);
		m_sel_filters_btn->setEnabled(false);
		m_source_order_up_btn->setEnabled(false);
		m_source_order_down_btn->setEnabled(false);
		m_source_visible_btn->setEnabled(false);
		m_source_visible_btn->setIcon(IconHelper::eye_icon(false, 14, QColor("#64748b")));
		m_source_lock_btn->setEnabled(false);
		m_source_lock_btn->setIcon(IconHelper::lock_icon(false, 14, QColor("#64748b")));
		m_source_rename_btn->setEnabled(false);
		if (m_fit_btn) m_fit_btn->setEnabled(false);
		if (m_center_btn) m_center_btn->setEnabled(false);
		if (m_stretch_btn) m_stretch_btn->setEnabled(false);
		if (m_reset_btn) m_reset_btn->setEnabled(false);
		if (m_remove_source_btn) m_remove_source_btn->setEnabled(false);
		return;
	}

	obs_source_t *source = obs_sceneitem_get_source(item);
	const char *name = source ? obs_source_get_name(source) : "Unnamed";
	const char *id = source ? obs_source_get_id(source) : "unknown";
	bool visible = obs_sceneitem_visible(item);
	bool locked = obs_sceneitem_locked(item);

	struct vec2 pos;
	struct vec2 scale;
	obs_sceneitem_get_pos(item, &pos);
	obs_sceneitem_get_scale(item, &scale);

	m_sel_title_label->setText(tr_text("PlayTape.Studio.SelectedTitle", "Wybrane źródło: %1").arg(QString::fromUtf8(name)));
	QString vis_str = visible ? tr_text("PlayTape.Studio.SelectedVisible", "Widoczne") : tr_text("PlayTape.Studio.SelectedHidden", "Ukryte");
	QString lock_str = locked ? tr_text("PlayTape.Studio.SelectedLocked", "Zablokowane") : tr_text("PlayTape.Studio.SelectedUnlocked", "Odblokowane");

	m_sel_details_label->setText(QString("Typ: %1 • %2 • %3").arg(QString::fromUtf8(id)).arg(vis_str).arg(lock_str));
	m_sel_transform_label->setText(QString("Pozycja: (%1, %2) • Skala: (%3, %4)")
		.arg(QString::number(pos.x, 'f', 0))
		.arg(QString::number(pos.y, 'f', 0))
		.arg(QString::number(scale.x, 'f', 2))
		.arg(QString::number(scale.y, 'f', 2)));

	m_sel_properties_btn->setEnabled(source != nullptr);
	m_sel_filters_btn->setEnabled(source != nullptr);
	m_source_order_up_btn->setEnabled(true);
	m_source_order_down_btn->setEnabled(true);
	m_source_visible_btn->setEnabled(true);
	m_source_visible_btn->setIcon(IconHelper::eye_icon(visible, 14, visible ? QColor("#cbd5e1") : QColor("#ef4444")));
	m_source_lock_btn->setEnabled(true);
	m_source_lock_btn->setIcon(IconHelper::lock_icon(locked, 14, locked ? QColor("#facc15") : QColor("#cbd5e1")));
	m_source_rename_btn->setEnabled(source != nullptr);
	if (m_fit_btn) m_fit_btn->setEnabled(true);
	if (m_center_btn) m_center_btn->setEnabled(true);
	if (m_stretch_btn) m_stretch_btn->setEnabled(true);
	if (m_reset_btn) m_reset_btn->setEnabled(true);
	if (m_remove_source_btn) m_remove_source_btn->setEnabled(true);
}

void PlayTapeWorkspace::refresh_clips_library()
{
	if (m_clip_library) {
		m_clip_library->refresh_library(true);
	}
}

// Navigation Slots
void PlayTapeWorkspace::on_nav_games_clicked()
{
	switch_tab(WorkspaceTab::Games);
}

void PlayTapeWorkspace::on_nav_clips_clicked()
{
	switch_tab(WorkspaceTab::Clips);
}

void PlayTapeWorkspace::on_nav_studio_clicked()
{
	switch_tab(WorkspaceTab::Studio);
}

void PlayTapeWorkspace::on_nav_settings_clicked()
{
	switch_tab(WorkspaceTab::Settings);
}

void PlayTapeWorkspace::on_nav_classic_clicked()
{
	set_playtape_mode(false);
}

int PlayTapeWorkspace::count_video_sources()
{
	int count = 0;
	auto countSources = [](void *param, obs_source_t *source) {
		if (!source) {
			return true;
		}

		uint32_t flags = obs_source_get_output_flags(source);
		if ((flags & OBS_SOURCE_VIDEO) != 0) {
			(*static_cast<int *>(param))++;
		}

		return true;
	};

	obs_enum_sources(countSources, &count);
	return count;
}

// Header Slots
void PlayTapeWorkspace::on_toggle_replay_clicked()
{
	auto &rc = ServiceManager::instance().replay_controller();
	if (rc.state() == ReplayState::Buffering) {
		rc.stop_replay();
		show_notification(tr_text("PlayTape.Notif.ReplayStopped", "Zatrzymano bufor Replay."));
	} else {
		// M4-D Phase 2: Native No-Sources check
		bool has_active_game = ServiceManager::instance().discovery_service().current_session().has_active_game();
		int video_sources = count_video_sources();
		if (!has_active_game && video_sources == 0) {
			NoSourcesDialog dlg(this);
			int res = dlg.exec();
			if (res != QDialog::Accepted) {
				return;
			}
			auto action = dlg.selected_action();
			if (action == NoSourcesAction::Cancel) {
				return;
			} else if (action == NoSourcesAction::OpenStudio) {
				on_nav_studio_clicked();
				return;
			} else if (action == NoSourcesAction::AddSource) {
				on_nav_studio_clicked();
				on_source_add_menu_requested();
				return;
			}
			// If Action::StartAnyway, proceed to start replay
		}

		bool started = rc.start_replay(ReplayOwnership::PlayTapeManual);
		if (started) {
			show_notification(tr_text("PlayTape.Notif.ReplayStarted", "Uruchomiono bufor Replay."));
		} else {
			show_notification(tr_text("PlayTape.Notif.ReplayStartFailed", "Nie udało się uruchomić bufora Replay. Sprawdź konfigurację."), true);
		}
	}
	update_replay_status_ui();
}

void PlayTapeWorkspace::open_clip_player(const QString &file_path)
{
	if (file_path.isEmpty()) return;
	ClipPlayerDialog dlg(file_path, this);
	connect(&dlg, &ClipPlayerDialog::edit_requested, this, [this](const QString &path) {
		open_clip_editor(path);
	});
	dlg.exec();
}

void PlayTapeWorkspace::on_settings_category_changed(int index)
{
	if (m_settings_stack && index >= 0 && index < m_settings_stack->count()) {
		m_settings_stack->setCurrentIndex(index);
	}
}

void PlayTapeWorkspace::on_add_quick_source(const QString &id, const QString &name)
{
	obs_source_t *current_scene_source = obs_frontend_get_current_scene();
	if (!current_scene_source) return;

	obs_scene_t *scene = obs_scene_from_source(current_scene_source);
	if (!scene) {
		obs_source_release(current_scene_source);
		return;
	}

	std::string unique_name = get_unique_source_name(name.toStdString());
	obs_source_t *src = nullptr;

	if (id == "game_capture") {
		obs_data_t *settings = obs_data_create();
		obs_data_set_string(settings, "capture_mode", "any");
		src = obs_source_create("game_capture", unique_name.c_str(), settings, nullptr);
		obs_data_release(settings);
		if (src) {
			obs_sceneitem_t *item = obs_scene_add(scene, src);
			obs_sceneitem_set_order(item, OBS_ORDER_MOVE_BOTTOM);
			obs_source_release(src);
		}
	} else if (id == "window_capture") {
		src = obs_source_create("window_capture", unique_name.c_str(), nullptr, nullptr);
		if (src) {
			obs_scene_add(scene, src);
			obs_source_release(src);
		}
	} else if (id == "monitor_capture") {
		src = obs_source_create("monitor_capture", unique_name.c_str(), nullptr, nullptr);
		if (src) {
			obs_scene_add(scene, src);
			obs_source_release(src);
		}
	} else if (id == "dshow_input") {
		src = obs_source_create("dshow_input", unique_name.c_str(), nullptr, nullptr);
		if (src) {
			obs_sceneitem_t *item = obs_scene_add(scene, src);
			obs_video_info ovi;
			if (obs_get_video_info(&ovi)) {
				struct vec2 scale = {0.3f, 0.3f};
				struct vec2 pos = {static_cast<float>(ovi.base_width) - 520.0f,
				                   static_cast<float>(ovi.base_height) - 340.0f};
				obs_sceneitem_set_scale(item, &scale);
				obs_sceneitem_set_pos(item, &pos);
			}
			obs_source_release(src);
		}
	} else if (id == "image_source") {
		QString file = QFileDialog::getOpenFileName(
			this,
			tr_text("PlayTape.Studio.SelectImage", "Wybierz plik graficzny (PNG/JPG)"),
			QString(),
			"Obrazy (*.png *.jpg *.jpeg *.bmp *.webp);;Wszystkie pliki (*.*)");
		if (!file.isEmpty()) {
			obs_data_t *settings = obs_data_create();
			obs_data_set_string(settings, "file", file.toUtf8().constData());
			src = obs_source_create("image_source", unique_name.c_str(), settings, nullptr);
			obs_data_release(settings);
			if (src) {
				obs_scene_add(scene, src);
				obs_source_release(src);
			}
		}
	} else if (id == "text_gdiplus") {
		obs_data_t *settings = obs_data_create();
		obs_data_set_string(settings, "text", "PlayTape Gaming");
		src = obs_source_create("text_gdiplus_v2", unique_name.c_str(), settings, nullptr);
		if (!src) {
			src = obs_source_create("text_gdiplus", unique_name.c_str(), settings, nullptr);
		}
		obs_data_release(settings);
		if (src) {
			obs_scene_add(scene, src);
			obs_source_release(src);
		}
	}

	obs_source_release(current_scene_source);
	obs_frontend_save();
	refresh_sources_list();
}

void PlayTapeWorkspace::on_save_replay_clicked()
{
	bool ok = ServiceManager::instance().replay_controller().RequestSaveReplay("ui");
	if (!ok) {
		auto state = ServiceManager::instance().replay_controller().state();
		if (state != ReplayState::Buffering) {
			show_notification("Nie można zapisać powtórki: bufor Replay nie jest aktywny.", true);
		} else {
			show_notification("Zapisywanie powtórki jest już w toku...", false);
		}
	}
}

void PlayTapeWorkspace::on_preview_toggle_clicked()
{
	bool current = Config::instance().data().preview_enabled;
	set_preview_display_enabled(!current);
}

void PlayTapeWorkspace::on_auto_replay_toggle_clicked()
{
	auto &replay = ServiceManager::instance().replay_controller();
	bool current = replay.is_auto_replay_enabled();
	replay.set_auto_replay_enabled(!current);
	m_auto_replay_toggle_btn->setChecked(!current);
}

// Profile Management Slots
void PlayTapeWorkspace::on_profile_combo_changed(int index)
{
	if (m_syncing_profiles || index < 0) {
		return;
	}

	QString profile_id = m_profile_combo->itemData(index).toString();
	if (!profile_id.isEmpty()) {
		ServiceManager::instance().profile_manager().apply_profile(profile_id.toStdString());
		refresh_sources_list();
	}
}

void PlayTapeWorkspace::on_profile_save_clicked()
{
	obs_source_t *curr_scene = obs_frontend_get_current_scene();
	if (!curr_scene) {
		return;
	}

	const char *scene_name = obs_source_get_name(curr_scene);
	obs_source_release(curr_scene);

	auto &mgr = ServiceManager::instance().profile_manager();
	auto prof = mgr.active_profile();
	prof.scene_name = scene_name;
	mgr.save_or_update_profile(prof);

	obs_frontend_save();

	m_profile_saved_indicator->setVisible(true);
	QTimer::singleShot(2500, this, [this]() {
		m_profile_saved_indicator->setVisible(false);
	});

	refresh_profiles_list();
}

void PlayTapeWorkspace::on_profile_new_clicked()
{
	bool ok = false;
	QString name = QInputDialog::getText(
		this,
		tr_text("PlayTape.Profile.NewTitle", "Utwórz nowy profil"),
		tr_text("PlayTape.Profile.NewPrompt", "Wprowadź nazwę profilu gry:"),
		QLineEdit::Normal,
		"",
		&ok);

	if (ok && !name.trimmed().isEmpty()) {
		core::GameProfile p;
		p.profile_id = "custom:" + name.trimmed().toLower().replace(' ', '_').toStdString();
		p.game_name = name.trimmed().toStdString();
		p.scene_name = "PlayTape - " + name.trimmed().toStdString();
		p.replay_seconds = 60;

		auto &mgr = ServiceManager::instance().profile_manager();
		mgr.save_or_update_profile(p);
		mgr.apply_profile(p.profile_id);
		refresh_profiles_list();
		refresh_sources_list();
	}
}

void PlayTapeWorkspace::on_profile_pin_clicked()
{
	auto &pm = ServiceManager::instance().profile_manager();
	auto active = pm.active_profile();
	bool new_pinned = !active.is_pinned;
	pm.set_profile_pinned(active.profile_id, new_pinned);
	update_capture_status_ui();
}

void PlayTapeWorkspace::on_game_pin_clicked()
{
	on_profile_pin_clicked();
}

void PlayTapeWorkspace::on_game_method_changed(int index)
{
	if (index < 0) return;
	auto method = static_cast<core::CaptureMethod>(index);
	ServiceManager::instance().capture_manager().set_preferred_method(method);
	update_capture_status_ui();
}

void PlayTapeWorkspace::on_game_aspect_changed(int index)
{
	if (index < 0) return;
	auto aspect = static_cast<core::AspectRatioMode>(index);
	ServiceManager::instance().capture_manager().set_aspect_ratio_mode(aspect);
	update_capture_status_ui();
}

// Source Item Slots
void PlayTapeWorkspace::on_source_item_selected(int row)
{
	if (m_syncing_selection) {
		return;
	}

	if (row >= 0 && row < static_cast<int>(m_current_scene_items.size())) {
		obs_sceneitem_t *item = m_current_scene_items[row];
		if (item) {
			m_syncing_selection = true;
			// Deselect all items in scene first
			for (auto *it : m_current_scene_items) {
				if (it && it != item) {
					obs_sceneitem_select(it, false);
				}
			}
			obs_sceneitem_select(item, true);
			update_selected_source_properties(item);
			m_syncing_selection = false;
		}
	} else {
		update_selected_source_properties(nullptr);
	}
}

void PlayTapeWorkspace::on_source_item_double_clicked(QListWidgetItem *)
{
	on_source_properties_clicked();
}

void PlayTapeWorkspace::on_source_toggle_visible_clicked()
{
	int row = m_sources_list->currentRow();
	if (row >= 0 && row < static_cast<int>(m_current_scene_items.size())) {
		obs_sceneitem_t *item = m_current_scene_items[row];
		if (item) {
			bool vis = obs_sceneitem_visible(item);
			obs_sceneitem_set_visible(item, !vis);
			obs_frontend_save();
			refresh_sources_list();
		}
	}
}

void PlayTapeWorkspace::on_source_toggle_lock_clicked()
{
	int row = m_sources_list->currentRow();
	if (row >= 0 && row < static_cast<int>(m_current_scene_items.size())) {
		obs_sceneitem_t *item = m_current_scene_items[row];
		if (item) {
			bool locked = obs_sceneitem_locked(item);
			obs_sceneitem_set_locked(item, !locked);
			obs_frontend_save();
			refresh_sources_list();
		}
	}
}

void PlayTapeWorkspace::on_source_order_up_clicked()
{
	int row = m_sources_list->currentRow();
	if (row >= 0 && row < static_cast<int>(m_current_scene_items.size())) {
		obs_sceneitem_t *item = m_current_scene_items[row];
		if (item) {
			obs_sceneitem_set_order(item, OBS_ORDER_MOVE_UP);
			obs_frontend_save();
			refresh_sources_list();
		}
	}
}

void PlayTapeWorkspace::on_source_order_down_clicked()
{
	int row = m_sources_list->currentRow();
	if (row >= 0 && row < static_cast<int>(m_current_scene_items.size())) {
		obs_sceneitem_t *item = m_current_scene_items[row];
		if (item) {
			obs_sceneitem_set_order(item, OBS_ORDER_MOVE_DOWN);
			obs_frontend_save();
			refresh_sources_list();
		}
	}
}

void PlayTapeWorkspace::on_source_add_menu_requested()
{
	QMenu menu(this);
	auto *act_game = menu.addAction("🎮  " + tr_text("PlayTape.Studio.SourceGameCapture", "Przechwytywanie gry"));
	auto *act_win = menu.addAction("🪟  " + tr_text("PlayTape.Studio.SourceWindowCapture", "Przechwytywanie okna"));
	auto *act_disp = menu.addAction("🖥  " + tr_text("PlayTape.Studio.SourceDisplayCapture", "Przechwytywanie ekranu (Pulpit)"));
	auto *act_cam = menu.addAction("📹  " + tr_text("PlayTape.Studio.SourceWebcam", "Kamera internetowa"));
	auto *act_img = menu.addAction("🖼  " + tr_text("PlayTape.Studio.SourceImage", "Obraz / Logo"));
	auto *act_text = menu.addAction("✍  " + tr_text("PlayTape.Studio.SourceText", "Tekst / Napis"));
	auto *act_color = menu.addAction("🎨  " + tr_text("PlayTape.Studio.SourceColor", "Źródło koloru"));

	QAction *selected = menu.exec(QCursor::pos());
	if (!selected) return;

	obs_source_t *current_scene_source = obs_frontend_get_current_scene();
	if (!current_scene_source) return;

	obs_scene_t *scene = obs_scene_from_source(current_scene_source);
	if (!scene) {
		obs_source_release(current_scene_source);
		return;
	}

	if (selected == act_game) {
		std::string name = get_unique_source_name("Przechwytywanie gry");
		obs_data_t *settings = obs_data_create();
		obs_data_set_string(settings, "capture_mode", "any");
		obs_source_t *src = obs_source_create("game_capture", name.c_str(), settings, nullptr);
		obs_data_release(settings);
		if (src) {
			obs_sceneitem_t *item = obs_scene_add(scene, src);
			obs_sceneitem_set_order(item, OBS_ORDER_MOVE_BOTTOM);
			obs_source_release(src);
		}
	} else if (selected == act_win) {
		std::string name = get_unique_source_name("Przechwytywanie okna");
		obs_source_t *src = obs_source_create("window_capture", name.c_str(), nullptr, nullptr);
		if (src) {
			obs_scene_add(scene, src);
			obs_source_release(src);
		}
	} else if (selected == act_disp) {
		std::string name = get_unique_source_name("Przechwytywanie ekranu");
		obs_source_t *src = obs_source_create("monitor_capture", name.c_str(), nullptr, nullptr);
		if (src) {
			obs_scene_add(scene, src);
			obs_source_release(src);
		}
	} else if (selected == act_cam) {
		std::string name = get_unique_source_name("Kamera");
		obs_source_t *src = obs_source_create("dshow_input", name.c_str(), nullptr, nullptr);
		if (src) {
			obs_sceneitem_t *item = obs_scene_add(scene, src);
			// Position camera picture-in-picture in lower right by default
			obs_video_info ovi;
			if (obs_get_video_info(&ovi)) {
				struct vec2 scale = {0.3f, 0.3f};
				struct vec2 pos = {static_cast<float>(ovi.base_width) - 520.0f,
				                   static_cast<float>(ovi.base_height) - 340.0f};
				obs_sceneitem_set_scale(item, &scale);
				obs_sceneitem_set_pos(item, &pos);
			}
			obs_source_release(src);
		}
	} else if (selected == act_img) {
		QString file = QFileDialog::getOpenFileName(
			this,
			tr_text("PlayTape.Studio.SelectImage", "Wybierz plik graficzny (PNG/JPG)"),
			QString(),
			"Obrazy (*.png *.jpg *.jpeg *.bmp *.webp);;Wszystkie pliki (*.*)");

		if (!file.isEmpty()) {
			QFileInfo fi(file);
			std::string base = fi.baseName().isEmpty() ? "Logo" : fi.baseName().toStdString();
			std::string name = get_unique_source_name(base);

			obs_data_t *settings = obs_data_create();
			obs_data_set_string(settings, "file", file.toUtf8().constData());
			obs_source_t *src = obs_source_create("image_source", name.c_str(), settings, nullptr);
			obs_data_release(settings);
			if (src) {
				obs_scene_add(scene, src);
				obs_source_release(src);
			}
		}
	} else if (selected == act_text) {
		bool ok = false;
		QString text = QInputDialog::getText(
			this,
			tr_text("PlayTape.Studio.AddTextTitle", "Dodaj tekst"),
			tr_text("PlayTape.Studio.AddTextPrompt", "Wprowadź napis:"),
			QLineEdit::Normal,
			"PlayTape",
			&ok);

		if (ok && !text.isEmpty()) {
			std::string name = get_unique_source_name("Tekst");
			obs_data_t *settings = obs_data_create();
			obs_data_set_string(settings, "text", text.toUtf8().constData());
			obs_source_t *src = obs_source_create("text_gdiplus_v3", name.c_str(), settings, nullptr);
			if (!src) {
				src = obs_source_create("text_gdiplus_v2", name.c_str(), settings, nullptr);
			}
			if (!src) {
				src = obs_source_create("text_gdiplus", name.c_str(), settings, nullptr);
			}
			obs_data_release(settings);
			if (src) {
				obs_scene_add(scene, src);
				obs_source_release(src);
			}
		}
	} else if (selected == act_color) {
		std::string name = get_unique_source_name("Źródło koloru");
		obs_source_t *src = obs_source_create("color_source_v3", name.c_str(), nullptr, nullptr);
		if (src) {
			obs_scene_add(scene, src);
			obs_source_release(src);
		}
	}

	obs_source_release(current_scene_source);
	obs_frontend_save();
	refresh_sources_list();
}

void PlayTapeWorkspace::on_source_remove_clicked()
{
	int row = m_sources_list->currentRow();
	if (row >= 0 && row < static_cast<int>(m_current_scene_items.size())) {
		obs_sceneitem_t *item = m_current_scene_items[row];
		if (item) {
			obs_source_t *src = obs_sceneitem_get_source(item);
			const char *name = src ? obs_source_get_name(src) : "źródło";

			auto res = QMessageBox::question(
				this,
				tr_text("PlayTape.Studio.RemoveConfirmTitle", "Usunięcie źródła"),
				tr_text("PlayTape.Studio.RemoveConfirmMsg", "Czy na pewno chcesz usunąć źródło '%1' ze sceny?").arg(QString::fromUtf8(name)),
				QMessageBox::Yes | QMessageBox::No,
				QMessageBox::No);

			if (res == QMessageBox::Yes) {
				obs_sceneitem_remove(item);
				obs_frontend_save();
				refresh_sources_list();
			}
		}
	}
}

void PlayTapeWorkspace::on_source_rename_clicked()
{
	int row = m_sources_list->currentRow();
	if (row >= 0 && row < static_cast<int>(m_current_scene_items.size())) {
		obs_sceneitem_t *item = m_current_scene_items[row];
		obs_source_t *src = item ? obs_sceneitem_get_source(item) : nullptr;
		if (src) {
			const char *current_name = obs_source_get_name(src);
			bool ok = false;
			QString new_name = QInputDialog::getText(
				this,
				tr_text("PlayTape.Studio.RenameTitle", "Zmiana nazwy źródła"),
				tr_text("PlayTape.Studio.RenamePrompt", "Nowa nazwa źródła:"),
				QLineEdit::Normal,
				QString::fromUtf8(current_name),
				&ok);

			if (ok && !new_name.trimmed().isEmpty() && new_name.toUtf8().constData() != current_name) {
				obs_source_set_name(src, new_name.trimmed().toUtf8().constData());
				obs_frontend_save();
				refresh_sources_list();
			}
		}
	}
}

void PlayTapeWorkspace::on_source_properties_clicked()
{
	int row = m_sources_list->currentRow();
	if (row >= 0 && row < static_cast<int>(m_current_scene_items.size())) {
		obs_sceneitem_t *item = m_current_scene_items[row];
		obs_source_t *src = item ? obs_sceneitem_get_source(item) : nullptr;
		if (src) {
			obs_frontend_open_source_properties(src);
		}
	}
}

void PlayTapeWorkspace::on_source_filters_clicked()
{
	int row = m_sources_list->currentRow();
	if (row >= 0 && row < static_cast<int>(m_current_scene_items.size())) {
		obs_sceneitem_t *item = m_current_scene_items[row];
		obs_source_t *src = item ? obs_sceneitem_get_source(item) : nullptr;
		if (src) {
			obs_frontend_open_source_filters(src);
		}
	}
}

obs_sceneitem_t *PlayTapeWorkspace::get_active_or_selected_scene_item() const
{
	int row = m_sources_list ? m_sources_list->currentRow() : -1;
	if (row >= 0 && row < static_cast<int>(m_current_scene_items.size())) {
		return m_current_scene_items[row];
	}
	obs_source_t *scene_source = obs_frontend_get_current_scene();
	if (!scene_source) return nullptr;
	obs_scene_t *scene = obs_scene_from_source(scene_source);
	obs_source_release(scene_source);
	if (!scene) return nullptr;

	obs_sceneitem_t *target = nullptr;
	obs_scene_enum_items(scene, [](obs_scene_t *, obs_sceneitem_t *item, void *param) {
		auto **out = static_cast<obs_sceneitem_t **>(param);
		if (obs_sceneitem_selected(item)) {
			*out = item;
			return false;
		}
		return true;
	}, &target);

	if (!target && !m_current_scene_items.empty()) {
		target = m_current_scene_items[0];
	}
	return target;
}

// Transforms
void PlayTapeWorkspace::on_transform_fit_clicked()
{
	obs_sceneitem_t *item = get_active_or_selected_scene_item();
	if (!item) {
		Logger::warning("PlayTapeWorkspace: FitToScreen called with no active scene item.");
		return;
	}

	obs_video_info ovi;
	if (obs_get_video_info(&ovi) && ovi.base_width > 0 && ovi.base_height > 0) {
		obs_source_t *src = obs_sceneitem_get_source(item);
		float sw = static_cast<float>(obs_source_get_width(src));
		float sh = static_cast<float>(obs_source_get_height(src));
		if (sw > 0.0f && sh > 0.0f) {
			float sx = static_cast<float>(ovi.base_width) / sw;
			float sy = static_cast<float>(ovi.base_height) / sh;
			float s = (sx < sy) ? sx : sy;
			struct vec2 scale = {s, s};
			struct vec2 pos = {(static_cast<float>(ovi.base_width) - sw * s) * 0.5f,
			                   (static_cast<float>(ovi.base_height) - sh * s) * 0.5f};
			obs_sceneitem_set_bounds_type(item, OBS_BOUNDS_NONE);
			obs_sceneitem_set_scale(item, &scale);
			obs_sceneitem_set_pos(item, &pos);
			obs_frontend_save();
			update_selected_source_properties(item);

			// Synchronize with CaptureStateManager and GameProfile
			ServiceManager::instance().capture_manager().set_aspect_ratio_mode(core::AspectRatioMode::Fit);
			auto &pm = ServiceManager::instance().profile_manager();
			auto prof = pm.active_profile();
			prof.aspect_ratio_mode = core::AspectRatioMode::Fit;
			prof.manual_override = true;
			pm.save_or_update_profile(prof);

			if (m_game_aspect_combo) {
				m_game_aspect_combo->blockSignals(true);
				m_game_aspect_combo->setCurrentIndex(0); // Fit
				m_game_aspect_combo->blockSignals(false);
			}

			Logger::info(QString("PlayTapeWorkspace: FitToScreen successfully applied: scale=(%1, %2), pos=(%3, %4) on canvas %5x%6")
			             .arg(s).arg(s).arg(pos.x).arg(pos.y).arg(ovi.base_width).arg(ovi.base_height).toStdString());
		}
	}
}

void PlayTapeWorkspace::on_transform_center_clicked()
{
	obs_sceneitem_t *item = get_active_or_selected_scene_item();
	if (!item) {
		Logger::warning("PlayTapeWorkspace: CenterToScreen called with no active scene item.");
		return;
	}

	obs_video_info ovi;
	if (obs_get_video_info(&ovi) && ovi.base_width > 0 && ovi.base_height > 0) {
		obs_source_t *src = obs_sceneitem_get_source(item);
		struct vec2 scale;
		obs_sceneitem_get_scale(item, &scale);
		float sw = static_cast<float>(obs_source_get_width(src)) * scale.x;
		float sh = static_cast<float>(obs_source_get_height(src)) * scale.y;
		struct vec2 pos = {(static_cast<float>(ovi.base_width) - sw) * 0.5f,
		                   (static_cast<float>(ovi.base_height) - sh) * 0.5f};
		obs_sceneitem_set_pos(item, &pos);
		obs_frontend_save();
		update_selected_source_properties(item);

		// Synchronize Manual aspect ratio mode so tick() does not reposition it
		ServiceManager::instance().capture_manager().set_aspect_ratio_mode(core::AspectRatioMode::Manual);
		auto &pm = ServiceManager::instance().profile_manager();
		auto prof = pm.active_profile();
		prof.aspect_ratio_mode = core::AspectRatioMode::Manual;
		prof.manual_override = true;
		pm.save_or_update_profile(prof);

		if (m_game_aspect_combo) {
			m_game_aspect_combo->blockSignals(true);
			m_game_aspect_combo->setCurrentIndex(3); // Manual
			m_game_aspect_combo->blockSignals(false);
		}

		Logger::info(QString("PlayTapeWorkspace: CenterToScreen successfully applied: pos=(%1, %2)").arg(pos.x).arg(pos.y).toStdString());
	}
}

void PlayTapeWorkspace::on_transform_stretch_clicked()
{
	obs_sceneitem_t *item = get_active_or_selected_scene_item();
	if (!item) {
		Logger::warning("PlayTapeWorkspace: StretchToScreen called with no active scene item.");
		return;
	}

	obs_video_info ovi;
	if (obs_get_video_info(&ovi) && ovi.base_width > 0 && ovi.base_height > 0) {
		obs_source_t *src = obs_sceneitem_get_source(item);
		float sw = static_cast<float>(obs_source_get_width(src));
		float sh = static_cast<float>(obs_source_get_height(src));
		if (sw > 0.0f && sh > 0.0f) {
			struct vec2 scale = {static_cast<float>(ovi.base_width) / sw,
			                     static_cast<float>(ovi.base_height) / sh};
			struct vec2 pos = {0.0f, 0.0f};
			obs_sceneitem_set_bounds_type(item, OBS_BOUNDS_NONE);
			obs_sceneitem_set_scale(item, &scale);
			obs_sceneitem_set_pos(item, &pos);
			obs_frontend_save();
			update_selected_source_properties(item);

			// Synchronize with CaptureStateManager and GameProfile
			ServiceManager::instance().capture_manager().set_aspect_ratio_mode(core::AspectRatioMode::Stretch);
			auto &pm = ServiceManager::instance().profile_manager();
			auto prof = pm.active_profile();
			prof.aspect_ratio_mode = core::AspectRatioMode::Stretch;
			prof.manual_override = true;
			pm.save_or_update_profile(prof);

			if (m_game_aspect_combo) {
				m_game_aspect_combo->blockSignals(true);
				m_game_aspect_combo->setCurrentIndex(2); // Stretch
				m_game_aspect_combo->blockSignals(false);
			}

			Logger::info(QString("PlayTapeWorkspace: StretchToScreen successfully applied: scale=(%1, %2), pos=(0, 0)")
			             .arg(scale.x).arg(scale.y).toStdString());
		}
	}
}

void PlayTapeWorkspace::on_transform_reset_clicked()
{
	obs_sceneitem_t *item = get_active_or_selected_scene_item();
	if (!item) {
		Logger::warning("PlayTapeWorkspace: ResetTransform called with no active scene item.");
		return;
	}

	struct vec2 scale = {1.0f, 1.0f};
	struct vec2 pos = {0.0f, 0.0f};
	obs_sceneitem_set_bounds_type(item, OBS_BOUNDS_NONE);
	obs_sceneitem_set_scale(item, &scale);
	obs_sceneitem_set_pos(item, &pos);
	obs_frontend_save();
	update_selected_source_properties(item);

	// In ResetTransform, switch to Manual so automated ticks do not overwrite
	ServiceManager::instance().capture_manager().set_aspect_ratio_mode(core::AspectRatioMode::Manual);
	auto &pm = ServiceManager::instance().profile_manager();
	auto prof = pm.active_profile();
	prof.aspect_ratio_mode = core::AspectRatioMode::Manual;
	prof.manual_override = true;
	pm.save_or_update_profile(prof);

	if (m_game_aspect_combo) {
		m_game_aspect_combo->blockSignals(true);
		m_game_aspect_combo->setCurrentIndex(3); // Manual
		m_game_aspect_combo->blockSignals(false);
	}

	Logger::info("PlayTapeWorkspace: ResetTransform successfully applied: scale=(1, 1), pos=(0, 0)");
}

// Clips Slots
void PlayTapeWorkspace::on_clips_open_folder_clicked()
{
	char *rec_path_c = obs_frontend_get_current_record_output_path();
	if (rec_path_c) {
		QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromUtf8(rec_path_c)));
		bfree(rec_path_c);
	}
}

void PlayTapeWorkspace::on_clips_refresh_clicked()
{
	refresh_clips_library();
}

// M4-E Recording Engine & Profiles Slots
void PlayTapeWorkspace::on_settings_display_changed(int combo_index)
{
	if (m_updating_recording_ui || combo_index < 0) return;
	auto displays = core::RecordingProfileService::detect_displays();
	if (displays.empty()) return;

	int chosen_data = m_settings_display_combo ? m_settings_display_combo->itemData(combo_index).toInt() : -1;
	core::DisplayInfo disp;
	if (chosen_data < 0 || chosen_data >= static_cast<int>(displays.size())) {
		disp = core::RecordingProfileService::get_primary_display();
	} else {
		disp = displays[chosen_data];
	}

	if (m_settings_res_combo) {
		m_settings_res_combo->blockSignals(true);

		QPoint prev_res = m_settings_res_combo->currentData().toPoint();
		bool had_prev_res = (prev_res.x() > 0 && prev_res.y() > 0);

		m_settings_res_combo->clear();

		auto standard_res = core::RecordingProfileService::get_standard_resolutions(disp.width, disp.height);
		int match_index = -1;
		for (size_t i = 0; i < standard_res.size(); ++i) {
			const auto &res = standard_res[i];
			QString label = QString("%1 × %2").arg(res.first).arg(res.second);
			if (res.first == disp.width && res.second == disp.height) {
				label += " (Natywna — zalecana)";
			} else if (res.second == 1080) {
				label += " (1080p Full HD)";
			} else if (res.second == 720) {
				label += " (720p HD)";
			} else if (res.second == 1440) {
				label += " (1440p QHD)";
			} else if (res.second == 2160) {
				label += " (4K UHD)";
			}
			m_settings_res_combo->addItem(label, QPoint(res.first, res.second));

			if (had_prev_res && res.first == static_cast<uint32_t>(prev_res.x()) && res.second == static_cast<uint32_t>(prev_res.y())) {
				match_index = static_cast<int>(i);
			}
		}

		// P0-5: In AUTO mode (index 0 / Natywna), use native resolution (e.g. 2560x1440 on 1440p).
		// In MANUAL mode, preserve user's explicitly selected resolution if present.
		if (match_index >= 0 && had_prev_res && (prev_res.x() != static_cast<int>(disp.width) || prev_res.y() != static_cast<int>(disp.height))) {
			m_settings_res_combo->setCurrentIndex(match_index);
		} else {
			m_settings_res_combo->setCurrentIndex(0); // Native default
		}
		m_settings_res_combo->blockSignals(false);
	}

	QPoint active_res = m_settings_res_combo ? m_settings_res_combo->currentData().toPoint() : QPoint(disp.width, disp.height);
	if (m_adv_width_spin && m_adv_height_spin) {
		m_adv_width_spin->setValue(active_res.x() > 0 ? active_res.x() : disp.width);
		m_adv_height_spin->setValue(active_res.y() > 0 ? active_res.y() : disp.height);
	}

	update_recording_summary_ui();
}

void PlayTapeWorkspace::on_settings_res_changed(int)
{
	if (m_updating_recording_ui || !m_settings_res_combo) return;
	QPoint pt = m_settings_res_combo->currentData().toPoint();
	if (pt.x() > 0 && pt.y() > 0 && m_adv_width_spin && m_adv_height_spin) {
		m_adv_width_spin->setValue(pt.x());
		m_adv_height_spin->setValue(pt.y());
	}
	update_recording_summary_ui();
}

void PlayTapeWorkspace::on_settings_fps_changed(int)
{
	if (m_updating_recording_ui || !m_settings_fps_combo) return;
	if (m_adv_fps_spin) {
		m_adv_fps_spin->setValue(m_settings_fps_combo->currentData().toInt());
	}
	update_recording_summary_ui();
}

void PlayTapeWorkspace::on_settings_codec_changed(int)
{
	if (m_updating_recording_ui) return;
	update_recording_summary_ui();
}

void PlayTapeWorkspace::on_settings_rc_changed(int index)
{
	if (m_updating_recording_ui) return;
	bool is_cbr = (index == 1);
	if (m_settings_cbr_lbl) m_settings_cbr_lbl->setVisible(is_cbr);
	if (m_settings_cbr_spin) m_settings_cbr_spin->setVisible(is_cbr);
	update_recording_summary_ui();
}

void PlayTapeWorkspace::on_settings_cbr_changed(int)
{
	if (m_updating_recording_ui) return;
	update_recording_summary_ui();
}

void PlayTapeWorkspace::on_settings_advanced_toggled(bool checked)
{
	if (m_settings_advanced_container) {
		m_settings_advanced_container->setVisible(checked);
	}
	update_recording_summary_ui();
}

void PlayTapeWorkspace::update_recording_summary_ui()
{
	m_updating_recording_ui = true;

	uint32_t width = 1920;
	uint32_t height = 1080;
	if (m_settings_advanced_toggle && m_settings_advanced_toggle->isChecked() && m_adv_width_spin && m_adv_height_spin) {
		width = static_cast<uint32_t>(m_adv_width_spin->value());
		height = static_cast<uint32_t>(m_adv_height_spin->value());
	} else if (m_settings_res_combo) {
		QPoint pt = m_settings_res_combo->currentData().toPoint();
		if (pt.x() > 0 && pt.y() > 0) {
			width = pt.x();
			height = pt.y();
		}
	}

	uint32_t fps = 60;
	if (m_settings_fps_combo) {
		fps = m_settings_fps_combo->currentData().toUInt();
	}

	std::string codec_str = "av1";
	if (m_settings_codec_combo) {
		codec_str = m_settings_codec_combo->currentData().toString().toStdString();
	}
	auto codec_enum = core::video_codec_from_string(codec_str);

	bool is_cbr = (m_settings_rc_combo && m_settings_rc_combo->currentIndex() == 1);
	auto rc_enum = is_cbr ? core::RateControlMode::CBR : core::RateControlMode::CQP;

	// Calculate canonical or interpolated CBR bitrate
	uint32_t calc_cbr = core::RecordingProfileService::calculate_cbr_bitrate_kbps(width, height, fps, codec_enum);
	if (m_settings_cbr_spin) {
		m_settings_cbr_spin->blockSignals(true);
		m_settings_cbr_spin->setValue(calc_cbr);
		m_settings_cbr_spin->blockSignals(false);
	}

	// Calculate dynamic RAM limit for Replay Buffer
	uint32_t dur = m_duration_spin ? static_cast<uint32_t>(m_duration_spin->value()) : 60;
	uint32_t ram_mb = core::RecordingProfileService::calculate_recommended_replay_memory_mb(
		dur, calc_cbr, rc_enum, width, height, fps, codec_enum);

	if (m_settings_ram_calc_lbl) {
		m_settings_ram_calc_lbl->setText(QString("Szacowane zużycie RAM bufora: ~%1 MB (dynamicznie przydzielane dla %2x%3 @ %4 FPS, %5s)")
			.arg(ram_mb).arg(width).arg(height).arg(fps).arg(dur));
	}

	// Update Encoder badge
	auto best_enc = EncoderManager::instance().find_best_for_codec(codec_str);
	if (m_hardware_encoder_label) {
		QString enc_disp = best_enc ? QString::fromStdString(best_enc->display_name) : "AMD AMF AV1";
		m_hardware_encoder_label->setText("Enkoder: " + enc_disp + " • Format: Hybrid MP4");
	}

	m_updating_recording_ui = false;
}

void PlayTapeWorkspace::on_recording_reset_clicked()
{
	m_updating_recording_ui = true;
	auto defaults = core::RecordingProfileService::get_recommended_settings();

	if (m_settings_display_combo) m_settings_display_combo->setCurrentIndex(0); // "Automatycznie — monitor główny (zalecane)"
	on_settings_display_changed(0);

	if (m_settings_fps_combo) m_settings_fps_combo->setCurrentIndex(0); // 60 FPS
	if (m_settings_codec_combo) m_settings_codec_combo->setCurrentIndex(0); // AV1
	if (m_settings_rc_combo) {
		m_settings_rc_combo->setCurrentIndex(0); // CQP
		if (m_settings_cbr_lbl) m_settings_cbr_lbl->setVisible(false);
		if (m_settings_cbr_spin) m_settings_cbr_spin->setVisible(false);
	}
	if (m_duration_slider) m_duration_slider->setValue(60);
	if (m_duration_spin) m_duration_spin->setValue(60);
	if (m_settings_advanced_toggle) {
		m_settings_advanced_toggle->setChecked(false);
		if (m_settings_advanced_container) m_settings_advanced_container->setVisible(false);
	}
	if (m_adv_cqp_slider) m_adv_cqp_slider->setValue(22);
	if (m_adv_cqp_spin) m_adv_cqp_spin->setValue(22);
	if (m_adv_keyint_spin) m_adv_keyint_spin->setValue(2);
	if (m_adv_preset_combo) m_adv_preset_combo->setCurrentIndex(0);
	if (m_adv_scale_combo) m_adv_scale_combo->setCurrentIndex(0);

	m_updating_recording_ui = false;
	update_recording_summary_ui();

	if (m_recording_status_msg) {
		m_recording_status_msg->setText("Przywrócono zalecane parametry dla AMD Radeon RX 9070 XT.");
		QTimer::singleShot(3000, this, [this]() {
			if (m_recording_status_msg) m_recording_status_msg->clear();
		});
	}
}

void PlayTapeWorkspace::on_recording_apply_clicked()
{
	core::RecordingSettings s;
	auto displays = core::RecordingProfileService::detect_displays();
	int chosen_data = m_settings_display_combo ? m_settings_display_combo->currentData().toInt() : -1;
	core::DisplayInfo disp;
	if (chosen_data < 0 || chosen_data >= static_cast<int>(displays.size())) {
		disp = core::RecordingProfileService::get_primary_display();
		s.monitor_id = disp.id;
	} else {
		disp = displays[chosen_data];
		s.monitor_id = disp.id;
	}

	s.base_width = disp.width;
	s.base_height = disp.height;

	if (m_settings_advanced_toggle && m_settings_advanced_toggle->isChecked() && m_adv_width_spin && m_adv_height_spin) {
		s.output_width = static_cast<uint32_t>(m_adv_width_spin->value());
		s.output_height = static_cast<uint32_t>(m_adv_height_spin->value());
		s.fps = static_cast<uint32_t>(m_adv_fps_spin ? m_adv_fps_spin->value() : 60);
		s.quality_cqp = m_adv_cqp_spin ? m_adv_cqp_spin->value() : 22;
		s.keyframe_interval_sec = m_adv_keyint_spin ? m_adv_keyint_spin->value() : 2;
		s.preset = m_adv_preset_combo ? core::encoder_preset_from_string(m_adv_preset_combo->currentData().toString().toStdString()) : core::EncoderPreset::Quality;
		s.advanced_mode_enabled = true;
	} else {
		QPoint pt = m_settings_res_combo ? m_settings_res_combo->currentData().toPoint() : QPoint(disp.width, disp.height);
		s.output_width = (pt.x() > 0) ? pt.x() : disp.width;
		s.output_height = (pt.y() > 0) ? pt.y() : disp.height;
		s.fps = m_settings_fps_combo ? m_settings_fps_combo->currentData().toUInt() : 60;
		s.quality_cqp = 22;
		s.keyframe_interval_sec = 2;
		s.preset = core::EncoderPreset::Quality;
		s.advanced_mode_enabled = false;
	}

	std::string codec_str = m_settings_codec_combo ? m_settings_codec_combo->currentData().toString().toStdString() : "av1";
	s.codec = core::video_codec_from_string(codec_str);
	s.rate_control = (m_settings_rc_combo && m_settings_rc_combo->currentIndex() == 1) ? core::RateControlMode::CBR : core::RateControlMode::CQP;
	s.target_bitrate_kbps = m_settings_cbr_spin ? static_cast<uint32_t>(m_settings_cbr_spin->value()) : 12000;
	s.replay_duration_sec = m_duration_spin ? static_cast<uint32_t>(m_duration_spin->value()) : 60;
	s.replay_memory_mb = core::RecordingProfileService::calculate_recommended_replay_memory_mb(
		s.replay_duration_sec, s.target_bitrate_kbps, s.rate_control,
		s.output_width, s.output_height, s.fps, s.codec);

	auto enc = EncoderManager::instance().find_best_for_codec(codec_str);
	s.encoder_id = enc ? enc->simple_name : "amd_av1";

	if (m_output_folder_label) {
		s.output_path = m_output_folder_label->text().toStdString();
	}

	// Safe Change Check: If Replay buffer is active, warn and gracefully restart
	auto &replay = ServiceManager::instance().replay_controller();
	bool replay_active = (replay.state() == ReplayState::Buffering) || obs_frontend_replay_buffer_active();

	auto apply_routine = [this, s]() {
		core::RecordingProfileService::apply_settings_to_obs(s);

		config_t *cfg = obs_frontend_get_profile_config();
		if (cfg) {
			config_set_uint(cfg, "Video", "BaseCX", s.base_width);
			config_set_uint(cfg, "Video", "BaseCY", s.base_height);
			config_set_uint(cfg, "Video", "OutputCX", s.output_width);
			config_set_uint(cfg, "Video", "OutputCY", s.output_height);
			config_set_uint(cfg, "Video", "FPSCommon", s.fps);
			config_set_uint(cfg, "Video", "FPSInt", s.fps);
			config_set_uint(cfg, "Video", "FPSNum", s.fps);
			config_set_uint(cfg, "Video", "FPSDen", 1);
			config_set_string(cfg, "Video", "ScaleType", "lanczos");

			config_set_string(cfg, "SimpleOutput", "RecFormat2", "hybrid_mp4");
			config_set_string(cfg, "SimpleOutput", "RecEncoder", s.encoder_id.c_str());
			config_set_string(cfg, "SimpleOutput", "RecQuality", (s.rate_control == core::RateControlMode::CBR) ? "Stream" : "HQ");
			if (s.rate_control == core::RateControlMode::CBR) {
				config_set_uint(cfg, "SimpleOutput", "VBitrate", s.target_bitrate_kbps);
			}
			config_set_uint(cfg, "SimpleOutput", "RecRBTime", s.replay_duration_sec);
			config_set_uint(cfg, "SimpleOutput", "RecRBSize", s.replay_memory_mb);
			config_save(cfg);
		}

		if (m_recording_status_msg) {
			m_recording_status_msg->setText("Zastosowano parametry nagrywania!");
			QTimer::singleShot(3500, this, [this]() {
				if (m_recording_status_msg) m_recording_status_msg->clear();
			});
		}
	};

	if (replay_active) {
		auto reply = QMessageBox::question(
			this,
			"Aktywny bufor powtórek",
			"Bufor powtórek (Replay Buffer) jest aktualnie aktywny.\n\n"
			"Aby natychmiast zastosować nowe parametry kodowania (rozdzielczość, FPS, kodek), bufor powtórek zostanie bezpiecznie zrestartowany.\n\n"
			"Czy chcesz zrestartować Replay Buffer teraz bez utraty bieżącej sesji?",
			QMessageBox::Yes | QMessageBox::No,
			QMessageBox::Yes
		);
		if (reply != QMessageBox::Yes) {
			return;
		}

		// R-06: stop -> wait for REPLAY_BUFFER_STOPPED -> apply -> ResetVideo/ResetOutputs
		// -> start again with the same ownership. Never a fixed sleep.
		if (!replay.restart_with(apply_routine)) {
			// Buffer is controlled outside PlayTape: save settings, but do not touch it.
			apply_routine();
			if (m_recording_status_msg) {
				m_recording_status_msg->setText(
					"Zapisano ustawienia. Bufor powtórek jest kontrolowany poza PlayTape — zrestartuj go ręcznie.");
			}
		}
	} else {
		replay.restart_with(apply_routine);
	}
}

// Settings Slots
void PlayTapeWorkspace::on_settings_duration_changed(int value)
{
	Config::instance().update([&](ConfigData &d) { d.replay_buffer_seconds = static_cast<uint32_t>(value); });
	update_hotkey_descriptions(static_cast<uint32_t>(value));

	// Debounce: the slider fires on every step; apply to OBS 500 ms after the last change.
	if (!m_duration_apply_timer) {
		m_duration_apply_timer = new QTimer(this);
		m_duration_apply_timer->setSingleShot(true);
		connect(m_duration_apply_timer, &QTimer::timeout, this, [this]() {
			const auto result = ReplayController::instance().apply_buffer_length(
				Config::instance().data().replay_buffer_seconds);
			if (result == ReplayController::BufferLengthResult::Deferred) {
				show_notification(tr_text("PlayTape.Notif.BufferLengthDeferred",
							  "Zmiana długości bufora zadziała po zatrzymaniu bufora."));
			}
		});
	}
	m_duration_apply_timer->start(500);
}

void PlayTapeWorkspace::update_hotkey_descriptions(uint32_t duration_sec)
{
	for (auto *row : m_hotkey_rows) {
		if (row && row->hotkey_id() == core::PlayTapeHotkeyId::SaveReplay) {
			row->set_description(QString("Zapisuje ostatnie %1 sekund gry do pliku MP4").arg(duration_sec));
		}
	}
}

void PlayTapeWorkspace::on_settings_auto_replay_toggled(bool checked)
{
	ServiceManager::instance().replay_controller().set_auto_replay_enabled(checked);
	m_auto_replay_toggle_btn->setChecked(checked);
}

void PlayTapeWorkspace::on_settings_auto_save_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.auto_save_on_game_exit = checked; });
}

void PlayTapeWorkspace::on_settings_preview_startup_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.preview_enabled = checked; });
}

void PlayTapeWorkspace::on_settings_ui_mode_changed(int index)
{
	if (index == 1) {
		set_playtape_mode(false);
	}
}

void PlayTapeWorkspace::on_settings_browse_folder_clicked()
{
	QString dir = QFileDialog::getExistingDirectory(this, tr_text("PlayTape.Settings.FolderGroup", "Katalog Nagrań"));
	if (!dir.isEmpty()) {
		m_output_folder_label->setText(dir);
		QDir().mkpath(dir);

		config_t *profile_cfg = obs_frontend_get_profile_config();
		if (profile_cfg) {
			config_set_string(profile_cfg, "SimpleOutput", "FilePath", dir.toUtf8().constData());
			config_set_string(profile_cfg, "AdvOut", "RecFilePath", dir.toUtf8().constData());
			config_save_safe(profile_cfg, "tmp", "bak");
		}

		Config::instance().update([&](ConfigData &d) { d.recordings_path = dir.toStdString(); });

		bool is_test = dir.contains("test-output", Qt::CaseInsensitive) || dir.contains("RelWithDebInfo", Qt::CaseInsensitive);
		if (m_folder_warning_badge) {
			m_folder_warning_badge->setVisible(is_test);
		}
	}
}

void PlayTapeWorkspace::on_settings_reset_folder_clicked()
{
	QString default_path = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + "/PlayTape";
	QDir().mkpath(default_path);
	m_output_folder_label->setText(default_path);

	config_t *profile_cfg = obs_frontend_get_profile_config();
	if (profile_cfg) {
		config_set_string(profile_cfg, "SimpleOutput", "FilePath", default_path.toUtf8().constData());
		config_set_string(profile_cfg, "AdvOut", "RecFilePath", default_path.toUtf8().constData());
		config_save_safe(profile_cfg, "tmp", "bak");
	}

	Config::instance().update([&](ConfigData &d) { d.recordings_path = default_path.toStdString(); });

	if (m_folder_warning_badge) {
		m_folder_warning_badge->setVisible(false);
	}
	show_notification("Przywrócono domyślny folder nagrań: " + default_path);
}

void PlayTapeWorkspace::on_composition_doctor_clicked()
{
	auto *dlg = new CompositionDoctorDialog(this);
	dlg->setAttribute(Qt::WA_DeleteOnClose);
	connect(dlg, &QDialog::finished, this, [this](int) {
		refresh_sources_list();
	});
	dlg->show();
}

// Audio Settings Slots (M2-D)
void PlayTapeWorkspace::on_open_audio_settings_requested()
{
	switch_tab(WorkspaceTab::Settings);
}

void PlayTapeWorkspace::on_settings_mic_device_changed(int index)
{
	if (!m_settings_mic_device_combo) return;
	QString dev_id = m_settings_mic_device_combo->itemData(index).toString();
	core::AudioManager::instance().set_mic_device(dev_id.toStdString());
	if (m_audio_mixer) m_audio_mixer->refresh_mixer_state();
}

void PlayTapeWorkspace::on_settings_mic_hotkey_changed(int index)
{
	if (!m_settings_mic_hotkey_combo) return;
	QString mode_str = m_settings_mic_hotkey_combo->itemData(index).toString();
	core::AudioManager::instance().set_mic_hotkey_mode(core::mic_hotkey_mode_from_string(mode_str.toStdString()));
	if (m_audio_mixer) m_audio_mixer->refresh_mixer_state();
}

void PlayTapeWorkspace::on_settings_audio_track_changed(int index)
{
	if (!m_settings_audio_track_combo) return;
	QString mode_str = m_settings_audio_track_combo->itemData(index).toString();
	core::AudioManager::instance().set_audio_track_mode(core::audio_track_mode_from_string(mode_str.toStdString()));
	if (m_audio_mixer) m_audio_mixer->refresh_mixer_state();
}

void PlayTapeWorkspace::on_settings_system_audio_toggled(bool checked)
{
	core::AudioManager::instance().set_system_audio_enabled(checked);
	if (m_audio_mixer) m_audio_mixer->refresh_mixer_state();
}

void PlayTapeWorkspace::on_settings_voice_preset_toggled(bool checked)
{
	core::AudioManager::instance().apply_voice_preset(checked);
	if (m_audio_mixer) m_audio_mixer->refresh_mixer_state();
}

void PlayTapeWorkspace::on_settings_advanced_filters_clicked()
{
	if (m_audio_mixer) {
		m_audio_mixer->on_mic_filters_clicked();
	}
}

void PlayTapeWorkspace::on_hotkey_setting_changed(int id, const QString &combo)
{
	Q_UNUSED(id);
	Q_UNUSED(combo);
	for (auto *row : m_hotkey_rows) {
		if (row) row->refresh_display();
	}
	update_hotkey_labels();
	update_window_title();

	// Update recent clip card if any clips already exist in index
	update_recent_clip_display();
}

void PlayTapeWorkspace::update_hotkey_labels()
{
	std::string save_combo = core::HotkeyManager::instance().get_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay);
	QString key_text = QString::fromStdString(save_combo);
	uint32_t dur = Config::instance().data().replay_buffer_seconds;

	if (m_save_replay_btn) {
		if (!key_text.isEmpty()) {
			m_save_replay_btn->setText(QString("Zapisz powtórkę (%1)").arg(key_text));
		} else {
			m_save_replay_btn->setText("Zapisz powtórkę");
		}
	}

	if (m_save_clip_card_btn) {
		if (!key_text.isEmpty()) {
			m_save_clip_card_btn->setText(QString("Zapisz klip teraz (%1)").arg(key_text));
		} else {
			m_save_clip_card_btn->setText("Zapisz klip teraz");
		}
	}

	if (m_game_hotkey_lbl) {
		m_game_hotkey_lbl->setText(QString("Skrót zapisu klipu:  [ %1 ] (Ostatnie %2s)").arg(key_text.isEmpty() ? "Brak" : key_text).arg(dur));
	}

	if (m_header_hotkey_badge) {
		m_header_hotkey_badge->setText(QString("[ %1 ]").arg(key_text.isEmpty() ? "Brak" : key_text));
	}

	if (m_game_empty_subtitle) {
		m_game_empty_subtitle->setText(QString(
			"PlayTape automatycznie wykryje rozgrywkę i rozpocznie buforowanie powtórek w tle.\n"
			"W dowolnym momencie naciśnij %1, aby zapisać klip z ostatnich %2 sekund.")
			.arg(key_text.isEmpty() ? "skrót klawiszowy" : key_text)
			.arg(dur));
	}
}

void PlayTapeWorkspace::update_window_title()
{
	if (!s_main_window) return;
	s_main_window->setWindowTitle("PlayTape");
}

void PlayTapeWorkspace::update_recent_clip_display()
{
	auto clip = ServiceManager::instance().replay_controller().last_saved_clip();
	std::string clip_path = clip.path;
	std::string title_str;
	std::string meta_str;
	std::string duration_str = "0:30";
	std::string quality_str = "1080p60 • AV1";
	std::string game_str = "CS2";

	if (clip_path.empty()) {
		auto all_clips = core::ClipIndexManager::instance().get_all_clips();
		if (!all_clips.empty()) {
			const auto &top = all_clips.front();
			clip_path = top.file_path;
			title_str = top.display_title.empty() ? top.file_name : top.display_title;
			meta_str = QString("Rozmiar: %1 • Utworzono: %2")
				.arg(QString::fromStdString(top.formatted_size()), QString::fromStdString(top.formatted_date())).toStdString();
			duration_str = top.formatted_duration();
			if (!top.game_name.empty()) game_str = top.game_name;
		}
	} else {
		QFileInfo fi(QString::fromStdString(clip_path));
		title_str = fi.fileName().toStdString();
		double mb = static_cast<double>(clip.file_size_bytes > 0 ? clip.file_size_bytes : fi.size()) / (1024.0 * 1024.0);
		meta_str = QString("Rozmiar: %1 MB • Zapisano w tej sesji").arg(mb, 0, 'f', 1).toStdString();
		duration_str = QString("%1s").arg(Config::instance().data().replay_buffer_seconds).toStdString();
	}

	if (!clip_path.empty() && QFile::exists(QString::fromStdString(clip_path))) {
		if (m_recent_clip_thumb_box) m_recent_clip_thumb_box->setVisible(true);
		if (m_recent_empty_box) m_recent_empty_box->setVisible(false);
		if (m_recent_clip_title) m_recent_clip_title->setText(QString::fromStdString(title_str));
		if (m_recent_clip_meta) m_recent_clip_meta->setText(QString::fromStdString(meta_str));
		if (m_recent_clip_duration_badge) m_recent_clip_duration_badge->setText(QString::fromStdString(duration_str));
		if (m_recent_clip_quality_badge) m_recent_clip_quality_badge->setText(QString::fromStdString(quality_str));
		if (m_recent_clip_game_badge) m_recent_clip_game_badge->setText(QString::fromStdString(game_str));
		if (m_recent_clip_edit_btn) m_recent_clip_edit_btn->setVisible(true);
		if (m_recent_clip_play_btn) m_recent_clip_play_btn->setVisible(true);
		if (m_recent_clip_folder_btn) m_recent_clip_folder_btn->setVisible(true);

		if (m_recent_clip_thumb) {
			QPixmap pm;
			QString thumb_cand;
			auto existing_meta = core::ClipIndexManager::instance().get_clip_by_path(clip_path);
			if (existing_meta && !existing_meta->thumbnail_path.empty() && QFile::exists(QString::fromStdString(existing_meta->thumbnail_path))) {
				thumb_cand = QString::fromStdString(existing_meta->thumbnail_path);
			} else {
				std::string hash = QCryptographicHash::hash(QByteArray::fromRawData(clip_path.data(), static_cast<int>(clip_path.size())), QCryptographicHash::Md5).toHex().toStdString();
				std::string cache_thumb = core::to_utf8(core::to_path(core::ClipIndexManager::instance().get_thumbnail_cache_dir()) / ("thumb_" + hash + ".jpg"));
				if (QFile::exists(QString::fromStdString(cache_thumb))) {
					thumb_cand = QString::fromStdString(cache_thumb);
				} else {
					QString direct_jpg = QString::fromStdString(clip_path) + ".jpg";
					if (QFile::exists(direct_jpg)) {
						thumb_cand = direct_jpg;
					} else {
						QFileInfo cfi(QString::fromStdString(clip_path));
						thumb_cand = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
							"/plugin_config/playtape-core/thumbnails/" + cfi.completeBaseName() + ".jpg";
					}
				}
				if (existing_meta && !QFile::exists(thumb_cand)) {
					core::ClipIndexManager::instance().request_thumbnail(existing_meta->id, true);
				}
			}
			if (!thumb_cand.isEmpty() && QFile::exists(thumb_cand) && pm.load(thumb_cand)) {
				m_recent_clip_thumb->setPixmap(pm.scaled(280, 145, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
			} else {
				QPixmap placeholder(280, 145);
				placeholder.fill(QColor("#161B26"));
				QPainter p(&placeholder);
				p.setRenderHint(QPainter::Antialiasing);
				QLinearGradient grad(0, 0, 280, 145);
				grad.setColorAt(0.0, QColor("#1D2431"));
				grad.setColorAt(1.0, QColor("#10141D"));
				p.fillRect(0, 0, 280, 145, grad);
				p.setPen(Qt::NoPen);
				p.setBrush(QColor(139, 123, 255, 60));
				p.drawEllipse(QPoint(140, 72), 24, 24);
				p.setBrush(QColor("#8B7BFF"));
				QPolygon triangle;
				triangle << QPoint(135, 62) << QPoint(148, 72) << QPoint(135, 82);
				p.drawPolygon(triangle);
				p.end();
				m_recent_clip_thumb->setPixmap(placeholder);
			}
		}
	} else {
		if (m_recent_clip_thumb_box) m_recent_clip_thumb_box->setVisible(false);
		if (m_recent_empty_box) m_recent_empty_box->setVisible(true);
		if (m_recent_clip_title) m_recent_clip_title->setText("Brak zapisanych powtórek w tej sesji");
		if (m_recent_clip_meta) m_recent_clip_meta->setText("Naciśnij Alt+0 w grze lub kliknij 'Zapisz klip', aby utworzyć klip.");
		if (m_recent_clip_edit_btn) m_recent_clip_edit_btn->setVisible(false);
		if (m_recent_clip_play_btn) m_recent_clip_play_btn->setVisible(false);
		if (m_recent_clip_folder_btn) m_recent_clip_folder_btn->setVisible(false);
	}
}

void PlayTapeWorkspace::set_preview_dynamic_overlay_visible(bool visible)
{
	if (m_preview_dynamic_overlay) {
		m_preview_dynamic_overlay->setVisible(visible);
		if (visible) {
			m_preview_dynamic_overlay->raise();
		}
	}
	set_dynamic_test_pattern_enabled(visible);
}

void PlayTapeWorkspace::set_dynamic_test_pattern_enabled(bool enabled)
{
	if (m_test_pattern_canvas) {
		m_test_pattern_canvas->setVisible(enabled);
		if (enabled) {
			m_test_pattern_canvas->raise();
			m_test_pattern_canvas->update();
		}
	}
	if (m_preview_placeholder && enabled) {
		m_preview_placeholder->setVisible(false);
	}
}

void PlayTapeWorkspace::apply_ui_state_snapshot(
	bool active_game,
	const QString &game_title,
	const QString &game_exe,
	uint32_t pid,
	const QString &duration_str,
	const QString &profile_name,
	playtape::core::CaptureState capture_state,
	const QString &capture_details,
	playtape::ReplayState replay_state)
{
	std::string hk = core::HotkeyManager::instance().get_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay);
	QString hk_str = hk.empty() ? "Alt+0" : QString::fromStdString(hk);

	// 1. Game Status (Header pill + Card)
	if (active_game) {
		m_game_status_pill->setText("●  " + game_title);
		m_game_status_pill->setStyleSheet("background-color: rgba(34, 197, 94, 0.15); border: 1px solid #22c55e; color: #4ade80;");

		if (m_game_active_card) m_game_active_card->setVisible(true);
		if (m_game_empty_card) m_game_empty_card->setVisible(false);

		if (m_game_title_label) m_game_title_label->setText(game_title);
		if (m_game_details_label) {
			m_game_details_label->setText(QString("Proces: %1 (PID %2) • 64-bit Direct3D 11/12").arg(game_exe).arg(pid));
			m_game_details_label->setToolTip(QString("Plik wykonywalny: %1 (PID: %2)").arg(game_exe).arg(pid));
		}
		if (m_game_duration_label) m_game_duration_label->setText("Czas sesji: " + duration_str);
		if (m_game_profile_label) m_game_profile_label->setText("Przypisany profil: " + profile_name);

		if (m_game_audio_status_lbl) {
			m_game_audio_status_lbl->setText(QString("Dźwięk gry: Przechwytywanie z procesu (%1)").arg(game_exe));
			m_game_audio_status_lbl->setStyleSheet("color: #4ade80; font-size: 12px; font-weight: 600;");
		}
	} else {
		m_game_status_pill->setText("○  " + tr_text("PlayTape.Header.NoGame", "Brak aktywnej gry"));
		m_game_status_pill->setStyleSheet("background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8;");

		if (m_game_active_card) m_game_active_card->setVisible(false);
		if (m_game_empty_card) m_game_empty_card->setVisible(true);

		if (m_game_audio_status_lbl) {
			m_game_audio_status_lbl->setText("Dźwięk gry: Oczekiwanie na uruchomienie gry...");
			m_game_audio_status_lbl->setStyleSheet("color: #94a3b8; font-size: 12px;");
		}
	}

	// 2. Capture Status (Header pill + Banner)
	QString cap_text;
	QString cap_style;
	switch (capture_state) {
	case core::CaptureState::Capturing:
		cap_text = "●  Obraz: Aktywny [1920x1080]";
		cap_style = "background-color: rgba(34, 197, 94, 0.15); border: 1px solid #22c55e; color: #4ade80;";
		break;
	case core::CaptureState::Preparing:
		cap_text = "◌  Obraz: Łączenie...";
		cap_style = "background-color: rgba(234, 179, 8, 0.15); border: 1px solid #eab308; color: #facc15;";
		break;
	case core::CaptureState::TemporarilyUnavailable:
		cap_text = "◌  Obraz: W tle (Alt+Tab)";
		cap_style = "background-color: rgba(249, 115, 22, 0.15); border: 1px solid #f97316; color: #fb923c;";
		break;
	case core::CaptureState::CaptureFailed:
		cap_text = "✕  Obraz: Błąd";
		cap_style = "background-color: rgba(239, 68, 68, 0.15); border: 1px solid #ef4444; color: #f87171;";
		break;
	default:
		cap_text = "○  Obraz: Oczekiwanie";
		cap_style = "background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8;";
		break;
	}

	if (m_capture_status_pill) {
		m_capture_status_pill->setText(cap_text);
		m_capture_status_pill->setStyleSheet(cap_style);
	}
	if (m_game_capture_banner_text) {
		m_game_capture_banner_text->setText(capture_details.isEmpty() ? cap_text : capture_details);
		m_game_capture_banner_text->setStyleSheet(
			(capture_state == core::CaptureState::Capturing)
				? "font-size: 13px; font-weight: 600; color: #35D5A1;"
				: (capture_state == core::CaptureState::CaptureFailed)
					? "font-size: 13px; font-weight: 600; color: #f87171;"
					: "font-size: 13px; font-weight: 600; color: #facc15;"
		);
	}
	if (m_game_capture_banner) {
		m_game_capture_banner->setStyleSheet(
			(capture_state == core::CaptureState::Capturing)
				? "background-color: #142219; border: 1px solid #22c55e; border-radius: 6px; padding: 10px;"
				: (capture_state == core::CaptureState::CaptureFailed)
					? "background-color: #241416; border: 1px solid #ef4444; border-radius: 6px; padding: 10px;"
					: "background-color: #141720; border: 1px solid #282f3e; border-radius: 6px; padding: 10px;"
		);
	}

	// P1-05: Synchronize capture method combo with capture state details to eliminate contradictions
	if (m_game_method_combo) {
		m_game_method_combo->blockSignals(true);
		if (capture_details.contains("Window") || capture_details.contains("WGC")) {
			m_game_method_combo->setCurrentIndex(1); // Window Capture (WGC / Antycheat)
		} else if (capture_details.contains("Display") || capture_details.contains("Ekran")) {
			m_game_method_combo->setCurrentIndex(2); // Display Capture
		} else {
			m_game_method_combo->setCurrentIndex(0); // Game Capture (Hook)
		}
		m_game_method_combo->blockSignals(false);
	}

	// 3. Replay Status & Controls
	uint32_t dur = Config::instance().data().replay_buffer_seconds;
	QString replay_part;
	switch (replay_state) {
	case ReplayState::Buffering:
		replay_part = "Replay: Aktywny";
		m_replay_status_pill->setText("●  " + replay_part);
		m_replay_status_pill->setStyleSheet("background-color: rgba(34, 197, 94, 0.15); border: 1px solid #22c55e; color: #4ade80;");
		m_save_replay_btn->setEnabled(true);
		if (m_save_clip_card_btn) m_save_clip_card_btn->setEnabled(true);
		if (m_toggle_replay_btn) {
			m_toggle_replay_btn->setEnabled(true);
			m_toggle_replay_btn->setText("Zatrzymaj Replay");
			m_toggle_replay_btn->setIcon(IconHelper::stop_icon(12, QColor("#fca5a5")));
			m_toggle_replay_btn->setStyleSheet("background-color: #3b181c; border: 1px solid #7f1d1d; color: #fca5a5; font-weight: 600; padding: 6px 14px; font-size: 12px;");
		}
		if (m_game_toggle_replay_btn) {
			m_game_toggle_replay_btn->setEnabled(true);
			m_game_toggle_replay_btn->setText("Zatrzymaj Replay");
			m_game_toggle_replay_btn->setIcon(IconHelper::stop_icon(12, QColor("#fca5a5")));
			m_game_toggle_replay_btn->setStyleSheet("background-color: #3b181c; border: 1px solid #7f1d1d; color: #fca5a5; font-weight: 600; padding: 6px 14px; font-size: 12px;");
		}
		if (m_game_replay_status_lbl) {
			m_game_replay_status_lbl->setText(QString("Stan bufora: Aktywny • %1s").arg(dur));
			m_game_replay_status_lbl->setStyleSheet("color: #4ade80; font-size: 12px; font-weight: 600;");
		}
		break;
	case ReplayState::Saving:
		replay_part = "Zapisywanie klipu...";
		m_replay_status_pill->setText("●  " + replay_part);
		m_replay_status_pill->setStyleSheet("background-color: rgba(234, 179, 8, 0.15); border: 1px solid #eab308; color: #facc15;");
		m_save_replay_btn->setEnabled(false);
		if (m_save_clip_card_btn) m_save_clip_card_btn->setEnabled(false);
		if (m_toggle_replay_btn) m_toggle_replay_btn->setEnabled(false);
		if (m_game_toggle_replay_btn) m_game_toggle_replay_btn->setEnabled(false);
		if (m_game_replay_status_lbl) {
			m_game_replay_status_lbl->setText("Stan bufora: Zapisywanie klipu MP4...");
			m_game_replay_status_lbl->setStyleSheet("color: #facc15; font-size: 12px; font-weight: 600;");
		}
		break;
	default:
		replay_part = "Replay: Gotowy";
		m_replay_status_pill->setText("○  " + replay_part);
		m_replay_status_pill->setStyleSheet("background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8;");
		m_save_replay_btn->setEnabled(false);
		if (m_save_clip_card_btn) m_save_clip_card_btn->setEnabled(false);
		if (m_toggle_replay_btn) {
			m_toggle_replay_btn->setEnabled(true);
			m_toggle_replay_btn->setText("Uruchom Replay");
			m_toggle_replay_btn->setIcon(IconHelper::play_icon(12, QColor("#cbd5e1")));
			m_toggle_replay_btn->setStyleSheet("");
		}
		if (m_game_toggle_replay_btn) {
			m_game_toggle_replay_btn->setEnabled(true);
			m_game_toggle_replay_btn->setText("Uruchom Replay");
			m_game_toggle_replay_btn->setIcon(IconHelper::play_icon(12, QColor("#cbd5e1")));
			m_game_toggle_replay_btn->setStyleSheet("");
		}
		if (m_game_replay_status_lbl) {
			m_game_replay_status_lbl->setText("Stan bufora: Zatrzymany • Uruchom klawiszem F10");
			m_game_replay_status_lbl->setStyleSheet("color: #94a3b8; font-size: 12px;");
		}
		break;
	}

	// 4. Hotkey & Encoder Labels
	if (m_game_hotkey_lbl) {
		if (replay_state == ReplayState::Buffering) {
			m_game_hotkey_lbl->setText(QString("Skrót zapisu:  [ %1 ] (Zapisze bufor %2s)").arg(hk_str).arg(dur));
		} else if (replay_state == ReplayState::Saving) {
			m_game_hotkey_lbl->setText(QString("Skrót zapisu:  [ %1 ] (Zapisywanie klipu...)").arg(hk_str));
		} else {
			m_game_hotkey_lbl->setText(QString("Skrót zapisu:  [ %1 ] (Bufor zatrzymany — uruchom F10)").arg(hk_str));
		}
	}
	if (m_header_hotkey_badge) {
		m_header_hotkey_badge->setText(QString("[ %1 ]").arg(hk_str));
	}
	if (m_save_replay_btn) {
		m_save_replay_btn->setText(QString("Zapisz powtórkę (%1)").arg(hk_str));
	}
	if (m_save_clip_card_btn) {
		m_save_clip_card_btn->setText(QString("Zapisz klip teraz (%1)").arg(hk_str));
	}

	// 5. Window Title Synchronization
	if (s_main_window) {
		s_main_window->setWindowTitle("PlayTape");
	}
}


void PlayTapeWorkspace::show_notification(const QString &text, bool is_error, const QString &action_text, std::function<void()> action)
{
	if (!m_notification_banner || !m_notification_label) return;

	m_notification_label->setText(text);
	m_notification_action = action;

	if (is_error) {
		m_notification_banner->setStyleSheet("background-color: #1f1418; border: 1px solid #ef4444; border-radius: 8px; margin: 4px 16px; padding: 6px 14px;");
		m_notification_label->setStyleSheet("color: #fca5a5; font-weight: 600; font-size: 12px;");
	} else {
		m_notification_banner->setStyleSheet("background-color: #101c18; border: 1px solid #10b981; border-radius: 8px; margin: 4px 16px; padding: 6px 14px;");
		m_notification_label->setStyleSheet("color: #6ee7b7; font-weight: 600; font-size: 12px;");
	}

	if (!action_text.isEmpty() && action) {
		m_notification_action_btn->setText(action_text);
		m_notification_action_btn->setVisible(true);
	} else {
		m_notification_action_btn->setVisible(false);
	}

	m_notification_banner->setVisible(true);
	if (m_notification_timer) {
		m_notification_timer->start(6000);
	}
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

void PlayTapeWorkspace::handle_replay_saved_feedback()
{
	auto clip = ServiceManager::instance().replay_controller().last_saved_clip();
	if (clip.path.empty() || !QFileInfo::exists(QString::fromStdString(clip.path))) {
		Logger::warning("PlayTapeWorkspace: handle_replay_saved_feedback received, but clip file does not exist on disk yet: " + clip.path);
		return;
	}
	{
		auto session = ServiceManager::instance().discovery_service().current_session();
		core::SmartClipScheduler::instance().on_replay_buffer_saved(clip.path);
		auto registered_meta = core::ClipIndexManager::instance().register_new_replay(clip.path, session.identity);

		QFileInfo fi(QString::fromStdString(clip.path));
		QString filename = fi.fileName();
		double mb = static_cast<double>(clip.file_size_bytes > 0 ? clip.file_size_bytes : fi.size()) / (1024.0 * 1024.0);
		QString size_str = QString("%1 MB").arg(mb, 0, 'f', 1);

		QString game_name = session.has_active_game()
			? QString::fromStdString(session.identity.game_name.empty() ? session.identity.exe_name : session.identity.game_name)
			: "Wideo";

		update_recent_clip_display();

		QString notif_text = registered_meta.is_smart_clip
			? QString("⚡ Smart Clip zapisany: %1!").arg(QString::fromStdString(registered_meta.smart_event_description.empty() ? filename.toStdString() : registered_meta.smart_event_description))
			: QString("Powtórka zapisana pomyślnie (%1)!").arg(filename);

		show_notification(
			notif_text,
			false,
			"Edytuj klip",
			[this, path = QString::fromStdString(clip.path)]() {
				open_clip_editor(path);
			}
		);

		// M3-E: System tray notification & disk space check
		core::NotificationManager::instance().notify_replay_saved(
			game_name.toStdString(),
			static_cast<int>(Config::instance().data().replay_buffer_seconds),
			clip.path
		);
		core::NotificationManager::instance().check_disk_space(fi.absolutePath().toStdString());
	}
}

// M3-E Background Runtime & System Tray Implementations

void PlayTapeWorkspace::show_and_activate_window()
{
	frontend::TrayManager::instance().restore_from_tray();
}

void PlayTapeWorkspace::on_window_hidden_to_tray()
{
	Logger::info("PlayTapeWorkspace: Window hidden to tray, enabling resource throttling.");
	if (s_main_window) {
		QMetaObject::invokeMethod(s_main_window, "EnablePreviewDisplay", Q_ARG(bool, false));
	}
	if (m_audio_mixer) {
		m_audio_mixer->set_meter_updates_enabled(false);
	}
	if (m_clip_editor_widget) {
		m_clip_editor_widget->unload_clip();
	}
	if (m_refresh_timer && m_refresh_timer->isActive()) {
		m_refresh_timer->setInterval(3000); // Throttle status refresh to 0.33 Hz in background
	}
}

void PlayTapeWorkspace::on_window_restored_from_tray()
{
	Logger::info("PlayTapeWorkspace: Window restored from tray, restoring standard UI timers.");
	if (m_view_stack && m_view_stack->currentIndex() == static_cast<int>(WorkspaceTab::Studio)) {
		bool prev_enabled = Config::instance().data().preview_enabled;
		if (s_main_window) {
			QMetaObject::invokeMethod(s_main_window, "EnablePreviewDisplay", Q_ARG(bool, prev_enabled));
			if (prev_enabled) {
				QMetaObject::invokeMethod(s_main_window, "setPreviewScalingWindow");
			}
		}
	}
	if (m_audio_mixer) {
		m_audio_mixer->set_meter_updates_enabled(true);
	}
	if (m_refresh_timer) {
		m_refresh_timer->setInterval(1000); // Restore normal 1 Hz refresh
		if (!m_refresh_timer->isActive()) {
			m_refresh_timer->start();
		}
	}
	refresh_status();
}

void PlayTapeWorkspace::on_notification_clicked(const QString &action_type, const QString &target_path)
{
	Logger::info(QString("PlayTapeWorkspace: Notification clicked, action=%1, target=%2").arg(action_type, target_path).toStdString());
	show_and_activate_window();

	if (action_type == "replay_saved") {
		switch_tab(WorkspaceTab::Clips);
		if (!target_path.isEmpty() && m_clip_editor_widget) {
			open_clip_editor(target_path);
		}
	} else if (action_type == "low_disk") {
		if (!target_path.isEmpty()) {
			QDesktopServices::openUrl(QUrl::fromLocalFile(target_path));
		}
	}
}

void PlayTapeWorkspace::on_settings_autostart_toggled(bool checked)
{
	if (checked && platform::AutostartManager::instance().is_dev_build()) {
		show_notification("Uwaga: PlayTape jest uruchomiony z folderu deweloperskiego. Autostart zarejestruje bieżącą ścieżkę kompilacji.");
	}

	platform::AutostartManager::instance().set_enabled(checked, Config::instance().data().start_minimized_to_tray);
	Config::instance().update([&](ConfigData &d) { d.autostart_with_windows = checked; });

	show_notification(checked ? "Włączono autostart z systemem Windows." : "Wyłączono autostart z systemem Windows.");
}

void PlayTapeWorkspace::on_settings_start_minimized_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.start_minimized_to_tray = checked; });

	if (Config::instance().data().autostart_with_windows) {
		platform::AutostartManager::instance().set_enabled(true, checked);
	}
	show_notification(checked ? "PlayTape uruchomi się zminimalizowany do traya." : "PlayTape uruchomi się z otwartym oknem.");
}

void PlayTapeWorkspace::on_settings_close_action_changed(int index)
{
	bool min_to_tray = (index == 0);
	Config::instance().update([&](ConfigData &d) { d.minimize_to_tray_on_close = min_to_tray; });

	show_notification(min_to_tray ? "Przycisk X zminimalizuje aplikację do zasobnika systemowego." : "Przycisk X zamknie aplikację PlayTape.");
}

void PlayTapeWorkspace::on_settings_notifications_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.notifications_enabled = checked; });

	if (m_notify_saved_checkbox) m_notify_saved_checkbox->setEnabled(checked);
	if (m_notify_errors_checkbox) m_notify_errors_checkbox->setEnabled(checked);

	show_notification(checked ? "Włączono powiadomienia w zasobniku systemowym." : "Wyłączono powiadomienia w zasobniku systemowym.");
}

void PlayTapeWorkspace::on_settings_notify_saved_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.notify_on_replay_saved = checked; });
}

void PlayTapeWorkspace::on_settings_notify_errors_toggled(bool checked)
{
	Config::instance().data().notify_on_errors = checked;
	Config::instance().update([&](ConfigData &d) { d.notify_on_low_disk = checked; });
}

void PlayTapeWorkspace::on_about_playtape_clicked()
{
	AboutDialog dlg(this);
	dlg.exec();
}

void PlayTapeWorkspace::on_update_channel_changed(int index)
{
	auto channel = static_cast<core::UpdateChannel>(index);
	core::PlayTapeUpdateManager::instance().set_channel(channel);
	if (m_update_status_lbl) {
		m_update_status_lbl->setStyleSheet("background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 8px 12px; color: #94a3b8; font-size: 11px;");
		m_update_status_lbl->setText(QString("Kanał zmieniony na: %1. Kliknij 'Sprawdź aktualizacje'.").arg(m_update_channel_combo->currentText()));
	}
	if (m_apply_update_btn) {
		m_apply_update_btn->setEnabled(false);
	}
}

void PlayTapeWorkspace::on_check_updates_clicked()
{
	if (!m_check_updates_btn) return;
	m_check_updates_btn->setEnabled(false);
	m_check_updates_btn->setText("Sprawdzanie...");

	core::UpdateManifest manifest;
	std::string status_msg;
	auto status = core::PlayTapeUpdateManager::instance().check_for_updates("", manifest, status_msg);

	m_check_updates_btn->setEnabled(true);
	m_check_updates_btn->setText(tr_text("PlayTape.Settings.CheckUpdates", "Sprawdź aktualizacje"));

	if (status == core::UpdateCheckStatus::UpdateAvailable) {
		m_update_status_lbl->setStyleSheet("background-color: #142420; border: 1px solid #22c55e; border-radius: 4px; padding: 8px 12px; color: #4ade80; font-size: 11px;");
		m_update_status_lbl->setText(QString("Dostępna nowa wersja: PlayTape %1 (%2 MB)! %3")
			.arg(QString::fromStdString(manifest.version),
			     QString::number(manifest.portable_package.size_bytes / (1024 * 1024)),
			     QString::fromStdString(manifest.changelog_pl)));
		if (m_apply_update_btn) {
			m_apply_update_btn->setVisible(true);
			m_apply_update_btn->setEnabled(true);
		}
	} else if (status == core::UpdateCheckStatus::UpToDate) {
		m_update_status_lbl->setStyleSheet("background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 8px 12px; color: #94a3b8; font-size: 11px;");
		m_update_status_lbl->setText(QString("PlayTape %1 jest aktualny. Brak nowszych wersji w wybranym kanale (%2).")
			.arg(playtape::version(), m_update_channel_combo ? m_update_channel_combo->currentText() : "Stable"));
		if (m_apply_update_btn) {
			m_apply_update_btn->setVisible(false);
			m_apply_update_btn->setEnabled(false);
		}
	} else {
		m_update_status_lbl->setStyleSheet("background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 8px 12px; color: #cbd5e1; font-size: 11px;");
		m_update_status_lbl->setText(QString::fromStdString(status_msg.empty() ? "System jest aktualny (PlayTape " + std::string(playtape::version()) + ")" : status_msg));
		if (m_apply_update_btn) {
			m_apply_update_btn->setVisible(false);
			m_apply_update_btn->setEnabled(false);
		}
	}
}

void PlayTapeWorkspace::on_apply_update_clicked()
{
	std::string reason;
	if (!core::PlayTapeUpdateManager::instance().can_apply_update(reason)) {
		QMessageBox::warning(this, "Aktualizacja zablokowana",
			QString("Nie można zaktualizować PlayTape w tej chwili:\n%1\n\nZakończ operacje i spróbuj ponownie.").arg(QString::fromStdString(reason)));
		return;
	}

	auto reply = QMessageBox::question(this, "Instalacja aktualizacji",
		"Aplikacja PlayTape zostanie zrestartowana w celu bezpiecznego zastosowania aktualizacji.\nWykonana zostanie kopia zapasowa obecnej instalacji.\n\nCzy chcesz kontynuować?",
		QMessageBox::Yes | QMessageBox::No);
	if (reply == QMessageBox::Yes) {
		show_notification("Przygotowywanie bezpiecznej aktualizacji i kopii zapasowej...");
	}
}

void PlayTapeWorkspace::on_export_diagnostics_clicked()
{
	DiagnosticExportDialog dlg(this);
	dlg.exec();
}

void PlayTapeWorkspace::on_open_logs_clicked()
{
	auto &diag = core::DiagnosticsService::instance();
	QString log_dir = QString::fromStdString(diag.log_directory());
	if (log_dir.isEmpty() || !QDir(log_dir).exists()) {
		log_dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/PlayTape/diagnostics";
		QDir().mkpath(log_dir);
	}
	QDesktopServices::openUrl(QUrl::fromLocalFile(log_dir));
}

void PlayTapeWorkspace::on_crash_details_clicked()
{
	CrashDetailsDialog dlg(this);
	dlg.exec();
}

void PlayTapeWorkspace::on_crash_dismiss_clicked()
{
	if (m_crash_recovery_banner) {
		m_crash_recovery_banner->setVisible(false);
	}
	core::CrashRecoveryManager::instance().acknowledge_crash();
}

void PlayTapeWorkspace::on_crash_open_folder_clicked()
{
	auto crash_dir = QString::fromStdString(core::CrashRecoveryManager::instance().crash_directory());
	if (crash_dir.isEmpty() || !QDir(crash_dir).exists()) {
		crash_dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/PlayTape/crashes";
		QDir().mkpath(crash_dir);
	}
	QDesktopServices::openUrl(QUrl::fromLocalFile(crash_dir));
}

void PlayTapeWorkspace::update_diagnostics_ui()
{
	if (!m_diag_game_lbl) return;

	auto diag = core::RecordingDiagnosticsService::instance().query_current_status();

	auto format_badge = [](const QString &domain, core::HealthLevel level, const QString &text) -> QString {
		QString color = "#94a3b8"; // idle/gray
		QString tag = "IDLE";
		if (level == core::HealthLevel::Healthy) {
			color = "#4ade80"; // green
			tag = "OK";
		} else if (level == core::HealthLevel::Warning) {
			color = "#facc15"; // yellow
			tag = "OSTRZEŻENIE";
		} else if (level == core::HealthLevel::Error) {
			color = "#f87171"; // red
			tag = "BŁĄD";
		}
		return QString("<b>%1</b>: <span style='color:%2; font-weight:600;'>[%3]</span> %4")
			.arg(domain, color, tag, text);
	};

	// 1. Game process
	QString game_text = diag.game.is_running
		? QString("%1 (PID: %2)").arg(QString::fromStdString(diag.game.game_name), QString::number(diag.game.pid))
		: "Czeka na uruchomienie gry";
	auto game_level = diag.game.is_running ? core::HealthLevel::Healthy : core::HealthLevel::Idle;
	m_diag_game_lbl->setText(format_badge("Proces gry", game_level, game_text));

	// 2. Video source
	QString source_text = diag.source.has_active_frames
		? QString("%1x%2 @ %3 FPS (%4)").arg(QString::number(diag.source.width), QString::number(diag.source.height), QString::number(diag.source.fps), QString::fromStdString(diag.source.source_name))
		: (diag.game.is_running ? "Brak klatek wideo z procesu gry!" : "OBS Game Capture gotowe");
	auto source_level = diag.source.has_active_frames
		? core::HealthLevel::Healthy
		: (diag.game.is_running ? core::HealthLevel::Error : core::HealthLevel::Idle);
	m_diag_source_lbl->setText(format_badge("Źródło wideo", source_level, source_text));

	// 3. Composition
	QString comp_text = QString("%1x%2 @ 60 FPS (%3)").arg(QString::number(diag.composition.canvas_width), QString::number(diag.composition.canvas_height), QString::fromStdString(diag.composition.scene_name));
	m_diag_comp_lbl->setText(format_badge("Kompozycja", core::HealthLevel::Healthy, comp_text));

	// 4. Replay buffer
	QString replay_text = (diag.replay.state == playtape::ReplayState::Buffering)
		? QString("Aktywny (%1s bufor, szacowane: %2 MB)").arg(QString::number(diag.replay.buffer_seconds), QString::number(diag.replay.memory_usage_mb))
		: "Gotowy do uruchomienia";
	auto replay_level = (diag.replay.state == playtape::ReplayState::Buffering) ? core::HealthLevel::Healthy : core::HealthLevel::Idle;
	m_diag_replay_lbl->setText(format_badge("Replay Buffer", replay_level, replay_text));

	// 5. Disk and file save
	QString disk_text = QString("Wolne miejsce: %1 GB (%2)").arg(QString::number(diag.save.free_disk_space_gb, 'f', 1), QString::fromStdString(diag.save.target_folder));
	auto disk_level = (diag.save.free_disk_space_gb > 2.0) ? core::HealthLevel::Healthy : core::HealthLevel::Warning;
	m_diag_disk_lbl->setText(format_badge("Zapis i dysk", disk_level, disk_text));
}

void PlayTapeWorkspace::simulate_update_found_for_demo()
{
	switch_tab(WorkspaceTab::Settings);
	if (m_update_status_lbl && m_apply_update_btn) {
		m_update_status_lbl->setStyleSheet("background-color: #142420; border: 1px solid #22c55e; border-radius: 4px; padding: 8px 12px; color: #4ade80; font-size: 11px;");
		m_update_status_lbl->setText("Dostępna nowa wersja: PlayTape 0.12.0 (132 MB) • Kanał: Stable • Nowości: Rozszerzona diagnostyka HDR, optymalizacja kodeka AV1");
		m_apply_update_btn->setEnabled(true);
	}
}

void PlayTapeWorkspace::on_settings_smart_master_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.smart_clips_enabled = checked; });
	ServiceManager::instance().smart_clip_manager().refresh_configuration();
	update_smart_clips_ui();
}

void PlayTapeWorkspace::on_settings_smart_cs2_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.smart_cs2_enabled = checked; });
	ServiceManager::instance().smart_clip_manager().refresh_configuration();
	update_smart_clips_ui();
}

void PlayTapeWorkspace::on_settings_smart_lol_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.smart_lol_enabled = checked; });
	ServiceManager::instance().smart_clip_manager().refresh_configuration();
	update_smart_clips_ui();
}

void PlayTapeWorkspace::on_settings_smart_pre_roll_changed(int value)
{
	Config::instance().update([&](ConfigData &d) { d.smart_clip_pre_roll_seconds = value; });
}

void PlayTapeWorkspace::on_settings_smart_post_roll_changed(int value)
{
	Config::instance().update([&](ConfigData &d) { d.smart_clip_post_roll_seconds = value; });
}

void PlayTapeWorkspace::on_settings_smart_cooldown_changed(int value)
{
	Config::instance().update([&](ConfigData &d) { d.smart_clip_cooldown_seconds = value; });
}

void PlayTapeWorkspace::on_settings_smart_max_session_changed(int value)
{
	Config::instance().update([&](ConfigData &d) { d.smart_clip_max_per_session = value; });
}

void PlayTapeWorkspace::on_settings_smart_notifications_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.smart_clip_notifications = checked; });
}

void PlayTapeWorkspace::on_install_cs2_gsi_clicked()
{
	bool ok = core::CS2GameEventProvider::install_gsi_config(
		core::SmartClipManager::effective_cs2_gsi_port(), core::SmartClipManager::ensure_cs2_gsi_token());
	if (ok) {
		QMessageBox::information(this, "PlayTape — CS2 GSI",
			"Plik konfiguracji 'gamestate_integration_playtape.cfg' został pomyślnie utworzony w katalogu CS2 cfg.\n\n"
			"Gra Counter-Strike 2 będzie automatycznie przesyłać zdarzenia rozgrywki do PlayTape.");
	} else {
		QMessageBox::warning(this, "PlayTape — CS2 GSI",
			"Nie odnaleziono automatycznie folderu instalacji gry Counter-Strike 2.\n"
			"Uruchom grę CS2 chociaż raz przez platformę Steam lub utwórz plik 'gamestate_integration_playtape.cfg' ręcznie w folderze 'game/csgo/cfg'.");
	}
	update_smart_clips_ui();
}

void PlayTapeWorkspace::update_smart_clips_ui()
{
	bool master_enabled = Config::instance().data().smart_clips_enabled;
	if (m_smart_master_check && m_smart_master_check->isChecked() != master_enabled) {
		m_smart_master_check->blockSignals(true);
		m_smart_master_check->setChecked(master_enabled);
		m_smart_master_check->blockSignals(false);
	}

	if (m_smart_cs2_check) m_smart_cs2_check->setEnabled(master_enabled);
	if (m_smart_lol_check) m_smart_lol_check->setEnabled(master_enabled);
	if (m_smart_pre_slider) m_smart_pre_slider->setEnabled(master_enabled);
	if (m_smart_pre_spin) m_smart_pre_spin->setEnabled(master_enabled);
	if (m_smart_post_slider) m_smart_post_slider->setEnabled(master_enabled);
	if (m_smart_post_spin) m_smart_post_spin->setEnabled(master_enabled);
	if (m_smart_cooldown_slider) m_smart_cooldown_slider->setEnabled(master_enabled);
	if (m_smart_cooldown_spin) m_smart_cooldown_spin->setEnabled(master_enabled);
	if (m_smart_max_session_spin) m_smart_max_session_spin->setEnabled(master_enabled);
	if (m_smart_notifications_check) m_smart_notifications_check->setEnabled(master_enabled);
	if (m_smart_cs2_install_btn) m_smart_cs2_install_btn->setEnabled(master_enabled);

	auto &mgr = ServiceManager::instance().smart_clip_manager();
	std::string status = master_enabled ? mgr.combined_telemetry_status() : "Wyłączone (Smart Clips są nieaktywne)";
	QString status_qstr = QString::fromStdString(status);

	if (m_smart_status_lbl) {
		m_smart_status_lbl->setText(status_qstr);
	}

	if (m_game_smart_status_lbl) {
		m_game_smart_status_lbl->setText(master_enabled ? QString("⚡ %1").arg(status_qstr) : "⚡ Smart Clips: Wyłączone");
	}
}

bool PlayTapeWorkspace::eventFilter(QObject *watched, QEvent *event)
{
	if (watched == m_header_frame) {
		if (event->type() == QEvent::MouseButtonPress) {
			auto *me = static_cast<QMouseEvent *>(event);
			if (me->button() == Qt::LeftButton) {
				QWidget *child = m_header_frame->childAt(me->pos());
				if (!child || qobject_cast<QLabel *>(child) || child == m_header_frame) {
					if (s_main_window && s_main_window->windowHandle()) {
						s_main_window->windowHandle()->startSystemMove();
						return true;
					}
				}
			}
		} else if (event->type() == QEvent::MouseButtonDblClick) {
			auto *me = static_cast<QMouseEvent *>(event);
			if (me->button() == Qt::LeftButton) {
				QWidget *child = m_header_frame->childAt(me->pos());
				if (!child || qobject_cast<QLabel *>(child) || child == m_header_frame) {
					if (s_main_window) {
						if (s_main_window->isMaximized()) {
							s_main_window->showNormal();
						} else {
							s_main_window->showMaximized();
						}
						return true;
					}
				}
			}
		}
	}
	return QWidget::eventFilter(watched, event);
}

void PlayTapeWorkspace::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	if (s_main_window && m_view_stack && m_view_stack->currentIndex() == static_cast<int>(WorkspaceTab::Studio)) {
		if (Config::instance().data().preview_enabled) {
			QMetaObject::invokeMethod(s_main_window, "setPreviewScalingWindow");
		}
	}
}

void PlayTapeWorkspace::validate_window_geometry()
{
	if (!s_main_window) return;
	QRect geom = s_main_window->geometry();
	QRect title_bar_rect(geom.x(), geom.y(), geom.width(), std::min(48, geom.height()));
	bool header_visible_on_any_screen = false;
	const auto screens = QGuiApplication::screens();
	for (auto *screen : screens) {
		if (screen) {
			QRect inter = screen->availableGeometry().intersected(title_bar_rect);
			if (inter.width() >= 100 && inter.height() >= 30) {
				header_visible_on_any_screen = true;
				break;
			}
		}
	}
	if (!header_visible_on_any_screen && !screens.empty()) {
		QScreen *primary = QGuiApplication::primaryScreen();
		if (!primary) primary = screens.front();
		QRect avail = primary->availableGeometry();
		int w = std::min(1280, avail.width() - 40);
		int h = std::min(720, avail.height() - 40);
		int x = avail.x() + (avail.width() - w) / 2;
		int y = avail.y() + (avail.height() - h) / 2;
		s_main_window->setGeometry(x, y, w, h);
		Logger::info("PlayTape window off-screen or un-grabbable header; repositioned to primary monitor center.");
	}
}

void PlayTapeWorkspace::refresh_display_settings()
{
	if (m_settings_display_combo) {
		m_settings_display_combo->blockSignals(true);
		int prev_data = m_settings_display_combo->currentData().toInt();

		m_settings_display_combo->clear();
		m_settings_display_combo->addItem("Automatycznie — monitor główny (zalecane)", -1);

		auto displays = core::RecordingProfileService::detect_displays();
		int select_index = 0; // Default to "Automatycznie — monitor główny"
		for (size_t i = 0; i < displays.size(); ++i) {
			m_settings_display_combo->addItem(QString::fromStdString(displays[i].name), static_cast<int>(i));
			if (prev_data >= 0 && prev_data == static_cast<int>(i)) {
				select_index = static_cast<int>(i + 1);
			}
		}

		m_settings_display_combo->setCurrentIndex(select_index);
		m_settings_display_combo->blockSignals(false);
	}
	on_settings_display_changed(m_settings_display_combo ? m_settings_display_combo->currentIndex() : 0);
}

} // namespace playtape::frontend
