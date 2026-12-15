#include "clip_editor_widget.hpp"
#include "clip_timeline_widget.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "views/clip_text.hpp"
#include "workspace_theme.hpp"
#include "playtape/logic/export_estimate.hpp"
#include "playtape/logic/session_summary.hpp"
#include "playtape/logic/share_export.hpp"
#include "../core/clip_export_service.hpp"
#include "../core/clip_index_manager.hpp"
#include "../core/logger.hpp"

#include <QDir>
#include <QFileInfo>
#include <QResizeEvent>
#include <QStackedWidget>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace playtape::frontend {

namespace {

struct KeyMapping {
	int qt_key;
	logic::EditorKey key;
};

const KeyMapping kKeyMappings[] = {
	{Qt::Key_Space, logic::EditorKey::Space},     {Qt::Key_I, logic::EditorKey::MarkIn},
	{Qt::Key_O, logic::EditorKey::MarkOut},       {Qt::Key_Left, logic::EditorKey::Left},
	{Qt::Key_Right, logic::EditorKey::Right},     {Qt::Key_J, logic::EditorKey::Back5},
	{Qt::Key_K, logic::EditorKey::Pause},         {Qt::Key_L, logic::EditorKey::Play},
	{Qt::Key_Comma, logic::EditorKey::FramePrev}, {Qt::Key_Period, logic::EditorKey::FrameNext},
	{Qt::Key_Home, logic::EditorKey::Home},       {Qt::Key_End, logic::EditorKey::End},
	{Qt::Key_E, logic::EditorKey::Export},        {Qt::Key_Escape, logic::EditorKey::Escape},
};

logic::EditorKey to_editor_key(int qt_key)
{
	for (const auto &mapping : kKeyMappings) {
		if (mapping.qt_key == qt_key) return mapping.key;
	}
	return logic::EditorKey::Other;
}

bool valid_index(const QComboBox *combo, int index)
{
	return combo && index >= 0 && index < combo->count();
}

// Share presets re-encode to a message-size limit; this is the line shown under the range.
QString share_estimate_text(int preset, qint64 range_ms)
{
	const bool nitro = preset == 4;
	const auto plan = logic::plan_share_export(nitro ? logic::kDiscordNitroLimitBytes : logic::kDiscordLimitBytes, range_ms);
	return plan.feasible ? tr_text("PlayTape.Editor.SizeTarget", "Docelowy limit: %1 MB").arg(nitro ? 50 : 10)
			     : tr_text("PlayTape.Editor.RangeTooLong", "Skróć zakres do około %1 s.").arg(plan.max_duration_ms / 1000);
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

void ClipEditorWidget::set_export_preset_index(int idx)
{
	if (valid_index(m_export_preset_combo, idx)) m_export_preset_combo->setCurrentIndex(idx);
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

void ClipEditorWidget::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	fit_width(event->size().width());
}

void ClipEditorWidget::showEvent(QShowEvent *)
{
	setFocus();
}

QString ClipEditorWidget::media_badge_text() const
{
	// NativeVideoPlayer already opened the file; reuse its decoded stream
	// metadata instead of spawning a blocking ffprobe process on every open.
	const int width = m_native_player->video_width();
	const int height = m_native_player->video_height();
	const double fps = m_native_player->fps();
	const QString vcodec = m_native_player->codec_name();

	const int audio_tracks = m_native_player->audio_track_count();

	return dotted({clock_text(m_duration_ms, 1),
		       QStringLiteral("%1\u00d7%2").arg(width > 0 ? width : 1920).arg(height > 0 ? height : 1080),
		       QStringLiteral("%1 FPS").arg(std::llround(fps > 0.0 ? fps : 60.0)), // PT_NO_LOC
		       (vcodec.isEmpty() ? QStringLiteral("h264") : vcodec).toUpper().replace(QLatin1String("H264"),
											      QLatin1String("H.264")),
		       audio_tracks > 1 ? tr_text("PlayTape.Editor.AudioTracksBadge", "%1 ścieżki audio").arg(audio_tracks)
					: QString()});
}

void ClipEditorWidget::update_media_badge_from_player()
{
	if (!m_native_player) return;
	const double fps = m_native_player->fps();
	if (fps > 0.0) m_frame_ms = std::max<qint64>(1, static_cast<qint64>(std::llround(1000.0 / fps)));
	m_meta_badge->setText(media_badge_text());
	m_meta_badge->setToolTip(m_native_player->hardware_decoding() ? tr_text("PlayTape.Player.HardwareDecode", "sprzętowo")
								      : QString());
}

// Load filmstrip after a decodable source has reported its length.
void ClipEditorWidget::prepare_timeline_for_clip(const QString &file_path, qint64 duration_ms)
{
	m_timeline->load_filmstrip(file_path, duration_ms);
	m_timeline->set_duration(duration_ms);
	m_timeline->reset_range();
	m_in_ms = 0;
	m_out_ms = duration_ms;
}

void ClipEditorWidget::update_marker_button()
{
	if (!m_marker_btn) return;
	const bool marked = m_marker_ms >= 0;
	m_marker_btn->setVisible(marked);
	m_marker_section->setVisible(marked);
	if (!marked) return;
	m_marker_btn->setText(clock_text(m_marker_ms, 1) + QStringLiteral("   ") +
			      tr_text("PlayTape.Editor.MarkedMoment", "Oznaczony moment"));
}

// M4-B: a Smart Clip gets its event as title and its highlight marker as the starting position.
void ClipEditorWidget::apply_smart_clip_info(const QString &file_path, qint64 duration_ms)
{
	const auto meta = core::ClipIndexManager::instance().get_clip_by_path(file_path.toStdString());
	if (!meta.has_value() || !meta->is_smart_clip) {
		m_timeline->set_highlight_marker(-1);
		m_marker_ms = -1;
		update_marker_button();
		return;
	}
	if (!meta->smart_event_description.empty()) {
		m_title_label->setText(QStringLiteral("%1 — %2").arg(
			QString::fromStdString(meta->smart_event_description), m_clip_title));
	}
	const qint64 marker_ms = meta->highlight_marker_sec >= 0.0 ? static_cast<qint64>(meta->highlight_marker_sec * 1000.0) : 0;
	if (marker_ms <= 0 || marker_ms > duration_ms) return;
	m_timeline->set_highlight_marker(marker_ms);
	m_timeline->set_position(marker_ms);
	m_native_player->seek(marker_ms);
	m_marker_ms = marker_ms;
	update_marker_button();
}

void ClipEditorWidget::load_clip(const QString &file_path)
{
	unload_clip();

	m_clip_path = file_path;
	const QFileInfo fi(file_path);
	const auto known = core::ClipIndexManager::instance().get_clip_by_path(file_path.toStdString());
	m_clip_title = known ? clip_title(*known) : fi.completeBaseName();
	m_title_label->setText(m_clip_title);
	m_title_label->show();
	m_title_label->setToolTip(fi.fileName());

	const bool loaded = m_native_player->load(file_path);
	m_native_player->set_volume(static_cast<float>(m_volume_slider->value()) / 100.0f);
	if (!loaded) {
		m_preview_empty->setText(tr_text("PlayTape.Editor.PlaybackError", "Błąd odtwarzania"));
		update_controls();
		return;
	}

	m_preview_stack->setCurrentWidget(m_native_player);
	const qint64 dur = m_native_player->duration();
	m_duration_ms = dur;
	update_media_badge_from_player();
	if (dur <= 0) {
		update_controls();
		return;
	}
	prepare_timeline_for_clip(file_path, dur);
	apply_smart_clip_info(file_path, dur);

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
	m_marker_ms = -1;
	update_marker_button();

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
	m_folder_btn->hide();
	m_time_badge->hide();
	m_clip_title.clear();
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
	m_mute_btn->setIcon(IconHelper::volume_icon(value == 0, 14, theme_color("@textSecondary@")));
}

void ClipEditorWidget::on_mute_toggled()
{
	bool is_mut = !m_native_player->is_muted();
	m_native_player->set_muted(is_mut);
	m_mute_btn->setIcon(IconHelper::volume_icon(is_mut, 14, theme_color(is_mut ? "@danger@" : "@textSecondary@")));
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
	const qint64 pos = m_native_player ? m_native_player->position() : 0;
	m_time_label->setText(QStringLiteral("<b>%1</b> <span style='color:%2'>/ %3</span>") // PT_NO_LOC
				      .arg(clock_text(pos, 3), theme_color("@textMuted@").name(), clock_text(m_duration_ms, 3)));
	m_time_badge->setText(clock_text(pos, 1));
	m_time_badge->setVisible(m_duration_ms > 0);
}

void ClipEditorWidget::update_controls()
{
	const bool has_clip = m_duration_ms > 0 && !m_clip_path.isEmpty();
	const bool editable = has_clip && !m_export_running;
	m_timeline_panel->setVisible(has_clip);
	m_timeline_panel->setEnabled(editable);
	m_inspector->setVisible(has_clip);
	m_mark_in_btn->setEnabled(editable);
	m_mark_out_btn->setEnabled(editable);
	m_reset_range_btn->setEnabled(editable);
	m_preview_range_btn->setEnabled(has_clip);
	m_export_preset_combo->setEnabled(editable);
	m_preset_radios->setEnabled(editable);
	m_audio_track_combo->setEnabled(editable);
	m_export_btn->setEnabled(editable);
}

// What the export is expected to produce for the current range and preset (empty: nothing to show).
QString ClipEditorWidget::export_estimate_text() const
{
	const int preset = m_export_preset_combo->currentData().toInt();
	if (preset == 3 || preset == 4) return share_estimate_text(preset, m_out_ms - m_in_ms);
	if (preset != 0) return QString();

	const QFileInfo file(m_clip_path);
	const auto bytes = logic::estimate_trimmed_bytes(file.exists() ? static_cast<uint64_t>(file.size()) : 0,
							 m_duration_ms, m_in_ms, m_out_ms);
	if (bytes <= 0) return QString();
	return tr_text("PlayTape.Editor.SizeApprox", "Szacowany rozmiar: %1")
		.arg(QString::fromStdString(logic::format_size_short(bytes)));
}

void ClipEditorWidget::update_range_display()
{
	const bool has_range = m_duration_ms > 0;
	const qint64 range_ms = has_range ? m_out_ms - m_in_ms : 0;
	m_range_label->setText(ui_locale().toString(range_ms / 1000.0, 'f', 1) + QStringLiteral(" s")); // PT_NO_LOC
	m_mark_in_btn->setText(tr_text("PlayTape.Editor.PointIn", "Początek") + QLatin1Char('\n') + clock_text(m_in_ms, 3));
	m_mark_out_btn->setText(tr_text("PlayTape.Editor.PointOut", "Koniec") + QLatin1Char('\n') + clock_text(m_out_ms, 3));
	const QString estimate = has_range ? export_estimate_text() : QString();
	m_estimate_label->setText(estimate);
	m_estimate_label->setVisible(!estimate.isEmpty());
	// A new range or preset is a new job: the last result steps aside.
	if (!m_export_running) set_export_state(ExportState::Idle);
}

qint64 ClipEditorWidget::key_step_ms(const logic::EditorKeyResult &result) const
{
	switch (result.step) {
	case logic::StepSize::Second:
		return 1000 * result.direction;
	case logic::StepSize::FiveSeconds:
		return 5000 * result.direction;
	case logic::StepSize::Frame:
		return m_frame_ms * result.direction;
	case logic::StepSize::None:
		break;
	}
	return 0;
}

void ClipEditorWidget::perform_transport_action(const logic::EditorKeyResult &result)
{
	switch (result.action) {
	case logic::EditorAction::TogglePlay:
		on_play_pause_clicked();
		break;
	case logic::EditorAction::SeekStep:
		if (result.pause_first) on_play_pause_clicked(); // frame stepping only makes sense while paused
		on_seek_step(key_step_ms(result));
		break;
	case logic::EditorAction::JumpIn:
		on_jump_to_in();
		break;
	case logic::EditorAction::JumpOut:
		on_jump_to_out();
		break;
	default:
		break;
	}
}

void ClipEditorWidget::perform_edit_action(logic::EditorAction action)
{
	switch (action) {
	case logic::EditorAction::MarkIn:
		on_mark_in_clicked();
		break;
	case logic::EditorAction::MarkOut:
		on_mark_out_clicked();
		break;
	case logic::EditorAction::Export:
		on_export_clicked();
		break;
	case logic::EditorAction::CancelExport:
		on_cancel_export_clicked();
		break;
	case logic::EditorAction::Close:
		unload_clip();
		emit back_to_library_requested();
		break;
	default:
		break;
	}
}

void ClipEditorWidget::perform_key_action(const logic::EditorKeyResult &result)
{
	perform_transport_action(result);
	perform_edit_action(result.action);
}

void ClipEditorWidget::keyPressEvent(QKeyEvent *event)
{
	logic::EditorKeyState state;
	state.has_clip = m_duration_ms > 0;
	state.shift = event->modifiers() & Qt::ShiftModifier;
	state.ctrl = event->modifiers() & Qt::ControlModifier;
	state.playing = m_native_player->is_playing();
	state.exporting = m_export_running;

	const logic::EditorKeyResult result = logic::resolve_editor_key(to_editor_key(event->key()), state);
	if (!result.handled) {
		QWidget::keyPressEvent(event);
		return;
	}
	perform_key_action(result);
	event->accept();
}

} // namespace playtape::frontend
