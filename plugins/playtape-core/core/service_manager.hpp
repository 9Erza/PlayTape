#pragma once

#include <chrono>
#include <string>

namespace playtape {

class GameDiscoveryService;
class ReplayController;

class ServiceManager {
public:
	static ServiceManager &instance();

	bool initialize();
	void shutdown();

	bool is_initialized() const { return initialized_; }
	int64_t uptime_seconds() const;
	std::string uptime_formatted() const;

	GameDiscoveryService &discovery_service();
	ReplayController &replay_controller();

private:
	ServiceManager() = default;
	~ServiceManager() = default;

	bool initialized_ = false;
	std::chrono::steady_clock::time_point start_time_;
};

} // namespace playtape
