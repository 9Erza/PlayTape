#pragma once

// UX-26: classify why a clip export failed so the UI can show the failed step,
// a concrete next action and whether "Retry" can help. Pure C++ (no Qt) so the
// disk-full/encoder/permission cases are testable without ffmpeg.

#include <algorithm>
#include <cstdint>
#include <string>

namespace playtape::logic {

enum class ExportFailureKind {
	None = 0,
	Cancelled,
	SourceMissing,
	SourceUnreadable,
	InvalidRange,
	FfmpegMissing,
	DestinationUnwritable,
	DiskFull,
	EncoderUnavailable,
	EmptyOutput,
	SizeLimitExceeded,
	ProcessError,
	Unknown,
};

struct ExportFailureContext {
	bool cancelled = false;
	bool source_exists = true;
	bool source_readable = true;
	bool range_valid = true;
	bool ffmpeg_available = true;
	bool destination_writable = true;
	bool encoder_available = true;
	bool output_empty = false;
	uint64_t required_bytes = 0;
	uint64_t available_bytes = UINT64_MAX;
	std::string stderr_tail;
};

inline std::string lowercase_ascii(std::string text)
{
	for (char &c : text) {
		if (c >= 'A' && c <= 'Z') {
			c = static_cast<char>(c - 'A' + 'a');
		}
	}
	return text;
}

inline bool stderr_mentions(const std::string &haystack, const char *needle)
{
	return lowercase_ascii(haystack).find(needle) != std::string::npos;
}

inline ExportFailureKind export_failure_from_stderr(const std::string &stderr_tail)
{
	if (stderr_mentions(stderr_tail, "no space left on device") ||
	    stderr_mentions(stderr_tail, "disk full") ||
	    stderr_mentions(stderr_tail, "not enough space")) {
		return ExportFailureKind::DiskFull;
	}
	if (stderr_mentions(stderr_tail, "permission denied") ||
	    stderr_mentions(stderr_tail, "access is denied")) {
		return ExportFailureKind::DestinationUnwritable;
	}
	if (stderr_mentions(stderr_tail, "unknown encoder") ||
	    stderr_mentions(stderr_tail, "encoder not found") ||
	    stderr_mentions(stderr_tail, "could not find encoder") ||
	    stderr_mentions(stderr_tail, "error initializing output stream") ||
	    stderr_mentions(stderr_tail, "cannot load nvcuda.dll") ||
	    stderr_mentions(stderr_tail, "error while opening encoder") ||
	    stderr_mentions(stderr_tail, "could not open encoder before eof")) {
		return ExportFailureKind::EncoderUnavailable;
	}
	if (stderr_mentions(stderr_tail, "no such file or directory") ||
	    stderr_mentions(stderr_tail, "could not open input")) {
		return ExportFailureKind::SourceUnreadable;
	}
	return ExportFailureKind::None;
}

inline ExportFailureKind classify_export_failure(const ExportFailureContext &ctx)
{
	if (ctx.cancelled) {
		return ExportFailureKind::Cancelled;
	}
	if (!ctx.source_exists) {
		return ExportFailureKind::SourceMissing;
	}
	if (!ctx.source_readable) {
		return ExportFailureKind::SourceUnreadable;
	}
	if (!ctx.range_valid) {
		return ExportFailureKind::InvalidRange;
	}
	if (!ctx.ffmpeg_available) {
		return ExportFailureKind::FfmpegMissing;
	}
	if (!ctx.destination_writable) {
		return ExportFailureKind::DestinationUnwritable;
	}
	if (ctx.required_bytes > 0 && ctx.available_bytes != UINT64_MAX &&
	    ctx.available_bytes < ctx.required_bytes) {
		return ExportFailureKind::DiskFull;
	}
	if (!ctx.encoder_available) {
		return ExportFailureKind::EncoderUnavailable;
	}

	const ExportFailureKind from_stderr = export_failure_from_stderr(ctx.stderr_tail);
	if (from_stderr != ExportFailureKind::None) {
		return from_stderr;
	}
	if (ctx.output_empty) {
		return ExportFailureKind::EmptyOutput;
	}
	return ExportFailureKind::ProcessError;
}

// Retry makes sense when the input still exists and the cause can be fixed without
// changing the selected range: missing source, permissions, free space, encoder.
inline bool export_failure_is_retryable(ExportFailureKind kind)
{
	switch (kind) {
	case ExportFailureKind::SourceMissing:
	case ExportFailureKind::SourceUnreadable:
	case ExportFailureKind::FfmpegMissing:
	case ExportFailureKind::DestinationUnwritable:
	case ExportFailureKind::DiskFull:
	case ExportFailureKind::EncoderUnavailable:
	case ExportFailureKind::EmptyOutput:
	case ExportFailureKind::ProcessError:
	case ExportFailureKind::Unknown:
		return true;
	case ExportFailureKind::None:
	case ExportFailureKind::Cancelled:
	case ExportFailureKind::InvalidRange:
	case ExportFailureKind::SizeLimitExceeded:
		return false;
	}
	return false;
}

// REL-11: the size-limited export presets must be checked against the produced
// file, not only against a bitrate estimate. Zero bytes is still an empty result;
// a limit of zero means "no limit".
enum class ExportSizeStatus {
	Ok,
	Empty,
	TooLarge,
};

inline ExportSizeStatus check_export_size(uint64_t bytes, uint64_t limit_bytes, uint64_t *over_by = nullptr)
{
	if (over_by) {
		*over_by = 0;
	}
	if (bytes == 0) {
		return ExportSizeStatus::Empty;
	}
	if (limit_bytes > 0 && bytes > limit_bytes) {
		if (over_by) {
			*over_by = bytes - limit_bytes;
		}
		return ExportSizeStatus::TooLarge;
	}
	return ExportSizeStatus::Ok;
}

// An unavailable hardware encoder is retried once with the bundled software encoder.
inline bool export_failure_needs_software_fallback(ExportFailureKind kind)
{
	return kind == ExportFailureKind::EncoderUnavailable;
}

inline uint64_t export_required_bytes(uint64_t source_bytes, int64_t duration_ms, int64_t in_ms, int64_t out_ms,
				      int video_kbps, int audio_kbps, bool stream_copy)
{
	if (stream_copy) {
		if (duration_ms <= 0 || source_bytes == 0) {
			return 32ULL * 1024 * 1024;
		}
		const int64_t clipped_in = std::clamp<int64_t>(in_ms, 0, duration_ms);
		const int64_t clipped_out = std::clamp<int64_t>(out_ms, 0, duration_ms);
		const uint64_t fraction = clipped_out > clipped_in
						  ? static_cast<uint64_t>(source_bytes) *
							    static_cast<uint64_t>(clipped_out - clipped_in) /
							    static_cast<uint64_t>(duration_ms)
						  : 0;
		return fraction + fraction / 10 + 8ULL * 1024 * 1024;
	}

	const int64_t seconds = std::max<int64_t>(0, (out_ms - in_ms + 999) / 1000);
	const uint64_t bits = static_cast<uint64_t>(seconds) *
			      static_cast<uint64_t>(std::max(0, video_kbps) + std::max(0, audio_kbps)) * 1000ULL;
	const uint64_t bytes = bits / 8ULL;
	return bytes + bytes / 10 + 8ULL * 1024 * 1024;
}

} // namespace playtape::logic
