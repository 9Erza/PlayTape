// QA-12a / APP-03: construction of the clip editor (header, preview, timeline panel).
// The inspector and the export panel are in clip_editor_widget_inspector.cpp.

#include "clip_editor_widget.hpp"
#include "clip_timeline_widget.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "workspace_theme.hpp"
#include "../core/clip_export_service.hpp"

#include <QButtonGroup>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

QPushButton *make_button(const QString &text, QWidget *parent, const char *css_class)
{
	auto *button = new QPushButton(text, parent);
	button->setProperty("class", css_class);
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

void ClipEditorWidget::setup_ui()
{
	setObjectName("PlayTapeClipEditor");
	setAttribute(Qt::WA_StyledBackground);

	auto *main_layout = new QVBoxLayout(this);
	main_layout->setContentsMargins(24, 12, 24, 12);
	main_layout->setSpacing(12);

	build_header(main_layout);

	auto *workbench = new QHBoxLayout();
	workbench->setSpacing(16);
	main_layout->addLayout(workbench, 1);
	build_screen(workbench);
	build_inspector(workbench);
	build_timeline_panel(main_layout);
	finish_setup();
}

void ClipEditorWidget::build_header(QVBoxLayout *root)
{
	auto *bar = new QHBoxLayout();
	bar->setSpacing(12);

	m_back_btn = make_button(tr_text("PlayTape.Player.BackToLibrary", "Biblioteka"), this, "PlayTapeSecondaryBtn");
	m_back_btn->setIcon(IconHelper::back_icon(16, theme_color("@text@")));
	m_back_btn->setToolTip(tr_text("PlayTape.Editor.BackToLibrary", "Wróć do biblioteki"));
	connect(m_back_btn, &QPushButton::clicked, this, [this]() {
		unload_clip();
		emit back_to_library_requested();
	});
	bar->addWidget(m_back_btn);

	m_title_label = make_label("PlayTapeEditorHeading", this);
	m_title_label->setText(tr_text("PlayTape.Editor.TitleDefault", "Edytor klipu"));
	m_title_label->hide();
	bar->addWidget(m_title_label);

	m_meta_badge = make_label("PlayTapeEditorFileMeta", this);
	m_meta_badge->hide();
	bar->addWidget(m_meta_badge);
	bar->addStretch(1);

	m_original_note = make_label("PlayTapeEditorNote", this);
	m_original_note->setText(tr_text("PlayTape.Editor.OriginalSafe", "Oryginał zostaje bez zmian — eksport tworzy kopię."));
	bar->addWidget(m_original_note);
	root->addLayout(bar);
}

// The picture, with the current time in its corner.
void ClipEditorWidget::build_screen(QHBoxLayout *workbench)
{
	auto *screen = new QFrame(this);
	screen->setObjectName("PlayTapeEditorScreen");
	auto *layers = new QGridLayout(screen);
	layers->setContentsMargins(8, 8, 8, 8);
	workbench->addWidget(screen, 1);

	m_preview_stack = new QStackedWidget(screen);
	m_preview_stack->setMinimumHeight(120);
	m_native_player = new NativeVideoPlayer(m_preview_stack);
	m_native_player->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	m_native_player->set_frame_style(theme_color("@video@"), 0);
	m_preview_stack->addWidget(m_native_player);
	m_preview_empty = new QLabel(tr_text("PlayTape.Editor.EmptyPreview", "Wybierz klip z biblioteki, aby rozpocząć."), m_preview_stack);
	m_preview_empty->setObjectName("PlayTapeEditorEmptyPreview");
	m_preview_empty->setAlignment(Qt::AlignCenter);
	m_preview_empty->setWordWrap(true);
	m_preview_stack->addWidget(m_preview_empty);
	m_preview_stack->setCurrentWidget(m_preview_empty);
	layers->addWidget(m_preview_stack, 0, 0);

	m_time_badge = make_label("PlayTapeEditorTimeBadge", screen);
	m_time_badge->hide();
	layers->addWidget(m_time_badge, 0, 0, Qt::AlignTop | Qt::AlignLeft);

	connect(m_native_player, &NativeVideoPlayer::position_changed, this, &ClipEditorWidget::on_player_position_changed);
	connect(m_native_player, &NativeVideoPlayer::duration_changed, this, &ClipEditorWidget::on_player_duration_changed);
	connect(m_native_player, &NativeVideoPlayer::playback_state_changed, this,
		&ClipEditorWidget::on_player_playback_state_changed);
	connect(m_native_player, &NativeVideoPlayer::error_occurred, this, &ClipEditorWidget::on_player_error_occurred);
}

QPushButton *ClipEditorWidget::add_transport_button(QHBoxLayout *row, const QIcon &icon, const QString &tooltip)
{
	auto *button = make_button(QString(), m_transport, "PlayTapeTransportButton");
	button->setIcon(icon);
	button->setToolTip(tooltip);
	button->setAccessibleName(tooltip);
	button->setFixedSize(36, 32);
	row->addWidget(button);
	return button;
}

void ClipEditorWidget::build_transport(QHBoxLayout *row)
{
	const QColor ink = theme_color("@textSecondary@");
	m_jump_in_btn = add_transport_button(row, IconHelper::jump_icon(false, 14, ink),
					     tr_text("PlayTape.Editor.JumpInTip", "Skocz do punktu początkowego (IN)"));
	connect(m_jump_in_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_jump_to_in);
	m_seek_back_btn = add_transport_button(
		row, IconHelper::seek_icon(false, 14, ink),
		tr_text("PlayTape.Editor.Back5Tip", "Przewiń o 5 sekund wstecz (Shift+Strzałka w lewo)"));
	connect(m_seek_back_btn, &QPushButton::clicked, this, [this]() { on_seek_step(-5000); });

	m_play_pause_btn = add_transport_button(row, IconHelper::play_icon(14, Qt::white),
						tr_text("PlayTape.Editor.PlayPauseTip", "Odtwórz / Wstrzymaj (Spacja)"));
	m_play_pause_btn->setFixedSize(44, 34);
	m_play_pause_btn->setProperty("class", "PlayTapeTransportPrimary");
	connect(m_play_pause_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_play_pause_clicked);

	m_stop_btn = add_transport_button(row, IconHelper::stop_icon(12, ink), tr_text("PlayTape.Editor.StopTip", "Zatrzymaj"));
	connect(m_stop_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_stop_clicked);
	m_seek_fwd_btn = add_transport_button(
		row, IconHelper::seek_icon(true, 14, ink),
		tr_text("PlayTape.Editor.Fwd5Tip", "Przewiń o 5 sekund w przód (Shift+Strzałka w prawo)"));
	connect(m_seek_fwd_btn, &QPushButton::clicked, this, [this]() { on_seek_step(5000); });
	m_jump_out_btn = add_transport_button(row, IconHelper::jump_icon(true, 14, ink),
					      tr_text("PlayTape.Editor.JumpOutTip", "Skocz do punktu końcowego (OUT)"));
	connect(m_jump_out_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_jump_to_out);

	m_time_label = new QLabel(m_transport);
	m_time_label->setObjectName("PlayTapeEditorTime");
	row->addSpacing(10);
	row->addWidget(m_time_label);
}

void ClipEditorWidget::build_volume_controls(QHBoxLayout *row)
{
	m_mute_btn = add_transport_button(row, IconHelper::audio_icon(14, theme_color("@textSecondary@")),
					  tr_text("PlayTape.Editor.MuteTip", "Wycisz"));
	connect(m_mute_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_mute_toggled);

	m_volume_slider = new QSlider(Qt::Horizontal, m_transport);
	m_volume_slider->setRange(0, 100);
	m_volume_slider->setValue(80);
	m_volume_slider->setFixedSize(60, 18);
	m_volume_slider->setObjectName("PlayTapeEditorVolume");
	m_volume_slider->setFocusPolicy(Qt::TabFocus);
	m_volume_slider->setAccessibleName(tr_text("PlayTape.Editor.Volume", "Głośność podglądu"));
	connect(m_volume_slider, &QSlider::valueChanged, this, &ClipEditorWidget::on_volume_changed);
	row->addWidget(m_volume_slider);
}

// Keys reminder, timeline zoom and "show the whole clip".
void ClipEditorWidget::build_zoom_controls(QHBoxLayout *row)
{
	m_keys_hint = make_label("PlayTapeEditorKeys", m_transport);
	m_keys_hint->setText(tr_text("PlayTape.Editor.KeysShort", "J K L · I O · , . klatka"));
	m_keys_hint->setToolTip(tr_text(
		"PlayTape.Editor.KeysHint",
		"Spacja: odtwórz/pauza • J / K / L: −5 s / pauza / odtwórz • ← →: 1 s (Shift: 5 s) • "
		", .: klatka • I / O: początek / koniec • Home / End: skocz • Ctrl+E: eksport • Ctrl+kółko: zoom osi"));
	row->addWidget(m_keys_hint);
	row->addSpacing(12);

	m_zoom_icon = new QLabel(m_transport);
	m_zoom_icon->setPixmap(IconHelper::zoom_in_icon(14, theme_color("@textMuted@")).pixmap(14, 14));
	row->addWidget(m_zoom_icon);
	m_zoom_slider = new QSlider(Qt::Horizontal, m_transport);
	m_zoom_slider->setObjectName("PlayTapeEditorZoom");
	m_zoom_slider->setRange(0, 100);
	m_zoom_slider->setFixedSize(110, 18);
	m_zoom_slider->setFocusPolicy(Qt::TabFocus);
	m_zoom_slider->setAccessibleName(tr_text("PlayTape.Editor.Zoom", "Powiększenie osi czasu"));
	row->addWidget(m_zoom_slider);
}

void ClipEditorWidget::build_timeline_panel(QVBoxLayout *root_layout)
{
	auto *panel = new QFrame(this);
	m_timeline_panel = panel;
	panel->setObjectName("PlayTapeEditorTimeline");
	auto *layout = new QVBoxLayout(panel);
	layout->setContentsMargins(12, 8, 12, 8);
	layout->setSpacing(8);

	m_transport = new QWidget(panel);
	auto *row = new QHBoxLayout(m_transport);
	row->setContentsMargins(0, 0, 0, 0);
	row->setSpacing(4);
	build_transport(row);
	row->addStretch(1);
	build_volume_controls(row);
	row->addSpacing(12);
	build_zoom_controls(row);
	auto *fit = make_button(tr_text("PlayTape.Editor.FitTimeline", "Pokaż cały klip"), m_transport, "PlayTapeLinkBtn");
	fit->setObjectName("PlayTapeEditorFitTimeline");
	row->addWidget(fit);
	layout->addWidget(m_transport);

	m_timeline = new ClipTimelineWidget(panel);
	connect(fit, &QPushButton::clicked, m_timeline, &ClipTimelineWidget::reset_zoom);
	connect(m_zoom_slider, &QSlider::valueChanged, m_timeline, &ClipTimelineWidget::set_zoom_level);
	connect(m_timeline, &ClipTimelineWidget::zoom_changed, m_zoom_slider, &QSlider::setValue);
	connect(m_timeline, &ClipTimelineWidget::position_changed, this, &ClipEditorWidget::on_timeline_position_changed);
	connect(m_timeline, &ClipTimelineWidget::range_changed, this, &ClipEditorWidget::on_timeline_range_changed);
	connect(m_timeline, &ClipTimelineWidget::seek_requested, this, &ClipEditorWidget::on_timeline_seek_requested);
	layout->addWidget(m_timeline);
	root_layout->addWidget(panel);
}

void ClipEditorWidget::finish_setup()
{
	// Preserve editor shortcuts after pointer clicks and let keyboard users tab to the controls.
	for (auto *btn : findChildren<QAbstractButton *>()) {
		btn->setFocusPolicy(Qt::TabFocus);
	}

	auto &service = core::ClipExportService::instance();
	connect(&service, &core::ClipExportService::export_progress, this, &ClipEditorWidget::on_export_progress);
	connect(&service, &core::ClipExportService::export_completed, this, &ClipEditorWidget::on_export_completed);
	connect(&service, &core::ClipExportService::export_failed, this, &ClipEditorWidget::on_export_failed);
	connect(m_export_preset_combo, &QComboBox::currentIndexChanged, this, &ClipEditorWidget::on_preset_changed);
	update_controls();
	update_time_display();
	update_range_display();
}

} // namespace playtape::frontend
