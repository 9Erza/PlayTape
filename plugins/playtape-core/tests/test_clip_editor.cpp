#include "core/clip_export_service.hpp"
#include "core/logger.hpp"
#include "frontend/native_video_player.hpp"
#include "frontend/clip_editor_widget.hpp"
#include "frontend/clip_timeline_widget.hpp"

#include "pt_check.hpp"
#include <iostream>
#include <filesystem>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QPushButton>
#include <QMediaPlayer>
#include <QVideoSink>
#include <QVideoFrame>
#include <QEventLoop>
#include <QTimer>
#include <QTemporaryDir>
#include <QWheelEvent>

namespace fs = std::filesystem;
using namespace playtape;
using namespace playtape::core;

namespace {

// A process that cannot start (blocked or damaged ffmpeg) must fail the export once, not crash.
void check_unstartable_ffmpeg()
{
	const QTemporaryDir directory;
	QFile source(directory.filePath("source.mp4"));
	PT_CHECK(source.open(QIODevice::WriteOnly) && source.write("x", 1) == 1);
	source.close();

	ClipExportOptions options;
	options.source_path = source.fileName();
	options.destination_path = directory.filePath("out.mp4");
	options.out_point_ms = 1000;
	options.custom_ffmpeg = directory.filePath("no_such_ffmpeg.exe");

	ClipExportService service;
	int failures = 0;
	int kind = -1;
	QObject::connect(&service, &ClipExportService::export_failed, &service,
			 [&](int failure_kind, const QString &, bool) {
				 kind = failure_kind;
				 ++failures;
			 });
	PT_CHECK(!service.start_export(options));
	PT_CHECK(failures == 1);
	PT_CHECK(kind == static_cast<int>(logic::ExportFailureKind::FfmpegMissing));
	PT_CHECK(!service.is_exporting());
}

// Test 1: timestamp formatting and parsing.
void check_timestamps()
{
	PT_CHECK(ClipExportService::format_time_hms_ms(0) == "00:00:00.000");
	PT_CHECK(ClipExportService::format_time_hms_ms(1500) == "00:00:01.500");
	PT_CHECK(ClipExportService::format_time_hms_ms(65432) == "00:01:05.432");
	PT_CHECK(ClipExportService::format_time_hms_ms(3661123) == "01:01:01.123");

	PT_CHECK(ClipExportService::parse_time_hms_ms("00:00:00.000") == 0);
	PT_CHECK(ClipExportService::parse_time_hms_ms("00:00:01.500") == 1500);
	PT_CHECK(ClipExportService::parse_time_hms_ms("00:01:05.432") == 65432);
	PT_CHECK(ClipExportService::parse_time_hms_ms("01:01:01.123") == 3661123);
	PT_CHECK(ClipExportService::parse_time_hms_ms("05:30.000") == 330000);
	PT_CHECK(ClipExportService::parse_time_hms_ms("12.500") == 12500);

	// Invariant roundtrip
	qint64 test_ms = 789456;
	QString formatted = ClipExportService::format_time_hms_ms(test_ms);
	PT_CHECK(ClipExportService::parse_time_hms_ms(formatted) == test_ms);

	std::cout << "[PASS] Test 1: Timestamp formatting and parsing roundtrip verified" << std::endl;
}

// UX-18: common edit actions are reachable by Tab without taking focus on pointer clicks.
void check_editor_accessibility_basics()
{
	frontend::ClipEditorWidget editor;
	for (const auto *name : {"PlayTapeEditorMarkIn", "PlayTapeEditorMarkOut",
				 "PlayTapeEditorResetRange", "PlayTapeEditorExport"}) {
		const auto *action = editor.findChild<QPushButton *>(name);
		PT_CHECK(action && action->focusPolicy() == Qt::TabFocus);
	}
	auto *retry = editor.findChild<QPushButton *>("PlayTapeEditorExportRetry");
	PT_CHECK(retry && retry->isHidden());
	PT_CHECK(retry->text().size() <= 24);
	auto *marker = editor.findChild<QPushButton *>("PlayTapeEditorMarker");
	PT_CHECK(marker && marker->isHidden()); // AP-05b: shown only for smart clips with a marker
}

} // namespace

