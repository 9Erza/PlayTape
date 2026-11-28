#include "crash_recovery_manager.hpp"
#include "core_text.hpp"
#include "path_utils.hpp"
#include "diagnostics_service.hpp"
#include "playtape_version.hpp"

#include <fstream>
#include <sstream>
#include <filesystem>
#include <chrono>
#include <iomanip>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#include <dbghelp.h>
#endif

namespace playtape::core {

namespace {

#ifdef _WIN32
LPTOP_LEVEL_EXCEPTION_FILTER s_previous_filter = nullptr;
wchar_t s_crash_dump_dir[MAX_PATH] = {0};

LONG WINAPI PlayTapeUnhandledExceptionFilter(PEXCEPTION_POINTERS exception_ptrs)
{
	if (s_crash_dump_dir[0] != L'\0') {
		HMODULE dbghelp = LoadLibraryA("dbghelp.dll");
		if (dbghelp) {
			typedef BOOL(WINAPI * MiniDumpWriteDump_t)(
				HANDLE, DWORD, HANDLE, MINIDUMP_TYPE,
				PMINIDUMP_EXCEPTION_INFORMATION,
				PMINIDUMP_USER_STREAM_INFORMATION,
				PMINIDUMP_CALLBACK_INFORMATION);

			auto pfnDump = reinterpret_cast<MiniDumpWriteDump_t>(
				GetProcAddress(dbghelp, "MiniDumpWriteDump"));
			if (pfnDump) {
				wchar_t dump_path[MAX_PATH];
				swprintf_s(dump_path, MAX_PATH, L"%ls\\playtape_crash_%lu.dmp",
					   s_crash_dump_dir, GetCurrentProcessId());

				HANDLE hFile = CreateFileW(dump_path, GENERIC_WRITE, FILE_SHARE_READ,
							   NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
				if (hFile != INVALID_HANDLE_VALUE) {
					MINIDUMP_EXCEPTION_INFORMATION mei;
					mei.ThreadId = GetCurrentThreadId();
					mei.ExceptionPointers = exception_ptrs;
					mei.ClientPointers = FALSE;

					pfnDump(GetCurrentProcess(), GetCurrentProcessId(), hFile,
						MiniDumpNormal, &mei, NULL, NULL);
					CloseHandle(hFile);
				}
			}
			FreeLibrary(dbghelp);
		}
	}

	if (s_previous_filter) {
		return s_previous_filter(exception_ptrs);
	}
	return EXCEPTION_CONTINUE_SEARCH;
}
#endif

std::string get_current_time_iso()
{
	auto now = std::chrono::system_clock::now();
	auto duration = now.time_since_epoch();
	auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(duration) % 1000;
	std::time_t tt = std::chrono::system_clock::to_time_t(now);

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

CrashRecoveryManager &CrashRecoveryManager::instance()
{
	static CrashRecoveryManager s_instance;
	return s_instance;
}

CrashRecoveryManager::CrashRecoveryManager() = default;

CrashRecoveryManager::~CrashRecoveryManager()
{
	shutdown_cleanly();
}

bool CrashRecoveryManager::initialize(const std::string &config_dir)
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (initialized_.load()) {
		return true;
	}

	if (!config_dir.empty()) {
		config_dir_ = config_dir;
	} else {
#ifdef _WIN32
		wchar_t exe_path[MAX_PATH] = {0};
		GetModuleFileNameW(NULL, exe_path, MAX_PATH);
		std::filesystem::path p = to_path(exe_path).parent_path();
		std::filesystem::path root_portable = p.parent_path().parent_path() / "portable_mode.txt";
		if (std::filesystem::exists(root_portable)) {
			config_dir_ = to_utf8((p.parent_path().parent_path() / "config" / "PlayTape"));
		} else {
			wchar_t appdata[MAX_PATH] = {0};
			if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appdata))) {
				config_dir_ = to_utf8((to_path(appdata) / "PlayTape"));
			} else {
				config_dir_ = to_utf8((p / "config"));
			}
		}
#else
		config_dir_ = "./config/PlayTape";
#endif
	}

	crash_dir_ = to_utf8((to_path(config_dir_) / "crashes"));
	sentinel_path_ = to_utf8((to_path(config_dir_) / "session_sentinel.json"));

	std::error_code ec;
	std::filesystem::create_directories(to_path(crash_dir_), ec);

#ifdef _WIN32
	wcsncpy_s(s_crash_dump_dir, MAX_PATH, to_path(crash_dir_).wstring().c_str(), _TRUNCATE);
#endif

