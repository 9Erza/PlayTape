#include "clip_player_view.hpp"
#include "tr_text.hpp"
#include "native_video_player.hpp"
#include "icon_helper.hpp"
#include "seek_slider.hpp"
#include "views/clip_text.hpp"
#include "workspace_theme.hpp"
#include "core/clip_index_manager.hpp"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QGuiApplication>
#include <QHideEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QResizeEvent>
#include <QTimer>
#include <QUrl>
#include <algorithm>

namespace playtape::frontend {

namespace {

void set_controls_enabled(QPushButton *play, QSlider *seek, QPushButton *edit, bool enabled)
{
	if (play) play->setEnabled(enabled);
	if (seek) seek->setEnabled(enabled);
	if (edit) edit->setEnabled(enabled);
}

QString codec_label(const QString &codec)
{
	const QString upper = codec.toUpper();
	return upper == QLatin1String("H264") ? QStringLiteral("H.264") : upper;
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

void ClipPlayerView::play_clip(const QString &file_path)
{
	m_file_path = file_path;
	hide_error();
	const auto clip = core::ClipIndexManager::instance().get_clip_by_path(file_path.toStdString());
	load_details(clip);
	if (!m_player) return;
	if (m_player->load(file_path)) {
		update_meta_chips(clip);
		fit_controls();
		m_player->play();
	} else {
		show_error(tr_text("PlayTape.Player.OpenError", "Błąd otwarcia pliku: %1").arg(QDir::toNativeSeparators(file_path)));
	}
}

namespace {

// What a Smart Clip was cut for; empty for every other clip.
QString smart_chip_text(const std::optional<core::ClipMetadata> &clip)
{
	if (!clip || !clip->is_smart_clip) return {};
	const QString event = QString::fromStdString(clip->smart_event_type);
	return event.isEmpty() ? QStringLiteral("SMART") : event; // PT_NO_LOC
}

} // namespace

// Name, game and marked moment: what the library knows, before the file is even opened.
void ClipPlayerView::load_details(const std::optional<core::ClipMetadata> &clip)
{
	m_title = clip ? clip_title(*clip) : QFileInfo(m_file_path).completeBaseName();
	m_game = clip ? clip_game(*clip) : QString();
	m_marker_sec = clip && clip->is_smart_clip ? clip->highlight_marker_sec : -1.0;
	m_title_label->setToolTip(QFileInfo(m_file_path).fileName());
	elide_title();
	m_caption_title->setText(m_title);
	m_caption_line->setText(dotted({m_game, clip ? clip_day(clip->created_at) : QString()}));
}

QStringList ClipPlayerView::crumbs() const
{
	return m_game.isEmpty() ? QStringList{m_title} : QStringList{m_game, m_title};
}

void ClipPlayerView::elide_title()
{
	const int room = std::max(160, width() / 4);
	m_title_label->setText(m_title_label->fontMetrics().elidedText(m_title, Qt::ElideRight, room));
}

void ClipPlayerView::set_meta_chip(int index, const QString &text)
{
	m_meta_chips[index]->setText(text);
	m_meta_chips[index]->setVisible(!text.isEmpty());
}

void ClipPlayerView::update_meta_chips(const std::optional<core::ClipMetadata> &clip)
{
	set_meta_chip(0, clip ? m_game : QString());
	set_meta_chip(1, dotted({QStringLiteral("%1\u00d7%2").arg(m_player->video_width()).arg(m_player->video_height()),
				 QStringLiteral("%1 FPS").arg(qRound(m_player->fps()))})); // PT_NO_LOC
	set_meta_chip(2, dotted({codec_label(m_player->codec_name()), clip ? clip_size(*clip) : QString()}));
	m_meta_chips[2]->setToolTip(m_player->hardware_decoding() ? tr_text("PlayTape.Player.HardwareDecode", "sprzętowo")
								  : QString());
	set_meta_chip(3, clip ? clip_day(clip->created_at) : QString());
	set_meta_chip(4, smart_chip_text(clip));
}

void ClipPlayerView::show_more_menu()
{
	auto *menu = new QMenu(this);
	menu->setAttribute(Qt::WA_DeleteOnClose);
	const QColor ink = theme_color("@textSecondary@");
	menu->addAction(IconHelper::folder_icon(16, ink), tr_text("PlayTape.Player.ShowInFolder", "Pokaż w folderze"), this,
			[this] { QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(m_file_path).absolutePath())); });
	menu->addAction(IconHelper::external_icon(16, ink),
			tr_text("PlayTape.Player.OpenSystem", "Otwórz w odtwarzaczu systemowym"), this,
			[this] { QDesktopServices::openUrl(QUrl::fromLocalFile(m_file_path)); });
	menu->addAction(IconHelper::link_icon(16, ink), tr_text("PlayTape.Clips.CopyPath", "Kopiuj ścieżkę pliku"), this,
			[this] { QGuiApplication::clipboard()->setText(QDir::toNativeSeparators(m_file_path)); });
	menu->addSeparator();
	menu->addAction(tr_text("PlayTape.NavShort.Diagnostics", "Diagnostyka"), this,
			&ClipPlayerView::diagnostics_requested);
	menu->popup(QCursor::pos());
}

void ClipPlayerView::show_error(const QString &message)
{
	set_immersive(false);
	for (auto *chip : m_meta_chips) {
		if (chip) chip->setVisible(false);
	}
	m_error_text->setText(message);
	m_error_panel->show();
	m_overlay->hide();
	m_share_btn->setEnabled(false);
	set_controls_enabled(m_play_btn, m_seek_slider, m_edit_btn, false);
}

void ClipPlayerView::hide_error()
{
	m_error_panel->hide();
	m_overlay->show();
	m_share_btn->setEnabled(true);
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
	m_seek_slider->set_marker(ms > 0 && m_marker_sec >= 0.0 ? m_marker_sec * 1000.0 / ms : -1.0);
	update_time_label();
}

void ClipPlayerView::on_playback_state_changed(bool playing)
{
	m_play_btn->setIcon(playing ? IconHelper::pause_icon(16, Qt::white) : IconHelper::play_icon(16, Qt::white));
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
	m_mute_btn->setIcon(IconHelper::volume_icon(muted, 18, theme_color(muted ? "@danger@" : "@text@")));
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

void ClipPlayerView::on_error_occurred(const QString &message)
{
	show_error(message.isEmpty() ? tr_text("PlayTape.Player.PlaybackError", "Błąd odtwarzania wideo") : message);
}

void ClipPlayerView::seek_by(qint64 delta_ms)
{
	if (!m_player) return;
	m_player->seek(std::clamp(m_current_ms + delta_ms, qint64(0), m_duration_ms));
}

void ClipPlayerView::escape_pressed()
{
	if (m_immersive) {
		set_immersive(false);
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
		set_immersive(!m_immersive);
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
	set_immersive(false);
	QWidget::hideEvent(event);
}

void ClipPlayerView::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	place_chips(width() >= 1180);
	elide_title();
	fit_controls();
}

void ClipPlayerView::update_time_label()
{
	m_time_label->setText(clock_text(m_current_ms, 1) + " / " + clock_text(m_duration_ms, 1));
}

} // namespace playtape::frontend
