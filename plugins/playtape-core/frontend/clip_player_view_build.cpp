// APP-03: construction of the player (header, picture, error panel, controls).

#include "clip_player_view.hpp"
#include "icon_helper.hpp"
#include "native_video_player.hpp"
#include "seek_slider.hpp"
#include "tr_text.hpp"
#include "workspace_theme.hpp"

#include <QDesktopServices>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

QPushButton *make_button(const QString &text, const char *css_class, const QIcon &icon, QWidget *parent)
{
	auto *button = new QPushButton(icon, text, parent);
	button->setProperty("class", css_class);
	button->setCursor(Qt::PointingHandCursor);
	return button;
}

// A square icon button of the control row.
QPushButton *make_control(const char *object_name, const QIcon &icon, const QString &name, QWidget *parent)
{
	auto *button = make_button(QString(), "PlayTapePlayerIconBtn", icon, parent);
	button->setObjectName(object_name);
	button->setIconSize(QSize(18, 18));
	button->setFixedSize(36, 36);
	button->setToolTip(name);
	button->setAccessibleName(name);
	return button;
}

QLabel *make_label(const char *object_name, QWidget *parent)
{
	auto *label = new QLabel(parent);
	label->setObjectName(object_name);
	label->setTextFormat(Qt::PlainText);
	return label;
}

} // namespace

void ClipPlayerView::setup_ui()
{
	m_root = new QVBoxLayout(this);
	m_root->setContentsMargins(24, 12, 24, 12);
	m_root->setSpacing(12);
	build_header();
	build_video();
	build_error_panel();
	build_controls();

	m_overlay_timer = new QTimer(this);
	m_overlay_timer->setSingleShot(true);
	m_overlay_timer->setInterval(2000);
	connect(m_overlay_timer, &QTimer::timeout, this, &ClipPlayerView::hide_overlay);
}

void ClipPlayerView::build_header()
{
	m_header = new QWidget(this);
	auto *column = new QVBoxLayout(m_header);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(8);
	m_title_row = new QHBoxLayout();
	m_title_row->setSpacing(12);
	column->addLayout(m_title_row);

	auto *back = make_button(tr_text("PlayTape.Player.BackToLibrary", "Biblioteka"), "PlayTapeSecondaryBtn",
				 IconHelper::back_icon(16, theme_color("@text@")), m_header);
	connect(back, &QPushButton::clicked, this, &ClipPlayerView::back_requested);
	m_title_row->addWidget(back);
	m_title_label = make_label("PlayTapePlayerTitle", m_header);
	m_title_row->addWidget(m_title_label);

	m_chips = new QWidget(m_header);
	auto *chips = new QHBoxLayout(m_chips);
	chips->setContentsMargins(0, 0, 0, 0);
	chips->setSpacing(8);
	for (auto *&chip : m_meta_chips) {
		chip = make_label("PlayTapePlayerChip", m_chips);
		chip->setVisible(false);
		chip->setFixedHeight(24); // the row is as tall as the buttons, a fact is not
		chips->addWidget(chip);
	}
	chips->addStretch(1);
	m_title_row->addWidget(m_chips);
	m_title_row->addStretch(1);

	m_share_btn = make_button(tr_text("PlayTape.Player.Share", "Udostępnij"), "PlayTapeSecondaryBtn",
				  IconHelper::send_icon(14, theme_color("@text@")), m_header);
	m_share_btn->setToolTip(tr_text("PlayTape.Clips.CopyFile", "Kopiuj plik (wklej w Discordzie lub folderze)"));
	connect(m_share_btn, &QPushButton::clicked, this, &ClipPlayerView::on_share_clicked);
	m_title_row->addWidget(m_share_btn);

	m_edit_btn = make_button(tr_text("PlayTape.Player.Trim", "Przytnij"), "PlayTapePrimaryBtn",
				 IconHelper::scissors_icon(14, Qt::white), m_header);
	m_edit_btn->setObjectName("PlayTapePlayerEdit");
	connect(m_edit_btn, &QPushButton::clicked, this, &ClipPlayerView::on_edit_clicked);
	m_title_row->addWidget(m_edit_btn);

	auto *more = make_control("PlayTapePlayerMore", IconHelper::more_vert_icon(18, theme_color("@text@")),
				  tr_text("PlayTape.Player.More", "Więcej"), m_header);
	connect(more, &QPushButton::clicked, this, &ClipPlayerView::show_more_menu);
	m_title_row->addWidget(more);
	for (auto *button : {back, m_share_btn, m_edit_btn, more}) button->setFixedHeight(36);
	m_root->addWidget(m_header);
}

