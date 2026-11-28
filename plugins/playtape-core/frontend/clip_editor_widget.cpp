#include "clip_editor_widget.hpp"
#include "clip_timeline_widget.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "playtape/logic/export_estimate.hpp"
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
#include <QFileInfo>
#include <QDir>
#include <QMessageBox>
#include <QProcess>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <algorithm>

namespace playtape::frontend {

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
	setStyleSheet("background-color: #0c0e12; color: #ffffff;");

	auto *main_layout = new QVBoxLayout(this);
	main_layout->setContentsMargins(16, 12, 16, 14);
	main_layout->setSpacing(10);

	// 1. Top Header Bar
	auto *header_bar = new QHBoxLayout();
	header_bar->setContentsMargins(0, 0, 0, 0);
	header_bar->setSpacing(12);

	m_back_btn = new QPushButton(tr_text("PlayTape.Editor.BackToLibrary", "← Wróć do biblioteki"), this);
	m_back_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_back_btn->setStyleSheet(
		"background-color: #1a1e27; border: 1px solid #2d3546; border-radius: 6px; padding: 6px 14px; font-weight: 600; font-size: 13px; color: #cbd5e1;");
	connect(m_back_btn, &QPushButton::clicked, [this]() {
		unload_clip();
		emit back_to_library_requested();
	});
	header_bar->addWidget(m_back_btn);

	m_title_label = new QLabel(tr_text("PlayTape.Editor.TitleDefault", "Edytor Klipu"), this);
	m_title_label->setStyleSheet("font-size: 16px; font-weight: 700; color: #ffffff;");
	header_bar->addWidget(m_title_label);

	m_meta_badge = new QLabel(this);
	m_meta_badge->setStyleSheet(
		"background-color: #161a22; border: 1px solid #283142; border-radius: 12px; padding: 3px 12px; color: #94a3b8; font-size: 12px; font-weight: 600;");
	m_meta_badge->setText("1080p60 • MP4");
	header_bar->addWidget(m_meta_badge);

	header_bar->addStretch(1);
	main_layout->addLayout(header_bar);

	// 2. Video Player Area (Native FFmpeg Video Player - AV1 & H.264 supported)
	m_native_player = new NativeVideoPlayer(this);
	m_native_player->setStyleSheet("background-color: #000000; border: 1px solid #1e2430; border-radius: 8px;");
	m_native_player->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	m_native_player->setMinimumHeight(280);

	connect(m_native_player, &NativeVideoPlayer::position_changed, this, &ClipEditorWidget::on_player_position_changed);
	connect(m_native_player, &NativeVideoPlayer::duration_changed, this, &ClipEditorWidget::on_player_duration_changed);
	connect(m_native_player, &NativeVideoPlayer::playback_state_changed, this, &ClipEditorWidget::on_player_playback_state_changed);
	connect(m_native_player, &NativeVideoPlayer::error_occurred, this, &ClipEditorWidget::on_player_error_occurred);

	main_layout->addWidget(m_native_player, 1);

	// 3. Playback Controls Bar
	auto *controls_card = new QWidget(this);
	// UX-16: scoped, so the rule does not cascade onto child labels/buttons
	controls_card->setObjectName("PlayTapeScoped_controls_card");
	controls_card->setStyleSheet("#PlayTapeScoped_controls_card { background-color: #13161c; border: 1px solid #232834; border-radius: 8px; padding: 4px; }");
	auto *controls_layout = new QHBoxLayout(controls_card);
	controls_layout->setContentsMargins(10, 4, 10, 4);
	controls_layout->setSpacing(10);

	m_jump_in_btn = new QPushButton("[<", controls_card);
	m_jump_in_btn->setToolTip(tr_text("PlayTape.Editor.JumpInTip", "Skocz do punktu początkowego (IN)"));
	m_jump_in_btn->setFixedSize(36, 32);
	m_jump_in_btn->setStyleSheet("padding: 0px; background-color: #1c212c; border: 1px solid #2e3748; border-radius: 5px; color: #cbd5e1; font-weight: 700;");
	connect(m_jump_in_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_jump_to_in);
	controls_layout->addWidget(m_jump_in_btn);

