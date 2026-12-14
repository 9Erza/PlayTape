#include "playtape_workspace.hpp"
#include "frontend/replay_status_text.hpp"
#include "frontend/output_error_text.hpp"
#include "frontend/ui_tour.hpp"
#include "frontend/overlay_toast.hpp"
#include "core/release_check.hpp"
#include "frontend/short_clip_trimmer.hpp"
#include "frontend/game_icon_cache.hpp"
#include "core/clip_save_pipeline.hpp"
#include "frontend/workspace_hotkeys.hpp"
#include "playtape_main_window.hpp"
#include "window_caption_buttons.hpp"
#include "workspace_window_frame.hpp"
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
#include "../core/hotkey_manager.hpp"
#include "../core/recording_profile.hpp"
#include "audio_mixer_card.hpp"
#include "clip_editor_widget.hpp"
#include "clip_timeline_widget.hpp"
#include "clip_library_widget.hpp"
#include "clip_player_view.hpp"
#include "no_sources_dialog.hpp"
#include "hotkey_recorder_widget.hpp"
#include "icon_helper.hpp"
#ifdef PLAYTAPE_DEV_TOOLS
#include "composition_doctor.hpp"
#endif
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
#include "views/project_links_footer.hpp"
#include "views/studio_view.hpp"
#include "views/studio_scene_dialog.hpp"
#include <QPointer>
#include <QCryptographicHash>
#include <QThread>
#include <QPainter>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <set>
#include <map>
#include "obs_frontend_gateway.hpp"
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

