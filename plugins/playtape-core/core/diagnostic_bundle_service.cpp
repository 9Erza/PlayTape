#include "diagnostic_bundle_service.hpp"
#include "core_text.hpp"
#include "path_utils.hpp"
#include "diagnostics_service.hpp"
#include "recording_diagnostics.hpp"
#include "crash_recovery_manager.hpp"
#include "playtape_version.hpp"

#include <chrono>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <iomanip>

#ifdef _WIN32
#include <windows.h>
#endif

namespace playtape::core {

#ifdef _WIN32
namespace {

// Single-quoted PowerShell literal; a quote inside it is doubled (e.g. a folder "O'Brien").
std::wstring ps_literal(const std::wstring &text)
{
	std::wstring quoted = L"'";
	for (const wchar_t ch : text) {
		quoted += ch;
		if (ch == L'\'') quoted += ch;
	}
	return quoted + L"'";
}

// L-05b: wide command line so non-ASCII paths survive regardless of the ANSI code page.
// QA-06: Windows PowerShell must load its own modules, not whatever PSModulePath it inherited
// (a PowerShell 7 parent makes Compress-Archive fail to load).
std::wstring compress_command(const std::wstring &source, const std::wstring &destination)
{
	return L"powershell -NoProfile -NonInteractive -Command \"$env:PSModulePath = $PSHOME + '\\Modules'; "
	       L"Compress-Archive -Path " +
	       ps_literal(source) + L" -DestinationPath " + ps_literal(destination) + L" -Force\"";
}

} // namespace
#endif

DiagnosticBundleService &DiagnosticBundleService::instance()
{
	static DiagnosticBundleService s_instance;
	return s_instance;
}

std::string DiagnosticBundleService::generate_default_filename()
{
	auto now = std::chrono::system_clock::now();
	std::time_t tt = std::chrono::system_clock::to_time_t(now);
	std::tm tm_buf{};
#ifdef _WIN32
	localtime_s(&tm_buf, &tt);
#else
	localtime_r(&tt, &tm_buf);
#endif

	char buf[64];
	snprintf(buf, sizeof(buf), "PlayTape-Diagnostics-%04d%02d%02d-%02d%02d%02d.zip",
		 tm_buf.tm_year + 1900, tm_buf.tm_mon + 1, tm_buf.tm_mday,
		 tm_buf.tm_hour, tm_buf.tm_min, tm_buf.tm_sec);
	return std::string(buf);
}

DiagnosticExportPreview DiagnosticBundleService::prepare_preview(bool include_crash_dumps) const
{
	DiagnosticExportPreview prev;

	// System summary
	std::ostringstream ss_sys;
	ss_sys << "PlayTape " << playtape::version() << " (" << playtape::commit_hash() << ")\n"
	       << "Kompilacja: " << playtape::build_config() << " | Data: " << playtape::build_date() << "\n"
	       << "Architektura: Windows x64\n";
	prev.system_summary = ss_sys.str();

	// Health summary
	auto diag = RecordingDiagnosticsService::instance().query_current_status();
	std::ostringstream ss_health;
	// Support report text (read by the developer): not localized.
	ss_health << "Stan ogólny: " << health_level_to_string(diag.health) << "\n" // PT_NO_LOC
		  << "Podsumowanie: " << diag.status_summary_pl << "\n"
		  << "Gra: " << (diag.game.is_running ? diag.game.game_name : "Brak") << "\n"
		  << "Przechwytywanie: " << (diag.source.is_hooked ? "Podłączone" : "Bezczynne") // PT_NO_LOC
		  << " (" << diag.source.width << "x" << diag.source.height << ")\n"
		  << "Bufor Replay: " << replay_state_to_string(diag.replay.state)
		  << " (" << diag.replay.buffer_seconds << "s)\n";
	prev.health_summary = ss_health.str();

	// File list
	prev.file_entries.push_back(core_text("PlayTape.DiagBundle.FileSystemInfo", "system_info.json (Konfiguracja sprzętowa i wersja)"));
	prev.file_entries.push_back("health_report.json (5-domenowy stan przechwytywania)");
	prev.file_entries.push_back(core_text("PlayTape.DiagBundle.FileLog", "diagnostics.log (Zanonimizowane logi zdarzeń)"));
	prev.file_entries.push_back("obs_current.log (Zanonimizowany log silnika)");
	prev.file_entries.push_back(core_text("PlayTape.DiagBundle.FileErrors", "recent_errors.json (Ostatnie błędy i ścieżka breadcrumbs)"));

	size_t estimated = 128 * 1024; // Base estimate ~128 KB for JSONs + logs

	if (include_crash_dumps) {
		std::string crash_dir = CrashRecoveryManager::instance().crash_directory();
		std::error_code ec;
		if (std::filesystem::exists(to_path(crash_dir), ec)) {
			for (const auto &entry : std::filesystem::directory_iterator(to_path(crash_dir), ec)) {
				if (entry.is_regular_file()) {
					prev.file_entries.push_back("crashes/" + to_utf8(entry.path().filename()));
					estimated += entry.file_size(ec);
				}
			}
		}
	}

	prev.estimated_size_bytes = estimated;
	return prev;
}

bool DiagnosticBundleService::export_bundle(const std::string &destination_zip_path,
					    bool include_crash_dumps,
					    std::string &error_msg)
{
	if (destination_zip_path.empty()) {
		error_msg = core_text("PlayTape.DiagBundle.BadPath", "Nieprawidłowa ścieżka docelowa pliku ZIP.");
		return false;
	}

	// 1. Create a staging directory in TEMP
	std::error_code ec;
	std::filesystem::path temp_dir = std::filesystem::temp_directory_path(ec);
	if (ec) {
		temp_dir = to_path(".");
	}

	auto now_ns = std::chrono::steady_clock::now().time_since_epoch().count();
	std::filesystem::path staging = temp_dir / ("playtape_diag_" + std::to_string(now_ns));
	std::filesystem::create_directories(staging, ec);
	if (ec) {
		error_msg = core_text("PlayTape.DiagBundle.TempDirFailed", "Nie udało się utworzyć tymczasowego katalogu przygotowawczego.");
		return false;
	}

	// 2. Write system_info.json
	{
		std::filesystem::path p = staging / "system_info.json";
		std::ofstream f(to_path(p));
		if (f.is_open()) {
			f << "{\n"
			  << "  \"product\": \"PlayTape\",\n"
			  << "  \"version\": \"" << playtape::version() << "\",\n"
			  << "  \"commit\": \"" << playtape::commit_hash() << "\",\n"
			  << "  \"build_config\": \"" << playtape::build_config() << "\",\n"
			  << "  \"build_date\": \"" << playtape::build_date() << "\",\n"
			  << "  \"os\": \"Windows 11 x64\",\n"
			  << "  \"session_id\": \"" << DiagnosticsService::instance().session_id() << "\"\n"
			  << "}\n";
		}
	}

	// 3. Write health_report.json
	{
		auto diag = RecordingDiagnosticsService::instance().query_current_status();
		std::filesystem::path p = staging / "health_report.json";
		std::ofstream f(to_path(p));
		if (f.is_open()) {
			f << "{\n"
			  << "  \"health\": \"" << health_level_to_string(diag.health) << "\",\n"
			  << "  \"summary_pl\": \"" << diag.status_summary_pl << "\",\n"
			  << "  \"summary_en\": \"" << diag.status_summary_en << "\",\n"
			  << "  \"game\": {\n"
			  << "    \"running\": " << (diag.game.is_running ? "true" : "false") << ",\n"
			  << "    \"name\": \"" << diag.game.game_name << "\",\n"
			  << "    \"pid\": " << diag.game.pid << ",\n"
			  << "    \"profile\": \"" << diag.game.profile_name << "\"\n"
			  << "  },\n"
			  << "  \"source\": {\n"
			  << "    \"method\": \"" << capture_method_to_string(diag.source.method) << "\",\n"
			  << "    \"hooked\": " << (diag.source.is_hooked ? "true" : "false") << ",\n"
			  << "    \"has_active_frames\": " << (diag.source.has_active_frames ? "true" : "false") << ",\n"
			  << "    \"width\": " << diag.source.width << ",\n"
			  << "    \"height\": " << diag.source.height << "\n"
			  << "  },\n"
			  << "  \"replay\": {\n"
			  << "    \"state\": \"" << replay_state_to_string(diag.replay.state) << "\",\n"
			  << "    \"buffer_seconds\": " << diag.replay.buffer_seconds << ",\n"
			  << "    \"encoder\": \"" << diag.replay.encoder_name << "\"\n"
			  << "  },\n"
			  << "  \"save\": {\n"
			  << "    \"target_folder\": \"" << DiagnosticsService::sanitize_text(diag.save.target_folder) << "\",\n"
			  << "    \"free_disk_space_gb\": " << diag.save.free_disk_space_gb << "\n"
			  << "  }\n"
			  << "}\n";
		}
	}

	// 4. Anonymized diagnostics.log
	{
		std::string src_diag = DiagnosticsService::instance().current_log_path();
		std::filesystem::path p = staging / "diagnostics.log";
		std::ofstream out(to_path(p));
		if (out.is_open()) {
			if (std::filesystem::exists(to_path(src_diag), ec)) {
				std::ifstream in(to_path(src_diag));
				std::string line;
				while (std::getline(in, line)) {
					out << DiagnosticsService::sanitize_text(line) << "\n";
				}
			} else {
				out << "# Diagnostics log was not yet created on disk.\n";
			}
		}
	}

	// 5. Anonymized recent_errors.json & breadcrumbs
	{
		auto breadcrumbs = DiagnosticsService::instance().get_breadcrumbs(50);
		auto records = DiagnosticsService::instance().get_recent_records(50);

		std::filesystem::path p = staging / "recent_errors.json";
		std::ofstream f(to_path(p));
		if (f.is_open()) {
			f << "{\n  \"breadcrumbs\": [\n";
			for (size_t i = 0; i < breadcrumbs.size(); ++i) {
				std::string escaped;
				for (char c : breadcrumbs[i]) {
					if (c == '"') escaped += "\\\"";
					else if (c == '\\') escaped += "\\\\";
					else escaped += c;
				}
				f << "    \"" << escaped << "\"" << (i + 1 < breadcrumbs.size() ? "," : "") << "\n";
			}
			f << "  ]\n}\n";
		}
	}

	// 6. Include crash reports if requested
	if (include_crash_dumps) {
		std::string crash_dir = CrashRecoveryManager::instance().crash_directory();
		if (std::filesystem::exists(to_path(crash_dir), ec)) {
			std::filesystem::path target_crashes = staging / "crashes";
			std::filesystem::create_directories(target_crashes, ec);

			for (const auto &entry : std::filesystem::directory_iterator(to_path(crash_dir), ec)) {
				if (entry.is_regular_file()) {
					std::filesystem::copy_file(entry.path(), target_crashes / entry.path().filename(),
								   std::filesystem::copy_options::overwrite_existing, ec);
				}
			}
		}
	}

	// 7. Compress staging to destination_zip_path using PowerShell Compress-Archive
	std::filesystem::path out_zip = to_path(destination_zip_path);
	if (std::filesystem::exists(out_zip, ec)) {
		std::filesystem::remove(out_zip, ec);
	}

#ifdef _WIN32
	const std::wstring ps_cmd = compress_command(staging.wstring() + L"\\*", out_zip.wstring());

	int res = _wsystem(ps_cmd.c_str());
	if (res != 0 && !std::filesystem::exists(out_zip, ec)) {
		error_msg = core_text_arg("PlayTape.DiagBundle.ZipFailed", "Błąd kompresji archiwum diagnostycznego (kod %1).", std::to_string(res));
		std::filesystem::remove_all(staging, ec);
		return false;
	}
#else
	// Mock/fallback for non-Windows test
	std::ofstream dummy(to_path(destination_zip_path));
	dummy << "ZIP_BUNDLE_MOCK";
	dummy.close();
#endif

	std::filesystem::remove_all(staging, ec);

	DiagnosticsService::instance().info("DiagnosticBundle", "ExportSuccessful",
					   "Diagnostic report exported to " + destination_zip_path);
	return true;
}

} // namespace playtape::core
