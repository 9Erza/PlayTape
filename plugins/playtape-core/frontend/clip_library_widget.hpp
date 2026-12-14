#pragma once

#include <QWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QScrollArea>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTimer>
#include <array>
#include <QSet>
#include <vector>
#include <QPointer>

#include "../core/clip_metadata.hpp"
#include "../core/clip_index_manager.hpp"
#include "clip_card_widget.hpp"
#include "clip_list_row.hpp"
#include "clip_library_internal.hpp"
#include "playtape/logic/grid_layout.hpp"

class QButtonGroup;
class QStackedWidget;
class QToolButton;

namespace playtape::frontend {

class ClipPreviewCache;

class ClipLibraryWidget : public QWidget {
	Q_OBJECT
public:
	explicit ClipLibraryWidget(QWidget *parent = nullptr);
	~ClipLibraryWidget() override;

	void refresh_library(bool rescan_disk = false);

	// Demo / Acceptance test helpers
	void set_search_query_for_demo(const QString &text);
	void toggle_favorites_for_demo(bool checked);
	void select_game_filter_for_demo(int index);
	void select_source_filter_for_demo(int index);
	// DEC-9: the Smart Clips filter stays greyed out until the feature is acknowledged.
	void set_smart_clips_unlocked(bool unlocked);
	void reset_filters();
	void populate_fixture_clips_for_demo(int count);
	bool verify_grid_geometries(QString *error_out = nullptr) const;
	bool grab_preview_for_tour(const QString &path);
	// Performance: pause thumbnail preview generation while a modal player is open.
	void suspend_previews();
	void resume_previews();

	// UX-27 demo / acceptance helpers
	void set_selection_mode_for_demo(bool enabled);
	void select_all_matching_for_demo();
	void set_view_mode_for_demo(bool list);
	void populate_fixture_widgets(int limit);
	int list_row_count_for_demo() const { return static_cast<int>(m_list_rows.size()); }
	int selected_count_for_demo() const { return static_cast<int>(m_selected_ids.size()); }
	int set_favorite_selected_for_demo(bool favorite);

signals:
	void capture_requested();
	void play_clip_requested(const QString &file_path);
	void edit_clip_requested(const QString &file_path);

protected:
	void resizeEvent(QResizeEvent *event) override;
	void showEvent(QShowEvent *event) override;
	void hideEvent(QHideEvent *event) override;

private slots:
	void on_search_text_changed(const QString &text);
	void on_game_filter_changed(int index);
	void on_date_filter_changed(int index);
	void on_source_filter_changed(int index);
	void on_sort_mode_changed(int index);
	void on_favorites_toggled(bool checked);
	void on_refresh_clicked();
	void on_open_folder_clicked();

	void handle_play_requested(const QString &file_path);
	void handle_edit_requested(const QString &file_path);
	void handle_favorite_toggled(const QString &clip_id, bool favorite);
	void handle_rename_requested(const QString &clip_id);
	void handle_delete_requested(const QString &clip_id);
	void handle_show_folder_requested(const QString &file_path);
	void handle_copy_path_requested(const QString &file_path);
	void handle_thumbnail_ready(const std::string &clip_id, const std::string &thumb_path);
	void handle_selection_toggled(const QString &clip_id, bool selected);
	void on_selection_mode_toggled(bool enabled);
	void on_view_mode_changed(int id);
	void on_bulk_select_all_clicked();
	void on_bulk_favorite_clicked();
	void on_bulk_copy_clicked();
	void on_bulk_delete_clicked();
	void on_bulk_clear_clicked();

private:
	void update_game_filter_items();
	void prepare_previews();

	// UI construction (clip_library_widget_build.cpp)
	void setup_ui();
	void build_header(QVBoxLayout *root);
	QLayout *build_title_block();
	void build_view_switch(QHBoxLayout *row);
	void build_search();
	void build_category_pills();
	void build_game_and_date();
	void build_sort_combo();
	void build_filters(QVBoxLayout *root);
	void arrange_filters();
	void build_bulk_bar(QVBoxLayout *root);
	void build_bulk_actions(QHBoxLayout *layout);
	void build_grid_area(QVBoxLayout *root);
	void build_empty_state(QVBoxLayout *container_layout);

