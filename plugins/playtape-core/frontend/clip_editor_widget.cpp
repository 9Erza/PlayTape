#include "clip_editor_widget.hpp"
#include "clip_timeline_widget.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "playtape/logic/export_estimate.hpp"
#include "playtape/logic/export_recovery.hpp"
#include "playtape/logic/session_summary.hpp"
#include "playtape/logic/share_export.hpp"
#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QUrl>
#include "../core/clip_export_service.hpp"
#include "../core/clip_index_manager.hpp"
#include "../core/logger.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QStackedWidget>
#include <QResizeEvent>
#include <QScrollArea>
#include <QFileInfo>
#include <QDir>
#include <QMessageBox>
#include <QProcess>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <algorithm>

namespace playtape::frontend {

namespace {

QString export_failure_step(int failure_kind)
{
	using playtape::logic::ExportFailureKind;
	switch (static_cast<ExportFailureKind>(failure_kind)) {
	case ExportFailureKind::SourceMissing:
		return tr_text("PlayTape.Editor.FailStepSourceMissing",
			       "Nie znaleziono pliku źródłowego.");
	case ExportFailureKind::SourceUnreadable:
		return tr_text("PlayTape.Editor.FailStepSourceUnreadable",
			       "Nie można odczytać pliku źródłowego.");
	case ExportFailureKind::InvalidRange:
		return tr_text("PlayTape.Editor.FailStepRange", "Zakres przycięcia jest nieprawidłowy.");
	case ExportFailureKind::FfmpegMissing:
		return tr_text("PlayTape.Editor.FailStepFfmpeg", "Brak narzędzia ffmpeg.");
	case ExportFailureKind::DestinationUnwritable:
		return tr_text("PlayTape.Editor.FailStepDestination",
			       "Nie można zapisać w folderze docelowym.");
	case ExportFailureKind::DiskFull:
		return tr_text("PlayTape.Editor.FailStepDiskFull", "Brak miejsca na dysku.");
	case ExportFailureKind::EncoderUnavailable:
		return tr_text("PlayTape.Editor.FailStepEncoder", "Enkoder wideo jest niedostępny.");
	case ExportFailureKind::EmptyOutput:
		return tr_text("PlayTape.Editor.FailStepEmpty", "Eksport nie utworzył pliku.");
	case ExportFailureKind::ProcessError:
	case ExportFailureKind::Unknown:
		return tr_text("PlayTape.Editor.FailStepProcess", "Eksport nie powiódł się.");
	case ExportFailureKind::None:
	case ExportFailureKind::Cancelled:
		break;
	}
	return {};
}

QString export_failure_action(int failure_kind)
{
	using playtape::logic::ExportFailureKind;
	switch (static_cast<ExportFailureKind>(failure_kind)) {
	case ExportFailureKind::SourceMissing:
	case ExportFailureKind::SourceUnreadable:
		return tr_text("PlayTape.Editor.FailActionSource",
			       "Przywróć plik źródłowy lub wskaż inny klip.");
	case ExportFailureKind::InvalidRange:
		return tr_text("PlayTape.Editor.FailActionRange",
			       "Ustaw początek (IN) przed końcem (OUT).");
	case ExportFailureKind::FfmpegMissing:
		return tr_text("PlayTape.Editor.FailActionFfmpeg",
			       "Zainstaluj ponownie PlayTape (brak ffmpeg.exe).");
	case ExportFailureKind::DestinationUnwritable:
		return tr_text("PlayTape.Editor.FailActionDestination",
			       "Wybierz folder z prawem zapisu.");
	case ExportFailureKind::DiskFull:
		return tr_text("PlayTape.Editor.FailActionDiskFull",
			       "Zwolnij miejsce na dysku i kliknij „Spróbuj ponownie”.");
	case ExportFailureKind::EncoderUnavailable:
		return tr_text("PlayTape.Editor.FailActionEncoder",
			       "Kliknij „Spróbuj ponownie” — użyjemy enkodera programowego.");
	case ExportFailureKind::EmptyOutput:
	case ExportFailureKind::ProcessError:
	case ExportFailureKind::Unknown:
		return tr_text("PlayTape.Editor.FailActionRetry", "Kliknij „Spróbuj ponownie”.");
	case ExportFailureKind::None:
	case ExportFailureKind::Cancelled:
		break;
	}
	return {};
}

} // namespace

ClipEditorWidget::ClipEditorWidget(QWidget *parent)
	: QWidget(parent)
{
	setup_ui();
	setFocusPolicy(Qt::StrongFocus);
}

ClipEditorWidget::~ClipEditorWidget()
{
	unload_clip();
}

void ClipEditorWidget::setup_ui()
{
	setObjectName("PlayTapeClipEditor");
	setAttribute(Qt::WA_StyledBackground);

	auto *main_layout = new QVBoxLayout(this);
	main_layout->setContentsMargins(24, 16, 24, 16);
	main_layout->setSpacing(12);

	// 1. Top Header Bar
	auto *header_bar = new QHBoxLayout();
	header_bar->setContentsMargins(0, 0, 0, 0);
	header_bar->setSpacing(12);

	m_back_btn = new QPushButton(tr_text("PlayTape.Editor.BackToLibrary", "← Wróć do biblioteki"), this);
	m_back_btn->setProperty("class", "PlayTapeDashboardLink");
	m_back_btn->setToolTip(tr_text("PlayTape.Editor.BackToLibrary", "Wróć do biblioteki"));
	connect(m_back_btn, &QPushButton::clicked, [this]() {
		unload_clip();
		emit back_to_library_requested();
	});
	header_bar->addWidget(m_back_btn, 0, Qt::AlignLeft);

	m_title_label = new QLabel(tr_text("PlayTape.Editor.TitleDefault", "Edytor Klipu"), this);
	m_title_label->setObjectName("PlayTapeEditorHeading");
	m_title_label->setTextFormat(Qt::PlainText);
	m_title_label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	m_title_label->hide();
	header_bar->addWidget(m_title_label, 1);

	m_meta_badge = new QLabel(this);
	m_meta_badge->setObjectName("PlayTapeEditorFileMeta");
	m_meta_badge->hide();
	header_bar->addWidget(m_meta_badge);

	main_layout->addLayout(header_bar);

	auto *workbench = new QHBoxLayout();
	workbench->setSpacing(16);
	main_layout->addLayout(workbench, 1);

	auto *media_column = new QVBoxLayout();
	media_column->setSpacing(12);
	workbench->addLayout(media_column, 1);

	// The transport and video share a single frame.
	auto *screen = new QFrame(this);
	screen->setObjectName("PlayTapeEditorScreen");
	auto *screen_layout = new QVBoxLayout(screen);
	screen_layout->setContentsMargins(1, 1, 1, 1);
	screen_layout->setSpacing(0);
	media_column->addWidget(screen, 1);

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
	connect(m_native_player, &NativeVideoPlayer::playback_state_changed, this, &ClipEditorWidget::on_player_playback_state_changed);
	connect(m_native_player, &NativeVideoPlayer::error_occurred, this, &ClipEditorWidget::on_player_error_occurred);

	screen_layout->addWidget(m_preview_stack, 1);

	auto *controls_card = new QFrame(screen);
	m_transport = controls_card;
	controls_card->setObjectName("PlayTapeEditorTransport");
	controls_card->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	auto *controls_layout = new QGridLayout(controls_card);
	m_transport_layout = controls_layout;
	controls_layout->setContentsMargins(12, 7, 12, 7);
	controls_layout->setHorizontalSpacing(10);
	controls_layout->setColumnStretch(0, 1);
	controls_layout->setColumnStretch(2, 1);
	m_transport_actions = new QWidget(controls_card);
	auto *transport = new QHBoxLayout(m_transport_actions);
	transport->setContentsMargins(0, 0, 0, 0);
	transport->setSpacing(4);

	m_jump_in_btn = new QPushButton("[<", controls_card);
	m_jump_in_btn->setToolTip(tr_text("PlayTape.Editor.JumpInTip", "Skocz do punktu początkowego (IN)"));
	m_jump_in_btn->setProperty("class", "PlayTapeTransportButton");
	m_jump_in_btn->setFixedSize(36, 32);
	connect(m_jump_in_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_jump_to_in);
	transport->addWidget(m_jump_in_btn);

	m_seek_back_btn = new QPushButton("-5s", controls_card);
	m_seek_back_btn->setToolTip(tr_text("PlayTape.Editor.Back5Tip", "Przewiń o 5 sekund wstecz (Shift+Strzałka w lewo)"));
	m_seek_back_btn->setProperty("class", "PlayTapeTransportButton");
	m_seek_back_btn->setFixedSize(38, 32);
	connect(m_seek_back_btn, &QPushButton::clicked, [this]() { on_seek_step(-5000); });
	transport->addWidget(m_seek_back_btn);

	m_play_pause_btn = new QPushButton(controls_card);
	m_play_pause_btn->setIcon(IconHelper::play_icon(14, QColor("#FFFFFF")));
	m_play_pause_btn->setToolTip(tr_text("PlayTape.Editor.PlayPauseTip", "Odtwórz / Wstrzymaj (Spacja)"));
	m_play_pause_btn->setProperty("class", "PlayTapeTransportPrimary");
	m_play_pause_btn->setFixedSize(44, 32);
	connect(m_play_pause_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_play_pause_clicked);
	transport->addWidget(m_play_pause_btn);

	m_stop_btn = new QPushButton(controls_card);
	m_stop_btn->setIcon(IconHelper::stop_icon(12, QColor("#cbd5e1")));
	m_stop_btn->setToolTip(tr_text("PlayTape.Editor.StopTip", "Zatrzymaj"));
	m_stop_btn->setProperty("class", "PlayTapeTransportButton");
	m_stop_btn->setFixedSize(36, 32);
	connect(m_stop_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_stop_clicked);
	transport->addWidget(m_stop_btn);

	m_seek_fwd_btn = new QPushButton("+5s", controls_card);
	m_seek_fwd_btn->setToolTip(tr_text("PlayTape.Editor.Fwd5Tip", "Przewiń o 5 sekund w przód (Shift+Strzałka w prawo)"));
	m_seek_fwd_btn->setProperty("class", "PlayTapeTransportButton");
	m_seek_fwd_btn->setFixedSize(38, 32);
	connect(m_seek_fwd_btn, &QPushButton::clicked, [this]() { on_seek_step(5000); });
	transport->addWidget(m_seek_fwd_btn);

	m_jump_out_btn = new QPushButton(">]", controls_card);
	m_jump_out_btn->setToolTip(tr_text("PlayTape.Editor.JumpOutTip", "Skocz do punktu końcowego (OUT)"));
	m_jump_out_btn->setProperty("class", "PlayTapeTransportButton");
	m_jump_out_btn->setFixedSize(36, 32);
	connect(m_jump_out_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_jump_to_out);
	transport->addWidget(m_jump_out_btn);

	m_time_label = new QLabel("00:00:00.000 / 00:00:00.000", controls_card);
	m_time_label->setObjectName("PlayTapeEditorTime");


	// Volume Controls
	m_mute_btn = new QPushButton(controls_card);
	m_mute_btn->setIcon(IconHelper::audio_icon(14, QColor("#cbd5e1")));
	m_mute_btn->setToolTip(tr_text("PlayTape.Editor.MuteTip", "Wycisz"));
	m_mute_btn->setProperty("class", "PlayTapeTransportButton");
	m_mute_btn->setFixedSize(32, 32);
	connect(m_mute_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_mute_toggled);
	m_transport_volume = new QWidget(controls_card);
	auto *volume_controls = new QHBoxLayout(m_transport_volume);
	volume_controls->setContentsMargins(0, 0, 0, 0);
	volume_controls->setSpacing(6);
	volume_controls->addStretch(1);
	volume_controls->addWidget(m_mute_btn);


	m_volume_slider = new QSlider(Qt::Horizontal, controls_card);
	m_volume_slider->setRange(0, 100);
	m_volume_slider->setValue(80);
	m_volume_slider->setFixedWidth(60);
	m_volume_slider->setAccessibleName(tr_text("PlayTape.Editor.Volume", "Głośność podglądu"));
	connect(m_volume_slider, &QSlider::valueChanged, this, &ClipEditorWidget::on_volume_changed);
	volume_controls->addWidget(m_volume_slider);
	layout_transport(true);
	screen_layout->addWidget(controls_card);

	auto *timeline_panel = new QFrame(this);
	m_timeline_panel = timeline_panel;
	timeline_panel->setObjectName("PlayTapeEditorTimeline");
	auto *timeline_layout = new QVBoxLayout(timeline_panel);
	timeline_layout->setContentsMargins(12, 8, 12, 8);
	timeline_layout->setSpacing(5);
	auto *timeline_bar = new QHBoxLayout();
	auto *timeline_heading = new QLabel(tr_text("PlayTape.Editor.Timeline", "Oś czasu"), timeline_panel);
	timeline_heading->setProperty("class", "PlayTapeEditorSectionHeading");
	timeline_bar->addWidget(timeline_heading, 1);
	auto *fit = new QPushButton(tr_text("PlayTape.Editor.FitTimeline", "Pokaż cały klip"), timeline_panel);
	fit->setProperty("class", "PlayTapeDashboardLink");
	fit->setObjectName("PlayTapeEditorFitTimeline");
	timeline_bar->addWidget(fit);
	timeline_layout->addLayout(timeline_bar);

	m_timeline = new ClipTimelineWidget(timeline_panel);
	connect(fit, &QPushButton::clicked, m_timeline, &ClipTimelineWidget::reset_zoom);
	connect(m_timeline, &ClipTimelineWidget::position_changed, this, &ClipEditorWidget::on_timeline_position_changed);
	connect(m_timeline, &ClipTimelineWidget::range_changed, this, &ClipEditorWidget::on_timeline_range_changed);
	connect(m_timeline, &ClipTimelineWidget::seek_requested, this, &ClipEditorWidget::on_timeline_seek_requested);
	timeline_layout->addWidget(m_timeline);
	media_column->addWidget(timeline_panel);

	auto *inspector_frame = new QFrame(this);
	m_inspector = inspector_frame;
	inspector_frame->setObjectName("PlayTapeEditorInspector");
	inspector_frame->setMinimumWidth(260);
	inspector_frame->setMaximumWidth(292);
	inspector_frame->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
	workbench->addWidget(inspector_frame);
	auto *inspector_container = new QVBoxLayout(inspector_frame);
	inspector_container->setContentsMargins(1, 1, 1, 1);
	inspector_container->setSpacing(0);

	auto *inspector_scroll = new QScrollArea(inspector_frame);
	inspector_scroll->setFrameShape(QFrame::NoFrame);
	inspector_scroll->setFocusPolicy(Qt::NoFocus);
	inspector_scroll->setWidgetResizable(true);
	inspector_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	inspector_scroll->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Ignored);
	inspector_container->addWidget(inspector_scroll, 1);

