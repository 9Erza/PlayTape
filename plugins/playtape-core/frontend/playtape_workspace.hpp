#pragma once

#include <QWidget>
#include <QFrame>
#include <QPointer>
#include <obs.h>
#include <vector>
#include <string>

#include "../core/capture_state_manager.hpp"
#include "../core/replay_models.hpp"
#include "ui_state_snapshot.hpp"
#include "capture_view.hpp"
#include "views/session_panel.hpp"

#include <QElapsedTimer>

class QMainWindow;
class QMenu;
class QVBoxLayout;
class QStackedWidget;
class QPushButton;
class QToolButton;
class QToolButton;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QSlider;
class QSpinBox;
class QCheckBox;
class QComboBox;
class QTimer;
class QAction;

class QDialog;

namespace playtape::frontend {

class AudioMixerCard;
class ClipEditorWidget;
class ClipPlayerView;
class HotkeyRowWidget;
class ClipLibraryWidget;
class DiagnosticsSettingsPage;
class AudioSettingsPage;
class ApplicationSettingsPage;
class HotkeysSettingsPage;
class SmartClipsSettingsPage;
class RecordingSettingsPage;
class GamesView;
class CaptureDeck;
class DashboardView;
class StudioView;
class StudioTestPatternCanvas;
class WindowCaptionButtons;
class MinimizePowerSave;

enum class WorkspaceTab {
	Games = 0,
	Clips = 1,
	Studio = 2,
	Settings = 3,
	ClipEditor = 4,
	Player = 5,
	Mixer = 6, // AP-06a: dedicated audio mixer page (mock AP5)
	Home = 7   // A++: the Start page
};

class PlayTapeWorkspace : public QWidget {
	Q_OBJECT

public:
	explicit PlayTapeWorkspace(QWidget *parent = nullptr);
	~PlayTapeWorkspace() override;

	static bool initialize(QMainWindow *mainWindow);
	static void teardown();
	static PlayTapeWorkspace *instance() { return s_instance; }

	static void set_playtape_mode(bool enable);
	static bool is_playtape_mode();
	static QMainWindow *host_window();
	// Inputs of the "start hidden in the tray" decision (see plugin_main.cpp).
	struct StartVisibility {
		bool initialized = false;
		bool tray_available = false;
		bool tray_icon_visible = false;
		bool start_minimized_setting = false;
		bool minimize_argument = false;
		bool legacy_hide = false;
	};
	static bool should_start_hidden(const StartVisibility &inputs);

	void switch_tab(WorkspaceTab tab);
	Q_INVOKABLE void switch_to_tab(int tab_index);
	void set_preview_display_enabled(bool enable);
	bool is_preview_display_enabled() const;

	void open_clip_editor(const QString &file_path);
	void open_clip_player(const QString &file_path);
	ClipEditorWidget *clip_editor() const { return m_clip_editor_widget; }
	ClipLibraryWidget *clip_library() const { return m_clip_library; }
	QListWidget *settings_nav() const { return m_settings_nav_list; }

	QSize minimumSizeHint() const override { return QSize(960, 540); }
	QSize sizeHint() const override { return QSize(1280, 800); }

	QWidget *studio_canvas_container() const;
	void set_dynamic_test_pattern_enabled(bool enabled);
	AudioMixerCard *audio_mixer() const;
	QListWidget *sources_list() const;

	// M3-E Window control
	void show_and_activate_window();

	// M4-F.2 Synchronized UI State Presenter
	void apply_ui_state_snapshot(const UiStateSnapshot &snapshot);
	void set_preview_dynamic_overlay_visible(bool visible);
	// UI-02: while on, the status timer leaves the state from apply_ui_state_snapshot() alone (--ui-tour).
	void set_fixture_mode(bool on);

public slots:
	void refresh_status();
	void show_output_error(bool replay, bool starting, int code);
	// A second, quieter way out next to the banner button; the next notification drops it.
	void set_banner_link(const QString &text, std::function<void()> action);
	void show_smart_clips_notice(); // DEC-9 migration, also shown by the UI tour
	void refresh_sources_list();
	void refresh_clips_library();
	void refresh_profiles_list();
	void refresh_scenes_list();

	// M3-E Background Runtime & System Tray Slots
	void on_window_hidden_to_tray();
	void on_window_restored_from_tray();
	void on_notification_clicked(const QString &action_type, const QString &target_path);

