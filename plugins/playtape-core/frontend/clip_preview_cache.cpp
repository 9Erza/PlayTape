#include "frontend/clip_preview_cache.hpp"

#include "core/clip_export_service.hpp"
#include "core/clip_index_manager.hpp"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QSaveFile>

#include <algorithm>
#include <cmath>
#include <utility>

namespace playtape::frontend {

QString clip_preview_path(const QString &source)
{
	const QFileInfo file(source);
	if (!file.isFile()) {
		return {};
	}
	const QByteArray fingerprint = file.absoluteFilePath().toUtf8() + '\0' + QByteArray::number(file.size()) +
				       ':' + QByteArray::number(file.lastModified().toMSecsSinceEpoch());
	const QString hash = QString::fromLatin1(QCryptographicHash::hash(fingerprint, QCryptographicHash::Sha256).toHex());
	const QDir dir(QString::fromStdString(core::ClipIndexManager::instance().get_thumbnail_cache_dir()));
	return dir.filePath(QStringLiteral("preview-v1-%1.jpg").arg(hash));
}

ClipPreviewCache::ClipPreviewCache(QObject *parent) : QObject(parent)
{
	delay_.setSingleShot(true);
	delay_.setInterval(150);
	connect(&delay_, &QTimer::timeout, this, &ClipPreviewCache::start_next);
	timeout_.setSingleShot(true);
	timeout_.setInterval(10000);
	connect(&timeout_, &QTimer::timeout, &process_, &QProcess::kill);
	process_.setStandardErrorFile(QProcess::nullDevice());
	connect(&process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
		finish(code == 0 && status == QProcess::NormalExit);
	});
	connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
		if (error == QProcess::FailedToStart) {
			finish(false);
		}
	});
}

ClipPreviewCache::~ClipPreviewCache()
{
	disconnect(&process_, nullptr, this, nullptr);
	cancel();
}

void ClipPreviewCache::prepare(QList<ClipPreviewJob> jobs)
{
	pending_ = std::move(jobs);
	delay_.start();
}

void ClipPreviewCache::cancel()
{
	delay_.stop();
	timeout_.stop();
	pending_.clear();
	attempted_.remove(std::exchange(current_sprite_, QString()));
	if (process_.state() != QProcess::NotRunning) {
		process_.kill();
	}
}

void ClipPreviewCache::start_next()
{
	if (process_.state() != QProcess::NotRunning || pending_.empty()) {
		return;
	}
	const QString ffmpeg = core::ClipExportService::find_ffmpeg_executable();
	if (ffmpeg.isEmpty()) {
		pending_.clear();
		return;
	}
	while (!pending_.empty()) {
		const auto job = pending_.takeFirst();
		if (!std::isfinite(job.duration) || job.duration <= 0 || job.sprite.isEmpty() ||
		    attempted_.contains(job.sprite) || QFileInfo::exists(job.sprite)) {
			continue;
		}
		const double seek = std::clamp(job.duration * 0.4 - 0.5, 0.0, std::max(0.0, job.duration - 1.0));
		const QString filter =
			QStringLiteral("tpad=stop_mode=clone:stop_duration=1,fps=%1,scale=%2:%3:force_original_aspect_ratio=decrease,"
				       "pad=%2:%3:(ow-iw)/2:(oh-ih)/2,setsar=1,tile=%1x1")
				.arg(clip_preview_frames)
				.arg(clip_preview_frame_width)
				.arg(clip_preview_frame_height);
		current_sprite_ = job.sprite;
		attempted_.insert(job.sprite);
		timeout_.start();
		process_.start(ffmpeg, {"-nostdin", "-loglevel", "error", "-threads", "1", "-filter_threads", "1",
					"-ss", QString::number(seek, 'f', 3), "-t", "1", "-i", job.source,
					"-map", "0:v:0", "-an", "-vf", filter, "-frames:v", "1", "-c:v", "mjpeg",
					"-f", "image2pipe", "pipe:1"});
		return;
	}
}

void ClipPreviewCache::finish(bool success)
{
	timeout_.stop();
	const auto data = process_.readAllStandardOutput();
	const auto path = std::exchange(current_sprite_, QString());
	if (success && !path.isEmpty()) {
		const QImage sprite = QImage::fromData(data, "JPEG");
		if (sprite.size() == QSize(clip_preview_frames * clip_preview_frame_width, clip_preview_frame_height)) {
			QSaveFile output(path);
			if (output.open(QIODevice::WriteOnly) && output.write(data) == data.size()) {
				output.commit();
			}
		}
	}
	if (!pending_.empty()) {
		delay_.start();
	}
}

} // namespace playtape::frontend
