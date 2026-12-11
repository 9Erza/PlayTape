// QA-10a: the worker side of NativeVideoPlayer: demuxing, video/audio decoding, seeking and the
// bounded frame / PCM queues the UI timer consumes (PERF-01b).

#include "native_video_player.hpp"
#include "native_video_player_internal.hpp"
#include "../core/logger.hpp"

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/imgutils.h>
#include <libavutil/hwcontext.h>
#include <libavutil/pixfmt.h>
}

#include <algorithm>
#include <cmath>

namespace playtape::frontend {

using video::audio_frame_bytes;
using video::audio_queue_limit;
using video::audio_sample_rate;
using video::max_queued_frames;
using video::playback_packet_budget;

// ---------------------------------------------------------------------------------------------
// Frames

QSize NativeVideoPlayer::render_target_size(bool fit_to_widget) const
{
	const QSize video(m_width, m_height);
	if (!fit_to_widget || video.isEmpty()) return video;

	const QSize box = size();
	if (box.isEmpty()) return video;

	const QSize target = video.scaled(box, Qt::KeepAspectRatio);
	if (target.isEmpty()) return video;
	// Never upscale in sws: the painter handles the rare small-video case.
	return target.boundedTo(video);
}

QSize NativeVideoPlayer::decode_target_size()
{
	std::lock_guard<std::mutex> lock(m_pipeline_mutex);
	return m_decode_size.isEmpty() ? QSize(m_width, m_height) : m_decode_size;
}

qint64 NativeVideoPlayer::frame_time_ms(const AVFrame *frame, int stream_index, qint64 fallback) const
{
	const auto pts = frame->best_effort_timestamp;
	return pts == AV_NOPTS_VALUE ? fallback
		: av_rescale_q(pts, m_fmt_ctx->streams[stream_index]->time_base, AVRational{1, 1000}) - m_media_start_ms;
}

// (Re)creates the scaler when the frame format or the target size changed.
bool NativeVideoPlayer::ensure_scaler(const AVFrame *frame, const QSize &target)
{
	if (m_sws_ctx && m_sws_target_size == target) return true;

	if (m_sws_ctx) sws_freeContext(m_sws_ctx);
	m_sws_ctx = sws_getContext(m_width, m_height, static_cast<AVPixelFormat>(frame->format), target.width(),
				   target.height(), AV_PIX_FMT_RGB32, SWS_BILINEAR, nullptr, nullptr, nullptr);
	m_sws_target_size = m_sws_ctx ? target : QSize();
	return m_sws_ctx != nullptr;
}

bool NativeVideoPlayer::can_scale(const AVFrame *frame, const QSize &target) const
{
	if (!frame || !m_v_codec_ctx) return false;
	return has_video_size() && !target.isEmpty();
}

bool NativeVideoPlayer::scale_frame_to_image(AVFrame *frame, QImage &image, const QSize &target)
{
	if (!can_scale(frame, target)) return false;
	if (!ensure_scaler(frame, target)) return false;

	QImage scaled(target, QImage::Format_RGB32);
	if (scaled.isNull()) return false;
	uint8_t *dst_data[4] = {scaled.bits(), nullptr, nullptr, nullptr};
	int dst_linesize[4] = {static_cast<int>(scaled.bytesPerLine()), 0, 0, 0};
	if (sws_scale(m_sws_ctx, frame->data, frame->linesize, 0, m_height, dst_data, dst_linesize) <= 0) return false;
	image = std::move(scaled);
	return true;
}

// ---------------------------------------------------------------------------------------------
// Seeking

bool NativeVideoPlayer::pipeline_seek_cancelled(uint64_t generation) const
{
	return m_pipeline_stop.load() || m_seek_generation.load() != generation;
}

// Generation 0 marks work that is not tied to a seek (nothing can supersede it).
bool NativeVideoPlayer::superseded(uint64_t generation) const
{
	return generation != 0 && pipeline_seek_cancelled(generation);
}

// One bounded attempt to decode the next video frame.
NativeVideoPlayer::FrameRead NativeVideoPlayer::next_video_frame(bool decode_audio, uint64_t generation)
{
	int budget = playback_packet_budget;
	if (read_video_frame(budget, decode_audio, generation)) return FrameRead::Got;
	return budget > 0 ? FrameRead::End : FrameRead::Retry;
}

bool NativeVideoPlayer::seek_input(qint64 target_ms)
{
	const AVStream *st = m_fmt_ctx->streams[m_video_stream_idx];
	const int64_t target_pts = av_rescale_q(target_ms + m_media_start_ms, AVRational{1, 1000}, st->time_base);
	return av_seek_frame(m_fmt_ctx, m_video_stream_idx, target_pts, AVSEEK_FLAG_BACKWARD) >= 0;
}

// After av_seek_frame: drop everything the decoders still hold and start demuxing from scratch.
void NativeVideoPlayer::flush_decoders()
{
	avcodec_flush_buffers(m_v_codec_ctx);
	if (m_a_codec_ctx) avcodec_flush_buffers(m_a_codec_ctx);
	if (m_swr_ctx) {
		swr_close(m_swr_ctx);
		if (swr_init(m_swr_ctx) < 0) swr_free(&m_swr_ctx);
	}
	m_demux_finished = false;
	m_video_draining = false;
	m_video_finished = false;
	av_frame_unref(m_due_frame);
}

// Decodes forward from the seek point until the first frame at or after the target; the last decoded frame
// stays in m_due_frame. False when a newer seek cancelled this one.
bool NativeVideoPlayer::decode_until(qint64 target_ms, uint64_t generation, qint64 &last_ms)
{
	while (!m_video_finished) {
		if (superseded(generation)) return false;
		const FrameRead read = next_video_frame(false, generation);
		if (read == FrameRead::End) break;
		if (read == FrameRead::Retry) continue;
		last_ms = frame_time_ms(m_raw_frame, m_video_stream_idx, last_ms);
		av_frame_unref(m_due_frame);
		av_frame_move_ref(m_due_frame, m_raw_frame);
		if (last_ms >= target_ms) break;
	}
	return true;
}

void NativeVideoPlayer::take_due_image(QImage &image, qint64 &position_ms, qint64 last_ms)
{
	const QSize target = decode_target_size();
	if (m_due_frame->data[0] && scale_frame_to_image(m_due_frame, image, target)) {
		position_ms = std::clamp(last_ms, qint64{0}, m_duration_ms > 0 ? m_duration_ms : std::max(qint64{0}, last_ms));
	}
	av_frame_unref(m_due_frame);
}

bool NativeVideoPlayer::decode_frame_at(qint64 target_ms, uint64_t generation, QImage &image, qint64 &position_ms)
{
	if (!seek_input(target_ms)) return false;

	flush_decoders();
	m_last_video_ms = target_ms;
	qint64 last_ms = target_ms;
	if (!decode_until(target_ms, generation, last_ms)) return false;
	take_due_image(image, position_ms, last_ms);
	return true;
}

// Stores the decoded frame in m_raw_frame as a scaled image plus its presentation time.
bool NativeVideoPlayer::take_pipeline_frame(QImage &image, qint64 &pts_ms, const QSize &target)
{
	const auto fallback = m_last_video_ms + std::max<qint64>(1, std::llround(1000.0 / (m_fps > 0 ? m_fps : 60.0)));
	pts_ms = frame_time_ms(m_raw_frame, m_video_stream_idx, fallback);
	m_last_video_ms = pts_ms;
	QImage scaled;
	if (scale_frame_to_image(m_raw_frame, scaled, target)) image = std::move(scaled);
	return true;
}

bool NativeVideoPlayer::pipeline_decode_frame(QImage &image, qint64 &pts_ms, uint64_t generation)
{
	const QSize target = decode_target_size();
	for (;;) {
		if (pipeline_seek_cancelled(generation)) return false;
		const FrameRead read = next_video_frame(true, generation);
		if (read == FrameRead::Got) return take_pipeline_frame(image, pts_ms, target);
		if (read == FrameRead::End) return false;
	}
}

// ---------------------------------------------------------------------------------------------
// Worker thread

void NativeVideoPlayer::start_pipeline()
{
	stop_pipeline();
	m_pipeline_stop = false;
	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		m_input_eof = false;
		m_seek_requested = false;
		m_frame_queue.clear();
		clear_pcm_locked();
	}
	m_pipeline_thread = std::thread(&NativeVideoPlayer::pipeline_loop, this);
}

