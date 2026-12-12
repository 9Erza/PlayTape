#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QProcess>
#include "playtape/logic/export_recovery.hpp"
#include <functional>
#include <cstdint>
#include <utility>

namespace playtape::core {

enum class ClipExportMode {
	FastStreamCopy = 0, // No re-encoding (-c copy), fastest
	PreciseH264 = 1,    // Frame-accurate re-encode to H.264 (hardware or libx264)
	PreciseAV1 = 2      // Frame-accurate re-encode to AV1 (hardware or libsvtav1)
};

enum class ClipAudioExportMode {
	MasterMixOnly = 0, // Single stereo track (Master Mix / Track 1)
	AllTracks = 1      // Retain all recorded tracks (Game, Mic, System, etc.)
};

struct ClipExportOptions {
	QString source_path;
	QString destination_path; // If empty, auto-generated alongside source
	qint64 in_point_ms = 0;
	qint64 out_point_ms = 0;
	ClipExportMode mode = ClipExportMode::FastStreamCopy;
	ClipAudioExportMode audio_mode = ClipAudioExportMode::MasterMixOnly;
	int video_bitrate_kbps = 12000;
	int audio_bitrate_kbps = 192;
	int max_height = 0;          // L-06: >0 downscales (keeping aspect) when re-encoding
	bool cap_bitrate = false;    // L-06: hard cap (-maxrate/-bufsize) so size-limited presets fit
	uint64_t max_output_bytes = 0; // REL-11: 0 = no limit; checked on the finished temp file
	QString custom_video_encoder; // optional override
	QString custom_ffmpeg;        // optional override; default: the bundled ffmpeg
};

class ClipExportService : public QObject {
	Q_OBJECT

public:
	static ClipExportService &instance();

	explicit ClipExportService(QObject *parent = nullptr);
	~ClipExportService() override;

	// Export lifecycle
	bool start_export(const ClipExportOptions &options);
	void cancel_export();
	bool is_exporting() const { return m_exporting; }

	// UX-26: retry the last failed export with the same destination (no duplicate file).
	bool has_retryable_export() const;
	bool retry_last_export();
	void clear_failed_export();
	logic::ExportFailureKind last_failure_kind() const { return m_last_failure_kind; }

	// Atomic commit: replaces an existing output only after the new file is complete.
	static bool commit_export_file(const QString &temp_path, const QString &final_path,
				       QString *error_message = nullptr);

	// Static utility helpers
	static QString format_time_hms_ms(qint64 ms);
	static qint64 parse_time_hms_ms(const QString &str);
	static QString generate_destination_path(const QString &source_path, const QString &target_dir = QString());
	static QString generate_temp_path(const QString &dest_path);
	static QString find_ffmpeg_executable();
	static QString find_ffprobe_executable();
	static QString detect_best_video_encoder(ClipExportMode mode);
	static QStringList build_ffmpeg_args(const ClipExportOptions &options, const QString &temp_path, const QString &encoder);

signals:
	void export_progress(int percent, qint64 processed_ms, qint64 total_ms);
	void export_completed(bool success, const QString &output_path, const QString &error_message);
	// UX-26: emitted before export_completed; failure_kind is logic::ExportFailureKind.
	void export_failed(int failure_kind, const QString &detail, bool retryable);

private slots:
	void on_process_ready_read_stderr();
	void on_process_finished(int exit_code, QProcess::ExitStatus exit_status);
	void on_process_error(QProcess::ProcessError error);

private:
	bool start_export_internal(const ClipExportOptions &options);
	// None when ffmpeg may be started.
	std::pair<logic::ExportFailureKind, QString> preflight(const ClipExportOptions &options,
							       const QString &ffmpeg_bin) const;
	bool launch_ffmpeg(const QString &ffmpeg_bin);
	// ffmpeg ended well: check the size limit and put the file in place.
	void publish_output();
	void handle_encode_failure();
	logic::ExportFailureContext failure_context() const;
	bool fail_export(logic::ExportFailureKind kind, const QString &message);
	void cleanup_temp_file();

	bool m_exporting = false;
	bool m_using_hardware_encoder = false;
	ClipExportOptions m_current_options;
	ClipExportOptions m_last_options;
	logic::ExportFailureKind m_last_failure_kind = logic::ExportFailureKind::None;
	QString m_last_failure_message;
	QString m_current_temp_path;
	QString m_current_final_path;
	QString m_stderr_tail;
	qint64 m_total_duration_ms = 0;
	QProcess *m_ffmpeg_process = nullptr;
};

} // namespace playtape::core
