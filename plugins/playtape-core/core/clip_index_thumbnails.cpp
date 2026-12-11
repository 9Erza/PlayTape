// ClipIndexManager: thumbnail generation (L-07) - at most kMaxThumbnailJobs ffmpeg processes.
#include "clip_index_manager.hpp"
#include "clip_export_service.hpp"
#include "path_utils.hpp"

#include <QCryptographicHash>
#include <QFile>
#include <QProcess>

#include <algorithm>

namespace playtape::core {

namespace {

constexpr double kMinDurationForSeekSec = 3.0;
constexpr double kSeekFraction = 0.4;
constexpr double kDefaultSeekSec = 1.0;

// A frame from ~40% of the clip (the start is often a black loading screen), the most
// representative of the next 30 frames, scaled keeping the aspect ratio.
QStringList thumbnail_arguments(const std::string &file_path, const std::string &thumb_path, double seek_sec)
{
	return {"-y", "-ss", QString::number(seek_sec, 'f', 2), "-i", QString::fromStdString(file_path),
		"-vf", "thumbnail=30,scale=480:-2,format=yuvj420p", "-frames:v", "1", "-update", "1",
		QString::fromStdString(thumb_path)};
}

} // namespace

std::string ClipIndexManager::thumbnail_path_for(const ClipMetadata &clip) const
{
	const std::string &file_path = clip.file_path;
	const QByteArray source = QByteArray::fromRawData(file_path.data(), static_cast<int>(file_path.size()));
	const std::string hash = QCryptographicHash::hash(source, QCryptographicHash::Md5).toHex().toStdString();
	return to_utf8(to_path(get_thumbnail_cache_dir()) / ("thumb_" + hash + ".jpg"));
}

void ClipIndexManager::queue_thumbnail_locked(const ThumbnailJob &job)
{
	// L-07: opening the library must not start one ffmpeg per clip.
	if (std::find(thumbnail_queue_.begin(), thumbnail_queue_.end(), job.clip_id) != thumbnail_queue_.end()) {
		return;
	}
	if (job.priority) {
		thumbnail_queue_.push_front(job.clip_id);
	} else {
		thumbnail_queue_.push_back(job.clip_id);
	}
}

// Waits for the probe (the seek needs the duration) or for a free ffmpeg slot; otherwise starts now.
ClipIndexManager::ThumbnailStep ClipIndexManager::defer_or_start_locked(const ClipMetadata &clip,
									const ThumbnailJob &job)
{
	// L-01: the probe finishing re-requests this thumbnail.
	if (clip.duration_seconds <= 0.0 && probe_pending_locked(clip.file_path)) {
		thumbs_after_probe_.insert(job.clip_id);
		return ThumbnailStep::Skip;
	}
	if (pending_thumbnails_.size() >= kMaxThumbnailJobs) {
		queue_thumbnail_locked(job);
		return ThumbnailStep::Skip;
	}
	return ThumbnailStep::Start;
}

// Decides what a thumbnail request needs under one lock (nothing is notified while it is held).
ClipIndexManager::ThumbnailStep ClipIndexManager::plan_thumbnail_request(ThumbnailJob &job)
{
	std::lock_guard<std::mutex> lock(mutex_);
	const auto it = clips_by_id_.find(job.clip_id);
	if (it == clips_by_id_.end()) return ThumbnailStep::Skip;
	const ClipMetadata &clip = it->second;
	job.file_path = clip.file_path;
	if (!clip.thumbnail_path.empty() && QFile::exists(QString::fromStdString(clip.thumbnail_path))) {
		job.thumb_path = clip.thumbnail_path;
		return ThumbnailStep::NotifyExisting;
	}
	if (pending_thumbnails_.count(job.clip_id)) return ThumbnailStep::Skip; // extraction already in flight
	if (test_mode_ || job.file_path.empty()) return ThumbnailStep::Skip;
	job.thumb_path = thumbnail_path_for(clip);
	return defer_or_start_locked(clip, job);
}

void ClipIndexManager::record_thumbnail(const ThumbnailJob &job)
{
	std::lock_guard<std::mutex> lock(mutex_);
	const auto it = clips_by_id_.find(job.clip_id);
	if (it != clips_by_id_.end()) {
		it->second.thumbnail_path = job.thumb_path;
	}
}

double ClipIndexManager::thumbnail_seek_seconds(const ThumbnailJob &job) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	const auto it = clips_by_id_.find(job.clip_id);
	if (it == clips_by_id_.end() || it->second.duration_seconds <= kMinDurationForSeekSec) {
		return kDefaultSeekSec;
	}
	return it->second.duration_seconds * kSeekFraction;
}

// A job ended (or never started): free its slot and start the next queued thumbnail.
void ClipIndexManager::finish_thumbnail_job(QProcess *proc, const ThumbnailJob &job)
{
	std::string next_id;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		pending_thumbnails_.erase(job.clip_id);
		if (!thumbnail_queue_.empty()) {
			next_id = thumbnail_queue_.front();
			thumbnail_queue_.pop_front();
		}
	}
	proc->deleteLater();
	if (!next_id.empty()) {
		request_thumbnail(next_id, false);
	}
}

void ClipIndexManager::launch_thumbnail_process(const QString &ffmpeg_bin, const ThumbnailJob &job)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		pending_thumbnails_.insert(job.clip_id);
	}
	auto *proc = new QProcess();
	QObject::connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
			 [this, proc, job](int exit_code) {
				 if (exit_code == 0 && QFile::exists(QString::fromStdString(job.thumb_path))) {
					 record_thumbnail(job);
					 notify_thumbnail_ready(job.clip_id, job.thumb_path);
				 }
				 finish_thumbnail_job(proc, job);
			 });
	// A crash is followed by finished(); only a process that never started needs handling here.
	QObject::connect(proc, &QProcess::errorOccurred, [this, proc, job](QProcess::ProcessError err) {
		if (err == QProcess::FailedToStart) {
			finish_thumbnail_job(proc, job);
		}
	});
	proc->start(ffmpeg_bin, thumbnail_arguments(job.file_path, job.thumb_path, thumbnail_seek_seconds(job)));
}

void ClipIndexManager::request_thumbnail(const std::string &clip_id, bool priority)
{
	ThumbnailJob job;
	job.clip_id = clip_id;
	job.priority = priority;
	switch (plan_thumbnail_request(job)) {
	case ThumbnailStep::Skip:
		return;
	case ThumbnailStep::NotifyExisting:
		notify_thumbnail_ready(clip_id, job.thumb_path);
		return;
	case ThumbnailStep::Start:
		break;
	}

	if (QFile::exists(QString::fromStdString(job.thumb_path))) {
		record_thumbnail(job);
		notify_thumbnail_ready(clip_id, job.thumb_path);
		return;
	}
	const QString ffmpeg_bin = ClipExportService::find_ffmpeg_executable();
	if (ffmpeg_bin.isEmpty()) {
		return;
	}
	launch_thumbnail_process(ffmpeg_bin, job);
}

} // namespace playtape::core
