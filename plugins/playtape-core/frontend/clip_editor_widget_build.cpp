// QA-12a: construction of the clip editor UI (header, preview, transport, timeline, inspector, export panel).

#include "clip_editor_widget.hpp"
#include "clip_timeline_widget.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "../core/clip_export_service.hpp"

#include <QClipboard>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QMimeData>
#include <QScrollArea>
#include <QStackedWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <utility>
#include <vector>

namespace playtape::frontend {

namespace {

QPushButton *make_button(const QString &text, QWidget *parent, const char *css_class)
{
	auto *button = new QPushButton(text, parent);
	if (css_class) button->setProperty("class", css_class);
	return button;
}

QLabel *make_heading(const QString &text, QWidget *parent)
{
	auto *label = new QLabel(text, parent);
	label->setProperty("class", "PlayTapeEditorSectionHeading");
	return label;
}

using ComboItems = std::vector<std::pair<QString, int>>;

QComboBox *make_combo(QWidget *parent, const QString &accessible_name, const ComboItems &items)
{
	auto *combo = new QComboBox(parent);
	combo->setAccessibleName(accessible_name);
	combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	combo->setMinimumContentsLength(12);
	for (const auto &item : items) {
		combo->addItem(item.first, item.second);
	}
	return combo;
}

QLabel *make_field_label(const QString &text, const char *object_name, QWidget *parent)
{
	auto *label = new QLabel(text, parent);
	label->setObjectName(object_name);
	return label;
}

} // namespace

void ClipEditorWidget::setup_ui()
{
	setObjectName("PlayTapeClipEditor");
	setAttribute(Qt::WA_StyledBackground);

	auto *main_layout = new QVBoxLayout(this);
	main_layout->setContentsMargins(24, 16, 24, 16);
	main_layout->setSpacing(12);

	build_header(main_layout);

	auto *workbench = new QHBoxLayout();
	workbench->setSpacing(16);
	main_layout->addLayout(workbench, 1);

	auto *media_column = new QVBoxLayout();
	media_column->setSpacing(12);
	workbench->addLayout(media_column, 1);
	build_screen(media_column);
	build_inspector(workbench);
	// AP-05b: timeline spans the full workbench width below preview + inspector (mock AP4).
	build_timeline_panel(main_layout);
	finish_setup(main_layout);
}

void ClipEditorWidget::build_header(QVBoxLayout *root)
{
	auto *bar = new QHBoxLayout();
	bar->setContentsMargins(0, 0, 0, 0);
	bar->setSpacing(12);

	m_back_btn = make_button(tr_text("PlayTape.Editor.BackToLibrary", "← Wróć do biblioteki"), this, "PlayTapeDashboardLink");
	m_back_btn->setToolTip(tr_text("PlayTape.Editor.BackToLibrary", "Wróć do biblioteki"));
	connect(m_back_btn, &QPushButton::clicked, [this]() {
		unload_clip();
		emit back_to_library_requested();
	});
	bar->addWidget(m_back_btn, 0, Qt::AlignLeft);

	m_title_label = new QLabel(tr_text("PlayTape.Editor.TitleDefault", "Edytor Klipu"), this);
	m_title_label->setObjectName("PlayTapeEditorHeading");
	m_title_label->setTextFormat(Qt::PlainText);
	m_title_label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	m_title_label->hide();
	bar->addWidget(m_title_label, 1);

	m_meta_badge = new QLabel(this);
	m_meta_badge->setObjectName("PlayTapeEditorFileMeta");
	m_meta_badge->hide();
	bar->addWidget(m_meta_badge);

	root->addLayout(bar);
}

// The transport and video share a single frame.
void ClipEditorWidget::build_screen(QVBoxLayout *media_column)
{
	auto *screen = new QFrame(this);
	screen->setObjectName("PlayTapeEditorScreen");
	auto *screen_layout = new QVBoxLayout(screen);
	screen_layout->setContentsMargins(1, 1, 1, 1);
	screen_layout->setSpacing(0);
	media_column->addWidget(screen, 1);

	build_preview_stack(screen, screen_layout);
	screen_layout->addWidget(build_transport(screen));
}

void ClipEditorWidget::build_preview_stack(QWidget *screen, QVBoxLayout *screen_layout)
{
	m_preview_stack = new QStackedWidget(screen);
	m_preview_stack->setMinimumHeight(120);
	m_native_player = new NativeVideoPlayer(m_preview_stack);
	m_native_player->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	m_preview_stack->addWidget(m_native_player);
	m_preview_empty = new QLabel(tr_text("PlayTape.Editor.EmptyPreview", "Wybierz klip z biblioteki, aby rozpocząć."), m_preview_stack);
	m_preview_empty->setObjectName("PlayTapeEditorEmptyPreview");
	m_preview_empty->setAlignment(Qt::AlignCenter);
	m_preview_empty->setWordWrap(true);
	m_preview_stack->addWidget(m_preview_empty);
	m_preview_stack->setCurrentWidget(m_preview_empty);

	connect(m_native_player, &NativeVideoPlayer::position_changed, this, &ClipEditorWidget::on_player_position_changed);
	connect(m_native_player, &NativeVideoPlayer::duration_changed, this, &ClipEditorWidget::on_player_duration_changed);
	connect(m_native_player, &NativeVideoPlayer::playback_state_changed, this,
		&ClipEditorWidget::on_player_playback_state_changed);
	connect(m_native_player, &NativeVideoPlayer::error_occurred, this, &ClipEditorWidget::on_player_error_occurred);
	screen_layout->addWidget(m_preview_stack, 1);
}

QPushButton *ClipEditorWidget::add_transport_button(QHBoxLayout *row, const QString &text, const QString &tooltip,
						    int width)
{
	auto *button = make_button(text, m_transport, "PlayTapeTransportButton");
	button->setToolTip(tooltip);
	button->setFixedSize(width, 32);
	row->addWidget(button);
	return button;
}

QWidget *ClipEditorWidget::build_transport(QWidget *screen)
{
	auto *card = new QFrame(screen);
	m_transport = card;
	card->setObjectName("PlayTapeEditorTransport");
	card->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	m_transport_layout = new QGridLayout(card);
	m_transport_layout->setContentsMargins(12, 7, 12, 7);
	m_transport_layout->setHorizontalSpacing(10);
	m_transport_layout->setColumnStretch(0, 1);
	m_transport_layout->setColumnStretch(2, 1);

	m_transport_actions = new QWidget(card);
	auto *row = new QHBoxLayout(m_transport_actions);
	row->setContentsMargins(0, 0, 0, 0);
	row->setSpacing(4);

	m_jump_in_btn = add_transport_button(row, "[<", tr_text("PlayTape.Editor.JumpInTip", "Skocz do punktu początkowego (IN)"), 36);
	connect(m_jump_in_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_jump_to_in);
	m_seek_back_btn = add_transport_button(
		row, "-5s", tr_text("PlayTape.Editor.Back5Tip", "Przewiń o 5 sekund wstecz (Shift+Strzałka w lewo)"), 38);
	connect(m_seek_back_btn, &QPushButton::clicked, [this]() { on_seek_step(-5000); });

	m_play_pause_btn = add_transport_button(row, QString(), tr_text("PlayTape.Editor.PlayPauseTip", "Odtwórz / Wstrzymaj (Spacja)"), 44);
	m_play_pause_btn->setIcon(IconHelper::play_icon(14, QColor("#FFFFFF")));
	m_play_pause_btn->setProperty("class", "PlayTapeTransportPrimary");
	connect(m_play_pause_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_play_pause_clicked);

	m_stop_btn = add_transport_button(row, QString(), tr_text("PlayTape.Editor.StopTip", "Zatrzymaj"), 36);
	m_stop_btn->setIcon(IconHelper::stop_icon(12, QColor("#cbd5e1")));
	connect(m_stop_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_stop_clicked);

	m_seek_fwd_btn = add_transport_button(
		row, "+5s", tr_text("PlayTape.Editor.Fwd5Tip", "Przewiń o 5 sekund w przód (Shift+Strzałka w prawo)"), 38);
	connect(m_seek_fwd_btn, &QPushButton::clicked, [this]() { on_seek_step(5000); });

	m_jump_out_btn = add_transport_button(row, ">]", tr_text("PlayTape.Editor.JumpOutTip", "Skocz do punktu końcowego (OUT)"), 36);
	connect(m_jump_out_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_jump_to_out);

	m_time_label = new QLabel("00:00:00.000 / 00:00:00.000", card);
	m_time_label->setObjectName("PlayTapeEditorTime");
	m_transport_volume = build_volume_controls(card);
	layout_transport(true);
	return card;
}

QWidget *ClipEditorWidget::build_volume_controls(QWidget *parent)
{
	m_mute_btn = make_button(QString(), parent, "PlayTapeTransportButton");
	m_mute_btn->setIcon(IconHelper::audio_icon(14, QColor("#cbd5e1")));
	m_mute_btn->setToolTip(tr_text("PlayTape.Editor.MuteTip", "Wycisz"));
	m_mute_btn->setFixedSize(32, 32);
	connect(m_mute_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_mute_toggled);

	auto *volume = new QWidget(parent);
	auto *layout = new QHBoxLayout(volume);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(6);
	layout->addStretch(1);
	layout->addWidget(m_mute_btn);

	m_volume_slider = new QSlider(Qt::Horizontal, parent);
	m_volume_slider->setRange(0, 100);
	m_volume_slider->setValue(80);
	m_volume_slider->setFixedWidth(60);
	m_volume_slider->setAccessibleName(tr_text("PlayTape.Editor.Volume", "Głośność podglądu"));
	connect(m_volume_slider, &QSlider::valueChanged, this, &ClipEditorWidget::on_volume_changed);
	layout->addWidget(m_volume_slider);
	return volume;
}

void ClipEditorWidget::build_timeline_panel(QVBoxLayout *root_layout)
{
	auto *panel = new QFrame(this);
	m_timeline_panel = panel;
	panel->setObjectName("PlayTapeEditorTimeline");
	auto *layout = new QVBoxLayout(panel);
	layout->setContentsMargins(12, 8, 12, 8);
	layout->setSpacing(5);

	auto *bar = new QHBoxLayout();
	bar->addWidget(make_heading(tr_text("PlayTape.Editor.Timeline", "Oś czasu"), panel), 1);
	auto *fit = make_button(tr_text("PlayTape.Editor.FitTimeline", "Pokaż cały klip"), panel, "PlayTapeDashboardLink");
	fit->setObjectName("PlayTapeEditorFitTimeline");
	bar->addWidget(fit);
	layout->addLayout(bar);

	m_timeline = new ClipTimelineWidget(panel);
	connect(fit, &QPushButton::clicked, m_timeline, &ClipTimelineWidget::reset_zoom);
	connect(m_timeline, &ClipTimelineWidget::position_changed, this, &ClipEditorWidget::on_timeline_position_changed);
	connect(m_timeline, &ClipTimelineWidget::range_changed, this, &ClipEditorWidget::on_timeline_range_changed);
	connect(m_timeline, &ClipTimelineWidget::seek_requested, this, &ClipEditorWidget::on_timeline_seek_requested);
	layout->addWidget(m_timeline);
	root_layout->addWidget(panel);
}

void ClipEditorWidget::build_inspector(QHBoxLayout *workbench)
{
	auto *frame = new QFrame(this);
	m_inspector = frame;
	frame->setObjectName("PlayTapeEditorInspector");
	frame->setMinimumWidth(320);
	frame->setMaximumWidth(360);
	frame->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
	workbench->addWidget(frame);
	auto *container = new QVBoxLayout(frame);
	container->setContentsMargins(1, 1, 1, 1);
	container->setSpacing(0);

	auto *scroll = new QScrollArea(frame);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setFocusPolicy(Qt::NoFocus);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Ignored);
	container->addWidget(scroll, 1);

