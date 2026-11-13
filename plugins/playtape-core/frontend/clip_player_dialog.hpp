#pragma once

#include <QDialog>
#include <QString>

class QLabel;
class QPushButton;
class QSlider;
class QHBoxLayout;
class QVBoxLayout;
class QKeyEvent;
class QCloseEvent;

namespace playtape::frontend {

class NativeVideoPlayer;

class ClipPlayerDialog : public QDialog {
	Q_OBJECT

public:
	explicit ClipPlayerDialog(const QString &file_path, QWidget *parent = nullptr);
	~ClipPlayerDialog() override;

	void play_clip(const QString &file_path);

signals:
	void edit_requested(const QString &file_path);

protected:
	void keyPressEvent(QKeyEvent *event) override;
	void closeEvent(QCloseEvent *event) override;

private slots:
	void on_play_pause_clicked();
	void on_seek_slider_moved(int position_sec);
	void on_seek_slider_released();
	void on_position_changed(qint64 ms);
	void on_duration_changed(qint64 ms);
	void on_playback_state_changed(bool playing);
	void on_volume_changed(int value);
	void on_mute_clicked();
	void on_edit_clicked();
	void on_open_folder_clicked();

private:
	void setup_ui();
	void update_time_label();
	static QString format_time(qint64 ms);

	QString m_file_path;
	NativeVideoPlayer *m_player = nullptr;

	QLabel *m_title_label = nullptr;
	QLabel *m_info_label = nullptr;
	QPushButton *m_play_btn = nullptr;
	QSlider *m_seek_slider = nullptr;
	QLabel *m_time_label = nullptr;
	QPushButton *m_mute_btn = nullptr;
	QSlider *m_volume_slider = nullptr;
	QPushButton *m_edit_btn = nullptr;
	QPushButton *m_folder_btn = nullptr;
	QPushButton *m_close_btn = nullptr;

	bool m_seeking = false;
	qint64 m_duration_ms = 0;
	qint64 m_current_ms = 0;
};

} // namespace playtape::frontend
