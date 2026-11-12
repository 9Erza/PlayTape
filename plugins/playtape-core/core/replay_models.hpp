#pragma once

#include <string>
#include <cstdint>

namespace playtape {

enum class ReplayState {
	Disabled,
	Idle,
	Preparing,
	Starting,
	Buffering,
	Saving,
	Stopping,
	Error,
	ExternallyControlled
};

enum class ReplaySaveOperationState {
	Idle,
	SaveRequested,
	Saving,
	Saved,
	Failed
};

inline const char *replay_save_op_to_string(ReplaySaveOperationState s)
{
	switch (s) {
	case ReplaySaveOperationState::Idle:
		return "Idle";
	case ReplaySaveOperationState::SaveRequested:
		return "SaveRequested";
	case ReplaySaveOperationState::Saving:
		return "Saving";
	case ReplaySaveOperationState::Saved:
		return "Saved";
	case ReplaySaveOperationState::Failed:
		return "Failed";
	default:
		return "Unknown";
	}
}

inline const char *replay_state_to_string(ReplayState s)
{
	switch (s) {
	case ReplayState::Disabled:
		return "Disabled";
	case ReplayState::Idle:
		return "Idle";
	case ReplayState::Preparing:
		return "Preparing";
	case ReplayState::Starting:
		return "Starting";
	case ReplayState::Buffering:
		return "Buffering";
	case ReplayState::Saving:
		return "Saving";
	case ReplayState::Stopping:
		return "Stopping";
	case ReplayState::Error:
		return "Error";
	case ReplayState::ExternallyControlled:
		return "ExternallyControlled";
	default:
		return "Unknown";
	}
}

inline const char *replay_state_to_locale_key(ReplayState s)
{
	switch (s) {
	case ReplayState::Disabled:
		return "PlayTape.ReplayState.Disabled";
	case ReplayState::Idle:
		return "PlayTape.ReplayState.Idle";
	case ReplayState::Preparing:
		return "PlayTape.ReplayState.Preparing";
	case ReplayState::Starting:
		return "PlayTape.ReplayState.Starting";
	case ReplayState::Buffering:
		return "PlayTape.ReplayState.Buffering";
	case ReplayState::Saving:
		return "PlayTape.ReplayState.Saving";
	case ReplayState::Stopping:
		return "PlayTape.ReplayState.Stopping";
	case ReplayState::Error:
		return "PlayTape.ReplayState.Error";
	case ReplayState::ExternallyControlled:
		return "PlayTape.ReplayState.ExternallyControlled";
	default:
		return "PlayTape.Status.None";
	}
}

enum class ReplayOwnership {
	None,
	PlayTapeAuto,
	PlayTapeManual,
	ExternalOrUser
};

inline const char *replay_ownership_to_string(ReplayOwnership o)
{
	switch (o) {
	case ReplayOwnership::PlayTapeAuto:
		return "PlayTape (Auto)";
	case ReplayOwnership::PlayTapeManual:
		return "PlayTape (Manual)";
	case ReplayOwnership::ExternalOrUser:
		return "OBS / External";
	case ReplayOwnership::None:
	default:
		return "None";
	}
}

inline const char *replay_ownership_to_locale_key(ReplayOwnership o)
{
	switch (o) {
	case ReplayOwnership::PlayTapeAuto:
		return "PlayTape.ReplayOwnership.PlayTapeAuto";
	case ReplayOwnership::PlayTapeManual:
		return "PlayTape.ReplayOwnership.PlayTapeManual";
	case ReplayOwnership::ExternalOrUser:
		return "PlayTape.ReplayOwnership.ExternalOrUser";
	case ReplayOwnership::None:
	default:
		return "PlayTape.ReplayOwnership.None";
	}
}

enum class CaptureSourceStatus {
	ReadyGameCapture,
	ReadyWindowCapture,
	ReadyDisplayCapture,
	ReadySynthetic,
	Missing,
	NoScene
};

inline const char *capture_source_status_to_locale_key(CaptureSourceStatus s)
{
	switch (s) {
	case CaptureSourceStatus::ReadyGameCapture:
		return "PlayTape.CaptureStatus.ReadyGameCapture";
	case CaptureSourceStatus::ReadyWindowCapture:
		return "PlayTape.CaptureStatus.ReadyWindowCapture";
	case CaptureSourceStatus::ReadyDisplayCapture:
		return "PlayTape.CaptureStatus.ReadyDisplayCapture";
	case CaptureSourceStatus::ReadySynthetic:
		return "PlayTape.CaptureStatus.ReadySynthetic";
	case CaptureSourceStatus::Missing:
		return "PlayTape.CaptureStatus.Missing";
	case CaptureSourceStatus::NoScene:
		return "PlayTape.CaptureStatus.NoScene";
	default:
		return "PlayTape.Status.None";
	}
}

struct SavedClipInfo {
	std::string path;
	uint64_t file_size_bytes = 0;
	std::string timestamp_str;
	bool exists = false;

	void clear()
	{
		path.clear();
		file_size_bytes = 0;
		timestamp_str.clear();
		exists = false;
	}
};

struct ReplayDiagnostics {
	std::string last_error;
	std::string last_warning;
	int last_obs_error_code = 0;
	bool obs_replay_buffer_configured = false;
	uint32_t obs_configured_duration_sec = 0;
	CaptureSourceStatus capture_status = CaptureSourceStatus::Missing;
	std::string last_transition_note;

	void clear_errors()
	{
		last_error.clear();
		last_warning.clear();
		last_obs_error_code = 0;
	}
};

} // namespace playtape
