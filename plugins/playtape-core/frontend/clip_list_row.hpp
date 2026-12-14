#pragma once

// AP-04b: one clip as a table row of the list view, and the column headings above the rows.

#include "clip_item_widget.hpp"

#include <QVector>

#include <functional>

class QHBoxLayout;
class QLabel;

namespace playtape::frontend {

class ClipCover;

// Columns of the list view; the name stretches, the others have fixed widths.
enum ClipListColumn { ColumnName = -1, ColumnGame, ColumnLength, ColumnResolution, ColumnAudio, ColumnSize, ColumnDate };

class ClipListRowWidget : public ClipItemWidget {
	Q_OBJECT
public:
	explicit ClipListRowWidget(const core::ClipMetadata &metadata, QWidget *parent = nullptr);

	void update_thumbnail(const QString &thumb_path) override;

protected:
	void refresh_display() override;
	QPixmap drag_pixmap() const override;
	void resizeEvent(QResizeEvent *event) override;

private:
	ClipCover *m_thumb = nullptr;
	QLabel *m_title = nullptr;
	QLabel *m_mark = nullptr; // favorite star or the missing-file note
	QVector<QLabel *> m_cells;
};

// The headings of the list: a click on Name, Length, Size or Date asks to sort by it.
QWidget *make_clip_list_header(QWidget *parent, const std::function<void(ClipListColumn column)> &sort_by);
// Puts the arrow on the heading the list is sorted by.
void mark_clip_list_sort(QWidget *header, ClipListColumn column, bool descending);

} // namespace playtape::frontend
