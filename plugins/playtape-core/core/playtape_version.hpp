#pragma once

#include <string>

namespace playtape {

inline const char *version()
{
#ifdef PLAYTAPE_VERSION_STRING
	return PLAYTAPE_VERSION_STRING;
#else
	return "0.14.2-m4f2";
#endif
}

#ifndef PLAYTAPE_GIT_COMMIT
#define PLAYTAPE_GIT_COMMIT "84fa9c3de"
#endif

#ifndef PLAYTAPE_GIT_DIRTY_STR
#define PLAYTAPE_GIT_DIRTY_STR ""
#endif

#ifndef PLAYTAPE_BUILD_CONFIG
#define PLAYTAPE_BUILD_CONFIG "RelWithDebInfo"
#endif

inline const char *commit_hash()
{
	return PLAYTAPE_GIT_COMMIT;
}

inline const char *dirty_suffix()
{
	return PLAYTAPE_GIT_DIRTY_STR;
}

inline bool is_dirty()
{
	return std::string(PLAYTAPE_GIT_DIRTY_STR).find("dirty") != std::string::npos;
}

inline const char *build_config()
{
	return PLAYTAPE_BUILD_CONFIG;
}

inline const char *build_date()
{
	return __DATE__ " " __TIME__;
}

inline const char *obs_base_version()
{
	return "OBS Studio 33.0.1 (Qt 6.11.1, libobs 33.0.1)";
}

inline const char *license_info()
{
	return "GNU General Public License v2.0 or later (GPL-2.0+)";
}

inline std::string full_version_string()
{
	return std::string("PlayTape v") + version() + " (" + commit_hash() + dirty_suffix() + ", " + build_config() + ")";
}

} // namespace playtape
