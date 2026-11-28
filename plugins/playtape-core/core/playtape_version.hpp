#pragma once

#include <string>

#if __has_include("playtape_gitinfo.h")
#include "playtape_gitinfo.h" // UX-14: generated at build time by cmake/gitinfo.cmake
#endif

namespace playtape {

inline const char *version()
{
#ifdef PLAYTAPE_VERSION_STRING
	return PLAYTAPE_VERSION_STRING; // E-03: from playtape-version.cmake
#else
	return "0.0.0-dev";
#endif
}

inline unsigned build_number()
{
#ifdef PLAYTAPE_BUILD_NUMBER
	return PLAYTAPE_BUILD_NUMBER;
#else
	return 0;
#endif
}

#ifndef PLAYTAPE_GIT_COMMIT
#define PLAYTAPE_GIT_COMMIT "unknown"
#endif

#ifndef PLAYTAPE_GIT_COMMIT_DATE
#define PLAYTAPE_GIT_COMMIT_DATE ""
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

// Date of the commit that was built (YYYY-MM-DD). __DATE__/__TIME__ are useless here: OBS builds
// with /Brepro, which makes them "1".
inline const char *build_date()
{
	return PLAYTAPE_GIT_COMMIT_DATE;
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