	auto *inspector = new QWidget(inspector_scroll);
	inspector->setObjectName("PlayTapeEditorInspectorContent");
	inspector_scroll->setWidget(inspector);
	auto *inspector_layout = new QVBoxLayout(inspector);
	inspector_layout->setContentsMargins(16, 14, 16, 10);
	inspector_layout->setSpacing(8);
	auto *trim_heading = new QLabel(tr_text("PlayTape.Editor.TrimSection", "Zakres klipu"), inspector);
	trim_heading->setProperty("class", "PlayTapeEditorSectionHeading");
	inspector_layout->addWidget(trim_heading);

	m_range_label = new QLabel(inspector);
	m_range_label->setObjectName("PlayTapeEditorRange");
	m_estimate_label = new QLabel(inspector);
	m_estimate_label->setObjectName("PlayTapeEditorEstimate");
	m_estimate_label->setWordWrap(true);
	m_range_label->setWordWrap(true);
	inspector_layout->addWidget(m_range_label);

	auto *trim_row = new QHBoxLayout();
	trim_row->setSpacing(6);
	m_mark_in_btn = new QPushButton(tr_text("PlayTape.Editor.MarkInShort", "Początek (I)"), inspector);
	m_mark_in_btn->setToolTip(tr_text("PlayTape.Editor.SetIn", "Ustaw początek (I)"));
	m_mark_in_btn->setObjectName("PlayTapeEditorMarkIn");
	connect(m_mark_in_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_mark_in_clicked);
	trim_row->addWidget(m_mark_in_btn, 1);

