#pragma once

#include <string>
#include <vector>
#include <atomic>
#include <mutex>
#include <cstdint>

namespace playtape::core {

struct CrashSessionInfo {
	std::string session_id;
	uint32_t pid = 0;
	std::string version;
	std::string start_time_iso;
	std::string crash_time_iso;
	std::string reason;
	std::vector<std::string> last_breadcrumbs;
	std::string minidump_path;
};

class CrashRecoveryManager {
public:
	static CrashRecoveryManager &instance();

	bool initialize(const std::string &config_dir = "");
	void shutdown_cleanly();

	bool had_abnormal_shutdown() const { return had_abnormal_shutdown_.load(); }
	const CrashSessionInfo &last_crash_info() const { return last_crash_info_; }
	void acknowledge_crash();

	// Returns the directory where crashes and dumps are stored
	const std::string &crash_directory() const { return crash_dir_; }

	// Updates sentinel breadcrumbs periodically or during key events
	void sync_sentinel_breadcrumbs();

	// Manual test trigger for verification
	void simulate_abnormal_shutdown_for_test(const std::string &reason = "Test Crash Simulation");

	// Test mode bypass
	void set_test_mode(bool test) { test_mode_ = test; }
	bool is_test_mode() const { return test_mode_; }

private:
	CrashRecoveryManager();
	~CrashRecoveryManager();
	CrashRecoveryManager(const CrashRecoveryManager &) = delete;
	CrashRecoveryManager &operator=(const CrashRecoveryManager &) = delete;

	void install_native_exception_filter();
	void remove_native_exception_filter();
	void write_sentinel(bool clean);

	std::atomic<bool> initialized_{false};
	bool test_mode_ = false;
	std::string config_dir_;
	std::string crash_dir_;
	std::string sentinel_path_;

	std::atomic<bool> had_abnormal_shutdown_{false};
	CrashSessionInfo last_crash_info_;
	mutable std::mutex mutex_;
};

} // namespace playtape::core