	// Scene Signal Qt Handlers
	void handle_scene_item_selected(obs_sceneitem_t *item);
	void handle_scene_item_deselected(obs_sceneitem_t *item);
	void handle_scene_item_transformed(obs_sceneitem_t *item);
	void handle_scene_item_visible(obs_sceneitem_t *item, bool visible);
	void handle_scene_item_locked(obs_sceneitem_t *item, bool locked);
	void handle_scene_structure_changed();

private slots:
	void on_nav_home_clicked();
	void on_nav_clips_clicked();
	void on_nav_studio_clicked();
	void on_nav_settings_clicked();
	void on_nav_games_discovery_clicked();
	void on_nav_mixer_clicked();
	void on_nav_diagnostics_clicked();
	void on_nav_classic_clicked();

	void on_save_replay_clicked();
	void on_toggle_replay_clicked();
	void on_record_toggle_clicked();
	void on_preview_toggle_clicked();
	void on_auto_replay_toggle_clicked();
	void on_short_clip_clicked();
	void on_mark_moment_clicked();
	void on_settings_category_changed(int index);
	void on_scene_name_selected(const QString &name);
	void on_scene_new_requested();
	void on_scene_rename_requested();
	void on_scene_delete_requested();

	// Profile Slots
	void on_profile_combo_changed(int index);
	void on_profile_save_clicked();
	void on_profile_new_clicked();
	void on_profile_pin_clicked();

	// Game Capture & Aspect Ratio Slots (moved to GamesView)

	// Source List & Item Slots
	void on_source_item_selected(int row);
	void on_source_item_double_clicked(QListWidgetItem *item);
	void on_source_toggle_visible_clicked();
	void on_source_toggle_lock_clicked();
	void on_source_order_up_clicked();
	void on_source_order_down_clicked();

	void on_clips_open_folder_clicked();

	void handle_replay_saved_feedback();
	void on_notification_close_clicked();

	void on_composition_doctor_clicked();

	// M3-E Background Runtime & System Tray
	void on_about_playtape_clicked();

	// Audio Settings Slots (M2-D)
	void on_open_audio_settings_requested();

	// M4-A Diagnostics & Safe Updates Slots
	void on_crash_details_clicked();
	void on_crash_dismiss_clicked();

	// M4-E Recording Engine & Profiles Slots

	// M4-B Smart Clips Slots

private:
	void setup_ui();
	void setup_header();
	void setup_nav_rail();
	void apply_studio_visibility();
	void setup_games_view();
	void setup_clips_view();
	void setup_studio_view();
	void setup_settings_view();

	void update_game_status_ui();
	void update_games_page_session(const GameSessionInfo &session);
	void update_capture_status_ui();
	void update_replay_status_ui();
	void apply_replay_state_ui(playtape::ReplayState state);
	void update_window_title();
	void update_hotkey_labels();
	void run_first_run_wizard(); // UX-02

	// workspace_views.cpp: the four main views
	void connect_studio_profile_signals();
	void connect_studio_source_signals();
	void connect_studio_scene_signals();
	void setup_recording_page(QWidget *parent);
	void setup_audio_page(QWidget *parent);
	void setup_hotkeys_page(QWidget *parent);
	void setup_application_page(QWidget *parent);
	void setup_diagnostics_page(QWidget *parent);
	void setup_smart_clips_page(QWidget *parent);
	void on_smart_clips_status_changed(const QString &status, bool enabled);
	void show_banner(const QString &text);

	// workspace_capture.cpp: the capture deck and the Start page
	void setup_dashboard();
	void setup_deck();
	QMenu *create_deck_menu();
	CaptureView capture_view(playtape::ReplayState state);
	SessionInfo session_info(const CaptureView &view);
	void present_capture(const CaptureView &view, const SessionInfo &session);
	void update_capture_ui();
	void update_title_context();
	void set_player_immersive(bool on);
	void fit_deck();
	bool disk_is_low();
	void open_settings_page(int page);

