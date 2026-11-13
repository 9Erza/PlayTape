#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <deque>
#include <mutex>
#include <atomic>
#include <chrono>
#include <cstdint>

namespace playtape::core {

enum class DiagnosticLevel {
	Debug = 0,
	Info = 1,
	Warning = 2,
	Error = 3,
	Critical = 4
};

inline const char *diagnostic_level_to_string(DiagnosticLevel level)
{
	switch (level) {
	case DiagnosticLevel::Debug:
		return "DEBUG";
	case DiagnosticLevel::Info:
		return "INFO";
	case DiagnosticLevel::Warning:
		return "WARN";
	case DiagnosticLevel::Error:
		return "ERROR";
	case DiagnosticLevel::Critical:
		return "CRIT";
	default:
		return "INFO";
	}
}

struct DiagnosticRecord {
	int64_t timestamp_ms = 0;
	std::string time_iso;
	DiagnosticLevel level = DiagnosticLevel::Info;
	std::string session_id;
	std::string op_id;
	std::string category;
	std::string action;
	std::string details;
};

class DiagnosticsService {
public:
	static DiagnosticsService &instance();

	bool initialize(const std::string &log_dir = "");
	void shutdown();
	bool is_initialized() const { return initialized_.load(); }

	const std::string &session_id() const { return session_id_; }
	const std::string &log_directory() const { return log_dir_; }
	const std::string &current_log_path() const { return current_log_path_; }

	void log(DiagnosticLevel level,
		 std::string_view category,
		 std::string_view action,
		 std::string_view details,
		 std::string_view op_id = "");

	void debug(std::string_view category, std::string_view action, std::string_view details, std::string_view op_id = "")
	{
		log(DiagnosticLevel::Debug, category, action, details, op_id);
	}
	void debug(std::string_view category, std::string_view details)
	{
		log(DiagnosticLevel::Debug, category, "", details, "");
	}
	void info(std::string_view category, std::string_view action, std::string_view details, std::string_view op_id = "")
	{
		log(DiagnosticLevel::Info, category, action, details, op_id);
	}
	void info(std::string_view category, std::string_view details)
	{
		log(DiagnosticLevel::Info, category, "", details, "");
	}
	void warning(std::string_view category, std::string_view action, std::string_view details, std::string_view op_id = "")
	{
		log(DiagnosticLevel::Warning, category, action, details, op_id);
	}
	void warning(std::string_view category, std::string_view details)
	{
		log(DiagnosticLevel::Warning, category, "", details, "");
	}
	void error(std::string_view category, std::string_view action, std::string_view details, std::string_view op_id = "")
	{
		log(DiagnosticLevel::Error, category, action, details, op_id);
	}
	void error(std::string_view category, std::string_view details)
	{
		log(DiagnosticLevel::Error, category, "", details, "");
	}
	void critical(std::string_view category, std::string_view action, std::string_view details, std::string_view op_id = "")
	{
		log(DiagnosticLevel::Critical, category, action, details, op_id);
	}
	void critical(std::string_view category, std::string_view details)
	{
		log(DiagnosticLevel::Critical, category, "", details, "");
	}

	// Breadcrumb operations buffer (for crash snapshots & export)
	void add_breadcrumb(std::string_view category, std::string_view action, std::string_view details);
	std::vector<std::string> get_breadcrumbs(size_t max_count = 50) const;
	std::vector<DiagnosticRecord> get_recent_records(size_t max_count = 100) const;

	// Anonymization / sanitization engine
	static std::string sanitize_text(std::string_view text);

	// Log rotation controls
	void rotate_logs_if_needed();
	size_t current_log_size() const;

	// Flushing
	void flush();

	// Test injection helper
	void set_test_mode(bool test) { test_mode_ = test; }
	bool is_test_mode() const { return test_mode_; }

private:
	DiagnosticsService();
	~DiagnosticsService();
	DiagnosticsService(const DiagnosticsService &) = delete;
	DiagnosticsService &operator=(const DiagnosticsService &) = delete;

	void rotate_files_locked();

	std::atomic<bool> initialized_{false};
	bool test_mode_ = false;
	std::string session_id_;
	std::string log_dir_;
	std::string current_log_path_;

	mutable std::mutex log_mutex_;
	std::deque<std::string> breadcrumbs_;
	std::deque<DiagnosticRecord> recent_records_;

	static constexpr size_t kMaxBreadcrumbs = 60;
	static constexpr size_t kMaxRecentRecords = 150;
	static constexpr size_t kMaxLogFileSizeBytes = 5 * 1024 * 1024; // 5 MB
	static constexpr size_t kMaxRotatedFiles = 3;
};

} // namespace playtape::core