	auto *inspector = new QWidget(scroll);
	inspector->setObjectName("PlayTapeEditorInspectorContent");
	scroll->setWidget(inspector);
	auto *layout = new QVBoxLayout(inspector);
	layout->setContentsMargins(16, 14, 16, 10);
	layout->setSpacing(8);
	build_trim_section(layout, inspector);
	build_export_section(layout, inspector);
	layout->addStretch(1);

	// Keep the primary action and job state in view when the inspector must scroll.
	build_export_actions(container, frame);
}

void ClipEditorWidget::build_trim_section(QVBoxLayout *layout, QWidget *inspector)
{
	layout->addWidget(make_heading(tr_text("PlayTape.Editor.TrimSection", "Zakres klipu"), inspector));

	m_range_label = new QLabel(inspector);
	m_range_label->setObjectName("PlayTapeEditorRange");
	m_range_label->setWordWrap(true);
	m_estimate_label = new QLabel(inspector);
	m_estimate_label->setObjectName("PlayTapeEditorEstimate");
	m_estimate_label->setWordWrap(true);
	layout->addWidget(m_range_label);

	auto *trim_row = new QHBoxLayout();
	trim_row->setSpacing(6);
	m_mark_in_btn = make_button(tr_text("PlayTape.Editor.MarkInShort", "Początek (I)"), inspector, nullptr);
	m_mark_in_btn->setToolTip(tr_text("PlayTape.Editor.SetIn", "Ustaw początek (I)"));
	m_mark_in_btn->setObjectName("PlayTapeEditorMarkIn");
	connect(m_mark_in_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_mark_in_clicked);
	trim_row->addWidget(m_mark_in_btn, 1);
	m_mark_out_btn = make_button(tr_text("PlayTape.Editor.MarkOutShort", "Koniec (O)"), inspector, nullptr);
	m_mark_out_btn->setToolTip(tr_text("PlayTape.Editor.SetOut", "Ustaw koniec (O)"));
	m_mark_out_btn->setObjectName("PlayTapeEditorMarkOut");
	connect(m_mark_out_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_mark_out_clicked);
	trim_row->addWidget(m_mark_out_btn, 1);
	layout->addLayout(trim_row);

	m_reset_range_btn = make_button(tr_text("PlayTape.Editor.FullRange", "Pełny zakres"), inspector, nullptr);
	m_reset_range_btn->setObjectName("PlayTapeEditorResetRange");
	connect(m_reset_range_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_reset_range_clicked);
	auto *range_actions = new QHBoxLayout();
	range_actions->setSpacing(4);
	range_actions->addWidget(m_reset_range_btn);
	m_preview_range_btn = make_button(tr_text("PlayTape.Editor.PlayRange", "Odtwórz zakres"), inspector, "PlayTapeDashboardLink");
	m_preview_range_btn->setObjectName("PlayTapeEditorPlayRange");
	connect(m_preview_range_btn, &QPushButton::clicked, this, [this]() {
		if (m_duration_ms <= 0) return;
		m_native_player->pause();
		m_native_player->seek(m_in_ms);
		m_native_player->play();
	});
	range_actions->addWidget(m_preview_range_btn);
	range_actions->addStretch(1);
	layout->addLayout(range_actions);

	// AP-05b: smart-clip marker jump (shown only when the clip has a highlight marker).
	layout->addWidget(make_heading(tr_text("PlayTape.Editor.Markers", "Markery"), inspector));
	m_marker_btn = make_button(QString(), inspector, "PlayTapeDashboardLink");
	m_marker_btn->setObjectName("PlayTapeEditorMarker");
	m_marker_btn->setIcon(IconHelper::pin_icon(false, 14, QColor("#B79CFF")));
	m_marker_btn->setVisible(false);
	connect(m_marker_btn, &QPushButton::clicked, this, [this]() {
		if (m_marker_ms < 0) return;
		m_timeline->set_position(m_marker_ms);
		on_timeline_seek_requested(m_marker_ms);
	});
	layout->addWidget(m_marker_btn, 0, Qt::AlignLeft);
}

