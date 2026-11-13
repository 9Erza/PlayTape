#include "clip_export_service.hpp"
#include "logger.hpp"
#include "encoder_manager.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QDateTime>
#include <QUuid>
#include <QRegularExpression>
#include <QStandardPaths>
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

QString ClipExportService::find_ffmpeg_executable()
{
	QString c0 = QCoreApplication::applicationDirPath() + "/ffmpeg.exe";
	if (QFileInfo::exists(c0)) return QFileInfo(c0).canonicalFilePath();

	QString c1 = QCoreApplication::applicationDirPath() + "/../../.deps/obs-deps-2026-10-23-x64/bin/ffmpeg.exe";
	if (QFileInfo::exists(c1)) return QFileInfo(c1).canonicalFilePath();

	QString c2 = QDir::currentPath() + "/bin/64bit/ffmpeg.exe";
	if (QFileInfo::exists(c2)) return QFileInfo(c2).canonicalFilePath();

	QString c3 = QDir::currentPath() + "/.deps/obs-deps-2026-10-23-x64/bin/ffmpeg.exe";
	if (QFileInfo::exists(c3)) return QFileInfo(c3).canonicalFilePath();

	QString c4 = "C:/1_eryk_prywatne/Projekty/PlayTape-OBS/.deps/obs-deps-2026-10-23-x64/bin/ffmpeg.exe";
	if (QFileInfo::exists(c4)) return QFileInfo(c4).canonicalFilePath();

	QString c5 = QStandardPaths::findExecutable("ffmpeg");
	if (!c5.isEmpty()) return c5;

	return QString();
}

QString ClipExportService::find_ffprobe_executable()
{
	QString c0 = QCoreApplication::applicationDirPath() + "/ffprobe.exe";
	if (QFileInfo::exists(c0)) return QFileInfo(c0).canonicalFilePath();

	QString c1 = QCoreApplication::applicationDirPath() + "/../../.deps/obs-deps-2026-10-23-x64/bin/ffprobe.exe";
	if (QFileInfo::exists(c1)) return QFileInfo(c1).canonicalFilePath();

	QString c2 = QDir::currentPath() + "/bin/64bit/ffprobe.exe";
	if (QFileInfo::exists(c2)) return QFileInfo(c2).canonicalFilePath();

	QString c3 = QDir::currentPath() + "/.deps/obs-deps-2026-10-23-x64/bin/ffprobe.exe";
	if (QFileInfo::exists(c3)) return QFileInfo(c3).canonicalFilePath();

	QString c4 = "C:/1_eryk_prywatne/Projekty/PlayTape-OBS/.deps/obs-deps-2026-10-23-x64/bin/ffprobe.exe";
	if (QFileInfo::exists(c4)) return QFileInfo(c4).canonicalFilePath();

	QString c5 = QStandardPaths::findExecutable("ffprobe");
	if (!c5.isEmpty()) return c5;

	return QString();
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

bool ClipExportService::start_export(const ClipExportOptions &options)
{
	if (m_exporting) {
		Logger::warning("Clip export already in progress; cancelling previous job.");
		cancel_export();
	}

	if (!QFileInfo::exists(options.source_path)) {
		Logger::error("Source video does not exist: " + options.source_path.toStdString());
		emit export_completed(false, "", tr("Source file does not exist."));
		return false;
	}

	if (options.out_point_ms <= options.in_point_ms) {
		Logger::error("Invalid trim range: OUT must be greater than IN.");
		emit export_completed(false, "", tr("Invalid trim range."));
		return false;
	}

	QString ffmpeg_bin = find_ffmpeg_executable();
	if (ffmpeg_bin.isEmpty()) {
		Logger::error("FFmpeg executable not found.");
		emit export_completed(false, "", tr("FFmpeg executable not found."));
		return false;
	}

	m_current_options = options;
	if (m_current_options.destination_path.isEmpty()) {
		m_current_options.destination_path = generate_destination_path(options.source_path);
	}
	m_current_final_path = m_current_options.destination_path;
	m_current_temp_path = generate_temp_path(m_current_final_path);
	m_total_duration_ms = m_current_options.out_point_ms - m_current_options.in_point_ms;

	QString encoder = m_current_options.custom_video_encoder;
	if (encoder.isEmpty()) {
		encoder = detect_best_video_encoder(m_current_options.mode);
	}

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
		Logger::error("Failed to start FFmpeg process.");
		cleanup_temp_file();
		m_exporting = false;
		emit export_completed(false, "", tr("Failed to start FFmpeg process."));
		return false;
	}

	return true;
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
	emit export_completed(false, "", tr("Export cancelled by user."));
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
	m_exporting = false;
	if (m_ffmpeg_process) {
		m_ffmpeg_process->deleteLater();
		m_ffmpeg_process = nullptr;
	}

	if (exit_status == QProcess::NormalExit && exit_code == 0 && QFile::exists(m_current_temp_path)) {
		QFileInfo temp_info(m_current_temp_path);
		if (temp_info.size() > 0) {
			// Atomic rename
			if (QFile::exists(m_current_final_path)) {
				QFile::remove(m_current_final_path);
			}
			bool ok = QFile::rename(m_current_temp_path, m_current_final_path);
			if (ok) {
				m_current_temp_path.clear();
				emit export_progress(100, m_total_duration_ms, m_total_duration_ms);
				emit export_completed(true, m_current_final_path, "");
				Logger::info("Clip export finished successfully: " + m_current_final_path.toStdString());
				return;
			}
		}
	}

	cleanup_temp_file();
	Logger::error(QString("Clip export failed. Exit code: %1").arg(exit_code).toStdString());
	emit export_completed(false, "", tr("Export failed or produced empty file."));
}

void ClipExportService::on_process_error(QProcess::ProcessError error)
{
	if (!m_exporting) return;

	m_exporting = false;
	cleanup_temp_file();
	if (m_ffmpeg_process) {
		m_ffmpeg_process->deleteLater();
		m_ffmpeg_process = nullptr;
	}

	Logger::error(QString("FFmpeg process error: %1").arg(static_cast<int>(error)).toStdString());
	emit export_completed(false, "", tr("FFmpeg process error occurred."));
}

} // namespace playtape::core