	m_mark_out_btn = new QPushButton(tr_text("PlayTape.Editor.MarkOutShort", "Koniec (O)"), inspector);
	m_mark_out_btn->setToolTip(tr_text("PlayTape.Editor.SetOut", "Ustaw koniec (O)"));
	m_mark_out_btn->setObjectName("PlayTapeEditorMarkOut");
	connect(m_mark_out_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_mark_out_clicked);
	trim_row->addWidget(m_mark_out_btn, 1);
	inspector_layout->addLayout(trim_row);

	m_reset_range_btn = new QPushButton(tr_text("PlayTape.Editor.FullRange", "Pełny zakres"), inspector);
	m_reset_range_btn->setObjectName("PlayTapeEditorResetRange");
	connect(m_reset_range_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_reset_range_clicked);
	auto *range_actions = new QHBoxLayout();
	range_actions->setSpacing(4);
	range_actions->addWidget(m_reset_range_btn);
	m_preview_range_btn = new QPushButton(tr_text("PlayTape.Editor.PlayRange", "Odtwórz zakres"), inspector);
	m_preview_range_btn->setObjectName("PlayTapeEditorPlayRange");
	m_preview_range_btn->setProperty("class", "PlayTapeDashboardLink");
	connect(m_preview_range_btn, &QPushButton::clicked, this, [this]() {
		if (m_duration_ms > 0) {
			m_native_player->pause();
			m_native_player->seek(m_in_ms);
			m_native_player->play();
		}
	});
	range_actions->addWidget(m_preview_range_btn);
	range_actions->addStretch(1);
	inspector_layout->addLayout(range_actions);

	auto *divider = new QFrame(inspector);
	divider->setObjectName("PlayTapeEditorDivider");
	divider->setFixedHeight(1);
	inspector_layout->addWidget(divider);
	auto *export_heading = new QLabel(tr_text("PlayTape.Editor.ExportSection", "Eksport"), inspector);
	export_heading->setProperty("class", "PlayTapeEditorSectionHeading");
	inspector_layout->addWidget(export_heading);

	auto *preset_lbl = new QLabel(tr_text("PlayTape.Editor.ExportMode", "Tryb eksportu:"), inspector);
	preset_lbl->setObjectName("PlayTapeEditorPresetLabel");
	inspector_layout->addWidget(preset_lbl);

