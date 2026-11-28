#include "game_process_monitor.hpp"
#include "../../core/path_utils.hpp"
#include "core/logger.hpp"

#include <util/windows/window-helpers.h>
#include <appmodel.h>
#include <filesystem>
#include <algorithm>

using playtape::core::to_path;
using playtape::core::to_utf8;

namespace fs = std::filesystem;

namespace playtape::platform {

namespace {

GameProcessMonitor *s_active_monitor = nullptr;

} // namespace

GameProcessMonitor::GameProcessMonitor()
{
}

GameProcessMonitor::~GameProcessMonitor()
{
	stop();
}

bool GameProcessMonitor::query_process_info(uint32_t pid,
                                            uint64_t &out_creation_time,
                                            std::wstring &out_path,
                                            std::string &out_name,
                                            std::string *out_package_family)
{
	if (pid == 0 || pid == 4) {
		return false;
	}

	HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
	if (!process) {
		return false;
	}

	FILETIME ft_create, ft_exit, ft_kernel, ft_user;
	if (GetProcessTimes(process, &ft_create, &ft_exit, &ft_kernel, &ft_user)) {
		out_creation_time = (static_cast<uint64_t>(ft_create.dwHighDateTime) << 32) | ft_create.dwLowDateTime;
	} else {
		out_creation_time = 0;
	}

	wchar_t path_buffer[MAX_PATH * 2] = {0};
	DWORD path_len = sizeof(path_buffer) / sizeof(path_buffer[0]);
	if (QueryFullProcessImageNameW(process, 0, path_buffer, &path_len) && path_len > 0) {
		out_path = std::wstring(path_buffer, path_len);
		try {
			fs::path p(out_path);
			out_name = to_utf8(p.filename());
		} catch (...) {
			size_t last_slash = out_path.find_last_of(L"\\/");
			if (last_slash != std::wstring::npos) {
				std::wstring fname = out_path.substr(last_slash + 1);
				out_name.clear();
				for (wchar_t wc : fname) {
					out_name.push_back(static_cast<char>(wc));
				}
			} else {
				out_name.clear();
			}
		}
	} else {
		CloseHandle(process);
		return false;
	}

	if (out_package_family) {
		wchar_t family[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1] = {};
		UINT32 length = PACKAGE_FAMILY_NAME_MAX_LENGTH + 1;
		out_package_family->clear();
		if (GetPackageFamilyName(process, &length, family) == ERROR_SUCCESS) {
			*out_package_family = to_utf8(fs::path(family));
		}
	}
	CloseHandle(process);
	return !out_path.empty();
}

bool GameProcessMonitor::is_process_alive(uint32_t pid, uint64_t expected_creation_time)
{
	if (pid == 0 || pid == 4) {
		return false;
	}

	HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
	if (!process) {
		return false;
	}

	DWORD exit_code = 0;
	if (GetExitCodeProcess(process, &exit_code) && exit_code != STILL_ACTIVE) {
		CloseHandle(process);
		return false;
	}

	if (WaitForSingleObject(process, 0) == WAIT_OBJECT_0) {
		CloseHandle(process);
		return false;
	}

	if (expected_creation_time != 0) {
		FILETIME ft_create, ft_exit, ft_kernel, ft_user;
		if (GetProcessTimes(process, &ft_create, &ft_exit, &ft_kernel, &ft_user)) {
			uint64_t actual_creation = (static_cast<uint64_t>(ft_create.dwHighDateTime) << 32) | ft_create.dwLowDateTime;
			if (actual_creation != expected_creation_time) {
				// Process was terminated and PID was reused by OS
				CloseHandle(process);
				return false;
			}
		}
	}

	CloseHandle(process);
	return true;
}

bool GameProcessMonitor::start(ForegroundWindowCallback callback)
{
	if (is_running_.load()) {
		Logger::warning("GameProcessMonitor already running.");
		return true;
	}

	callback_ = std::move(callback);
	s_active_monitor = this;
	is_running_.store(true);

	worker_thread_ = std::thread(&GameProcessMonitor::thread_proc, this);

	Logger::info("GameProcessMonitor started with dedicated WinEvent foreground hook.");
	return true;
}

void GameProcessMonitor::stop()
{
	if (!is_running_.load()) {
		return;
	}

	Logger::info("Stopping GameProcessMonitor...");
	is_running_.store(false);

	DWORD tid = worker_thread_id_.load();
	if (tid != 0) {
		PostThreadMessageW(tid, WM_QUIT, 0, 0);
	}

	if (worker_thread_.joinable()) {
		worker_thread_.join();
	}

	s_active_monitor = nullptr;
	Logger::info("GameProcessMonitor stopped cleanly.");
}

void GameProcessMonitor::thread_proc()
{
	worker_thread_id_.store(GetCurrentThreadId());

	// Register foreground event hook on this dedicated thread's message loop
	hook_ = SetWinEventHook(
		EVENT_SYSTEM_FOREGROUND,
		EVENT_SYSTEM_FOREGROUND,
		NULL,
		win_event_proc,
		0,
		0,
		WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS
	);

	if (!hook_) {
		Logger::error("Failed to install SetWinEventHook for foreground detection.");
		is_running_.store(false);
		return;
	}

	// Immediately inspect whatever window is currently active at startup
	HWND current_fg = GetForegroundWindow();
	if (current_fg) {
		process_window(current_fg);
	}

	// Dedicated Win32 message pump
	MSG msg;
	while (GetMessageW(&msg, NULL, 0, 0) > 0) {
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}

	if (hook_) {
		UnhookWinEvent(hook_);
		hook_ = nullptr;
	}

	worker_thread_id_.store(0);
}

VOID CALLBACK GameProcessMonitor::win_event_proc(HWINEVENTHOOK /*hWinEventHook*/,
                                                 DWORD event,
                                                 HWND hwnd,
                                                 LONG idObject,
                                                 LONG idChild,
                                                 DWORD /*idEventThread*/,
                                                 DWORD /*dwmsEventTime*/)
{
	if (event != EVENT_SYSTEM_FOREGROUND || idObject != OBJID_WINDOW || idChild != CHILDID_SELF) {
		return;
	}

	if (!s_active_monitor || !hwnd || !IsWindow(hwnd)) {
		return;
	}

	s_active_monitor->process_window(hwnd);
}

void GameProcessMonitor::process_window(HWND hwnd)
{
	if (!hwnd || !IsWindow(hwnd)) {
		return;
	}

	// Resolve actual child window if this is a UWP / ApplicationFrameHost window
	if (ms_is_uwp_window(hwnd)) {
		HWND actual = ms_get_uwp_actual_window(hwnd);
		if (actual && IsWindow(actual)) {
			hwnd = actual;
		}
	}

	DWORD pid = 0;
	GetWindowThreadProcessId(hwnd, &pid);
	if (pid == 0 || pid == 4 || pid == GetCurrentProcessId()) {
		return;
	}

	uint64_t creation_time = 0;
	std::wstring exe_path;
	std::string exe_name;
	std::string package_family;

	if (!query_process_info(pid, creation_time, exe_path, exe_name, &package_family)) {
		return;
	}

	wchar_t title_buf[512] = {0};
	GetWindowTextW(hwnd, title_buf, sizeof(title_buf) / sizeof(title_buf[0]));

	std::string window_title;
	int title_len = WideCharToMultiByte(CP_UTF8, 0, title_buf, -1, nullptr, 0, nullptr, nullptr);
	if (title_len > 1) {
		window_title.resize(title_len - 1);
		WideCharToMultiByte(CP_UTF8, 0, title_buf, -1, window_title.data(), title_len, nullptr, nullptr);
	}

	wchar_t class_buf[256] = {0};
	GetClassNameW(hwnd, class_buf, sizeof(class_buf) / sizeof(class_buf[0]));
	std::string window_class;
	int class_len = WideCharToMultiByte(CP_UTF8, 0, class_buf, -1, nullptr, 0, nullptr, nullptr);
	if (class_len > 1) {
		window_class.resize(class_len - 1);
		WideCharToMultiByte(CP_UTF8, 0, class_buf, -1, window_class.data(), class_len, nullptr, nullptr);
	}

	ForegroundWindowEvent evt;
	evt.hwnd = hwnd;
	evt.pid = pid;
	evt.creation_time = creation_time;
	evt.exe_path = std::move(exe_path);
	evt.exe_name = std::move(exe_name);
	evt.window_title = std::move(window_title);
	evt.window_class = std::move(window_class);
	evt.package_family = std::move(package_family);

	if (callback_) {
		callback_(evt);
	}
}

} // namespace playtape::platform
