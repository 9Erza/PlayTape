// QA-12a: the clip editor's export flow: options from the UI, progress, failure texts, retry.

#include "clip_editor_widget.hpp"
#include "tr_text.hpp"
#include "views/clip_text.hpp"
#include "playtape/logic/export_recovery.hpp"
#include "playtape/logic/share_export.hpp"
#include "../core/clip_export_service.hpp"

#include <QFileInfo>
#include <QMessageBox>

#include <algorithm>

namespace playtape::frontend {

namespace {

using playtape::logic::ExportFailureKind;

struct FailureText {
	ExportFailureKind kind;
	const char *step_key;
	const char *step_fallback;
	const char *action_key;
	const char *action_fallback;
};

// What went wrong and what to do about it, per failure kind. Cancelled / None have no text.
const FailureText kFailureTexts[] = {
	{ExportFailureKind::SourceMissing, "PlayTape.Editor.FailStepSourceMissing", "Nie znaleziono pliku źródłowego.",
	 "PlayTape.Editor.FailActionSource", "Przywróć plik źródłowy lub wskaż inny klip."},
	{ExportFailureKind::SourceUnreadable, "PlayTape.Editor.FailStepSourceUnreadable", "Nie można odczytać pliku źródłowego.",
	 "PlayTape.Editor.FailActionSource", "Przywróć plik źródłowy lub wskaż inny klip."},
	{ExportFailureKind::InvalidRange, "PlayTape.Editor.FailStepRange", "Zakres przycięcia jest nieprawidłowy.",
	 "PlayTape.Editor.FailActionRange", "Ustaw początek (IN) przed końcem (OUT)."},
	{ExportFailureKind::FfmpegMissing, "PlayTape.Editor.FailStepFfmpeg", "Brak narzędzia ffmpeg.",
	 "PlayTape.Editor.FailActionFfmpeg", "Zainstaluj ponownie PlayTape (brak ffmpeg.exe)."},
	{ExportFailureKind::DestinationUnwritable, "PlayTape.Editor.FailStepDestination", "Nie można zapisać w folderze docelowym.",
	 "PlayTape.Editor.FailActionDestination", "Wybierz folder z prawem zapisu."},
	{ExportFailureKind::DiskFull, "PlayTape.Editor.FailStepDiskFull", "Brak miejsca na dysku.",
	 "PlayTape.Editor.FailActionDiskFull", "Zwolnij miejsce na dysku i kliknij „Spróbuj ponownie”."},
	{ExportFailureKind::EncoderUnavailable, "PlayTape.Editor.FailStepEncoder", "Enkoder wideo jest niedostępny.",
	 "PlayTape.Editor.FailActionEncoder", "Kliknij „Spróbuj ponownie” — użyjemy enkodera programowego."},
	{ExportFailureKind::EmptyOutput, "PlayTape.Editor.FailStepEmpty", "Eksport nie utworzył pliku.",
	 "PlayTape.Editor.FailActionRetry", "Kliknij „Spróbuj ponownie”."},
	{ExportFailureKind::SizeLimitExceeded, "PlayTape.Editor.FailStepSizeLimit", "Plik przekracza limit rozmiaru.",
	 "PlayTape.Editor.FailActionSizeLimit", "Skróć klip (IN/OUT) lub wybierz większy limit."},
	{ExportFailureKind::ProcessError, "PlayTape.Editor.FailStepProcess", "Eksport nie powiódł się.",
	 "PlayTape.Editor.FailActionRetry", "Kliknij „Spróbuj ponownie”."},
	{ExportFailureKind::Unknown, "PlayTape.Editor.FailStepProcess", "Eksport nie powiódł się.",
	 "PlayTape.Editor.FailActionRetry", "Kliknij „Spróbuj ponownie”."},
};

const FailureText *find_failure_text(ExportFailureKind kind)
{
	for (const auto &entry : kFailureTexts) {
		if (entry.kind == kind) return &entry;
	}
	return nullptr;
}

// The "Failed" status line: what failed, then what the user can do. Kinds without text get the generic title.
QString failure_status_text(ExportFailureKind kind)
{
	const FailureText *text = find_failure_text(kind);
	if (!text) return tr_text("PlayTape.Editor.ExportErrorTitle", "Błąd eksportu");
	return tr_text(text->step_key, text->step_fallback) + "\n" + tr_text(text->action_key, text->action_fallback);
}

// The preset combo's item data.
enum class ExportPreset { StreamCopy, H264, AV1, Discord, DiscordNitro };

ExportPreset preset_from_index(int index)
{
	return static_cast<ExportPreset>(std::clamp(index, 0, 4));
}

bool is_share_preset(ExportPreset preset)
{
	return preset == ExportPreset::Discord || preset == ExportPreset::DiscordNitro;
}

// Presets 3 and 4 re-encode to fit a message-size limit (L-06); false (after telling the user) if the clip is too long.
bool fill_share_options(QWidget *parent, ExportPreset preset, qint64 range_ms, core::ClipExportOptions &options)
{
	const uint64_t limit = preset == ExportPreset::Discord ? logic::kDiscordLimitBytes : logic::kDiscordNitroLimitBytes;
	const auto plan = logic::plan_share_export(limit, range_ms);
	if (!plan.feasible) {
		QMessageBox::information(
			parent, tr_text("PlayTape.Editor.TooLongTitle", "Klip jest za długi"),
			tr_text("PlayTape.Editor.TooLongText",
				"Ten klip nie zmieści się w limicie w dobrej jakości. Skróć go do około %1 s (ustaw IN/OUT) "
				"albo wybierz większy limit.")
				.arg(plan.max_duration_ms / 1000));
		return false;
	}
	options.mode = core::ClipExportMode::PreciseH264; // plays everywhere (DEC-1)
	options.video_bitrate_kbps = plan.video_kbps;
	options.audio_bitrate_kbps = plan.audio_kbps;
	options.max_height = plan.max_height;
	options.cap_bitrate = true;
	options.max_output_bytes = limit;
	return true;
}

core::ClipExportMode mode_for_preset(ExportPreset preset)
{
	switch (preset) {
	case ExportPreset::StreamCopy:
		return core::ClipExportMode::FastStreamCopy;
	case ExportPreset::H264:
		return core::ClipExportMode::PreciseH264;
	default:
		return core::ClipExportMode::PreciseAV1;
	}
}

} // namespace

void ClipEditorWidget::simulate_progress_for_screenshot(int percent)
{
	m_export_progress->setValue(percent);
	m_export_progress->show();
	m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportingPct", "Eksportowanie... %1%").arg(percent));
	m_export_status_lbl->show();
	m_export_cancel_btn->show();
	set_export_state(ExportState::Busy);
}

void ClipEditorWidget::simulate_export_idle_for_screenshot()
{
	m_export_progress->hide();
	m_export_cancel_btn->hide();
	m_export_status_lbl->hide();
	set_export_state(ExportState::Idle);
}

void ClipEditorWidget::simulate_export_error_for_screenshot()
{
	m_export_progress->hide();
	m_export_cancel_btn->hide();
	m_export_status_lbl->setText(failure_status_text(ExportFailureKind::SizeLimitExceeded));
	m_export_status_lbl->show();
	m_export_retry_btn->show();
	set_export_state(ExportState::Failed);
}

bool ClipEditorWidget::export_preconditions_met()
{
	if (m_clip_path.isEmpty() || !QFileInfo::exists(m_clip_path)) {
		QMessageBox::warning(this, tr_text("PlayTape.Editor.ErrorTitle", "Błąd"),
				     tr_text("PlayTape.Editor.NoFile", "Brak aktywnego pliku wideo do eksportu."));
		return false;
	}
	if (m_out_ms <= m_in_ms) {
		QMessageBox::warning(this, tr_text("PlayTape.Editor.BadRangeTitle", "Nieprawidłowy zakres"),
				     tr_text("PlayTape.Editor.BadRangeText", "Punkt końcowy (OUT) musi być większy niż początkowy (IN)."));
		return false;
	}
	return true;
}

bool ClipEditorWidget::fill_preset_options(core::ClipExportOptions &options)
{
	const ExportPreset preset = preset_from_index(m_export_preset_combo->currentData().toInt());
	options.mode = mode_for_preset(preset);
	if (is_share_preset(preset) && !fill_share_options(this, preset, m_out_ms - m_in_ms, options)) return false;

	const int audio = m_audio_track_combo->currentData().toInt();
	options.audio_mode = audio == 0 ? core::ClipAudioExportMode::MasterMixOnly : core::ClipAudioExportMode::AllTracks;
	return true;
}

// The UI state of a freshly started (or retried) export.
void ClipEditorWidget::begin_export_ui()
{
	m_export_running = true;
	m_exported_path.clear();
	m_export_retry_btn->hide();
	m_copy_export_btn->hide();
	m_folder_btn->hide();
	update_controls();
	m_export_status_lbl->setToolTip({});
	m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportingZero", "Eksportowanie... 0%"));
	m_export_status_lbl->show();
	m_export_progress->setValue(0);
	m_export_progress->show();
	m_export_cancel_btn->show();
	set_export_state(ExportState::Busy);
}

void ClipEditorWidget::on_export_clicked()
{
	if (m_export_running || m_duration_ms <= 0) return;
	if (core::ClipExportService::instance().is_exporting()) return;
	if (!export_preconditions_met()) return;

	core::ClipExportOptions options;
	options.source_path = m_clip_path;
	options.in_point_ms = m_in_ms;
	options.out_point_ms = m_out_ms;
	if (!fill_preset_options(options)) return;

	m_last_failure_kind = 0;
	m_last_failure_retryable = false;
	begin_export_ui();
	if (!core::ClipExportService::instance().start_export(options) && m_export_running) {
		on_export_completed(false, {}, {});
	}
}

void ClipEditorWidget::on_cancel_export_clicked()
{
	if (!m_export_running) return;
	m_cancel_requested = true;
	core::ClipExportService::instance().cancel_export();
}

void ClipEditorWidget::on_retry_export_clicked()
{
	auto &service = core::ClipExportService::instance();
	if (!service.has_retryable_export() || m_export_running) return;

	m_cancel_requested = false;
	begin_export_ui();
	if (!service.retry_last_export() && m_export_running) {
		on_export_completed(false, {}, {});
	}
}

void ClipEditorWidget::on_export_failed(int failure_kind, const QString &detail, bool retryable)
{
	m_last_failure_kind = failure_kind;
	m_last_failure_retryable = retryable;
	if (!detail.isEmpty()) m_export_status_lbl->setToolTip(detail);
}

void ClipEditorWidget::on_export_progress(int percent, qint64, qint64)
{
	if (!m_export_running) return;
	m_export_progress->setValue(percent);
	m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportingPct", "Eksportowanie... %1%").arg(percent));
}

void ClipEditorWidget::show_export_success(const QString &output_path)
{
	m_exported_path = output_path;
	const QFileInfo saved(output_path);
	m_export_status_lbl->setText(tr_text("PlayTape.Editor.Saved", "Zapisano pomyślnie!") + QLatin1Char('\n') +
				     dotted({saved.fileName(), size_text(static_cast<uint64_t>(saved.size()))}));
	m_export_status_lbl->setToolTip(output_path);
	m_export_retry_btn->hide();
	m_last_failure_kind = 0;
	m_last_failure_retryable = false;
	m_copy_export_btn->show();
	m_folder_btn->show();
	emit clip_exported(output_path);
}

void ClipEditorWidget::show_export_failure(const QString &error_message)
{
	m_export_status_lbl->setText(failure_status_text(static_cast<ExportFailureKind>(m_last_failure_kind)));
	m_export_status_lbl->setToolTip(error_message);
	m_export_retry_btn->setVisible(m_last_failure_retryable);
}

void ClipEditorWidget::on_export_completed(bool success, const QString &output_path, const QString &error_message)
{
	if (!m_export_running) return;
	m_export_running = false;
	const bool cancelled = m_cancel_requested;
	m_cancel_requested = false;
	m_export_progress->hide();
	m_export_cancel_btn->hide();
	update_controls();

	if (success) {
		show_export_success(output_path);
		set_export_state(ExportState::Done);
	} else if (cancelled) {
		m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportCancelled", "Eksport anulowany."));
		m_export_status_lbl->setToolTip({});
		m_export_retry_btn->hide();
		set_export_state(ExportState::Note);
	} else {
		show_export_failure(error_message);
		set_export_state(ExportState::Failed);
	}
}

} // namespace playtape::frontend