	m_seek_back_btn = new QPushButton("-5s", controls_card);
	m_seek_back_btn->setToolTip(tr_text("PlayTape.Editor.Back5Tip", "Przewiń o 5 sekund wstecz (Shift+Strzałka w lewo)"));
	m_seek_back_btn->setFixedSize(38, 32);
	m_seek_back_btn->setStyleSheet("padding: 0px; background-color: #1c212c; border: 1px solid #2e3748; border-radius: 5px; color: #cbd5e1; font-size: 11px;");
	connect(m_seek_back_btn, &QPushButton::clicked, [this]() { on_seek_step(-5000); });
	controls_layout->addWidget(m_seek_back_btn);

	m_play_pause_btn = new QPushButton(controls_card);
	m_play_pause_btn->setIcon(IconHelper::play_icon(14, QColor("#FFFFFF")));
	m_play_pause_btn->setToolTip(tr_text("PlayTape.Editor.PlayPauseTip", "Odtwórz / Wstrzymaj (Spacja)"));
	m_play_pause_btn->setFixedSize(44, 32);
	m_play_pause_btn->setStyleSheet("padding: 0px; background-color: #8178FF; border: none; border-radius: 6px;");
	connect(m_play_pause_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_play_pause_clicked);
	controls_layout->addWidget(m_play_pause_btn);

	m_stop_btn = new QPushButton(controls_card);
	m_stop_btn->setIcon(IconHelper::stop_icon(12, QColor("#cbd5e1")));
	m_stop_btn->setToolTip(tr_text("PlayTape.Editor.StopTip", "Zatrzymaj"));
	m_stop_btn->setFixedSize(36, 32);
	m_stop_btn->setStyleSheet("padding: 0px; background-color: #1c212c; border: 1px solid #2e3748; border-radius: 5px;");
	connect(m_stop_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_stop_clicked);
	controls_layout->addWidget(m_stop_btn);

	m_seek_fwd_btn = new QPushButton("+5s", controls_card);
	m_seek_fwd_btn->setToolTip(tr_text("PlayTape.Editor.Fwd5Tip", "Przewiń o 5 sekund w przód (Shift+Strzałka w prawo)"));
	m_seek_fwd_btn->setFixedSize(38, 32);
	m_seek_fwd_btn->setStyleSheet("padding: 0px; background-color: #1c212c; border: 1px solid #2e3748; border-radius: 5px; color: #cbd5e1; font-size: 11px;");
	connect(m_seek_fwd_btn, &QPushButton::clicked, [this]() { on_seek_step(5000); });
	controls_layout->addWidget(m_seek_fwd_btn);

	m_jump_out_btn = new QPushButton(">]", controls_card);
	m_jump_out_btn->setToolTip(tr_text("PlayTape.Editor.JumpOutTip", "Skocz do punktu końcowego (OUT)"));
	m_jump_out_btn->setFixedSize(36, 32);
	m_jump_out_btn->setStyleSheet("padding: 0px; background-color: #1c212c; border: 1px solid #2e3748; border-radius: 5px; color: #cbd5e1; font-weight: 700;");
	connect(m_jump_out_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_jump_to_out);
	controls_layout->addWidget(m_jump_out_btn);

	m_time_label = new QLabel("00:00:00.000 / 00:00:00.000", controls_card);
	m_time_label->setStyleSheet("font-family: Consolas, monospace; font-size: 12px; font-weight: 600; color: #38bdf8; padding: 0 8px;");
	controls_layout->addWidget(m_time_label);

	controls_layout->addStretch(1);

	// Volume Controls
	m_mute_btn = new QPushButton(controls_card);
	m_mute_btn->setIcon(IconHelper::audio_icon(14, QColor("#cbd5e1")));
	m_mute_btn->setToolTip(tr_text("PlayTape.Editor.MuteTip", "Wycisz"));
	m_mute_btn->setFixedSize(32, 32);
	m_mute_btn->setStyleSheet("padding: 0px; background-color: #1c212c; border: 1px solid #2e3748; border-radius: 5px;");
	connect(m_mute_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_mute_toggled);
	controls_layout->addWidget(m_mute_btn);

