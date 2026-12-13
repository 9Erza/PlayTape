#include "pt_check.hpp"
#include <iostream>
#include <QApplication>
#include <QAction>
#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QLayout>
#include <QKeyEvent>
#include <QStackedWidget>
#include <QSet>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QProcess>
#include <QtEndian>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <obs-module.h>
#include "../core/clip_export_service.hpp"
#include "../core/audio_manager.hpp"
#include "../core/config.hpp"
#include "../core/service_manager.hpp"
#include "../core/main_thread.hpp"
#include "../frontend/native_video_player.hpp"
#include "../frontend/obs_frontend_gateway.hpp"
#include "../frontend/playtape_main_window.hpp"
#include "../frontend/playtape_workspace.hpp"
#include "../frontend/startup_recovery_window.hpp"
#include "../frontend/source_filters_dialog.hpp"
#include "../frontend/source_properties_dialog.hpp"
#include "../frontend/first_run_wizard.hpp"
#include "../frontend/no_sources_dialog.hpp"
#include "../frontend/output_error_text.hpp"
#include "../frontend/delete_clip_dialog.hpp"
#include "../frontend/audio_mixer_card.hpp"
#include "../frontend/tr_text.hpp"
#include "../frontend/views/games_view.hpp"
#include "../frontend/views/project_links_footer.hpp"
#include "../frontend/views/studio_view.hpp"
#include "../frontend/views/selected_source_card.hpp"
#include "../frontend/views/studio_scene_dialog.hpp"
#include "../frontend/views/settings/application_page.hpp"
#include "../frontend/views/settings/audio_page.hpp"
#include "../frontend/views/settings/hotkeys_page.hpp"
#include "../frontend/views/settings/recording_page.hpp"
#include "../frontend/encoder_label.hpp"
#include "../frontend/views/settings/smart_clips_page.hpp"
#include "../frontend/workspace_theme.hpp"
#include "../frontend/window_caption_buttons.hpp"
#include "../frontend/workspace_window_frame.hpp"
#include "../platform/windows/platform_win.hpp"
#include "test_game_discovery.hpp"
#include "test_replay_controller.hpp"

namespace playtape::tests {
void run_encoder_defaults_tests();
void run_hotkeys_and_reliability_tests();
void run_diagnostics_and_updates_tests();
void run_smart_clips_tests();
void run_recording_profiles_tests();
}

void run_game_profile_tests();
void run_capture_state_tests();
void run_audio_manager_tests();
void run_clip_editor_tests();
void run_clip_library_tests();
void run_clip_save_pipeline_tests();
void run_background_runtime_tests();

// Standalone executable stub for OBS module context
extern "C" obs_module_t *obs_current_module(void)
{
	return nullptr;
}

// Standalone stub for the plugin's locale lookup (OBS_MODULE_USE_DEFAULT_LOCALE in plugin_main.cpp)
extern "C" const char *obs_module_text(const char *lookup_string)
{
	return lookup_string;
}

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

// The test binary must never show a window or a modal error dialog (it is run
// while the owner may be gaming). Force Qt's headless "minimal" platform and
// point Qt at the platform plugins shipped next to Qt6Core.dll (the OBS rundir),
// since test-playtape-core.exe does not live in the rundir itself.
static void configure_headless_qt()
{
	if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
		qputenv("QT_QPA_PLATFORM", "minimal");
#ifdef _WIN32
	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
	if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM_PLUGIN_PATH")) {
		HMODULE qt_core = GetModuleHandleW(L"Qt6Core.dll");
		wchar_t path[MAX_PATH] = {};
		if (qt_core && GetModuleFileNameW(qt_core, path, MAX_PATH) > 0) {
			std::wstring dir(path);
			dir = dir.substr(0, dir.find_last_of(L"\\/")) + L"\\platforms";
			_wputenv_s(L"QT_QPA_PLATFORM_PLUGIN_PATH", dir.c_str());
		}
	}
#endif
}

static void run_theme_checks()
{
	// A-01e: load the same embedded and token-resolved stylesheet as the plugin.
	const auto &theme = playtape::frontend::get_workspace_stylesheet();
	PT_CHECK(theme.contains("QWidget#PlayTapeWorkspace"));
	PT_CHECK(theme.contains("QLabel#PlayTapeRecentHeading"));
	PT_CHECK(theme.contains("background-color: #0A0914;"));
	PT_CHECK(theme.contains("#7A5CFF")); // A+: accentStrong (primary actions, selected clip)
	PT_CHECK(theme.contains("#FF4655")); // A+: record (window-close hover / REC family)
	PT_CHECK(theme.contains("#171233")); // A+: surface
	PT_CHECK(theme.contains("min-width: 76px")); // AP-02: rail width
	PT_CHECK(theme.contains("QFrame#PlayTapeClipCard:focus")); // AP-04: card focus ring
	PT_CHECK(theme.contains("PlayTapeClipBadgeExport")); // AP-04: card badges are QSS classes
	PT_CHECK(theme.contains("QToolButton.PlayTapeNavBtn"));
	PT_CHECK(theme.contains("\"Inter\", \"Segoe UI Variable Display\""));
	PT_CHECK(theme.contains("checkmark.svg"));
	PT_CHECK(QFile(QStringLiteral(":/playtape/theme/checkmark.svg")).exists());
	PT_CHECK(theme.contains("QWidget#PlayTapeCaptionButtons"));
	PT_CHECK(theme.contains("QToolButton#PlayTapeWindowClose"));
	PT_CHECK(!theme.contains('@'));
	const auto &source_theme = playtape::frontend::get_source_dialog_stylesheet();
	PT_CHECK(source_theme.contains("QDialog#OBSBasicProperties"));
	PT_CHECK(source_theme.contains("QDialog#OBSBasicFilters"));
	// The OBS properties view is a QScrollArea with its own viewport
	// background; styling only the dialog frame left it looking like OBS.
	PT_CHECK(source_theme.contains("QAbstractScrollArea"));
	PT_CHECK(source_theme.contains("QComboBox"));
	PT_CHECK(source_theme.contains("QSpinBox"));
	PT_CHECK(source_theme.contains("checkmark.svg"));
	PT_CHECK(!source_theme.contains('@'));

	// WIN-04: the PlayTape-owned dialogs reuse the same theme, retargeted to
	// their own object names so no OBS dialog is shown in the normal path.
	const auto &pt_source_theme = playtape::frontend::get_playtape_source_dialog_stylesheet();
	PT_CHECK(pt_source_theme.contains("QDialog#PlayTapeSourceProperties"));
	PT_CHECK(pt_source_theme.contains("QDialog#PlayTapeSourceFilters"));
	PT_CHECK(!pt_source_theme.contains("OBSBasic"));
	PT_CHECK(!pt_source_theme.contains('@'));

	{
		playtape::frontend::SourcePropertiesDialog dialog(nullptr);
		PT_CHECK(dialog.objectName() == QStringLiteral("PlayTapeSourceProperties"));
		PT_CHECK(!dialog.windowTitle().isEmpty());
		PT_CHECK(dialog.findChild<QDialogButtonBox *>() != nullptr);
		PT_CHECK(dialog.findChild<QLabel *>() != nullptr);
	}
	{
		playtape::frontend::SourceFiltersDialog dialog(nullptr);
		PT_CHECK(dialog.objectName() == QStringLiteral("PlayTapeSourceFilters"));
		PT_CHECK(!dialog.windowTitle().isEmpty());
		PT_CHECK(dialog.findChild<QDialogButtonBox *>() != nullptr);
		PT_CHECK(dialog.findChild<QLabel *>() != nullptr);
	}

	// The OBS properties view is a scroll area; its viewport used to paint
	// the stock OBS background inside otherwise PlayTape-looking dialogs.
	QDialog probe;
	probe.setObjectName("OBSBasicProperties");
	probe.resize(360, 240);
	auto *scroll = new QScrollArea(&probe);
	scroll->setWidgetResizable(true);
	auto *content = new QWidget;
	auto *form = new QFormLayout(content);
	form->addRow(QStringLiteral("Label"), new QLineEdit(content));
	scroll->setWidget(content);
	auto *probe_layout = new QVBoxLayout(&probe);
	probe_layout->addWidget(scroll);
	probe.setStyleSheet(source_theme);
	probe.show();
	QCoreApplication::processEvents();
	const QImage shot = probe.grab().toImage();
	const QPoint viewport_center = scroll->mapTo(&probe, scroll->viewport()->rect().center());
	const QColor sample = shot.pixelColor(viewport_center);
	std::cout << "source dialog viewport rgb=" << sample.red() << "," << sample.green() << ","
		  << sample.blue() << std::endl;
	PT_CHECK(sample == QColor(10, 9, 20));
	probe.hide();
}

static void run_startup_visibility_checks()
{
	using playtape::frontend::PlayTapeWorkspace;
	// No initialization means no hidden start, even with a tray requested.
	PT_CHECK(!PlayTapeWorkspace::should_start_hidden({false, true, true, true, true, true}));
	// Tray unavailable or its icon not visible means the window must show.
	PT_CHECK(!PlayTapeWorkspace::should_start_hidden({true, false, true, true, false, false}));
	PT_CHECK(!PlayTapeWorkspace::should_start_hidden({true, true, false, true, false, false}));
	// Ordinary start with a ready tray stays visible.
	PT_CHECK(!PlayTapeWorkspace::should_start_hidden({true, true, true, false, false, false}));
	// Every explicit minimize source hides only with an initialized, visible tray.
	PT_CHECK(PlayTapeWorkspace::should_start_hidden({true, true, true, true, false, false}));
	PT_CHECK(PlayTapeWorkspace::should_start_hidden({true, true, true, false, true, false}));
	PT_CHECK(PlayTapeWorkspace::should_start_hidden({true, true, true, false, false, true}));
}