	m_export_preset_combo = new QComboBox(inspector);
	m_export_preset_combo->setAccessibleName(preset_lbl->text());
	m_export_preset_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	m_export_preset_combo->setMinimumContentsLength(12);
	m_export_preset_combo->addItem(tr_text("PlayTape.Editor.PresetCopy", "Błyskawiczny (Stream Copy) — Bez ponownego kodowania, ~1s"), 0);
	m_export_preset_combo->addItem(tr_text("PlayTape.Editor.PresetH264Full", "Zgodny MP4 (H.264) — Dokładne klatki, wysoka zgodność"), 1);
	m_export_preset_combo->addItem(tr_text("PlayTape.Editor.PresetAV1Full", "Wysoka jakość (AV1) — Dokładne klatki, mały rozmiar pliku"), 2);
	// L-06: size-limited presets for sharing.
	m_export_preset_combo->addItem(tr_text("PlayTape.Editor.PresetDiscord", "Discord (do 10 MB)"), 3);
	m_export_preset_combo->addItem(tr_text("PlayTape.Editor.PresetDiscordNitro", "Discord Nitro / WhatsApp (do 50 MB)"), 4);
	inspector_layout->addWidget(m_export_preset_combo);

	auto *audio_lbl = new QLabel(tr_text("PlayTape.Editor.AudioLabel", "Dźwięk:"), inspector);
	audio_lbl->setObjectName("PlayTapeEditorAudioLabel");
	inspector_layout->addWidget(audio_lbl);

	m_audio_track_combo = new QComboBox(inspector);
	m_audio_track_combo->setAccessibleName(audio_lbl->text());
	m_audio_track_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	m_audio_track_combo->setMinimumContentsLength(12);
	m_audio_track_combo->addItem(tr_text("PlayTape.Editor.AudioMasterMix", "Domyślny miks stereo (Master Mix)"), 0);
	m_audio_track_combo->addItem(tr_text("PlayTape.Editor.AudioAllTracks", "Wszystkie ścieżki (Multi-track)"), 1);
	inspector_layout->addWidget(m_audio_track_combo);
	inspector_layout->addWidget(m_estimate_label);

	inspector_layout->addStretch(1);

	// Keep the primary action and job state in view when the inspector must scroll.
	auto *export_actions = new QFrame(inspector_frame);
	export_actions->setObjectName("PlayTapeEditorExportActions");
	auto *export_actions_layout = new QVBoxLayout(export_actions);
	export_actions_layout->setContentsMargins(16, 10, 16, 14);
	export_actions_layout->setSpacing(6);
	inspector_container->addWidget(export_actions);

	m_export_btn = new QPushButton(tr_text("PlayTape.Editor.ExportBtn", "Eksportuj klip (Ctrl+E)"), export_actions);
	m_export_btn->setObjectName("PlayTapeEditorExport");
	m_export_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_export_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_export_clicked);
	export_actions_layout->addWidget(m_export_btn);

	m_export_status_lbl = new QLabel(export_actions);
	m_export_status_lbl->setObjectName("PlayTapeEditorExportStatus");
	m_export_status_lbl->setTextFormat(Qt::PlainText);
	m_export_status_lbl->setWordWrap(true);
	m_export_status_lbl->setVisible(false);
	export_actions_layout->addWidget(m_export_status_lbl);

	m_export_progress = new QProgressBar(export_actions);
	m_export_progress->setRange(0, 100);
	m_export_progress->setValue(0);
	m_export_progress->setFixedHeight(16);
	m_export_progress->setObjectName("PlayTapeEditorExportProgress");
	m_export_progress->setVisible(false);
	export_actions_layout->addWidget(m_export_progress);

	m_export_cancel_btn = new QPushButton(tr_text("PlayTape.Editor.CancelBtn", "Anuluj"), export_actions);
	m_export_cancel_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_export_cancel_btn->setVisible(false);
	connect(m_export_cancel_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_cancel_export_clicked);
	export_actions_layout->addWidget(m_export_cancel_btn);

	m_export_retry_btn = new QPushButton(tr_text("PlayTape.Editor.RetryBtn", "Spróbuj ponownie"), export_actions);
	m_export_retry_btn->setObjectName("PlayTapeEditorExportRetry");
	m_export_retry_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_export_retry_btn->setVisible(false);
	connect(m_export_retry_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_retry_export_clicked);
	export_actions_layout->addWidget(m_export_retry_btn);

	m_copy_export_btn = new QPushButton(tr_text("PlayTape.Editor.CopyFile", "Kopiuj plik"), export_actions);
	m_copy_export_btn->setObjectName("PlayTapeEditorCopyExport");
	m_copy_export_btn->setProperty("class", "PlayTapeDashboardLink");
	m_copy_export_btn->hide();
	connect(m_copy_export_btn, &QPushButton::clicked, this, [this]() {
		if (QFileInfo::exists(m_exported_path)) {
			auto *mime = new QMimeData();
			mime->setUrls({QUrl::fromLocalFile(m_exported_path)});
			QGuiApplication::clipboard()->setMimeData(mime);
			m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportCopied", "Skopiowano klip do schowka."));
		}
	});
	export_actions_layout->addWidget(m_copy_export_btn);

	// Preserve editor shortcuts after pointer clicks and let keyboard users tab to the controls.
	m_keys_hint = new QLabel(tr_text("PlayTape.Editor.KeysHint",
					     "Spacja: odtwórz/pauza • J / K / L: −5 s / pauza / odtwórz • ← →: 1 s (Shift: 5 s) • "
					     ", .: klatka • I / O: początek / koniec • Home / End: skocz • Ctrl+E: eksport • Ctrl+kółko: zoom osi"),
				     this);
	m_keys_hint->setObjectName("PlayTapeEditorKeys");
	m_keys_hint->setWordWrap(true);
	main_layout->addWidget(m_keys_hint);
	for (auto *btn : findChildren<QPushButton *>()) {
		btn->setFocusPolicy(Qt::TabFocus);
	}

	// Connect Export Service
	connect(&core::ClipExportService::instance(), &core::ClipExportService::export_progress,
		this, &ClipEditorWidget::on_export_progress);
	connect(&core::ClipExportService::instance(), &core::ClipExportService::export_completed,
		this, &ClipEditorWidget::on_export_completed);
	connect(&core::ClipExportService::instance(), &core::ClipExportService::export_failed,
		this, &ClipEditorWidget::on_export_failed);
	connect(m_export_preset_combo, &QComboBox::currentIndexChanged, this, &ClipEditorWidget::update_range_display);
	update_controls();
	update_time_display();
	update_range_display();
}