void ClipEditorWidget::build_export_section(QVBoxLayout *layout, QWidget *inspector)
{
	auto *divider = new QFrame(inspector);
	divider->setObjectName("PlayTapeEditorDivider");
	divider->setFixedHeight(1);
	layout->addWidget(divider);
	layout->addWidget(make_heading(tr_text("PlayTape.Editor.ExportSection", "Eksport"), inspector));

	auto *preset_label = make_field_label(tr_text("PlayTape.Editor.ExportMode", "Tryb eksportu:"), "PlayTapeEditorPresetLabel", inspector);
	layout->addWidget(preset_label);
	// L-06: the last two presets are size-limited, for sharing.
	m_export_preset_combo = make_combo(
		inspector, preset_label->text(),
		{{tr_text("PlayTape.Editor.PresetCopy", "Błyskawiczny (Stream Copy) — Bez ponownego kodowania, ~1s"), 0},
		 {tr_text("PlayTape.Editor.PresetH264Full", "Zgodny MP4 (H.264) — Dokładne klatki, wysoka zgodność"), 1},
		 {tr_text("PlayTape.Editor.PresetAV1Full", "Wysoka jakość (AV1) — Dokładne klatki, mały rozmiar pliku"), 2},
		 {tr_text("PlayTape.Editor.PresetDiscord", "Discord (do 10 MB)"), 3},
		 {tr_text("PlayTape.Editor.PresetDiscordNitro", "Discord Nitro / WhatsApp (do 50 MB)"), 4}});
	layout->addWidget(m_export_preset_combo);

	auto *audio_label = make_field_label(tr_text("PlayTape.Editor.AudioLabel", "Dźwięk:"), "PlayTapeEditorAudioLabel", inspector);
	layout->addWidget(audio_label);
	m_audio_track_combo = make_combo(inspector, audio_label->text(),
					 {{tr_text("PlayTape.Editor.AudioMasterMix", "Domyślny miks stereo (Master Mix)"), 0},
					  {tr_text("PlayTape.Editor.AudioAllTracks", "Wszystkie ścieżki (Multi-track)"), 1}});
	layout->addWidget(m_audio_track_combo);
	layout->addWidget(m_estimate_label);
}