void run_generated_clip_player_checks(); // tests/test_native_video_player.cpp

static void run_video_player_checks()
{
	// Runtime check for the player clock/render path. It decodes a generated
	// 240 fps clip, which used to play in slow motion (one frame per UI tick)
	// and did a full-resolution sws + 33 MB copy for every displayed frame.
	const QString ffmpeg = playtape::core::ClipExportService::find_ffmpeg_executable();
	if (ffmpeg.isEmpty()) {
		std::cout << "video player test skipped: ffmpeg not found" << std::endl;
		return;
	}

	QTemporaryDir dir;
	if (!dir.isValid()) {
		std::cout << "video player test skipped: no temporary directory" << std::endl;
		return;
	}
	const QString clip = dir.filePath(QStringLiteral("player-240fps.mp4"));
	QProcess generator;
	generator.start(ffmpeg, QStringList{QStringLiteral("-y"), QStringLiteral("-v"), QStringLiteral("error"),
					    QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
					    QStringLiteral("testsrc2=size=320x180:rate=240:duration=2"),
					    QStringLiteral("-c:v"), QStringLiteral("mpeg4"), QStringLiteral("-q:v"),
					    QStringLiteral("6"), QDir::toNativeSeparators(clip)});
	if (!generator.waitForFinished(30000) || generator.exitCode() != 0) {
		std::cout << "video player test skipped: clip generation failed" << std::endl;
		return;
	}

	playtape::frontend::NativeVideoPlayer player;
	player.resize(480, 270);
	PT_CHECK(player.load(clip));
	PT_CHECK(player.has_video());
	PT_CHECK(player.video_width() == 320);
	PT_CHECK(player.video_height() == 180);
	PT_CHECK(player.audio_track_count() == 0);
	PT_CHECK(player.duration() >= 1800 && player.duration() <= 2200);

	player.play();
	PT_CHECK(player.is_playing());
	QEventLoop loop;
	QTimer::singleShot(900, &loop, &QEventLoop::quit);
	loop.exec();

	const qint64 position = player.position();
	std::cout << "video player position after 900 ms: " << position << " ms" << std::endl;
	// Slow motion (one decoded frame per 10 ms tick) would stop around 375 ms;
	// fast double-rate playback would pass 1500 ms.
	PT_CHECK(position >= 650 && position <= 1300);

	player.pause();
	PT_CHECK(!player.is_playing());
	player.seek(1500);
	std::cout << "video player position after seek: " << player.position() << " ms" << std::endl;
	PT_CHECK(player.position() >= 1350 && player.position() <= 1650);

	// PERF-01b: rapid requests must coalesce and cancel stale decodes instead of
	// queueing work or leaving is_seeking() stuck.
	for (int i = 0; i < 12; ++i) {
		player.seek(200 + i * 100);
	}
	QElapsedTimer coalesce_clock;
	coalesce_clock.start();
	while (player.is_seeking() && coalesce_clock.elapsed() < 15000) {
		QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
	}
	PT_CHECK(!player.is_seeking());
	PT_CHECK(player.position() >= 1200 && player.position() <= 1500);

	// Play the last 200 ms: the buffered frame at the container duration must
	// be consumed and the timer must stop at EOF, not spin forever.
	player.seek(1800);
	player.play();
	QEventLoop end_loop;
	QTimer::singleShot(600, &end_loop, &QEventLoop::quit);
	end_loop.exec();
	std::cout << "video player position after end: " << player.position() << " ms" << std::endl;
	PT_CHECK(!player.is_playing());
	PT_CHECK(player.position() >= 1900);

	player.unload();
	PT_CHECK(!player.has_video());
}

// A deterministic sink with short writes and periodic backpressure. No OS audio device.
class PlaybackTestSink : public QIODevice {
public:
	PlaybackTestSink() { open(QIODevice::WriteOnly | QIODevice::Unbuffered); }
	bool isSequential() const override { return true; }
	bool reset() override
	{
		bytes.clear();
		++resets;
		return true;
	}

	QByteArray bytes;
	int resets = 0;
	int short_writes = 0;
	int blocked_writes = 0;
	QElapsedTimer *clock = nullptr;
	qint64 first_write_ms = -1;

protected:
	qint64 readData(char *, qint64) override { return -1; }
	qint64 writeData(const char *data, qint64 length) override
	{
		if (first_write_ms < 0 && clock) first_write_ms = clock->elapsed();
		if (++m_calls % 4 == 0) {
			++blocked_writes;
			return 0;
		}
		const qint64 accepted = std::min(length, qint64{1024});
		if (accepted < length) ++short_writes;
		bytes.append(data, accepted);
		return accepted;
	}

private:
	int m_calls = 0;
};

static void run_player_audio_checks()
{
	const QString ffmpeg = playtape::core::ClipExportService::find_ffmpeg_executable();
	QTemporaryDir dir;
	PT_CHECK(!ffmpeg.isEmpty() && dir.isValid());
	if (ffmpeg.isEmpty() || !dir.isValid()) return;

	const auto wait_ms = [](int ms) {
		QEventLoop loop;
		QTimer::singleShot(ms, &loop, &QEventLoop::quit);
		loop.exec();
	};
	for (const int fps : {30, 60, 120, 240}) {
		const auto clip = dir.filePath(QStringLiteral("player-%1.mkv").arg(fps));
		QProcess generator;
		generator.start(ffmpeg, {"-y", "-v", "error", "-f", "lavfi", "-i",
			QStringLiteral("testsrc2=size=160x90:rate=%1:duration=2").arg(fps),
			"-f", "lavfi", "-i", QStringLiteral(R"(aevalsrc=if(lt(t\,1)\,0.35\,-0.35):s=44100:d=2)"),
			"-c:v", "mpeg4", "-bf", "2", "-g", QString::number(fps / 2), "-c:a", "pcm_s16le",
			QDir::toNativeSeparators(clip)});
		const bool generated = generator.waitForFinished(30000) &&
			generator.exitStatus() == QProcess::NormalExit && generator.exitCode() == 0;
		PT_CHECK(generated);
		if (!generated) {
			std::cerr << generator.readAllStandardError().constData() << std::endl;
			continue;
		}

		PlaybackTestSink audio;
		playtape::frontend::NativeVideoPlayer player(audio);
		qint64 last_frame_ms = -1;
		QObject::connect(&player, &playtape::frontend::NativeVideoPlayer::frame_rendered, &player,
			[&last_frame_ms](qint64 ms) { last_frame_ms = ms; });
		const bool loaded = player.load(clip);
		PT_CHECK(loaded && player.has_audio() && player.audio_track_count() == 1);
		if (!loaded) continue;
		player.play();
		wait_ms(380);
		PT_CHECK(player.position() >= 200 && player.position() <= 600);
		PT_CHECK(audio.bytes.size() > 4096);
		if (audio.bytes.size() > 4096) {
			PT_CHECK(qFromLittleEndian<qint16>(audio.bytes.constData() + 2048) > 4000);
		}
		const int before_seeks = audio.resets;
		player.seek(700);
		PT_CHECK(audio.resets == before_seeks + 1);
		PT_CHECK(player.position() >= 650 && player.position() <= 780);
		wait_ms(100);
		player.seek(450);
		PT_CHECK(audio.resets == before_seeks + 2);
		PT_CHECK(player.position() >= 400 && player.position() <= 530);
		wait_ms(100);
		const int old_resets = audio.resets;
		player.seek(1300);
		PT_CHECK(audio.resets == old_resets + 1 && audio.bytes.isEmpty());
		PT_CHECK(player.position() >= 1250 && player.position() <= 1380);
		wait_ms(260);
		player.pause();
		const qsizetype paused_bytes = audio.bytes.size();
		PT_CHECK(paused_bytes > 4096);
		if (paused_bytes > 4096) {
			PT_CHECK(qFromLittleEndian<qint16>(audio.bytes.constData() + 2048) < -4000);
		}
		wait_ms(80);
		PT_CHECK(audio.bytes.size() == paused_bytes);
		player.play();
		wait_ms(1800);
		PT_CHECK(!player.is_playing());
		PT_CHECK(player.position() == player.duration());
		PT_CHECK(last_frame_ms >= 2000 - (1000 / fps + 2));
		PT_CHECK(audio.short_writes > 0 && audio.blocked_writes > 0);
		// ~700 ms after seeking. Samples before the seek must not remain queued.
		// The async seek resumes audio at the target frame, so a few packets of
		// the new position may still be in flight compared with the old path.
		PT_CHECK(audio.bytes.size() >= 100000 && audio.bytes.size() <= 145000);
		const qsizetype bytes_after_seek = audio.bytes.size();
		const qint64 last_frame_after_eof = last_frame_ms;
		// Reopening the same path must not keep the previous clock or PCM queue.
		PT_CHECK(player.load(clip));
		PT_CHECK(!player.is_playing());
		PT_CHECK(player.position() <= 100);
		PT_CHECK(player.audio_track_count() == 1);
		std::cout << fps << " fps AV: last frame " << last_frame_after_eof << " ms, "
			  << bytes_after_seek << " PCM bytes after seek" << std::endl;
	}

	// Audio track starting after the video: it must not be played from t=0.
	const auto delayed_clip = dir.filePath(QStringLiteral("player-delayed-audio.mkv"));
	QProcess delayed_generator;
	delayed_generator.start(ffmpeg, {"-y", "-v", "error", "-f", "lavfi", "-i",
		"testsrc2=size=160x90:rate=30:duration=2.4", "-itsoffset", "0.6",
		"-f", "lavfi", "-i", "sine=frequency=440:sample_rate=48000:duration=1.4",
		"-map", "0:v:0", "-map", "1:a:0", "-c:v", "mpeg4", "-bf", "2", "-g", "15",
		"-c:a", "pcm_s16le", QDir::toNativeSeparators(delayed_clip)});
	const bool delayed_generated = delayed_generator.waitForFinished(30000) &&
		delayed_generator.exitStatus() == QProcess::NormalExit && delayed_generator.exitCode() == 0;
	PT_CHECK(delayed_generated);
	if (delayed_generated) {
		PlaybackTestSink audio;
		QElapsedTimer clock;
		audio.clock = &clock;
		playtape::frontend::NativeVideoPlayer player(audio);
		PT_CHECK(player.load(delayed_clip));
		PT_CHECK(player.has_audio());
		clock.start();
		player.play();
		QEventLoop loop;
		QTimer::singleShot(1000, &loop, &QEventLoop::quit);
		loop.exec();
		std::cout << "delayed audio first write: " << audio.first_write_ms << " ms" << std::endl;
		PT_CHECK(audio.first_write_ms >= 500 && audio.first_write_ms <= 950);
		PT_CHECK(audio.bytes.size() > 4096);
		player.pause();
	}
}

