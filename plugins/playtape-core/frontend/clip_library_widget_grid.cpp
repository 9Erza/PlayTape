// QA-11a: the clip library's card grid: filtering, rebuilding, date groups and layout.

#include "clip_library_widget.hpp"
#include "clip_preview_cache.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "views/clip_text.hpp"
#include "workspace_theme.hpp"

#include "playtape/logic/grid_layout.hpp"

#include <QButtonGroup>
#include <QClipboard>
#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QLabel>
#include <QMimeData>
#include <QPainter>
#include <QScrollBar>
#include <QStackedWidget>
#include <QToolButton>
#include <QUrl>

#include <algorithm>
#include <optional>

namespace playtape::frontend {

namespace {

void destroy_widget(QWidget *widget)
{
	widget->hide();
	widget->setParent(nullptr);
	delete widget;
}

// Removes every item from `layout`; the widgets inside are destroyed only when asked to.
void take_all_items(QLayout *layout, bool delete_widgets)
{
	while (QLayoutItem *item = layout->takeAt(0)) {
		if (delete_widgets && item->widget()) destroy_widget(item->widget());
		delete item;
	}
}

// L-10: a file (not text) on the clipboard: Ctrl+V in Discord uploads it, in Explorer copies it.
void copy_file_to_clipboard(const QString &file_path)
{
	auto *mime = new QMimeData();
	mime->setUrls({QUrl::fromLocalFile(file_path)});
	QGuiApplication::clipboard()->setMimeData(mime);
}

// The scroll value that keeps `anchor` where it was, or the previous value when it is gone.
int anchored_scroll_value(const std::vector<ClipCardWidget *> &cards, const LibraryScrollAnchor &anchor)
{
	if (anchor.clip_id.empty()) return anchor.previous_scroll;
	for (const auto *card : cards) {
		if (card->metadata().id == anchor.clip_id) return card->y() + anchor.offset;
	}
	return anchor.previous_scroll;
}

logic::DateGroup date_group_of(const core::ClipMetadata &meta, const QDate &today)
{
	const QDate day = QDateTime::fromSecsSinceEpoch(meta.created_at).date();
	return logic::date_group_for_days_ago(day.daysTo(today));
}

QString group_header_text(logic::DateGroup group)
{
	static const char *keys[] = {"PlayTape.Clips.GroupToday", "PlayTape.Clips.GroupYesterday",
				     "PlayTape.Clips.GroupWeek", "PlayTape.Clips.GroupMonth",
				     "PlayTape.Clips.GroupOlder"};
	static const char *fallbacks[] = {"Dziś", "Wczoraj", "Ostatnie 7 dni", "Ostatnie 30 dni", "Wcześniej"};
	const int index = static_cast<int>(group);
	return tr_text(keys[index], fallbacks[index]);
}

int grid_total_height(const LibraryGridMetrics &metrics, const LibraryGridRows &rows)
{
	const int row_count = rows.card_rows + rows.header_rows;
	return rows.card_rows * metrics.card_h + rows.header_rows * kLibraryGroupHeaderHeight +
	       std::max(0, row_count - 1) * kLibraryGridSpacing + 60;
}

// "Today  5 ——————" above a date group; the list shows the name alone.
QWidget *make_group_header(QWidget *parent, logic::DateGroup group, int count)
{
	auto *header = new QWidget(parent);
	header->setFixedHeight(kLibraryGroupHeaderHeight);
	auto *layout = new QHBoxLayout(header);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(10);
	auto *name = new QLabel(group_header_text(group), header);
	name->setObjectName("PlayTapeLibraryDate");
	layout->addWidget(name);
	if (count < 0) {
		name->setProperty("list", true);
		layout->addStretch(1);
		return header;
	}
	auto *total = new QLabel(tr_text("PlayTape.Clips.ClipCount", "Klipy: %1").arg(count), header);
	total->setObjectName("PlayTapeLibraryDateCount");
	layout->addWidget(total);
	auto *rule = new QFrame(header);
	rule->setObjectName("PlayTapeLibraryRule");
	rule->setFixedHeight(1);
	layout->addWidget(rule, 1);
	return header;
}

// The film frame of the empty states, with the icon of the reason in the middle.
QPixmap empty_art(const QIcon &icon)
{
	QPixmap art(216, 144);
	art.fill(Qt::transparent);
	QPainter painter(&art);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.setPen(Qt::NoPen);
	painter.setBrush(theme_color("@surface2@"));
	for (int x = 4; x < 200; x += 22) {
		painter.drawRoundedRect(QRect(x, 0, 12, 8), 2, 2);
		painter.drawRoundedRect(QRect(x, 136, 12, 8), 2, 2);
	}
	painter.setPen(QPen(theme_color("@strokeHover@"), 1));
	painter.setBrush(theme_color("@surface@"));
	painter.drawRoundedRect(QRectF(0.5, 16.5, 215, 111), 10, 10);
	icon.paint(&painter, QRect(92, 56, 32, 32));
	return art;
}

struct ColumnSort {
	ClipListColumn column;
	core::ClipSortMode first; // picked by the first click
	core::ClipSortMode second;
	bool first_descends;
};

constexpr ColumnSort kColumnSorts[] = {
	{ColumnName, core::ClipSortMode::NameAsc, core::ClipSortMode::NameDesc, false},
	{ColumnLength, core::ClipSortMode::DurationDesc, core::ClipSortMode::DurationAsc, true},
	{ColumnSize, core::ClipSortMode::SizeDesc, core::ClipSortMode::SizeAsc, true},
	{ColumnDate, core::ClipSortMode::NewestFirst, core::ClipSortMode::OldestFirst, true},
};

} // namespace

// ---------------------------------------------------------------------------------------------
// Layout container

void ClipLibraryWidget::install_fresh_grid_layout()
{
	m_grid_layout = new QGridLayout();
	m_grid_layout->setContentsMargins(0, 0, 0, 0);
	m_grid_layout->setSpacing(kLibraryGridSpacing);
	m_grid_layout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
	auto *container_layout = m_grid_container ? qobject_cast<QVBoxLayout *>(m_grid_container->layout()) : nullptr;
	if (container_layout) container_layout->insertLayout(0, m_grid_layout);
}

void ClipLibraryWidget::clear_grid_layout(bool delete_widgets)
{
	if (m_grid_layout) {
		take_all_items(m_grid_layout, delete_widgets);
		delete m_grid_layout;
		install_fresh_grid_layout();
	}
	if (delete_widgets && m_grid_container) m_grid_container->setMinimumHeight(0);
}

// ---------------------------------------------------------------------------------------------
// Rebuild

void ClipLibraryWidget::read_filter_from_controls()
{
	m_current_filter.search_query = m_search_input->text().trimmed().toStdString();
	m_current_filter.game_filter = m_game_filter_combo->currentData().toString().toStdString();
	m_current_filter.source_filter = static_cast<core::ClipSourceFilter>(m_source_group->checkedId());
	m_current_filter.date_filter = static_cast<core::ClipDateFilter>(m_date_filter_combo->currentData().toInt());
	m_current_filter.sort_mode = static_cast<core::ClipSortMode>(m_sort_combo->currentData().toInt());
	m_current_filter.favorites_only = m_fav_filter_btn->isChecked();
}

// With an unchanged filter the grid keeps its scroll position across the rebuild.
LibraryScrollAnchor ClipLibraryWidget::capture_scroll_anchor(bool keep_position) const
{
	LibraryScrollAnchor anchor;
	anchor.previous_scroll = keep_position ? m_scroll_area->verticalScrollBar()->value() : 0;
	if (anchor.previous_scroll <= 0) return anchor;
	for (const auto *card : m_card_widgets) {
		if (card->geometry().bottom() < anchor.previous_scroll) continue;
		anchor.clip_id = card->metadata().id;
		anchor.offset = anchor.previous_scroll - card->y();
		break;
	}
	return anchor;
}

void ClipLibraryWidget::restore_scroll_anchor(int revision, const LibraryScrollAnchor &anchor)
{
	QTimer::singleShot(0, this, [this, revision, anchor] {
		if (revision != m_grid_revision) return;
		m_scroll_area->verticalScrollBar()->setValue(anchored_scroll_value(m_card_widgets, anchor));
	});
}

void ClipLibraryWidget::update_library_summary(size_t shown, size_t total)
{
	m_visible_count_label->setText(shown == total
					       ? tr_text("PlayTape.Clips.ClipCount", "Klipy: %1").arg(total)
					       : tr_text("PlayTape.Clips.ClipCountOf", "Klipy: %1 z %2").arg(shown).arg(total));
	m_size_label->setText(
		size_text(core::ClipIndexManager::instance().total_library_size_bytes()));
	core::ClipFilterOptions unfiltered;
	unfiltered.sort_mode = m_current_filter.sort_mode;
	unfiltered.game_filter = "all"; // PT_NO_LOC
	m_reset_filters_btn->setVisible(!(m_current_filter == unfiltered));
}

void ClipLibraryWidget::show_empty_state(size_t total_clips)
{
	if (m_view_stack) m_view_stack->setCurrentWidget(m_grid_container); // empty state lives in the grid page
	const bool no_clips_at_all = total_clips == 0;
	m_preview_cache->cancel();
	m_empty_state_frame->setVisible(true);
	m_list_header->setVisible(false);
	m_load_more_btn->setVisible(false);
	m_empty_state_capture_btn->setVisible(no_clips_at_all);
	const QColor ink = theme_color("@accent@");
	m_empty_state_art->setPixmap(
		empty_art(no_clips_at_all ? IconHelper::film_icon(32, ink) : IconHelper::search_x_icon(32, ink)));
	m_empty_state_title->setText(no_clips_at_all ? tr_text("PlayTape.Clips.NoneYetTitle", "Nie masz jeszcze nagrań")
						     : tr_text("PlayTape.Clips.NoMatchTitle", "Nie znaleziono nagrań"));
	const QString query = m_search_input->text().trimmed();
	QString reason = query.isEmpty()
				 ? tr_text("PlayTape.Clips.NoMatchFilters", "Żaden klip nie pasuje do wybranych filtrów.")
				 : tr_text("PlayTape.Clips.NoMatchQuery", "Żaden klip nie pasuje do „%1”.").arg(query);
	m_empty_state_desc->setText(no_clips_at_all ? clip_library_empty_hint() : reason);
	if (m_empty_state_reset_btn) m_empty_state_reset_btn->setVisible(!no_clips_at_all);
}

// A click on a column heading picks that sort; a second click turns it around.
void ClipLibraryWidget::sort_by_column(ClipListColumn column)
{
	const auto current = static_cast<core::ClipSortMode>(m_sort_combo->currentData().toInt());
	for (const ColumnSort &sort : kColumnSorts) {
		if (sort.column != column) continue;
		const core::ClipSortMode next = current == sort.first ? sort.second : sort.first;
		m_sort_combo->setCurrentIndex(m_sort_combo->findData(static_cast<int>(next)));
		return;
	}
}

void ClipLibraryWidget::show_sort_mark()
{
	const auto current = static_cast<core::ClipSortMode>(m_sort_combo->currentData().toInt());
	for (const ColumnSort &sort : kColumnSorts) {
		if (current != sort.first && current != sort.second) continue;
		const bool descending = current == (sort.first_descends ? sort.first : sort.second);
		mark_clip_list_sort(m_list_header, sort.column, descending);
		return;
	}
}

void ClipLibraryWidget::connect_item(ClipItemWidget *item)
{
	connect(item, &ClipItemWidget::play_requested, this, &ClipLibraryWidget::handle_play_requested);
	connect(item, &ClipItemWidget::edit_requested, this, &ClipLibraryWidget::handle_edit_requested);
	connect(item, &ClipItemWidget::favorite_toggled, this, &ClipLibraryWidget::handle_favorite_toggled);
	connect(item, &ClipItemWidget::rename_requested, this, &ClipLibraryWidget::handle_rename_requested);
	connect(item, &ClipItemWidget::delete_requested, this, &ClipLibraryWidget::handle_delete_requested);
	connect(item, &ClipItemWidget::show_in_folder_requested, this, &ClipLibraryWidget::handle_show_folder_requested);
	connect(item, &ClipItemWidget::copy_path_requested, this, &ClipLibraryWidget::handle_copy_path_requested);
	connect(item, &ClipItemWidget::copy_file_requested, this, &copy_file_to_clipboard);
	connect(item, &ClipItemWidget::selection_toggled, this, &ClipLibraryWidget::handle_selection_toggled);
}

void ClipLibraryWidget::prepare_item(ClipItemWidget *item)
{
	connect_item(item);
	item->set_selection_mode(m_selection_mode);
	item->set_selected(m_selected_ids.contains(QString::fromStdString(item->clip_id())));

	// If thumbnail not yet ready (or its cached file was removed), request generation
	const auto &meta = item->metadata();
	if (meta.thumbnail_path.empty() || !QFile::exists(QString::fromStdString(meta.thumbnail_path))) {
		core::ClipIndexManager::instance().request_thumbnail(meta.id);
	}
}

ClipCardWidget *ClipLibraryWidget::create_card(const core::ClipMetadata &meta)
{
	auto *card = new ClipCardWidget(meta, m_grid_container);
	prepare_item(card);
	return card;
}

// Creates the cards of the current page (m_visible_limit) and lays them out.
void ClipLibraryWidget::show_card_grid()
{
	m_empty_state_frame->setVisible(false);
	if (m_empty_state_reset_btn) m_empty_state_reset_btn->setVisible(false);

	const int limit = std::min(static_cast<int>(m_matching_clips.size()), m_visible_limit);
	m_load_more_btn->setVisible(m_matching_clips.size() > static_cast<size_t>(limit));
	m_list_header->setVisible(m_view_mode == LibraryViewMode::List);
	if (m_view_mode == LibraryViewMode::List) {
		if (m_view_stack) m_view_stack->setCurrentWidget(m_list_container);
		for (int i = 0; i < limit; ++i) {
			m_list_rows.push_back(create_row(m_matching_clips[i]));
		}
		relayout_list();
		return;
	}
	if (m_view_stack) m_view_stack->setCurrentWidget(m_grid_container);
	for (int i = 0; i < limit; ++i) {
		m_card_widgets.push_back(create_card(m_matching_clips[i]));
	}
	relayout_grid();
}

void ClipLibraryWidget::apply_filters_and_rebuild_grid()
{
	const auto previous_filter = m_current_filter;
	read_filter_from_controls();

	const int revision = ++m_grid_revision;
	const LibraryScrollAnchor anchor = capture_scroll_anchor(previous_filter == m_current_filter);
	m_matching_clips = core::ClipIndexManager::instance().get_filtered_clips(m_current_filter);
	prune_selection();

	const size_t total_clips = core::ClipIndexManager::instance().total_clip_count();
	update_library_summary(m_matching_clips.size(), total_clips);
	show_sort_mark();

	// Clean out existing card widgets completely
	clear_grid_layout(true);
	m_card_widgets.clear();
	clear_list_rows();
	remove_group_headers();

	m_scroll_area->setVerticalScrollBarPolicy(m_matching_clips.empty() ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAlwaysOn);
	if (m_matching_clips.empty()) {
		show_empty_state(total_clips);
		return;
	}

	show_card_grid();
	restore_scroll_anchor(revision, anchor);
	prepare_previews();
}

ClipCardWidget *ClipLibraryWidget::card_for(const std::string &clip_id) const
{
	for (auto *card : m_card_widgets) {
		if (card && card->clip_id() == clip_id) return card;
	}
	return nullptr;
}

// ---------------------------------------------------------------------------------------------
// Layout

LibraryGridMetrics ClipLibraryWidget::compute_grid_metrics() const
{
	const int available_width = m_scroll_area->viewport()->width();
	LibraryGridMetrics metrics;
	metrics.cols = std::min(kLibraryMaxColumns, logic::fit_grid(available_width, kLibraryMinCardWidth,
								    kLibraryGridSpacing, kLibraryGridSpacing).columns);
	metrics.card_w = std::max(kLibraryMinCardWidth,
				  (available_width - kLibraryGridSpacing * (metrics.cols - 1)) / metrics.cols);
	return metrics;
}

// L-08b: only the date sorts get "Today", "Yesterday", ... section rows.
bool ClipLibraryWidget::grouped_by_date() const
{
	const int mode = m_sort_combo ? m_sort_combo->currentData().toInt() : -1;
	return mode == static_cast<int>(core::ClipSortMode::NewestFirst) ||
	       mode == static_cast<int>(core::ClipSortMode::OldestFirst);
}

void ClipLibraryWidget::remove_group_headers()
{
	for (const auto &header : m_group_headers) {
		if (!header) continue;
		header->hide();
		header->deleteLater();
	}
	m_group_headers.clear();
}

// Matching clips per date group, so a heading can say how many there are beyond the shown page.
std::array<int, kLibraryDateGroups> ClipLibraryWidget::date_group_counts() const
{
	std::array<int, kLibraryDateGroups> counts{};
	const QDate today = QDate::currentDate();
	for (const auto &clip : m_matching_clips) ++counts[static_cast<int>(date_group_of(clip, today))];
	return counts;
}

// Starts a new row with the section header of `group` (a half-filled row is closed first).
void ClipLibraryWidget::begin_date_group(logic::DateGroup group, int cols, LibraryGridCursor &cursor, LibraryGridRows &rows)
{
	if (cursor.col != 0) {
		++cursor.row;
		cursor.col = 0;
	}
	QWidget *header = make_group_header(m_grid_container, group, date_group_counts()[static_cast<int>(group)]);
	m_grid_layout->addWidget(header, cursor.row, 0, 1, cols, Qt::AlignBottom);
	m_grid_layout->setRowMinimumHeight(cursor.row, kLibraryGroupHeaderHeight);
	m_group_headers.push_back(header);
	++rows.header_rows;
	++cursor.row;
}

LibraryGridRows ClipLibraryWidget::place_cards(const LibraryGridMetrics &metrics, bool group_by_date)
{
	const QDate today = QDate::currentDate();
	LibraryGridCursor cursor;
	LibraryGridRows rows;
	std::optional<logic::DateGroup> last_group;
	for (auto *card : m_card_widgets) {
		const auto group = date_group_of(card->metadata(), today);
		if (group_by_date && group != last_group) {
			begin_date_group(group, metrics.cols, cursor, rows);
			last_group = group;
		}
		if (cursor.col == 0) {
			m_grid_layout->setRowMinimumHeight(cursor.row, metrics.card_h);
			++rows.card_rows;
		}
		m_grid_layout->addWidget(card, cursor.row, cursor.col, Qt::AlignTop | Qt::AlignLeft);
		if (++cursor.col >= metrics.cols) {
			cursor.col = 0;
			++cursor.row;
		}
	}
	return rows;
}

ClipListRowWidget *ClipLibraryWidget::create_row(const core::ClipMetadata &meta)
{
	auto *row = new ClipListRowWidget(meta, m_list_container);
	prepare_item(row);
	return row;
}

void ClipLibraryWidget::relayout_list()
{
	if (!m_list_layout) return;
	remove_group_headers();
	take_all_items(m_list_layout, false);
	const bool group_by_date = grouped_by_date();
	const QDate today = QDate::currentDate();
	std::optional<logic::DateGroup> last_group;
	int index = 0;
	for (auto *row : m_list_rows) {
		const auto group = date_group_of(row->metadata(), today);
		if (group_by_date && group != last_group) {
			QWidget *header = make_group_header(m_list_container, group, -1);
			m_list_layout->addWidget(header);
			header->show();
			m_group_headers.push_back(header);
			last_group = group;
		}
		row->setProperty("zebra", ++index % 2 == 0);
		m_list_layout->addWidget(row);
	}
	m_list_layout->addStretch(1);
}

void ClipLibraryWidget::clear_list_rows()
{
	if (m_list_layout) take_all_items(m_list_layout, true);
	m_list_rows.clear();
}

void ClipLibraryWidget::set_view_mode(int mode_id)
{
	const LibraryViewMode mode = mode_id == 1 ? LibraryViewMode::List : LibraryViewMode::Grid;
	if (m_view_mode == mode) return;
	m_view_mode = mode;
	if (m_view_grid_btn) m_view_grid_btn->setChecked(mode == LibraryViewMode::Grid);
	if (m_view_list_btn) m_view_list_btn->setChecked(mode == LibraryViewMode::List);
	apply_filters_and_rebuild_grid();
}

void ClipLibraryWidget::on_view_mode_changed(int id)
{
	set_view_mode(id);
}

void ClipLibraryWidget::relayout_grid()
{
	if (!m_grid_layout) return;

	take_all_items(m_grid_layout, false);
	if (m_card_widgets.empty()) {
		if (m_grid_container) m_grid_container->setMinimumHeight(0);
		return;
	}

	LibraryGridMetrics metrics = compute_grid_metrics();
	for (auto *card : m_card_widgets) {
		card->set_card_width(metrics.card_w);
	}
	metrics.card_h = m_card_widgets.front()->height();

	// Recreate QGridLayout to completely reset rowCount and row heights
	delete m_grid_layout;
	install_fresh_grid_layout();
	for (int c = 0; c < metrics.cols; ++c) {
		m_grid_layout->setColumnMinimumWidth(c, metrics.card_w);
	}

	remove_group_headers();
	const LibraryGridRows rows = place_cards(metrics, grouped_by_date());

	m_grid_container->setMinimumHeight(grid_total_height(metrics, rows));
	m_grid_container->updateGeometry();
	m_grid_layout->activate();
}

} // namespace playtape::frontend
