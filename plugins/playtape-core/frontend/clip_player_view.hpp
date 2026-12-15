#pragma once

// AP-05a / APP-03: the clip player inside the workspace — header, picture, one row of controls,
// full screen with the controls over the picture.

#include <QString>
#include <QStringList>
#include <QWidget>

#include <optional>

class QBoxLayout;
class QFrame;
class QGridLayout;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QSlider;
class QTimer;
class QVBoxLayout;

namespace playtape::core {
struct ClipMetadata;
} // namespace playtape::core

namespace playtape::frontend {

class NativeVideoPlayer;
class SeekSlider;

class ClipPlayerView : public QWidget {
	Q_OBJECT
public:
	explicit ClipPlayerView(QWidget *parent = nullptr);
	~ClipPlayerView() override;

	void play_clip(const QString &file_path);
	// The game and title of the loaded clip, for the title bar.
	QStringList crumbs() const;

signals:
	void edit_requested(const QString &file_path);
	void back_requested();
	void diagnostics_requested();
	void copy_file_requested(const QString &file_path);
	// The video wants the whole window: the workspace hides its chrome.
	void fullscreen_changed(bool fullscreen);

protected:
	bool eventFilter(QObject *watched, QEvent *event) override;
	void keyPressEvent(QKeyEvent *event) override;
	void hideEvent(QHideEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;

private slots:
	void on_play_pause_clicked();
	void on_seek_slider_moved(int position);
	void on_seek_slider_released();
	void on_position_changed(qint64 ms);
	void on_duration_changed(qint64 ms);
	void on_playback_state_changed(bool playing);
	void on_volume_changed(int value);
	void on_mute_clicked();
	void on_edit_clicked();
	void on_share_clicked();
	void on_error_occurred(const QString &message);

private:
	// Construction (clip_player_view_build.cpp)
	void setup_ui();
	void build_header();
	void build_video();
	void build_error_panel();
	void build_controls();
	void place_chips(bool in_title_row);
	void fit_controls();

	// Full screen (clip_player_view_fullscreen.cpp)
	void set_immersive(bool on);
	void apply_immersive_layout(bool on);
	void show_overlay();
	void hide_overlay();

	void load_details(const std::optional<core::ClipMetadata> &clip);
	void update_meta_chips(const std::optional<core::ClipMetadata> &clip);
	void set_meta_chip(int index, const QString &text);
	void elide_title();
	void show_more_menu();
	void seek_by(qint64 delta_ms);
	void escape_pressed();
	void show_error(const QString &message);
	void hide_error();
	void update_time_label();

	static constexpr int kChips = 5; // game, picture, codec and size, date, smart event

	QString m_file_path;
	QString m_title;
	QString m_game;
	NativeVideoPlayer *m_player = nullptr;

	QVBoxLayout *m_root = nullptr;
	QWidget *m_header = nullptr;
	QHBoxLayout *m_title_row = nullptr;
	QWidget *m_chips = nullptr;
	QGridLayout *m_video_stack = nullptr;
	QWidget *m_overlay = nullptr; // caption and controls; moves over the picture in full screen
	QWidget *m_caption = nullptr;
	QLabel *m_caption_title = nullptr;
	QLabel *m_caption_line = nullptr;
	QHBoxLayout *m_controls_row = nullptr;
	QWidget *m_exit_hint = nullptr;
	QTimer *m_overlay_timer = nullptr;

	QLabel *m_title_label = nullptr;
	QLabel *m_meta_chips[kChips] = {};
	QFrame *m_error_panel = nullptr;
	QLabel *m_error_text = nullptr;
	QPushButton *m_play_btn = nullptr;
	SeekSlider *m_seek_slider = nullptr;
	QLabel *m_time_label = nullptr;
	QPushButton *m_mute_btn = nullptr;
	QSlider *m_volume_slider = nullptr;
	QPushButton *m_fullscreen_btn = nullptr;
	QPushButton *m_edit_btn = nullptr;
	QPushButton *m_share_btn = nullptr;

	bool m_immersive = false;
	Qt::WindowStates m_restore_state;
	bool m_seeking = false;
	qint64 m_duration_ms = 0;
	qint64 m_current_ms = 0;
	double m_marker_sec = -1.0;
};

} // namespace playtape::frontend