#include <QApplication>
#include <QDialog>
#include <QMainWindow>
#include <QDockWidget>
#include <QMenuBar>
#include <QStatusBar>
#include <QMenu>
#include <QMessageBox>
#include <QAction>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QStackedWidget>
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

	setup_minimize_power_save(); // PERF-04, frontend/workspace_power_save.cpp

	ObsFrontendGateway::instance().add_listener([this](enum obs_frontend_event event, const ObsStatusSnapshot &) {
		if (event == OBS_FRONTEND_EVENT_SCENE_CHANGED ||
		    event == OBS_FRONTEND_EVENT_SCENE_LIST_CHANGED) {
			QMetaObject::invokeMethod(this, "refresh_sources_list", Qt::QueuedConnection);
			QMetaObject::invokeMethod(this, "refresh_profiles_list", Qt::QueuedConnection);
			QMetaObject::invokeMethod(this, "refresh_scenes_list", Qt::QueuedConnection);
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
		QMetaObject::invokeMethod(this, [this]() {
			refresh_clips_library();
			update_recent_clip_display();
		}, Qt::QueuedConnection);
	});
	core::ClipIndexManager::instance().add_thumbnail_listener(this, [this](const std::string &, const std::string &) {
		QMetaObject::invokeMethod(this, &PlayTapeWorkspace::update_recent_clip_display, Qt::QueuedConnection);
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

// Finds the OBS widgets the workspace takes over; false (and a log line) when the window lacks any of them.
bool PlayTapeWorkspace::locate_host_widgets(QMainWindow *mainWindow)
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

	s_hidden_docks.clear();
	for (auto *dock : mainWindow->findChildren<QDockWidget *>()) {
		s_hidden_docks.push_back(dock);
	}
	return true;
}

// View menu entry that toggles PlayTape mode (the fallback way back from the classic UI).
void PlayTapeWorkspace::install_view_menu_action(QMainWindow *mainWindow)
{
	QMenu *view_menu = mainWindow->findChild<QMenu *>("viewMenu");
	if (!view_menu) return;

	auto *action = new QAction(tr_text("PlayTape.Nav.PlayTapeMode", "Tryb PlayTape"), view_menu);
	action->setCheckable(true);
	action->setChecked(!Config::instance().data().classic_ui);
	view_menu->insertAction(view_menu->actions().isEmpty() ? nullptr : view_menu->actions().first(), action);
	s_view_menu_action = action;
	connect(action, &QAction::toggled, [](bool checked) { set_playtape_mode(checked); });
}

namespace {

// AP-08b: tour-only locale audit hook (runs before any view is constructed, so tr_text picks it up).
void apply_tour_locale_override(const QStringList &args)
{
	if (!args.contains(QStringLiteral("--ui-tour"))) return;
	const QString tour_locale = qEnvironmentVariable("PLAYTAPE_UI_TOUR_LOCALE");
	if (!tour_locale.isEmpty()) obs_set_locale(tour_locale.toUtf8().constData());
}

// Classic is a developer-only fallback; the production entry point is always the PlayTape workspace.
bool wants_classic_ui(const QStringList &args)
{
#ifdef PLAYTAPE_DEV_TOOLS
	return args.contains("--classic-ui") || args.contains("--obs-ui") || Config::instance().data().classic_ui;
#else
	Q_UNUSED(args);
	return false;
#endif
}

} // namespace

bool PlayTapeWorkspace::initialize(QMainWindow *mainWindow)
{
	apply_tour_locale_override(QCoreApplication::arguments());
	if (!locate_host_widgets(mainWindow)) return false;

	// Disable blocking modal confirmation on exit for smooth gaming UX
	if (config_t *user_cfg = obs_frontend_get_user_config()) {
		config_set_bool(user_cfg, "General", "ConfirmOnExit", false);
	}
	install_view_menu_action(mainWindow);
	register_workspace_hotkeys(); // frontend/workspace_hotkeys.cpp

#ifdef _WIN32
	SetCurrentProcessExplicitAppUserModelID(L"PlayTape.Studio.Desktop.2026");
#endif
	mainWindow->setWindowIcon(qApp->windowIcon());

	const auto args = QCoreApplication::arguments();
	if (!wants_classic_ui(args)) {
		set_playtape_mode(true);
	} else {
		Logger::info("PlayTape starting in Classic OBS UI mode.");
		if (s_view_menu_action) s_view_menu_action->setChecked(false);
	}
	if (s_instance) s_instance->validate_window_geometry();

	connect_screen_signals(mainWindow);
	connect_shell_signals(mainWindow, args);
	schedule_tab_flags(args);
	schedule_startup_prompts(args);
	schedule_launch_flags(args);
#ifdef PLAYTAPE_DEV_TOOLS
	schedule_dev_demo_flags(args);
#endif
	return true;
}

void PlayTapeWorkspace::teardown_host_window()
{
	if (!s_host_window) return;
	s_host_window->disconnect();
	s_host_window->takeCentralWidget();
	s_host_window->hide();
	s_host_window->deleteLater();
	s_host_window = nullptr;
}

void PlayTapeWorkspace::teardown_instance()
{
	if (!s_instance) return;
	if (s_instance->clip_editor()) s_instance->clip_editor()->unload_clip();
	if (s_canvas_editor && s_original_centralwidget) s_canvas_editor->setParent(s_original_centralwidget);
	s_instance->deleteLater();
	s_instance = nullptr;
}

void PlayTapeWorkspace::teardown()
{
	if (s_instance && s_instance->m_caption_buttons) s_instance->m_caption_buttons->set_window(nullptr);
	set_workspace_window_frame(s_host_window ? s_host_window.data() : s_main_window.data(), nullptr, false);
	frontend::TrayManager::instance().teardown();
	platform::SingleInstanceManager::instance().shutdown();
	unregister_workspace_hotkeys();

	teardown_host_window();
	teardown_instance();
	s_hidden_docks.clear();
	s_main_window = nullptr;
	s_original_centralwidget = nullptr;
	s_canvas_editor = nullptr;
	s_context_container = nullptr;
}

bool PlayTapeWorkspace::should_start_hidden(const StartVisibility &in)
{
	const bool tray_ready = in.initialized && in.tray_available && in.tray_icon_visible;
	const bool wants_hidden = in.start_minimized_setting || in.minimize_argument || in.legacy_hide;
	return tray_ready && wants_hidden;
}

bool PlayTapeWorkspace::is_playtape_mode()
{
	return s_instance && s_instance->isVisible();
}

QMainWindow *PlayTapeWorkspace::host_window()
{
	return s_host_window.data();
}

QWidget *PlayTapeWorkspace::studio_canvas_container() const
{
	return m_studio_view ? m_studio_view->canvas_container() : nullptr;
}

StudioTestPatternCanvas *PlayTapeWorkspace::test_pattern_canvas() const
{
	return m_studio_view ? m_studio_view->test_pattern_canvas() : nullptr;
}

AudioMixerCard *PlayTapeWorkspace::audio_mixer() const
{
	return m_audio_mixer_card; // AP-06a: the mixer lives on its own page, not inside Studio
}

QListWidget *PlayTapeWorkspace::sources_list() const
{
	return m_studio_view ? m_studio_view->sources_list() : nullptr;
}

void PlayTapeWorkspace::switch_to_tab(int tab_index)
{
	switch_tab(static_cast<WorkspaceTab>(tab_index));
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
	update_record_button_state();
	// Disk, encoder and profile queries are wasted while the page is not on screen.
	if (m_diagnostics_page && m_diagnostics_page->isVisible()) {
		m_diagnostics_page->refresh();
	}
	if (m_smart_clips_page && m_smart_clips_page->isVisible()) {
		m_smart_clips_page->refresh_state();
	}
	// Checking a chosen microphone enumerates the audio devices: only for a mixer on screen.
	if (auto *mixer = audio_mixer(); mixer && mixer->isVisible()) {
		mixer->refresh_mixer_state();
	}
}

void PlayTapeWorkspace::refresh_profiles_list()
{
	if (m_syncing_profiles || !m_studio_view) {
		return;
	}

	m_syncing_profiles = true;
	auto *combo = m_studio_view->profile_combo();
	combo->blockSignals(true);
	combo->clear();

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
			// UX-22c: the combo shows the game; the scene stays in its own pill and the
			// full profile/scene pair remains available as a tooltip.
			display_text = "🎮  " + QString::fromStdString(p.game_name);
		}
		const QString full_text = display_text + QString(" (%1)").arg(QString::fromStdString(p.scene_name));

		combo->addItem(display_text, QString::fromStdString(p.profile_id));
		combo->setItemData(combo->count() - 1, full_text, Qt::ToolTipRole);
		if (p.profile_id == active_id) {
			selected_idx = static_cast<int>(i);
		}
	}

	combo->setCurrentIndex(selected_idx);
	combo->blockSignals(false);
	if (m_studio_view) {
		m_studio_view->refresh_profile_tooltip();
	}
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

	if (found_row >= 0 && found_row != sources_list()->currentRow()) {
		sources_list()->setCurrentRow(found_row);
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
	int row = sources_list()->currentRow();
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

void PlayTapeWorkspace::on_nav_games_discovery_clicked()
{
	switch_tab(WorkspaceTab::Games);
	m_nav_highlight_index = 2;
	update_nav_rail(WorkspaceTab::Games);
}

void PlayTapeWorkspace::on_nav_mixer_clicked()
{
	switch_tab(WorkspaceTab::Mixer);
}

void PlayTapeWorkspace::on_nav_diagnostics_clicked()
{
	switch_tab(WorkspaceTab::Settings);
	m_nav_highlight_index = 5;
	update_nav_rail(WorkspaceTab::Settings);
	if (m_settings_nav_list) m_settings_nav_list->setCurrentRow(5);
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
// M4-D Phase 2: with no game and no video source, ask what to do first.
// Returns true when the replay should start anyway.
bool PlayTapeWorkspace::confirm_start_without_sources()
{
	const bool has_active_game = ServiceManager::instance().discovery_service().current_session().has_active_game();
	if (has_active_game || count_video_sources() != 0) return true;

	NoSourcesDialog dlg(this);
	if (dlg.exec() != QDialog::Accepted) return false;
	switch (dlg.selected_action()) {
	case NoSourcesAction::OpenStudio:
		on_nav_studio_clicked();
		return false;
	case NoSourcesAction::AddSource:
		on_nav_studio_clicked();
		m_studio_view->show_add_source_menu();
		return false;
	case NoSourcesAction::Cancel:
		return false;
	default:
		return true; // StartAnyway
	}
}

void PlayTapeWorkspace::report_replay_start_failure()
{
	if (EncoderManager::instance().hardware_recording_configured()) {
		show_output_error(true, true, OBS_OUTPUT_ERROR);
		return;
	}
	show_notification(tr_text("PlayTape.Encoder.HardwareRequired", "Nagrywanie wymaga dostępnego "
		"enkodera sprzętowego. Sprawdź sterownik karty graficznej."));
}

void PlayTapeWorkspace::on_toggle_replay_clicked()
{
	auto &rc = ServiceManager::instance().replay_controller();
	if (rc.state() == ReplayState::Buffering) {
		rc.stop_replay();
		show_notification(tr_text("PlayTape.Notif.ReplayStopped", "Zatrzymano bufor Replay."));
	} else if (confirm_start_without_sources()) {
		if (!rc.start_replay(ReplayOwnership::PlayTapeManual)) report_replay_start_failure();
	} else {
		return;
	}
	update_replay_status_ui();
}

void PlayTapeWorkspace::open_clip_player(const QString &file_path)
{
	if (file_path.isEmpty() || !m_player_view) return;
	auto *library = clip_library();
	if (library) library->suspend_previews();
	switch_tab(WorkspaceTab::Player);
	m_player_view->play_clip(file_path);
}

void PlayTapeWorkspace::on_settings_category_changed(int index)
{
	if (!m_settings_stack) return;
	if (index < 0 || index >= m_settings_stack->count()) return;
	m_settings_stack->setCurrentIndex(index);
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

void PlayTapeWorkspace::on_record_toggle_clicked()
{
	core::HotkeyManager::instance().trigger_hotkey(core::PlayTapeHotkeyId::ToggleRecording, true);
	update_record_button_state();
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

	QString profile_id = m_studio_view->profile_combo()->itemData(index).toString();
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

	m_studio_view->show_profile_saved();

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
void PlayTapeWorkspace::on_clips_open_folder_clicked()
{
	char *rec_path_c = obs_frontend_get_current_record_output_path();
	if (rec_path_c) {
		QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromUtf8(rec_path_c)));
		bfree(rec_path_c);
	}
}

// M4-E Recording Engine & Profiles Slots
void PlayTapeWorkspace::on_composition_doctor_clicked()
{
#ifdef PLAYTAPE_DEV_TOOLS
	auto *dlg = new CompositionDoctorDialog(this);
	dlg->setAttribute(Qt::WA_DeleteOnClose);
	connect(dlg, &QDialog::finished, this, [this](int) {
		refresh_sources_list();
	});
	dlg->show();
#endif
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
	QMainWindow *window = s_host_window ? s_host_window.data() : s_main_window.data();
	if (!window) return;
	window->setWindowTitle("PlayTape");
}

void PlayTapeWorkspace::update_recent_clip_display()
{
	if (m_games_view_page) {
		m_games_view_page->refresh_recent_clip();
	}
}

void PlayTapeWorkspace::set_preview_dynamic_overlay_visible(bool visible)
{
	m_studio_view->set_preview_dynamic_overlay_visible(visible);
}

void PlayTapeWorkspace::set_fixture_mode(bool on)
{
	m_is_fixture_mode = on;
	if (!on) {
		refresh_status();
	}
}

void PlayTapeWorkspace::set_dynamic_test_pattern_enabled(bool enabled)
{
	m_studio_view->set_dynamic_test_pattern_enabled(enabled);
}

// M3-E Background Runtime & System Tray Implementations

void PlayTapeWorkspace::show_and_activate_window()
{
	frontend::TrayManager::instance().restore_from_tray();
}

// on_window_hidden_to_tray / on_window_restored_from_tray: frontend/workspace_power_save.cpp

// run_first_run_wizard(): frontend/workspace_first_run.cpp (A-02b)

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

void PlayTapeWorkspace::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	apply_compact_header();
	if (!s_main_window || !m_view_stack) return;
	if (m_view_stack->currentIndex() != static_cast<int>(WorkspaceTab::Studio)) return;
	if (Config::instance().data().preview_enabled) QMetaObject::invokeMethod(s_main_window, "setPreviewScalingWindow");
}

void PlayTapeWorkspace::validate_window_geometry()
{
	QMainWindow *window = s_host_window ? s_host_window.data() : s_main_window.data();
	if (!window || (window->windowState() & (Qt::WindowMinimized | Qt::WindowMaximized | Qt::WindowFullScreen))) {
		return;
	}
	const QRect frame = window->frameGeometry();
	const QRect client = window->geometry();
	QScreen *screen = QGuiApplication::screenAt(QPoint(frame.center().x(), frame.top() + 16));
	if (!screen) {
		screen = window->screen();
	}
	if (!screen) {
		return;
	}

	const QRect work_area = screen->availableGeometry();
	const QRect fitted = fit_window_frame(frame, work_area);
	if (fitted != frame) {
		const QMargins borders(client.left() - frame.left(), client.top() - frame.top(),
				       frame.right() - client.right(), frame.bottom() - client.bottom());
		window->setGeometry(fitted.marginsRemoved(borders));
		Logger::info("PlayTape: fitted the restored window to the display work area.");
	}
}

void PlayTapeWorkspace::refresh_display_settings()
{
	if (m_recording_page) {
		m_recording_page->refresh_displays();
	}
}

} // namespace playtape::frontend
