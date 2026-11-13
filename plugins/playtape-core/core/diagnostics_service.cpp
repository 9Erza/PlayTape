#include "diagnostics_service.hpp"
#include "playtape_version.hpp"

#include <chrono>
#include <iomanip>
#include <sstream>
#include <fstream>
#include <filesystem>
#include <regex>
#include <random>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#endif

namespace playtape::core {

namespace {

std::string generate_session_id()
{
	auto now = std::chrono::system_clock::now().time_since_epoch().count();
	std::mt19937_64 rng(static_cast<uint64_t>(now));
	std::uniform_int_distribution<uint64_t> dist;
	uint64_t r1 = dist(rng);
	uint64_t r2 = dist(rng);

	char buf[36];
	snprintf(buf, sizeof(buf), "sess_%08llx%08llx",
		 static_cast<unsigned long long>(r1 & 0xFFFFFFFF),
		 static_cast<unsigned long long>(r2 & 0xFFFFFFFF));
	return std::string(buf);
}

std::string format_timestamp_ms(std::chrono::system_clock::time_point tp)
{
	auto duration = tp.time_since_epoch();
	auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(duration) % 1000;
	std::time_t tt = std::chrono::system_clock::to_time_t(tp);

	std::tm tm_buf{};
#ifdef _WIN32
	localtime_s(&tm_buf, &tt);
#else
	localtime_r(&tt, &tm_buf);
#endif

	char buf[32];
	snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d.%03d",
		 tm_buf.tm_year + 1900, tm_buf.tm_mon + 1, tm_buf.tm_mday,
		 tm_buf.tm_hour, tm_buf.tm_min, tm_buf.tm_sec,
		 static_cast<int>(millis.count()));
	return std::string(buf);
}

} // namespace

DiagnosticsService &DiagnosticsService::instance()
{
	static DiagnosticsService s_instance;
	return s_instance;
}

DiagnosticsService::DiagnosticsService()
{
	session_id_ = generate_session_id();
}

DiagnosticsService::~DiagnosticsService()
{
	shutdown();
}

bool DiagnosticsService::initialize(const std::string &log_dir)
{
	std::lock_guard<std::mutex> lock(log_mutex_);
	if (initialized_.load()) {
		return true;
	}

	if (!log_dir.empty()) {
		log_dir_ = log_dir;
	} else {
#ifdef _WIN32
		// Check for portable mode
		char exe_path[MAX_PATH] = {0};
		GetModuleFileNameA(NULL, exe_path, MAX_PATH);
		std::filesystem::path p = std::filesystem::path(exe_path).parent_path();
		std::filesystem::path root_portable = p.parent_path().parent_path() / "portable_mode.txt";
		if (std::filesystem::exists(root_portable)) {
			log_dir_ = (p.parent_path().parent_path() / "config" / "PlayTape" / "diagnostics").string();
		} else {
			char appdata[MAX_PATH] = {0};
			if (SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_APPDATA, NULL, 0, appdata))) {
				log_dir_ = (std::filesystem::path(appdata) / "PlayTape" / "diagnostics").string();
			} else {
				log_dir_ = (p / "diagnostics").string();
			}
		}
#else
		log_dir_ = "./diagnostics";
#endif
	}

	try {
		std::error_code ec;
		std::filesystem::create_directories(std::filesystem::path(log_dir_), ec);
	} catch (...) {
	}

	current_log_path_ = (std::filesystem::path(log_dir_) / "playtape_diagnostics.log").string();
	rotate_files_locked();

	initialized_.store(true);

	// Write startup banner
	std::string banner = "\n=======================================================\n"
			     " PlayTape Production Diagnostics Log Session Start\n"
			     " Version:   " + std::string(playtape::version()) + "\n"
			     " Commit:    " + std::string(playtape::commit_hash()) + "\n"
			     " SessionID: " + session_id_ + "\n"
			     " Timestamp: " + format_timestamp_ms(std::chrono::system_clock::now()) + "\n"
			     "=======================================================\n";

	std::ofstream out(current_log_path_, std::ios::app | std::ios::binary);
	if (out.is_open()) {
		out << banner;
		out.flush();
	}

	return true;
}

void DiagnosticsService::shutdown()
{
	if (!initialized_.load()) {
		return;
	}

	{
		std::lock_guard<std::mutex> lock(log_mutex_);
		std::string footer = "[SHUTDOWN] Diagnostics logging terminated cleanly for session " + session_id_ + "\n";
		std::ofstream out(current_log_path_, std::ios::app | std::ios::binary);
		if (out.is_open()) {
			out << footer;
			out.flush();
		}
		initialized_.store(false);
	}
}

