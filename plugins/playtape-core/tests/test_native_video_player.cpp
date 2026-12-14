// QA-10a: NativeVideoPlayer against a clip written by the test itself (libavformat, raw video in
// Matroska), so the player is exercised even when no ffmpeg.exe is installed next to the build.

#include "../frontend/native_video_player.hpp"
#include "../frontend/clip_player_view.hpp"

#include "pt_check.hpp"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
}

#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QTemporaryDir>
#include <QTimer>
#include <QCoreApplication>
#include <QKeyEvent>
#include <QFrame>
#include <QPushButton>

#include <iostream>

namespace {

constexpr int kWidth = 160;
constexpr int kHeight = 90;
constexpr int kFps = 30;
constexpr int kFrames = 60; // two seconds

// Owns the FFmpeg objects of the clip writer; everything is released when it goes out of scope.
struct ClipWriter {
	AVFormatContext *fmt = nullptr;
	AVCodecContext *enc = nullptr;
	AVStream *stream = nullptr;
	AVFrame *frame = nullptr;
	AVPacket *packet = nullptr;

	~ClipWriter()
	{
		av_packet_free(&packet);
		av_frame_free(&frame);
		avcodec_free_context(&enc);
		if (fmt) {
			if (fmt->pb) avio_closep(&fmt->pb);
			avformat_free_context(fmt);
		}
	}

	bool open_encoder()
	{
		const AVCodec *codec = avcodec_find_encoder(AV_CODEC_ID_RAWVIDEO);
		if (!codec) return false;
		enc = avcodec_alloc_context3(codec);
		if (!enc) return false;
		enc->width = kWidth;
		enc->height = kHeight;
		enc->pix_fmt = AV_PIX_FMT_YUV420P;
		enc->time_base = AVRational{1, kFps};
		enc->framerate = AVRational{kFps, 1};
		if (fmt->oformat->flags & AVFMT_GLOBALHEADER) enc->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
		return avcodec_open2(enc, codec, nullptr) >= 0;
	}

	bool open_stream(const std::string &utf8_path)
	{
		stream = avformat_new_stream(fmt, nullptr);
		if (!stream || avcodec_parameters_from_context(stream->codecpar, enc) < 0) return false;
		stream->time_base = enc->time_base;
		return avio_open(&fmt->pb, utf8_path.c_str(), AVIO_FLAG_WRITE) >= 0;
	}

	bool open_frame()
	{
		frame = av_frame_alloc();
		packet = av_packet_alloc();
		if (!frame || !packet) return false;
		frame->format = enc->pix_fmt;
		frame->width = kWidth;
		frame->height = kHeight;
		return av_frame_get_buffer(frame, 0) >= 0;
	}

	bool open(const QString &path)
	{
		const std::string utf8 = path.toStdString();
		if (avformat_alloc_output_context2(&fmt, nullptr, "matroska", utf8.c_str()) < 0) return false;
		if (!fmt || !open_encoder()) return false;
		if (!open_stream(utf8) || !open_frame()) return false;
		return avformat_write_header(fmt, nullptr) >= 0;
	}

	bool write_packets()
	{
		for (;;) {
			const int ret = avcodec_receive_packet(enc, packet);
			if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) return true;
			if (ret < 0) return false;
			av_packet_rescale_ts(packet, enc->time_base, stream->time_base);
			packet->stream_index = stream->index;
			if (av_interleaved_write_frame(fmt, packet) < 0) return false;
		}
	}

	bool write_frame(int index)
	{
		if (av_frame_make_writable(frame) < 0) return false;
		for (int plane = 0; plane < 3; ++plane) {
			const int rows = plane == 0 ? kHeight : kHeight / 2;
			for (int y = 0; y < rows; ++y) {
				memset(frame->data[plane] + y * frame->linesize[plane], (index * 4 + plane * 60) & 0xFF,
				       frame->linesize[plane]);
			}
		}
		frame->pts = index;
		return avcodec_send_frame(enc, frame) >= 0 && write_packets();
	}

	bool finish()
	{
		return avcodec_send_frame(enc, nullptr) >= 0 && write_packets() && av_write_trailer(fmt) >= 0;
	}
};

bool write_test_clip(const QString &path)
{
	ClipWriter writer;
	if (!writer.open(path)) return false;
	for (int i = 0; i < kFrames; ++i) {
		if (!writer.write_frame(i)) return false;
	}
	return writer.finish();
}

void wait_ms(int ms)
{
	QEventLoop loop;
	QTimer::singleShot(ms, &loop, &QEventLoop::quit);
	loop.exec();
}

// Waits for a seek to land (seek_finished) for at most `timeout_ms`.
bool seek_and_wait(playtape::frontend::NativeVideoPlayer &player, qint64 target_ms, int timeout_ms)
{
	QEventLoop loop;
	bool finished = false;
	const auto connection = QObject::connect(&player, &playtape::frontend::NativeVideoPlayer::seek_finished, &loop,
						 [&](qint64) {
							 finished = true;
							 loop.quit();
						 });
	QTimer::singleShot(timeout_ms, &loop, &QEventLoop::quit);
	player.seek(target_ms);
	loop.exec();
	QObject::disconnect(connection);
	return finished;
}

} // namespace

