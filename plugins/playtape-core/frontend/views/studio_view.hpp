#pragma once

#include <QWidget>
#include <QStringList>

struct obs_scene_item;
using obs_sceneitem_t = obs_scene_item;

class QAction;
class QComboBox;
class QFrame;
class QHBoxLayout;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QMenu;
class QPushButton;
class QStackedWidget;
class QToolButton;
class QVBoxLayout;

namespace playtape::frontend {

class SelectedSourceCard;
class StudioTestPatternCanvas;
class ToggleSwitch;

// What one row of the layer list shows.
struct LayerRow {
	QString source_id;
	QString name;
	bool visible = true;
	bool locked = false;
};

class StudioView final : public QWidget {
	Q_OBJECT

public:
	explicit StudioView(QWidget *parent = nullptr);

	QWidget *canvas_container() const;
	QListWidget *sources_list() const { return m_sources_list; }
	QComboBox *profile_combo() const { return m_profile_combo; }
	QComboBox *scene_combo() const { return m_scene_combo; }
	void set_scenes(const QStringList &names, const QString &current);
	void set_layer_row(QListWidgetItem *item, const LayerRow &layer);
	void refresh_profile_tooltip();
	void set_canvas_hint_visible(bool visible);
	void set_preview_enabled(bool enabled);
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

protected:
	void resizeEvent(QResizeEvent *event) override;

private:
	// Top bar (studio_view_top.cpp).
	void build_top_bar(QVBoxLayout *layout);
	void build_scene_controls(QHBoxLayout *bar);
	void build_profile_controls(QHBoxLayout *bar);
	void build_preview_toggle(QHBoxLayout *bar);
	// Scene and layer lists (studio_view_layers.cpp).
	void build_sidebar(QHBoxLayout *body);
	void build_scene_list(QVBoxLayout *column);
	void build_layer_list(QVBoxLayout *column);
	void build_layer_actions();
	// Preview and empty scene (studio_view.cpp).
	void build_center(QHBoxLayout *body);
	QWidget *build_preview_page();
	QWidget *build_empty_page();
	void build_preview_placeholder();
	void build_dev_overlays();
	void update_canvas_hint();
	// Sources (studio_source_actions.cpp).
	QMenu *build_add_source_menu();
	void add_source(const QString &id, const QString &base_name);
	void add_camera_or_overlay(bool overlay);

	QComboBox *m_profile_combo = nullptr;
	QComboBox *m_scene_combo = nullptr;
	QToolButton *m_scene_actions_btn = nullptr;
	QAction *m_scene_rename = nullptr;
	QAction *m_scene_remove = nullptr;
	QPushButton *m_profile_pin_btn = nullptr;
	QLabel *m_profile_saved_indicator = nullptr;
	QLabel *m_preview_label = nullptr;
	ToggleSwitch *m_preview_toggle = nullptr;
	QFrame *m_sidebar = nullptr;
	QWidget *m_scene_section = nullptr;
	QLabel *m_scene_count = nullptr;
	QListWidget *m_scene_list = nullptr;
	QLabel *m_layer_count = nullptr;
	QListWidget *m_sources_list = nullptr;
	QFrame *m_sources_empty_card = nullptr;
	QMenu *m_add_menu = nullptr;
	QStackedWidget *m_center = nullptr;
	QFrame *m_canvas_holder = nullptr;
	QLabel *m_studio_canvas_hint = nullptr;
	bool m_canvas_hint_wanted = true;
	SelectedSourceCard *m_selected_source_card = nullptr;
	QWidget *m_preview_placeholder = nullptr;
	QFrame *m_preview_dynamic_overlay = nullptr;
	StudioTestPatternCanvas *m_test_pattern_canvas = nullptr;
};

} // namespace playtape::frontend