void NativeVideoPlayer::stop_pipeline()
{
	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		m_pipeline_stop = true;
		m_seek_requested = false;
		m_seek_generation.fetch_add(1);
	}
	m_pipeline_cv.notify_all();
	if (m_pipeline_thread.joinable()) m_pipeline_thread.join();
	m_seek_in_progress = false;
}

// m_pipeline_mutex held: the decoder may produce more (not at EOF, frame and PCM queues below their limits).
bool NativeVideoPlayer::queues_have_room() const
{
	if (m_input_eof) return false;
	if (m_frame_queue.size() >= max_queued_frames) return false;
	return (m_pcm.size() - m_pcm_offset) < audio_queue_limit;
}

// Blocks until there is something to do: stop, a seek request, or room in the queues for more decoding.
NativeVideoPlayer::WorkKind NativeVideoPlayer::wait_for_work(qint64 &target_ms, uint64_t &generation)
{
	std::unique_lock<std::mutex> lock(m_pipeline_mutex);
	for (;;) {
		if (m_pipeline_stop.load()) return WorkKind::Stop;
		if (m_seek_requested) {
			target_ms = m_seek_target_ms;
			generation = m_seek_generation.load();
			m_seek_requested = false;
			return WorkKind::Seek;
		}
		if (queues_have_room()) {
			generation = m_seek_generation.load();
			return WorkKind::Decode;
		}
		m_pipeline_cv.wait(lock);
	}
}

