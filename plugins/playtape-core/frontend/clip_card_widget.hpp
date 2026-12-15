#pragma once

// A++ grid card: a 16:9 picture with its badges, the title and one line of facts.

#include "clip_item_widget.hpp"

#include <QPixmap>

class QLabel;
class QPushButton;

namespace playtape::frontend {

class ClipCardWidget : public ClipItemWidget {
	Q_OBJECT
public:
	explicit ClipCardWidget(const core::ClipMetadata &metadata, QWidget *parent = nullptr);

	void update_thumbnail(const QString &thumb_path) override;
	void set_preview_path(const QString &path);
	bool show_preview_at(double progress);
	void clear_preview();

	void set_card_width(int width);
	QSize sizeHint() const override { return QSize(m_card_width, m_card_width * 9 / 16 + 46); }

protected:
	void refresh_display() override;
	QPixmap drag_pixmap() const override;
	bool eventFilter(QObject *watched, QEvent *event) override;
	void enterEvent(QEnterEvent *event) override;
	void leaveEvent(QEvent *event) override;
	void focusInEvent(QFocusEvent *event) override;
	void focusOutEvent(QFocusEvent *event) override;

private:
	void setup_ui();
	void build_overlays();
	void update_texts();
	void update_favorite();
	void update_ring();
	void set_still_thumbnail(const QPixmap &pixmap);

	int m_card_width = 0;
	QString m_loaded_thumbnail_path;
	QString m_preview_path;
	QPixmap m_still_thumbnail;
	QPixmap m_preview_sprite;
	int m_preview_frame = -1;

	QWidget *m_thumb_container = nullptr;
	QLabel *m_thumb_label = nullptr;
	QLabel *m_duration_badge = nullptr;
	QLabel *m_tag_badge = nullptr;
	QLabel *m_missing_badge = nullptr;
	QPushButton *m_fav_btn = nullptr;
	QLabel *m_title_label = nullptr;
	QLabel *m_meta_label = nullptr;
};

} // namespace playtape::frontend