void ClipPlayerView::build_video()
{
	m_video_stack = new QGridLayout();
	m_video_stack->setContentsMargins(0, 0, 0, 0);
	m_player = new NativeVideoPlayer(this);
	m_player->setObjectName("PlayTapePlayerVideo");
	m_player->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	m_player->set_frame_style(theme_color("@canvas@"), 10);
	m_player->setMouseTracking(true);
	m_player->installEventFilter(this);
	connect(m_player, &NativeVideoPlayer::position_changed, this, &ClipPlayerView::on_position_changed);
	connect(m_player, &NativeVideoPlayer::duration_changed, this, &ClipPlayerView::on_duration_changed);
	connect(m_player, &NativeVideoPlayer::playback_state_changed, this, &ClipPlayerView::on_playback_state_changed);
	connect(m_player, &NativeVideoPlayer::error_occurred, this, &ClipPlayerView::on_error_occurred);
	m_video_stack->addWidget(m_player, 0, 0);

	m_exit_hint = make_label("PlayTapePlayerExitHint", this);
	static_cast<QLabel *>(m_exit_hint)->setText(tr_text("PlayTape.Player.ExitHint", "Esc — wyjdź z pełnego ekranu"));
	m_exit_hint->hide();
	m_video_stack->addWidget(m_exit_hint, 0, 0, Qt::AlignTop | Qt::AlignRight);
	m_root->addLayout(m_video_stack, 1);
}

void ClipPlayerView::build_error_panel()
{
	m_error_panel = new QFrame(this);
	m_error_panel->setObjectName("PlayTapePlayerErrorPanel");
	auto *column = new QVBoxLayout(m_error_panel);
	column->setAlignment(Qt::AlignCenter);
	column->setSpacing(12);
	auto *icon = new QLabel(m_error_panel);
	icon->setPixmap(IconHelper::file_x_icon(48, theme_color("@warning@")).pixmap(48, 48));
	column->addWidget(icon, 0, Qt::AlignCenter);

	auto *title = make_label("PlayTapePlayerErrorTitle", m_error_panel);
	title->setText(tr_text("PlayTape.Player.ErrorTitle", "Nie można odtworzyć tego pliku"));
	m_error_text = make_label("PlayTapePlayerErrorText", m_error_panel);
	auto *hint = make_label("PlayTapePlayerErrorText", m_error_panel);
	hint->setText(tr_text("PlayTape.Player.ErrorHint", "Plik mógł zostać przeniesiony, usunięty albo jest uszkodzony."));
	for (auto *label : {title, m_error_text, hint}) {
		label->setAlignment(Qt::AlignCenter);
		label->setWordWrap(true);
		column->addWidget(label);
	}

	auto *row = new QHBoxLayout();
	row->setAlignment(Qt::AlignCenter);
	row->setSpacing(10);
	auto *system = make_button(tr_text("PlayTape.Player.OpenSystem", "Otwórz w odtwarzaczu systemowym"),
				   "PlayTapePrimaryBtn", IconHelper::external_icon(14, Qt::white), m_error_panel);
	connect(system, &QPushButton::clicked, this,
		[this] { QDesktopServices::openUrl(QUrl::fromLocalFile(m_file_path)); });
	auto *folder = make_button(tr_text("PlayTape.Player.ShowInFolder", "Pokaż w folderze"), "PlayTapeSecondaryBtn",
				   IconHelper::folder_icon(14, theme_color("@text@")), m_error_panel);
	connect(folder, &QPushButton::clicked, this, [this] {
		QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(m_file_path).absolutePath()));
	});
	auto *back = make_button(tr_text("PlayTape.Editor.BackToLibrary", "Wróć do biblioteki"), "PlayTapeLinkBtn",
				 IconHelper::back_icon(14, theme_color("@accent@")), m_error_panel);
	connect(back, &QPushButton::clicked, this, &ClipPlayerView::back_requested);
	for (auto *button : {system, folder, back}) row->addWidget(button);
	column->addLayout(row);
	m_error_panel->hide();
	m_video_stack->addWidget(m_error_panel, 0, 0);
}