	m_volume_slider = new QSlider(Qt::Horizontal, controls_card);
	m_volume_slider->setRange(0, 100);
	m_volume_slider->setValue(80);
	m_volume_slider->setFixedWidth(100);
	m_volume_slider->setStyleSheet(
		"QSlider::groove:horizontal { height: 4px; background: #232834; border-radius: 2px; }"
		"QSlider::sub-page:horizontal { background: #8178FF; border-radius: 2px; }"
		"QSlider::handle:horizontal { width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; background: #ffffff; }");
	connect(m_volume_slider, &QSlider::valueChanged, this, &ClipEditorWidget::on_volume_changed);
	controls_layout->addWidget(m_volume_slider);

	main_layout->addWidget(controls_card);

	// 4. Timeline Widget
	m_timeline = new ClipTimelineWidget(this);
	connect(m_timeline, &ClipTimelineWidget::position_changed, this, &ClipEditorWidget::on_timeline_position_changed);
	connect(m_timeline, &ClipTimelineWidget::range_changed, this, &ClipEditorWidget::on_timeline_range_changed);
	connect(m_timeline, &ClipTimelineWidget::seek_requested, this, &ClipEditorWidget::on_timeline_seek_requested);
	main_layout->addWidget(m_timeline);

	// 5. Trim Action Bar & Range Badge
	auto *trim_row = new QHBoxLayout();
	trim_row->setContentsMargins(4, 0, 4, 0);
	trim_row->setSpacing(10);

	m_mark_in_btn = new QPushButton(tr_text("PlayTape.Editor.SetIn", "Ustaw początek [IN] (I)"), this);
	m_mark_in_btn->setStyleSheet("background-color: #14532d; border: 1px solid #16a34a; border-radius: 6px; padding: 5px 12px; color: #4ade80; font-weight: 600; font-size: 12px;");
	connect(m_mark_in_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_mark_in_clicked);
	trim_row->addWidget(m_mark_in_btn);

	m_mark_out_btn = new QPushButton(tr_text("PlayTape.Editor.SetOut", "Ustaw koniec [OUT] (O)"), this);
	m_mark_out_btn->setStyleSheet("background-color: #4c0519; border: 1px solid #e11d48; border-radius: 6px; padding: 5px 12px; color: #fb7185; font-weight: 600; font-size: 12px;");
	connect(m_mark_out_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_mark_out_clicked);
	trim_row->addWidget(m_mark_out_btn);

	m_reset_range_btn = new QPushButton(tr_text("PlayTape.Editor.FullRange", "Pełny zakres"), this);
	m_reset_range_btn->setStyleSheet("background-color: #1a1e27; border: 1px solid #2d3546; border-radius: 6px; padding: 5px 12px; color: #cbd5e1; font-size: 12px;");
	connect(m_reset_range_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_reset_range_clicked);
	trim_row->addWidget(m_reset_range_btn);

	m_range_label = new QLabel(this);
	m_range_label->setStyleSheet("font-family: Consolas, monospace; font-size: 12px; color: #cbd5e1; background-color: #161a22; border: 1px solid #252c3c; border-radius: 6px; padding: 4px 10px;");
	trim_row->addWidget(m_range_label);

	trim_row->addStretch(1);
	main_layout->addLayout(trim_row);

	// 6. Export Options Panel
	auto *export_card = new QWidget(this);
	// UX-16: scoped, so the rule does not cascade onto child labels/buttons
	export_card->setObjectName("PlayTapeScoped_export_card");
	export_card->setStyleSheet("#PlayTapeScoped_export_card { background-color: #13161c; border: 1px solid #232834; border-radius: 8px; padding: 6px 10px; }");
	auto *export_layout = new QHBoxLayout(export_card);
	export_layout->setContentsMargins(10, 6, 10, 6);
	export_layout->setSpacing(12);

	auto *preset_lbl = new QLabel(tr_text("PlayTape.Editor.ExportMode", "Tryb eksportu:"), export_card);
	preset_lbl->setStyleSheet("font-weight: 600; font-size: 12px; color: #cbd5e1;");
	export_layout->addWidget(preset_lbl);