	// Grid (clip_library_widget_grid.cpp)
	void apply_filters_and_rebuild_grid();
	void read_filter_from_controls();
	LibraryScrollAnchor capture_scroll_anchor(bool keep_position) const;
	void restore_scroll_anchor(int revision, const LibraryScrollAnchor &anchor);
	void update_library_summary(size_t shown, size_t total);
	void show_empty_state(size_t total_clips);
	void show_card_grid();
	ClipCardWidget *create_card(const core::ClipMetadata &meta);
	void connect_item(ClipItemWidget *item);
	void prepare_item(ClipItemWidget *item);
	void sort_by_column(ClipListColumn column);
	void show_sort_mark();
	std::array<int, kLibraryDateGroups> date_group_counts() const;
	ClipCardWidget *card_for(const std::string &clip_id) const;
	void relayout_grid();
	ClipListRowWidget *create_row(const core::ClipMetadata &meta);
	void relayout_list();
	void clear_list_rows();
	void set_view_mode(int mode_id);
	void install_fresh_grid_layout();
	void clear_grid_layout(bool delete_widgets);
	LibraryGridMetrics compute_grid_metrics() const;
	bool grouped_by_date() const;
	void remove_group_headers();
	LibraryGridRows place_cards(const LibraryGridMetrics &metrics, bool group_by_date);
	void begin_date_group(logic::DateGroup group, int cols, LibraryGridCursor &cursor, LibraryGridRows &rows);

	// Selection and bulk actions (clip_library_widget_selection.cpp)
	void set_selection_mode(bool enabled);
	void apply_selection_mode(bool enabled);
	void sync_select_mode_button(bool enabled);
	void show_bulk_hint();
	bool bulk_status_empty() const;
	void refresh_card_selection();
	std::vector<ClipItemWidget *> all_clip_items() const;
	void update_bulk_actions();
	void prune_selection();
	int copy_selected_files();
	std::vector<core::ClipMetadata> selected_clips() const;
	bool confirm_bulk_delete(int total);
	void report_bulk_delete(int moved, int skipped);

	// Controls
	QLabel *m_title_label = nullptr;
	QLabel *m_visible_count_label = nullptr;
	QLabel *m_size_label = nullptr;
	QPushButton *m_refresh_btn = nullptr;
	QPushButton *m_open_folder_btn = nullptr;
	QPushButton *m_select_mode_btn = nullptr;

	// UX-27 bulk selection bar
	QFrame *m_bulk_bar = nullptr;
	QLabel *m_bulk_count_label = nullptr;
	QLabel *m_bulk_status_label = nullptr;
	QPushButton *m_bulk_select_all_btn = nullptr;
	QPushButton *m_bulk_fav_btn = nullptr;
	QPushButton *m_bulk_copy_btn = nullptr;
	QPushButton *m_bulk_delete_btn = nullptr;
	QPushButton *m_bulk_clear_btn = nullptr;
	bool m_selection_mode = false;
	QSet<QString> m_selected_ids;

	QHBoxLayout *m_filter_row = nullptr;
	QHBoxLayout *m_filter_row_narrow = nullptr;
	QWidget *m_chips = nullptr;
	QWidget *m_extra_filters = nullptr;
	QPushButton *m_filters_btn = nullptr;
	bool m_filters_narrow = false;
	QWidget *m_list_header = nullptr;
	QLabel *m_empty_state_art = nullptr;

	QLineEdit *m_search_input = nullptr;
	QPushButton *m_cat_all_btn = nullptr;
	QPushButton *m_fav_filter_btn = nullptr;
	QPushButton *m_cat_smart_btn = nullptr;
	QPushButton *m_cat_manual_btn = nullptr;

	QComboBox *m_game_filter_combo = nullptr;
	QButtonGroup *m_source_group = nullptr;
	QComboBox *m_date_filter_combo = nullptr;
	QComboBox *m_sort_combo = nullptr;
	QPushButton *m_reset_filters_btn = nullptr;

	// Grid & Scroll
	QScrollArea *m_scroll_area = nullptr;
	QWidget *m_grid_container = nullptr;
	QGridLayout *m_grid_layout = nullptr;
	QStackedWidget *m_view_stack = nullptr;
	QWidget *m_list_container = nullptr;
	QVBoxLayout *m_list_layout = nullptr;
	QToolButton *m_view_grid_btn = nullptr;
	QToolButton *m_view_list_btn = nullptr;
	QButtonGroup *m_view_mode_group = nullptr;
	enum class LibraryViewMode { Grid, List };
	LibraryViewMode m_view_mode = LibraryViewMode::Grid;
	std::vector<ClipListRowWidget *> m_list_rows;
	QFrame *m_empty_state_frame = nullptr;
	QLabel *m_empty_state_title = nullptr;
	QLabel *m_empty_state_desc = nullptr;
	QPushButton *m_empty_state_reset_btn = nullptr;
	QPushButton *m_empty_state_capture_btn = nullptr;

	// Pagination
	QPushButton *m_load_more_btn = nullptr;
	int m_visible_limit = 60;

	// State
	core::ClipFilterOptions m_current_filter;
	int m_grid_revision = 0;
	std::vector<core::ClipMetadata> m_matching_clips;
	std::vector<ClipCardWidget *> m_card_widgets;
	// L-08b: "Today", "Yesterday", ... rows. QPointer: the grid rebuild may delete them first.
	std::vector<QPointer<QWidget>> m_group_headers;
	QTimer *m_search_debounce_timer = nullptr;
	ClipPreviewCache *m_preview_cache = nullptr;
};

} // namespace playtape::frontend
