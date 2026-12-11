// ClipIndexManager: directory scan and the background ffprobe queue (L-01, PERF-03).
#include "clip_index_manager.hpp"
#include "clip_export_service.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QTimer>

#include <algorithm>

namespace playtape::core {

namespace {

constexpr int kProbeKillMs = 10000;

// Recordings in the folder itself and in per-game subfolders, one level deep (L-02b).
QFileInfoList list_media_files(const QDir &dir)
{
	QFileInfoList files;
	if (!dir.exists()) {
		return files;
	}
	const QStringList filters{"*.mp4", "*.mkv"};
	files = dir.entryInfoList(filters, QDir::Files, QDir::Time);
	for (const auto &sub : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
		files += QDir(sub.absoluteFilePath()).entryInfoList(filters, QDir::Files, QDir::Time);
	}
	return files;
}

bool is_cs2_file_name(const QString &name)
{
	for (const char *marker : {"CS2", "csgo", "Counter-Strike"}) {
		if (name.contains(QLatin1String(marker), Qt::CaseInsensitive)) {
			return true;
		}
	}
	return false;
}

void assign_scanned_game(ClipMetadata &meta, const QFileInfo &fi, const QString &root_dir)
{
	if (is_cs2_file_name(fi.fileName())) {
		meta.game_name = "Counter-Strike 2";
		meta.game_id = "cs2";
	} else if (fi.absolutePath() != root_dir) {
		meta.game_name = fi.dir().dirName().toStdString(); // per-game folder
		meta.game_id = meta.game_name;
	} else {
		meta.game_name.clear(); // L-02b: shown as a localized "Other recordings"
		meta.game_id = "other";
	}
}

} // namespace

bool ClipIndexManager::probe_pending_locked(const std::string &file_path) const
{
	if (probes_running_.count(file_path)) return true;
	return std::find(probe_queue_.begin(), probe_queue_.end(), file_path) != probe_queue_.end();
}

// L-01: an earlier run quit before this clip's probe finished.
bool ClipIndexManager::needs_probe_locked(const ClipMetadata &clip) const
{
	const std::string &file_path = clip.file_path;
	if (clip.duration_seconds > 0.0) return false;
	if (probed_paths_.count(file_path)) return false;
	return !probe_pending_locked(file_path);
}

ClipMetadata ClipIndexManager::describe_scanned_file(const QFileInfo &fi, const QString &root_dir) const
{
	const std::string abs_path = fi.absoluteFilePath().toStdString();
	// L-01: no ffprobe here (it blocked the UI for seconds on big folders); duration/resolution
	// come from the background probe queue.
	ClipMetadata meta = basic_file_info(abs_path);
	meta.id = generate_clip_id(abs_path, meta.created_at);
	meta.file_name = fi.fileName().toStdString();
	meta.display_title = fi.completeBaseName().toStdString();
	meta.is_exported = fi.fileName().contains("_clip_") || fi.fileName().contains("Exported");
	meta.is_missing = false;
	assign_scanned_game(meta, fi, root_dir);

	const std::string thumb_candidate = thumbnail_path_for(meta);
	if (QFile::exists(QString::fromStdString(thumb_candidate))) {
		meta.thumbnail_path = thumb_candidate;
	}
	return meta;
}

bool ClipIndexManager::refresh_scanned_clip(ClipMetadata &existing, uint64_t current_size)
{
	if (needs_probe_locked(existing)) {
		probe_queue_.push_back(existing.file_path);
	}
	if (existing.file_size_bytes == current_size || current_size == 0) {
		return false;
	}
	existing.file_size_bytes = current_size;
	return true;
}

// Returns true when the index changed.
bool ClipIndexManager::ingest_scanned_file(const QFileInfo &fi, const QString &root_dir)
{
	const std::string abs_path = fi.absoluteFilePath().toStdString();
	std::lock_guard<std::mutex> lock(mutex_);
	const auto known = id_by_path_.find(abs_path);
	if (known != id_by_path_.end()) {
		return refresh_scanned_clip(clips_by_id_[known->second], static_cast<uint64_t>(fi.size()));
	}
	// A clip may have been deleted since the directory listing.
	if (!QFileInfo::exists(fi.absoluteFilePath())) {
		return false;
	}
	if (!probed_paths_.count(abs_path)) {
		probe_queue_.push_back(abs_path);
	}
	const ClipMetadata meta = describe_scanned_file(fi, root_dir);
	clips_by_id_[meta.id] = meta;
	id_by_path_[abs_path] = meta.id;
	return true;
}

bool ClipIndexManager::refresh_missing_flags()
{
	bool modified = false;
	std::lock_guard<std::mutex> lock(mutex_);
	for (auto &[id, clip] : clips_by_id_) {
		const bool missing = !QFileInfo::exists(QString::fromStdString(clip.file_path));
		if (clip.is_missing != missing) {
			clip.is_missing = missing;
			modified = true;
		}
	}
	return modified;
}

void ClipIndexManager::scan_directory(const std::string &dir_path)
{
	const QDir dir(QString::fromStdString(dir_path));
	const QFileInfoList files = dir_path.empty() ? QFileInfoList() : list_media_files(dir);
	const QString root_dir = dir.absolutePath();

	bool modified = false;
	for (const auto &fi : files) {
		modified |= ingest_scanned_file(fi, root_dir);
	}
	modified |= refresh_missing_flags();

	if (modified) {
		save_index();
		notify_changed();
	}
	start_next_probes();
}

size_t ClipIndexManager::pending_probe_count() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return probe_queue_.size() + probes_running_.size();
}