	m_export_preset_combo = new QComboBox(export_card);
	m_export_preset_combo->setMinimumWidth(260);
	m_export_preset_combo->addItem(tr_text("PlayTape.Editor.PresetCopy", "Błyskawiczny (Stream Copy) — Bez ponownego kodowania, ~1s"), 0);
	m_export_preset_combo->addItem(tr_text("PlayTape.Editor.PresetH264Full", "Zgodny MP4 (H.264) — Dokładne klatki, wysoka zgodność"), 1);
	m_export_preset_combo->addItem(tr_text("PlayTape.Editor.PresetAV1Full", "Wysoka jakość (AV1) — Dokładne klatki, mały rozmiar pliku"), 2);
	// L-06: size-limited presets for sharing.
	m_export_preset_combo->addItem(tr_text("PlayTape.Editor.PresetDiscord", "Discord (do 10 MB)"), 3);
	m_export_preset_combo->addItem(tr_text("PlayTape.Editor.PresetDiscordNitro", "Discord Nitro / WhatsApp (do 50 MB)"), 4);
	export_layout->addWidget(m_export_preset_combo);

	auto *audio_lbl = new QLabel(tr_text("PlayTape.Editor.AudioLabel", "Dźwięk:"), export_card);
	audio_lbl->setStyleSheet("font-weight: 600; font-size: 12px; color: #cbd5e1;");
	export_layout->addWidget(audio_lbl);

	m_audio_track_combo = new QComboBox(export_card);
	m_audio_track_combo->setMinimumWidth(200);
	m_audio_track_combo->addItem(tr_text("PlayTape.Editor.AudioMasterMix", "Domyślny miks stereo (Master Mix)"), 0);
	m_audio_track_combo->addItem(tr_text("PlayTape.Editor.AudioAllTracks", "Wszystkie ścieżki (Multi-track)"), 1);
	export_layout->addWidget(m_audio_track_combo);

	m_export_btn = new QPushButton(tr_text("PlayTape.Editor.ExportBtn", "Eksportuj klip (Ctrl+E)"), export_card);
	m_export_btn->setStyleSheet("background-color: #8178FF; color: #FFFFFF; font-weight: 700; font-size: 13px; border: none; border-radius: 6px; padding: 6px 18px;");
	connect(m_export_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_export_clicked);
	export_layout->addWidget(m_export_btn);

	// Progress UI (initially hidden)
	m_export_status_lbl = new QLabel(export_card);
	m_export_status_lbl->setStyleSheet("color: #8178FF; font-weight: 600; font-size: 12px;");
	m_export_status_lbl->setVisible(false);
	export_layout->addWidget(m_export_status_lbl);

	m_export_progress = new QProgressBar(export_card);
	m_export_progress->setRange(0, 100);
	m_export_progress->setValue(0);
	m_export_progress->setFixedWidth(160);
	m_export_progress->setFixedHeight(16);
	m_export_progress->setStyleSheet(
		"QProgressBar { background-color: #1e2430; border: 1px solid #2d3546; border-radius: 4px; text-align: center; font-size: 10px; color: #ffffff; }"
		"QProgressBar::chunk { background-color: #8178FF; border-radius: 3px; }");
	m_export_progress->setVisible(false);
	export_layout->addWidget(m_export_progress);

	m_export_cancel_btn = new QPushButton(tr_text("PlayTape.Editor.CancelBtn", "Anuluj"), export_card);
	m_export_cancel_btn->setStyleSheet("background-color: #be123c; color: #ffffff; font-weight: 600; font-size: 11px; border: none; border-radius: 4px; padding: 4px 10px;");
	m_export_cancel_btn->setVisible(false);
	connect(m_export_cancel_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_cancel_export_clicked);
	export_layout->addWidget(m_export_cancel_btn);

	export_layout->addStretch(1);
	main_layout->addWidget(export_card);

	// ED-01: shortcut legend, and buttons never take keyboard focus so Space/I/O/J/K/L keep working
	// after a click (a focused QPushButton would swallow Space).
	auto *keys_hint = new QLabel(tr_text("PlayTape.Editor.KeysHint",
					     "Spacja: odtwórz/pauza • J / K / L: −5 s / pauza / odtwórz • ← →: 1 s (Shift: 5 s) • "
					     ", .: klatka • I / O: początek / koniec • Home / End: skocz • Ctrl+E: eksport • Ctrl+kółko: zoom osi"),
				     this);
	keys_hint->setStyleSheet("color: #6B778C; font-size: 11px; padding: 2px 4px;");
	keys_hint->setWordWrap(true);
	main_layout->addWidget(keys_hint);
	for (auto *btn : findChildren<QPushButton *>()) {
		btn->setFocusPolicy(Qt::NoFocus);
	}

