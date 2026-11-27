#include "autostart_manager.hpp"
#include "../../core/path_utils.hpp"
#include "../../core/logger.hpp"
#include <filesystem>
#include <algorithm>

using playtape::core::to_path;
using playtape::core::to_utf8;

namespace playtape::platform {

namespace {
constexpr const wchar_t *DEFAULT_RUN_KEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr const wchar_t *APP_VALUE_NAME = L"PlayTape";
}

AutostartManager &AutostartManager::instance()
{
	static AutostartManager s_instance;
	return s_instance;
}

AutostartManager::AutostartManager()
{
}

bool AutostartManager::is_supported() const
{
	return true;
}

std::wstring AutostartManager::registry_key() const
{
	if (!custom_registry_key_.empty()) {
		return custom_registry_key_;
	}
	return DEFAULT_RUN_KEY;
}

void AutostartManager::set_test_registry_key(const std::wstring &key_path)
{
	custom_registry_key_ = key_path;
}

void AutostartManager::reset_test_registry_key()
{
	custom_registry_key_.clear();
}

std::wstring AutostartManager::target_executable_path() const
{
	wchar_t path[MAX_PATH] = {0};
	GetModuleFileNameW(nullptr, path, MAX_PATH);

	std::filesystem::path fs_path(path);
	std::wstring dir = fs_path.parent_path().wstring();
	std::wstring playtape_exe = dir + L"\\PlayTape.exe";

	if (std::filesystem::exists(playtape_exe)) {
		return playtape_exe;
	}

	std::wstring obs_exe = dir + L"\\obs64.exe";
	if (std::filesystem::exists(obs_exe)) {
		return obs_exe;
	}

	return fs_path.wstring();
}

bool AutostartManager::is_dev_build() const
{
	std::wstring path = target_executable_path();
	std::wstring lower = path;
	std::transform(lower.begin(), lower.end(), lower.begin(), ::towlower);

	return (lower.find(L"build_x64") != std::wstring::npos ||
	        lower.find(L"rundir") != std::wstring::npos ||
	        lower.find(L"target") != std::wstring::npos ||
	        lower.find(L"\\out\\") != std::wstring::npos ||
	        lower.find(L"/out/") != std::wstring::npos ||
	        lower.find(L"temp") != std::wstring::npos ||
	        lower.find(L"debug") != std::wstring::npos ||
	        lower.find(L"relwithdebinfo") != std::wstring::npos);
}

std::wstring AutostartManager::build_command_line(bool start_minimized) const
{
	std::wstring path = target_executable_path();
	std::wstring cmd = L"\"" + path + L"\"";
	if (is_dev_build()) {
		cmd += L" --portable";
	}
	if (start_minimized) {
		cmd += L" --minimize-to-tray";
	}
	return cmd;
}

bool AutostartManager::is_enabled() const
{
	HKEY hKey = nullptr;
	std::wstring key = registry_key();

	LSTATUS status = RegOpenKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, KEY_READ, &hKey);
	if (status != ERROR_SUCCESS) {
		return false;
	}

	DWORD type = 0;
	DWORD size = 0;
	status = RegQueryValueExW(hKey, APP_VALUE_NAME, nullptr, &type, nullptr, &size);
	RegCloseKey(hKey);

	return (status == ERROR_SUCCESS && type == REG_SZ && size > sizeof(wchar_t));
}

bool AutostartManager::set_enabled(bool enabled, bool start_minimized)
{
	HKEY hKey = nullptr;
	std::wstring key = registry_key();

	if (enabled) {
		// Verify file existence
		std::wstring exe_path = target_executable_path();
		if (!std::filesystem::exists(exe_path)) {
			Logger::error("AutostartManager: Target executable does not exist: " +
			              to_utf8(to_path(exe_path)));
			return false;
		}

		DWORD disposition = 0;
		LSTATUS status = RegCreateKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, nullptr,
		                                 REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr,
		                                 &hKey, &disposition);
		if (status != ERROR_SUCCESS) {
			Logger::error("AutostartManager: Failed to open/create registry key for writing. Error code: " +
			              std::to_string(status));
			return false;
		}

		std::wstring cmd = build_command_line(start_minimized);
		DWORD bytes = static_cast<DWORD>((cmd.length() + 1) * sizeof(wchar_t));

		status = RegSetValueExW(hKey, APP_VALUE_NAME, 0, REG_SZ,
		                        reinterpret_cast<const BYTE *>(cmd.c_str()), bytes);
		RegCloseKey(hKey);

		if (status != ERROR_SUCCESS) {
			Logger::error("AutostartManager: Failed to set autostart registry value. Error code: " +
			              std::to_string(status));
			return false;
		}

		Logger::info("AutostartManager: Successfully registered autostart command: " +
		             to_utf8(to_path(cmd)));
		return true;
	} else {
		LSTATUS status = RegOpenKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, KEY_WRITE, &hKey);
		if (status != ERROR_SUCCESS) {
			// If key doesn't exist, it's already disabled
			return true;
		}

		status = RegDeleteValueW(hKey, APP_VALUE_NAME);
		RegCloseKey(hKey);

		if (status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND) {
			Logger::info("AutostartManager: Successfully removed autostart registry entry.");
			return true;
		}

		Logger::error("AutostartManager: Failed to delete autostart registry value. Error code: " +
		              std::to_string(status));
		return false;
	}
}

} // namespace playtape::platform