// Pops the next file to probe and marks it running; false when nothing should start now.
bool ClipIndexManager::take_next_probe(std::string &path)
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (test_mode_) return false;
	if (probe_queue_.empty()) return false;
	if (probes_running_.size() >= kMaxProbeJobs) return false;
	path = probe_queue_.front();
	probe_queue_.pop_front();
	probes_running_.insert(path);
	probed_paths_.insert(path);
	return true;
}

QString ClipIndexManager::resolve_ffprobe_binary() const
{
	return ffprobe_override_.isEmpty() ? ClipExportService::find_ffprobe_executable() : ffprobe_override_;
}

// No ffprobe (or no event loop): drop the queue and release everyone waiting for a probe.
void ClipIndexManager::abandon_pending_probes()
{
	std::vector<std::string> waiting;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		probes_running_.clear();
		probe_queue_.clear();
		for (const auto &[waiting_path, callbacks] : probe_callbacks_) {
			waiting.push_back(waiting_path);
		}
	}
	for (const auto &waiting_path : waiting) {
		run_probe_callbacks(waiting_path);
	}
}

void ClipIndexManager::launch_probe(const QString &ffprobe_bin, const std::string &path)
{
	auto *proc = new QProcess();
	QObject::connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
			 [this, proc, path](int exit_code, QProcess::ExitStatus status) {
				 const bool ok = exit_code == 0 && status == QProcess::NormalExit;
				 const QByteArray out = ok ? proc->readAllStandardOutput() : QByteArray();
				 proc->deleteLater();
				 on_probe_finished(path, out);
			 });
	QObject::connect(proc, &QProcess::errorOccurred, [this, proc, path](QProcess::ProcessError err) {
		if (err != QProcess::FailedToStart) {
			return; // finished() follows for crashes/timeouts
		}
		proc->deleteLater();
		on_probe_finished(path, QByteArray());
	});
	proc->start(ffprobe_bin, {"-v", "quiet", "-print_format", "json", "-show_format", "-show_streams",
				  QString::fromStdString(path)});
	// A hung ffprobe must not hold a slot forever; kill() ends in finished() above.
	QTimer::singleShot(kProbeKillMs, proc, [proc]() { proc->kill(); });
}

void ClipIndexManager::start_next_probes()
{
	QString ffprobe_bin;
	std::string path;
	while (take_next_probe(path)) {
		if (ffprobe_bin.isEmpty()) {
			ffprobe_bin = resolve_ffprobe_binary();
		}
		if (ffprobe_bin.isEmpty() || !QCoreApplication::instance()) {
			abandon_pending_probes();
			return;
		}
		launch_probe(ffprobe_bin, path);
	}
}

// Stores the probe result; returns the clip id whose thumbnail was waiting for the duration.
std::string ClipIndexManager::apply_probe_result(const std::string &file_path, const QByteArray &json)
{
	std::lock_guard<std::mutex> lock(mutex_);
	probes_running_.erase(file_path);
	const auto path_it = id_by_path_.find(file_path);
	if (path_it == id_by_path_.end()) {
		return {};
	}
	const auto clip_it = clips_by_id_.find(path_it->second);
	if (clip_it != clips_by_id_.end() && !json.isEmpty()) {
		apply_probe_json(clip_it->second, json);
	}
	return thumbs_after_probe_.erase(path_it->second) > 0 ? path_it->second : std::string();
}

void ClipIndexManager::on_probe_finished(const std::string &file_path, const QByteArray &json)
{
	const std::string thumb_id = apply_probe_result(file_path, json);
	if (!thumb_id.empty()) {
		request_thumbnail(thumb_id, true);
	}
	run_probe_callbacks(file_path);
	schedule_batched_notify();
	start_next_probes();
}

void ClipIndexManager::queue_probe(const std::string &file_path)
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (probes_running_.count(file_path)) {
		return;
	}
	probe_queue_.erase(std::remove(probe_queue_.begin(), probe_queue_.end(), file_path), probe_queue_.end());
	probe_queue_.push_front(file_path); // a fresh save goes before a library scan
}

void ClipIndexManager::when_probed(const std::string &file_path, std::function<void(const ClipMetadata &)> callback)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		const bool pending = probe_pending_locked(file_path);
		probe_callbacks_[file_path].push_back(std::move(callback));
		if (pending && !test_mode_) {
			return;
		}
	}
	run_probe_callbacks(file_path);
}

void ClipIndexManager::run_probe_callbacks(const std::string &file_path)
{
	std::vector<std::function<void(const ClipMetadata &)>> callbacks;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = probe_callbacks_.find(file_path);
		if (it == probe_callbacks_.end()) {
			return;
		}
		callbacks = std::move(it->second);
		probe_callbacks_.erase(it);
	}
	for (const auto &callback : callbacks) {
		// Re-read each time: an earlier callback may have changed the clip.
		if (const auto clip = get_clip_by_path(file_path)) {
			callback(*clip);
		}
	}
}

void ClipIndexManager::schedule_batched_notify()
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (batch_notify_scheduled_) {
			return;
		}
		batch_notify_scheduled_ = true;
	}
	// L-01: one save + one UI rebuild per batch instead of one per probed file.
	QTimer::singleShot(kProbeBatchMs, QCoreApplication::instance(), [this]() {
		{
			std::lock_guard<std::mutex> lock(mutex_);
			batch_notify_scheduled_ = false;
		}
		save_index();
		notify_changed();
	});
}

} // namespace playtape::core
