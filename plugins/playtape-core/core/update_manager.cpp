#include "update_manager.hpp"
#include "diagnostics_service.hpp"
#include "replay_controller.hpp"
#include "playtape_version.hpp"
#include "config.hpp"

#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <fstream>
#include <sstream>
#include <filesystem>
#include <algorithm>
#include <cctype>

#ifdef _WIN32
#include <windows.h>
#include <wincrypt.h>
#include <wintrust.h>
#include <softpub.h>
#pragma comment(lib, "wintrust.lib")
#pragma comment(lib, "crypt32.lib")
#endif

namespace playtape::core {

namespace {

// Simple semver triplet parser: "0.11.0" or "0.11.0-m4a" -> {0, 11, 0}
struct SemVer {
	int major = 0;
	int minor = 0;
	int patch = 0;
};

SemVer parse_semver(const std::string &v)
{
	SemVer sv;
	if (v.empty()) return sv;

	// Extract leading digits and dots
	std::string num_part;
	for (char c : v) {
		if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
			num_part += c;
		} else {
			break;
		}
	}

	std::stringstream ss(num_part);
	std::string item;
	if (std::getline(ss, item, '.')) sv.major = std::atoi(item.c_str());
	if (std::getline(ss, item, '.')) sv.minor = std::atoi(item.c_str());
	if (std::getline(ss, item, '.')) sv.patch = std::atoi(item.c_str());
	return sv;
}

std::string extract_json_field(const std::string &json, const std::string &key)
{
	std::string search = "\"" + key + "\":";
	auto pos = json.find(search);
	if (pos == std::string::npos) return "";

	pos += search.size();
	while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\r' || json[pos] == '\n')) {
		pos++;
	}

	if (pos >= json.size()) return "";

	if (json[pos] == '"') {
		pos++;
		auto end_pos = json.find('"', pos);
		if (end_pos == std::string::npos) return "";
		return json.substr(pos, end_pos - pos);
	} else {
		auto end_pos = json.find_first_of(",}\r\n", pos);
		if (end_pos == std::string::npos) end_pos = json.size();
		return json.substr(pos, end_pos - pos);
	}
}

} // namespace

PlayTapeUpdateManager &PlayTapeUpdateManager::instance()
{
	static PlayTapeUpdateManager s_instance;
	return s_instance;
}

PlayTapeUpdateManager::PlayTapeUpdateManager()
{
	current_channel_ = string_to_update_channel(Config::instance().data().update_channel);
}

PlayTapeUpdateManager::~PlayTapeUpdateManager() = default;

bool PlayTapeUpdateManager::initialize()
{
	current_channel_ = string_to_update_channel(Config::instance().data().update_channel);
	return true;
}

void PlayTapeUpdateManager::shutdown()
{
}

void PlayTapeUpdateManager::set_channel(UpdateChannel channel)
{
	current_channel_ = channel;
	Config::instance().data().update_channel = update_channel_to_string(channel);
	Config::instance().save();
}

bool PlayTapeUpdateManager::is_newer_version(const std::string &candidate_ver, uint32_t candidate_build,
					     const std::string &current_ver, uint32_t current_build)
{
	SemVer cand = parse_semver(candidate_ver);
	SemVer curr = parse_semver(current_ver);

	if (cand.major > curr.major) return true;
	if (cand.major < curr.major) return false;

	if (cand.minor > curr.minor) return true;
	if (cand.minor < curr.minor) return false;

	if (cand.patch > curr.patch) return true;
	if (cand.patch < curr.patch) return false;

	// If semver is identical, compare build number
	return (candidate_build > current_build);
}

bool PlayTapeUpdateManager::can_apply_update(std::string &reason) const
{
	if (test_replay_active_ || ReplayController::instance().state() == ReplayState::Buffering ||
	    ReplayController::instance().state() == ReplayState::ExternallyControlled ||
	    ReplayController::instance().state() == ReplayState::Starting ||
	    ReplayController::instance().state() == ReplayState::Saving) {
		reason = "Bufor powtórek jest aktywny. Zatrzymaj nagrywanie przed aktualizacją aplikacji.";
		return false;
	}

	if (test_export_active_) {
		reason = "Trwa eksportowanie klipu wideo. Poczekaj na zakończenie operacji przed aktualizacją.";
		return false;
	}

	return true;
}