void ClipPlayerView::build_controls()
{
	m_overlay = new QWidget(this);
	m_overlay->setObjectName("PlayTapePlayerOverlay");
	m_overlay->setAttribute(Qt::WA_StyledBackground);
	m_overlay->setMouseTracking(true);
	m_overlay->installEventFilter(this);
	auto *column = new QVBoxLayout(m_overlay);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(8);

	m_caption = new QWidget(m_overlay);
	auto *caption = new QVBoxLayout(m_caption);
	caption->setContentsMargins(0, 0, 0, 0);
	caption->setSpacing(2);
	m_caption_title = make_label("PlayTapePlayerCaption", m_caption);
	m_caption_line = make_label("PlayTapePlayerCaptionLine", m_caption);
	caption->addWidget(m_caption_title);
	caption->addWidget(m_caption_line);
	m_caption->hide();
	column->addWidget(m_caption);

	m_controls_row = new QHBoxLayout();
	m_controls_row->setSpacing(14);
	column->addLayout(m_controls_row);

	m_play_btn = make_button(QString(), "PlayTapePlayerPlayBtn", IconHelper::pause_icon(16, Qt::white), m_overlay);
	m_play_btn->setObjectName("PlayTapePlayerPlay");
	m_play_btn->setIconSize(QSize(16, 16));
	m_play_btn->setFixedSize(44, 44);
	connect(m_play_btn, &QPushButton::clicked, this, &ClipPlayerView::on_play_pause_clicked);
	m_controls_row->addWidget(m_play_btn);

	m_time_label = make_label("PlayTapePlayerTime", m_overlay);
	m_controls_row->addWidget(m_time_label);

	m_seek_slider = new SeekSlider(Qt::Horizontal, m_overlay);
	m_seek_slider->setObjectName("PlayTapePlayerSeek");
	m_seek_slider->setRange(0, 1000);
	m_seek_slider->setFixedHeight(18);
	connect(m_seek_slider, &QSlider::sliderMoved, this, &ClipPlayerView::on_seek_slider_moved);
	connect(m_seek_slider, &QSlider::sliderReleased, this, &ClipPlayerView::on_seek_slider_released);
	m_controls_row->addWidget(m_seek_slider, 1);

	m_mute_btn = make_control("PlayTapePlayerMute", IconHelper::volume_icon(false, 18, theme_color("@text@")),
				  tr_text("PlayTape.Editor.MuteTip", "Wycisz"), m_overlay);
	connect(m_mute_btn, &QPushButton::clicked, this, &ClipPlayerView::on_mute_clicked);
	m_controls_row->addWidget(m_mute_btn);

	m_volume_slider = new QSlider(Qt::Horizontal, m_overlay);
	m_volume_slider->setObjectName("PlayTapePlayerVolume");
	m_volume_slider->setRange(0, 100);
	m_volume_slider->setValue(80);
	m_volume_slider->setFixedSize(90, 18);
	m_volume_slider->setAccessibleName(tr_text("PlayTape.Editor.Volume", "Głośność podglądu"));
	connect(m_volume_slider, &QSlider::valueChanged, this, &ClipPlayerView::on_volume_changed);
	m_controls_row->addWidget(m_volume_slider);

	m_fullscreen_btn = make_control("PlayTapePlayerFullscreen", IconHelper::fullscreen_icon(true, 18, theme_color("@text@")),
					tr_text("PlayTape.Player.Fullscreen", "Pełny ekran"), m_overlay);
	connect(m_fullscreen_btn, &QPushButton::clicked, this, [this] { set_immersive(!m_immersive); });
	m_controls_row->addWidget(m_fullscreen_btn);
	m_root->addWidget(m_overlay);
}

// The facts sit beside the title while the window has room, else under it.
void ClipPlayerView::place_chips(bool in_title_row)
{
	auto *column = static_cast<QVBoxLayout *>(m_header->layout());
	const bool there = m_title_row->indexOf(m_chips) >= 0;
	if (in_title_row == there) return;
	if (in_title_row) {
		column->removeWidget(m_chips);
		m_title_row->insertWidget(m_title_row->indexOf(m_title_label) + 1, m_chips);
	} else {
		m_title_row->removeWidget(m_chips);
		column->addWidget(m_chips);
	}
}

// The controls are as wide as the picture above them, not as the window.
void ClipPlayerView::fit_controls()
{
	const QSize picture(m_player->video_width(), m_player->video_height());
	int side = 0;
	if (!m_immersive && !picture.isEmpty()) {
		const int shown = picture.scaled(m_player->size(), Qt::KeepAspectRatio).width();
		side = std::max(0, (m_player->width() - std::max(shown, 560)) / 2);
	}
	m_controls_row->setContentsMargins(side, 0, side, 0);
}

} // namespace playtape::frontend