	// Check previous sentinel
	if (std::filesystem::exists(to_path(sentinel_path_), ec)) {
		std::ifstream in(to_path(sentinel_path_));
		std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
		in.close();

		if (!content.empty() && content.find("\"clean_shutdown\": true") == std::string::npos) {
			// Abnormal shutdown detected!
			had_abnormal_shutdown_.store(true);

			last_crash_info_.crash_time_iso = get_current_time_iso();
			last_crash_info_.reason = core_text("PlayTape.Crash.UnexpectedReason", "Aplikacja została nieoczekiwanie zamknięta lub zawieszona.");

			// Parse session id from sentinel if possible
			auto pos_sess = content.find("\"session_id\": \"");
			if (pos_sess != std::string::npos) {
				auto end_pos = content.find("\"", pos_sess + 15);
				if (end_pos != std::string::npos) {
					last_crash_info_.session_id = content.substr(pos_sess + 15, end_pos - (pos_sess + 15));
				}
			}

			// Archive sentinel file to crashes directory
			std::string archive_path = to_utf8((to_path(crash_dir_) /
						    ("abnormal_exit_" + std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + ".json")));
			std::ofstream arc(to_path(archive_path));
			if (arc.is_open()) {
				arc << content;
				arc.close();
			}

			// Check if this crash was already acknowledged previously
			std::string ack_path = to_utf8((to_path(crash_dir_) / "last_acknowledged_crash.txt"));
			if (std::filesystem::exists(to_path(ack_path), ec)) {
				std::ifstream ack_in(to_path(ack_path));
				std::string ack_sess;
				if (std::getline(ack_in, ack_sess) && !last_crash_info_.session_id.empty()) {
					if (ack_sess.find(last_crash_info_.session_id) != std::string::npos) {
						had_abnormal_shutdown_.store(false);
					}
				}
			}

			if (had_abnormal_shutdown_.load()) {
				DiagnosticsService::instance().critical("CrashRecovery", "AbnormalShutdownDetected",
									"Previous session terminated uncleanly. Archived to " + archive_path);
			}
		}
	}

	// Write new active sentinel for current session
	write_sentinel(false);

	if (!test_mode_) {
		install_native_exception_filter();
	}

	initialized_.store(true);
	return true;
}

void CrashRecoveryManager::install_native_exception_filter()
{
#ifdef _WIN32
	s_previous_filter = SetUnhandledExceptionFilter(PlayTapeUnhandledExceptionFilter);
#endif
}

void CrashRecoveryManager::remove_native_exception_filter()
{
#ifdef _WIN32
	if (s_previous_filter) {
		SetUnhandledExceptionFilter(s_previous_filter);
		s_previous_filter = nullptr;
	}
#endif
}

void CrashRecoveryManager::write_sentinel(bool clean)
{
	if (sentinel_path_.empty()) {
		return;
	}

	auto breadcrumbs = DiagnosticsService::instance().get_breadcrumbs(30);

	std::ostringstream ss;
	ss << "{\n"
	   << "  \"session_id\": \"" << DiagnosticsService::instance().session_id() << "\",\n"
	   << "  \"pid\": " <<
#ifdef _WIN32
		GetCurrentProcessId()
#else
		0
#endif
	   << ",\n"
	   << "  \"version\": \"" << playtape::version() << "\",\n"
	   << "  \"commit\": \"" << playtape::commit_hash() << "\",\n"
	   << "  \"start_time\": \"" << get_current_time_iso() << "\",\n"
	   << "  \"clean_shutdown\": " << (clean ? "true" : "false") << ",\n"
	   << "  \"breadcrumbs\": [\n";

	for (size_t i = 0; i < breadcrumbs.size(); ++i) {
		std::string escaped;
		for (char c : breadcrumbs[i]) {
			if (c == '"') escaped += "\\\"";
			else if (c == '\\') escaped += "\\\\";
			else escaped += c;
		}
		ss << "    \"" << escaped << "\"" << (i + 1 < breadcrumbs.size() ? "," : "") << "\n";
	}
	ss << "  ]\n}\n";

	std::ofstream out(to_path(sentinel_path_), std::ios::trunc | std::ios::binary);
	if (out.is_open()) {
		out << ss.str();
		out.flush();
	}
}

void CrashRecoveryManager::sync_sentinel_breadcrumbs()
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (initialized_.load() && !had_abnormal_shutdown_.load()) {
		write_sentinel(false);
	}
}

void CrashRecoveryManager::shutdown_cleanly()
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (!initialized_.load()) {
		return;
	}

	write_sentinel(true);
	remove_native_exception_filter();
	initialized_.store(false);
}

void CrashRecoveryManager::acknowledge_crash()
{
	had_abnormal_shutdown_.store(false);
	std::string ack_path = to_utf8((to_path(crash_dir_) / "last_acknowledged_crash.txt"));
	std::ofstream ack_out(to_path(ack_path), std::ios::trunc);
	if (ack_out.is_open()) {
		ack_out << last_crash_info_.session_id << "\n" << get_current_time_iso() << "\n";
		ack_out.close();
	}
}

void CrashRecoveryManager::simulate_abnormal_shutdown_for_test(const std::string &reason)
{
	std::lock_guard<std::mutex> lock(mutex_);
	had_abnormal_shutdown_.store(true);
	last_crash_info_.crash_time_iso = get_current_time_iso();
	last_crash_info_.reason = reason;
	last_crash_info_.version = playtape::version();
	last_crash_info_.last_breadcrumbs = DiagnosticsService::instance().get_breadcrumbs(10);
}

} // namespace playtape::core