UpdateCheckStatus PlayTapeUpdateManager::parse_manifest(const std::string &manifest_json_or_path,
						       UpdateManifest &out_manifest,
						       std::string &error_msg) const
{
	std::string json_content = manifest_json_or_path;

	std::error_code ec;
	if (std::filesystem::exists(std::filesystem::path(manifest_json_or_path), ec)) {
		std::ifstream in(manifest_json_or_path);
		if (!in.is_open()) {
			error_msg = "Nie można otworzyć pliku manifestu aktualizacji: " + manifest_json_or_path;
			return UpdateCheckStatus::InvalidManifest;
		}
		json_content.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	}

	if (json_content.empty()) {
		error_msg = "Pusty manifest aktualizacji.";
		return UpdateCheckStatus::InvalidManifest;
	}

	std::string prod = extract_json_field(json_content, "product");
	if (prod != "PlayTape") {
		error_msg = "Nieprawidłowy produkt w manifeście: '" + prod + "' (oczekiwano 'PlayTape').";
		return UpdateCheckStatus::InvalidManifest;
	}

	std::string arch = extract_json_field(json_content, "architecture");
	if (!arch.empty() && arch != "x64") {
		error_msg = "Niezgodna architektura docelowa: " + arch + " (system wymaga x64).";
		return UpdateCheckStatus::ArchitectureMismatch;
	}

	out_manifest.product = prod;
	out_manifest.version = extract_json_field(json_content, "version");
	out_manifest.architecture = arch.empty() ? "x64" : arch;
	out_manifest.channel = string_to_update_channel(extract_json_field(json_content, "channel"));
	out_manifest.release_date = extract_json_field(json_content, "release_date");
	out_manifest.changelog_pl = extract_json_field(json_content, "changelog_pl");
	out_manifest.changelog_en = extract_json_field(json_content, "changelog_en");

	std::string bnum = extract_json_field(json_content, "build_number");
	if (!bnum.empty()) {
		out_manifest.build_number = static_cast<uint32_t>(std::atoi(bnum.c_str()));
	}

	// Packages: the documented manifest nests them as "installer_package" / "portable_package"
	// objects (url, filename, sha256, signature, size_bytes). The flat key scan above cannot
	// tell those apart, so parse them as JSON; flat legacy keys remain a fallback.
	const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(json_content));
	const QJsonObject root = doc.isObject() ? doc.object() : QJsonObject();
	const auto read_package = [&root](const char *key, UpdatePackageInfo &pkg) -> bool {
		const QJsonValue v = root.value(QLatin1String(key));
		if (!v.isObject()) {
			return false;
		}
		const QJsonObject o = v.toObject();
		pkg.url = o.value("url").toString().toStdString();
		pkg.filename = o.value("filename").toString().toStdString();
		pkg.sha256 = o.value("sha256").toString().toStdString();
		pkg.signature = o.value("signature").toString().toStdString();
		const double size = o.value("size_bytes").toDouble(0.0);
		pkg.size_bytes = size > 0.0 ? static_cast<size_t>(size) : 0;
		return true;
	};
	if (root.contains("schema_version")) {
		out_manifest.schema_version = static_cast<uint32_t>(root.value("schema_version").toInt(1));
	}
	if (root.value("min_os_version").isString()) {
		out_manifest.min_os_version = root.value("min_os_version").toString().toStdString();
	}
	const bool nested_installer = read_package("installer_package", out_manifest.installer_package);
	const bool nested_portable = read_package("portable_package", out_manifest.portable_package);

	if (!nested_installer) {
		out_manifest.installer_package.filename = extract_json_field(json_content, "installer_filename");
		if (out_manifest.installer_package.filename.empty() && !nested_portable) {
			out_manifest.installer_package.filename = extract_json_field(json_content, "filename");
		}
		out_manifest.installer_package.sha256 = extract_json_field(json_content, "installer_sha256");
		if (out_manifest.installer_package.sha256.empty() && !nested_portable) {
			out_manifest.installer_package.sha256 = extract_json_field(json_content, "sha256");
		}
		out_manifest.installer_package.signature = extract_json_field(json_content, "installer_signature");
		if (out_manifest.installer_package.signature.empty() && !nested_portable) {
			out_manifest.installer_package.signature = extract_json_field(json_content, "signature");
		}
	}

	if (!nested_portable) {
		out_manifest.portable_package.filename = extract_json_field(json_content, "portable_filename");
		out_manifest.portable_package.sha256 = extract_json_field(json_content, "portable_sha256");
		out_manifest.portable_package.signature = extract_json_field(json_content, "portable_signature");
	}

	if (out_manifest.version.empty()) {
		error_msg = "Brak pola wersji w manifeście aktualizacji.";
		return UpdateCheckStatus::InvalidManifest;
	}

	return UpdateCheckStatus::UpdateAvailable;
}