	// Connect Export Service
	connect(&core::ClipExportService::instance(), &core::ClipExportService::export_progress,
		this, &ClipEditorWidget::on_export_progress);
	connect(&core::ClipExportService::instance(), &core::ClipExportService::export_completed,
		this, &ClipEditorWidget::on_export_completed);
}

void ClipEditorWidget::set_export_preset_index(int idx)
{
	if (m_export_preset_combo && idx >= 0 && idx < m_export_preset_combo->count()) {
		m_export_preset_combo->setCurrentIndex(idx);
	}
}

void ClipEditorWidget::set_trim_range_for_demo(qint64 in_ms, qint64 out_ms)
{
	m_in_ms = std::clamp<qint64>(in_ms, 0, m_duration_ms > 0 ? m_duration_ms : 60000);
	m_out_ms = std::clamp<qint64>(out_ms, m_in_ms + 200, m_duration_ms > 0 ? m_duration_ms : 60000);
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
	m_title_label->setText(fi.fileName());

	probe_media_info(file_path);

	bool loaded = m_native_player->load(file_path);
	m_native_player->set_volume(static_cast<float>(m_volume_slider->value()) / 100.0f);

	if (loaded) {
		qint64 dur = m_native_player->duration();
		if (dur > 0) m_duration_ms = dur;
	}

	// Load filmstrip in timeline
	qint64 dur = m_duration_ms > 0 ? m_duration_ms : 60000;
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

	update_time_display();
	update_range_display();
}

void ClipEditorWidget::unload_clip()
{
	if (core::ClipExportService::instance().is_exporting()) {
		core::ClipExportService::instance().cancel_export();
	}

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
	m_export_progress->setVisible(false);
	m_export_status_lbl->setVisible(false);
	m_export_cancel_btn->setVisible(false);
	m_export_btn->setEnabled(true);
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
	qint64 current_pos = m_native_player->position();
	m_in_ms = std::clamp<qint64>(current_pos, 0, m_out_ms - 200);
	m_timeline->set_in_point(m_in_ms);
	update_range_display();
}

void ClipEditorWidget::on_mark_out_clicked()
{
	qint64 current_pos = m_native_player->position();
	m_out_ms = std::clamp<qint64>(current_pos, m_in_ms + 200, m_duration_ms);
	m_timeline->set_out_point(m_out_ms);
	update_range_display();
}

void ClipEditorWidget::on_reset_range_clicked()
{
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
		update_time_display();
		update_range_display();
	}
}

void ClipEditorWidget::on_player_playback_state_changed(bool playing)
{
	if (playing) {
		m_play_pause_btn->setIcon(IconHelper::pause_icon(14, QColor("#081318")));
		m_play_pause_btn->setToolTip(tr_text("PlayTape.Editor.PauseTip", "Wstrzymaj (Spacja)"));
	} else {
		m_play_pause_btn->setIcon(IconHelper::play_icon(14, QColor("#081318")));
		m_play_pause_btn->setToolTip(tr_text("PlayTape.Editor.PlayTip", "Odtwórz (Spacja)"));
	}
}

void ClipEditorWidget::on_player_error_occurred(const QString &err)
{
	Logger::error(QString("ClipEditor NativePlayer error: %1").arg(err).toStdString());
	m_meta_badge->setText(tr_text("PlayTape.Editor.PlaybackError", "Błąd odtwarzania"));
	m_meta_badge->setStyleSheet("background-color: #451a1a; color: #f87171; border: 1px solid #ef4444;");
}

void ClipEditorWidget::update_time_display()
{
	qint64 pos = m_native_player ? m_native_player->position() : 0;
	QString pos_str = core::ClipExportService::format_time_hms_ms(pos);
	QString dur_str = core::ClipExportService::format_time_hms_ms(m_duration_ms);
	m_time_label->setText(QString("%1 / %2").arg(pos_str, dur_str));
}

