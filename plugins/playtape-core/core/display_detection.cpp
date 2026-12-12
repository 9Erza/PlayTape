// QA-17a: connected monitors (RecordingProfileService).

#include "recording_profile.hpp"
#include "core_text.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace playtape::core {

namespace {

#ifdef _WIN32
std::string utf8_device_name(const wchar_t *device)
{
	char name[128] = {0};
	WideCharToMultiByte(CP_UTF8, 0, device, -1, name, sizeof(name) - 1, nullptr, nullptr);
	return name;
}

uint32_t current_refresh_rate(const wchar_t *device)
{
	DEVMODEW mode;
	mode.dmSize = sizeof(mode);
	if (!EnumDisplaySettingsW(device, ENUM_CURRENT_SETTINGS, &mode) || mode.dmDisplayFrequency == 0) {
		return 60;
	}
	return mode.dmDisplayFrequency;
}

std::string display_label(const DisplayInfo &display)
{
	const std::string role = display.is_primary ? core_text("PlayTape.Display.Primary", "Główny")
						    : core_text("PlayTape.Display.Secondary", "Dodatkowy");
	return "Monitor " + std::to_string(display.id + 1) + " — " + std::to_string(display.width) + "x" +
	       std::to_string(display.height) + " · " + std::to_string(display.refresh_rate) + " Hz · " + role;
}

BOOL CALLBACK add_monitor(HMONITOR monitor, HDC, LPRECT, LPARAM data)
{
	auto &displays = *reinterpret_cast<std::vector<DisplayInfo> *>(data);
	MONITORINFOEXW info;
	info.cbSize = sizeof(info);
	if (!GetMonitorInfoW(monitor, &info)) {
		return TRUE;
	}
	DisplayInfo display;
	display.id = static_cast<int>(displays.size());
	display.width = static_cast<uint32_t>(info.rcMonitor.right - info.rcMonitor.left);
	display.height = static_cast<uint32_t>(info.rcMonitor.bottom - info.rcMonitor.top);
	display.is_primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;
	display.refresh_rate = current_refresh_rate(info.szDevice);
	display.device_id = utf8_device_name(info.szDevice);
	display.name = display_label(display);
	displays.push_back(display);
	return TRUE;
}
#endif

// Headless environments (tests, services) report no monitor.
DisplayInfo fallback_display()
{
	DisplayInfo display;
	display.device_id = "\\\\.\\DISPLAY1";
	display.name = core_text("PlayTape.Display.FallbackPrimary", "Monitor 1 — 1920x1080 · 60 Hz · Główny");
	display.is_primary = true;
	return display;
}

} // namespace

std::vector<DisplayInfo> RecordingProfileService::detect_displays()
{
	std::vector<DisplayInfo> displays;
#ifdef _WIN32
	EnumDisplayMonitors(nullptr, nullptr, add_monitor, reinterpret_cast<LPARAM>(&displays));
#endif
	if (displays.empty()) {
		displays.push_back(fallback_display());
	}
	return displays;
}

DisplayInfo RecordingProfileService::get_primary_display()
{
	const auto displays = detect_displays();
	for (const auto &display : displays) {
		if (display.is_primary) {
			return display;
		}
	}
	return displays.front();
}

} // namespace playtape::core
