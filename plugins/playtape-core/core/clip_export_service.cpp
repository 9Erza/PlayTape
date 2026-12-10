#include "clip_export_service.hpp"
#include "logger.hpp"
#include "encoder_manager.hpp"
#include "core_text.hpp"

#include <obs-module.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QUuid>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStorageInfo>
#include <algorithm>

namespace playtape::core {

ClipExportService &ClipExportService::instance()
{
	static ClipExportService s_instance;
	return s_instance;
}

ClipExportService::ClipExportService(QObject *parent)
	: QObject(parent)
{
}

ClipExportService::~ClipExportService()
{
	cancel_export();
}

QString ClipExportService::format_time_hms_ms(qint64 ms)
{
	if (ms < 0) {
		ms = 0;
	}

	qint64 total_sec = ms / 1000;
	qint64 rem_ms = ms % 1000;
	qint64 hours = total_sec / 3600;
	qint64 rem_sec = total_sec % 3600;
	qint64 minutes = rem_sec / 60;
	qint64 seconds = rem_sec % 60;

	return QString("%1:%2:%3.%4")
		.arg(hours, 2, 10, QChar('0'))
		.arg(minutes, 2, 10, QChar('0'))
		.arg(seconds, 2, 10, QChar('0'))
		.arg(rem_ms, 3, 10, QChar('0'));
}

qint64 ClipExportService::parse_time_hms_ms(const QString &str)
{
	QString trimmed = str.trimmed();
	if (trimmed.isEmpty()) {
		return 0;
	}

	// Supported formats: HH:MM:SS.mmm or MM:SS.mmm or SS.mmm
	QStringList parts = trimmed.split(':');
	double hours = 0.0;
	double minutes = 0.0;
	double seconds = 0.0;

	if (parts.size() == 3) {
		hours = parts[0].toDouble();
		minutes = parts[1].toDouble();
		seconds = parts[2].toDouble();
	} else if (parts.size() == 2) {
		minutes = parts[0].toDouble();
		seconds = parts[1].toDouble();
	} else if (parts.size() == 1) {
		seconds = parts[0].toDouble();
	}

	double total_sec = (hours * 3600.0) + (minutes * 60.0) + seconds;
	return static_cast<qint64>(total_sec * 1000.0);
}

QString ClipExportService::generate_destination_path(const QString &source_path, const QString &target_dir)
{
	QFileInfo src_info(source_path);
	QString dir_path = target_dir.isEmpty() ? src_info.absolutePath() : target_dir;
	QDir dir(dir_path);

	QString base_stem = src_info.completeBaseName();
	QString time_str = QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss");
	QString candidate = dir.filePath(QString("%1_clip_%2.mp4").arg(base_stem, time_str));

	int counter = 1;
	while (QFile::exists(candidate)) {
		candidate = dir.filePath(QString("%1_clip_%2_%3.mp4").arg(base_stem, time_str).arg(counter++));
	}

	return candidate;
}

QString ClipExportService::generate_temp_path(const QString &dest_path)
{
	QFileInfo info(dest_path);
	QDir dir = info.absoluteDir();
	QString id = QUuid::createUuid().toString(QUuid::Id128);
	return dir.filePath(QString(".tmp_export_%1.mp4").arg(id));
}

namespace {

// L-07: packaged builds ship ffmpeg.exe/ffprobe.exe next to PlayTape.exe. Dev builds find them in
// .deps/obs-deps-*-x64/bin by walking up from the executable (no hardcoded developer paths).
QString find_bundled_tool(const QString &exe_name)
{
	const QString app_dir = QCoreApplication::applicationDirPath();
	const QString next_to_app = app_dir + "/" + exe_name;
	if (QFileInfo::exists(next_to_app)) {
		return QFileInfo(next_to_app).canonicalFilePath();
	}

	QDir dir(app_dir);
	for (int depth = 0; depth < 8; ++depth) {
		QDir deps(dir.filePath(".deps"));
		if (deps.exists()) {
			const QStringList candidates =
				deps.entryList(QStringList() << "obs-deps-*-x64", QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
			for (const QString &sub : candidates) {
				const QString tool = deps.filePath(sub + "/bin/" + exe_name);
				if (QFileInfo::exists(tool)) {
					return QFileInfo(tool).canonicalFilePath();
				}
			}
		}
		if (!dir.cdUp()) {
			break;
		}
	}

	QString base = exe_name;
	base.chop(4); // ".exe"
	return QStandardPaths::findExecutable(base);
}

} // namespace

QString ClipExportService::find_ffmpeg_executable()
{
	static QString cached; // empty results are not cached (QCoreApplication may not exist yet)
	if (cached.isEmpty()) {
		cached = find_bundled_tool("ffmpeg.exe");
	}
	return cached;
}

QString ClipExportService::find_ffprobe_executable()
{
	static QString cached; // empty results are not cached (QCoreApplication may not exist yet)
	if (cached.isEmpty()) {
		cached = find_bundled_tool("ffprobe.exe");
	}
	return cached;
}

QString ClipExportService::detect_best_video_encoder(ClipExportMode mode)
{
	if (mode == ClipExportMode::FastStreamCopy) {
		return "copy";
	}

	const auto &encoders = EncoderManager::instance().available_encoders();
	bool has_amd = false;
	bool has_nvenc = false;
	bool has_qsv = false;

	for (const auto &enc : encoders) {
		if (enc.vendor == GpuVendor::AMD) has_amd = true;
		else if (enc.vendor == GpuVendor::NVIDIA) has_nvenc = true;
		else if (enc.vendor == GpuVendor::Intel) has_qsv = true;
	}

	if (mode == ClipExportMode::PreciseH264) {
		if (has_nvenc) return "h264_nvenc";
		if (has_amd) return "h264_amf";
		if (has_qsv) return "h264_qsv";
		return "libx264";
	}

	if (mode == ClipExportMode::PreciseAV1) {
		if (has_nvenc) return "av1_nvenc";
		if (has_amd) return "av1_amf";
		if (has_qsv) return "av1_qsv";
		return "libsvtav1";
	}

	return "copy";
}

QStringList ClipExportService::build_ffmpeg_args(const ClipExportOptions &options, const QString &temp_path, const QString &encoder)
{
	QStringList args;
	args << "-y";

	QString in_time_str = format_time_hms_ms(options.in_point_ms);
	QString out_time_str = format_time_hms_ms(options.out_point_ms);

	args << "-ss" << in_time_str;
	args << "-to" << out_time_str;
	args << "-i" << options.source_path;

	if (options.mode == ClipExportMode::FastStreamCopy || encoder == "copy") {
		args << "-c" << "copy";
		args << "-avoid_negative_ts" << "make_zero";
	} else {
		args << "-c:v" << encoder;
		if (encoder == "libx264") {
			args << "-preset" << "veryfast";
			args << "-b:v" << QString("%1k").arg(options.video_bitrate_kbps);
			args << "-pix_fmt" << "yuv420p";
		} else if (encoder == "libsvtav1") {
			args << "-preset" << "8";
			args << "-b:v" << QString("%1k").arg(options.video_bitrate_kbps);
			args << "-pix_fmt" << "yuv420p";
		} else {
			// Hardware encoder
			args << "-b:v" << QString("%1k").arg(options.video_bitrate_kbps);
		}

		if (options.cap_bitrate) {
			args << "-maxrate" << QString("%1k").arg(options.video_bitrate_kbps);
			args << "-bufsize" << QString("%1k").arg(options.video_bitrate_kbps);
		}
		if (options.max_height > 0) {
			args << "-vf" << QString("scale=-2:'min(%1,ih)'").arg(options.max_height);
		}

		args << "-c:a" << "aac";
		args << "-b:a" << QString("%1k").arg(options.audio_bitrate_kbps);
	}

	// Stream mapping
	if (options.audio_mode == ClipAudioExportMode::MasterMixOnly) {
		args << "-map" << "0:v:0";
		args << "-map" << "0:a:0";
	} else {
		args << "-map" << "0";
	}

	args << temp_path;
	return args;
}

namespace {

// UX-26: a real write probe catches ACL-protected folders that QFileInfo::isWritable misses.
bool destination_is_writable(const QString &final_path)
{
	const QDir dir = QFileInfo(final_path).absoluteDir();
	if (!dir.exists()) {
		return false;
	}
	const QString probe_path =
		dir.filePath(QString(".tmp_probe_%1").arg(QUuid::createUuid().toString(QUuid::Id128)));
	QFile probe(probe_path);
	if (!probe.open(QIODevice::WriteOnly)) {
		return false;
	}
	const bool wrote = probe.write("x", 1) == 1;
	probe.close();
	probe.remove();
	return wrote;
}

} // namespace

bool ClipExportService::commit_export_file(const QString &temp_path, const QString &final_path,
					   QString *error_message)
{
	const QFileInfo temp_info(temp_path);
	if (!temp_info.exists() || temp_info.size() <= 0) {
		if (error_message) {
			*error_message = tr("The export produced no file.");
		}
		return false;
	}

	// Keep the previous output until the new file is safely in place.
	QString backup;
	if (QFileInfo::exists(final_path)) {
		backup = final_path + ".old_" + QUuid::createUuid().toString(QUuid::Id128);
		if (!QFile::rename(final_path, backup)) {
			if (error_message) {
				*error_message = tr("Could not replace the existing output file.");
			}
			return false;
		}
	}

	if (!QFile::rename(temp_path, final_path)) {
		if (!backup.isEmpty()) {
			QFile::rename(backup, final_path);
		}
		if (error_message) {
			*error_message = tr("Could not finalize the exported file.");
		}
		return false;
	}

	if (!backup.isEmpty()) {
		QFile::remove(backup);
	}
	return true;
}

bool ClipExportService::start_export(const ClipExportOptions &options)
{
	if (m_exporting) {
		Logger::warning("Clip export already in progress; cancelling previous job.");
		cancel_export();
	}

	clear_failed_export();

	ClipExportOptions resolved = options;
	if (resolved.destination_path.isEmpty()) {
		resolved.destination_path = generate_destination_path(options.source_path);
	}
	return start_export_internal(resolved);
}

bool ClipExportService::start_export_internal(const ClipExportOptions &options)
{
	m_last_options = options;
	m_current_options = options;
	m_current_final_path = options.destination_path;
	m_current_temp_path = generate_temp_path(m_current_final_path);
	m_total_duration_ms = m_current_options.out_point_ms - m_current_options.in_point_ms;
	m_stderr_tail.clear();

	if (!QFileInfo::exists(options.source_path)) {
		return fail_export(logic::ExportFailureKind::SourceMissing, tr("Source file does not exist."));
	}

	QFile source_check(options.source_path);
	if (!source_check.open(QIODevice::ReadOnly)) {
		return fail_export(logic::ExportFailureKind::SourceUnreadable, tr("Cannot read the source file."));
	}
	source_check.close();

	if (options.out_point_ms <= options.in_point_ms) {
		return fail_export(logic::ExportFailureKind::InvalidRange, tr("Invalid trim range."));
	}

	QString ffmpeg_bin = find_ffmpeg_executable();
	if (ffmpeg_bin.isEmpty()) {
		return fail_export(logic::ExportFailureKind::FfmpegMissing, tr("FFmpeg executable not found."));
	}

	if (!destination_is_writable(m_current_final_path)) {
		return fail_export(logic::ExportFailureKind::DestinationUnwritable,
				   tr("The destination folder is not writable."));
	}

	const bool stream_copy = options.mode == ClipExportMode::FastStreamCopy;
	const uint64_t required = logic::export_required_bytes(0, 0, options.in_point_ms,
							      options.out_point_ms, options.video_bitrate_kbps,
							      options.audio_bitrate_kbps, stream_copy);
	const QStorageInfo storage(QFileInfo(m_current_final_path).absolutePath());
	if (storage.isValid() && storage.isReady() &&
	    static_cast<uint64_t>(std::max<qint64>(0, storage.bytesAvailable())) < required) {
		return fail_export(logic::ExportFailureKind::DiskFull, tr("Not enough free disk space."));
	}

	QString encoder = m_current_options.custom_video_encoder;
	if (encoder.isEmpty()) {
		encoder = detect_best_video_encoder(m_current_options.mode);
	}

	m_using_hardware_encoder =
		encoder.endsWith("_nvenc") || encoder.endsWith("_amf") || encoder.endsWith("_qsv");
	QStringList args = build_ffmpeg_args(m_current_options, m_current_temp_path, encoder);

	Logger::info(QString("Starting clip export: %1 -> %2 (mode=%3, encoder=%4)")
			     .arg(m_current_options.source_path)
			     .arg(m_current_final_path)
			     .arg(static_cast<int>(m_current_options.mode))
			     .arg(encoder)
			     .toStdString());

	m_ffmpeg_process = new QProcess(this);
	connect(m_ffmpeg_process, &QProcess::readyReadStandardError, this, &ClipExportService::on_process_ready_read_stderr);
	connect(m_ffmpeg_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
		this, &ClipExportService::on_process_finished);
	connect(m_ffmpeg_process, &QProcess::errorOccurred, this, &ClipExportService::on_process_error);

	m_exporting = true;
	emit export_progress(0, 0, m_total_duration_ms);

	m_ffmpeg_process->start(ffmpeg_bin, args);
	if (!m_ffmpeg_process->waitForStarted(3000)) {
		return fail_export(logic::ExportFailureKind::FfmpegMissing,
				   tr("Failed to start FFmpeg process."));
	}

	return true;
}

bool ClipExportService::has_retryable_export() const
{
	return !m_exporting && logic::export_failure_is_retryable(m_last_failure_kind);
}

bool ClipExportService::retry_last_export()
{
	if (!has_retryable_export()) {
		return false;
	}

	ClipExportOptions options = m_last_options;
	if (logic::export_failure_needs_software_fallback(m_last_failure_kind)) {
		options.custom_video_encoder =
			options.mode == ClipExportMode::PreciseAV1 ? "libsvtav1" : "libx264";
	}
	m_last_failure_kind = logic::ExportFailureKind::None;
	m_last_failure_message.clear();
	return start_export_internal(options);
}

void ClipExportService::clear_failed_export()
{
	m_last_failure_kind = logic::ExportFailureKind::None;
	m_last_failure_message.clear();
}

bool ClipExportService::fail_export(logic::ExportFailureKind kind, const QString &message)
{
	m_exporting = false;
	m_last_failure_kind = kind;
	m_last_failure_message = message;
	cleanup_temp_file();
	if (m_ffmpeg_process) {
		m_ffmpeg_process->disconnect(this);
		m_ffmpeg_process->deleteLater();
		m_ffmpeg_process = nullptr;
	}

	Logger::error(QString("Clip export failed (%1): %2")
			      .arg(static_cast<int>(kind))
			      .arg(message)
			      .toStdString());
	emit export_failed(static_cast<int>(kind), message,
			   logic::export_failure_is_retryable(kind));
	emit export_completed(false, "", message);
	return false;
}

void ClipExportService::cancel_export()
{
	if (!m_exporting) {
		return;
	}

	Logger::info("Cancelling clip export process.");
	if (m_ffmpeg_process) {
		m_ffmpeg_process->disconnect(this);
		m_ffmpeg_process->kill();
		m_ffmpeg_process->waitForFinished(1000);
		m_ffmpeg_process->deleteLater();
		m_ffmpeg_process = nullptr;
	}

	cleanup_temp_file();
	m_exporting = false;
	m_last_failure_kind = logic::ExportFailureKind::Cancelled;
	m_last_failure_message = tr("Export cancelled by user.");
	emit export_failed(static_cast<int>(m_last_failure_kind), m_last_failure_message, false);
	emit export_completed(false, "", m_last_failure_message);
}

void ClipExportService::cleanup_temp_file()
{
	if (!m_current_temp_path.isEmpty() && QFile::exists(m_current_temp_path)) {
		QFile::remove(m_current_temp_path);
	}
	m_current_temp_path.clear();
}

void ClipExportService::on_process_ready_read_stderr()
{
	if (!m_ffmpeg_process) return;

	QByteArray data = m_ffmpeg_process->readAllStandardError();
	QString text = QString::fromUtf8(data);
	m_stderr_tail += text;
	if (m_stderr_tail.size() > 8192) {
		m_stderr_tail = m_stderr_tail.right(8192);
	}

	// FFmpeg reports: time=00:00:04.12
	static QRegularExpression time_re(R"(time=([0-9:.]+))");
	auto match = time_re.match(text);
	if (match.hasMatch()) {
		QString time_str = match.captured(1);
		qint64 processed_ms = parse_time_hms_ms(time_str);
		int pct = 0;
		if (m_total_duration_ms > 0) {
			pct = static_cast<int>((processed_ms * 100) / m_total_duration_ms);
			pct = std::clamp(pct, 0, 99);
		}
		emit export_progress(pct, processed_ms, m_total_duration_ms);
	}
}

void ClipExportService::on_process_finished(int exit_code, QProcess::ExitStatus exit_status)
{
	if (m_ffmpeg_process) {
		m_stderr_tail += QString::fromUtf8(m_ffmpeg_process->readAllStandardError());
		m_stderr_tail = m_stderr_tail.right(8192);
		m_ffmpeg_process->deleteLater();
		m_ffmpeg_process = nullptr;
	}
	m_exporting = false;

	if (exit_status == QProcess::NormalExit && exit_code == 0 && QFile::exists(m_current_temp_path)) {
		QFileInfo temp_info(m_current_temp_path);
		if (temp_info.size() > 0) {
			uint64_t over_by = 0;
			const auto size_status = logic::check_export_size(
				static_cast<uint64_t>(temp_info.size()), m_current_options.max_output_bytes, &over_by);
			if (size_status == logic::ExportSizeStatus::TooLarge) {
				const double out_mb = static_cast<double>(temp_info.size()) / 1000000.0;
				const double limit_mb = static_cast<double>(m_current_options.max_output_bytes) / 1000000.0;
				const double over_mb = static_cast<double>(over_by) / 1000000.0;
				QString pattern = QString::fromStdString(core_text(
					"PlayTape.Editor.SizeLimitDetail",
					"Plik wynikowy ma %1 MB, limit to %2 MB (przekroczono o %3 MB). "
					"Skróć klip lub wybierz większy limit."));
				if (pattern.isEmpty()) {
					pattern = QStringLiteral("The exported file exceeds the size limit.");
				}
				fail_export(logic::ExportFailureKind::SizeLimitExceeded,
					    pattern.arg(out_mb, 0, 'f', 1)
						    .arg(limit_mb, 0, 'f', 1)
						    .arg(over_mb, 0, 'f', 1));
				return;
			}
			QString commit_error;
			if (commit_export_file(m_current_temp_path, m_current_final_path, &commit_error)) {
				m_current_temp_path.clear();
				m_last_failure_kind = logic::ExportFailureKind::None;
				m_last_failure_message.clear();
				emit export_progress(100, m_total_duration_ms, m_total_duration_ms);
				emit export_completed(true, m_current_final_path, "");
				Logger::info("Clip export finished successfully: " + m_current_final_path.toStdString());
				return;
			}
			fail_export(logic::ExportFailureKind::DestinationUnwritable,
				    commit_error.isEmpty() ? tr("Could not finalize the exported file.")
							   : commit_error);
			return;
		}
	}

	logic::ExportFailureContext context;
	context.source_exists = QFileInfo::exists(m_current_options.source_path);
	context.range_valid = m_current_options.out_point_ms > m_current_options.in_point_ms;
	context.ffmpeg_available = !find_ffmpeg_executable().isEmpty();
	context.output_empty = !QFileInfo::exists(m_current_temp_path) ||
			       QFileInfo(m_current_temp_path).size() == 0;
	context.stderr_tail = m_stderr_tail.toStdString();
	const auto kind = logic::classify_export_failure(context);
	if (m_using_hardware_encoder && logic::export_failure_needs_software_fallback(kind)) {
		auto fallback = m_current_options;
		fallback.custom_video_encoder = fallback.mode == ClipExportMode::PreciseAV1 ? "libsvtav1" : "libx264";
		cleanup_temp_file();
		Logger::info("Hardware export encoder unavailable; retrying with software encoding.");
		start_export_internal(fallback);
		return;
	}

	QString detail = context.output_empty ? tr("The export produced no file.")
					      : tr("Export failed or produced empty file.");
	if (!m_stderr_tail.isEmpty()) {
		detail += "\n" + m_stderr_tail.right(500);
	}
	fail_export(kind, detail);
}

void ClipExportService::on_process_error(QProcess::ProcessError error)
{
	// finished still arrives after Crashed and has the encoder's diagnostic output.
	if (!m_exporting || error == QProcess::Crashed) return;

	logic::ExportFailureContext context;
	context.source_exists = QFileInfo::exists(m_current_options.source_path);
	context.range_valid = m_current_options.out_point_ms > m_current_options.in_point_ms;
	context.ffmpeg_available = error != QProcess::FailedToStart;
	context.output_empty = !QFileInfo::exists(m_current_temp_path) ||
			       QFileInfo(m_current_temp_path).size() == 0;
	context.stderr_tail = m_stderr_tail.toStdString();

	auto kind = logic::classify_export_failure(context);
	if (error == QProcess::FailedToStart) {
		kind = logic::ExportFailureKind::FfmpegMissing;
	}
	fail_export(kind, tr("FFmpeg process error occurred."));
}

} // namespace playtape::core