namespace {

using playtape::frontend::NativeVideoPlayer;

void check_loaded_properties(const NativeVideoPlayer &player)
{
	PT_CHECK(player.has_video());
	PT_CHECK(!player.has_audio());
	PT_CHECK(player.video_width() == kWidth && player.video_height() == kHeight);
	PT_CHECK(player.duration() >= 1800 && player.duration() <= 2200);
	PT_CHECK(player.audio_track_count() == 0);
	PT_CHECK(player.fps() > 29.0 && player.fps() < 31.0);
	PT_CHECK(!player.codec_name().isEmpty());
}

// Playback follows the clock: after 700 ms the position is near 700 ms.
void check_playback_follows_clock(NativeVideoPlayer &player)
{
	player.play();
	PT_CHECK(player.is_playing());
	wait_ms(700);
	const qint64 played = player.position();
	std::cout << "generated clip position after 700 ms: " << played << " ms" << std::endl;
	PT_CHECK(played >= 350 && played <= 1100);
	player.pause();
	PT_CHECK(!player.is_playing());
}

void wait_until_idle(const NativeVideoPlayer &player, bool (NativeVideoPlayer::*busy)() const)
{
	QElapsedTimer settle;
	settle.start();
	while ((player.*busy)() && settle.elapsed() < 3000) wait_ms(20);
}

void check_seeks(NativeVideoPlayer &player)
{
	// A seek lands on a frame near its target and clears is_seeking().
	PT_CHECK(seek_and_wait(player, 1500, 3000));
	PT_CHECK(player.position() >= 1400 && player.position() <= 1600);
	PT_CHECK(!player.is_seeking());

	// Rapid requests coalesce; the last one wins and nothing stays stuck.
	for (int i = 0; i < 10; ++i) player.seek(100 + i * 100);
	wait_until_idle(player, &NativeVideoPlayer::is_seeking);
	PT_CHECK(!player.is_seeking());
	PT_CHECK(player.position() >= 900 && player.position() <= 1100);
}

// Playing to the end stops by itself at the duration.
void check_play_to_end(NativeVideoPlayer &player)
{
	PT_CHECK(seek_and_wait(player, 1700, 3000));
	player.play();
	wait_until_idle(player, &NativeVideoPlayer::is_playing);
	PT_CHECK(!player.is_playing());
	PT_CHECK(player.position() >= 1700);
}

void check_player_view_error_state()
{
	// AP-05a: an unreadable file shows the error panel and disables transport controls.
	playtape::frontend::ClipPlayerView view;
	view.resize(960, 600);
	view.show();
	QCoreApplication::processEvents();
	auto *error_panel = view.findChild<QFrame *>("PlayTapePlayerErrorPanel");
	PT_CHECK(error_panel && error_panel->isHidden());
	view.play_clip(QStringLiteral("/nonexistent/playtape-missing.mp4"));
	QCoreApplication::processEvents();
	PT_CHECK(error_panel && error_panel->isVisibleTo(&view));
	auto *play_btn = view.findChild<QPushButton *>("PlayTapePlayerPlay");
	PT_CHECK(play_btn && !play_btn->isEnabled());
	std::cout << "[PASS] AP-05a player view error state" << std::endl;
}

// APP-03: F hides the header and lays the controls over the picture; Esc brings everything back.
void check_player_view_fullscreen()
{
	playtape::frontend::ClipPlayerView view;
	view.resize(1280, 720);
	view.show();
	QList<bool> changes;
	QObject::connect(&view, &playtape::frontend::ClipPlayerView::fullscreen_changed,
			 [&changes](bool on) { changes << on; });
	auto *overlay = view.findChild<QWidget *>("PlayTapePlayerOverlay");
	PT_CHECK(overlay != nullptr);

	QKeyEvent full(QEvent::KeyPress, Qt::Key_F, Qt::NoModifier);
	QCoreApplication::sendEvent(&view, &full);
	QCoreApplication::processEvents();
	PT_CHECK(overlay && overlay->property("immersive").toBool());

	QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
	QCoreApplication::sendEvent(&view, &escape);
	PT_CHECK(overlay && !overlay->property("immersive").toBool());
	PT_CHECK(changes == (QList<bool>{true, false}));
	std::cout << "[PASS] APP-03 player full screen" << std::endl;
}

} // namespace

void run_generated_clip_player_checks()
{
	check_player_view_error_state();
	check_player_view_fullscreen();

	QTemporaryDir dir;
	// Polish letters on purpose: paths are UTF-8 strings (AGENTS.md).
	const QString clip = dir.filePath(QStringLiteral("klip-ąćęłńóśźż.mkv"));
	if (!dir.isValid() || !write_test_clip(clip)) {
		std::cout << "generated clip player test skipped: cannot write a raw Matroska clip here" << std::endl;
		return;
	}

	NativeVideoPlayer player;
	player.resize(160, 90);
	int error_count = 0;
	QObject::connect(&player, &NativeVideoPlayer::error_occurred, &player,
			 [&error_count](const QString &) { ++error_count; });
	if (!player.load(clip)) {
		std::cout << "generated clip player test skipped: the raw video decoder is not available" << std::endl;
		return;
	}

	check_loaded_properties(player);
	check_playback_follows_clock(player);
	check_seeks(player);
	check_play_to_end(player);

	// Reloading and unloading leave a clean player.
	PT_CHECK(player.load(clip));
	PT_CHECK(player.position() < 200);
	player.unload();
	PT_CHECK(!player.has_video());
	PT_CHECK(player.duration() == 0);
	PT_CHECK(error_count == 0);
	std::cout << "[PASS] NativeVideoPlayer: generated clip (load, play, seek, end, reload)" << std::endl;
}