void ClipEditorWidget::set_export_preset_index(int idx)
{
	if (m_export_preset_combo && idx >= 0 && idx < m_export_preset_combo->count()) {
		m_export_preset_combo->setCurrentIndex(idx);
	}
}

void ClipEditorWidget::set_trim_range_for_demo(qint64 in_ms, qint64 out_ms)
{
	const qint64 duration = m_duration_ms > 0 ? m_duration_ms : 60000;
	const qint64 minimum_range = std::min<qint64>(200, duration);
	m_in_ms = std::clamp<qint64>(in_ms, 0, duration - minimum_range);
	m_out_ms = std::clamp(out_ms, m_in_ms + minimum_range, duration);
	if (m_timeline) {
		m_timeline->set_in_point(m_in_ms);
		m_timeline->set_out_point(m_out_ms);
		m_timeline->set_position((m_in_ms + m_out_ms) / 2);
	}
	if (m_native_player) {
		m_native_player->seek((m_in_ms + m_out_ms) / 2);
	}
	update_time_display();
	update_range_display();
}

void ClipEditorWidget::simulate_progress_for_screenshot(int percent)
{
	m_export_btn->setEnabled(false);
	m_export_progress->setValue(percent);
	m_export_progress->setVisible(true);
	m_export_status_lbl->setText(QString(tr_text("PlayTape.Editor.ExportingPct", "Eksportowanie... %1%")).arg(percent));
	m_export_status_lbl->setStyleSheet("color: #38bdf8; font-weight: 600; font-size: 12px;");
	m_export_status_lbl->setVisible(true);
	m_export_cancel_btn->setVisible(true);
}

void ClipEditorWidget::layout_transport(bool compact)
{
	m_transport_layout->removeWidget(m_time_label);
	m_transport_layout->removeWidget(m_transport_actions);
	m_transport_layout->removeWidget(m_transport_volume);
	m_transport_layout->addWidget(m_time_label, compact ? 1 : 0, 0, Qt::AlignLeft);
	m_transport_layout->addWidget(m_transport_volume, compact ? 1 : 0, 2, Qt::AlignRight);
	if (compact) {
		m_transport_layout->addWidget(m_transport_actions, 0, 0, 1, 3, Qt::AlignHCenter);
	} else {
		m_transport_layout->addWidget(m_transport_actions, 0, 1, Qt::AlignHCenter);
	}
	m_transport_compact = compact;
}

void ClipEditorWidget::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	const bool compact = event->size().width() < 900;
	if (compact != m_transport_compact) {
		layout_transport(compact);
	}
}

void ClipEditorWidget::showEvent(QShowEvent *)
{
	setFocus();
}

void ClipEditorWidget::probe_media_info(const QString &file_path)
{
	QString ffprobe_bin = core::ClipExportService::find_ffprobe_executable();
	if (ffprobe_bin.isEmpty() || !QFileInfo::exists(file_path)) {
		m_meta_badge->setText("MP4");
		return;
	}

	QProcess proc;
	QStringList args;
	args << "-v" << "quiet" << "-print_format" << "json" << "-show_format" << "-show_streams" << file_path;
	proc.start(ffprobe_bin, args);
	if (!proc.waitForFinished(2000)) {
		m_meta_badge->setText("MP4");
		return;
	}

	QByteArray out = proc.readAllStandardOutput();
	QJsonDocument doc = QJsonDocument::fromJson(out);
	if (doc.isNull() || !doc.isObject()) {
		m_meta_badge->setText("MP4");
		return;
	}

	QJsonObject root = doc.object();
	QJsonArray streams = root["streams"].toArray();

	int width = 0;
	int height = 0;
	QString vcodec;
	QString fps = "60";
	int audio_tracks = 0;

	for (const auto &val : streams) {
		QJsonObject s = val.toObject();
		QString type = s["codec_type"].toString();
		if (type == "video" && width == 0) {
			width = s["width"].toInt();
			height = s["height"].toInt();
			vcodec = s["codec_name"].toString().toUpper();
			QString r_fps = s["r_frame_rate"].toString();
			if (r_fps.contains('/')) {
				QStringList parts = r_fps.split('/');
				double n = parts[0].toDouble();
				double d = parts[1].toDouble();
				if (d > 0) {
					fps = QString::number(std::round(n / d));
					if (n > 0) {
						m_frame_ms = std::max<qint64>(1, static_cast<qint64>(std::round(1000.0 * d / n)));
					}
				}
			}
		} else if (type == "audio") {
			audio_tracks++;
		}
	}

	double dur_sec = root["format"].toObject()["duration"].toString().toDouble();
	if (dur_sec > 0 && m_duration_ms == 0) {
		m_duration_ms = static_cast<qint64>(dur_sec * 1000.0);
	}

	QString badge_str = QString("%1x%2 • %3 FPS • %4")
		.arg(width > 0 ? width : 1920)
		.arg(height > 0 ? height : 1080)
		.arg(fps)
		.arg(vcodec.isEmpty() ? "H264" : vcodec);

	if (audio_tracks > 1) {
		badge_str += QString(tr_text("PlayTape.Editor.AudioTracksBadge", " • %1 ścieżki audio")).arg(audio_tracks);
	}

	m_meta_badge->setText(badge_str);
}

void ClipEditorWidget::load_clip(const QString &file_path)
{
	unload_clip();

	m_clip_path = file_path;
	QFileInfo fi(file_path);
	m_title_label->setText(fi.completeBaseName());
	m_title_label->show();
	m_title_label->setToolTip(fi.fileName());

	probe_media_info(file_path);

	bool loaded = m_native_player->load(file_path);
	m_native_player->set_volume(static_cast<float>(m_volume_slider->value()) / 100.0f);

	if (!loaded) {
		m_preview_empty->setText(tr_text("PlayTape.Editor.PlaybackError", "Błąd odtwarzania"));
		update_controls();
		return;
	}

	m_preview_stack->setCurrentWidget(m_native_player);
	const qint64 dur = m_native_player->duration();
	m_duration_ms = dur;
	if (dur <= 0) {
		update_controls();
		return;
	}
	// Load filmstrip after a decodable source has reported its length.
	m_timeline->load_filmstrip(file_path, dur);
	m_timeline->set_duration(dur);
	m_timeline->reset_range();

	m_in_ms = 0;
	m_out_ms = dur;

	// Check for Smart Clip highlight marker (M4-B)
	auto meta = core::ClipIndexManager::instance().get_clip_by_path(file_path.toStdString());
	if (meta.has_value() && meta->is_smart_clip) {
		if (!meta->smart_event_description.empty()) {
			m_title_label->setText(QString("⚡ %1 — %2").arg(
				QString::fromStdString(meta->smart_event_description),
				fi.fileName()));
		}
		if (meta->highlight_marker_sec >= 0.0) {
			qint64 marker_ms = static_cast<qint64>(meta->highlight_marker_sec * 1000.0);
			if (marker_ms > 0 && marker_ms <= dur) {
				m_timeline->set_highlight_marker(marker_ms);
				m_timeline->set_position(marker_ms);
				m_native_player->seek(marker_ms);
			}
		}
	} else {
		m_timeline->set_highlight_marker(-1);
	}

	m_meta_badge->setVisible(!m_meta_badge->text().isEmpty());
	update_controls();
	update_time_display();
	update_range_display();
}

