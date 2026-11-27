#pragma once

#include <QWidget>
#include <QFrame>
#include <QPointer>
#include <obs.h>
#include <vector>
#include <string>

#include "../core/capture_state_manager.hpp"
#include "../core/replay_models.hpp"
#include "studio_test_pattern_canvas.hpp"

class QMainWindow;
class QStackedWidget;
class QPushButton;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QSlider;
class QSpinBox;
class QCheckBox;
class QComboBox;
class QTimer;
class QAction;
class QSplitter;

namespace playtape::frontend {

class AudioMixerCard;
class ClipEditorWidget;
class HotkeyRowWidget;
class ClipLibraryWidget;

enum class WorkspaceTab {
	Games = 0,
	Clips = 1,
	Studio = 2,
	Settings = 3,
	ClipEditor = 4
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

	void switch_tab(WorkspaceTab tab);
	Q_INVOKABLE void switch_to_tab(int tab_index);
	void set_preview_display_enabled(bool enable);
	bool is_preview_display_enabled() const;

	void open_clip_editor(const QString &file_path);
	void open_clip_player(const QString &file_path);
	ClipEditorWidget *clip_editor() const { return m_clip_editor_widget; }
	ClipLibraryWidget *clip_library() const { return m_clip_library; }

	QSize minimumSizeHint() const override { return QSize(960, 540); }
	QSize sizeHint() const override { return QSize(1280, 800); }

	QWidget *studio_canvas_container() const { return m_canvas_holder; }
	StudioTestPatternCanvas *test_pattern_canvas() const { return m_test_pattern_canvas; }
	void set_dynamic_test_pattern_enabled(bool enabled);
	AudioMixerCard *audio_mixer() const { return m_audio_mixer; }
	QListWidget *sources_list() const { return m_sources_list; }

	// M3-E Window control
	void show_and_activate_window();

	// M4-F.2 Synchronized UI State Presenter
	void apply_ui_state_snapshot(
		bool active_game,
		const QString &game_title,
		const QString &game_exe,
		uint32_t pid,
		const QString &duration_str,
		const QString &profile_name,
		playtape::core::CaptureState capture_state,
		const QString &capture_details,
		playtape::ReplayState replay_state);
	void set_preview_dynamic_overlay_visible(bool visible);

public slots:
	void refresh_status();
	void refresh_sources_list();
	void refresh_clips_library();
	void refresh_profiles_list();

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
	void on_nav_games_clicked();
	void on_nav_clips_clicked();
	void on_nav_studio_clicked();
	void on_nav_settings_clicked();
	void on_nav_classic_clicked();

	void on_save_replay_clicked();
	void on_toggle_replay_clicked();
	void on_preview_toggle_clicked();
	void on_auto_replay_toggle_clicked();
	void on_settings_category_changed(int index);
	void on_add_quick_source(const QString &id, const QString &name);

	// Profile Slots
	void on_profile_combo_changed(int index);
	void on_profile_save_clicked();
	void on_profile_new_clicked();
	void on_profile_pin_clicked();

	// Game Capture & Aspect Ratio Slots
	void on_game_method_changed(int index);
	void on_game_aspect_changed(int index);
	void on_game_pin_clicked();

	// Source List & Item Slots
	void on_source_item_selected(int row);
	void on_source_item_double_clicked(QListWidgetItem *item);
	void on_source_toggle_visible_clicked();
	void on_source_toggle_lock_clicked();
	void on_source_order_up_clicked();
	void on_source_order_down_clicked();
	void on_source_add_menu_requested();
	void on_source_remove_clicked();
	void on_source_rename_clicked();
	void on_source_properties_clicked();
	void on_source_filters_clicked();

	// Transform Slots
	void on_transform_fit_clicked();
	void on_transform_center_clicked();
	void on_transform_stretch_clicked();
	void on_transform_reset_clicked();

	void on_clips_open_folder_clicked();
	void on_clips_refresh_clicked();

	void on_hotkey_setting_changed(int id, const QString &combo);
	void handle_replay_saved_feedback();
	void on_notification_close_clicked();

	void on_settings_duration_changed(int value);
	void on_settings_auto_replay_toggled(bool checked);
	void on_settings_auto_save_toggled(bool checked);
	void on_settings_preview_startup_toggled(bool checked);
	void on_settings_ui_mode_changed(int index);
	void on_settings_browse_folder_clicked();
	void on_settings_reset_folder_clicked();
	void on_composition_doctor_clicked();

	// M3-E Background Runtime & System Tray
	void on_settings_autostart_toggled(bool checked);
	void on_settings_start_minimized_toggled(bool checked);
	void on_settings_close_action_changed(int index);
	void on_settings_notifications_toggled(bool checked);
	void on_settings_notify_saved_toggled(bool checked);
	void on_settings_notify_errors_toggled(bool checked);
	void on_about_playtape_clicked();

