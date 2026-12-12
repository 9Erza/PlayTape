#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace playtape::core {

struct UnifiedRecordingDiagnostics;

struct DiagnosticExportPreview {
	std::string system_summary;
	std::string health_summary;
	std::vector<std::string> file_entries;
	size_t estimated_size_bytes = 0;
};

class DiagnosticBundleService {
public:
	static DiagnosticBundleService &instance();

	// Prepares preview of items to be included in the diagnostic report
	DiagnosticExportPreview prepare_preview(bool include_crash_dumps = false) const;

	// Generates the diagnostic ZIP package at destination_zip_path
	bool export_bundle(const std::string &destination_zip_path,
			   bool include_crash_dumps,
			   std::string &error_msg);

	// Suggests a default filename, e.g. PlayTape-Diagnostic-20261113-140510.zip
	static std::string generate_default_filename();

	// Content of health_report.json.
	static std::string health_report_json(const UnifiedRecordingDiagnostics &diag);

	// Test mode
	void set_test_mode(bool test) { test_mode_ = test; }
	bool is_test_mode() const { return test_mode_; }

private:
	DiagnosticBundleService() = default;
	~DiagnosticBundleService() = default;
	DiagnosticBundleService(const DiagnosticBundleService &) = delete;
	DiagnosticBundleService &operator=(const DiagnosticBundleService &) = delete;

	bool test_mode_ = false;
};

} // namespace playtape::core
