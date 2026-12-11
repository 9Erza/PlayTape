#pragma once

// QA-10a: constants shared by the NativeVideoPlayer sources.

#include <QtGlobal>
#include <cstddef>
#include <cstdint>

namespace playtape::frontend::video {

constexpr int audio_sample_rate = 48000;
constexpr int audio_frame_bytes = 2 * sizeof(int16_t);
constexpr qsizetype audio_queue_limit = audio_sample_rate * audio_frame_bytes;
constexpr int playback_packet_budget = 96;
constexpr size_t max_queued_frames = 3;

} // namespace playtape::frontend::video
