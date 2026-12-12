// ClipIndexManager: Windows Recycle Bin access (UX-07b). PlayTape never deletes permanently.
#include "clip_index_manager.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#pragma comment(lib, "Shell32.lib")
#endif

namespace playtape::core {

namespace {

#if defined(_WIN32)
// "{GUID}" of the volume holding `wpath`; empty when Windows does not know it.
std::wstring volume_guid_for_path(const std::wstring &wpath)
{
	wchar_t mount[MAX_PATH] = {0};
	wchar_t volume[64] = {0};
	if (!GetVolumePathNameW(wpath.c_str(), mount, MAX_PATH)) return {};
	if (!GetVolumeNameForVolumeMountPointW(mount, volume, 64)) return {};
	const std::wstring vol(volume); // mount-point name with the volume GUID in braces
	const auto b = vol.find(L'{');
	const auto e = vol.find(L'}');
	if (b == std::wstring::npos || e == std::wstring::npos) return {};
	return e < b ? std::wstring() : vol.substr(b, e - b + 1);
}

bool read_bin_dword(const std::wstring &key, const wchar_t *name, DWORD &value)
{
	DWORD size = sizeof(DWORD);
	return RegGetValueW(HKEY_CURRENT_USER, key.c_str(), name, RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS;
}
#endif

} // namespace

bool ClipIndexManager::move_to_recycle_bin(const std::string &file_path)
{
	QString qpath = QString::fromStdString(file_path);
	if (!QFile::exists(qpath)) {
		return true;
	}

	// Try Qt built-in moveToTrash first
	if (QFile::moveToTrash(qpath)) {
		return true;
	}

#if defined(_WIN32)
	// The shell call below deletes for good what the bin cannot hold, without asking.
	if (!recycle_bin_accepts(file_path, static_cast<uint64_t>(QFileInfo(qpath).size()))) {
		return false;
	}

	QString native_path = QDir::toNativeSeparators(qpath);
	std::wstring wpath = native_path.toStdWString();
	wpath.push_back(L'\0'); // Double null-terminated string required for SHFILEOPSTRUCTW

	SHFILEOPSTRUCTW op = {0};
	op.wFunc = FO_DELETE;
	op.pFrom = wpath.c_str();
	op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;

	int res = SHFileOperationW(&op);
	return (res == 0 && !op.fAnyOperationsAborted);
#else
	return QFile::remove(qpath);
#endif
}

bool ClipIndexManager::recycle_bin_accepts(const std::string &file_path, uint64_t size_bytes)
{
#if defined(_WIN32)
	const std::wstring wpath = QDir::toNativeSeparators(QString::fromStdString(file_path)).toStdWString();
	const std::wstring guid = volume_guid_for_path(wpath);
	if (guid.empty()) {
		return false;
	}
	const std::wstring key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\BitBucket\\Volume\\" + guid;
	DWORD nuke = 0;
	if (read_bin_dword(key, L"NukeOnDelete", nuke) && nuke != 0) {
		return false;
	}
	DWORD capacity_mb = 0;
	if (!read_bin_dword(key, L"MaxCapacity", capacity_mb)) {
		return false; // no Recycle Bin on this volume (e.g. a USB stick)
	}
	return size_bytes / (1024ULL * 1024ULL) < capacity_mb;
#else
	(void)file_path;
	(void)size_bytes;
	return false;
#endif
}

} // namespace playtape::core
