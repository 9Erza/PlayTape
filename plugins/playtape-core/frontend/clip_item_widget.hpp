#pragma once

// One clip in the library, as a grid card or a list row: the signals, the context menu, favorite,
// selection, keyboard and drag-out that both share (AP-04b).

#include "../core/clip_metadata.hpp"

#include <QFrame>
#include <QPoint>
#include <QString>

#include <string>

class QCheckBox;
class QKeyEvent;
class QMenu;
class QMouseEvent;

namespace playtape::frontend {

class ClipItemWidget : public QFrame {
	Q_OBJECT
public:
	ClipItemWidget(const core::ClipMetadata &metadata, QWidget *parent);

	const core::ClipMetadata &metadata() const { return m_meta; }
	std::string clip_id() const { return m_meta.id; }

	void set_selection_mode(bool enabled);
	void set_selected(bool selected);
	virtual void update_thumbnail(const QString &thumb_path) = 0;

	// The context menu; its actions already emit this widget's signals.
	QMenu *build_menu(QWidget *parent);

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

protected:
	virtual void refresh_display() = 0;
	virtual QPixmap drag_pixmap() const = 0;
	// The check box of the selection mode; the card and the row place it themselves.
	QCheckBox *make_select_check(QWidget *parent);
	void toggle_favorite();
	QString path() const { return QString::fromStdString(m_meta.file_path); }
	QString title() const;

	// L-10: drag into Discord/Explorer, double-click to play.
	void mousePressEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void mouseDoubleClickEvent(QMouseEvent *event) override;
	void keyPressEvent(QKeyEvent *event) override;

	core::ClipMetadata m_meta;

private:
	void play();
	void show_menu();
	void apply_selected_look(bool selected);
	bool selects(const QMouseEvent *event) const;

	QCheckBox *m_select_check = nullptr;
	QPoint m_press_pos;
	bool m_press_active = false;
	bool m_selection_mode = false;
	bool m_selected = false;
};

} // namespace playtape::frontend
