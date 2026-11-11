#pragma once

#include <string>
#include <functional>
#include <vector>
#include <obs.h>
#include <obs-frontend-api.h>

namespace playtape::frontend {

struct ObsStatusSnapshot {
	std::string obs_version;
	bool frontend_connected = false;
	bool recording_active = false;
	bool recording_paused = false;
	bool replay_buffer_active = false;
	bool streaming_active = false;
	bool virtualcam_active = false;
	std::string last_event_name = "None";
	std::string last_event_time = "--:--:--";
};

using EventListener = std::function<void(enum obs_frontend_event, const ObsStatusSnapshot &)>;

class ObsFrontendGateway {
public:
	static ObsFrontendGateway &instance();

	void init();
	void shutdown();

	bool is_initialized() const { return initialized_; }

	ObsStatusSnapshot get_status_snapshot() const;

	void add_listener(EventListener listener);
	void clear_listeners();

	static const char *event_to_string(enum obs_frontend_event event);

private:
	ObsFrontendGateway() = default;
	~ObsFrontendGateway() = default;

	static void on_frontend_event(enum obs_frontend_event event, void *private_data);

	bool initialized_ = false;
	std::string last_event_name_ = "None";
	std::string last_event_time_ = "--:--:--";
	std::vector<EventListener> listeners_;
};

} // namespace playtape::frontend
