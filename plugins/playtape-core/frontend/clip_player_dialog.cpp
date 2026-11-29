#include "clip_player_dialog.hpp"
#include "tr_text.hpp"
#include "native_video_player.hpp"
#include "icon_helper.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QFileInfo>
#include <QDesktopServices>
#include <QUrl>
#include <QKeyEvent>
#include <QCloseEvent>
#include <QMouseEvent>
#include <algorithm>

namespace playtape::frontend {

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
			double w = static_cast<double>(width());
			if (w > 0.0) {
				double pos = event->position().x() / w;
				pos = std::clamp(pos, 0.0, 1.0);
				int val = minimum() + static_cast<int>(std::round(pos * (maximum() - minimum())));
				setValue(val);
				emit sliderMoved(val);
				emit sliderReleased();
			}
		}
		QSlider::mousePressEvent(event);
	}
};

ClipPlayerDialog::ClipPlayerDialog(const QString &file_path, QWidget *parent)
	: QDialog(parent)
	, m_file_path(file_path)
{
	setWindowTitle(tr_text("PlayTape.Player.Title", "Odtwarzacz nagrań PlayTape"));
	resize(960, 600);
	setMinimumSize(640, 420);
	setStyleSheet(
		"QDialog {"
		"  background-color: #0D1017;"
		"  color: #F3F5FC;"
		"}"
	);

	setup_ui();
	play_clip(file_path);
}

ClipPlayerDialog::~ClipPlayerDialog()
{
	if (m_player) {
		m_player->stop();
		m_player->unload();
	}
}

