#include "app_paths.hpp"
#include "playtape/logic/data_dir.hpp"

#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#endif

namespace playtape::core {

namespace {

#ifdef _WIN32
// The Win32 command line, not Qt's: diagnostics start before anything else is set up.
std::vector<std::wstring> launch_args()
{
	int count = 0;
	wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &count);
	if (!argv) {
		return {};
	}
	std::vector<std::wstring> args(argv, argv + count);
	LocalFree(argv);
	return args;
}

// The exe lives in <root>/bin/64bit.
std::filesystem::path install_root()
{
	wchar_t exe_path[MAX_PATH] = {0};
	GetModuleFileNameW(NULL, exe_path, MAX_PATH);
	return std::filesystem::path(exe_path).parent_path().parent_path().parent_path();
}

std::filesystem::path roaming_appdata()
{
	wchar_t appdata[MAX_PATH] = {0};
	if (FAILED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appdata))) {
		return {};
	}
	return std::filesystem::path(appdata);
}
#endif

} // namespace

bool portable_launch()
{
#ifdef _WIN32
	return logic::is_portable_launch(launch_args(), install_root());
#else
	return false;
#endif
}

std::filesystem::path app_data_dir()
{
#ifdef _WIN32
	return logic::data_dir(launch_args(), install_root(), roaming_appdata());
#else
	return std::filesystem::path("./config/PlayTape");
#endif
}

} // namespace playtape::core