	// workspace_chrome.cpp: shell construction
	void setup_notification_banner(QVBoxLayout *main_layout);
	void setup_crash_banner(QVBoxLayout *main_layout);
	void setup_clip_editor();
	void setup_player_view();
	void setup_mixer_view();
	void update_settings_library_card(); // AP-07a
	void on_tab_left(WorkspaceTab tab);
	void on_tab_shown(WorkspaceTab tab);
	void on_clip_exported(const QString &exported_path);
	void create_hidden_header_controls();
	void install_tab_shortcuts();
	static bool locate_host_widgets(QMainWindow *mainWindow);
	static void install_view_menu_action(QMainWindow *mainWindow);
	static void teardown_host_window();
	static void teardown_instance();
	bool confirm_start_without_sources();
	void report_replay_start_failure();
	void show_library_cleaned(const QString &saved_text, const QString &clip_path, int moved);
	void style_banner(bool is_error);
	bool is_header_or_direct_child(const QWidget *widget) const;
	bool is_caption_click(QObject *watched, QEvent *event) const;

	// workspace_navigation.cpp: tabs and the Studio preview
	void open_newest_recording_in_editor();
	void update_nav_rail(WorkspaceTab tab);
	void apply_studio_tab_state(bool studio);
	void refresh_tab_content(WorkspaceTab tab);
	bool studio_preview_possible() const;
	void show_preview_in_obs(bool enable);
	void update_preview_toggle(bool enable);

	// workspace_mode.cpp: PlayTape workspace <-> classic OBS window
	static void enter_playtape_mode();
	static void leave_playtape_mode();
	static void set_classic_chrome_visible(bool visible);
	void adopt_canvas_editor();
	void release_canvas_editor();
	QMainWindow *ensure_host_window();
	void show_host_window();
	void detach_from_window_frame();