std::string DiagnosticsService::sanitize_text(std::string_view text)
{
	std::string res(text);

#ifdef _WIN32
	// Anonymize user profile names in Windows paths
	// e.g. "C:\Users\username\..." or "C:/Users/username/..."
	static const std::regex user_regex(R"(([a-zA-Z]:[/\\][uU]sers[/\\])([^/\\\s"']+))");
	res = std::regex_replace(res, user_regex, "$1<user>");
#endif

	// Scrub potential bearer tokens or secrets
	static const std::regex token_regex(R"((bearer\s+|token[:=]\s*)[a-zA-Z0-9_\-\.]{16,})", std::regex_constants::icase);
	res = std::regex_replace(res, token_regex, "$1<masked_token>");

	// Scrub password assignments
	static const std::regex pass_regex(R"((password[:=]\s*)[^\s"']{3,})", std::regex_constants::icase);
	res = std::regex_replace(res, pass_regex, "$1<masked_password>");

	return res;
}

void DiagnosticsService::log(DiagnosticLevel level,
			     std::string_view category,
			     std::string_view action,
			     std::string_view details,
			     std::string_view op_id)
{
	auto now = std::chrono::system_clock::now();
	std::string ts_str = format_timestamp_ms(now);
	int64_t ts_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();

	std::string clean_details = sanitize_text(details);
	std::string clean_action = sanitize_text(action);
	std::string clean_category = sanitize_text(category);
	std::string clean_op_id = sanitize_text(op_id);

	DiagnosticRecord record;
	record.timestamp_ms = ts_ms;
	record.time_iso = ts_str;
	record.level = level;
	record.session_id = session_id_;
	record.op_id = clean_op_id.empty() ? "-" : clean_op_id;
	record.category = clean_category;
	record.action = clean_action;
	record.details = clean_details;

	// Build formatted line
	std::ostringstream ss;
	ss << "[" << ts_str << "] "
	   << "[" << std::setw(5) << std::left << diagnostic_level_to_string(level) << "] "
	   << "[" << session_id_ << "] "
	   << "[" << record.op_id << "] "
	   << "[" << record.category << "::" << record.action << "] "
	   << record.details << "\n";

	std::string line = ss.str();

	std::lock_guard<std::mutex> lock(log_mutex_);

	// Store in recent records
	recent_records_.push_back(record);
	if (recent_records_.size() > kMaxRecentRecords) {
		recent_records_.pop_front();
	}

	// Add to breadcrumbs
	std::string breadcrumb = "[" + ts_str + "] [" + record.category + "::" + record.action + "] " + record.details;
	breadcrumbs_.push_back(breadcrumb);
	if (breadcrumbs_.size() > kMaxBreadcrumbs) {
		breadcrumbs_.pop_front();
	}

	// Append to file
	if (initialized_.load() && !current_log_path_.empty()) {
		rotate_files_locked();

		std::ofstream out(current_log_path_, std::ios::app | std::ios::binary);
		if (out.is_open()) {
			out << line;
			out.flush();
		}
	}
}

void DiagnosticsService::add_breadcrumb(std::string_view category, std::string_view action, std::string_view details)
{
	auto now = std::chrono::system_clock::now();
	std::string ts = format_timestamp_ms(now);
	std::string s_cat = sanitize_text(category);
	std::string s_act = sanitize_text(action);
	std::string s_det = sanitize_text(details);

	std::string item = "[" + ts + "] [" + s_cat + "::" + s_act + "] " + s_det;

	std::lock_guard<std::mutex> lock(log_mutex_);
	breadcrumbs_.push_back(item);
	if (breadcrumbs_.size() > kMaxBreadcrumbs) {
		breadcrumbs_.pop_front();
	}
}

std::vector<std::string> DiagnosticsService::get_breadcrumbs(size_t max_count) const
{
	std::lock_guard<std::mutex> lock(log_mutex_);
	std::vector<std::string> res;
	size_t start = (breadcrumbs_.size() > max_count) ? (breadcrumbs_.size() - max_count) : 0;
	for (size_t i = start; i < breadcrumbs_.size(); ++i) {
		res.push_back(breadcrumbs_[i]);
	}
	return res;
}

std::vector<DiagnosticRecord> DiagnosticsService::get_recent_records(size_t max_count) const
{
	std::lock_guard<std::mutex> lock(log_mutex_);
	std::vector<DiagnosticRecord> res;
	size_t start = (recent_records_.size() > max_count) ? (recent_records_.size() - max_count) : 0;
	for (size_t i = start; i < recent_records_.size(); ++i) {
		res.push_back(recent_records_[i]);
	}
	return res;
}

size_t DiagnosticsService::current_log_size() const
{
	std::error_code ec;
	auto sz = std::filesystem::file_size(std::filesystem::path(current_log_path_), ec);
	return ec ? 0 : static_cast<size_t>(sz);
}

void DiagnosticsService::rotate_logs_if_needed()
{
	std::lock_guard<std::mutex> lock(log_mutex_);
	rotate_files_locked();
}

void DiagnosticsService::rotate_files_locked()
{
	if (current_log_path_.empty()) {
		return;
	}

	std::error_code ec;
	auto sz = std::filesystem::file_size(std::filesystem::path(current_log_path_), ec);
	if (!ec && sz >= kMaxLogFileSizeBytes) {
		// Rotate: .2 -> .3, .1 -> .2, log -> .1
		for (int i = static_cast<int>(kMaxRotatedFiles); i >= 1; --i) {
			std::string src = (i == 1) ? current_log_path_ : (current_log_path_ + "." + std::to_string(i - 1));
			std::string dst = current_log_path_ + "." + std::to_string(i);

			if (std::filesystem::exists(std::filesystem::path(src), ec)) {
				if (std::filesystem::exists(std::filesystem::path(dst), ec)) {
					std::filesystem::remove(std::filesystem::path(dst), ec);
				}
				std::filesystem::rename(std::filesystem::path(src), std::filesystem::path(dst), ec);
			}
		}
	}
}

void DiagnosticsService::flush()
{
	std::lock_guard<std::mutex> lock(log_mutex_);
	// In the synchronous write mode with out.flush() on each append, pending writes are already synced.
}

} // namespace playtape::core