static qint64 process_private_bytes()
{
#ifdef _WIN32
	using Fn = BOOL(WINAPI *)(HANDLE, PPROCESS_MEMORY_COUNTERS, DWORD);
	static const Fn fn = reinterpret_cast<Fn>(
		GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "K32GetProcessMemoryInfo"));
	if (!fn) return -1;
	PROCESS_MEMORY_COUNTERS_EX counters{};
	counters.cb = sizeof(counters);
	return fn(GetCurrentProcess(), reinterpret_cast<PPROCESS_MEMORY_COUNTERS>(&counters),
		  sizeof(counters))
		? static_cast<qint64>(counters.PrivateUsage)
		: -1;
#else
	return -1;
#endif
}

static void run_video_benchmark()
{
	const QString ffmpeg = playtape::core::ClipExportService::find_ffmpeg_executable();
	QTemporaryDir dir;
	if (ffmpeg.isEmpty() || !dir.isValid()) {
		std::cout << "video benchmark skipped: ffmpeg/temp unavailable" << std::endl;
		return;
	}

	struct Spec {
		const char *label;
		const char *lavfi;
		const char *codec;
		const char *preset;
	};
	const Spec specs[] = {
		{"1080p_h264", "testsrc2=size=1920x1080:rate=60:duration=2", "libx264", "ultrafast"},
		{"4k_h264", "testsrc2=size=3840x2160:rate=60:duration=2", "libx264", "ultrafast"},
		{"1080p_av1", "testsrc2=size=1920x1080:rate=60:duration=2", "libsvtav1", "13"},
		{"4k_av1", "testsrc2=size=3840x2160:rate=60:duration=2", "libsvtav1", "13"},
	};

	std::cout << "clip,load_ms,seek_ms,max_ui_gap_ms,max_seek_gap_ms,private_delta_mb,position_ms,hw" << std::endl;
	for (const auto &spec : specs) {
		const QString clip = dir.filePath(QStringLiteral("%1.mkv").arg(spec.label));
		QProcess generator;
		const bool av1 = QString::fromLatin1(spec.codec) == QStringLiteral("libsvtav1");
		generator.start(ffmpeg, {"-y", "-v", "error", "-f", "lavfi", "-i", spec.lavfi,
					 "-c:v", spec.codec, "-preset", spec.preset, "-crf",
					 av1 ? "50" : "35", "-pix_fmt", "yuv420p",
					 QDir::toNativeSeparators(clip)});
		const bool generated = generator.waitForFinished(180000) &&
			generator.exitStatus() == QProcess::NormalExit && generator.exitCode() == 0;
		if (!generated) {
			std::cout << spec.label << ",generate_failed,,,," << std::endl;
			continue;
		}

		playtape::frontend::NativeVideoPlayer player;
		player.resize(1280, 720);
		const qint64 before_bytes = process_private_bytes();
		QElapsedTimer load_timer;
		load_timer.start();
		const bool loaded = player.load(clip);
		const qint64 load_ms = load_timer.elapsed();
		const qint64 after_bytes = process_private_bytes();

		int max_ui_gap_ms = 0;
		if (loaded) {
			QElapsedTimer ui_clock;
			ui_clock.start();
			qint64 last_tick = ui_clock.elapsed();
			QTimer heartbeat;
			heartbeat.setInterval(5);
			QObject::connect(&heartbeat, &QTimer::timeout, &heartbeat, [&]() {
				const qint64 now = ui_clock.elapsed();
				max_ui_gap_ms = std::max(max_ui_gap_ms, static_cast<int>(now - last_tick));
				last_tick = now;
			});
			heartbeat.start();
			player.play();
			QEventLoop loop;
			QTimer::singleShot(1200, &loop, &QEventLoop::quit);
			loop.exec();
			player.pause();
			heartbeat.stop();
		}

		QElapsedTimer seek_timer;
		seek_timer.start();
		int max_seek_gap_ms = 0;
		if (loaded) {
			// PERF-01: the seek runs off the UI thread. Measure the longest
			// heartbeat gap while the benchmark waits for the frame.
			QElapsedTimer seek_clock;
			seek_clock.start();
			qint64 last_seek_tick = 0;
			QTimer seek_heartbeat;
			seek_heartbeat.setInterval(5);
			QObject::connect(&seek_heartbeat, &QTimer::timeout, &seek_heartbeat, [&]() {
				const qint64 now = seek_clock.elapsed();
				max_seek_gap_ms = std::max(max_seek_gap_ms, static_cast<int>(now - last_seek_tick));
				last_seek_tick = now;
			});
			seek_heartbeat.start();

			player.seek(1500);
			QEventLoop seek_loop;
			QTimer seek_poll;
			seek_poll.setInterval(5);
			QObject::connect(&seek_poll, &QTimer::timeout, &seek_loop, [&]() {
				if (!player.is_seeking()) {
					seek_loop.quit();
				}
			});
			seek_poll.start();
			QTimer::singleShot(30000, &seek_loop, &QEventLoop::quit);
			seek_loop.exec();
			seek_heartbeat.stop();
		}
		const qint64 seek_ms = seek_timer.elapsed();
		const qint64 delta_mb = before_bytes >= 0 && after_bytes >= 0
			? (after_bytes - before_bytes) / (1024 * 1024)
			: -1;
		if (loaded) {
			// The benchmark also verifies the decoded frame after seek, including
			// the D3D11VA transfer path for 4K AV1.
			PT_CHECK(player.has_video());
			PT_CHECK(player.duration() >= 1800 && player.duration() <= 2200);
			PT_CHECK(player.position() >= 1350 && player.position() <= 1650);
		}
		std::cout << spec.label << "," << load_ms << "," << seek_ms << "," << max_ui_gap_ms << ","
			  << max_seek_gap_ms << "," << delta_mb << "," << (loaded ? player.position() : -1)
			  << "," << (loaded && player.hardware_decoding() ? 1 : 0) << std::endl;
		player.unload();
	}
}

static void run_output_folder_checks()
{
	using playtape::frontend::RecordingSettingsPage;
	QTemporaryDir root;
	PT_CHECK(root.isValid());
	if (!root.isValid()) return;

	QString error;
	const QString valid = root.filePath(QStringLiteral("nagrania_ąćęłńóśźż"));
	PT_CHECK(RecordingSettingsPage::prepare_output_folder(valid, &error));
	PT_CHECK(error.isEmpty());
	PT_CHECK(QFileInfo(valid).isDir());
	// An existing folder is valid too.
	PT_CHECK(RecordingSettingsPage::prepare_output_folder(valid, &error));

	const QString file_path = root.filePath(QStringLiteral("plik.txt"));
	QFile file(file_path);
	PT_CHECK(file.open(QIODevice::WriteOnly));
	PT_CHECK(file.write("x", 1) == 1);
	file.close();

	error.clear();
	PT_CHECK(!RecordingSettingsPage::prepare_output_folder(file_path, &error));
	PT_CHECK(!error.isEmpty());
	error.clear();
	PT_CHECK(!RecordingSettingsPage::prepare_output_folder(file_path + QStringLiteral("/podkatalog"), &error));
	PT_CHECK(!error.isEmpty());
	error.clear();
	PT_CHECK(!RecordingSettingsPage::prepare_output_folder(QString(), &error));
	PT_CHECK(!error.isEmpty());

	// REL-10: a failed update must not replace the working folder.
	const auto old_path = playtape::Config::instance().data().recordings_path;
	{
		RecordingSettingsPage page;
		QString set_error;
		PT_CHECK(page.set_output_folder(valid, &set_error));
		auto *label = page.findChild<QLabel *>(QStringLiteral("PlayTapeRecordingFolder"));
		PT_CHECK(label != nullptr);
		PT_CHECK(playtape::Config::instance().data().recordings_path == valid.toStdString());
		const QString previous_label = label ? label->text() : QString();

		set_error.clear();
		PT_CHECK(!page.set_output_folder(file_path, &set_error));
		PT_CHECK(!set_error.isEmpty());
		if (label) {
			PT_CHECK(label->text() == previous_label);
		}
		PT_CHECK(playtape::Config::instance().data().recordings_path == valid.toStdString());
	}
	playtape::Config::instance().update([&](playtape::ConfigData &d) { d.recordings_path = old_path; });
	std::cout << "[PASS] output folder validation (REL-10)" << std::endl;
}