void ClipEditorWidget::unload_clip()
{
	const bool was_exporting = m_export_running;
	m_export_running = false;
	m_cancel_requested = false;
	if (was_exporting) {
		core::ClipExportService::instance().cancel_export();
	}
	m_last_failure_kind = 0;
	m_last_failure_retryable = false;
	if (m_export_retry_btn) {
		m_export_retry_btn->hide();
	}
	core::ClipExportService::instance().clear_failed_export();

	if (m_native_player) {
		m_native_player->unload();
	}

	if (m_timeline) {
		m_timeline->clear_filmstrip();
		m_timeline->set_highlight_marker(-1);
	}

	m_clip_path.clear();
	m_duration_ms = 0;
	m_in_ms = 0;
	m_out_ms = 0;
	m_exported_path.clear();
	m_preview_empty->setText(tr_text("PlayTape.Editor.EmptyPreview", "Wybierz klip z biblioteki, aby rozpocząć."));
	m_preview_stack->setCurrentWidget(m_preview_empty);
	m_title_label->clear();
	m_title_label->hide();
	m_title_label->setToolTip({});
	m_meta_badge->clear();
	m_meta_badge->hide();
	m_export_progress->hide();
	m_export_status_lbl->hide();
	m_export_cancel_btn->hide();
	m_copy_export_btn->hide();
	m_timeline->set_duration(0);
	m_timeline->set_position(0);
	m_timeline->reset_range();
	m_timeline->reset_zoom();
	update_controls();
	update_time_display();
	update_range_display();
}

void ClipEditorWidget::on_play_pause_clicked()
{
	if (m_native_player->is_playing()) {
		m_native_player->pause();
	} else {
		// If at OUT point or beyond, jump to IN before playing
		if (m_native_player->position() >= m_out_ms) {
			m_native_player->seek(m_in_ms);
		}
		m_native_player->play();
	}
}

void ClipEditorWidget::on_stop_clicked()
{
	m_native_player->stop();
	m_native_player->seek(m_in_ms);
	m_timeline->set_position(m_in_ms);
	update_time_display();
}

void ClipEditorWidget::on_seek_step(qint64 delta_ms)
{
	qint64 new_pos = std::clamp<qint64>(m_native_player->position() + delta_ms, 0, m_duration_ms);
	m_native_player->seek(new_pos);
	m_timeline->set_position(new_pos);
	update_time_display();
}

void ClipEditorWidget::on_jump_to_in()
{
	m_native_player->seek(m_in_ms);
	m_timeline->set_position(m_in_ms);
	update_time_display();
}

void ClipEditorWidget::on_jump_to_out()
{
	m_native_player->seek(m_out_ms);
	m_timeline->set_position(m_out_ms);
	update_time_display();
}

void ClipEditorWidget::on_volume_changed(int value)
{
	float vol = static_cast<float>(value) / 100.0f;
	m_native_player->set_volume(vol);
	if (value == 0) {
		m_mute_btn->setIcon(IconHelper::mute_icon(14, QColor("#cbd5e1")));
	} else {
		m_mute_btn->setIcon(IconHelper::audio_icon(14, QColor("#cbd5e1")));
	}
}

void ClipEditorWidget::on_mute_toggled()
{
	bool is_mut = !m_native_player->is_muted();
	m_native_player->set_muted(is_mut);
	if (is_mut) {
		m_mute_btn->setIcon(IconHelper::mute_icon(14, QColor("#f43f5e")));
	} else {
		m_mute_btn->setIcon(IconHelper::audio_icon(14, QColor("#cbd5e1")));
	}
}

void ClipEditorWidget::on_mark_in_clicked()
{
	if (m_duration_ms <= 0 || m_export_running) {
		return;
	}
	qint64 current_pos = m_native_player->position();
	m_in_ms = std::clamp<qint64>(current_pos, 0, std::max<qint64>(0, m_out_ms - 200));
	m_timeline->set_in_point(m_in_ms);
	update_range_display();
}

void ClipEditorWidget::on_mark_out_clicked()
{
	if (m_duration_ms <= 0 || m_export_running) {
		return;
	}
	qint64 current_pos = m_native_player->position();
	m_out_ms = std::clamp<qint64>(current_pos, std::min(m_in_ms + 200, m_duration_ms), m_duration_ms);
	m_timeline->set_out_point(m_out_ms);
	update_range_display();
}

void ClipEditorWidget::on_reset_range_clicked()
{
	if (m_duration_ms <= 0 || m_export_running) {
		return;
	}
	m_in_ms = 0;
	m_out_ms = m_duration_ms;
	m_timeline->reset_range();
	update_range_display();
}

void ClipEditorWidget::on_timeline_position_changed(qint64 ms)
{
	if (!m_is_seeking) {
		update_time_display();
	}
}

void ClipEditorWidget::on_timeline_range_changed(qint64 in_ms, qint64 out_ms)
{
	m_in_ms = in_ms;
	m_out_ms = out_ms;
	update_range_display();
}

void ClipEditorWidget::on_timeline_seek_requested(qint64 ms)
{
	m_is_seeking = true;
	m_native_player->seek(ms);
	m_is_seeking = false;
	update_time_display();
}

void ClipEditorWidget::on_player_position_changed(qint64 ms)
{
	if (!m_is_seeking) {
		m_timeline->set_position(ms);
		update_time_display();
	}

	// Auto-pause when playback reaches OUT point during normal playback
	if (m_native_player->is_playing() && ms >= m_out_ms) {
		m_native_player->pause();
		m_native_player->seek(m_out_ms);
		m_timeline->set_position(m_out_ms);
		update_time_display();
	}
}