// Decodes one frame and queues it, unless a seek or stop overtook the work.
void NativeVideoPlayer::pipeline_decode_step(uint64_t generation)
{
	QImage image;
	qint64 pts_ms = 0;
	const bool got_frame = pipeline_decode_frame(image, pts_ms, generation);
	if (pipeline_seek_cancelled(generation)) return;

	std::lock_guard<std::mutex> lock(m_pipeline_mutex);
	if (pipeline_seek_cancelled(generation)) return;
	if (got_frame) {
		m_frame_queue.push_back({std::move(image), pts_ms});
	} else {
		m_input_eof = true;
	}
}

void NativeVideoPlayer::pipeline_loop()
{
	for (;;) {
		qint64 target_ms = 0;
		uint64_t generation = 0;
		const WorkKind work = wait_for_work(target_ms, generation);
		if (work == WorkKind::Stop) return;
		if (work == WorkKind::Seek) {
			pipeline_handle_seek(target_ms, generation);
		} else {
			pipeline_decode_step(generation);
		}
	}
}

void NativeVideoPlayer::pipeline_handle_seek(qint64 target_ms, uint64_t generation)
{
	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		m_frame_queue.clear();
		clear_pcm_locked();
		m_pcm_start_ms = target_ms;
		m_input_eof = false;
	}

	QImage image;
	qint64 position_ms = target_ms;
	decode_frame_at(target_ms, generation, image, position_ms);
	if (pipeline_seek_cancelled(generation)) return;

	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		if (pipeline_seek_cancelled(generation)) return;
		m_frame_queue.push_back({std::move(image), position_ms});
		m_pcm_start_ms = position_ms;
	}

	QMetaObject::invokeMethod(
		this, [this, generation, position_ms]() { on_seek_frame_ready(generation, position_ms); },
		Qt::QueuedConnection);
}

// ---------------------------------------------------------------------------------------------
// Audio

// Converts one decoded audio frame (or the flush when `frame` is null) to 48 kHz stereo S16 PCM.
bool NativeVideoPlayer::convert_audio(const AVFrame *frame, PcmChunk &chunk)
{
	const int capacity = swr_get_out_samples(m_swr_ctx, frame ? frame->nb_samples : 0);
	if (capacity <= 0) return false;
	chunk.data = QByteArray(capacity * audio_frame_bytes, Qt::Uninitialized);
	auto *out = reinterpret_cast<uint8_t *>(chunk.data.data());
	chunk.samples = swr_convert(m_swr_ctx, &out, capacity,
				    frame ? const_cast<const uint8_t **>(frame->extended_data) : nullptr,
				    frame ? frame->nb_samples : 0);
	return chunk.samples > 0;
}

// Appends the samples after the first `skip_samples` once the PCM queue has room; a seek or stop while
// waiting drops them.
void NativeVideoPlayer::append_pcm(const PcmChunk &chunk, uint64_t generation)
{
	std::unique_lock<std::mutex> lock(m_pipeline_mutex);
	m_pipeline_cv.wait(lock, [this, generation]() {
		return pipeline_seek_cancelled(generation) || (m_pcm.size() - m_pcm_offset) < audio_queue_limit;
	});
	if (pipeline_seek_cancelled(generation)) return;
	if (m_pcm.size() <= m_pcm_offset) {
		m_pcm.clear();
		m_pcm_offset = 0;
		m_pcm_start_ms = chunk.frame_ms + chunk.skip_samples * 1000 / audio_sample_rate;
	}
	m_pcm.append(chunk.data.constData() + chunk.skip_samples * audio_frame_bytes,
		     (chunk.samples - chunk.skip_samples) * audio_frame_bytes);
}