static void run_host_window_checks()
{
	playtape::frontend::PlayTapeMainWindow window(new QLabel(QStringLiteral("content")));
	PT_CHECK(window.windowTitle() == QStringLiteral("PlayTape"));
	PT_CHECK(window.centralWidget() != nullptr);
	bool close_requested = false;
	QObject::connect(&window, &playtape::frontend::PlayTapeMainWindow::close_requested,
			 &window, [&close_requested]() { close_requested = true; });
	window.close();
	PT_CHECK(close_requested);

	// WIN-06: the header owns minimize/maximize/restore/close and the native
	// frame is hidden only when the custom frame property is set.
	playtape::frontend::PlayTapeMainWindow caption_window(new QLabel(QStringLiteral("content")));
	caption_window.setProperty("playtapeCustomFrame", true);
	playtape::frontend::WindowCaptionButtons caption;
	caption.set_window(&caption_window);
	PT_CHECK(!caption.isHidden());

	auto *minimize = caption.findChild<QToolButton *>(QStringLiteral("PlayTapeWindowMinimize"));
	auto *maximize = caption.findChild<QToolButton *>(QStringLiteral("PlayTapeWindowMaximize"));
	auto *close = caption.findChild<QToolButton *>(QStringLiteral("PlayTapeWindowClose"));
	PT_CHECK(minimize && maximize && close);
	if (minimize && maximize && close) {
		PT_CHECK(!minimize->toolTip().isEmpty() && !maximize->toolTip().isEmpty() && !close->toolTip().isEmpty());

		minimize->click();
		QCoreApplication::processEvents();
		PT_CHECK(caption_window.isMinimized());
		caption_window.showNormal();
		QCoreApplication::processEvents();

		maximize->click();
		QCoreApplication::processEvents();
		PT_CHECK(caption_window.isMaximized());
		PT_CHECK(maximize->property("playtapeRestoreMode").toBool());
		maximize->click();
		QCoreApplication::processEvents();
		PT_CHECK(!caption_window.isMaximized());
		PT_CHECK(!maximize->property("playtapeRestoreMode").toBool());

		bool caption_close_requested = false;
		QObject::connect(&caption_window, &playtape::frontend::PlayTapeMainWindow::close_requested,
				 &caption_window, [&caption_close_requested]() { caption_close_requested = true; });
		close->click();
		QCoreApplication::processEvents();
		PT_CHECK(caption_close_requested);
	}

	caption.set_window(nullptr);
	PT_CHECK(caption.isHidden());
	caption_window.setProperty("playtapeCustomFrame", false);
	caption.set_window(&caption_window);
	PT_CHECK(caption.isHidden());
}

static void run_startup_recovery_checks()
{
	playtape::frontend::StartupRecoveryWindow recovery(QStringLiteral("test detail"));
	auto *detail = recovery.findChild<QLabel *>(QStringLiteral("PlayTapeStartupDetail"));
	auto *retry = recovery.findChild<QPushButton *>(QStringLiteral("PlayTapeStartupRetry"));
	auto *logs = recovery.findChild<QPushButton *>(QStringLiteral("PlayTapeStartupOpenLogs"));
	PT_CHECK(detail && detail->text() == QStringLiteral("test detail"));
	PT_CHECK(retry && !retry->text().isEmpty());
	PT_CHECK(logs && !logs->text().isEmpty());

	bool retried = false;
	QObject::connect(&recovery, &playtape::frontend::StartupRecoveryWindow::retry_requested,
			 &recovery, [&retried]() { retried = true; });
	if (retry) retry->click();
	PT_CHECK(retried);

	recovery.set_detail(QStringLiteral("second detail"));
	PT_CHECK(detail && detail->text() == QStringLiteral("second detail"));
}

static void run_player_checks()
{
	run_video_player_checks();
	run_generated_clip_player_checks();
}

static void run_studio_empty_layout_checks()
{
	run_theme_checks();
	run_startup_visibility_checks();
	run_host_window_checks();
	run_output_folder_checks();
	run_startup_recovery_checks();
	run_player_checks();

	struct QuickAction {
		const char *object_name;
		const char *english_text;
	};
	const QuickAction quick_actions[] = {
		{"PlayTapeStudioAddGame", "+ Game"},
		{"PlayTapeStudioAddWindow", "+ Window"},
		{"PlayTapeStudioAddDisplay", "+ Screen"},
		{"PlayTapeStudioAddCamera", "+ Camera"},
		{"PlayTapeStudioAddImage", "+ Image"},
		{"PlayTapeStudioAddText", "+ Text"},
		{"PlayTapeStudioAddOverlay", "+ Overlay"},
	};

	playtape::frontend::StudioView studio;
	// Set the English labels before the first layout pass, as a real en-US profile does.
	for (const auto &action : quick_actions) {
		auto *button = studio.findChild<QPushButton *>(action.object_name);
		PT_CHECK(button != nullptr);
		if (button) {
			button->setText(QString::fromLatin1(action.english_text));
		}
	}
	auto *preview = studio.findChild<QPushButton *>("PlayTapeStudioPreviewEnable");
	PT_CHECK(preview != nullptr);
	if (preview) {
		preview->setText(QStringLiteral("Enable preview"));
	}

	studio.setStyleSheet(playtape::frontend::get_workspace_stylesheet());
	studio.resize(1040, 650);
	studio.set_sources_available(false);
	studio.set_preview_enabled(false);
	studio.show();
	QCoreApplication::processEvents();
	if (studio.layout()) {
		studio.layout()->activate();
	}
	PT_CHECK(studio.width() == 1040);
	PT_CHECK(studio.height() == 650);

	for (const auto &action : quick_actions) {
		auto *button = studio.findChild<QPushButton *>(action.object_name);
		PT_CHECK(button != nullptr);
		if (!button) {
			continue;
		}
		PT_CHECK(button->isVisible());
		PT_CHECK(!button->text().isEmpty());
		PT_CHECK(button->focusPolicy() != Qt::NoFocus);
		PT_CHECK(button->width() >= button->sizeHint().width());
		PT_CHECK(button->height() >= button->sizeHint().height());
		const QRect button_rect(button->mapTo(&studio, QPoint(0, 0)), button->size());
		PT_CHECK(studio.rect().contains(button_rect.topLeft()));
		PT_CHECK(studio.rect().contains(button_rect.bottomRight()));
	}

	if (preview) {
		PT_CHECK(preview->isVisible());
		PT_CHECK(preview->width() >= preview->sizeHint().width());
		PT_CHECK(preview->height() >= preview->sizeHint().height());
		PT_CHECK(preview->focusPolicy() != Qt::NoFocus);

		int preview_requests = 0;
		QObject::connect(&studio, &playtape::frontend::StudioView::preview_requested, &studio,
				 [&preview_requests](bool enabled) {
					 if (enabled) ++preview_requests;
				 });
		preview->click();
		PT_CHECK(preview_requests == 1);
	}

	auto *actions = studio.findChild<QWidget *>("PlayTapeStudioSourceActions");
	PT_CHECK(actions != nullptr);
	if (actions) {
		PT_CHECK(actions->isHidden());
	}

	auto *add_source = studio.findChild<QPushButton *>("PlayTapeStudioAddSource");
	PT_CHECK(add_source != nullptr);
	if (add_source) {
		PT_CHECK(add_source->isVisible());
		PT_CHECK(add_source->width() >= add_source->sizeHint().width());
	}


	const QString screenshot_path = qEnvironmentVariable("PLAYTAPE_STUDIO_SHOT");
	if (!screenshot_path.isEmpty()) {
		studio.grab().save(screenshot_path, "PNG");
	}

	studio.hide();
}

// UX-22c: meters run only while the mixer is on screen; it catches up when shown (AP-06a: standalone card).
static void check_mixer_follows_screen()
{
	auto &audio = playtape::core::AudioManager::instance();
	playtape::frontend::AudioMixerCard mixer;
	PT_CHECK(!mixer.meter_updates_active());

	const float previous_volume = audio.get_game_audio_volume();
	audio.set_game_audio_volume(1.5f); // changed while hidden
	mixer.show();
	mixer.resize(1200, 600); // page-width card, like the real mixer page
	for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
	PT_CHECK(mixer.meter_updates_active());
	PT_CHECK(mixer.findChildren<QSlider *>().value(0)->value() == 150);
	audio.set_game_audio_volume(previous_volume);

	for (const char *name : {"PlayTapeMixerGameVolume", "PlayTapeMixerMicVolume", "PlayTapeMixerSystemVolume"}) {
		auto *volume = mixer.findChild<QLabel *>(name);
		PT_CHECK(volume && volume->isVisible() && volume->width() >= volume->sizeHint().width());
	}
	const auto plain = [](QLabel *label) { return label ? label->text().remove("<b></b>").remove("<b>").remove("</b>") : QString(); };
	const char *titles[] = {"PlayTapeMixerGameTitle", "PlayTapeMixerMicTitle", "PlayTapeMixerSystemTitle"};
	const char *statuses[] = {"PlayTapeMixerGameStatus", "PlayTapeMixerMicStatus", "PlayTapeMixerSystemStatus"};
	for (int i = 0; i < 3; ++i) {
		auto *title = mixer.findChild<QLabel *>(titles[i]);
		auto *status = mixer.findChild<QLabel *>(statuses[i]);
		PT_CHECK(title != nullptr && plain(title).size() <= 12);
		PT_CHECK(status != nullptr && plain(status).size() <= 10 && !status->toolTip().isEmpty());
	}

	mixer.hide();
	QCoreApplication::processEvents();
	PT_CHECK(!mixer.meter_updates_active());
}

