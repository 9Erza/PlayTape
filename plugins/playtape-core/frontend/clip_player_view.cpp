#include "clip_player_view.hpp"
#include "tr_text.hpp"
#include "native_video_player.hpp"
#include "icon_helper.hpp"
#include "core/clip_index_manager.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QFrame>
#include <QFileInfo>
#include <QDesktopServices>
#include <QUrl>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QHideEvent>
#include <algorithm>

namespace playtape::frontend {

namespace {

class ClickableSeekSlider : public QSlider {
public:
	explicit ClickableSeekSlider(Qt::Orientation orientation, QWidget *parent = nullptr)
		: QSlider(orientation, parent)
	{
	}

protected:
	void mousePressEvent(QMouseEvent *event) override
	{
		if (event->button() == Qt::LeftButton) {
			const double w = static_cast<double>(width());
			if (w > 0.0) {
				const double pos = std::clamp(event->position().x() / w, 0.0, 1.0);
				const int val = minimum() + static_cast<int>(std::round(pos * (maximum() - minimum())));
				setValue(val);
				emit sliderMoved(val);
				emit sliderReleased();
			}
		}
		QSlider::mousePressEvent(event);
	}
};

void set_controls_enabled(QPushButton *play, QSlider *seek, QPushButton *edit, bool enabled)
{
	if (play) play->setEnabled(enabled);
	if (seek) seek->setEnabled(enabled);
	if (edit) edit->setEnabled(enabled);
}

} // namespace

ClipPlayerView::ClipPlayerView(QWidget *parent) : QWidget(parent)
{
	setObjectName("PlayTapePlayerView");
	setup_ui();
}

ClipPlayerView::~ClipPlayerView()
{
	if (m_player) {
		m_player->stop();
		m_player->unload();
	}
}

void ClipPlayerView::setup_ui()
{
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(24, 16, 24, 16);
	layout->setSpacing(12);

	build_header_row(layout);

	auto *video_stack = new QGridLayout();
	video_stack->setContentsMargins(0, 0, 0, 0);
	video_stack->setSpacing(0);
	m_player = new NativeVideoPlayer(this);
	m_player->setObjectName("PlayTapePlayerVideo");
	m_player->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	connect(m_player, &NativeVideoPlayer::position_changed, this, &ClipPlayerView::on_position_changed);
	connect(m_player, &NativeVideoPlayer::duration_changed, this, &ClipPlayerView::on_duration_changed);
	connect(m_player, &NativeVideoPlayer::playback_state_changed, this, &ClipPlayerView::on_playback_state_changed);
	connect(m_player, &NativeVideoPlayer::error_occurred, this, &ClipPlayerView::on_error_occurred);
	video_stack->addWidget(m_player, 0, 0);

	m_error_panel = new QFrame(this);
	m_error_panel->setObjectName("PlayTapePlayerErrorPanel");
	m_error_panel->setProperty("class", "PlayTapePlayerErrorPanel");
	auto *error_layout = new QVBoxLayout(m_error_panel);
	error_layout->setAlignment(Qt::AlignCenter);
	error_layout->setSpacing(10);
	auto *alert_icon = new QLabel(m_error_panel);
	alert_icon->setPixmap(IconHelper::alert_icon(40, QColor("#F5B544")).pixmap(40, 40));
	alert_icon->setAlignment(Qt::AlignCenter);
	error_layout->addWidget(alert_icon, 0, Qt::AlignCenter);
	auto *error_title = new QLabel(tr_text("PlayTape.Player.ErrorTitle", "Nie można odtworzyć tego pliku"), m_error_panel);
	error_title->setObjectName("PlayTapePlayerErrorTitle");
	error_title->setAlignment(Qt::AlignCenter);
	error_layout->addWidget(error_title);
	m_error_text = new QLabel(m_error_panel);
	m_error_text->setProperty("class", "PlayTapeRecentMeta");
	m_error_text->setAlignment(Qt::AlignCenter);
	m_error_text->setWordWrap(true);
	error_layout->addWidget(m_error_text);
	auto *error_buttons = new QHBoxLayout();
	error_buttons->setAlignment(Qt::AlignCenter);
	error_buttons->setSpacing(8);
	auto *folder_btn = new QPushButton(tr_text("PlayTape.Player.ShowInFolder", "Pokaż w folderze"), m_error_panel);
	folder_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(folder_btn, &QPushButton::clicked, this, [this]() {
		QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(m_file_path).absolutePath()));
	});
	error_buttons->addWidget(folder_btn);
	auto *diagnostics_btn = new QPushButton(tr_text("PlayTape.NavShort.Diagnostics", "Diagnostyka"), m_error_panel);
	diagnostics_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(diagnostics_btn, &QPushButton::clicked, this, &ClipPlayerView::diagnostics_requested);
	error_buttons->addWidget(diagnostics_btn);
	error_layout->addLayout(error_buttons);
	m_error_panel->setVisible(false);
	video_stack->addWidget(m_error_panel, 0, 0);

	layout->addLayout(video_stack, 1);
	build_controls_bar(layout);
}

