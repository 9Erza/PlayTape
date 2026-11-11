#include "obs_frontend_gateway.hpp"
#include "../core/logger.hpp"

#include <ctime>
#include <chrono>

namespace playtape::frontend {

ObsFrontendGateway &ObsFrontendGateway::instance()
{
	static ObsFrontendGateway s_instance;
	return s_instance;
}

void ObsFrontendGateway::init()
{
	if (initialized_) {
		return;
	}

	Logger::info("Registering OBS Frontend API event callback...");
	obs_frontend_add_event_callback(on_frontend_event, this);
	initialized_ = true;
}

void ObsFrontendGateway::shutdown()
{
	if (!initialized_) {
		return;
	}

	Logger::info("Removing OBS Frontend API event callback...");
	obs_frontend_remove_event_callback(on_frontend_event, this);
	clear_listeners();
	initialized_ = false;
}

ObsStatusSnapshot ObsFrontendGateway::get_status_snapshot() const
{
	ObsStatusSnapshot s;
	s.obs_version = obs_get_version_string();
	s.frontend_connected = initialized_;
	s.recording_active = obs_frontend_recording_active();
	s.recording_paused = obs_frontend_recording_paused();
	s.replay_buffer_active = obs_frontend_replay_buffer_active();
	s.streaming_active = obs_frontend_streaming_active();
	s.virtualcam_active = obs_frontend_virtualcam_active();
	s.last_event_name = last_event_name_;
	s.last_event_time = last_event_time_;
	return s;
}

void ObsFrontendGateway::add_listener(EventListener listener)
{
	listeners_.push_back(std::move(listener));
}

void ObsFrontendGateway::clear_listeners()
{
	listeners_.clear();
}

void ObsFrontendGateway::on_frontend_event(enum obs_frontend_event event, void *private_data)
{
	auto *self = static_cast<ObsFrontendGateway *>(private_data);
	if (!self) {
		return;
	}

	self->last_event_name_ = event_to_string(event);

	auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
	struct tm tm_buf;
#if defined(_WIN32)
	localtime_s(&tm_buf, &now);
#else
	localtime_r(&now, &tm_buf);
#endif
	char time_str[16];
	std::snprintf(time_str, sizeof(time_str), "%02d:%02d:%02d", tm_buf.tm_hour, tm_buf.tm_min, tm_buf.tm_sec);
	self->last_event_time_ = time_str;

	Logger::debug(std::string("Frontend Event received: ") + self->last_event_name_);

	ObsStatusSnapshot snapshot = self->get_status_snapshot();
	for (const auto &listener : self->listeners_) {
		if (listener) {
			listener(event, snapshot);
		}
	}
}

const char *ObsFrontendGateway::event_to_string(enum obs_frontend_event event)
{
	switch (event) {
	case OBS_FRONTEND_EVENT_STREAMING_STARTING:
		return "STREAMING_STARTING";
	case OBS_FRONTEND_EVENT_STREAMING_STARTED:
		return "STREAMING_STARTED";
	case OBS_FRONTEND_EVENT_STREAMING_STOPPING:
		return "STREAMING_STOPPING";
	case OBS_FRONTEND_EVENT_STREAMING_STOPPED:
		return "STREAMING_STOPPED";
	case OBS_FRONTEND_EVENT_RECORDING_STARTING:
		return "RECORDING_STARTING";
	case OBS_FRONTEND_EVENT_RECORDING_STARTED:
		return "RECORDING_STARTED";
	case OBS_FRONTEND_EVENT_RECORDING_STOPPING:
		return "RECORDING_STOPPING";
	case OBS_FRONTEND_EVENT_RECORDING_STOPPED:
		return "RECORDING_STOPPED";
	case OBS_FRONTEND_EVENT_RECORDING_PAUSED:
		return "RECORDING_PAUSED";
	case OBS_FRONTEND_EVENT_RECORDING_UNPAUSED:
		return "RECORDING_UNPAUSED";
	case OBS_FRONTEND_EVENT_SCENE_CHANGED:
		return "SCENE_CHANGED";
	case OBS_FRONTEND_EVENT_SCENE_LIST_CHANGED:
		return "SCENE_LIST_CHANGED";
	case OBS_FRONTEND_EVENT_TRANSITION_CHANGED:
		return "TRANSITION_CHANGED";
	case OBS_FRONTEND_EVENT_TRANSITION_STOPPED:
		return "TRANSITION_STOPPED";
	case OBS_FRONTEND_EVENT_TRANSITION_LIST_CHANGED:
		return "TRANSITION_LIST_CHANGED";
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
		return "SCENE_COLLECTION_CHANGED";
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_LIST_CHANGED:
		return "SCENE_COLLECTION_LIST_CHANGED";
	case OBS_FRONTEND_EVENT_PROFILE_CHANGED:
		return "PROFILE_CHANGED";
	case OBS_FRONTEND_EVENT_PROFILE_LIST_CHANGED:
		return "PROFILE_LIST_CHANGED";
	case OBS_FRONTEND_EVENT_EXIT:
		return "EXIT";
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTING:
		return "REPLAY_BUFFER_STARTING";
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED:
		return "REPLAY_BUFFER_STARTED";
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPING:
		return "REPLAY_BUFFER_STOPPING";
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED:
		return "REPLAY_BUFFER_STOPPED";
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVING:
		return "REPLAY_BUFFER_SAVING";
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED:
		return "REPLAY_BUFFER_SAVED";
	case OBS_FRONTEND_EVENT_STUDIO_MODE_ENABLED:
		return "STUDIO_MODE_ENABLED";
	case OBS_FRONTEND_EVENT_STUDIO_MODE_DISABLED:
		return "STUDIO_MODE_DISABLED";
	case OBS_FRONTEND_EVENT_PREVIEW_SCENE_CHANGED:
		return "PREVIEW_SCENE_CHANGED";
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
		return "FINISHED_LOADING";
	case OBS_FRONTEND_EVENT_VIRTUALCAM_STARTED:
		return "VIRTUALCAM_STARTED";
	case OBS_FRONTEND_EVENT_VIRTUALCAM_STOPPED:
		return "VIRTUALCAM_STOPPED";
	case OBS_FRONTEND_EVENT_THEME_CHANGED:
		return "THEME_CHANGED";
	case OBS_FRONTEND_EVENT_SCREENSHOT_TAKEN:
		return "SCREENSHOT_TAKEN";
	default:
		return "UNKNOWN_EVENT";
	}
}

} // namespace playtape::frontend
