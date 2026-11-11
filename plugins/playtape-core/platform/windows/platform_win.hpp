#pragma once

#include <string>

namespace playtape::platform {

struct SystemInfo {
	std::string os_name;
	std::string build_number;
	std::string architecture;
	bool is_windows_11_or_greater = false;
};

class PlatformWin {
public:
	static SystemInfo get_system_info();
};

} // namespace playtape::platform