void ClipPlayerView::build_header_row(QVBoxLayout *layout)
{
	auto *row = new QHBoxLayout();
	row->setSpacing(10);

	m_back_btn = new QPushButton(tr_text("PlayTape.Player.BackToLibrary", "Biblioteka"), this);
	m_back_btn->setIcon(IconHelper::back_icon(16, QColor("#B79CFF")));
	m_back_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_back_btn, &QPushButton::clicked, this, [this]() { emit back_requested(); });
	row->addWidget(m_back_btn);

	m_title_label = new QLabel(this);
	m_title_label->setObjectName("PlayTapePlayerTitle");
	m_title_label->setTextFormat(Qt::PlainText);
	row->addWidget(m_title_label, 1);

	m_share_btn = new QPushButton(tr_text("PlayTape.Player.Share", "Udostępnij"), this);
	m_share_btn->setIcon(IconHelper::send_icon(14, QColor("#B79CFF")));
	m_share_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_share_btn->setToolTip(tr_text("PlayTape.Clips.CopyFile", "Kopiuj plik (wklej w Discordzie lub folderze)"));
	connect(m_share_btn, &QPushButton::clicked, this, &ClipPlayerView::on_share_clicked);
	row->addWidget(m_share_btn);

	layout->addLayout(row);

	auto *chips_row = new QHBoxLayout();
	chips_row->setSpacing(8);
	for (auto *&chip : m_meta_chips) {
		chip = new QLabel(this);
		chip->setProperty("class", "PlayTapePill");
		chip->setVisible(false);
		chips_row->addWidget(chip);
	}
	chips_row->addStretch(1);
	layout->addLayout(chips_row);
}

void ClipPlayerView::build_controls_bar(QVBoxLayout *layout)
{
	auto *bar = new QFrame(this);
	bar->setObjectName("PlayTapePlayerControls");
	auto *row = new QHBoxLayout(bar);
	row->setContentsMargins(12, 8, 12, 8);
	row->setSpacing(10);

	m_play_btn = new QPushButton(this);
	m_play_btn->setObjectName("PlayTapePlayerPlay");
	m_play_btn->setIcon(IconHelper::pause_icon(16, QColor("#FFFFFF")));
	m_play_btn->setIconSize(QSize(16, 16));
	m_play_btn->setFixedSize(44, 44);
	m_play_btn->setProperty("class", "PlayTapePlayerPlayBtn");
	m_play_btn->setCursor(Qt::PointingHandCursor);
	connect(m_play_btn, &QPushButton::clicked, this, &ClipPlayerView::on_play_pause_clicked);
	row->addWidget(m_play_btn);

	m_time_label = new QLabel(QStringLiteral("0:00 / 0:00"), bar);
	m_time_label->setProperty("class", "PlayTapePlayerTime");
	row->addWidget(m_time_label);

	m_seek_slider = new ClickableSeekSlider(Qt::Horizontal, bar);
	m_seek_slider->setObjectName("PlayTapePlayerSeek");
	m_seek_slider->setRange(0, 1000);
	m_seek_slider->setFixedHeight(18);
	connect(m_seek_slider, &QSlider::sliderMoved, this, &ClipPlayerView::on_seek_slider_moved);
	connect(m_seek_slider, &QSlider::sliderReleased, this, &ClipPlayerView::on_seek_slider_released);
	row->addWidget(m_seek_slider, 1);

	m_mute_btn = new QPushButton(bar);
	m_mute_btn->setObjectName("PlayTapePlayerMute");
	m_mute_btn->setIcon(IconHelper::volume_icon(false, 16, QColor("#A8A4C9")));
	m_mute_btn->setIconSize(QSize(16, 16));
	m_mute_btn->setFixedSize(36, 36);
	m_mute_btn->setProperty("class", "PlayTapePlayerIconBtn");
	m_mute_btn->setCursor(Qt::PointingHandCursor);
	connect(m_mute_btn, &QPushButton::clicked, this, &ClipPlayerView::on_mute_clicked);
	row->addWidget(m_mute_btn);

	m_volume_slider = new QSlider(Qt::Horizontal, bar);
	m_volume_slider->setObjectName("PlayTapePlayerVolume");
	m_volume_slider->setRange(0, 100);
	m_volume_slider->setValue(80);
	m_volume_slider->setFixedWidth(90);
	m_volume_slider->setFixedHeight(18);
	connect(m_volume_slider, &QSlider::valueChanged, this, &ClipPlayerView::on_volume_changed);
	row->addWidget(m_volume_slider);

	m_fullscreen_btn = new QPushButton(bar);
	m_fullscreen_btn->setObjectName("PlayTapePlayerFullscreen");
	m_fullscreen_btn->setIcon(IconHelper::maximize_icon(16, QColor("#A8A4C9")));
	m_fullscreen_btn->setIconSize(QSize(16, 16));
	m_fullscreen_btn->setFixedSize(36, 36);
	m_fullscreen_btn->setProperty("class", "PlayTapePlayerIconBtn");
	m_fullscreen_btn->setCursor(Qt::PointingHandCursor);
	m_fullscreen_btn->setToolTip(tr_text("PlayTape.Player.Fullscreen", "Pełny ekran"));
	m_fullscreen_btn->setAccessibleName(m_fullscreen_btn->toolTip());
	connect(m_fullscreen_btn, &QPushButton::clicked, this, &ClipPlayerView::on_fullscreen_clicked);
	row->addWidget(m_fullscreen_btn);

	m_edit_btn = new QPushButton(tr_text("PlayTape.Player.EditInEditor", "Edytuj w Clip Editor"), bar);
	m_edit_btn->setObjectName("PlayTapePlayerEdit");
	m_edit_btn->setIcon(IconHelper::scissors_icon(14, QColor("#FFFFFF")));
	m_edit_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_edit_btn, &QPushButton::clicked, this, &ClipPlayerView::on_edit_clicked);
	row->addWidget(m_edit_btn);

	layout->addWidget(bar);
}

