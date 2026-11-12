#pragma once

#include <string>

namespace playtape {

inline const char *version()
{
	return "0.6.0-m3b";
}

#ifndef PLAYTAPE_GIT_COMMIT
#define PLAYTAPE_GIT_COMMIT "e078c087a"
#endif

#ifndef PLAYTAPE_BUILD_CONFIG
#define PLAYTAPE_BUILD_CONFIG "RelWithDebInfo"
#endif

inline const char *commit_hash()
{
	return PLAYTAPE_GIT_COMMIT;
}

inline const char *build_config()
{
	return PLAYTAPE_BUILD_CONFIG;
}

inline const char *build_date()
{
	return __DATE__ " " __TIME__;
}

inline std::string full_version_string()
{
	return std::string("PlayTape v") + version() + " (" + commit_hash() + ", " + build_config() + ")";
}

} // namespace playtape