void ClipEditorWidget::build_export_actions(QVBoxLayout *container, QWidget *frame)
{
	auto *actions = new QFrame(frame);
	actions->setObjectName("PlayTapeEditorExportActions");
	auto *layout = new QVBoxLayout(actions);
	layout->setContentsMargins(16, 10, 16, 14);
	layout->setSpacing(6);
	container->addWidget(actions);

	m_export_btn = make_button(tr_text("PlayTape.Editor.ExportBtn", "Eksportuj klip (Ctrl+E)"), actions, "PlayTapePrimaryBtn");
	m_export_btn->setObjectName("PlayTapeEditorExport");
	connect(m_export_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_export_clicked);
	layout->addWidget(m_export_btn);

	m_export_status_lbl = new QLabel(actions);
	m_export_status_lbl->setObjectName("PlayTapeEditorExportStatus");
	m_export_status_lbl->setTextFormat(Qt::PlainText);
	m_export_status_lbl->setWordWrap(true);
	m_export_status_lbl->setVisible(false);
	layout->addWidget(m_export_status_lbl);

	m_export_progress = new QProgressBar(actions);
	m_export_progress->setRange(0, 100);
	m_export_progress->setValue(0);
	m_export_progress->setFixedHeight(16);
	m_export_progress->setObjectName("PlayTapeEditorExportProgress");
	m_export_progress->setVisible(false);
	layout->addWidget(m_export_progress);

	m_export_cancel_btn = make_button(tr_text("PlayTape.Editor.CancelBtn", "Anuluj"), actions, "PlayTapeSecondaryBtn");
	m_export_cancel_btn->setVisible(false);
	connect(m_export_cancel_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_cancel_export_clicked);
	layout->addWidget(m_export_cancel_btn);

	m_export_retry_btn = make_button(tr_text("PlayTape.Editor.RetryBtn", "Spróbuj ponownie"), actions, "PlayTapeSecondaryBtn");
	m_export_retry_btn->setObjectName("PlayTapeEditorExportRetry");
	m_export_retry_btn->setVisible(false);
	connect(m_export_retry_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_retry_export_clicked);
	layout->addWidget(m_export_retry_btn);

	m_copy_export_btn = make_button(tr_text("PlayTape.Editor.CopyFile", "Kopiuj plik"), actions, "PlayTapeDashboardLink");
	m_copy_export_btn->setObjectName("PlayTapeEditorCopyExport");
	m_copy_export_btn->hide();
	connect(m_copy_export_btn, &QPushButton::clicked, this, [this]() {
		if (!QFileInfo::exists(m_exported_path)) return;
		auto *mime = new QMimeData();
		mime->setUrls({QUrl::fromLocalFile(m_exported_path)});
		QGuiApplication::clipboard()->setMimeData(mime);
		m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportCopied", "Skopiowano klip do schowka."));
	});
	layout->addWidget(m_copy_export_btn);
}

