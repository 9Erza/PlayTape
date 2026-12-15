#include "core/ui_tour_fixture.hpp"

#include "core/clip_index_manager.hpp"
#include "core/game_identity.hpp"
#include "core/logger.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStringList>

#include <mutex>

namespace playtape::core {

namespace {

std::mutex g_mutex;
QString g_active_root;

QString canonical_temp()
{
	return QFileInfo(QDir::tempPath()).canonicalFilePath();
}

} // namespace

QString UiTourFixture::folder_for_this_process()
{
	return QDir(QDir::tempPath()).filePath(QString::fromLatin1(kFolderPrefix) +
					       QString::number(QCoreApplication::applicationPid()));
}

bool UiTourFixture::activate(const QString &root)
{
	remove_stale_folders();
	const QString abs = QFileInfo(root).absoluteFilePath();
	if (!QDir().mkpath(abs) || !QDir().mkpath(clips_folder(abs))) {
		Logger::warning("UI tour: could not create the fixture folder " + abs.toStdString());
		return false;
	}
	QFile marker(QDir(abs).filePath(QString::fromLatin1(kMarkerFile)));
	if (!marker.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		return false;
	}
	marker.write("PlayTape --ui-tour sample data; safe to delete.\n"); // PT_DEV_ONLY
	marker.close();
	std::lock_guard<std::mutex> lock(g_mutex);
	g_active_root = abs;
	return true;
}

QString UiTourFixture::active_root()
{
	std::lock_guard<std::mutex> lock(g_mutex);
	return g_active_root;
}

QString UiTourFixture::clips_folder(const QString &root)
{
	return QDir(root).filePath(QStringLiteral("clips"));
}

QString UiTourFixture::active_clips_folder()
{
	const QString root = active_root();
	return root.isEmpty() ? QString() : clips_folder(root);
}

bool UiTourFixture::is_fixture_folder(const QString &dir)
{
	const QFileInfo info(dir);
	if (dir.isEmpty() || !info.isDir() || info.isSymLink()) {
		return false;
	}
	const QString canonical = info.canonicalFilePath();
	const QFileInfo canonical_info(canonical);
	return canonical_info.fileName().startsWith(QString::fromLatin1(kFolderPrefix)) &&
	       canonical_info.fileName().size() > static_cast<int>(qstrlen(kFolderPrefix)) &&
	       QFileInfo(canonical_info.absolutePath()).canonicalFilePath().compare(canonical_temp(), Qt::CaseInsensitive) == 0 &&
	       QFileInfo::exists(QDir(canonical).filePath(QString::fromLatin1(kMarkerFile)));
}

bool UiTourFixture::remove_folder(const QString &dir)
{
	if (!is_fixture_folder(dir)) {
		Logger::warning("UI tour: refusing to remove a folder that is not a tour fixture: " + dir.toStdString());
		return false;
	}
	return QDir(QFileInfo(dir).canonicalFilePath()).removeRecursively();
}

void UiTourFixture::deactivate_and_remove()
{
	QString root;
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		root.swap(g_active_root);
	}
	if (root.isEmpty()) {
		return;
	}
	if (remove_folder(root)) {
		Logger::info("UI tour: removed the sample data folder " + root.toStdString());
	} else {
		Logger::warning("UI tour: could not remove the sample data folder " + root.toStdString());
	}
}

int UiTourFixture::remove_stale_folders(int64_t min_age_sec)
{
	int removed = 0;
	const QString own = QFileInfo(folder_for_this_process()).fileName();
	const QDateTime cutoff = QDateTime::currentDateTimeUtc().addSecs(-min_age_sec);
	const QDir temp(QDir::tempPath());
	for (const QFileInfo &entry : temp.entryInfoList({QString::fromLatin1(kFolderPrefix) + "*"},
							  QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
		if (entry.fileName() == own || entry.lastModified().toUTC() > cutoff) {
			continue;
		}
		if (remove_folder(entry.absoluteFilePath())) {
			++removed;
		}
	}
	return removed;
}

int UiTourFixture::create_sample_clips(const QString &root, const QString &ffmpeg,
				       const std::vector<logic::TourSampleClip> &samples, int64_t now_sec,
				       bool register_in_index)
{
	if (ffmpeg.isEmpty() || !QFileInfo::exists(ffmpeg)) {
		Logger::warning("UI tour: ffmpeg not found, the tour runs without sample clips.");
		return 0;
	}
	const QDir clips_dir(clips_folder(root));
	if (!QDir().mkpath(clips_dir.absolutePath())) {
		return 0;
	}

	int created = 0;
	for (size_t i = 0; i < samples.size(); ++i) {
		const auto &sample = samples[i];
		const int64_t created_at = now_sec - sample.age_sec;
		const QDateTime local = QDateTime::fromSecsSinceEpoch(created_at);
		const QDate d = local.date();
		const QTime t = local.time();
		const QString stem = QString::fromStdString(
			logic::tour_sample_file_stem(sample, d.year(), d.month(), d.day(), t.hour(), t.minute(), t.second()));
		const QString path = clips_dir.absoluteFilePath(stem + ".mp4");

		QStringList args;
		for (const auto &arg : logic::tour_sample_ffmpeg_args(sample, path.toStdString())) {
			args << QString::fromStdString(arg);
		}
		QProcess ffmpeg_process;
		ffmpeg_process.setProcessChannelMode(QProcess::MergedChannels);
		ffmpeg_process.start(ffmpeg, args);
		if (!ffmpeg_process.waitForFinished(90000) || ffmpeg_process.exitStatus() != QProcess::NormalExit ||
		    ffmpeg_process.exitCode() != 0 || !QFileInfo::exists(path)) {
			ffmpeg_process.kill();
			Logger::warning("UI tour: ffmpeg could not create " + path.toStdString() + ": " +
					ffmpeg_process.readAll().left(400).toStdString());
			continue;
		}
		++created;
		if (!register_in_index) {
			continue;
		}

		auto &index = ClipIndexManager::instance();
		GameIdentity identity;
		identity.game_name = sample.game_name;
		identity.exe_name = sample.game_exe;
		ClipMetadata meta = sample.smart
			? index.register_smart_clip(path.toStdString(), identity,
						    SmartClipEvent{"MultiKill", "Triple kill", "cs2_gsi", "", // PT_DEV_ONLY
								   created_at * 1000, sample.duration_sec / 2.0}) // PT_NO_LOC
			: index.register_new_replay(path.toStdString(), identity);
		if (meta.id.empty()) {
			continue;
		}
		if (auto stored = index.get_clip_by_id(meta.id)) {
			stored->display_title = sample.title;
			stored->created_at = created_at;
			stored->is_favorite = sample.favorite;
			index.add_or_update_clip(*stored);
		}
	}
	Logger::info("UI tour: created " + std::to_string(created) + " sample clips in " +
		     clips_dir.absolutePath().toStdString());
	return created;
}

} // namespace playtape::core