void ClipPlayerDialog::setup_ui()
{
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(16, 12, 16, 16);
	layout->setSpacing(10);

	// Top Title Bar
	auto *title_row = new QHBoxLayout();
	m_title_label = new QLabel(QFileInfo(m_file_path).fileName(), this);
	m_title_label->setStyleSheet("font-size: 15px; font-weight: 700; color: #ffffff;");
	title_row->addWidget(m_title_label);

	title_row->addStretch(1);

	m_info_label = new QLabel(this);
	m_info_label->setStyleSheet("font-size: 11px; color: #8178FF; font-weight: 600; padding: 3px 10px; background-color: #171C27; border: 1px solid #2B3545; border-radius: 6px;");
	title_row->addWidget(m_info_label);

	m_close_btn = new QPushButton(this);
	m_close_btn->setIcon(IconHelper::close_icon(14, QColor("#B0BACC")));
	m_close_btn->setFixedSize(28, 28);
	m_close_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #171C27;"
		"  border: 1px solid #2B3545;"
		"  border-radius: 6px;"
		"}"
		"QPushButton:hover {"
		"  background-color: #F16B7A;"
		"  border-color: #F16B7A;"
		"}"
	);
	connect(m_close_btn, &QPushButton::clicked, this, &QDialog::accept);
	title_row->addWidget(m_close_btn);

	layout->addLayout(title_row);

	// Video Canvas (NativeVideoPlayer)
	m_player = new NativeVideoPlayer(this);
	m_player->setStyleSheet("background-color: #090B10; border: 1px solid #232A38; border-radius: 8px;");
	m_player->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	connect(m_player, &NativeVideoPlayer::position_changed, this, &ClipPlayerDialog::on_position_changed);
	connect(m_player, &NativeVideoPlayer::duration_changed, this, &ClipPlayerDialog::on_duration_changed);
	connect(m_player, &NativeVideoPlayer::playback_state_changed, this, &ClipPlayerDialog::on_playback_state_changed);
	layout->addWidget(m_player, 1);

	// Seek Slider Row
	m_seek_slider = new ClickableSeekSlider(Qt::Horizontal, this);
	m_seek_slider->setRange(0, 1000);
	m_seek_slider->setStyleSheet(
		"QSlider::groove:horizontal {"
		"  height: 6px;"
		"  background: #1E2430;"
		"  border-radius: 3px;"
		"}"
		"QSlider::sub-page:horizontal {"
		"  background: #8178FF;"
		"  border-radius: 3px;"
		"}"
		"QSlider::handle:horizontal {"
		"  width: 14px;"
		"  height: 14px;"
		"  margin: -4px 0;"
		"  background: #FFFFFF;"
		"  border-radius: 7px;"
		"}"
		"QSlider::handle:horizontal:hover {"
		"  background: #9690FF;"
		"}"
	);
	connect(m_seek_slider, &QSlider::sliderMoved, this, &ClipPlayerDialog::on_seek_slider_moved);
	connect(m_seek_slider, &QSlider::sliderReleased, this, &ClipPlayerDialog::on_seek_slider_released);
	layout->addWidget(m_seek_slider);

	// Controls Bar
	auto *controls_row = new QHBoxLayout();
	controls_row->setSpacing(10);

	m_play_btn = new QPushButton(this);
	m_play_btn->setIcon(IconHelper::pause_icon(14, QColor("#FFFFFF")));
	m_play_btn->setFixedSize(36, 36);
	m_play_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #8178FF;"
		"  border: none;"
		"  border-radius: 18px;"
		"}"
		"QPushButton:hover {"
		"  background-color: #9690FF;"
		"}"
	);
	connect(m_play_btn, &QPushButton::clicked, this, &ClipPlayerDialog::on_play_pause_clicked);
	controls_row->addWidget(m_play_btn);

	m_time_label = new QLabel("00:00 / 00:00", this);
	m_time_label->setStyleSheet("font-size: 12px; font-weight: 600; color: #B0BACC; min-width: 90px;");
	controls_row->addWidget(m_time_label);

	// Volume
	m_mute_btn = new QPushButton(this);
	m_mute_btn->setIcon(IconHelper::volume_icon(false, 14, QColor("#B0BACC")));
	m_mute_btn->setFixedSize(30, 30);
	m_mute_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #171C27;"
		"  border: 1px solid #2B3545;"
		"  border-radius: 6px;"
		"}"
		"QPushButton:hover { background-color: #232B3A; }"
	);
	connect(m_mute_btn, &QPushButton::clicked, this, &ClipPlayerDialog::on_mute_clicked);
	controls_row->addWidget(m_mute_btn);

	m_volume_slider = new QSlider(Qt::Horizontal, this);
	m_volume_slider->setRange(0, 100);
	m_volume_slider->setValue(80);
	m_volume_slider->setFixedWidth(90);
	m_volume_slider->setStyleSheet(
		"QSlider::groove:horizontal { height: 4px; background: #2B3545; border-radius: 2px; }"
		"QSlider::sub-page:horizontal { background: #8178FF; border-radius: 2px; }"
		"QSlider::handle:horizontal { width: 10px; height: 10px; margin: -3px 0; background: #ffffff; border-radius: 5px; }"
	);
	connect(m_volume_slider, &QSlider::valueChanged, this, &ClipPlayerDialog::on_volume_changed);
	controls_row->addWidget(m_volume_slider);

	controls_row->addStretch(1);

	m_edit_btn = new QPushButton(tr_text("PlayTape.Player.EditInEditor", "Edytuj w Clip Editor"), this);
	m_edit_btn->setIcon(IconHelper::scissors_icon(13, QColor("#FFFFFF")));
	m_edit_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #8178FF;"
		"  color: #FFFFFF;"
		"  font-weight: 700;"
		"  font-size: 12px;"
		"  padding: 7px 14px;"
		"  border-radius: 6px;"
		"  border: none;"
		"}"
		"QPushButton:hover { background-color: #9690FF; }"
	);
	connect(m_edit_btn, &QPushButton::clicked, this, &ClipPlayerDialog::on_edit_clicked);
	controls_row->addWidget(m_edit_btn);

	m_folder_btn = new QPushButton(tr_text("PlayTape.Player.ShowInFolder", "Pokaż w folderze"), this);
	m_folder_btn->setIcon(IconHelper::folder_icon(13, QColor("#B0BACC")));
	m_folder_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #171C27;"
		"  color: #B0BACC;"
		"  font-weight: 600;"
		"  font-size: 12px;"
		"  padding: 7px 12px;"
		"  border-radius: 6px;"
		"  border: 1px solid #2B3545;"
		"}"
		"QPushButton:hover { background-color: #232B3A; color: #FFFFFF; }"
	);
	connect(m_folder_btn, &QPushButton::clicked, this, &ClipPlayerDialog::on_open_folder_clicked);
	controls_row->addWidget(m_folder_btn);

	layout->addLayout(controls_row);
}

