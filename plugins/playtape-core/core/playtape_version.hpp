#pragma once

#include <string>

namespace playtape {

inline const char *version()
{
	return "0.8.0-m3d";
}

#ifndef PLAYTAPE_GIT_COMMIT
#define PLAYTAPE_GIT_COMMIT "61c6f8c2b"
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