	// Audio Settings Slots (M2-D)
	void on_open_audio_settings_requested();
	void on_settings_mic_device_changed(int index);
	void on_settings_mic_hotkey_changed(int index);
	void on_settings_audio_track_changed(int index);
	void on_settings_system_audio_toggled(bool checked);
	void on_settings_voice_preset_toggled(bool checked);
	void on_settings_advanced_filters_clicked();

	// M4-A Diagnostics & Safe Updates Slots
	void on_check_updates_clicked();
	void on_apply_update_clicked();
	void on_update_channel_changed(int index);
	void on_export_diagnostics_clicked();
	void on_open_logs_clicked();
	void on_crash_details_clicked();
	void on_crash_dismiss_clicked();
	void on_crash_open_folder_clicked();
	void update_diagnostics_ui();
	void simulate_update_found_for_demo();

	// M4-E Recording Engine & Profiles Slots
	void on_settings_display_changed(int index);
	void on_settings_res_changed(int index);
	void on_settings_fps_changed(int index);
	void on_settings_codec_changed(int index);
	void on_settings_rc_changed(int index);
	void on_settings_cbr_changed(int value);
	void on_settings_advanced_toggled(bool checked);
	void on_recording_apply_clicked();
	void on_recording_reset_clicked();
	void update_recording_summary_ui();

	// M4-B Smart Clips Slots
	void on_settings_smart_master_toggled(bool checked);
	void on_settings_smart_cs2_toggled(bool checked);
	void on_settings_smart_lol_toggled(bool checked);
	void on_settings_smart_pre_roll_changed(int value);
	void on_settings_smart_post_roll_changed(int value);
	void on_settings_smart_cooldown_changed(int value);
	void on_settings_smart_max_session_changed(int value);
	void on_settings_smart_notifications_toggled(bool checked);
	void on_install_cs2_gsi_clicked();
	void update_smart_clips_ui();

private:
	void setup_ui();
	void setup_header();
	void setup_nav_rail();
	void setup_games_view();
	void setup_clips_view();
	void setup_studio_view();
	void setup_settings_view();

