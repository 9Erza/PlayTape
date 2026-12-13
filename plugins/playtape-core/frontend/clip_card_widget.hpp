#pragma once

#include <QWidget>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QMenu>
#include <QPixmap>
#include <QString>

class QCheckBox;
class QKeyEvent;
class QKeyEvent;

#include "../core/clip_metadata.hpp"
#include "clip_item_widget.hpp"

namespace playtape::frontend {

class ClipCardWidget : public ClipItemWidget {
	Q_OBJECT
public:
	explicit ClipCardWidget(const core::ClipMetadata &metadata, QWidget *parent = nullptr);

	const core::ClipMetadata &metadata() const { return m_meta; }
	std::string clip_id() const override { return m_meta.id; }
	void set_selection_mode(bool enabled) override;
	void set_selected(bool selected) override;
	void update_thumbnail(const QString &thumb_path);
	void set_preview_path(const QString &path);
	bool show_preview_at(double progress);
	void clear_preview();

	void set_card_width(int width);
	QSize sizeHint() const override { return QSize(m_card_width, cover_height(m_card_width) + 135); }

private:
	static int cover_height(int card_width);

signals:
	void play_requested(const QString &file_path);
	void edit_requested(const QString &file_path);
	void favorite_toggled(const QString &clip_id, bool favorite);
	void rename_requested(const QString &clip_id);
	void delete_requested(const QString &clip_id);
	void show_in_folder_requested(const QString &file_path);
	void copy_path_requested(const QString &file_path);
	void copy_file_requested(const QString &file_path);
	void selection_toggled(const QString &clip_id, bool selected);

private slots:
	void on_play_clicked();
	void on_edit_clicked();
	void on_favorite_clicked();
	void on_more_menu_requested();
	void on_selection_check_toggled(bool selected);

protected:
	// L-10: drag the card into Discord/Explorer, double-click to play.
	void mousePressEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void mouseDoubleClickEvent(QMouseEvent *event) override;
	void keyPressEvent(QKeyEvent *event) override;
	bool eventFilter(QObject *watched, QEvent *event) override;

private:
	void setup_ui();
	void refresh_display();
	void update_display_title();
	void set_still_thumbnail(const QPixmap &pixmap);
	QPoint m_press_pos;
	bool m_press_active = false;
	bool m_selection_mode = false;
	bool m_selected = false;

	core::ClipMetadata m_meta;
	int m_card_width = 0;
	QString m_loaded_thumbnail_path;
	QString m_preview_path;
	QPixmap m_still_thumbnail;
	QPixmap m_preview_sprite;
	int m_preview_frame = -1;

	QFrame *m_thumb_container = nullptr;
	QLabel *m_thumb_label = nullptr;
	QLabel *m_duration_badge = nullptr;
	QLabel *m_codec_badge = nullptr;
	QLabel *m_export_badge = nullptr;
	QLabel *m_missing_badge = nullptr;
	QLabel *m_smart_badge = nullptr;
	QPushButton *m_fav_btn = nullptr;
	QCheckBox *m_select_check = nullptr;

	QLabel *m_game_badge = nullptr;
	QLabel *m_title_label = nullptr;
	QLabel *m_meta_label = nullptr;

	QPushButton *m_play_btn = nullptr;
	QPushButton *m_edit_btn = nullptr;
	QPushButton *m_menu_btn = nullptr;
};

} // namespace playtape::frontend