void ClipEditorWidget::on_player_duration_changed(qint64 ms)
{
	if (ms > 0) {
		m_duration_ms = ms;
		m_timeline->set_duration(ms);
		if (m_out_ms == 0 || m_out_ms > ms) {
			m_out_ms = ms;
			m_timeline->set_out_point(ms);
		}
		update_controls();
		update_time_display();
		update_range_display();
	}
}

void ClipEditorWidget::on_player_playback_state_changed(bool playing)
{
	if (playing) {
		m_play_pause_btn->setIcon(IconHelper::pause_icon(14, QColor("#FFFFFF")));
		m_play_pause_btn->setToolTip(tr_text("PlayTape.Editor.PauseTip", "Wstrzymaj (Spacja)"));
	} else {
		m_play_pause_btn->setIcon(IconHelper::play_icon(14, QColor("#FFFFFF")));
		m_play_pause_btn->setToolTip(tr_text("PlayTape.Editor.PlayTip", "Odtwórz (Spacja)"));
	}
}

void ClipEditorWidget::on_player_error_occurred(const QString &err)
{
	Logger::error(QString("ClipEditor NativePlayer error: %1").arg(err).toStdString());
	m_meta_badge->setText(tr_text("PlayTape.Editor.PlaybackError", "Błąd odtwarzania"));
	m_meta_badge->show();
}

void ClipEditorWidget::update_time_display()
{
	qint64 pos = m_native_player ? m_native_player->position() : 0;
	QString pos_str = core::ClipExportService::format_time_hms_ms(pos);
	QString dur_str = core::ClipExportService::format_time_hms_ms(m_duration_ms);
	m_time_label->setText(QString("%1 / %2").arg(pos_str, dur_str));
}

void ClipEditorWidget::update_controls()
{
	const bool has_clip = m_duration_ms > 0 && !m_clip_path.isEmpty();
	const bool editable = has_clip && !m_export_running;
	m_transport->setVisible(has_clip);
	m_timeline_panel->setVisible(has_clip);
	m_timeline_panel->setEnabled(editable);
	m_inspector->setVisible(has_clip);
	m_keys_hint->setVisible(has_clip);
	m_mark_in_btn->setEnabled(editable);
	m_mark_out_btn->setEnabled(editable);
	m_reset_range_btn->setEnabled(editable);
	m_preview_range_btn->setEnabled(has_clip);
	m_export_preset_combo->setEnabled(editable);
	m_audio_track_combo->setEnabled(editable);
	m_export_btn->setEnabled(editable);
}

void ClipEditorWidget::update_range_display()
{
	if (m_duration_ms <= 0) {
		m_range_label->setText(tr_text("PlayTape.Editor.EmptyRange", "Wybierz klip, aby ustawić zakres."));
		m_estimate_label->hide();
		return;
	}

	const qint64 range_ms = m_out_ms - m_in_ms;
	m_range_label->setText(tr_text("PlayTape.Editor.RangeSummary", "%1 → %2\nWybrano %3")
				       .arg(core::ClipExportService::format_time_hms_ms(m_in_ms),
					    core::ClipExportService::format_time_hms_ms(m_out_ms),
					    core::ClipExportService::format_time_hms_ms(range_ms)));

	const int preset = m_export_preset_combo->currentData().toInt();
	QString estimate;
	if (preset == 3 || preset == 4) {
		const bool nitro = preset == 4;
		const auto plan = logic::plan_share_export(nitro ? logic::kDiscordNitroLimitBytes : logic::kDiscordLimitBytes, range_ms);
		estimate = plan.feasible
			? tr_text("PlayTape.Editor.SizeTarget", "Docelowy limit: %1 MB").arg(nitro ? 50 : 10)
			: tr_text("PlayTape.Editor.RangeTooLong", "Skróć zakres do około %1 s.").arg(plan.max_duration_ms / 1000);
	} else if (preset == 0) {
		const QFileInfo file(m_clip_path);
		const auto bytes = logic::estimate_trimmed_bytes(file.exists() ? static_cast<uint64_t>(file.size()) : 0,
								 m_duration_ms, m_in_ms, m_out_ms);
		if (bytes > 0) {
			estimate = tr_text("PlayTape.Editor.SizeApprox", "Szacowany rozmiar: %1")
					.arg(QString::fromStdString(logic::format_size_short(bytes)));
		}
	}
	m_estimate_label->setText(estimate);
	m_estimate_label->setVisible(!estimate.isEmpty());
}

void ClipEditorWidget::on_export_clicked()
{
	if (m_export_running || m_duration_ms <= 0 || core::ClipExportService::instance().is_exporting()) {
		return;
	}
	if (m_clip_path.isEmpty() || !QFileInfo::exists(m_clip_path)) {
		QMessageBox::warning(this, tr_text("PlayTape.Editor.ErrorTitle", "Błąd"), tr_text("PlayTape.Editor.NoFile", "Brak aktywnego pliku wideo do eksportu."));
		return;
	}

	if (m_out_ms <= m_in_ms) {
		QMessageBox::warning(this, tr_text("PlayTape.Editor.BadRangeTitle", "Nieprawidłowy zakres"), tr_text("PlayTape.Editor.BadRangeText", "Punkt końcowy (OUT) musi być większy niż początkowy (IN)."));
		return;
	}

	core::ClipExportOptions opts;
	opts.source_path = m_clip_path;
	opts.in_point_ms = m_in_ms;
	opts.out_point_ms = m_out_ms;

	int preset_idx = m_export_preset_combo->currentData().toInt();
	if (preset_idx == 0) {
		opts.mode = core::ClipExportMode::FastStreamCopy;
	} else if (preset_idx == 1) {
		opts.mode = core::ClipExportMode::PreciseH264;
	} else if (preset_idx == 3 || preset_idx == 4) {
		const uint64_t limit = preset_idx == 3 ? logic::kDiscordLimitBytes : logic::kDiscordNitroLimitBytes;
		const auto plan = logic::plan_share_export(limit, m_out_ms - m_in_ms);
		if (!plan.feasible) {
			QMessageBox::information(
				this, tr_text("PlayTape.Editor.TooLongTitle", "Klip jest za długi"),
				tr_text("PlayTape.Editor.TooLongText",
					"Ten klip nie zmieści się w limicie w dobrej jakości. Skróć go do około %1 s (ustaw IN/OUT) "
					"albo wybierz większy limit.")
					.arg(plan.max_duration_ms / 1000));
			return;
		}
		opts.mode = core::ClipExportMode::PreciseH264; // plays everywhere (DEC-1)
		opts.video_bitrate_kbps = plan.video_kbps;
		opts.audio_bitrate_kbps = plan.audio_kbps;
		opts.max_height = plan.max_height;
		opts.cap_bitrate = true;
	} else {
		opts.mode = core::ClipExportMode::PreciseAV1;
	}

	int audio_idx = m_audio_track_combo->currentData().toInt();
	opts.audio_mode = (audio_idx == 0) ? core::ClipAudioExportMode::MasterMixOnly : core::ClipAudioExportMode::AllTracks;

	m_export_running = true;
	m_exported_path.clear();
	m_last_failure_kind = 0;
	m_last_failure_retryable = false;
	m_export_retry_btn->hide();
	m_copy_export_btn->hide();
	update_controls();
	m_export_status_lbl->setToolTip({});
	m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportingZero", "Eksportowanie... 0%"));
	m_export_status_lbl->show();
	m_export_progress->setValue(0);
	m_export_progress->show();
	m_export_cancel_btn->show();

	if (!core::ClipExportService::instance().start_export(opts) && m_export_running) {
		on_export_completed(false, {}, {});
	}
}