	void update_game_status_ui();
	void update_capture_status_ui();
	void update_replay_status_ui();
	void update_window_title();
	void update_hotkey_labels();
	void update_hotkey_descriptions(uint32_t duration_sec);
	void refresh_display_settings();
	void validate_window_geometry();
	bool eventFilter(QObject *watched, QEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	void show_notification(const QString &text, bool is_error = false, const QString &action_text = "", std::function<void()> action = nullptr);
	void update_selected_source_properties(obs_sceneitem_t *item);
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
	static inline QPointer<QWidget> s_original_centralwidget;
	static inline QPointer<QWidget> s_canvas_editor;
	static inline QPointer<QWidget> s_context_container;
	static inline std::vector<QPointer<QWidget>> s_hidden_docks;
	static inline QPointer<QAction> s_view_menu_action;

	// Notification Banner
	QFrame *m_notification_banner = nullptr;
	QLabel *m_notification_label = nullptr;
	QPushButton *m_notification_action_btn = nullptr;
	QPushButton *m_notification_close_btn = nullptr;
	QTimer *m_notification_timer = nullptr;
	std::function<void()> m_notification_action;

	// Crash Recovery Banner (M4-A)
	QFrame *m_crash_recovery_banner = nullptr;

	// UI Elements
	QFrame *m_header_frame = nullptr;
	QLabel *m_game_status_pill = nullptr;
	QLabel *m_capture_status_pill = nullptr;
	QLabel *m_replay_status_pill = nullptr;
	QLabel *m_header_hotkey_badge = nullptr;
	QPushButton *m_toggle_replay_btn = nullptr;
	QPushButton *m_save_replay_btn = nullptr;
	QPushButton *m_preview_toggle_btn = nullptr;
	QPushButton *m_auto_replay_toggle_btn = nullptr;

	// Navigation
	QFrame *m_nav_rail = nullptr;
	QPushButton *m_nav_games_btn = nullptr;
	QPushButton *m_nav_clips_btn = nullptr;
	QPushButton *m_nav_studio_btn = nullptr;
	QPushButton *m_nav_settings_btn = nullptr;
	QPushButton *m_nav_classic_btn = nullptr;

	// View Stack
	QStackedWidget *m_view_stack = nullptr;

	// Games View
	QWidget *m_games_view = nullptr;
	QFrame *m_game_active_card = nullptr;
	QLabel *m_game_title_label = nullptr;
	QLabel *m_game_details_label = nullptr;
	QLabel *m_game_duration_label = nullptr;
	QLabel *m_game_profile_label = nullptr;
	QComboBox *m_game_method_combo = nullptr;
	QComboBox *m_game_aspect_combo = nullptr;
	QPushButton *m_game_pin_btn = nullptr;
	QFrame *m_game_capture_banner = nullptr;
	QLabel *m_game_capture_banner_text = nullptr;
	QPushButton *m_game_toggle_replay_btn = nullptr;
	QPushButton *m_save_clip_card_btn = nullptr;
	QFrame *m_game_empty_card = nullptr;
	QLabel *m_game_empty_subtitle = nullptr;

	// Enhanced Games View Dashboard & Recent Clip
	QLabel *m_game_replay_status_lbl = nullptr;
	QLabel *m_game_encoder_lbl = nullptr;
	QLabel *m_game_hotkey_lbl = nullptr;
	QLabel *m_game_audio_status_lbl = nullptr;
	QLabel *m_game_mic_status_lbl = nullptr;
	QFrame *m_recent_clip_card = nullptr;
	QFrame *m_recent_clip_thumb_box = nullptr;
	QLabel *m_recent_clip_thumb = nullptr;
	QLabel *m_recent_clip_duration_badge = nullptr;
	QLabel *m_recent_clip_quality_badge = nullptr;
	QLabel *m_recent_clip_game_badge = nullptr;
	QFrame *m_recent_empty_box = nullptr;
	QFrame *m_recent_shelf_row = nullptr;
	QLabel *m_recent_clip_title = nullptr;
	QLabel *m_recent_clip_meta = nullptr;
	QPushButton *m_recent_clip_edit_btn = nullptr;
	QPushButton *m_recent_clip_play_btn = nullptr;
	QPushButton *m_recent_clip_folder_btn = nullptr;
	void update_recent_clip_display();
#ifdef PLAYTAPE_DEV_TOOLS
	static void run_capture_suite(const QString &output_dir); // U-03: dev builds only
#endif

	// Clips View (M3-C)
	QWidget *m_clips_view = nullptr;
	ClipLibraryWidget *m_clip_library = nullptr;

	// Clip Editor View (M3-A)
	ClipEditorWidget *m_clip_editor_widget = nullptr;

	// Studio View
	QWidget *m_studio_view = nullptr;
	QFrame *m_studio_top_bar = nullptr;
	QComboBox *m_profile_combo = nullptr;
	QPushButton *m_profile_save_btn = nullptr;
	QPushButton *m_profile_new_btn = nullptr;
	QPushButton *m_profile_pin_btn = nullptr;
	QPushButton *m_composition_doctor_btn = nullptr;
	QLabel *m_profile_saved_indicator = nullptr;

	QSplitter *m_studio_splitter = nullptr;
	QFrame *m_canvas_holder = nullptr;
	QLabel *m_studio_canvas_hint = nullptr;
	QFrame *m_studio_sidebar = nullptr;
	QLabel *m_scene_name_label = nullptr;
	QListWidget *m_sources_list = nullptr;
	QFrame *m_sources_empty_card = nullptr;
	QPushButton *m_source_order_up_btn = nullptr;
	QPushButton *m_source_order_down_btn = nullptr;
	QPushButton *m_source_visible_btn = nullptr;
	QPushButton *m_source_lock_btn = nullptr;
	QPushButton *m_source_rename_btn = nullptr;
	QPushButton *m_remove_source_btn = nullptr;
	QPushButton *m_fit_btn = nullptr;
	QPushButton *m_center_btn = nullptr;
	QPushButton *m_stretch_btn = nullptr;
	QPushButton *m_reset_btn = nullptr;
	std::vector<obs_sceneitem_t *> m_current_scene_items;

	// Selected source properties card
	QFrame *m_selected_source_card = nullptr;
	QLabel *m_sel_title_label = nullptr;
	QLabel *m_sel_details_label = nullptr;
	QLabel *m_sel_transform_label = nullptr;
	QPushButton *m_sel_properties_btn = nullptr;
	QPushButton *m_sel_filters_btn = nullptr;

	// Settings View
	QWidget *m_settings_view = nullptr;
	QListWidget *m_settings_nav_list = nullptr;
	QStackedWidget *m_settings_stack = nullptr;
	QSlider *m_duration_slider = nullptr;
	QSpinBox *m_duration_spin = nullptr;
	QTimer *m_duration_apply_timer = nullptr;
	QCheckBox *m_auto_replay_check = nullptr;
	QCheckBox *m_auto_save_check = nullptr;
	QCheckBox *m_preview_startup_check = nullptr;
	QLabel *m_hardware_gpu_label = nullptr;
	QLabel *m_hardware_encoder_label = nullptr;
	QLabel *m_output_folder_label = nullptr;
	QLabel *m_folder_warning_badge = nullptr;
	QPushButton *m_reset_folder_btn = nullptr;

	// M4-E Studio Preview GPU Optimization Placeholder
	QWidget *m_preview_placeholder = nullptr;
	QPushButton *m_preview_enable_btn = nullptr;
	QPushButton *m_studio_preview_toggle_btn = nullptr;
	QFrame *m_preview_dynamic_overlay = nullptr;
	QLabel *m_preview_dynamic_label = nullptr;

	// M4-E Recording Engine & Profiles View
	QComboBox *m_settings_display_combo = nullptr;
	QComboBox *m_settings_res_combo = nullptr;
	QComboBox *m_settings_fps_combo = nullptr;
	QComboBox *m_settings_codec_combo = nullptr;
	QComboBox *m_settings_rc_combo = nullptr;
	QLabel *m_settings_cbr_lbl = nullptr;
	QSpinBox *m_settings_cbr_spin = nullptr;
	QLabel *m_settings_ram_calc_lbl = nullptr;
	QCheckBox *m_settings_advanced_toggle = nullptr;
	QWidget *m_settings_advanced_container = nullptr;
	QSpinBox *m_adv_width_spin = nullptr;
	QSpinBox *m_adv_height_spin = nullptr;
	QSpinBox *m_adv_fps_spin = nullptr;
	QSlider *m_adv_cqp_slider = nullptr;
	QSpinBox *m_adv_cqp_spin = nullptr;
	QSpinBox *m_adv_keyint_spin = nullptr;
	QComboBox *m_adv_preset_combo = nullptr;
	QComboBox *m_adv_scale_combo = nullptr;
	QPushButton *m_recording_apply_btn = nullptr;
	QPushButton *m_recording_reset_btn = nullptr;
	QLabel *m_recording_status_msg = nullptr;
	bool m_updating_recording_ui = false;

	// Audio Settings View Widgets (M2-D)
	QComboBox *m_settings_mic_device_combo = nullptr;
	QComboBox *m_settings_mic_hotkey_combo = nullptr;
	QComboBox *m_settings_audio_track_combo = nullptr;
	QCheckBox *m_settings_system_audio_box = nullptr;
	QCheckBox *m_settings_voice_preset_box = nullptr;

	// Background Runtime Widgets (M3-E)
	QCheckBox *m_autostart_checkbox = nullptr;
	QCheckBox *m_start_minimized_checkbox = nullptr;
	QComboBox *m_close_action_combo = nullptr;
	QCheckBox *m_notifications_enabled_checkbox = nullptr;
	QCheckBox *m_notify_saved_checkbox = nullptr;
	QCheckBox *m_notify_errors_checkbox = nullptr;
	QPushButton *m_about_btn = nullptr;

	// Diagnostics & Safe Updates Widgets (M4-A)
	QComboBox *m_update_channel_combo = nullptr;
	QPushButton *m_check_updates_btn = nullptr;
	QPushButton *m_apply_update_btn = nullptr;
	QLabel *m_update_status_lbl = nullptr;
	QLabel *m_diag_game_lbl = nullptr;
	QLabel *m_diag_source_lbl = nullptr;
	QLabel *m_diag_comp_lbl = nullptr;
	QLabel *m_diag_replay_lbl = nullptr;
	QLabel *m_diag_disk_lbl = nullptr;
	QPushButton *m_export_diagnostics_btn = nullptr;
	QPushButton *m_open_logs_btn = nullptr;

	// Smart Clips Widgets (M4-B)
	QCheckBox *m_smart_master_check = nullptr;
	QCheckBox *m_smart_cs2_check = nullptr;
	QCheckBox *m_smart_lol_check = nullptr;
	QSlider *m_smart_pre_slider = nullptr;
	QSpinBox *m_smart_pre_spin = nullptr;
	QSlider *m_smart_post_slider = nullptr;
	QSpinBox *m_smart_post_spin = nullptr;
	QSlider *m_smart_cooldown_slider = nullptr;
	QSpinBox *m_smart_cooldown_spin = nullptr;
	QSpinBox *m_smart_max_session_spin = nullptr;
	QCheckBox *m_smart_notifications_check = nullptr;
	QLabel *m_smart_status_lbl = nullptr;
	QLabel *m_game_smart_status_lbl = nullptr;
	QPushButton *m_smart_cs2_install_btn = nullptr;

	// Hotkeys Settings (M3-B)
	std::vector<HotkeyRowWidget *> m_hotkey_rows;

	// Studio Audio Mixer Card (M2-D)
	AudioMixerCard *m_audio_mixer = nullptr;
	StudioTestPatternCanvas *m_test_pattern_canvas = nullptr;

	// Periodic timer & Fixture state
	QTimer *m_refresh_timer = nullptr;
	bool m_is_fixture_mode = false;

	// Signal connection tracking
	obs_source_t *m_connected_scene_source = nullptr;
	bool m_syncing_selection = false;
	bool m_syncing_profiles = false;
};

} // namespace playtape::frontend