void NativeVideoPlayer::queue_audio(const AVFrame *frame, uint64_t generation)
{
	if (!m_swr_ctx) return;

	PcmChunk chunk;
	if (!convert_audio(frame, chunk)) return;

	// After a seek, the part of the frame before the target is skipped.
	const qint64 start_ms = m_audio_start_ms.load();
	chunk.frame_ms = frame ? frame_time_ms(frame, m_audio_stream_idx, start_ms) : start_ms;
	const auto skip_ms = std::clamp<qint64>(start_ms - chunk.frame_ms, 0, 1000LL * chunk.samples / audio_sample_rate + 1);
	chunk.skip_samples = std::min<qint64>(chunk.samples, skip_ms * audio_sample_rate / 1000);
	if (chunk.skip_samples == chunk.samples) return;
	append_pcm(chunk, generation);
}

void NativeVideoPlayer::decode_audio_packet(const AVPacket *packet, uint64_t generation)
{
	if (!m_a_codec_ctx || !m_swr_ctx) return;
	if (avcodec_send_packet(m_a_codec_ctx, packet) < 0) return;

	while (avcodec_receive_frame(m_a_codec_ctx, m_audio_frame) == 0) {
		queue_audio(m_audio_frame, generation);
		av_frame_unref(m_audio_frame);
	}
	if (!packet) queue_audio(nullptr, generation);
}

// ---------------------------------------------------------------------------------------------
// Video packets

// The decoder produced a frame in m_hw_frame: copy it to system memory (m_raw_frame) for scaling.
bool NativeVideoPlayer::transfer_hw_frame()
{
	av_frame_unref(m_raw_frame);
	if (av_hwframe_transfer_data(m_raw_frame, m_hw_frame, 0) < 0) {
		Logger::warning("PlayTape: D3D11VA frame transfer failed.");
		av_frame_unref(m_hw_frame);
		m_video_finished = true;
		return false;
	}
	m_raw_frame->best_effort_timestamp = m_hw_frame->best_effort_timestamp;
	m_raw_frame->pts = m_hw_frame->pts;
	av_frame_unref(m_hw_frame);
	return true;
}

bool NativeVideoPlayer::finish_received_frame()
{
	return m_hw_decoding ? transfer_hw_frame() : true;
}

// Sends the next demuxed packet to its decoder; audio packets go to the audio path when requested.
void NativeVideoPlayer::dispatch_packet(bool decode_audio, uint64_t generation)
{
	int sent = 0;
	if (m_packet->stream_index == m_video_stream_idx) {
		sent = avcodec_send_packet(m_v_codec_ctx, m_packet);
	} else if (decode_audio && m_packet->stream_index == m_audio_stream_idx) {
		decode_audio_packet(m_packet, generation);
	}
	av_packet_unref(m_packet);
	if (sent < 0 && sent != AVERROR_INVALIDDATA) m_video_finished = true;
}

// End of input: tell the video decoder to flush what it still holds.
void NativeVideoPlayer::begin_video_drain()
{
	m_video_draining = avcodec_send_packet(m_v_codec_ctx, nullptr) == 0;
	if (!m_video_draining) m_video_finished = true;
}

// Reads one packet into the decoders. True when no packet is available right now (try again later).
bool NativeVideoPlayer::feed_decoder(bool decode_audio, uint64_t generation)
{
	if (!m_demux_finished) {
		const int read = av_read_frame(m_fmt_ctx, m_packet);
		if (read == AVERROR(EAGAIN)) return true;
		if (read >= 0) {
			dispatch_packet(decode_audio, generation);
			return false;
		}
		m_demux_finished = true;
		if (decode_audio) decode_audio_packet(nullptr, generation);
	}
	begin_video_drain();
	return false;
}

// The decoder reported something other than "needs more input", or it is already draining.
bool NativeVideoPlayer::decoder_exhausted(int received) const
{
	return received != AVERROR(EAGAIN) || m_video_draining;
}

bool NativeVideoPlayer::read_video_frame(int &packet_budget, bool decode_audio, uint64_t generation)
{
	while (!m_video_finished) {
		if (superseded(generation)) return false;
		const int received = avcodec_receive_frame(m_v_codec_ctx, m_hw_decoding ? m_hw_frame : m_raw_frame);
		if (received == 0) return finish_received_frame();
		if (decoder_exhausted(received)) {
			m_video_finished = true;
			break;
		}
		if (packet_budget <= 0) break;
		--packet_budget;
		if (feed_decoder(decode_audio, generation)) break;
	}
	return false;
}

} // namespace playtape::frontend
