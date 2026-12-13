#pragma once

// A-01c1: "Ostatnio Zapisana Powtórka" card extracted from the Games view.

#include <QFrame>

class QLabel;
class QPushButton;

namespace playtape::frontend {

class RecentClipCard : public QFrame {
	Q_OBJECT

public:
	explicit RecentClipCard(QWidget *parent = nullptr);

	void refresh();
	QString current_clip_path() const;

signals:
	void play_requested(const QString &file_path);
	void edit_requested(const QString &file_path);
	void library_requested();

protected:
	void resizeEvent(QResizeEvent *event) override;

private:
	QString resolve_clip_path() const;

	QFrame *m_thumb_box = nullptr;
	QLabel *m_thumb = nullptr;
	QLabel *m_game_badge = nullptr;
	QLabel *m_quality_badge = nullptr;
	QLabel *m_duration_badge = nullptr;
	QFrame *m_empty_box = nullptr;
	QLabel *m_title = nullptr;
	QLabel *m_meta = nullptr;
	QPushButton *m_play_btn = nullptr;
	QPushButton *m_edit_btn = nullptr;
	QPushButton *m_folder_btn = nullptr;
};

} // namespace playtape::frontend