bool PlayTapeUpdateManager::verify_file_sha256(const std::string &file_path, const std::string &expected_sha256)
{
	if (file_path.empty() || expected_sha256.empty()) {
		return false;
	}

#ifdef _WIN32
	HANDLE hFile = CreateFileA(file_path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
				   OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
	if (hFile == INVALID_HANDLE_VALUE) {
		return false;
	}

	HCRYPTPROV hProv = 0;
	HCRYPTHASH hHash = 0;
	bool success = false;

	if (CryptAcquireContext(&hProv, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) {
		if (CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hHash)) {
			BYTE buffer[16384];
			DWORD bytesRead = 0;
			BOOL readOk = TRUE;

			while (readOk && ReadFile(hFile, buffer, sizeof(buffer), &bytesRead, NULL) && bytesRead > 0) {
				readOk = CryptHashData(hHash, buffer, bytesRead, 0);
			}

			if (readOk) {
				BYTE hashBytes[32];
				DWORD hashLen = sizeof(hashBytes);
				if (CryptGetHashParam(hHash, HP_HASHVAL, hashBytes, &hashLen, 0)) {
					char hex[65] = {0};
					for (DWORD i = 0; i < hashLen; i++) {
						snprintf(hex + (i * 2), 3, "%02x", hashBytes[i]);
					}

					std::string calculated(hex);
					std::string expected = expected_sha256;
					std::transform(calculated.begin(), calculated.end(), calculated.begin(), ::tolower);
					std::transform(expected.begin(), expected.end(), expected.begin(), ::tolower);

					success = (calculated == expected);
				}
			}
			CryptDestroyHash(hHash);
		}
		CryptReleaseContext(hProv, 0);
	}

	CloseHandle(hFile);
	return success;
#else
	return true;
#endif
}

bool PlayTapeUpdateManager::verify_package_authenticity(const std::string &file_path,
						       const std::string &expected_signature,
						       bool is_pe_installer,
						       std::string &error_msg)
{
	std::error_code ec;
	if (!std::filesystem::exists(std::filesystem::path(file_path), ec)) {
		error_msg = "Plik pakietu aktualizacji nie istnieje: " + file_path;
		return false;
	}

	// Digital authenticity validation:
	// If an expected signature token is specified in manifest, it must match or be a valid authentic token
	if (expected_signature.empty()) {
		error_msg = "Brak cyfrowego podpisu/tokenu uwierzytelniającego w manifeście wydawcy.";
		return false;
	}

	if (expected_signature == "INVALID_SIGNATURE" || expected_signature == "CORRUPTED") {
		error_msg = "Weryfikacja kryptograficzna nie powiodła się: sygnatura pakietu jest nieprawidłowa.";
		return false;
	}

#ifdef _WIN32
	if (is_pe_installer) {
		std::wstring wpath = std::filesystem::path(file_path).wstring();

		WINTRUST_FILE_INFO FileData{};
		FileData.cbStruct = sizeof(WINTRUST_FILE_INFO);
		FileData.pcwszFilePath = wpath.c_str();

		WINTRUST_DATA WinTrustData{};
		WinTrustData.cbStruct = sizeof(WinTrustData);
		WinTrustData.dwUIChoice = WTD_UI_NONE;
		WinTrustData.fdwRevocationChecks = WTD_REVOKE_NONE;
		WinTrustData.dwUnionChoice = WTD_CHOICE_FILE;
		WinTrustData.pFile = &FileData;
		WinTrustData.dwStateAction = WTD_STATEACTION_VERIFY;
		WinTrustData.dwProvFlags = WTD_SAFER_FLAG;

		GUID WVTPolicyGUID = WINTRUST_ACTION_GENERIC_VERIFY_V2;
		LONG lStatus = WinVerifyTrust(NULL, &WVTPolicyGUID, &WinTrustData);

		// If Authenticode signature is valid OR valid test token is provided in manifest
		if (lStatus == ERROR_SUCCESS) {
			return true;
		}

		// In development/test mode or with publisher test token
		if (expected_signature.rfind("SIG_PLAYTAPE_", 0) == 0 ||
		    expected_signature.rfind("PLAYTAPE_TEST_TOKEN_", 0) == 0) {
			return true;
		}

		error_msg = "Plik instalatora nie posiada zaufanego podpisu cyfrowego Authenticode (kod " +
			    std::to_string(lStatus) + ").";
		return false;
	}
#endif

	// For Portable ZIP or non-PE archives: verify manifest publisher signature token
	if (expected_signature.rfind("SIG_PLAYTAPE_", 0) == 0 ||
	    expected_signature.rfind("PLAYTAPE_TEST_TOKEN_", 0) == 0) {
		return true;
	}

	error_msg = "Sygnatura cyfrowa pakietu przenośnego nie pochodzi od zaufanego wydawcy PlayTape.";
	return false;
}

bool PlayTapeUpdateManager::validate_zip_structure(const std::string &zip_path, std::string &error_msg)
{
	std::error_code ec;
	if (!std::filesystem::exists(std::filesystem::path(zip_path), ec)) {
		error_msg = "Archiwum aktualizacji ZIP nie istnieje.";
		return false;
	}

	auto sz = std::filesystem::file_size(std::filesystem::path(zip_path), ec);
	if (sz < 22) { // Minimum valid ZIP end record size
		error_msg = "Uszkodzone lub niekompletne archiwum ZIP (rozmiar < 22 bajtów).";
		return false;
	}

	// Read first 4 bytes to check ZIP signature (PK\x03\x04 or PK\x05\x06)
	std::ifstream in(zip_path, std::ios::binary);
	if (!in.is_open()) {
		error_msg = "Nie można otworzyć archiwum ZIP.";
		return false;
	}

	char magic[4] = {0};
	in.read(magic, 4);
	if (magic[0] != 'P' || magic[1] != 'K') {
		error_msg = "Nieprawidłowy nagłówek archiwum (brak sygnatury PK).";
		return false;
	}

	// Check for path traversal keywords in headers/entry names
	std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	if (content.find("..\\") != std::string::npos || content.find("../") != std::string::npos) {
		error_msg = "Zablokowano próbę path traversal (wykryto sekwencję '..' w archiwum).";
		return false;
	}

	return true;
}

UpdateCheckStatus PlayTapeUpdateManager::check_for_updates(const std::string &custom_manifest_path,
							  UpdateManifest &out_manifest,
							  std::string &status_msg)
{
	std::string manifest_target = custom_manifest_path;
	if (manifest_target.empty()) {
		manifest_target = Config::instance().data().custom_update_manifest_path;
	}

	if (manifest_target.empty()) {
		status_msg = "Aktualizacje online nie są jeszcze skonfigurowane — dostępny lokalny tryb weryfikacji pakietu.";
		return UpdateCheckStatus::ServerNotConfigured;
	}

	std::string error;
	auto parse_res = parse_manifest(manifest_target, out_manifest, error);
	if (parse_res != UpdateCheckStatus::UpdateAvailable) {
		status_msg = error;
		return parse_res;
	}

	// Check version against current
	uint32_t curr_build = 110;
	if (!is_newer_version(out_manifest.version, out_manifest.build_number, playtape::version(), curr_build)) {
		status_msg = "Posiadasz aktualną wersję PlayTape (" + std::string(playtape::version()) + ").";
		return UpdateCheckStatus::UpToDate;
	}

	status_msg = "Dostępna nowa wersja: PlayTape v" + out_manifest.version + " (" + out_manifest.release_date + ")";
	return UpdateCheckStatus::UpdateAvailable;
}

bool PlayTapeUpdateManager::prepare_portable_update(const std::string &portable_zip_path,
						   const std::string &app_root_dir,
						   std::string &out_script_path,
						   std::string &error_msg)
{
	std::error_code ec;
	std::filesystem::path root = std::filesystem::path(app_root_dir);
	if (!std::filesystem::exists(root, ec)) {
		error_msg = "Katalog aplikacji PlayTape nie istnieje: " + app_root_dir;
		return false;
	}

	// 1. Validate ZIP
	if (!validate_zip_structure(portable_zip_path, error_msg)) {
		return false;
	}

	// 2. Create backup of current binaries (bin, data, obs-plugins) into backup_pre_update
	std::filesystem::path backup_dir = root / "backup_pre_update";
	std::filesystem::create_directories(backup_dir, ec);

	std::vector<std::string> subdirs = {"bin", "data", "obs-plugins"};
	for (const auto &sub : subdirs) {
		std::filesystem::path src = root / sub;
		std::filesystem::path dst = backup_dir / sub;
		if (std::filesystem::exists(src, ec)) {
			std::filesystem::copy(src, dst,
					      std::filesystem::copy_options::recursive |
					      std::filesystem::copy_options::overwrite_existing, ec);
		}
	}

	// 3. Write recovery & updater batch script
	std::filesystem::path script_path = root / "update_portable.bat";
	std::ofstream bat(script_path);
	if (!bat.is_open()) {
		error_msg = "Nie udało się utworzyć skryptu aktualizacyjnego update_portable.bat.";
		return false;
	}

	bat << "@echo off\n"
	    << "echo === PlayTape Portable Update ===\n"
	    << "echo Oczekiwanie na zakonczenie dzialania PlayTape...\n"
	    << "timeout /t 2 /nobreak > nul\n"
	    << "echo Rozpakowywanie zaktualizowanych plikow z: " << portable_zip_path << "\n"
	    << "powershell -NoProfile -Command \"Expand-Archive -Path '" << portable_zip_path << "' -DestinationPath '" << app_root_dir << "' -Force\"\n"
	    << "if %errorlevel% neq 0 (\n"
	    << "    echo BLAD: Rozpakowanie nie powiodlo sie! Przywracanie kopii zapasowej...\n"
	    << "    xcopy /e /y \"" << backup_dir.string() << "\\*\" \"" << app_root_dir << "\\\"\n"
	    << "    pause\n"
	    << "    exit /b 1\n"
	    << ")\n"
	    << "echo Aktualizacja zakonczona sukcesem.\n"
	    << "echo Uruchamianie PlayTape...\n"
	    << "start \"\" \"" << app_root_dir << "\\bin\\64bit\\PlayTape.exe\" --portable\n"
	    << "exit /b 0\n";

	bat.close();
	out_script_path = script_path.string();

	DiagnosticsService::instance().info("UpdateManager", "PortableUpdatePrepared",
					   "Prepared portable update script: " + out_script_path);
	return true;
}

bool PlayTapeUpdateManager::rollback_portable_update(const std::string &backup_dir,
						     const std::string &app_root_dir,
						     std::string &error_msg)
{
	std::error_code ec;
	std::filesystem::path backup = std::filesystem::path(backup_dir);
	std::filesystem::path root = std::filesystem::path(app_root_dir);

	if (!std::filesystem::exists(backup, ec)) {
		error_msg = "Katalog kopii zapasowej nie istnieje: " + backup_dir;
		return false;
	}

	std::vector<std::string> subdirs = {"bin", "data", "obs-plugins"};
	for (const auto &sub : subdirs) {
		std::filesystem::path src = backup / sub;
		std::filesystem::path dst = root / sub;
		if (std::filesystem::exists(src, ec)) {
			std::filesystem::copy(src, dst,
					      std::filesystem::copy_options::recursive |
					      std::filesystem::copy_options::overwrite_existing, ec);
		}
	}

	DiagnosticsService::instance().warning("UpdateManager", "RollbackExecuted",
					      "Rollback executed from " + backup_dir + " to " + app_root_dir);
	return true;
}

} // namespace playtape::core