	// workspace_startup.cpp: pieces of initialize()
	static void connect_screen_signals(QMainWindow *mainWindow);
	static void connect_shell_signals(QMainWindow *mainWindow, const QStringList &args);
	static void connect_tray_signals();
	static void connect_instance_signals();
	static void connect_notification_signals();
	void show_pending_smart_clips_notice();
	static void schedule_tab_flags(const QStringList &args);
	static void schedule_startup_prompts(const QStringList &args);
	static void schedule_launch_flags(const QStringList &args);
#ifdef PLAYTAPE_DEV_TOOLS
	static void schedule_dev_demo_flags(const QStringList &args);
	static void schedule_dev_smart_status_flags(const QStringList &args);
	static void schedule_dev_editor_demo_flag(const QStringList &args);
#endif
	void refresh_display_settings();
	void validate_window_geometry();
	bool eventFilter(QObject *watched, QEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	void show_notification(const QString &text, bool is_error = false, const QString &action_text = "", std::function<void()> action = nullptr);
	void update_selected_source_properties(obs_sceneitem_t *item);
	obs_sceneitem_t *selected_scene_item() const;
	void select_only_scene_item(obs_sceneitem_t *item);
	void change_selected_item(void (*change)(obs_sceneitem_t *));
	obs_sceneitem_t *get_active_or_selected_scene_item() const;
	int count_video_sources();

	void connect_scene_signals(obs_source_t *scene_source);
	void disconnect_scene_signals();

	// Libobs signal callbacks
	static void on_item_select_cb(void *param, calldata_t *data);
	static void on_item_deselect_cb(void *param, calldata_t *data);
	static void on_item_transform_cb(void *param, calldata_t *data);
	static void on_item_visible_cb(void *param, calldata_t *data);
	static void on_item_locked_cb(void *param, calldata_t *data);
	static void on_item_add_cb(void *param, calldata_t *data);
	static void on_item_remove_cb(void *param, calldata_t *data);
	static void on_reorder_cb(void *param, calldata_t *data);

	static inline PlayTapeWorkspace *s_instance = nullptr;
	static inline QPointer<QMainWindow> s_main_window;
	static inline QPointer<QMainWindow> s_host_window;
	static inline QPointer<QWidget> s_original_centralwidget;
	static inline QPointer<QWidget> s_canvas_editor;
	static inline QPointer<QWidget> s_context_container;
	static inline std::vector<QPointer<QWidget>> s_hidden_docks;
	static inline QPointer<QAction> s_view_menu_action;

	// Notification Banner
	QFrame *m_notification_banner = nullptr;
	QLabel *m_notification_label = nullptr;
	QPushButton *m_notification_action_btn = nullptr;
	QLabel *m_notification_icon = nullptr;
	QPushButton *m_notification_link_btn = nullptr;
	std::function<void()> m_notification_link;
	QPushButton *m_notification_close_btn = nullptr;
	QTimer *m_notification_timer = nullptr;
	std::function<void()> m_notification_action;

	// Crash Recovery Banner (M4-A)
	QFrame *m_crash_recovery_banner = nullptr;

	// UI Elements
	QFrame *m_header_frame = nullptr;
	WindowCaptionButtons *m_caption_buttons = nullptr;
	QLabel *m_header_view_title = nullptr;
	QLabel *m_header_context = nullptr;
	QPushButton *m_preview_toggle_btn = nullptr;
	QPushButton *m_auto_replay_toggle_btn = nullptr;

	// Navigation
	QFrame *m_nav_rail = nullptr;
	QList<QWidget *> m_hidden_chrome; // hidden for the full-screen player, shown again after it
	QToolButton *m_nav_home_btn = nullptr;
	QToolButton *m_nav_clips_btn = nullptr;
	QToolButton *m_nav_games_discovery_btn = nullptr;
	QToolButton *m_nav_studio_btn = nullptr;
	QToolButton *m_nav_mixer_btn = nullptr;
	QToolButton *m_nav_settings_btn = nullptr;
	QPushButton *m_nav_classic_btn = nullptr;

	// View Stack
	QStackedWidget *m_view_stack = nullptr;

	// Games View (A-01c: page extracted to frontend/views/games_view.*)
	QWidget *m_games_view = nullptr;
	GamesView *m_games_view_page = nullptr;
	void update_recent_clip_display();

	// A++ shell (workspace_capture.cpp)
	CaptureDeck *m_deck = nullptr;
	DashboardView *m_dashboard = nullptr;
	playtape::ReplayState m_shown_replay_state = playtape::ReplayState::Idle;
	logic::DeckKind m_deck_kind = logic::DeckKind::Off;
	bool m_recording = false;
	QString m_game_name;
	double m_free_gb = 0.0;
	QElapsedTimer m_disk_age;

	// Clips View (M3-C)
	QWidget *m_clips_view = nullptr;
	ClipLibraryWidget *m_clip_library = nullptr;

	// Clip Editor View (M3-A)
	ClipEditorWidget *m_clip_editor_widget = nullptr;
	ClipPlayerView *m_player_view = nullptr;
	QWidget *m_mixer_view = nullptr; // AP-06a
	AudioMixerCard *m_audio_mixer_card = nullptr;

	// Studio view widgets live in StudioView. Workspace still owns OBS scene subscriptions.
	StudioView *m_studio_view = nullptr;
	std::vector<obs_sceneitem_t *> m_current_scene_items;

	// Settings View
	QWidget *m_settings_view = nullptr;
	QListWidget *m_settings_nav_list = nullptr;
	QLabel *m_settings_library_title = nullptr;
	QLabel *m_settings_library_sub = nullptr;
	QStackedWidget *m_settings_stack = nullptr;

	// Recording page (A-01a: page extracted to frontend/views/settings/)
	RecordingSettingsPage *m_recording_page = nullptr;

	// M4-E Recording Engine & Profiles View (A-01a: moved to RecordingSettingsPage)

	// Audio Settings View (A-01a: page extracted to frontend/views/settings/)
	AudioSettingsPage *m_audio_settings_page = nullptr;

	ApplicationSettingsPage *m_application_settings_page = nullptr;

	// Diagnostics & Safe Updates (A-01a: page extracted to frontend/views/settings/)
	DiagnosticsSettingsPage *m_diagnostics_page = nullptr;

	// Smart Clips (A-01a: page extracted to frontend/views/settings/)
	SmartClipsSettingsPage *m_smart_clips_page = nullptr;
	QLabel *m_game_smart_status_lbl = nullptr;

	// Hotkeys Settings (A-01a: page extracted to frontend/views/settings/)
	HotkeysSettingsPage *m_hotkeys_page = nullptr;

	// Periodic timer & Fixture state
	QTimer *m_refresh_timer = nullptr;
	bool m_is_fixture_mode = false;
	// PERF-04: status timer, meters and preview pause while the window is minimized.
	MinimizePowerSave *m_minimize_power_save = nullptr;
	void setup_minimize_power_save();
	void suspend_for_minimize();
	void resume_from_minimize();
	void watch_window_for_power_save(QWidget *window);
	bool m_preview_before_minimize = false;

	// Signal connection tracking
	obs_source_t *m_connected_scene_source = nullptr;
	bool m_syncing_selection = false;
	bool m_syncing_profiles = false;
};

} // namespace playtape::frontend