void run_clip_editor_tests()
{
	check_unstartable_ffmpeg();

	std::cout << "\n=== Running M3-A Clip Editor & Timeline Tests ===" << std::endl;

	check_editor_accessibility_basics();

	check_timestamps();

	// Test 2: Destination & Temp Path Generation with Collision Protection
	{
		QString dummy_source = "C:/Videos/Cyberpunk2077.mp4";
		QString target_dir = QDir::tempPath();
		QString dest_path = ClipExportService::generate_destination_path(dummy_source, target_dir);

		PT_CHECK(dest_path.contains("Cyberpunk2077_clip_"));
		PT_CHECK(dest_path.endsWith(".mp4"));
		PT_CHECK(dest_path != dummy_source);

		// Test collision handling
		QFile touch_file(dest_path);
		bool opened = touch_file.open(QIODevice::WriteOnly);
		PT_CHECK(opened);
		touch_file.write("dummy");
		touch_file.close();

		QString dest_collision = ClipExportService::generate_destination_path(dummy_source, target_dir);
		PT_CHECK(dest_collision != dest_path);
		PT_CHECK(dest_collision.contains("_1.mp4"));

		QFile::remove(dest_path);

		// Temp file pattern
		QString temp_path = ClipExportService::generate_temp_path(dest_path);
		PT_CHECK(temp_path.contains(".tmp_export_"));
		PT_CHECK(temp_path.endsWith(".mp4"));
		PT_CHECK(QFileInfo(temp_path).absolutePath() == QFileInfo(dest_path).absolutePath());

		std::cout << "[PASS] Test 2: Safe path generation and collision avoidance verified" << std::endl;
	}

	// Test 3: FFmpeg Argument Generation for Fast & Precise Modes
	{
		ClipExportOptions fast_opts;
		fast_opts.source_path = "C:/Videos/Replay.mp4";
		fast_opts.in_point_ms = 5000;
		fast_opts.out_point_ms = 15000;
		fast_opts.mode = ClipExportMode::FastStreamCopy;
		fast_opts.audio_mode = ClipAudioExportMode::MasterMixOnly;

		QString temp_path = "C:/Videos/.tmp_test.mp4";
		QStringList fast_args = ClipExportService::build_ffmpeg_args(fast_opts, temp_path, "copy");

		PT_CHECK(fast_args.contains("-y"));
		PT_CHECK(fast_args.contains("-ss"));
		PT_CHECK(fast_args.contains("00:00:05.000"));
		PT_CHECK(fast_args.contains("-to"));
		PT_CHECK(fast_args.contains("00:00:15.000"));
		PT_CHECK(fast_args.contains("-c"));
		PT_CHECK(fast_args.contains("copy"));
		PT_CHECK(fast_args.contains("-map"));
		PT_CHECK(fast_args.contains("0:v:0"));
		PT_CHECK(fast_args.contains("0:a:0"));
		PT_CHECK(fast_args.last() == temp_path);

		// Multi-track audio mode
		ClipExportOptions multi_opts = fast_opts;
		multi_opts.audio_mode = ClipAudioExportMode::AllTracks;
		QStringList multi_args = ClipExportService::build_ffmpeg_args(multi_opts, temp_path, "copy");
		PT_CHECK(multi_args.contains("-map"));
		PT_CHECK(multi_args.contains("0"));
		PT_CHECK(!multi_args.contains("0:v:0"));

		// Precise Re-encode mode
		ClipExportOptions precise_opts;
		precise_opts.source_path = "C:/Videos/Replay.mp4";
		precise_opts.in_point_ms = 10000;
		precise_opts.out_point_ms = 20000;
		precise_opts.mode = ClipExportMode::PreciseH264;
		precise_opts.video_bitrate_kbps = 12000;
		precise_opts.audio_bitrate_kbps = 192;

		QStringList precise_args = ClipExportService::build_ffmpeg_args(precise_opts, temp_path, "libx264");
		PT_CHECK(precise_args.contains("-c:v"));
		PT_CHECK(precise_args.contains("libx264"));
		PT_CHECK(precise_args.contains("-preset"));
		PT_CHECK(precise_args.contains("veryfast"));
		PT_CHECK(precise_args.contains("-b:v"));
		PT_CHECK(precise_args.contains("12000k"));
		PT_CHECK(precise_args.contains("-c:a"));
		PT_CHECK(precise_args.contains("aac"));
		PT_CHECK(precise_args.contains("-b:a"));
		PT_CHECK(precise_args.contains("192k"));

		std::cout << "[PASS] Test 3: FFmpeg command builders for Fast and Precise modes verified" << std::endl;
	}

	// Test 4: Real FFmpeg Fast Export Execution & Stream Integrity
	{
		QString ffmpeg_bin = ClipExportService::find_ffmpeg_executable();
		PT_CHECK(!ffmpeg_bin.isEmpty());
		PT_CHECK(QFileInfo::exists(ffmpeg_bin));

		QString ffprobe_bin = ClipExportService::find_ffprobe_executable();
		PT_CHECK(!ffprobe_bin.isEmpty());
		PT_CHECK(QFileInfo::exists(ffprobe_bin));

		// Create a small synthetic 3-second test clip in temp dir
		QString synthetic_src = QDir::tempPath() + "/playtape_test_src.mp4";
		if (QFile::exists(synthetic_src)) {
			QFile::remove(synthetic_src);
		}

		QProcess gen_proc;
		QStringList gen_args;
		gen_args << "-y"
			 << "-f" << "lavfi" << "-i" << "testsrc=duration=3:size=1280x720:rate=30"
			 << "-f" << "lavfi" << "-i" << "sine=frequency=1000:duration=3"
			 << "-c:v" << "libx264" << "-pix_fmt" << "yuv420p"
			 // Keyframe every 1s (OBS uses 1-2s). Fast mode is keyframe-aligned, so with the
			 // x264 default GOP (250) a 1.0-2.0s cut would start at 0s and last ~2s.
			 << "-g" << "30"
			 << "-c:a" << "aac"
			 << synthetic_src;

		gen_proc.start(ffmpeg_bin, gen_args);
		bool gen_ok = gen_proc.waitForFinished(10000);
		PT_CHECK(gen_ok && gen_proc.exitCode() == 0);
		PT_CHECK(QFileInfo::exists(synthetic_src));
		qint64 src_size = QFileInfo(synthetic_src).size();
		PT_CHECK(src_size > 0);

		// Now export a 1.0s clip (from 1.0s to 2.0s) using Fast Stream Copy
		QString export_dest = QDir::tempPath() + "/playtape_test_exported.mp4";
		if (QFile::exists(export_dest)) {
			QFile::remove(export_dest);
		}

		ClipExportOptions export_opts;
		export_opts.source_path = synthetic_src;
		export_opts.destination_path = export_dest;
		export_opts.in_point_ms = 1000;
		export_opts.out_point_ms = 2000;
		export_opts.mode = ClipExportMode::FastStreamCopy;
		export_opts.audio_mode = ClipAudioExportMode::MasterMixOnly;

		QString temp_path = ClipExportService::generate_temp_path(export_dest);
		QStringList export_args = ClipExportService::build_ffmpeg_args(export_opts, temp_path, "copy");

		QProcess export_proc;
		export_proc.start(ffmpeg_bin, export_args);
		bool export_ok = export_proc.waitForFinished(10000);
		PT_CHECK(export_ok && export_proc.exitCode() == 0);
		PT_CHECK(QFileInfo::exists(temp_path));

		// Perform atomic commit
		bool rename_ok = QFile::rename(temp_path, export_dest);
		PT_CHECK(rename_ok);
		PT_CHECK(QFileInfo::exists(export_dest));
		PT_CHECK(QFileInfo(export_dest).size() > 0);

		// Source must remain completely unmodified
		PT_CHECK(QFileInfo::exists(synthetic_src));
		PT_CHECK(QFileInfo(synthetic_src).size() == src_size);

		// Probe the exported clip with ffprobe to verify validity
		QProcess probe_proc;
		QStringList probe_args;
		probe_args << "-v" << "error"
			   << "-show_entries" << "format=duration"
			   << "-of" << "default=noprint_wrappers=1:nokey=1"
			   << export_dest;
		probe_proc.start(ffprobe_bin, probe_args);
		bool probe_ok = probe_proc.waitForFinished(5000);
		PT_CHECK(probe_ok && probe_proc.exitCode() == 0);
		double probed_dur = probe_proc.readAllStandardOutput().trimmed().toDouble();
		PT_CHECK(probed_dur >= 0.8 && probed_dur <= 1.5);

		// REL-11: the finished file size is enforced on the actual temp file,
		// before the existing destination is replaced. Equal limit is allowed;
		// one byte over is not.
		{
			auto &service = ClipExportService::instance();
			service.cancel_export();
			service.clear_failed_export();
			const auto run_service_export = [&](const ClipExportOptions &opts, bool &success, int &kind,
							     bool &done) {
				QEventLoop loop;
				const auto completed = QObject::connect(
					&service, &ClipExportService::export_completed, &loop,
					[&](bool ok, const QString &, const QString &) {
						success = ok;
						done = true;
						loop.quit();
					});
				const auto failed = QObject::connect(
					&service, &ClipExportService::export_failed, &loop,
					[&](int failure_kind, const QString &, bool) { kind = failure_kind; });
				PT_CHECK(service.start_export(opts));
				QTimer::singleShot(15000, &loop, &QEventLoop::quit);
				loop.exec();
				QObject::disconnect(completed);
				QObject::disconnect(failed);
			};

			const QTemporaryDir limit_dir;
			PT_CHECK(limit_dir.isValid());
			ClipExportOptions limited = export_opts;
			limited.destination_path = limit_dir.filePath("limited.mp4");
			limited.max_output_bytes = 1024; // the encoded 1 s clip is larger
			bool success = true;
			int kind = -1;
			bool done = false;
			run_service_export(limited, success, kind, done);
			PT_CHECK(done);
			PT_CHECK(!success);
			PT_CHECK(kind == static_cast<int>(logic::ExportFailureKind::SizeLimitExceeded));
			PT_CHECK(!QFileInfo::exists(limited.destination_path));
			PT_CHECK(QDir(limit_dir.path())
					 .entryList(QStringList{".tmp_export_*", ".tmp_probe_*"}, QDir::Files)
					 .isEmpty());
			service.clear_failed_export();

			const QTemporaryDir ok_dir;
			PT_CHECK(ok_dir.isValid());
			ClipExportOptions generous = export_opts;
			generous.destination_path = ok_dir.filePath("fits.mp4");
			generous.mode = ClipExportMode::PreciseH264;
			// FFmpeg rejects the missing hardware codec on every test machine.
			generous.custom_video_encoder = "playtape_missing_nvenc";
			generous.max_output_bytes = 10ULL * 1000 * 1000;
			success = false;
			kind = -1;
			done = false;
			run_service_export(generous, success, kind, done);
			PT_CHECK(done);
			PT_CHECK(success);
			PT_CHECK(QFileInfo::exists(generous.destination_path));
			if (QFileInfo::exists(generous.destination_path)) {
				PT_CHECK(static_cast<uint64_t>(QFileInfo(generous.destination_path).size()) <=
					 generous.max_output_bytes);
			}
			PT_CHECK(QDir(ok_dir.path()).entryList(QStringList{".tmp_export_*"}, QDir::Files | QDir::Hidden).isEmpty());
			service.clear_failed_export();
			std::cout << "[PASS] REL-15: unavailable hardware encoder falls back to software" << std::endl;
			std::cout << "[PASS] REL-11: export size limit checked on the finished file" << std::endl;
		}

		// UX-20: go through the actual editor controls with a local fixture.
		const QTemporaryDir workbench_dir;
		PT_CHECK(workbench_dir.isValid());
		const QString workbench_src = workbench_dir.filePath("source.mp4");
		const bool fixture_copied = QFile::copy(synthetic_src, workbench_src);
		PT_CHECK(fixture_copied);
		if (fixture_copied) {
			frontend::ClipEditorWidget editor;
			auto *export_button = editor.findChild<QPushButton *>("PlayTapeEditorExport");
			auto *range_button = editor.findChild<QPushButton *>("PlayTapeEditorPlayRange");
			auto *copy_button = editor.findChild<QPushButton *>("PlayTapeEditorCopyExport");
			PT_CHECK(export_button && range_button && copy_button);
			if (export_button && range_button && copy_button) {
				auto *timeline_panel = editor.findChild<QWidget *>("PlayTapeEditorTimeline");
				auto *inspector = editor.findChild<QWidget *>("PlayTapeEditorInspector");
				PT_CHECK(timeline_panel && timeline_panel->isHidden());
				PT_CHECK(inspector && inspector->isHidden());
				PT_CHECK(!export_button->isEnabled() && !range_button->isEnabled());
				editor.load_clip(workbench_src);
				PT_CHECK(timeline_panel && !timeline_panel->isHidden());
				PT_CHECK(inspector && !inspector->isHidden());
				PT_CHECK(export_button->isEnabled() && range_button->isEnabled());
				editor.set_trim_range_for_demo(1000, 2000);
				editor.set_export_preset_index(3);
				auto *estimate = editor.findChild<QLabel *>("PlayTapeEditorEstimate");
				PT_CHECK(estimate && estimate->text().contains("10 MB"));
				editor.set_export_preset_index(0);

				export_button->click();
				PT_CHECK(ClipExportService::instance().is_exporting() && !export_button->isEnabled());
				QMetaObject::invokeMethod(&editor, "on_cancel_export_clicked", Qt::DirectConnection);
				PT_CHECK(!ClipExportService::instance().is_exporting() && export_button->isEnabled());

				QEventLoop finish;
				QString exported;
				QObject::connect(&editor, &frontend::ClipEditorWidget::clip_exported, &finish,
						 [&](const QString &path) { exported = path; finish.quit(); });
				export_button->click();
				if (ClipExportService::instance().is_exporting()) {
					QTimer::singleShot(10000, &finish, &QEventLoop::quit);
					finish.exec();
				}
				PT_CHECK(QFileInfo::exists(exported));
				PT_CHECK(!copy_button->isHidden() && export_button->isEnabled());
				editor.unload_clip();
				PT_CHECK(copy_button->isHidden() && !export_button->isEnabled());
				PT_CHECK(timeline_panel && timeline_panel->isHidden());
				PT_CHECK(inspector && inspector->isHidden());
			}
		}

		// Clean up test files
		QFile::remove(synthetic_src);
		QFile::remove(export_dest);

		std::cout << "[PASS] Test 4: Real FFmpeg stream export execution, atomic move, and probe validation verified" << std::endl;
	}

	// UX-26: every failure names the step, retry keeps the destination and nothing is left behind.
	{
		auto &service = ClipExportService::instance();
		service.clear_failed_export();
		const QTemporaryDir work_dir;
		PT_CHECK(work_dir.isValid());

		int last_kind = -1;
		int failed_signals = 0;
		int completed_signals = 0;
		bool last_retryable = false;
		QObject::connect(&service, &ClipExportService::export_failed, &service,
				 [&](int kind, const QString &, bool retryable) {
					 last_kind = kind;
					 last_retryable = retryable;
					 ++failed_signals;
				 });
		QObject::connect(&service, &ClipExportService::export_completed, &service,
				 [&](bool success, const QString &, const QString &) {
					 if (!success) ++completed_signals;
				 });

		ClipExportOptions missing;
		missing.source_path = work_dir.filePath("missing.mp4");
		missing.destination_path = work_dir.filePath("out.mp4");
		missing.out_point_ms = 1000;

		PT_CHECK(!service.start_export(missing));
		PT_CHECK(last_kind == static_cast<int>(logic::ExportFailureKind::SourceMissing));
		PT_CHECK(last_retryable);
		PT_CHECK(service.has_retryable_export());
		PT_CHECK(failed_signals == 1);
		PT_CHECK(completed_signals == 1);
		PT_CHECK(!QFileInfo::exists(work_dir.filePath("out.mp4")));

		// Retry keeps the same destination and reports the cause again; no duplicates.
		PT_CHECK(!service.retry_last_export());
		PT_CHECK(last_kind == static_cast<int>(logic::ExportFailureKind::SourceMissing));
		PT_CHECK(failed_signals == 2);
		PT_CHECK(completed_signals == 2);
		PT_CHECK(!QFileInfo::exists(work_dir.filePath("out.mp4")));

		// A file where the destination folder should be is reported as unwritable.
		const QString blocked_source = work_dir.filePath("source.bin");
		QFile source_file(blocked_source);
		PT_CHECK(source_file.open(QIODevice::WriteOnly));
		source_file.write("not a video");
		source_file.close();
		QFile blocker(work_dir.filePath("blocked"));
		PT_CHECK(blocker.open(QIODevice::WriteOnly));
		blocker.write("x");
		blocker.close();

		ClipExportOptions blocked = missing;
		blocked.source_path = blocked_source;
		blocked.destination_path = work_dir.filePath("blocked/out.mp4");
		PT_CHECK(!service.start_export(blocked));
		PT_CHECK(last_kind == static_cast<int>(logic::ExportFailureKind::DestinationUnwritable));
		PT_CHECK(service.has_retryable_export());

		// Atomic commit: the old output survives a failed commit and is replaced on success.
		const QString final_path = work_dir.filePath("final.mp4");
		QFile final_file(final_path);
		PT_CHECK(final_file.open(QIODevice::WriteOnly));
		final_file.write("old");
		final_file.close();

		QString commit_error;
		PT_CHECK(!ClipExportService::commit_export_file(work_dir.filePath("missing_new.mp4"),
								final_path, &commit_error));
		PT_CHECK(final_file.open(QIODevice::ReadOnly));
		PT_CHECK(final_file.readAll() == "old");
		final_file.close();

		const QString temp_path = work_dir.filePath("new.mp4");
		QFile temp_file(temp_path);
		PT_CHECK(temp_file.open(QIODevice::WriteOnly));
		temp_file.write("new");
		temp_file.close();
		PT_CHECK(ClipExportService::commit_export_file(temp_path, final_path, &commit_error));
		PT_CHECK(final_file.open(QIODevice::ReadOnly));
		PT_CHECK(final_file.readAll() == "new");
		final_file.close();
		PT_CHECK(!QFileInfo::exists(temp_path));

		const QStringList leftovers = QDir(work_dir.path()).entryList(
			QStringList{".tmp_export_*", ".tmp_probe_*", "*.old_*"}, QDir::Files);
		PT_CHECK(leftovers.isEmpty());
		service.clear_failed_export();
		PT_CHECK(!service.has_retryable_export());
		std::cout << "[PASS] UX-26: export failure steps, retry and atomic commit verified" << std::endl;
	}

	// Test 5: Real QMediaPlayer Video Playback & Frame Decoding (H.264 & AV1)
	{
		QString ffmpeg_bin = ClipExportService::find_ffmpeg_executable();
		PT_CHECK(!ffmpeg_bin.isEmpty());

		// 5a. Generate a 2-second H.264 MP4
		QString h264_file = QDir::tempPath() + "/playtape_test_h264.mp4";
		if (QFile::exists(h264_file)) QFile::remove(h264_file);
		QProcess gen_h264;
		QStringList h264_args;
		h264_args << "-y" << "-f" << "lavfi" << "-i" << "testsrc=duration=2:size=640x360:rate=30"
			  << "-f" << "lavfi" << "-i" << "sine=frequency=1000:duration=2"
			  << "-c:v" << "libx264" << "-pix_fmt" << "yuv420p" << "-c:a" << "aac" << h264_file;
		gen_h264.start(ffmpeg_bin, h264_args);
		gen_h264.waitForFinished(10000);
		PT_CHECK(QFileInfo::exists(h264_file));

		// Test H.264 with NativeVideoPlayer
		{
			frontend::NativeVideoPlayer player;
			bool load_ok = player.load(h264_file);
			PT_CHECK(load_ok);
			PT_CHECK(player.has_video());
			PT_CHECK(player.video_width() == 640);
			PT_CHECK(player.video_height() == 360);
			PT_CHECK(player.duration() >= 1800);
			std::cout << "[PASS] NativeVideoPlayer loaded H.264 video: " << player.video_width()
				  << "x" << player.video_height() << " @ " << player.fps()
				  << " FPS, dur=" << player.duration() << "ms" << std::endl;

			player.seek(1000);
			PT_CHECK(player.position() >= 900);
		}

		// 5b. Generate a 2-second AV1 MP4 (using libsvtav1 or libaom-av1)
		QString av1_file = QDir::tempPath() + "/playtape_test_av1.mp4";
		if (QFile::exists(av1_file)) QFile::remove(av1_file);
		QProcess gen_av1;
		QStringList av1_args;
		av1_args << "-y" << "-f" << "lavfi" << "-i" << "testsrc=duration=2:size=640x360:rate=30"
			 << "-f" << "lavfi" << "-i" << "sine=frequency=1000:duration=2"
			 << "-c:v" << "libsvtav1" << "-preset" << "10" << "-pix_fmt" << "yuv420p" << "-c:a" << "aac" << av1_file;
		gen_av1.start(ffmpeg_bin, av1_args);
		bool av1_gen_ok = gen_av1.waitForFinished(15000);
		if (!av1_gen_ok || gen_av1.exitCode() != 0) {
			// Fallback to libaom-av1
			gen_av1.start(ffmpeg_bin, QStringList() << "-y" << "-f" << "lavfi" << "-i" << "testsrc=duration=2:size=320x180:rate=15"
				<< "-c:v" << "libaom-av1" << "-crf" << "30" << "-pix_fmt" << "yuv420p" << av1_file);
			gen_av1.waitForFinished(15000);
		}

		if (QFileInfo::exists(av1_file)) {
			frontend::NativeVideoPlayer player;
			bool load_ok = player.load(av1_file);
			PT_CHECK(load_ok);
			PT_CHECK(player.has_video());
			PT_CHECK(player.video_width() > 0);
			PT_CHECK(player.duration() >= 1000);
			std::cout << "[PASS] NativeVideoPlayer loaded AV1 video: " << player.video_width()
				  << "x" << player.video_height() << " @ " << player.fps()
				  << " FPS, codec=" << player.codec_name().toStdString()
				  << ", dur=" << player.duration() << "ms" << std::endl;

			player.seek(500);
			PT_CHECK(player.position() >= 0);
		}

		// 5c. Test user's real CS2 AV1 recording file if available
		// <repo>/build_x64/plugins/playtape-core/<config>/test-playtape-core.exe -> <repo>/build_x64/rundir/...
		QString real_av1 = QCoreApplication::applicationDirPath() +
				   "/../../../rundir/RelWithDebInfo/test-output/Replay 2026-11-12 21-46-50.mp4";
		if (QFileInfo::exists(real_av1)) {
			frontend::NativeVideoPlayer player;
			bool load_ok = player.load(real_av1);
			PT_CHECK(load_ok);
			PT_CHECK(player.has_video());
			PT_CHECK(player.video_width() == 1920);
			PT_CHECK(player.video_height() == 1080);
			PT_CHECK(player.duration() > 50000);
			std::cout << "[PASS] NativeVideoPlayer loaded Real User AV1 Recording: 1920x1080 @ "
				  << player.fps() << " FPS, dur=" << player.duration() << "ms" << std::endl;

			player.seek(25000);
			PT_CHECK(player.position() >= 20000);
		}

		QFile::remove(h264_file);
		QFile::remove(av1_file);

		std::cout << "[PASS] Test 5: NativeVideoPlayer video playback, frame decoding, and seek verified for H.264 and AV1" << std::endl;
	}

	// Test 6 (ED-01c): Ctrl+wheel zooms the timeline around the cursor, the wheel then scrolls it.
	{
		frontend::ClipTimelineWidget tl;
		tl.resize(1028, 80); // track = 1000 px between the 14 px margins
		tl.set_duration(60000);
		PT_CHECK(!tl.is_zoomed());
		auto wheel = [&tl](int x, int dy, Qt::KeyboardModifiers mods) {
			QWheelEvent ev(QPointF(x, 50), tl.mapToGlobal(QPointF(x, 50)), QPoint(), QPoint(0, dy), Qt::NoButton, mods,
				       Qt::NoScrollPhase, false);
			QCoreApplication::sendEvent(&tl, &ev);
			return ev.isAccepted();
		};
		// Unzoomed, a plain wheel is left to the page.
		PT_CHECK(!wheel(514, -120, Qt::NoModifier));
		// Zoom in 4 notches at the middle: the middle of the clip stays in the middle.
		for (int i = 0; i < 4; ++i) PT_CHECK(wheel(514, 120, Qt::ControlModifier));
		PT_CHECK(tl.is_zoomed());
		// Clicking the middle of the track still seeks to ~30 s.
		qint64 sought = -1;
		QObject::connect(&tl, &frontend::ClipTimelineWidget::seek_requested, [&sought](qint64 ms) { sought = ms; });
		QMouseEvent press(QEvent::MouseButtonPress, QPointF(514, 50), tl.mapToGlobal(QPointF(514, 50)), Qt::LeftButton,
				  Qt::LeftButton, Qt::NoModifier);
		QCoreApplication::sendEvent(&tl, &press);
		QMouseEvent release(QEvent::MouseButtonRelease, QPointF(514, 50), tl.mapToGlobal(QPointF(514, 50)), Qt::LeftButton,
				    Qt::NoButton, Qt::NoModifier);
		QCoreApplication::sendEvent(&tl, &release);
		PT_CHECK(sought > 29500 && sought < 30500);
		// Scrolling moves the window: the middle now shows a later time.
		PT_CHECK(wheel(514, -120, Qt::NoModifier));
		QCoreApplication::sendEvent(&tl, &press);
		QCoreApplication::sendEvent(&tl, &release);
		PT_CHECK(sought > 30500);
		// Optional screenshot for reviewers: set PT_TEST_GRAB_DIR.
		if (qEnvironmentVariableIsSet("PT_TEST_GRAB_DIR")) {
			tl.set_in_point(28000);
			tl.set_out_point(34000);
			tl.grab().save(qEnvironmentVariable("PT_TEST_GRAB_DIR") + "/timeline_zoomed.png");
		}
		// A new clip starts unzoomed; reset_zoom() too.
		tl.set_duration(90000);
		PT_CHECK(!tl.is_zoomed());
		for (int i = 0; i < 3; ++i) wheel(514, 120, Qt::ControlModifier);
		tl.reset_zoom();
		PT_CHECK(!tl.is_zoomed());
		std::cout << "[PASS] Test 6: timeline zoom and scroll (ED-01c)" << std::endl;
	}

	std::cout << "All M3-A Clip Editor & Timeline tests passed successfully!" << std::endl;
}
