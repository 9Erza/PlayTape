#include "frontend/short_clip_trimmer.hpp"

#include "core/clip_export_service.hpp"
#include "core/clip_index_manager.hpp"
#include "core/logger.hpp"
#include "playtape/logic/short_clip.hpp"
#include "playtape/logic/bookmarks.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>

namespace playtape::frontend {

namespace {

// The short clip exists: the full-length original goes to the Recycle Bin, and only when Windows
// will really keep it there (an automatic step must never delete a recording for good).
void recycle_original(const QString &clip_path)
{
	const std::string path = clip_path.toStdString();
	const auto size = static_cast<uint64_t>(QFileInfo(clip_path).size());
	if (!core::ClipIndexManager::recycle_bin_accepts(path, size)) {
		Logger::warning("UX-07a: no Recycle Bin for " + path + ", keeping the full clip too.");
		return;
	}
	auto &index = core::ClipIndexManager::instance();
	if (auto original = index.get_clip_by_path(path)) {
		index.delete_clip(original->id, true);
	} else {
		core::ClipIndexManager::move_to_recycle_bin(path);
	}
}

} // namespace

bool trim_saved_clip_to_last_seconds(const QString &clip_path, double duration_seconds, int keep_seconds,
				     const GameIdentity &identity, double mark_seconds_before_end)
{
	const auto range = logic::short_clip_range(static_cast<int64_t>(duration_seconds * 1000.0),
						   static_cast<int64_t>(keep_seconds) * 1000);
	if (!range.needed) {
		return false;
	}
	const QString ffmpeg = core::ClipExportService::find_ffmpeg_executable();
	if (ffmpeg.isEmpty()) {
		Logger::warning("UX-07a: ffmpeg not found, keeping the full clip.");
		return false;
	}

	const QFileInfo src(clip_path);
	QString target = src.dir().filePath(QString("%1 (%2 s).%3").arg(src.completeBaseName()).arg(keep_seconds).arg(src.suffix()));
	for (int n = 2; QFileInfo::exists(target) && n < 100; ++n) {
		target = src.dir().filePath(
			QString("%1 (%2 s) (%3).%4").arg(src.completeBaseName()).arg(keep_seconds).arg(n).arg(src.suffix()));
	}

	core::ClipExportOptions opts;
	opts.source_path = clip_path;
	opts.in_point_ms = range.in_ms;
	opts.out_point_ms = range.out_ms;
	opts.mode = core::ClipExportMode::FastStreamCopy;
	opts.audio_mode = core::ClipAudioExportMode::AllTracks; // keep every recorded track
	const QStringList args = core::ClipExportService::build_ffmpeg_args(opts, target, "copy");

	auto *proc = new QProcess();
	QObject::connect(proc, &QProcess::finished, proc,
			 [proc, clip_path, target, identity, keep_seconds, mark_seconds_before_end](int exit_code,
													 QProcess::ExitStatus status) {
				 proc->deleteLater();
				 const bool ok = status == QProcess::NormalExit && exit_code == 0 &&
						 QFileInfo(target).size() > 0;
				 if (!ok) {
					 Logger::warning("UX-07a: trim failed, keeping the full clip " + clip_path.toStdString());
					 QFile::remove(target);
					 return;
				 }
				 auto &index = core::ClipIndexManager::instance();
				 const std::string short_path = QDir::toNativeSeparators(target).toStdString();
				 index.register_new_replay(short_path, identity);
				 // UX-13: a mark inside the kept seconds stays on the short clip's timeline.
				 index.when_probed(short_path, [mark_seconds_before_end,
								keep_seconds](const core::ClipMetadata &probed) {
					 const double mark = logic::marker_offset_in_clip(
						 mark_seconds_before_end,
						 probed.duration_seconds > 0.0 ? probed.duration_seconds : keep_seconds);
					 if (mark >= 0.0 && probed.highlight_marker_sec < 0.0) {
						 core::ClipMetadata marked = probed;
						 marked.highlight_marker_sec = mark;
						 core::ClipIndexManager::instance().add_or_update_clip(marked);
					 }
				 });
				 recycle_original(clip_path);
				 Logger::info("UX-07a: kept the last seconds as " + target.toStdString());
			 });
	QObject::connect(proc, &QProcess::errorOccurred, proc, [proc, target](QProcess::ProcessError) {
		Logger::warning("UX-07a: could not start ffmpeg, keeping the full clip.");
		QFile::remove(target);
		proc->deleteLater();
	});
	proc->start(ffmpeg, args);
	return true;
}

} // namespace playtape::frontend
