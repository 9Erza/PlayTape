// A-02b: the "after a replay was saved" pipeline without the workspace.

#include "../core/clip_index_manager.hpp"
#include "../core/clip_save_pipeline.hpp"
#include "playtape/logic/clip_naming.hpp"

#include "pt_check.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <chrono>
#include <iostream>

using namespace playtape;
using namespace playtape::core;

namespace {

void write_file(const QString &path, const QByteArray &data)
{
	QFile f(path);
	PT_CHECK(f.open(QIODevice::WriteOnly));
	f.write(data);
}

QString make_dir(const char *tag)
{
	// Polish letters on purpose: paths are UTF-8 strings (AGENTS.md, L-12).
	const QString dir = QDir::tempPath() + "/playtape_a02b_" + tag + "_ąćęłńóśźż_" +
			    QString::number(QDateTime::currentMSecsSinceEpoch());
	QDir().mkpath(dir);
	return dir;
}

} // namespace

void run_clip_save_pipeline_tests()
{
	std::cout << "\n=== Running A-02b clip save pipeline tests ===" << std::endl;

	// L-02 / L-02b: rename and per-game folder, collisions, no game.
	{
		const QString dir = make_dir("place");
		const QString obs_name = dir + "/Replay 2026-12-10 20-00-00.mp4";
		write_file(obs_name, "x");
		const std::string game = "Gra Źródło";

		PT_CHECK(place_saved_clip(obs_name.toStdString(), "", true, true) == obs_name.toStdString());
		PT_CHECK(place_saved_clip(obs_name.toStdString(), game, false, false) == obs_name.toStdString());

		const std::string moved = place_saved_clip(obs_name.toStdString(), game, true, true);
		const QFileInfo moved_info(QString::fromStdString(moved));
		PT_CHECK(moved_info.exists());
		PT_CHECK(!QFileInfo::exists(obs_name));
		PT_CHECK(moved_info.dir().dirName() == QString::fromStdString(logic::game_folder_name(game)));
		PT_CHECK(moved_info.completeBaseName().startsWith(QString::fromStdString(logic::game_folder_name(game))));
		PT_CHECK(moved_info.suffix() == "mp4");

		// Same second, same name: the second clip gets " (2)" instead of overwriting the first.
		write_file(obs_name, "y");
		{
			QFile again(obs_name);
			PT_CHECK(again.open(QIODevice::ReadWrite));
			PT_CHECK(again.setFileTime(moved_info.lastModified(), QFileDevice::FileModificationTime));
		}
		const std::string second = place_saved_clip(obs_name.toStdString(), game, true, true);
		PT_CHECK(second != moved);
		PT_CHECK(QString::fromStdString(second).endsWith(" (2).mp4"));
		PT_CHECK(QFileInfo::exists(QString::fromStdString(moved)));

		// Only the folder: OBS's name is kept.
		write_file(obs_name, "z");
		const std::string folder_only = place_saved_clip(obs_name.toStdString(), game, false, true);
		PT_CHECK(QFileInfo(QString::fromStdString(folder_only)).fileName() == QFileInfo(obs_name).fileName());

		QDir(dir).removeRecursively();
		std::cout << "[PASS] A-02b: clip rename and game folder (UTF-8 path)" << std::endl;
	}

	// Whole pipeline in test mode: registration does not wait for ffprobe, the marker and the
	// short-clip hook use the probed duration, hooks get the game, the clip ends up in the library.
	{
		auto &index = ClipIndexManager::instance();
		const QString dir = make_dir("process");
		write_file(dir + "/probe.json", R"({"format":{"duration":"30.0","size":"1"},"streams":[
			{"codec_type":"video","width":1920,"height":1080,"codec_name":"h264","r_frame_rate":"60/1"}]})");
		write_file(dir + "/ffprobe.cmd", "@echo off\r\nping -n 2 127.0.0.1 >nul\r\ntype \"%~dp0probe.json\"\r\n");
		const QString clip = QDir::toNativeSeparators(dir + "/Replay 2026-12-10 21-00-00.mp4");
		write_file(clip, "x");
		index.set_ffprobe_path_for_test(QDir::toNativeSeparators(dir + "/ffprobe.cmd"));

		ClipSaveRequest request;
		request.clip_path = clip.toStdString();
		request.identity.game_name = "Pipeline Test";
		request.identity.exe_name = "pipeline_a02b.exe";
		request.has_active_game = true;
		request.name_after_game = true;
		request.mark_seconds_before_end = 5.0;
		request.short_clip_seconds = 10;

		std::string icon_game;
		int trim_keep = 0;
		double trim_duration = 0.0;
		std::string trim_game;
		ClipSaveHooks hooks;
		hooks.remember_game_icon = [&](const GameIdentity &identity) { icon_game = identity.game_name; };
		hooks.trim_short_clip = [&](const ClipMetadata &probed, int keep, const GameIdentity &identity, double) {
			trim_keep = keep;
			trim_duration = probed.duration_seconds;
			trim_game = identity.game_name;
		};

		const auto t0 = std::chrono::steady_clock::now();
		const auto result = process_saved_clip(request, hooks);
		const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
		std::cout << "  pipeline with a 1 s ffprobe: " << ms << " ms" << std::endl;
		PT_CHECK(result.has_value());
		PT_CHECK(ms < 50.0);
		if (result) {
			PT_CHECK(result->moved);
			PT_CHECK(result->clip_path != request.clip_path);
			PT_CHECK(QFileInfo::exists(QString::fromStdString(result->clip_path)));
			PT_CHECK(result->file_name == QFileInfo(QString::fromStdString(result->clip_path)).fileName().toStdString());
			PT_CHECK(result->game_label == "Pipeline Test");
			PT_CHECK(!result->is_smart_clip);
			PT_CHECK(icon_game == "Pipeline Test");
			PT_CHECK(trim_keep == 0); // still probing

			const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
			while (trim_keep == 0 && std::chrono::steady_clock::now() < deadline) {
				QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
			}
			PT_CHECK(trim_keep == 10);
			PT_CHECK(trim_duration > 29.0 && trim_duration < 31.0);
			PT_CHECK(trim_game == "Pipeline Test");
			const auto stored = index.get_clip_by_id(result->clip_id);
			PT_CHECK(stored.has_value());
			PT_CHECK(stored && stored->highlight_marker_sec > 24.0 && stored->highlight_marker_sec < 26.0);
			index.remove_from_index(result->clip_id);
		}

		// No game: the label stays as before A-02b and the OBS name is kept.
		ClipSaveRequest plain;
		plain.clip_path = QDir::toNativeSeparators(dir + "/Replay plain.mp4").toStdString();
		write_file(QString::fromStdString(plain.clip_path), "x");
		plain.name_after_game = true;
		const auto plain_result = process_saved_clip(plain, ClipSaveHooks{});
		PT_CHECK(plain_result.has_value());
		if (plain_result) {
			PT_CHECK(!plain_result->moved && plain_result->clip_path == plain.clip_path);
			PT_CHECK(plain_result->game_label == "Wideo");
			const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
			while (index.pending_probe_count() > 0 && std::chrono::steady_clock::now() < deadline) {
				QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
			}
			index.remove_from_index(plain_result->clip_id);
		}

		// A file that is not on disk produces nothing.
		ClipSaveRequest missing;
		missing.clip_path = QDir::toNativeSeparators(dir + "/missing.mp4").toStdString();
		PT_CHECK(!process_saved_clip(missing, ClipSaveHooks{}).has_value());

		index.set_ffprobe_path_for_test(QString());
		QDir(dir).removeRecursively();
		std::cout << "[PASS] A-02b: clip save pipeline (registration, marker, short clip, hooks)" << std::endl;
	}
}
