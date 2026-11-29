#pragma once

#include <QWidget>
#include <QStringList>

struct obs_scene_item;
using obs_sceneitem_t = obs_scene_item;

class QAction;
class QComboBox;
class QFrame;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QToolButton;

namespace playtape::frontend {

class AudioMixerCard;
class SelectedSourceCard;
class StudioTestPatternCanvas;

class StudioView final : public QWidget {
	Q_OBJECT

public:
	explicit StudioView(QWidget *parent = nullptr);

	QWidget *canvas_container() const;
	StudioTestPatternCanvas *test_pattern_canvas() const { return m_test_pattern_canvas; }
	AudioMixerCard *audio_mixer() const { return m_audio_mixer; }
	QListWidget *sources_list() const { return m_sources_list; }
	QComboBox *profile_combo() const { return m_profile_combo; }
	QComboBox *scene_combo() const { return m_scene_combo; }
	void set_scenes(const QStringList &names, const QString &current);
	void refresh_profile_tooltip();
	void set_canvas_hint_visible(bool visible);
	void set_preview_enabled(bool enabled);
	void set_scene_caption(const QString &caption);
	void set_sources_available(bool available);
	void set_selected_source(obs_sceneitem_t *item);
	void set_profile_pin(bool pinned, const QString &text);
	void show_profile_saved();
	void set_preview_dynamic_overlay_visible(bool visible);
	void set_dynamic_test_pattern_enabled(bool enabled);
	void show_add_source_menu();
	void remove_source(obs_sceneitem_t *item);
	void rename_source(obs_sceneitem_t *item);
	void open_source_properties(obs_sceneitem_t *item);
	void open_source_filters(obs_sceneitem_t *item);
	void fit_source(obs_sceneitem_t *item);
	void center_source(obs_sceneitem_t *item);
	void stretch_source(obs_sceneitem_t *item);
	void reset_source(obs_sceneitem_t *item);

signals:
	void source_list_changed();
	void source_add_failed(const QString &message);
	void aspect_mode_applied(int index);
	void profile_index_changed(int index);
	void profile_save_requested();
	void profile_pin_requested();
	void profile_new_requested();
	void composition_doctor_requested();
	void audio_settings_requested();
	void source_up_requested();
	void source_down_requested();
	void source_visibility_requested();
	void source_lock_requested();
	void source_selected(int row);
	void source_double_clicked(QListWidgetItem *item);
	void source_rename_requested();
	void source_remove_requested();
	void scene_name_selected(const QString &name);
	void scene_new_requested();
	void scene_rename_requested();
	void scene_delete_requested();
	void fit_requested();
	void center_requested();
	void stretch_requested();
	void reset_requested();
	void properties_requested();
	void filters_requested();
	void preview_requested(bool enabled);
	void preview_size_changed();

private:
	void add_quick_source(const QString &id, const QString &name);
	void add_camera_or_overlay(bool overlay);

	QComboBox *m_profile_combo = nullptr;
	QComboBox *m_scene_combo = nullptr;
	QToolButton *m_scene_actions_btn = nullptr;
	QAction *m_scene_rename = nullptr;
	QAction *m_scene_remove = nullptr;
	QPushButton *m_profile_pin_btn = nullptr;
	QLabel *m_profile_saved_indicator = nullptr;
	QFrame *m_canvas_holder = nullptr;
	QLabel *m_studio_canvas_hint = nullptr;
	QLabel *m_scene_name_label = nullptr;
	QListWidget *m_sources_list = nullptr;
	QFrame *m_sources_empty_card = nullptr;
	QPushButton *m_source_order_up_btn = nullptr;
	QPushButton *m_source_order_down_btn = nullptr;
	QPushButton *m_source_visible_btn = nullptr;
	QPushButton *m_source_lock_btn = nullptr;
	QPushButton *m_source_rename_btn = nullptr;
	QPushButton *m_remove_source_btn = nullptr;
	SelectedSourceCard *m_selected_source_card = nullptr;
	QWidget *m_preview_placeholder = nullptr;
	QPushButton *m_studio_preview_toggle_btn = nullptr;
	QFrame *m_preview_dynamic_overlay = nullptr;
	AudioMixerCard *m_audio_mixer = nullptr;
	StudioTestPatternCanvas *m_test_pattern_canvas = nullptr;
};

} // namespace playtape::frontend
