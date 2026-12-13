#pragma once

// AP-05a: embedded clip player view (A+ direction) replacing the modal ClipPlayerDialog.
// Playback/seek/volume logic is unchanged from the dialog; only the presentation moved.

#include <QString>
#include <QWidget>

class QLabel;
class QPushButton;
class QSlider;
class QHBoxLayout;
class QVBoxLayout;
class QFrame;
class QKeyEvent;
class QHideEvent;

namespace playtape::frontend {

class NativeVideoPlayer;

class ClipPlayerView : public QWidget {
	Q_OBJECT
public:
	explicit ClipPlayerView(QWidget *parent = nullptr);
	~ClipPlayerView() override;

	void play_clip(const QString &file_path);

signals:
	void edit_requested(const QString &file_path);
	void back_requested();
	void diagnostics_requested();
	void copy_file_requested(const QString &file_path);

protected:
	void keyPressEvent(QKeyEvent *event) override;
	void hideEvent(QHideEvent *event) override;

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
	void on_share_clicked();
	void on_fullscreen_clicked();
	void on_error_occurred(const QString &message);

private:
	void setup_ui();
	void build_header_row(QVBoxLayout *layout);
	void build_controls_bar(QVBoxLayout *layout);
	void update_meta_chips();
	void update_index_chips();
	void set_meta_chip(int index, const QString &text);
	void seek_by(qint64 delta_ms);
	void escape_pressed();
	void show_error(const QString &message);
	void hide_error();
	void toggle_fullscreen();
	void update_time_label();
	static QString format_time(qint64 ms);

	QString m_file_path;
	NativeVideoPlayer *m_player = nullptr;

	QLabel *m_title_label = nullptr;
	QLabel *m_meta_chips[4] = {nullptr, nullptr, nullptr, nullptr};
	QFrame *m_error_panel = nullptr;
	QLabel *m_error_text = nullptr;
	QPushButton *m_play_btn = nullptr;
	QSlider *m_seek_slider = nullptr;
	QLabel *m_time_label = nullptr;
	QPushButton *m_mute_btn = nullptr;
	QSlider *m_volume_slider = nullptr;
	QPushButton *m_fullscreen_btn = nullptr;
	QPushButton *m_edit_btn = nullptr;
	QPushButton *m_share_btn = nullptr;
	QPushButton *m_back_btn = nullptr;

	bool m_seeking = false;
	qint64 m_duration_ms = 0;
	qint64 m_current_ms = 0;
};

} // namespace playtape::frontend