void ClipPlayerDialog::play_clip(const QString &file_path)
{
	m_file_path = file_path;
	m_title_label->setText(QFileInfo(file_path).fileName());

	if (m_player) {
		if (m_player->load(file_path)) {
			QString info = QString("%1×%2 @ %3 FPS • %4")
				.arg(m_player->video_width())
				.arg(m_player->video_height())
				.arg(static_cast<int>(m_player->fps()))
				.arg(m_player->codec_name().toUpper());
			if (m_player->hardware_decoding()) {
				info += QStringLiteral("  ·  ") +
					tr_text("PlayTape.Player.HardwareDecode", "sprzętowo");
			}
			m_info_label->setText(info);
			m_player->play();
		} else {
			m_info_label->setText(tr_text("PlayTape.Player.PlaybackError", "Błąd odtwarzania wideo"));
		}
	}
}

void ClipPlayerDialog::on_play_pause_clicked()
{
	if (!m_player) return;
	if (m_player->is_playing()) {
		m_player->pause();
	} else {
		m_player->play();
	}
}

void ClipPlayerDialog::on_seek_slider_moved(int val)
{
	m_seeking = true;
	if (m_duration_ms > 0) {
		qint64 target_ms = static_cast<qint64>((val / 1000.0) * m_duration_ms);
		m_current_ms = target_ms;
		update_time_label();
	}
}

void ClipPlayerDialog::on_seek_slider_released()
{
	if (m_player && m_duration_ms > 0) {
		qint64 target_ms = static_cast<qint64>((m_seek_slider->value() / 1000.0) * m_duration_ms);
		m_player->seek(target_ms);
	}
	m_seeking = false;
}

void ClipPlayerDialog::on_position_changed(qint64 ms)
{
	m_current_ms = ms;
	update_time_label();
	if (!m_seeking && m_duration_ms > 0) {
		int val = static_cast<int>((static_cast<double>(ms) / m_duration_ms) * 1000.0);
		m_seek_slider->setValue(val);
	}
}

void ClipPlayerDialog::on_duration_changed(qint64 ms)
{
	m_duration_ms = ms;
	update_time_label();
}

void ClipPlayerDialog::on_playback_state_changed(bool playing)
{
	if (playing) {
		m_play_btn->setIcon(IconHelper::pause_icon(14, QColor("#FFFFFF")));
	} else {
		m_play_btn->setIcon(IconHelper::play_icon(14, QColor("#FFFFFF")));
	}
}

void ClipPlayerDialog::on_volume_changed(int value)
{
	if (m_player) {
		m_player->set_volume(value / 100.0f);
	}
}

void ClipPlayerDialog::on_mute_clicked()
{
	if (!m_player) return;
	bool muted = !m_player->is_muted();
	m_player->set_muted(muted);
	m_mute_btn->setIcon(IconHelper::volume_icon(muted, 14, muted ? QColor("#F16B7A") : QColor("#B0BACC")));
}

void ClipPlayerDialog::on_edit_clicked()
{
	QString path = m_file_path;
	accept();
	emit edit_requested(path);
}

void ClipPlayerDialog::on_open_folder_clicked()
{
	QFileInfo fi(m_file_path);
	QDesktopServices::openUrl(QUrl::fromLocalFile(fi.absolutePath()));
}

void ClipPlayerDialog::keyPressEvent(QKeyEvent *event)
{
	if (event->key() == Qt::Key_Space) {
		on_play_pause_clicked();
		event->accept();
	} else if (event->key() == Qt::Key_Left) {
		if (m_player) m_player->seek(std::max<qint64>(0, m_current_ms - 5000));
		event->accept();
	} else if (event->key() == Qt::Key_Right) {
		if (m_player) m_player->seek(std::min<qint64>(m_duration_ms, m_current_ms + 5000));
		event->accept();
	} else if (event->key() == Qt::Key_Escape) {
		accept();
	} else {
		QDialog::keyPressEvent(event);
	}
}

void ClipPlayerDialog::closeEvent(QCloseEvent *event)
{
	if (m_player) {
		m_player->stop();
		m_player->unload();
	}
	QDialog::closeEvent(event);
}

QString ClipPlayerDialog::format_time(qint64 ms)
{
	int total_s = static_cast<int>(ms / 1000);
	int mins = total_s / 60;
	int secs = total_s % 60;
	return QString("%1:%2").arg(mins, 2, 10, QChar('0')).arg(secs, 2, 10, QChar('0'));
}

void ClipPlayerDialog::update_time_label()
{
	m_time_label->setText(format_time(m_current_ms) + " / " + format_time(m_duration_ms));
}

} // namespace playtape::frontend
