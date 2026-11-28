#pragma once

#include <windows.h>
#include <string>
#include <functional>
#include <thread>
#include <atomic>

namespace playtape::platform {

struct ForegroundWindowEvent {
	HWND hwnd = nullptr;
	uint32_t pid = 0;
	uint64_t creation_time = 0;
	std::wstring exe_path;
	std::string exe_name;
	std::string window_title;
	std::string window_class;
	std::string package_family;
};

using ForegroundWindowCallback = std::function<void(const ForegroundWindowEvent &)>;

class GameProcessMonitor {
public:
	GameProcessMonitor();
	~GameProcessMonitor();

	bool start(ForegroundWindowCallback callback);
	void stop();

	bool is_running() const { return is_running_.load(); }

	// Safe Win32 process inspection helpers
	static bool query_process_info(uint32_t pid,
	                              uint64_t &out_creation_time,
	                              std::wstring &out_path,
	                              std::string &out_name,
	                              std::string *out_package_family = nullptr);

	static bool is_process_alive(uint32_t pid, uint64_t expected_creation_time = 0);

private:
	void thread_proc();
	static VOID CALLBACK win_event_proc(HWINEVENTHOOK hWinEventHook,
	                                   DWORD event,
	                                   HWND hwnd,
	                                   LONG idObject,
	                                   LONG idChild,
	                                   DWORD idEventThread,
	                                   DWORD dwmsEventTime);

	void process_window(HWND hwnd);

	std::atomic<bool> is_running_{false};
	std::atomic<DWORD> worker_thread_id_{0};
	std::thread worker_thread_;

	HWINEVENTHOOK hook_ = nullptr;
	ForegroundWindowCallback callback_;
};

} // namespace playtape::platform