// UX-29: Studio sits below the buffer buttons, so save and stop keep the card width to themselves.
// (Headless test fonts are far wider than the app's, so text widths are checked on the tour PNGs.)
static void check_home_button_rows()
{
	playtape::frontend::GamesView games;
	games.set_replay_state(playtape::ReplayState::Buffering, 60);
	games.resize(1040, 664); // the content area of a 1280x720 window
	games.show();
	QCoreApplication::processEvents();
	// AP-03: header capture bar owns save/buffer actions; quick-action tiles remain.
	PT_CHECK(games.findChild<QPushButton *>("PlayTapeDashboardSave") == nullptr);
	PT_CHECK(games.findChild<QPushButton *>("PlayTapeManualReplay") == nullptr);
	PT_CHECK(games.findChild<QPushButton *>("PlayTapeDashboardStudio") != nullptr);
	PT_CHECK(games.findChild<QFrame *>("PlayTapeGamesIntegrations") != nullptr); // AP-06c section exists
	PT_CHECK(games.findChild<QPushButton *>("PlayTapeTileShortClip") != nullptr);
	PT_CHECK(games.findChild<QPushButton *>("PlayTapeTileMarkMoment") != nullptr);
	PT_CHECK(games.findChild<QPushButton *>("PlayTapeTileEditLatest") != nullptr);
	std::cout << "[PASS] AP-03 home tiles replace card buttons" << std::endl;
}

// UI-05: the chips open the recording settings and the title says how much is being recorded.
static void check_home_chips()
{
	playtape::frontend::GamesView games;
	int opened = 0;
	QObject::connect(&games, &playtape::frontend::GamesView::open_settings_requested, &games,
			 [&opened]() { ++opened; });
	games.set_replay_state(playtape::ReplayState::Buffering, 95);
	auto *buffer = games.findChild<QPushButton *>("PlayTapeChipBuffer");
	PT_CHECK(buffer && buffer->text() == QStringLiteral("95 s"));
	bool says_length = false;
	for (const auto *label : games.findChildren<QLabel *>("PlayTapeCaptureTitle")) {
		says_length = says_length || label->text().contains("95");
	}
	PT_CHECK(says_length);
	buffer->click();
	PT_CHECK(opened == 1);
}

// WIN-01: restored geometry fits the usable area on either side of the virtual desktop.
static void check_window_frame_fit()
{
	using playtape::frontend::fit_window_frame;
	const QRect work(0, 0, 1920, 1032);
	PT_CHECK(fit_window_frame(QRect(0, 0, 1920, 1080), work) == work);
	const QRect left(-1920, 48, 1920, 1032);
	PT_CHECK(fit_window_frame(QRect(-1940, 0, 1100, 800), left) == QRect(-1920, 48, 1100, 800));
	const QRect normal(100, 120, 900, 700);
	PT_CHECK(fit_window_frame(normal, work) == normal);
}

// A-01d2: the extracted view owns the native canvas and forwards source selection.
static void check_studio_view_basics()
{
	playtape::frontend::StudioView studio;
	PT_CHECK(studio.canvas_container()->objectName() == "StudioCanvasFrame");
	PT_CHECK(studio.canvas_container()->testAttribute(Qt::WA_NativeWindow));
	int selected = -1;
	QObject::connect(&studio, &playtape::frontend::StudioView::source_selected,
			 &studio, [&selected](int row) { selected = row; });
	studio.sources_list()->addItem(QStringLiteral("Game Capture"));
	studio.sources_list()->setCurrentRow(0);
	PT_CHECK(selected == 0);
	studio.set_sources_available(false);
	PT_CHECK(studio.sources_list()->isHidden());
	studio.set_sources_available(true);
	PT_CHECK(!studio.sources_list()->isHidden());
	auto *pin = studio.findChild<QPushButton *>("PlayTapeStudioProfilePin");
	PT_CHECK(pin != nullptr);
	if (pin) {
		studio.set_profile_pin(true, QStringLiteral("Pinned"));
		PT_CHECK(pin->property("profilePinned").toBool());
		studio.set_profile_pin(false, QStringLiteral("Pin"));
		PT_CHECK(!pin->property("profilePinned").toBool());
	}
	// UX-22c/Studio: the scene selector exposes existing scenes without changing the current one.
	studio.set_scenes({QStringLiteral("Main"), QStringLiteral("Gaming")}, QStringLiteral("Gaming"));
	PT_CHECK(studio.scene_combo() != nullptr);
	if (studio.scene_combo()) {
		PT_CHECK(studio.scene_combo()->count() == 2);
		PT_CHECK(studio.scene_combo()->currentText() == QStringLiteral("Gaming"));
		PT_CHECK(studio.scene_combo()->toolTip() == QStringLiteral("Gaming"));
	}
	int source_actions = 0;
	const auto record_action = [&source_actions]() { ++source_actions; };
	QObject::connect(&studio, &playtape::frontend::StudioView::source_list_changed, &studio, record_action);
	QObject::connect(&studio, &playtape::frontend::StudioView::aspect_mode_applied, &studio, record_action);
	studio.remove_source(nullptr);
	studio.rename_source(nullptr);
	studio.open_source_properties(nullptr);
	studio.open_source_filters(nullptr);
	studio.fit_source(nullptr);
	studio.center_source(nullptr);
	studio.stretch_source(nullptr);
	studio.reset_source(nullptr);
	PT_CHECK(source_actions == 0);
}