void ClipEditorWidget::on_cancel_export_clicked()
{
	if (m_export_running) {
		m_cancel_requested = true;
		core::ClipExportService::instance().cancel_export();
	}
}

void ClipEditorWidget::on_retry_export_clicked()
{
	auto &service = core::ClipExportService::instance();
	if (!service.has_retryable_export() || m_export_running) {
		return;
	}

	m_export_running = true;
	m_cancel_requested = false;
	m_exported_path.clear();
	m_export_retry_btn->hide();
	m_copy_export_btn->hide();
	update_controls();
	m_export_status_lbl->setToolTip({});
	m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportingZero", "Eksportowanie... 0%"));
	m_export_status_lbl->show();
	m_export_progress->setValue(0);
	m_export_progress->show();
	m_export_cancel_btn->show();

	if (!service.retry_last_export() && m_export_running) {
		on_export_completed(false, {}, {});
	}
}

void ClipEditorWidget::on_export_failed(int failure_kind, const QString &detail, bool retryable)
{
	m_last_failure_kind = failure_kind;
	m_last_failure_retryable = retryable;
	if (!detail.isEmpty()) {
		m_export_status_lbl->setToolTip(detail);
	}
}

void ClipEditorWidget::on_export_progress(int percent, qint64, qint64)
{
	if (m_export_running) {
		m_export_progress->setValue(percent);
		m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportingPct", "Eksportowanie... %1%").arg(percent));
	}
}

void ClipEditorWidget::on_export_completed(bool success, const QString &output_path, const QString &error_message)
{
	if (!m_export_running) {
		return;
	}
	m_export_running = false;
	const bool cancelled = m_cancel_requested;
	m_cancel_requested = false;
	m_export_progress->hide();
	m_export_cancel_btn->hide();
	update_controls();

	if (success) {
		m_exported_path = output_path;
		m_export_status_lbl->setText(tr_text("PlayTape.Editor.Saved", "Zapisano pomyślnie!"));
		m_export_status_lbl->setToolTip(output_path);
		m_export_retry_btn->hide();
		m_last_failure_kind = 0;
		m_last_failure_retryable = false;
		m_copy_export_btn->show();
		emit clip_exported(output_path);
	} else if (cancelled) {
		m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportCancelled", "Eksport anulowany."));
		m_export_status_lbl->setToolTip({});
		m_export_retry_btn->hide();
	} else {
		const QString step = export_failure_step(m_last_failure_kind);
		const QString action = export_failure_action(m_last_failure_kind);
		if (step.isEmpty()) {
			m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportErrorTitle", "Błąd eksportu"));
		} else {
			m_export_status_lbl->setText(action.isEmpty() ? step : step + "\n" + action);
		}
		m_export_status_lbl->setToolTip(error_message);
		m_export_retry_btn->setVisible(m_last_failure_retryable);
	}
}

void ClipEditorWidget::keyPressEvent(QKeyEvent *event)
{
	if (m_duration_ms <= 0 && event->key() != Qt::Key_Escape) {
		QWidget::keyPressEvent(event);
		return;
	}
	switch (event->key()) {
	case Qt::Key_Space:
		on_play_pause_clicked();
		event->accept();
		return;
	case Qt::Key_I:
		on_mark_in_clicked();
		event->accept();
		return;
	case Qt::Key_O:
		on_mark_out_clicked();
		event->accept();
		return;
	case Qt::Key_Left:
		if (event->modifiers() & Qt::ShiftModifier) {
			on_seek_step(-5000);
		} else {
			on_seek_step(-1000);
		}
		event->accept();
		return;
	case Qt::Key_Right:
		if (event->modifiers() & Qt::ShiftModifier) {
			on_seek_step(5000);
		} else {
			on_seek_step(1000);
		}
		event->accept();
		return;
	case Qt::Key_J:
		on_seek_step(-5000);
		event->accept();
		return;
	case Qt::Key_K:
		if (m_native_player->is_playing()) {
			on_play_pause_clicked();
		}
		event->accept();
		return;
	case Qt::Key_L:
		if (!m_native_player->is_playing()) {
			on_play_pause_clicked();
		}
		event->accept();
		return;
	case Qt::Key_Comma:
		if (m_native_player->is_playing()) {
			on_play_pause_clicked(); // frame stepping only makes sense while paused
		}
		on_seek_step(-m_frame_ms);
		event->accept();
		return;
	case Qt::Key_Period:
		if (m_native_player->is_playing()) {
			on_play_pause_clicked();
		}
		on_seek_step(m_frame_ms);
		event->accept();
		return;
	case Qt::Key_Home:
		on_jump_to_in();
		event->accept();
		return;
	case Qt::Key_End:
		on_jump_to_out();
		event->accept();
		return;
	case Qt::Key_E:
		if (event->modifiers() & Qt::ControlModifier) {
			on_export_clicked();
			event->accept();
			return;
		}
		break;
	case Qt::Key_Escape:
		if (m_export_running) {
			on_cancel_export_clicked();
		} else {
			unload_clip();
			emit back_to_library_requested();
		}
		event->accept();
		return;
	default:
		break;
	}

	QWidget::keyPressEvent(event);
}

} // namespace playtape::frontend
