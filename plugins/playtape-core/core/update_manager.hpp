#pragma once

#include <string>
#include <vector>
#include <memory>
#include <atomic>
#include <functional>
#include <cstdint>

namespace playtape::core {

enum class UpdateChannel {
	Stable = 0,
	Beta = 1,
	Development = 2
};

inline const char *update_channel_to_string(UpdateChannel ch)
{
	switch (ch) {
	case UpdateChannel::Stable:
		return "stable";
	case UpdateChannel::Beta:
		return "beta";
	case UpdateChannel::Development:
		return "dev";
	default:
		return "stable";
	}
}

inline UpdateChannel string_to_update_channel(const std::string &s)
{
	if (s == "beta") return UpdateChannel::Beta;
	if (s == "dev" || s == "development") return UpdateChannel::Development;
	return UpdateChannel::Stable;
}

struct UpdatePackageInfo {
	std::string url;
	std::string filename;
	std::string sha256;
	std::string signature;
	size_t size_bytes = 0;
};

struct UpdateManifest {
	uint32_t schema_version = 1;
	std::string product = "PlayTape";
	UpdateChannel channel = UpdateChannel::Stable;
	std::string version;
	uint32_t build_number = 0;
	std::string release_date;
	std::string min_os_version = "10.0.19041";
	std::string architecture = "x64";
	std::string changelog_pl;
	std::string changelog_en;

	UpdatePackageInfo installer_package;
	UpdatePackageInfo portable_package;
};

enum class UpdateCheckStatus {
	UpdateAvailable,
	UpToDate,
	ServerNotConfigured,
	ArchitectureMismatch,
	InvalidManifest,
	CorruptedPackage,
	SecurityVerificationFailed,
	UpdateBlockedByActiveReplay,
	UpdateBlockedByActiveExport,
	Error
};

class PlayTapeUpdateManager {
public:
	static PlayTapeUpdateManager &instance();

	bool initialize();
	void shutdown();

	UpdateChannel current_channel() const { return current_channel_; }
	void set_channel(UpdateChannel channel);

	// Parse and validate a manifest from JSON string or file
	UpdateCheckStatus parse_manifest(const std::string &manifest_json_or_path, UpdateManifest &out_manifest, std::string &error_msg) const;

	// Checks if candidate version is newer than current version
	static bool is_newer_version(const std::string &candidate_ver, uint32_t candidate_build,
				     const std::string &current_ver, uint32_t current_build);

	// Checks whether updates can be safely applied right now
	bool can_apply_update(std::string &reason) const;

	// Verify SHA-256 hash of a file
	static bool verify_file_sha256(const std::string &file_path, const std::string &expected_sha256);

	// Digital authenticity / signature check (Authenticode or manifest crypto signature)
	static bool verify_package_authenticity(const std::string &file_path,
						const std::string &expected_signature,
						bool is_pe_installer,
						std::string &error_msg);

	// Validates portable ZIP structure (ensures no path traversal like '..' or absolute paths)
	static bool validate_zip_structure(const std::string &zip_path, std::string &error_msg);

	// Check updates (offline/local or future endpoint)
	UpdateCheckStatus check_for_updates(const std::string &custom_manifest_path, UpdateManifest &out_manifest, std::string &status_msg);

	// Prepare portable update (creates backup of current version and writes recovery/swap script)
	bool prepare_portable_update(const std::string &portable_zip_path,
				     const std::string &app_root_dir,
				     std::string &out_script_path,
				     std::string &error_msg);

	// Perform rollback from backup directory
	static bool rollback_portable_update(const std::string &backup_dir,
					     const std::string &app_root_dir,
					     std::string &error_msg);

	// Test mode controls
	void set_test_mode(bool test) { test_mode_ = test; }
	bool is_test_mode() const { return test_mode_; }

	void set_test_active_replay(bool active) { test_replay_active_ = active; }
	void set_test_active_export(bool active) { test_export_active_ = active; }

private:
	PlayTapeUpdateManager();
	~PlayTapeUpdateManager();
	PlayTapeUpdateManager(const PlayTapeUpdateManager &) = delete;
	PlayTapeUpdateManager &operator=(const PlayTapeUpdateManager &) = delete;

	UpdateChannel current_channel_ = UpdateChannel::Stable;
	bool test_mode_ = false;
	bool test_replay_active_ = false;
	bool test_export_active_ = false;
};

} // namespace playtape::core