int main(int argc, char *argv[])
{
	configure_headless_qt();
	QApplication app(argc, argv);
	// R-04: tests run without an event loop; core posts execute inline (see test_game_discovery
	// for the queued, cross-thread case).
	playtape::core::set_main_thread_dispatch(playtape::core::MainThreadDispatch::Immediate);

	if (app.arguments().contains("--clip-library-only")) {
		run_clip_library_tests();
		const int failures = playtape::tests::pt_failures();
		std::cout << "Clip library tests: " << failures << " failures" << std::endl;
		return failures == 0 ? 0 : 1;
	}

	if (app.arguments().contains("--window-frame-only")) {
		using namespace playtape::frontend;
		auto *header = new QWidget;
		PlayTapeMainWindow window(header);
		window.set_custom_frame(true);
		PT_CHECK(window.contentsMargins() == QMargins(1, 1, 1, 1));
		QLabel title("Clips", header);
		title.setGeometry(12, 12, 80, 28);
		QPushButton action("Save", header);
		action.setGeometry(200, 12, 80, 28);
		window.show();
		PT_CHECK(is_workspace_caption_point(header, QPoint(20, 20)));
		PT_CHECK(is_workspace_caption_point(header, QPoint(120, 20)));
		PT_CHECK(!is_workspace_caption_point(header, QPoint(220, 20)));
		PT_CHECK(!is_workspace_caption_point(header, QPoint(-1, 20)));
		window.showMaximized();
		PT_CHECK(window.contentsMargins().isNull());
		window.showNormal();
		PT_CHECK(window.contentsMargins() == QMargins(1, 1, 1, 1));
		window.set_custom_frame(false);
		PT_CHECK(window.contentsMargins().isNull());
		const int failures = playtape::tests::pt_failures();
		std::cout << "Window frame tests: " << failures << " failures" << std::endl;
		return failures == 0 ? 0 : 1;
	}

	// Isolated player benchmark. Generates local H.264/AV1 clips; no app/capture.
	if (app.arguments().contains("--video-benchmark")) {
		run_video_benchmark();
		const int failures = playtape::tests::pt_failures();
		std::cout << "Video benchmark tests: " << failures << " failures" << std::endl;
		return failures == 0 ? 0 : 1;
	}

	// PLAY-01: only generated media and an in-memory sink. No OBS frontend or capture services.
	if (app.arguments().contains("--video-player-only")) {
		run_player_audio_checks();
		const int failures = playtape::tests::pt_failures();
		std::cout << "Video player tests: " << failures << " failures" << std::endl;
		return failures == 0 ? 0 : 1;
	}

	// STUDIO-04: safe layout/widget mode. It creates one StudioView, renders the source
	// dialog theme and decodes a generated clip. It never initializes ServiceManager,
	// discovery, capture, audio devices or game windows.
	if (app.arguments().contains("--studio-layout-only")) {
		run_studio_empty_layout_checks();
		const int failures = playtape::tests::pt_failures();
		std::cout << "Studio layout tests: " << failures << " failures" << std::endl;
		return failures == 0 ? 0 : 1;
	}

	std::cout << "Running PlayTape Core Foundation unit tests..." << std::endl;

	{
		using SceneDialog = playtape::frontend::StudioSceneDialog;
		SceneDialog create(SceneDialog::Action::Create, "Existing", nullptr, [](const QString &name) {
			return name == "Existing" ? QStringLiteral("Duplicate scene") : QString();
		});
		auto *name_input = create.findChild<QLineEdit *>();
		PT_CHECK(name_input != nullptr);
		if (name_input) {
			name_input->setText("  ");
			create.accept();
			PT_CHECK(create.result() != QDialog::Accepted);
			name_input->setText(" Existing ");
			create.accept();
			PT_CHECK(create.result() != QDialog::Accepted);
			name_input->setText("  Highlights  ");
			create.accept();
			PT_CHECK(create.result() == QDialog::Accepted);
			PT_CHECK(create.scene_name() == "Highlights");
		}
		SceneDialog remove(SceneDialog::Action::Remove, "<b>Highlights</b>", nullptr);
		auto *cancel = remove.focusWidget();
		PT_CHECK(cancel && qobject_cast<QPushButton *>(cancel) && static_cast<QPushButton *>(cancel)->isDefault());
		QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
		QApplication::sendEvent(&remove, &enter);
		PT_CHECK(remove.result() != QDialog::Accepted);
	}

	// UX-14d: successful stops are quiet and a refused buffer start has its own recovery text.
	{
		using playtape::frontend::output_error_text;
		using playtape::frontend::tr_text;
		const auto bad_path = tr_text("PlayTape.Output.BadPath", "Wybierz dostępny folder nagrań.");
		const auto replay_start = tr_text("PlayTape.Output.ReplayStart", "Nie udało się uruchomić bufora powtórek.");
		const auto record_stop = tr_text("PlayTape.Output.RecordStopped", "Nagrywanie zostało przerwane.");
		const auto no_space = tr_text("PlayTape.Output.NoSpace", "Zwolnij miejsce na dysku lub zmień folder nagrań.");
		const auto diagnostics = tr_text("PlayTape.Output.SeeDiagnostics", "Szczegóły znajdziesz w diagnostyce.");
		PT_CHECK(output_error_text(false, false, OBS_OUTPUT_SUCCESS).isEmpty());
		PT_CHECK(output_error_text(true, true, OBS_OUTPUT_BAD_PATH) == replay_start + " " + bad_path);
		PT_CHECK(output_error_text(false, false, OBS_OUTPUT_NO_SPACE) == record_stop + " " + no_space);
		PT_CHECK(output_error_text(true, false, OBS_OUTPUT_ERROR).endsWith(diagnostics));
		PT_CHECK(output_error_text(false, true, OBS_OUTPUT_ENCODE_ERROR) !=
			 output_error_text(false, false, OBS_OUTPUT_ENCODE_ERROR));
	}

	run_theme_checks();

	check_window_frame_fit();

	check_studio_view_basics();

	// STUDIO-03: metadata can wrap independently, and an empty card shows no phantom source status.
	{
		playtape::frontend::SelectedSourceCard card;
		for (const auto *name : {"PlayTapeStudioSourceType", "PlayTapeStudioSourceVisibility",
					"PlayTapeStudioSourceLock", "PlayTapeStudioSourceTransform"}) {
			const auto *label = card.findChild<QLabel *>(name);
			PT_CHECK(label && label->wordWrap() && label->isHidden());
		}
		const auto *fit = card.findChild<QPushButton *>("PlayTapeStudioFitBtn");
		PT_CHECK(fit && !fit->isEnabled());
	}

	// STUDIO-02: compact scene actions are keyboard reachable and protect the last scene.
	{
		using playtape::frontend::StudioView;
		StudioView studio;
		studio.setStyleSheet(playtape::frontend::get_workspace_stylesheet());
		auto *new_scene = studio.findChild<QToolButton *>("PlayTapeStudioSceneNew");
		auto *options = studio.findChild<QToolButton *>("PlayTapeStudioSceneActions");
		auto *combo = studio.scene_combo();
		PT_CHECK(new_scene && options && combo && options->menu());
		if (new_scene && options && combo && options->menu()) {
			auto *menu = options->menu();
			const auto actions = menu->actions();
			PT_CHECK(actions.size() == 2);
			PT_CHECK(!new_scene->icon().isNull() && !options->icon().isNull());
			PT_CHECK(!new_scene->accessibleName().isEmpty() && !options->accessibleName().isEmpty());
			PT_CHECK(!new_scene->text().isEmpty() && new_scene->minimumHeight() >= 34 && options->size() == QSize(38, 38)); // AP-06b
			PT_CHECK(new_scene->isEnabled() && !options->isEnabled());
			studio.set_scenes({QStringLiteral("Main")}, QStringLiteral("Main"));
			PT_CHECK(options->isEnabled());
			if (actions.size() == 2) {
				PT_CHECK(actions.at(0)->isEnabled() && !actions.at(1)->isEnabled());
				studio.set_scenes({QStringLiteral("Main"), QStringLiteral("Gaming")}, QStringLiteral("Gaming"));
				PT_CHECK(actions.at(1)->isEnabled());
				studio.set_scenes({QStringLiteral("Main")}, QStringLiteral("Main"));
				PT_CHECK(!actions.at(1)->isEnabled());
			}

			int requests = 0;
			QObject::connect(&studio, &StudioView::scene_new_requested, &studio, [&requests]() { ++requests; });
			studio.show();
			combo->setFocus();
			const auto key = [](QWidget *widget, QEvent::Type event_type, Qt::Key value) {
				QKeyEvent event(event_type, value, Qt::NoModifier);
				QApplication::sendEvent(widget, &event);
			};
			key(combo, QEvent::KeyPress, Qt::Key_Tab);
			PT_CHECK(studio.focusWidget() == new_scene);
			key(new_scene, QEvent::KeyPress, Qt::Key_Space);
			key(new_scene, QEvent::KeyRelease, Qt::Key_Space);
			PT_CHECK(requests == 1);
			key(new_scene, QEvent::KeyPress, Qt::Key_Tab);
			PT_CHECK(studio.focusWidget() == options);
			bool opened = false;
			QObject::connect(menu, &QMenu::aboutToShow, &studio, [&opened]() { opened = true; });
			QTimer dismiss;
			dismiss.setSingleShot(true);
			QObject::connect(&dismiss, &QTimer::timeout, menu, [menu, &key]() {
				key(menu, QEvent::KeyPress, Qt::Key_Escape);
				menu->hide();
			});
			dismiss.start(0);
			key(options, QEvent::KeyPress, Qt::Key_Space);
			key(options, QEvent::KeyRelease, Qt::Key_Space);
			PT_CHECK(opened);
		}
	}

	// Without a frontend scene neither quick action should create or announce a source.
	{
		playtape::frontend::StudioView studio;
		QStringList failures;
		int changes = 0;
		QObject::connect(&studio, &playtape::frontend::StudioView::source_add_failed, &studio,
				 [&failures](const QString &message) { failures.append(message); });
		QObject::connect(&studio, &playtape::frontend::StudioView::source_list_changed, &studio,
				 [&changes]() { ++changes; });
		for (const auto *name : {"PlayTapeStudioAddCamera", "PlayTapeStudioAddOverlay"}) {
			auto *button = studio.findChild<QPushButton *>(name);
			PT_CHECK(button != nullptr);
			if (button) {
				button->click();
			}
		}
		PT_CHECK(failures.size() == 2);
		PT_CHECK(!failures.value(0).isEmpty() && failures.value(0) == failures.value(1));
		PT_CHECK(changes == 0);
	}

	// UX-22c / ST-02: compact labels and tooltips keep Studio readable at 1280x720.
	{
		playtape::frontend::StudioView studio;
		const auto check_button = [](QPushButton *btn) {
			PT_CHECK(btn != nullptr);
			if (!btn) return;
			PT_CHECK(btn->text().size() <= 12);
			PT_CHECK(!btn->toolTip().isEmpty());
		};
		check_button(studio.findChild<QPushButton *>("PlayTapeStudioFitBtn"));
		check_button(studio.findChild<QPushButton *>("PlayTapeStudioCenterBtn"));
		check_button(studio.findChild<QPushButton *>("PlayTapeStudioStretchBtn"));
		check_button(studio.findChild<QPushButton *>("PlayTapeStudioResetBtn"));

		const auto check_label = [](QLabel *label, int max_chars, bool needs_tooltip) {
			PT_CHECK(label != nullptr);
			if (!label) return;
			QString plain = label->text();
			plain.remove("<b>").remove("</b>");
			PT_CHECK(plain.size() <= max_chars);
			if (needs_tooltip) PT_CHECK(!label->toolTip().isEmpty());
		};
		// A long profile keeps the full name in the tooltip, not in the clipped combo text.
		auto *combo = studio.profile_combo();
		combo->addItem(QStringLiteral("Counter-Strike 2"), QStringLiteral("cs2"));
		combo->setItemData(0, QStringLiteral("Counter-Strike 2 (PlayTape - Counter-Strike 2)"),
				   Qt::ToolTipRole);
		combo->setCurrentIndex(0);
		studio.refresh_profile_tooltip();
		PT_CHECK(combo->toolTip() == QStringLiteral("Counter-Strike 2 (PlayTape - Counter-Strike 2)"));

		check_mixer_follows_screen();
	}

	// QA-01: every settings control can receive keyboard focus (Tab traversal).
	{
		const auto check_page = [](QWidget &page) {
			page.resize(880, 610);
			page.show();
			page.activateWindow();
			QCoreApplication::processEvents();
			QList<QWidget *> tab_targets;
			int interactive = 0;
			int unfocusable = 0;
			for (auto *child : page.findChildren<QWidget *>()) {
				const bool is_interactive = qobject_cast<QAbstractButton *>(child) ||
							    qobject_cast<QComboBox *>(child) ||
							    qobject_cast<QLineEdit *>(child) ||
							    qobject_cast<QAbstractSpinBox *>(child) ||
							    qobject_cast<QSlider *>(child);
				if (!is_interactive) {
					continue;
				}
				++interactive;
				if (child->focusPolicy() == Qt::NoFocus) {
					++unfocusable;
				}
				if ((child->focusPolicy() & Qt::TabFocus) && child->isVisible() && child->isEnabled()) {
					tab_targets.append(child);
				}
			}
			PT_CHECK(interactive > 0);
			PT_CHECK(unfocusable == 0);
			PT_CHECK(!tab_targets.isEmpty());
			if (tab_targets.isEmpty()) {
				return;
			}
			tab_targets.front()->setFocus();
			QSet<QWidget *> visited;
			for (auto *focus = page.focusWidget(); focus && !visited.contains(focus); focus = page.focusWidget()) {
				visited.insert(focus);
				QKeyEvent event(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
				QApplication::sendEvent(focus, &event);
			}
			for (auto *target : tab_targets) {
				bool reachable = visited.contains(target) || visited.contains(target->focusProxy());
				for (auto *focused : visited) {
					reachable |= target->isAncestorOf(focused);
				}
				if (!reachable) {
					std::cout << "Unreachable tab target: " << target->metaObject()->className()
						  << " " << target->objectName().toStdString() << std::endl;
				}
				PT_CHECK(reachable);
			}
			page.hide();
		};
		playtape::frontend::RecordingSettingsPage recording;
		playtape::frontend::ApplicationSettingsPage application;
		playtape::frontend::AudioSettingsPage audio;
		playtape::frontend::HotkeysSettingsPage hotkeys;
		check_page(recording);
		check_page(application);
		check_page(audio);
		check_page(hotkeys);
	}

	// UI-04 / DEC-9: acknowledgement unlocks the page; old configs are switched off once.
	{
		auto &config = playtape::Config::instance();
		const auto saved = config.data();
		config.data().smart_clips_experimental_ack = false;
		config.data().smart_clips_enabled = true;
		PT_CHECK(!config.data().smart_clips_active());
		PT_CHECK(config.save() && config.load());
		PT_CHECK(!config.data().smart_clips_enabled);
		PT_CHECK(config.data().smart_clips_notice_pending);

		playtape::frontend::SmartClipsSettingsPage page;
		auto *options = page.findChild<QWidget *>(QStringLiteral("PlayTapeSmartOptions"));
		PT_CHECK(options && !options->isEnabled());
		page.set_experimental_ack(true);
		PT_CHECK(options && options->isEnabled());
		PT_CHECK(!config.data().smart_clips_enabled); // acknowledging alone starts nothing
		PT_CHECK(!config.data().smart_clips_notice_pending);
		config.data().smart_clips_enabled = true;
		PT_CHECK(config.save() && config.load());
		PT_CHECK(config.data().smart_clips_active());
		page.set_experimental_ack(false);
		PT_CHECK(!config.data().smart_clips_enabled);

		config.data() = saved;
		PT_CHECK(config.save());
		std::cout << "[PASS] UI-04 Smart Clips experimental acknowledgement and migration" << std::endl;
	}

	// UX-28: the settings badge names the recording encoder, never the best available one.
	{
		using namespace playtape::frontend;
		RecordingSettingsPage page;
		auto *badge = page.findChild<QLabel *>(QStringLiteral("PlayTapeRecordingEncoderBadge"));
		auto *use = page.findChild<QPushButton *>(QStringLiteral("PlayTapeRecordingUseHardwareEncoder"));
		PT_CHECK(badge && use && use->isHidden());
		if (badge) {
			page.apply_quick_preset({1280, 720, 30, 60, QStringLiteral("h264")});
			PT_CHECK(badge->text().endsWith(recording_encoder_label()));
		}

		playtape::HardwareEncoder software{"x264", "obs_x264", "Software (x264)",
			playtape::GpuVendor::Unknown, false, false, false, true};
		playtape::HardwareEncoder hardware{"amd", "h264_texture_amf", "AMD AMF H.264",
			playtape::GpuVendor::AMD, false, false, true, true};
		PT_CHECK(encoder_label(software, "x264") == QStringLiteral("Software (x264)"));
		PT_CHECK(encoder_label(std::nullopt, "custom_enc") == QStringLiteral("custom_enc"));
		PT_CHECK(!encoder_label(std::nullopt, "").isEmpty());
		PT_CHECK(offers_hardware_encoder(software, hardware));
		PT_CHECK(!offers_hardware_encoder(hardware, hardware));
		PT_CHECK(!offers_hardware_encoder(software, std::nullopt));
		PT_CHECK(!offers_hardware_encoder(std::nullopt, hardware));
		std::cout << "[PASS] UX-28 recording encoder badge and hardware suggestion" << std::endl;
	}

	// UX-15: deliver real Qt key events to isolated dialog widgets under the headless Qt backend.
	{
		using namespace playtape::frontend;
		const auto press = [](QWidget &widget, Qt::Key key) {
			QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
			QApplication::sendEvent(&widget, &event);
		};

		FirstRunWizard wizard;
		wizard.show();
		auto *pages = wizard.findChild<QStackedWidget *>();
		auto *next = wizard.findChild<QPushButton *>("PlayTapeWizardNext");
		PT_CHECK(pages && next && next->isDefault());
		if (pages && next) {
			press(wizard, Qt::Key_Return);
			PT_CHECK(pages->currentIndex() == 1);
			press(wizard, Qt::Key_Escape);
			PT_CHECK(!wizard.isVisible() && wizard.result() == QDialog::Rejected);
		}

		NoSourcesDialog no_sources;
		no_sources.show();
		press(no_sources, Qt::Key_Return);
		PT_CHECK(no_sources.result() == QDialog::Accepted && no_sources.selected_action() == NoSourcesAction::AddSource);

		DeleteClipDialog deletion(QStringLiteral("fixture"), QStringLiteral("C:/fixture.mp4"));
		deletion.show();
		press(deletion, Qt::Key_Return);
		PT_CHECK(!deletion.isVisible() && deletion.result() == QDialog::Rejected);

		ProjectLinksFooter footer;
		footer.show();
		auto *repo = footer.findChild<QToolButton *>("PlayTapeFooterRepository");
		auto *support = footer.findChild<QToolButton *>("PlayTapeFooterSupport");
		auto *more = footer.findChild<QToolButton *>("PlayTapeFooterMore");
		PT_CHECK(repo && support && more);
		if (repo && support && more) {
			repo->setFocus();
			QCoreApplication::processEvents();
			press(*repo, Qt::Key_Tab);
			PT_CHECK(footer.focusWidget() == support);
			press(*support, Qt::Key_Tab);
			PT_CHECK(footer.focusWidget() == more);
		}
	}

	// UX-03: a draft survives navigation and a failed Apply. Revert restores the saved fields.
	{
		QStackedWidget settings;
		auto *recording = new playtape::frontend::RecordingSettingsPage(&settings);
		auto *other = new QWidget(&settings);
		settings.addWidget(recording);
		settings.addWidget(other);
		auto *fps = recording->findChild<QComboBox *>("PlayTapeRecordingFps");
		auto *apply = recording->findChild<QPushButton *>("PlayTapeRecordingApply");
		auto *discard = recording->findChild<QPushButton *>("PlayTapeRecordingDiscard");
		auto *status = recording->findChild<QLabel *>("PlayTapeRecordingSaveStatus");
		PT_CHECK(fps && apply && discard && status);
		if (fps && apply && discard && status && fps->count() > 1) {
			const int original = fps->currentIndex();
			const int changed = (original + 1) % fps->count();
			PT_CHECK(!apply->isEnabled() && !discard->isEnabled());
			fps->setCurrentIndex(changed);
			PT_CHECK(apply->isEnabled() && discard->isEnabled());
			fps->setCurrentIndex(original);
			PT_CHECK(!apply->isEnabled() && !discard->isEnabled());
			fps->setCurrentIndex(changed);
			settings.setCurrentWidget(other);
			recording->refresh_displays();
			settings.setCurrentWidget(recording);
			PT_CHECK(fps->currentIndex() == changed && apply->isEnabled());
			apply->click();
			PT_CHECK(!status->text().isEmpty() && apply->isEnabled() && fps->currentIndex() == changed);
			discard->click();
			PT_CHECK(fps->currentIndex() == original && !apply->isEnabled() && !discard->isEnabled());
		}
	}

	// UX-17: project destinations and About are available without a network request.
	{
		playtape::frontend::ProjectLinksFooter button;
		QList<QUrl> destinations;
		QAction *about = nullptr;
		for (auto *action : button.menu()->actions()) {
			if (action->isSeparator()) {
				continue;
			}
			if (action->data().isValid()) {
				destinations.append(action->data().toUrl());
			} else {
				about = action;
			}
		}
		const QList<QUrl> expected{
			QUrl("https://erza.studio/"), QUrl("https://github.com/9Erza/PlayTape"),
			QUrl("https://github.com/9Erza"), QUrl("https://buymeacoffee.com/9erza"),
		};
		PT_CHECK(destinations == expected);
		const auto *repository = button.findChild<QToolButton *>("PlayTapeFooterRepository");
		const auto *support = button.findChild<QToolButton *>("PlayTapeFooterSupport");
		PT_CHECK(repository && repository->defaultAction() && !repository->icon().isNull() &&
			 repository->defaultAction()->data().toUrl() == expected[1]);
		PT_CHECK(support && support->defaultAction() && !support->icon().isNull() &&
			 support->defaultAction()->data().toUrl() == expected[3]);

		PT_CHECK(about != nullptr);
		if (about) {
			bool opened = false;
			QObject::connect(&button, &playtape::frontend::ProjectLinksFooter::about_requested,
					 &button, [&opened]() { opened = true; });
			about->trigger();
			PT_CHECK(opened);
		}
	}
	check_home_button_rows();
	check_home_chips();
	{
		playtape::frontend::GamesView games;
		auto *library_button = games.findChild<QPushButton *>("PlayTapeDashboardLibrary");
		auto *duration = games.findChild<QLabel *>("PlayTapeBufferDuration");
		PT_CHECK(library_button && duration);
		// AP-03: per-card save/manual buttons are gone; the header capture bar owns those actions.
		PT_CHECK(games.findChild<QPushButton *>("PlayTapeDashboardSave") == nullptr);
		PT_CHECK(games.findChild<QPushButton *>("PlayTapeManualReplay") == nullptr);
		if (library_button && duration) {
			int opened = 0;
			int shortened = 0;
			int marked = 0;
			QObject::connect(&games, &playtape::frontend::GamesView::open_clips_requested,
						 &games, [&opened]() { ++opened; });
			QObject::connect(&games, &playtape::frontend::GamesView::short_clip_requested,
						 &games, [&shortened]() { ++shortened; });
			QObject::connect(&games, &playtape::frontend::GamesView::mark_moment_requested,
						 &games, [&marked]() { ++marked; });
			games.set_hotkey(95, QStringLiteral("F8"));
			games.set_replay_state(playtape::ReplayState::Idle, 95);
			PT_CHECK(duration->text() == QStringLiteral("95 s"));
			games.set_replay_state(playtape::ReplayState::Buffering, 95);
			auto *short_tile = games.findChild<QPushButton *>("PlayTapeTileShortClip");
			auto *mark_tile = games.findChild<QPushButton *>("PlayTapeTileMarkMoment");
			PT_CHECK(short_tile && mark_tile);
			if (short_tile) short_tile->click();
			if (mark_tile) mark_tile->click();
			library_button->click();
			PT_CHECK(shortened == 1 && marked == 1 && opened == 1);
		}
	}

	// Test 1: ConfigData defaults (M1-C Smart Replay defaults)
	playtape::ConfigData cfg;
	PT_CHECK(cfg.enabled == true);
	PT_CHECK(cfg.auto_replay_buffer == true);
	PT_CHECK(cfg.replay_buffer_seconds == 60);
	PT_CHECK(cfg.replay_grace_period_seconds == 5);
	PT_CHECK(cfg.manual_override_enabled == true);
	PT_CHECK(cfg.auto_save_on_game_exit == false);
	PT_CHECK(cfg.show_diagnostics_dock == true);
	PT_CHECK(cfg.language == "auto");
	PT_CHECK(cfg.game_discovery_enabled == true);
	PT_CHECK(cfg.classic_ui == false);
	PT_CHECK(cfg.preview_enabled == false);
	PT_CHECK(cfg.studio_advanced_visible == false); // UX-06: Classic OBS shortcut stays opt-in
	PT_CHECK(cfg.recordings_path.empty());
	PT_CHECK(cfg.minimize_to_tray_on_close == true);
	PT_CHECK(cfg.start_minimized_to_tray == false);
	PT_CHECK(cfg.autostart_with_windows == false);
	PT_CHECK(cfg.notifications_enabled == true);
	PT_CHECK(cfg.notify_on_replay_saved == true);
	PT_CHECK(cfg.notify_on_errors == true);
	PT_CHECK(cfg.notify_on_low_disk == true);
	PT_CHECK(cfg.low_disk_warning_mb == 2048);
	PT_CHECK(cfg.smart_clips_enabled == false);
	PT_CHECK(cfg.smart_clips_experimental_ack == false);
	PT_CHECK(cfg.smart_cs2_enabled == true);
	PT_CHECK(cfg.smart_lol_enabled == true);
	PT_CHECK(cfg.smart_clip_pre_roll_seconds == 15);
	PT_CHECK(cfg.smart_clip_post_roll_seconds == 8);
	PT_CHECK(cfg.smart_clip_cooldown_seconds == 30);
	PT_CHECK(cfg.smart_clip_merge_window_seconds == 12);
	PT_CHECK(cfg.smart_clip_max_per_session == 20);
	std::cout << "[PASS] ConfigData defaults verification" << std::endl;

	// Test 2: ServiceManager status before initialization
	auto &sm = playtape::ServiceManager::instance();
	PT_CHECK(!sm.is_initialized());
	PT_CHECK(sm.uptime_seconds() == 0);
	PT_CHECK(sm.uptime_formatted() == "00:00:00");
	std::cout << "[PASS] ServiceManager initial state" << std::endl;

	// A-02: 100 rapid Config::update() calls -> exactly one debounced save, valid file
	{
		auto &config = playtape::Config::instance();
		const uint32_t original_seconds = config.snapshot().replay_buffer_seconds;
		config.flush();
		const uint64_t saves_before = config.save_count();
		for (int i = 0; i < 100; ++i) {
			config.update([i](playtape::ConfigData &d) { d.replay_buffer_seconds = 100 + static_cast<uint32_t>(i); });
		}
		PT_CHECK(config.has_pending_save());
		PT_CHECK(config.save_count() == saves_before); // nothing written yet

		QElapsedTimer timer;
		timer.start();
		while (config.has_pending_save() && timer.elapsed() < 3000) {
			QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
		}
		// let any superseded timers fire too; they must not save again
		while (timer.elapsed() < playtape::Config::kSaveDebounceMs + 400) {
			QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
		}
		PT_CHECK(!config.has_pending_save());
		PT_CHECK(config.save_count() == saves_before + 1);

		PT_CHECK(config.load());
		PT_CHECK(config.snapshot().replay_buffer_seconds == 199);

		config.update([original_seconds](playtape::ConfigData &d) { d.replay_buffer_seconds = original_seconds; });
		PT_CHECK(config.flush());
		std::cout << "[PASS] A-02 Config update debounce (100 updates -> 1 save) and snapshot" << std::endl;
	}

	// Test 3: Event string mapping
	const char *evt_name = playtape::frontend::ObsFrontendGateway::event_to_string(OBS_FRONTEND_EVENT_RECORDING_STARTED);
	PT_CHECK(std::string(evt_name) == "RECORDING_STARTED");
	evt_name = playtape::frontend::ObsFrontendGateway::event_to_string(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED);
	PT_CHECK(std::string(evt_name) == "REPLAY_BUFFER_SAVED");
	std::cout << "[PASS] Event mapping to string" << std::endl;

	// Test 4: Platform Win system info
	auto sys = playtape::platform::PlatformWin::get_system_info();
	PT_CHECK(!sys.os_name.empty());
	PT_CHECK(!sys.build_number.empty());
	std::cout << "[PASS] Platform Win OS info: " << sys.os_name << " (Build " << sys.build_number << ")" << std::endl;

	// Run Game Discovery engine tests (M1-B)
	playtape::tests::run_game_discovery_tests();

	// Run Replay Controller tests (M1-C)
	playtape::tests::run_replay_controller_tests();

	// Run Production Defaults & Encoder tests (M1-D)
	playtape::tests::run_encoder_defaults_tests();

	// Run Game Profiles tests (M2-B)
	run_game_profile_tests();

	// Run Capture State & Real-Game Reliability tests (M2-C)
	run_capture_state_tests();

	// Run Game Audio, Microphone & Native Mixer tests (M2-D)
	run_audio_manager_tests();

	// Run Native Clip Editor & Timeline tests (M3-A)
	run_clip_editor_tests();

	// Run Hotkeys & Replay Reliability tests (M3-B)
	playtape::tests::run_hotkeys_and_reliability_tests();

	// Run Clip Library 2.0 & Recording Experience tests (M3-C)
	run_clip_library_tests();

	// A-02b: after-save pipeline without the workspace
	run_clip_save_pipeline_tests();

	// Run Background Runtime, Tray & Autostart tests (M3-E)
	run_background_runtime_tests();

	// Run Diagnostics & Updates tests (M4-A)
	playtape::tests::run_diagnostics_and_updates_tests();

	// Run Smart Clips & Game Events tests (M4-B)
	playtape::tests::run_smart_clips_tests();

	// Run Universal Recording Engine & Profiles tests (M4-E)
	playtape::tests::run_recording_profiles_tests();

	const int failures = playtape::tests::pt_failures();
	std::cout << "PlayTape tests: " << failures << " failures" << std::endl;
	if (failures != 0)
		return 1;

	std::cout << "All PlayTape tests (Foundation + Discovery + Replay + Defaults + Profiles + Capture + Audio + ClipEditor + Hotkeys + ClipLibrary + BackgroundRuntime + DiagnosticsUpdates + SmartClips + RecordingProfiles) PASSED!" << std::endl;
	return 0;
}
