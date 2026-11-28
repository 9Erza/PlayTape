#include "update_manager.hpp"
#include "core_text.hpp"
#include "path_utils.hpp"
#include "diagnostics_service.hpp"
#include "replay_controller.hpp"
#include "playtape_version.hpp"
#include "config.hpp"
#include "playtape/logic/version_compare.hpp"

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
#pragma comment(lib, "crypt32.lib")
#endif

namespace playtape::core {

namespace {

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
	return logic::is_newer_version(candidate_ver, candidate_build, current_ver, current_build); // T-02
}

bool PlayTapeUpdateManager::can_apply_update(std::string &reason) const
{
	if (test_replay_active_ || ReplayController::instance().state() == ReplayState::Buffering ||
	    ReplayController::instance().state() == ReplayState::ExternallyControlled ||
	    ReplayController::instance().state() == ReplayState::Starting ||
	    ReplayController::instance().state() == ReplayState::Saving) {
		reason = core_text("PlayTape.Update.BlockedReplay", "Bufor powtórek jest aktywny. Zatrzymaj nagrywanie przed aktualizacją aplikacji.");
		return false;
	}

	if (test_export_active_) {
		reason = core_text("PlayTape.Update.BlockedExport", "Trwa eksportowanie klipu wideo. Poczekaj na zakończenie operacji przed aktualizacją.");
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
	if (std::filesystem::exists(to_path(manifest_json_or_path), ec)) {
		std::ifstream in(to_path(manifest_json_or_path));
		if (!in.is_open()) {
			error_msg = core_text_arg("PlayTape.Update.ManifestOpenFailed", "Nie można otworzyć pliku manifestu aktualizacji: %1", manifest_json_or_path);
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
		error_msg = core_text_arg("PlayTape.Update.WrongProduct", "Nieprawidłowy produkt w manifeście: '%1' (oczekiwano 'PlayTape').", prod);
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
		error_msg = core_text("PlayTape.Update.NoVersion", "Brak pola wersji w manifeście aktualizacji.");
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
	HANDLE hFile = CreateFileW(to_path(file_path).wstring().c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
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

// REL-04b: the local installer path (package authenticity check, ZIP swap, rollback and the
// local-manifest check) was removed. Updates are notification-only via core/release_check.*.

} // namespace playtape::core
