#pragma once

#include <string>
#include <windows.h>

namespace playtape::platform {

class AutostartManager {
public:
	static AutostartManager &instance();

	// Check if autostart is supported in current environment
	bool is_supported() const;

	// Check if autostart is currently enabled in registry
	bool is_enabled() const;

	// Enable or disable autostart in registry
	// Returns true on success
	bool set_enabled(bool enabled, bool start_minimized = false);

	// Check if current executable is running from a dev/build directory
	bool is_dev_build() const;

	// Path of the current executable (or obs64.exe)
	std::wstring target_executable_path() const;

	// Build the command-line string stored in registry
	std::wstring build_command_line(bool start_minimized) const;

	// Testing hook: override registry subkey for safe isolated unit testing
	void set_test_registry_key(const std::wstring &key_path);
	std::wstring registry_key() const;
	void reset_test_registry_key();

private:
	AutostartManager();
	~AutostartManager() = default;

	AutostartManager(const AutostartManager &) = delete;
	AutostartManager &operator=(const AutostartManager &) = delete;

	std::wstring custom_registry_key_;
};

} // namespace playtape::platform