void ClipPlayerView::play_clip(const QString &file_path)
{
	m_file_path = file_path;
	m_title_label->setText(QFileInfo(file_path).fileName());
	hide_error();
	if (!m_player) return;
	if (m_player->load(file_path)) {
		update_meta_chips();
		m_player->play();
	} else {
		show_error(tr_text("PlayTape.Player.PlaybackError", "Błąd odtwarzania wideo"));
	}
}

void ClipPlayerView::set_meta_chip(int index, const QString &text)
{
	if (index < 0) return;
	if (index >= 4) return;
	if (!m_meta_chips[index]) return;
	m_meta_chips[index]->setText(text);
	m_meta_chips[index]->setVisible(!text.isEmpty());
}

void ClipPlayerView::update_meta_chips()
{
	if (!m_player) return;
	set_meta_chip(0, QStringLiteral("%1\u00d7%2 @ %3 FPS").arg(m_player->video_width()).arg(m_player->video_height())
				  .arg(static_cast<int>(m_player->fps())));
	QString codec = m_player->codec_name().toUpper();
	if (m_player->hardware_decoding())
		codec += QStringLiteral(" \u00b7 ") + tr_text("PlayTape.Player.HardwareDecode", "sprzętowo");
	set_meta_chip(1, codec);
	update_index_chips();
}

void ClipPlayerView::update_index_chips()
{
	QString meta_line;
	QString smart;
	if (auto known = core::ClipIndexManager::instance().get_clip_by_path(m_file_path.toStdString())) {
		meta_line = QString::fromStdString(known->formatted_size()) + " \u2022 " +
			    QString::fromStdString(known->formatted_date());
		if (known->is_smart_clip) {
			smart = QStringLiteral("SMART");
			if (!known->smart_event_type.empty())
				smart = QString::fromStdString(known->smart_event_type);
		}
	}
	set_meta_chip(2, meta_line);
	set_meta_chip(3, smart);
}

void ClipPlayerView::show_error(const QString &message)
{
	for (auto *chip : m_meta_chips) {
		if (chip) chip->setVisible(false);
	}
	if (m_error_text) m_error_text->setText(message);
	if (m_error_panel) m_error_panel->setVisible(true);
	set_controls_enabled(m_play_btn, m_seek_slider, m_edit_btn, false);
}

void ClipPlayerView::hide_error()
{
	if (m_error_panel) m_error_panel->setVisible(false);
	set_controls_enabled(m_play_btn, m_seek_slider, m_edit_btn, true);
}

void ClipPlayerView::on_play_pause_clicked()
{
	if (!m_player) return;
	if (m_player->is_playing()) {
		m_player->pause();
	} else {
		m_player->play();
	}
}