void ClipEditorWidget::update_range_display()
{
	qint64 range_ms = m_out_ms - m_in_ms;
	QString in_str = core::ClipExportService::format_time_hms_ms(m_in_ms);
	QString out_str = core::ClipExportService::format_time_hms_ms(m_out_ms);
	QString len_str = core::ClipExportService::format_time_hms_ms(range_ms);

	QString text = tr_text("PlayTape.Editor.RangeLine", "%1 → %2  •  długość %3")
			       .arg(in_str)
			       .arg(out_str)
			       .arg(len_str);
	// ED-01b: live size estimate of the exported clip (proportional to the range).
	const QFileInfo fi(m_clip_path);
	const uint64_t est = logic::estimate_trimmed_bytes(fi.exists() ? static_cast<uint64_t>(fi.size()) : 0,
							   m_duration_ms, m_in_ms, m_out_ms);
	if (est > 0) {
		text += "  •  " + tr_text("PlayTape.Editor.SizeEstimate", "rozmiar ok. %1")
					  .arg(QString::fromStdString(logic::format_size_short(est)));
	}
	m_range_label->setText(text);
}

void ClipEditorWidget::on_export_clicked()
{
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

	m_export_btn->setEnabled(false);
	m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportingZero", "Eksportowanie... 0%"));
	m_export_status_lbl->setVisible(true);
	m_export_progress->setValue(0);
	m_export_progress->setVisible(true);
	m_export_cancel_btn->setVisible(true);

	bool started = core::ClipExportService::instance().start_export(opts);
	if (!started) {
		m_export_btn->setEnabled(true);
		m_export_status_lbl->setVisible(false);
		m_export_progress->setVisible(false);
		m_export_cancel_btn->setVisible(false);
	}
}

void ClipEditorWidget::on_cancel_export_clicked()
{
	core::ClipExportService::instance().cancel_export();
}

void ClipEditorWidget::on_export_progress(int percent, qint64 processed_ms, qint64 total_ms)
{
	m_export_progress->setValue(percent);
	m_export_status_lbl->setText(QString(tr_text("PlayTape.Editor.ExportingPct", "Eksportowanie... %1%")).arg(percent));
}

void ClipEditorWidget::on_export_completed(bool success, const QString &output_path, const QString &error_message)
{
	m_export_progress->setVisible(false);
	m_export_cancel_btn->setVisible(false);
	m_export_btn->setEnabled(true);

	if (success) {
		m_export_status_lbl->setText(tr_text("PlayTape.Editor.Saved", "Zapisano pomyślnie!"));
		m_export_status_lbl->setStyleSheet("color: #4ade80; font-weight: 700; font-size: 12px;");

		emit clip_exported(output_path);

		// L-06: one click to put the file on the clipboard (Ctrl+V in Discord uploads it).
		QMessageBox box(QMessageBox::Information, tr_text("PlayTape.Editor.ExportDoneTitle", "Eksport zakończony"),
				tr_text("PlayTape.Editor.ExportDoneText", "Klip został pomyślnie zapisany:\n\n%1").arg(output_path), QMessageBox::Ok, this);
		QPushButton *copy_btn =
			box.addButton(tr_text("PlayTape.Editor.CopyExported", "Kopiuj plik (wklej w Discordzie)"),
				      QMessageBox::ActionRole);
		box.exec();
		if (box.clickedButton() == copy_btn) {
			auto *mime = new QMimeData();
			mime->setUrls({QUrl::fromLocalFile(output_path)});
			QGuiApplication::clipboard()->setMimeData(mime);
		}
	} else {
		m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportErrorTitle", "Błąd eksportu"));
		m_export_status_lbl->setStyleSheet("color: #f43f5e; font-weight: 700; font-size: 12px;");

		if (!error_message.isEmpty()) {
			QMessageBox::warning(this, tr_text("PlayTape.Editor.ExportErrorTitle", "Błąd eksportu"), error_message);
		}
	}
}

void ClipEditorWidget::keyPressEvent(QKeyEvent *event)
{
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
		if (core::ClipExportService::instance().is_exporting()) {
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