void ClipEditorWidget::finish_setup(QVBoxLayout *root)
{
	// Preserve editor shortcuts after pointer clicks and let keyboard users tab to the controls.
	m_keys_hint = new QLabel(tr_text("PlayTape.Editor.KeysHint",
					 "Spacja: odtwórz/pauza • J / K / L: −5 s / pauza / odtwórz • ← →: 1 s (Shift: 5 s) • "
					 ", .: klatka • I / O: początek / koniec • Home / End: skocz • Ctrl+E: eksport • Ctrl+kółko: zoom osi"),
				 this);
	m_keys_hint->setObjectName("PlayTapeEditorKeys");
	m_keys_hint->setWordWrap(true);
	root->addWidget(m_keys_hint);
	for (auto *btn : findChildren<QPushButton *>()) {
		btn->setFocusPolicy(Qt::TabFocus);
	}

	auto &service = core::ClipExportService::instance();
	connect(&service, &core::ClipExportService::export_progress, this, &ClipEditorWidget::on_export_progress);
	connect(&service, &core::ClipExportService::export_completed, this, &ClipEditorWidget::on_export_completed);
	connect(&service, &core::ClipExportService::export_failed, this, &ClipEditorWidget::on_export_failed);
	connect(m_export_preset_combo, &QComboBox::currentIndexChanged, this, &ClipEditorWidget::update_range_display);
	update_controls();
	update_time_display();
	update_range_display();
}

} // namespace playtape::frontend
