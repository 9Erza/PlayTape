#include "playtape_workspace.hpp"
#include "frontend/replay_status_text.hpp"
#include "frontend/ui_tour.hpp"
#include "frontend/overlay_toast.hpp"
#include "frontend/first_run_wizard.hpp"
#include "core/release_check.hpp"
#include "playtape/logic/quality_preset.hpp"
#include "playtape/logic/clip_naming.hpp"
#include "playtape/logic/bookmarks.hpp"
#include "frontend/short_clip_trimmer.hpp"
#include "frontend/game_icon_cache.hpp"
#include "workspace_theme.hpp"
#include "tr_text.hpp"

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
#include "crash_details_dialog.hpp"
#include "delete_clip_dialog.hpp"
#include "views/settings/diagnostics_page.hpp"
#include "views/settings/audio_page.hpp"
#include "views/settings/application_page.hpp"
#include "views/settings/hotkeys_page.hpp"
#include "views/settings/smart_clips_page.hpp"
#include "views/settings/recording_page.hpp"
#include "views/clips_view.hpp"
#include "views/recent_clip_card.hpp"
#include "views/games_view.hpp"
#include "views/selected_source_card.hpp"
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
#include "../core/crash_recovery_manager.hpp"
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
#include <QDateTime>
#include <QFile>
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
		QMetaObject::invokeMethod(this, [this]() {
		if (m_smart_clips_page) {
			m_smart_clips_page->refresh_state();
		}
	}, Qt::QueuedConnection);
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
	QObject::connect(&core::NotificationManager::instance(), &core::NotificationManager::toast_requested,
			 [](const QString &text) { OverlayToast::show_message(text); });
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

	if (!args.contains("--ui-tour") && core::ReleaseChecker::instance().should_check_on_start()) {
		// REL-04 / DEC-6: opt-in, at most once a day, notification only.
		QObject::connect(&core::ReleaseChecker::instance(), &core::ReleaseChecker::finished,
				 [](int result, const QString &version, const QString &url, const QString &) {
					 if (result == static_cast<int>(core::ReleaseCheckResult::NewerAvailable)) {
						 core::NotificationManager::instance().notify_update_available(
							 version.toStdString(), url.toStdString());
					 }
				 });
		QTimer::singleShot(15000, []() { core::ReleaseChecker::instance().check_now(); });
	}

	if (!args.contains("--ui-tour") && !Config::instance().data().first_run_completed) {
		// UX-02: once, after the window is up.
		QTimer::singleShot(1200, []() {
			if (s_instance) s_instance->run_first_run_wizard();
		});
	}

	if (args.contains("--ui-tour")) {
		// T-06: automatic screenshots of every view, then a clean exit.
		const int idx = args.indexOf("--ui-tour");
		const QString out_dir = (idx + 1 < args.size() && !args.at(idx + 1).startsWith("--"))
						? args.at(idx + 1)
						: QDir::currentPath() + "/ui-tour";
		QTimer::singleShot(1500, [out_dir]() {
			if (s_instance && s_main_window) {
				run_ui_tour(s_instance, s_main_window, out_dir);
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
			if (s_instance && s_instance->m_diagnostics_page) {
				s_instance->m_diagnostics_page->export_diagnostics_dialog();
			}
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
			if (s_instance && s_instance->m_diagnostics_page) {
				s_instance->switch_tab(WorkspaceTab::Settings);
				s_instance->m_diagnostics_page->simulate_update_found();
			}
		});
	}

	if (args.contains("--demo-smart-settings")) {
		QTimer::singleShot(250, []() {
			if (s_instance) {
				s_instance->switch_tab(WorkspaceTab::Settings);
				if (s_instance->m_smart_clips_page) {
					s_instance->m_smart_clips_page->simulate_active_status();
				}
			}
		});
	}

	if (args.contains("--demo-smart-cs2")) {
		QTimer::singleShot(250, []() {
			if (s_instance) {
				s_instance->switch_tab(WorkspaceTab::Games);
				if (s_instance->m_games_view_page) {
					s_instance->m_games_view_page->set_smart_status(
						"⚡ Smart Clips: Połączono z CS2 GSI • Oczekiwanie na zdarzenia",
						"color: #4ade80; font-size: 12px; font-weight: 700;");
				}
			}
		});
	}

	if (args.contains("--demo-smart-lol")) {
		QTimer::singleShot(250, []() {
			if (s_instance) {
				s_instance->switch_tab(WorkspaceTab::Games);
				if (s_instance->m_games_view_page) {
					s_instance->m_games_view_page->set_smart_status(
						"⚡ Smart Clips: Połączono z Riot Live Client API (Eryk) • Oczekiwanie na zdarzenia",
						"color: #8178FF; font-size: 12px; font-weight: 700;");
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
				if (s_instance->m_games_view_page) {
					s_instance->m_games_view_page->set_smart_status(
						"⚡ Smart Clips: Zdarzenie zarejestrowane! Trwa zbieranie materiału post-roll (5s)...",
						"color: #facc15; font-size: 12px; font-weight: 700;");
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
	m_notification_banner->setObjectName("PlayTapeNotificationBanner");
	m_notification_banner->setStyleSheet("QFrame#PlayTapeNotificationBanner { background-color: #101c18; border: 1px solid #10b981; border-radius: 8px; margin: 4px 16px; padding: 6px 14px; }");
	m_notification_banner->setVisible(false);
	auto *notif_layout = new QHBoxLayout(m_notification_banner);
	notif_layout->setContentsMargins(8, 4, 8, 4);
	notif_layout->setSpacing(12);

	m_notification_label = new QLabel(m_notification_banner);
	m_notification_label->setStyleSheet("color: #6ee7b7; font-weight: 600; font-size: 12px;");
	notif_layout->addWidget(m_notification_label, 1);

	m_notification_action_btn = new QPushButton(m_notification_banner);
	m_notification_action_btn->setProperty("class", "PlayTapePrimaryBtn");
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
	m_crash_recovery_banner->setObjectName("PlayTapeCrashBanner");
	m_crash_recovery_banner->setStyleSheet("QFrame#PlayTapeCrashBanner { background-color: #1f1418; border: 1px solid #7f1d1d; border-radius: 8px; margin: 4px 16px; }");
	m_crash_recovery_banner->setVisible(core::CrashRecoveryManager::instance().had_abnormal_shutdown());
	m_crash_recovery_banner->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	auto *crash_layout = new QHBoxLayout(m_crash_recovery_banner);
	crash_layout->setContentsMargins(14, 6, 8, 6);
	crash_layout->setSpacing(10);

	auto *crash_icon_lbl = new QLabel("⚠", m_crash_recovery_banner);
	crash_icon_lbl->setStyleSheet("color: #f87171; font-size: 14px; font-weight: bold; background: transparent;");
	crash_layout->addWidget(crash_icon_lbl);

	auto *crash_msg_lbl = new QLabel(tr_text("PlayTape.Crash.NoticeShort", "Poprzednia sesja zakończyła się nieoczekiwanie. Twoje klipy i ustawienia są bezpieczne."), m_crash_recovery_banner);
	crash_msg_lbl->setStyleSheet("color: #fca5a5; font-weight: 600; font-size: 12px; background: transparent;");
	crash_msg_lbl->setWordWrap(true);
	crash_msg_lbl->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	crash_layout->addWidget(crash_msg_lbl, 1);

	auto *crash_details_btn = new QPushButton(tr_text("PlayTape.Crash.DetailsBtn", "Pokaż szczegóły"), m_crash_recovery_banner);
	crash_details_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(crash_details_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_crash_details_clicked);
	crash_layout->addWidget(crash_details_btn);

	auto *crash_dismiss_btn = new QPushButton("✕", m_crash_recovery_banner);
	crash_dismiss_btn->setFixedSize(22, 22);
	crash_dismiss_btn->setToolTip(tr_text("PlayTape.Crash.AckBtn", "Oznacz jako przeczytane"));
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
		show_notification(tr_text("PlayTape.Ws.Exported", "Klip został pomyślnie wyeksportowany!"), false, tr_text("PlayTape.Ws.OpenFolder", "Otwórz folder"));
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
	m_game_status_pill->setFixedHeight(28);
	m_game_status_pill->setVisible(false); // UX-11: shown only while a game runs
	layout->addWidget(m_game_status_pill, 0, Qt::AlignVCenter);

	// Replay Buffer Pill
	m_replay_status_pill = new QLabel(tr_text("PlayTape.Header.StatusReady", "Replay: Gotowy"), m_header_frame);
	m_replay_status_pill->setProperty("class", "PlayTapePill");
	m_replay_status_pill->setFixedHeight(28);
	layout->addWidget(m_replay_status_pill, 0, Qt::AlignVCenter);

	// Hotkey Badge
	m_header_hotkey_badge = new QLabel(m_header_frame);
	m_header_hotkey_badge->setProperty("class", "PlayTapeHotkeyBadge");
	m_header_hotkey_badge->setVisible(false); // UX-11: the hotkey is already on the save button
	m_header_hotkey_badge->setToolTip(tr_text("PlayTape.Ws.HotkeyBadgeTip", "Globalny skrót klawiszowy zapisu powtórki"));
	layout->addWidget(m_header_hotkey_badge);

	layout->addStretch(1);

	// Save Replay Button (Single Primary Iris CTA!)
	m_save_replay_btn = new QPushButton(tr_text("PlayTape.Header.SaveReplay", "Zapisz klip (F8)"), m_header_frame);
	m_save_replay_btn->setIcon(IconHelper::scissors_icon(14, QColor("#FFFFFF")));
	m_save_replay_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_save_replay_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_save_replay_clicked);
	layout->addWidget(m_save_replay_btn);

	// Overflow / Quick Buffer Options Menu Button
	auto *header_menu_btn = new QPushButton(m_header_frame);
	header_menu_btn->setIcon(IconHelper::more_vert_icon(16, QColor("#B0BACC")));
	header_menu_btn->setProperty("class", "PlayTapeSecondaryBtn");
	header_menu_btn->setFixedWidth(34);
	header_menu_btn->setToolTip(tr_text("PlayTape.Ws.MenuTip", "Opcje nagrywania i akcje aplikacji"));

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
	menu->addAction(tr_text("PlayTape.Ws.MenuToggleBuffer", "▶ / ⏹  Uruchom / Zatrzymaj bufor powtórek"), this, &PlayTapeWorkspace::on_toggle_replay_clicked);
	menu->addAction(tr_text("PlayTape.Ws.MenuAutoReplay", "⚡  Przełącz Auto-Replay"), this, &PlayTapeWorkspace::on_auto_replay_toggle_clicked);
	menu->addAction(tr_text("PlayTape.Ws.MenuPreview", "👁  Przełącz podgląd wideo"), this, &PlayTapeWorkspace::on_preview_toggle_clicked);
	menu->addSeparator();
	menu->addAction(tr_text("PlayTape.Ws.MenuFolder", "📁  Otwórz folder nagrań"), this, &PlayTapeWorkspace::on_clips_open_folder_clicked);
	menu->addAction(tr_text("PlayTape.Ws.MenuSettings", "⚙  Ustawienia PlayTape"), this, &PlayTapeWorkspace::on_nav_settings_clicked);
	menu->addAction(tr_text("PlayTape.Ws.MenuClassic", "🔄  Przełącz do Classic OBS Studio"), [this]() { set_playtape_mode(false); });
	menu->addSeparator();
	menu->addAction(tr_text("PlayTape.Ws.MenuAbout", "ℹ  O programie PlayTape"), this, &PlayTapeWorkspace::on_about_playtape_clicked);
	menu->addAction(tr_text("PlayTape.Ws.MenuQuit", "🚪  Zakończ PlayTape"), []() {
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
	new QShortcut(QKeySequence(Qt::Key_F3), this, [this]() {
		if (Config::instance().data().studio_advanced_visible) {
			switch_tab(WorkspaceTab::Studio);
		}
	});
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
	apply_studio_visibility();
}

void PlayTapeWorkspace::apply_studio_visibility()
{
	const bool visible = Config::instance().data().studio_advanced_visible;
	if (m_nav_studio_btn) {
		m_nav_studio_btn->setVisible(visible);
	}
	if (m_nav_classic_btn) {
		// UX-06: the shortcut back to classic OBS is an advanced-mode tool too (also in Settings → Application).
		m_nav_classic_btn->setVisible(visible);
	}
	if (m_games_view_page) {
		m_games_view_page->set_studio_available(visible);
	}
	if (!visible && m_view_stack &&
	    m_view_stack->currentIndex() == static_cast<int>(WorkspaceTab::Studio)) {
		switch_tab(WorkspaceTab::Games);
	}
}

void PlayTapeWorkspace::setup_games_view()
{
	m_games_view_page = new GamesView(this);
	m_games_view = m_games_view_page;
	connect(m_games_view_page, &GamesView::save_replay_requested, this, &PlayTapeWorkspace::on_save_replay_clicked);
	connect(m_games_view_page, &GamesView::toggle_replay_requested, this, &PlayTapeWorkspace::on_toggle_replay_clicked);
	connect(m_games_view_page, &GamesView::open_studio_requested, this, &PlayTapeWorkspace::on_nav_studio_clicked);
	connect(m_games_view_page, &GamesView::open_clips_requested, this, &PlayTapeWorkspace::on_nav_clips_clicked);
	connect(m_games_view_page, &GamesView::open_settings_requested, this, &PlayTapeWorkspace::on_nav_settings_clicked);
	// D-01a: the user decides about an unknown app in the foreground.
	connect(m_games_view_page, &GamesView::mark_game_requested, this, []() {
		ServiceManager::instance().discovery_service().mark_candidate_as_game();
	});
	connect(m_games_view_page, &GamesView::ignore_game_requested, this, [this]() {
		ServiceManager::instance().discovery_service().ignore_candidate();
		if (m_games_view_page) m_games_view_page->set_candidate(QString(), QString());
	});
	connect(m_games_view_page, &GamesView::open_audio_settings_requested, this, [this]() {
		switch_tab(WorkspaceTab::Settings);
		if (m_settings_nav_list) {
			m_settings_nav_list->setCurrentRow(1); // Audio page
		}
	});
	m_games_view_page->set_studio_available(Config::instance().data().studio_advanced_visible);
	connect(m_games_view_page, &GamesView::recent_play_requested, this, &PlayTapeWorkspace::open_clip_player);
	connect(m_games_view_page, &GamesView::recent_edit_requested, this, &PlayTapeWorkspace::open_clip_editor);
}
void PlayTapeWorkspace::setup_clips_view()
{
	auto *clips_view = new ClipsView(this);
	m_clips_view = clips_view;
	m_clip_library = clips_view->library();
	connect(clips_view, &ClipsView::edit_clip_requested, this, &PlayTapeWorkspace::open_clip_editor);
	connect(clips_view, &ClipsView::play_clip_requested, this, &PlayTapeWorkspace::open_clip_player);
}

void PlayTapeWorkspace::setup_studio_view()
{
	m_studio_view = new QWidget(this);
	m_studio_view->setObjectName("PlayTapeStudioView");
	m_studio_view->setAttribute(Qt::WA_StyledBackground, true);
	m_studio_view->setStyleSheet("QWidget#PlayTapeStudioView { background-color: #0D1017; }");
	auto *layout = new QVBoxLayout(m_studio_view);
	layout->setContentsMargins(12, 10, 12, 12);
	layout->setSpacing(10);

	// Studio Top Bar (Profile selection, scene info, save profile)
	m_studio_top_bar = new QFrame(m_studio_view);
	m_studio_top_bar->setProperty("class", "PlayTapeCard");
	// UX-16: scoped, so the rule does not cascade onto child labels/buttons
	m_studio_top_bar->setObjectName("PlayTapeScoped_studio_top_bar");
	m_studio_top_bar->setStyleSheet("#PlayTapeScoped_studio_top_bar { padding: 8px 14px; background-color: #13161c; border: 1px solid #232834; border-radius: 8px; }");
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

	m_scene_name_label = new QLabel(tr_text("PlayTape.Studio.SceneNone", "Scena: --"), m_studio_top_bar);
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
	m_studio_preview_toggle_btn->setText(prev_active ? tr_text("PlayTape.Studio.PreviewOn", "Podgląd: WŁ") : tr_text("PlayTape.Studio.PreviewOff", "Podgląd: WYŁ"));
	m_studio_preview_toggle_btn->setIcon(IconHelper::eye_icon(prev_active, 14, prev_active ? QColor("#8178FF") : QColor("#B0BACC")));
	m_studio_preview_toggle_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_studio_preview_toggle_btn->setCheckable(true);
	m_studio_preview_toggle_btn->setChecked(prev_active);
	m_studio_preview_toggle_btn->setToolTip(tr_text("PlayTape.Studio.PreviewToggleTip", "Przełącz podgląd wideo na żywo (DirectX 11 swapchain)"));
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

	auto *ph_title = new QLabel(tr_text("PlayTape.Studio.PreviewPausedTitle", "Podgląd sceny wstrzymany (oszczędzanie zasobów GPU)"), m_preview_placeholder);
	ph_title->setStyleSheet("color: #F3F5FC; font-size: 14px; font-weight: 700;");
	ph_title->setAlignment(Qt::AlignCenter);
	ph_title->setWordWrap(true);
	ph_layout->addWidget(ph_title);

	auto *ph_desc = new QLabel(tr_text("PlayTape.Studio.PreviewPausedDesc", "Przechwytywanie gry, bufor powtórek i sprzętowy enkoder działają w tle z pełną wydajnością."), m_preview_placeholder);
	ph_desc->setStyleSheet("color: #8390A5; font-size: 12px;");
	ph_desc->setAlignment(Qt::AlignCenter);
	ph_desc->setWordWrap(true);
	ph_layout->addWidget(ph_desc);

	m_preview_enable_btn = new QPushButton(tr_text("PlayTape.Studio.PreviewEnable", "Włącz podgląd w Studio"), m_preview_placeholder);
	m_preview_enable_btn->setIcon(IconHelper::eye_icon(true, 14, QColor("#FFFFFF")));
	m_preview_enable_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_preview_enable_btn->setFixedWidth(200);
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
		tr_text("PlayTape.Studio.CanvasHint", "Podgląd kompozycji OBS Studio\n(Obraz gry pojawi się automatycznie po wykryciu okna gry lub uruchomieniu przechwytywania)"),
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

	m_preview_dynamic_label = new QLabel("AKTYWNY PODGLĄD SCENY • 1920x1080 @ 60 FPS • D3D11 SWAPCHAIN LIVE • KLATKA: 1420", m_preview_dynamic_overlay); // PT_DEV_ONLY: capture-suite fixture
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
	m_source_visible_btn->setToolTip(tr_text("PlayTape.Studio.VisibleTip", "Przełącz widoczność źródła"));
	m_source_visible_btn->setFixedWidth(32);
	connect(m_source_visible_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_source_toggle_visible_clicked);
	sidebar_title_row->addWidget(m_source_visible_btn);

	m_source_lock_btn = new QPushButton(m_studio_sidebar);
	m_source_lock_btn->setIcon(IconHelper::lock_icon(false, 14, QColor("#cbd5e1")));
	m_source_lock_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_source_lock_btn->setToolTip(tr_text("PlayTape.Studio.LockTip", "Przełącz blokadę przekształceń"));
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
	// UX-16: scoped, so the rule does not cascade onto child labels/buttons
	m_sources_empty_card->setObjectName("PlayTapeScoped_sources_empty_card");
	m_sources_empty_card->setStyleSheet("#PlayTapeScoped_sources_empty_card { background-color: #141720; border: 1px dashed #2d3748; border-radius: 8px; padding: 12px; }");
	auto *empty_layout = new QVBoxLayout(m_sources_empty_card);
	empty_layout->setSpacing(8);

	auto *empty_title = new QLabel(tr_text("PlayTape.Studio.NoSourcesTitle", "Brak źródeł w kompozycji"), m_sources_empty_card);
	empty_title->setStyleSheet("color: #ffffff; font-weight: 700; font-size: 13px;");
	empty_layout->addWidget(empty_title);

	auto *empty_desc = new QLabel(tr_text("PlayTape.Studio.NoSourcesDesc", "Dodaj źródła, aby przechwytywać gry lub ekran:"), m_sources_empty_card);
	empty_desc->setStyleSheet("color: #94a3b8; font-size: 11px;");
	empty_layout->addWidget(empty_desc);

	auto *quick_grid = new QGridLayout();
	quick_grid->setSpacing(6);

	auto *btn_q_game = new QPushButton(tr_text("PlayTape.Studio.AddGame", "+ Przechwytywanie gry"), m_sources_empty_card);
	btn_q_game->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_game, &QPushButton::clicked, [this]() { on_add_quick_source("game_capture", "Przechwytywanie gry"); });
	quick_grid->addWidget(btn_q_game, 0, 0);

	auto *btn_q_win = new QPushButton(tr_text("PlayTape.Studio.AddWindow", "+ Okno aplikacji"), m_sources_empty_card);
	btn_q_win->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_win, &QPushButton::clicked, [this]() { on_add_quick_source("window_capture", "Przechwytywanie okna"); });
	quick_grid->addWidget(btn_q_win, 0, 1);

	auto *btn_q_mon = new QPushButton(tr_text("PlayTape.Studio.AddDisplay", "+ Cały ekran"), m_sources_empty_card);
	btn_q_mon->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_mon, &QPushButton::clicked, [this]() { on_add_quick_source("monitor_capture", "Przechwytywanie ekranu"); });
	quick_grid->addWidget(btn_q_mon, 1, 0);

	auto *btn_q_cam = new QPushButton(tr_text("PlayTape.Studio.AddCamera", "+ Kamera"), m_sources_empty_card);
	btn_q_cam->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_cam, &QPushButton::clicked, [this]() { on_add_quick_source("dshow_input", "Kamera"); });
	quick_grid->addWidget(btn_q_cam, 1, 1);

	auto *btn_q_img = new QPushButton(tr_text("PlayTape.Studio.AddImage", "+ Obraz"), m_sources_empty_card);
	btn_q_img->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_img, &QPushButton::clicked, [this]() { on_add_quick_source("image_source", "Obraz"); });
	quick_grid->addWidget(btn_q_img, 2, 0);

	auto *btn_q_txt = new QPushButton(tr_text("PlayTape.Studio.AddText", "+ Tekst"), m_sources_empty_card);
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

	// Selected Source Properties & Transform Card (A-01d1 widget)
	m_selected_source_card = new SelectedSourceCard(m_studio_sidebar);
	connect(m_selected_source_card, &SelectedSourceCard::fit_requested, this, &PlayTapeWorkspace::on_transform_fit_clicked);
	connect(m_selected_source_card, &SelectedSourceCard::center_requested, this, &PlayTapeWorkspace::on_transform_center_clicked);
	connect(m_selected_source_card, &SelectedSourceCard::stretch_requested, this, &PlayTapeWorkspace::on_transform_stretch_clicked);
	connect(m_selected_source_card, &SelectedSourceCard::reset_requested, this, &PlayTapeWorkspace::on_transform_reset_clicked);
	connect(m_selected_source_card, &SelectedSourceCard::properties_requested, this, &PlayTapeWorkspace::on_source_properties_clicked);
	connect(m_selected_source_card, &SelectedSourceCard::filters_requested, this, &PlayTapeWorkspace::on_source_filters_clicked);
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
	m_settings_view->setObjectName("PlayTapeSettingsView");
	m_settings_view->setAttribute(Qt::WA_StyledBackground, true);
	m_settings_view->setStyleSheet("QWidget#PlayTapeSettingsView { background-color: #0D1017; }");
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

	m_settings_nav_list->addItem(tr_text("PlayTape.Ws.NavRecording", "🎥  Nagrywanie"));
	m_settings_nav_list->addItem(tr_text("PlayTape.Ws.NavAudio", "🔊  Dźwięk"));
	m_settings_nav_list->addItem(tr_text("PlayTape.Ws.NavHotkeys", "⌨  Skróty klawiszowe"));
	m_settings_nav_list->addItem(tr_text("PlayTape.Ws.NavSmart", "⚡  Smart Clips"));
	m_settings_nav_list->addItem(tr_text("PlayTape.Ws.NavApp", "⚙  Aplikacja"));
	m_settings_nav_list->addItem(tr_text("PlayTape.Ws.NavDiag", "🛠  Aktualizacje i diagnostyka"));

	outer_layout->addWidget(m_settings_nav_list);

	m_settings_stack = new QStackedWidget(m_settings_view);
	connect(m_settings_nav_list, &QListWidget::currentRowChanged, this, &PlayTapeWorkspace::on_settings_category_changed);

	auto make_scroll_page = [this](const QString &hdr_text, const std::vector<QWidget *> &cards) -> QScrollArea * {
		auto *scroll = new QScrollArea(m_settings_stack);
		scroll->setWidgetResizable(true);
		scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		scroll->setFrameShape(QFrame::NoFrame);
		scroll->setStyleSheet("QScrollArea, QWidget#qt_scrollarea_viewport { background: transparent; border: none; }");

		auto *page = new QWidget();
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
	// Card 1+2: Recording parameters + output folder (A-01a page)
	m_recording_page = new RecordingSettingsPage(content);
	connect(m_recording_page, &RecordingSettingsPage::notification_requested, this,
		[this](const QString &text) { show_notification(text); });
	connect(m_recording_page, &RecordingSettingsPage::replay_duration_changed, this, [this](int seconds) {
		if (m_hotkeys_page) {
			m_hotkeys_page->update_descriptions(static_cast<uint32_t>(seconds));
		}
		update_hotkey_labels();
	});
	connect(m_recording_page, &RecordingSettingsPage::auto_replay_changed, this,
		[this](bool enabled) { m_auto_replay_toggle_btn->setChecked(enabled); });

	// Card 3: Audio & Microphone Settings (M2-D) - A-01a page
	m_audio_settings_page = new AudioSettingsPage(content);
	connect(m_audio_settings_page, &AudioSettingsPage::mixer_changed, this, [this]() {
		if (m_audio_mixer) {
			m_audio_mixer->refresh_mixer_state();
		}
	});
	connect(m_audio_settings_page, &AudioSettingsPage::advanced_filters_requested, this, [this]() {
		if (m_audio_mixer) {
			m_audio_mixer->on_mic_filters_clicked();
		}
	});

	// Card 4: Global Hotkeys (M3-B) — A-01a page
	m_hotkeys_page = new HotkeysSettingsPage(content);
	connect(m_hotkeys_page, &HotkeysSettingsPage::notification_requested, this,
		[this](const QString &text) { show_notification(text); });
	connect(m_hotkeys_page, &HotkeysSettingsPage::hotkeys_changed, this, [this]() {
		update_hotkey_labels();
		update_window_title();
		update_recent_clip_display();
	});

	// Card 5: UI Mode & Display — moved to ApplicationSettingsPage (A-01a)

	// Card 5: Application & Background Runtime (M3-E) — A-01a page
	m_application_settings_page = new ApplicationSettingsPage(content);
	connect(m_application_settings_page, &ApplicationSettingsPage::notification_requested, this,
		[this](const QString &text) { show_notification(text); });
	connect(m_application_settings_page, &ApplicationSettingsPage::ui_mode_changed, this, [](int index) {
		if (index == 1) {
			PlayTapeWorkspace::set_playtape_mode(false);
		}
	});
	connect(m_application_settings_page, &ApplicationSettingsPage::first_run_wizard_requested, this,
		&PlayTapeWorkspace::run_first_run_wizard);
	connect(m_application_settings_page, &ApplicationSettingsPage::studio_visible_changed, this,
		[this](bool visible) {
			Q_UNUSED(visible);
			apply_studio_visibility();
		});

	// Card 6: Updates & Production Diagnostics (M4-A) — A-01a page
	m_diagnostics_page = new DiagnosticsSettingsPage(content);
	connect(m_diagnostics_page, &DiagnosticsSettingsPage::notification_requested, this,
		[this](const QString &text) { show_notification(text); });

	// Card 7: Smart Clips — Automatyczne powtórki (M4-B) — A-01a page
	m_smart_clips_page = new SmartClipsSettingsPage(content);
	connect(m_smart_clips_page, &SmartClipsSettingsPage::status_changed, this,
		[this](const QString &status, bool enabled) {
			if (m_games_view_page) {
				m_games_view_page->set_smart_status(
					enabled ? QString("⚡ %1").arg(status) : tr_text("PlayTape.Ws.SmartOff", "⚡ Smart Clips: Wyłączone"),
					"color: #8995A9; font-size: 11px; font-weight: 600;");
			}
		});

	// Add category pages to stacked widget
	m_settings_stack->addWidget(make_scroll_page(tr_text("PlayTape.Ws.PageRecording", "Ustawienia Nagrywania i Akceleracji GPU"), {m_recording_page}));
	m_settings_stack->addWidget(make_scroll_page(tr_text("PlayTape.Ws.PageAudio", "Dźwięk, Mikrofon i Miksowanie"), {m_audio_settings_page}));
	m_settings_stack->addWidget(make_scroll_page(tr_text("PlayTape.Ws.PageHotkeys", "Globalne Skróty Klawiszowe"), {m_hotkeys_page}));
	m_settings_stack->addWidget(make_scroll_page(tr_text("PlayTape.Ws.PageSmart", "Smart Clips — Automatyczne Zdarzenia z Gier"), {m_smart_clips_page}));
	m_settings_stack->addWidget(make_scroll_page(tr_text("PlayTape.Ws.PageApp", "Ustawienia Aplikacji i Działanie w Tle"), {m_application_settings_page}));
	m_settings_stack->addWidget(make_scroll_page(tr_text("PlayTape.Ws.PageDiag", "Aktualizacje, Diagnostyka i Stan Systemu"), {m_diagnostics_page}));

	outer_layout->addWidget(m_settings_stack, 1);
	m_settings_nav_list->setCurrentRow(0);

	if (m_hotkeys_page) {
		m_hotkeys_page->update_descriptions(Config::instance().data().replay_buffer_seconds);
	}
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
			m_studio_preview_toggle_btn->setText(prev_enabled ? tr_text("PlayTape.Studio.PreviewOn", "Podgląd: WŁ") : tr_text("PlayTape.Studio.PreviewOff", "Podgląd: WYŁ"));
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
		m_studio_preview_toggle_btn->setText(enable ? tr_text("PlayTape.Studio.PreviewOn", "Podgląd: WŁ") : tr_text("PlayTape.Studio.PreviewOff", "Podgląd: WYŁ"));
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
	if (m_diagnostics_page) {
		m_diagnostics_page->refresh();
	}
	m_smart_clips_page->refresh_state();
	if (m_audio_mixer) {
		m_audio_mixer->refresh_mixer_state();
	}
}

void PlayTapeWorkspace::update_game_status_ui()
{
	auto &discovery = ServiceManager::instance().discovery_service();
	const auto session = discovery.current_session();

	if (session.has_active_game()) {
		QString title = QString::fromStdString(
			session.identity.game_name.empty() ? session.identity.exe_name : session.identity.game_name);
		m_game_status_pill->setVisible(true);
		m_game_status_pill->setText("●  " + title);
		m_game_status_pill->setStyleSheet(
			"background-color: rgba(34, 197, 94, 0.15); border: 1px solid #22c55e; color: #4ade80; border-radius: 13px; padding: 3px 14px; font-size: 11px; font-weight: 700;");
	} else {
		m_game_status_pill->setVisible(false);
		m_game_status_pill->setText("○  " + tr_text("PlayTape.Header.NoGame", "Brak aktywnej gry"));
		m_game_status_pill->setStyleSheet(
			"background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8; border-radius: 13px; padding: 3px 14px; font-size: 11px; font-weight: 700;");
	}

	auto active_p = ServiceManager::instance().profile_manager().active_profile();
	if (m_games_view_page) {
		m_games_view_page->set_session(session, active_p);
		const auto unknown = ServiceManager::instance().discovery_service().pending_unknown_game();
		if (!session.has_active_game() && !unknown.exe_name.empty()) {
			m_games_view_page->set_candidate(
				QString::fromStdString(unknown.window_title.empty() ? unknown.exe_name : unknown.window_title),
				QString::fromStdString(unknown.exe_name));
		} else {
			m_games_view_page->set_candidate(QString(), QString());
		}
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

	// Update Games View banner & controls (A-01c page)
	auto active_p = ServiceManager::instance().profile_manager().active_profile();
	if (m_games_view_page) {
		m_games_view_page->set_capture_status(cap_status, active_p);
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
	// Pin buttons
	bool pinned = active_p.is_pinned;
	QString pin_text = pinned ? tr_text("PlayTape.Profile.Pinned", "Przypięty") : tr_text("PlayTape.Profile.Pin", "Przypnij profil");
	QString pin_style = pinned
		? "background-color: rgba(234, 179, 8, 0.2); border: 1px solid #eab308; color: #facc15; font-weight: 700;"
		: "background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8;";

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
		m_replay_status_pill->setText("●  " + replay_status_short(current_replay_status_kind(state)));
		m_replay_status_pill->setStyleSheet(
			"background-color: rgba(34, 197, 94, 0.15); border: 1px solid #22c55e; color: #4ade80; border-radius: 13px; padding: 3px 14px; font-size: 11px; font-weight: 700;");
		m_save_replay_btn->setEnabled(true);
		if (m_toggle_replay_btn) {
			m_toggle_replay_btn->setEnabled(true);
			m_toggle_replay_btn->setText(tr_text("PlayTape.Games.StopReplay", "Zatrzymaj Replay"));
			m_toggle_replay_btn->setIcon(IconHelper::stop_icon(12, QColor("#fca5a5")));
			m_toggle_replay_btn->setStyleSheet(
				"background-color: #3b181c; border: 1px solid #7f1d1d; color: #fca5a5; font-weight: 600; padding: 6px 14px; font-size: 12px;");
		}
		break;
	case ReplayState::Saving:
		m_replay_status_pill->setText("●  " + replay_status_short(current_replay_status_kind(state)));
		m_replay_status_pill->setStyleSheet(
			"background-color: rgba(234, 179, 8, 0.15); border: 1px solid #eab308; color: #facc15; border-radius: 13px; padding: 3px 14px; font-size: 11px; font-weight: 700;");
		m_save_replay_btn->setEnabled(false);
		if (m_toggle_replay_btn) m_toggle_replay_btn->setEnabled(false);
		break;
	case ReplayState::Idle:
	case ReplayState::Disabled:
	default:
		m_replay_status_pill->setText("○  " + replay_status_short(current_replay_status_kind(state)));
		m_replay_status_pill->setStyleSheet(
			"background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8; border-radius: 13px; padding: 3px 14px; font-size: 11px; font-weight: 700;");
		m_save_replay_btn->setEnabled(false);
		if (m_toggle_replay_btn) {
			m_toggle_replay_btn->setEnabled(true);
			m_toggle_replay_btn->setText(tr_text("PlayTape.Games.StartReplay", "Uruchom Replay"));
			m_toggle_replay_btn->setIcon(IconHelper::play_icon(12, QColor("#cbd5e1")));
			m_toggle_replay_btn->setStyleSheet("");
		}
		break;
	}

	if (m_games_view_page) {
		m_games_view_page->set_replay_state(state, dur);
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
	if (m_selected_source_card) {
		m_selected_source_card->set_item(item);
	}

	if (!item) {
		m_source_order_up_btn->setEnabled(false);
		m_source_order_down_btn->setEnabled(false);
		m_source_visible_btn->setEnabled(false);
		m_source_visible_btn->setIcon(IconHelper::eye_icon(false, 14, QColor("#64748b")));
		m_source_lock_btn->setEnabled(false);
		m_source_lock_btn->setIcon(IconHelper::lock_icon(false, 14, QColor("#64748b")));
		m_source_rename_btn->setEnabled(false);
		if (m_remove_source_btn) m_remove_source_btn->setEnabled(false);
		return;
	}

	obs_source_t *source = obs_sceneitem_get_source(item);
	bool visible = obs_sceneitem_visible(item);
	bool locked = obs_sceneitem_locked(item);

	m_source_order_up_btn->setEnabled(true);
	m_source_order_down_btn->setEnabled(true);
	m_source_visible_btn->setEnabled(true);
	m_source_visible_btn->setIcon(
		IconHelper::eye_icon(visible, 14, visible ? QColor("#cbd5e1") : QColor("#ef4444")));
	m_source_lock_btn->setEnabled(true);
	m_source_lock_btn->setIcon(
		IconHelper::lock_icon(locked, 14, locked ? QColor("#facc15") : QColor("#cbd5e1")));
	m_source_rename_btn->setEnabled(source != nullptr);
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
	if (!Config::instance().data().studio_advanced_visible) {
		return; // A-04b: Studio is hidden (advanced mode off)
	}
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
			show_notification(tr_text("PlayTape.Ws.SaveNoBuffer", "Nie można zapisać powtórki: bufor Replay nie jest aktywny."), true);
		} else {
			show_notification(tr_text("PlayTape.Ws.SaveInProgress", "Zapisywanie powtórki jest już w toku..."), false);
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
		std::string name = get_unique_source_name(tr_text("PlayTape.Studio.ColorSourceName", "Źródło koloru").toStdString());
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
			const QString name = src ? QString::fromUtf8(obs_source_get_name(src)) : tr_text("PlayTape.Studio.SourceFallback", "źródło");

			auto res = QMessageBox::question(
				this,
				tr_text("PlayTape.Studio.RemoveConfirmTitle", "Usunięcie źródła"),
				tr_text("PlayTape.Studio.RemoveConfirmMsg", "Czy na pewno chcesz usunąć źródło '%1' ze sceny?").arg(name),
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

			if (m_games_view_page) { m_games_view_page->set_aspect_index(0); }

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

		if (m_games_view_page) { m_games_view_page->set_aspect_index(3); }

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

			if (m_games_view_page) { m_games_view_page->set_aspect_index(2); }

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

	if (m_games_view_page) { m_games_view_page->set_aspect_index(3); }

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

void PlayTapeWorkspace::update_hotkey_labels()
{
	std::string save_combo = core::HotkeyManager::instance().get_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay);
	QString key_text = QString::fromStdString(save_combo);
	uint32_t dur = Config::instance().data().replay_buffer_seconds;

	if (m_save_replay_btn) {
		if (!key_text.isEmpty()) {
			m_save_replay_btn->setText(QString(tr_text("PlayTape.Tray.SaveKey", "Zapisz powtórkę (%1)")).arg(key_text));
		} else {
			m_save_replay_btn->setText(tr_text("PlayTape.Tray.Save", "Zapisz powtórkę"));
		}
	}

	if (m_header_hotkey_badge) {
		m_header_hotkey_badge->setText(key_text);
	}

	if (m_games_view_page) {
		m_games_view_page->set_hotkey(dur, key_text.isEmpty() ? QString() : key_text);
	}
}

void PlayTapeWorkspace::update_window_title()
{
	if (!s_main_window) return;
	s_main_window->setWindowTitle("PlayTape");
}

void PlayTapeWorkspace::update_recent_clip_display()
{
	if (m_games_view_page) {
		m_games_view_page->refresh_recent_clip();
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
	QString hk_str = QString::fromStdString(hk);

	if (active_game) {
		m_game_status_pill->setVisible(true);
		m_game_status_pill->setText("●  " + game_title);
		m_game_status_pill->setStyleSheet(
			"background-color: rgba(34, 197, 94, 0.15); border: 1px solid #22c55e; color: #4ade80; border-radius: 13px; padding: 3px 14px; font-size: 11px; font-weight: 700;");
	} else {
		m_game_status_pill->setVisible(false);
		m_game_status_pill->setText("○  " + tr_text("PlayTape.Header.NoGame", "Brak aktywnej gry"));
		m_game_status_pill->setStyleSheet(
			"background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8; border-radius: 13px; padding: 3px 14px; font-size: 11px; font-weight: 700;");
	}

	QString cap_text;
	QString cap_style;
	switch (capture_state) {
	case core::CaptureState::Capturing:
		cap_text = tr_text("PlayTape.Ws.CapActive", "●  Obraz: aktywny");
		cap_style = "background-color: rgba(34, 197, 94, 0.15); border: 1px solid #22c55e; color: #4ade80;";
		break;
	case core::CaptureState::Preparing:
		cap_text = tr_text("PlayTape.Ws.CapConnecting", "◌  Obraz: Łączenie...");
		cap_style = "background-color: rgba(234, 179, 8, 0.15); border: 1px solid #eab308; color: #facc15;";
		break;
	case core::CaptureState::TemporarilyUnavailable:
		cap_text = tr_text("PlayTape.Ws.CapBackground", "◌  Obraz: W tle (Alt+Tab)");
		cap_style = "background-color: rgba(249, 115, 22, 0.15); border: 1px solid #f97316; color: #fb923c;";
		break;
	case core::CaptureState::CaptureFailed:
		cap_text = tr_text("PlayTape.Ws.CapError", "✕  Obraz: Błąd");
		cap_style = "background-color: rgba(239, 68, 68, 0.15); border: 1px solid #ef4444; color: #f87171;";
		break;
	default:
		cap_text = tr_text("PlayTape.Ws.CapWaiting", "○  Obraz: Oczekiwanie");
		cap_style = "background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8;";
		break;
	}
	if (m_capture_status_pill) {
		m_capture_status_pill->setText(cap_text);
		m_capture_status_pill->setStyleSheet(cap_style);
	}

	if (m_games_view_page) {
		m_games_view_page->apply_snapshot(active_game, game_title, game_exe, pid, duration_str, profile_name,
						  capture_state, capture_details, replay_state);
	}

	if (m_header_hotkey_badge) {
		m_header_hotkey_badge->setText(hk_str);
	}
	if (m_save_replay_btn) {
		m_save_replay_btn->setText(hk_str.isEmpty() ? QString(tr_text("PlayTape.Tray.Save", "Zapisz powtórkę"))
							    : QString(tr_text("PlayTape.Tray.SaveKey", "Zapisz powtórkę (%1)")).arg(hk_str));
	}

	update_window_title();
}
void PlayTapeWorkspace::show_notification(const QString &text, bool is_error, const QString &action_text, std::function<void()> action)
{
	if (!m_notification_banner || !m_notification_label) return;

	m_notification_label->setText(text);
	m_notification_action = action;

	if (is_error) {
		m_notification_banner->setStyleSheet("QFrame#PlayTapeNotificationBanner { background-color: #1f1418; border: 1px solid #ef4444; border-radius: 8px; margin: 4px 16px; padding: 6px 14px; }");
		m_notification_label->setStyleSheet("color: #fca5a5; font-weight: 600; font-size: 12px;");
	} else {
		m_notification_banner->setStyleSheet("QFrame#PlayTapeNotificationBanner { background-color: #101c18; border: 1px solid #10b981; border-radius: 8px; margin: 4px 16px; padding: 6px 14px; }");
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

		// L-02: name the clip after the game ("Counter-Strike 2 2026-11-28 01-23-45.mp4") and, with L-02b,
		// move it to "<recordings>/<game>/". The file is complete at REPLAY_BUFFER_SAVED; if it is still
		// locked we simply keep OBS's name and folder.
		const std::string game = session.identity.game_name;
		const bool rename_file = Config::instance().data().name_clips_after_game && !game.empty();
		const bool move_file = Config::instance().data().clips_in_game_folders && !game.empty();
		if (rename_file || move_file) {
			const QFileInfo src(QString::fromStdString(clip.path));
			const QDateTime when = src.lastModified();
			QDir target_dir = src.dir();
			if (move_file) {
				const QString folder = QString::fromStdString(logic::game_folder_name(game));
				if (target_dir.mkpath(folder)) {
					target_dir.cd(folder);
				}
			}
			const QString base = rename_file ? QString::fromStdString(logic::clip_base_name(
								   game, when.date().year(), when.date().month(), when.date().day(),
								   when.time().hour(), when.time().minute(), when.time().second()))
							 : src.completeBaseName();
			QString target = target_dir.filePath(base + "." + src.suffix());
			for (int n = 2; QFileInfo::exists(target) && n < 100; ++n) {
				target = target_dir.filePath(QString("%1 (%2).%3").arg(base).arg(n).arg(src.suffix()));
			}
			if (QFile::rename(src.absoluteFilePath(), target)) {
				Logger::info("L-02: clip renamed to " + target.toStdString());
				clip.path = QDir::toNativeSeparators(target).toStdString();
				ServiceManager::instance().replay_controller().update_last_saved_path(clip.path);
			} else {
				Logger::warning("L-02: could not rename " + clip.path + ", keeping the OBS name.");
			}
		}

		// L-08c: cache the game's exe icon for the clip library.
		remember_game_icon(QString::fromStdString(session.identity.game_name),
				   QString::fromStdWString(session.identity.exe_path));

		core::SmartClipScheduler::instance().on_replay_buffer_saved(clip.path);
		auto registered_meta = core::ClipIndexManager::instance().register_new_replay(clip.path, session.identity);
		// UX-07b: keep the library under the optional size limit (oldest non-favorites -> Recycle Bin).
		QString cleanup_note;
		if (const int limit_gb = Config::instance().data().library_limit_gb; limit_gb > 0) {
			const int moved = core::ClipIndexManager::instance().enforce_size_limit(
				logic::gigabytes_to_bytes(limit_gb), registered_meta.id);
			if (moved > 0) {
				cleanup_note = " " + tr_text("PlayTape.Ws.LibraryCleaned",
							     "Limit biblioteki: %1 najstarszych klipów przeniesiono do Kosza.")
							     .arg(moved);
			}
		}
		// UX-13: the newest "mark the moment" inside this clip becomes its timeline marker.
		const double mark_before_end = ServiceManager::instance().replay_controller().mark_seconds_before_end_of_last_save(
			registered_meta.duration_seconds > 0.0 ? registered_meta.duration_seconds
								: Config::instance().data().replay_buffer_seconds);
		if (const double mark = logic::marker_offset_in_clip(mark_before_end, registered_meta.duration_seconds);
		    mark >= 0.0 && registered_meta.highlight_marker_sec < 0.0) {
			registered_meta.highlight_marker_sec = mark;
			core::ClipIndexManager::instance().add_or_update_clip(registered_meta);
		}
		// UX-07a: the "short clip" hotkey keeps only the last N seconds of this save.
		if (const int keep = ServiceManager::instance().replay_controller().take_pending_short_seconds(); keep > 0) {
			trim_saved_clip_to_last_seconds(QString::fromStdString(clip.path), registered_meta.duration_seconds, keep,
							 session.identity, mark_before_end);
		}

		QFileInfo fi(QString::fromStdString(clip.path));
		QString filename = fi.fileName();
		double mb = static_cast<double>(clip.file_size_bytes > 0 ? clip.file_size_bytes : fi.size()) / (1024.0 * 1024.0);
		QString size_str = QString("%1 MB").arg(mb, 0, 'f', 1);

		QString game_name = session.has_active_game()
			? QString::fromStdString(session.identity.game_name.empty() ? session.identity.exe_name : session.identity.game_name)
			: "Wideo";

		update_recent_clip_display();

		QString notif_text = registered_meta.is_smart_clip
			? QString(tr_text("PlayTape.Ws.SmartSaved", "⚡ Smart Clip zapisany: %1!")).arg(QString::fromStdString(registered_meta.smart_event_description.empty() ? filename.toStdString() : registered_meta.smart_event_description))
			: QString(tr_text("PlayTape.Ws.ReplaySaved", "Powtórka zapisana pomyślnie (%1)!")).arg(filename);

		show_notification(
			notif_text + cleanup_note,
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
		m_refresh_timer->stop(); // P-02: no periodic UI wakeups while hidden in the tray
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
	} else if (action_type == "update_available") {
		if (target_path.startsWith("https://github.com/")) {
			QDesktopServices::openUrl(QUrl(target_path));
		}
	} else if (action_type == "session_summary") {
		switch_tab(WorkspaceTab::Clips); // S-01: newest clips are first in the library
	} else if (action_type == "low_disk") {
		if (!target_path.isEmpty()) {
			QDesktopServices::openUrl(QUrl::fromLocalFile(target_path));
		}
	}
}

void PlayTapeWorkspace::run_first_run_wizard()
{
	FirstRunWizard wizard(this);
	const bool accepted = wizard.exec() == QDialog::Accepted;
	Config::instance().update([](ConfigData &d) { d.first_run_completed = true; });
	if (!accepted) {
		Logger::info("UX-02: first-run wizard skipped, keeping recommended defaults.");
		return;
	}

	const FirstRunChoices c = wizard.choices();
	if (!c.save_hotkey.isEmpty()) {
		core::HotkeyManager::instance().set_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay, c.save_hotkey.toStdString());
	}
	auto &audio = core::AudioManager::instance();
	if (!c.mic_device_id.isEmpty()) {
		audio.set_mic_device(c.mic_device_id.toStdString());
	}
	audio.set_mic_enabled(c.mic_enabled);
	audio.set_system_audio_enabled(c.system_audio);
	Config::instance().update([&](ConfigData &d) { d.system_audio_enabled = c.system_audio; });

	if (m_recording_page) {
		m_recording_page->set_output_folder(c.clips_folder);
		const auto display = core::RecordingProfileService::get_primary_display();
		const auto out = logic::preset_output(c.quality, display.width, display.height);
		m_recording_page->apply_quick_preset(static_cast<int>(out.width), static_cast<int>(out.height), out.fps,
						     c.buffer_seconds);
	}
	update_hotkey_labels();
	update_replay_status_ui();
	Logger::info("UX-02: first-run wizard applied (hotkey, audio, folder, quality preset).");
}

void PlayTapeWorkspace::on_about_playtape_clicked()
{
	AboutDialog dlg(this);
	dlg.exec();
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
	if (m_recording_page) {
		m_recording_page->refresh_displays();
	}
}

} // namespace playtape::frontend
