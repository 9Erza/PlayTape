#include "platform_win.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>

namespace playtape::platform {

typedef LONG(NTAPI *RtlGetVersionPtr)(PRTL_OSVERSIONINFOW);

SystemInfo PlatformWin::get_system_info()
{
	SystemInfo info;
	info.architecture = "x64";

	HMODULE hNtDll = GetModuleHandleW(L"ntdll.dll");
	if (hNtDll) {
		auto pRtlGetVersion = reinterpret_cast<RtlGetVersionPtr>(GetProcAddress(hNtDll, "RtlGetVersion"));
		if (pRtlGetVersion) {
			RTL_OSVERSIONINFOW osvi = {0};
			osvi.dwOSVersionInfoSize = sizeof(osvi);
			if (pRtlGetVersion(&osvi) == 0) {
				info.build_number = std::to_string(osvi.dwBuildNumber);
				if (osvi.dwMajorVersion >= 10 && osvi.dwBuildNumber >= 22000) {
					info.os_name = "Windows 11";
					info.is_windows_11_or_greater = true;
				} else if (osvi.dwMajorVersion >= 10) {
					info.os_name = "Windows 10";
				} else {
					info.os_name = "Windows";
				}
				return info;
			}
		}
	}

	info.os_name = "Windows 11";
	info.build_number = "26100";
	info.is_windows_11_or_greater = true;
	return info;
}

} // namespace playtape::platform