void ClipPlayerView::on_seek_slider_moved(int val)
{
	m_seeking = true;
	if (m_duration_ms > 0) {
		m_current_ms = static_cast<qint64>((val / 1000.0) * static_cast<double>(m_duration_ms));
		update_time_label();
	}
}

void ClipPlayerView::on_seek_slider_released()
{
	if (m_player && m_duration_ms > 0) {
		const qint64 target_ms = static_cast<qint64>((m_seek_slider->value() / 1000.0) * static_cast<double>(m_duration_ms));
		m_player->seek(target_ms);
	}
	m_seeking = false;
}

void ClipPlayerView::on_position_changed(qint64 ms)
{
	m_current_ms = ms;
	update_time_label();
	if (!m_seeking && m_duration_ms > 0) {
		m_seek_slider->setValue(static_cast<int>((static_cast<double>(ms) / static_cast<double>(m_duration_ms)) * 1000.0));
	}
}

void ClipPlayerView::on_duration_changed(qint64 ms)
{
	m_duration_ms = ms;
	update_time_label();
}

void ClipPlayerView::on_playback_state_changed(bool playing)
{
	m_play_btn->setIcon(playing ? IconHelper::pause_icon(16, QColor("#FFFFFF"))
				    : IconHelper::play_icon(16, QColor("#FFFFFF")));
	m_play_btn->setAccessibleName(playing ? tr_text("PlayTape.Player.Pause", "Pauza")
					      : tr_text("PlayTape.Player.Play", "Odtwórz"));
}

void ClipPlayerView::on_volume_changed(int value)
{
	if (m_player) m_player->set_volume(value / 100.0f);
}

void ClipPlayerView::on_mute_clicked()
{
	if (!m_player) return;
	const bool muted = !m_player->is_muted();
	m_player->set_muted(muted);
	m_mute_btn->setIcon(IconHelper::volume_icon(muted, 16, muted ? QColor("#FF8A94") : QColor("#A8A4C9")));
}

void ClipPlayerView::on_edit_clicked()
{
	if (m_player) {
		m_player->stop();
		m_player->unload();
	}
	emit edit_requested(m_file_path);
}

void ClipPlayerView::on_share_clicked()
{
	if (!m_file_path.isEmpty()) emit copy_file_requested(m_file_path);
}

void ClipPlayerView::on_fullscreen_clicked()
{
	toggle_fullscreen();
}

void ClipPlayerView::on_error_occurred(const QString &message)
{
	show_error(message.isEmpty() ? tr_text("PlayTape.Player.PlaybackError", "Błąd odtwarzania wideo") : message);
}

void ClipPlayerView::toggle_fullscreen()
{
	QWidget *win = window();
	if (!win) return;
	if (win->windowState() & Qt::WindowFullScreen) {
		win->showNormal();
	} else {
		win->showFullScreen();
	}
}

void ClipPlayerView::seek_by(qint64 delta_ms)
{
	if (!m_player) return;
	m_player->seek(std::clamp(m_current_ms + delta_ms, qint64(0), m_duration_ms));
}

void ClipPlayerView::escape_pressed()
{
	QWidget *win = window();
	if (win && (win->windowState() & Qt::WindowFullScreen)) {
		win->showNormal();
	} else {
		emit back_requested();
	}
}

void ClipPlayerView::keyPressEvent(QKeyEvent *event)
{
	const int key = event->key();
	if (key == Qt::Key_Space) {
		on_play_pause_clicked();
		event->accept();
	} else if (key == Qt::Key_Left) {
		seek_by(-5000);
		event->accept();
	} else if (key == Qt::Key_Right) {
		seek_by(5000);
		event->accept();
	} else if (key == Qt::Key_F) {
		toggle_fullscreen();
		event->accept();
	} else if (key == Qt::Key_Escape) {
		escape_pressed();
		event->accept();
	} else {
		QWidget::keyPressEvent(event);
	}
}

void ClipPlayerView::hideEvent(QHideEvent *event)
{
	if (m_player && m_player->is_playing()) m_player->pause();
	QWidget::hideEvent(event);
}

QString ClipPlayerView::format_time(qint64 ms)
{
	const int total_s = static_cast<int>(ms / 1000);
	const int mins = total_s / 60;
	const int secs = total_s % 60;
	return QStringLiteral("%1:%2").arg(mins, 2, 10, QChar('0')).arg(secs, 2, 10, QChar('0'));
}

void ClipPlayerView::update_time_label()
{
	m_time_label->setText(format_time(m_current_ms) + " / " + format_time(m_duration_ms));
}

} // namespace playtape::frontend
