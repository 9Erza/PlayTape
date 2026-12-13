#pragma once

// AP-04b: one clip as a list row (list view of the library; same signals as ClipCardWidget).

#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QPixmap>
#include <QString>

class QCheckBox;
class QKeyEvent;
class QMouseEvent;

#include "../core/clip_metadata.hpp"
#include "clip_item_widget.hpp"

namespace playtape::frontend {

class ClipCover;

class ClipListRowWidget : public ClipItemWidget {
	Q_OBJECT
public:
	explicit ClipListRowWidget(const core::ClipMetadata &metadata, QWidget *parent = nullptr);

	const core::ClipMetadata &metadata() const { return m_meta; }
	std::string clip_id() const override { return m_meta.id; }
	void set_selection_mode(bool enabled) override;
	void set_selected(bool selected) override;
	void update_thumbnail(const QString &thumb_path);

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
	void mousePressEvent(QMouseEvent *event) override;
	void keyPressEvent(QKeyEvent *event) override;
	bool eventFilter(QObject *watched, QEvent *event) override;

private:
	void setup_ui();
	void refresh_display();
	void update_badges();
	void update_favorite_button();
	bool handle_row_press(const QMouseEvent *event);

	core::ClipMetadata m_meta;
	bool m_selection_mode = false;
	bool m_selected = false;

	ClipCover *m_thumb = nullptr;
	QLabel *m_title = nullptr;
	QLabel *m_meta_lbl = nullptr;
	QLabel *m_duration_badge = nullptr;
	QLabel *m_missing_badge = nullptr;
	QLabel *m_smart_badge = nullptr;
	QPushButton *m_fav_btn = nullptr;
	QCheckBox *m_select_check = nullptr;
	QPushButton *m_play_btn = nullptr;
	QPushButton *m_edit_btn = nullptr;
	QPushButton *m_menu_btn = nullptr;
};

} // namespace playtape::frontend
