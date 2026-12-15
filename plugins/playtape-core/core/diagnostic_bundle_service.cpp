#include "diagnostic_bundle_service.hpp"
#include "core_text.hpp"
#include "path_utils.hpp"
#include "diagnostics_service.hpp"
#include "recording_diagnostics.hpp"
#include "crash_recovery_manager.hpp"
#include "playtape_version.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>

#include <chrono>
#include <fstream>
#include <sstream>
#include <filesystem>

namespace playtape::core {

namespace {

namespace fs = std::filesystem;

QString qstr(const std::string &text)
{
	return QString::fromStdString(text);
}

void write_text(const fs::path &file, const QByteArray &content)
{
	std::ofstream out(file, std::ios::binary);
	out.write(content.constData(), content.size());
}

void write_json(const fs::path &file, const QJsonObject &root)
{
	write_text(file, QJsonDocument(root).toJson());
}

std::vector<fs::path> crash_report_files()
{
	std::vector<fs::path> files;
	std::error_code ec;
	const fs::path crash_dir = to_path(CrashRecoveryManager::instance().crash_directory());
	for (const auto &entry : fs::directory_iterator(crash_dir, ec)) {
		if (entry.is_regular_file()) {
			files.push_back(entry.path());
		}
	}
	return files;
}

void write_system_info(const fs::path &staging)
{
	write_json(staging / "system_info.json",
		   {{"product", "PlayTape"},
		    {"version", playtape::version()},
		    {"commit", playtape::commit_hash()},
		    {"build_config", playtape::build_config()},
		    {"build_date", playtape::build_date()},
		    {"os", "Windows 11 x64"},
		    {"session_id", qstr(DiagnosticsService::instance().session_id())}});
}

void write_sanitized_log(const fs::path &staging)
{
	std::ofstream out(staging / "diagnostics.log");
	std::ifstream in(to_path(DiagnosticsService::instance().current_log_path()));
	if (!in.is_open()) {
		out << "# Diagnostics log was not yet created on disk.\n";
		return;
	}
	std::string line;
	while (std::getline(in, line)) {
		out << DiagnosticsService::sanitize_text(line) << "\n";
	}
}

void write_breadcrumbs(const fs::path &staging)
{
	QJsonArray breadcrumbs;
	for (const std::string &crumb : DiagnosticsService::instance().get_breadcrumbs(50)) {
		breadcrumbs.append(qstr(crumb));
	}
	write_json(staging / "recent_errors.json", {{"breadcrumbs", breadcrumbs}});
}

void copy_crash_reports(const fs::path &staging)
{
	std::error_code ec;
	const fs::path target = staging / "crashes";
	fs::create_directories(target, ec);
	for (const fs::path &file : crash_report_files()) {
		fs::copy_file(file, target / file.filename(), fs::copy_options::overwrite_existing, ec);
	}
}

#ifdef _WIN32
// Single-quoted PowerShell literal. PowerShell treats the typographic quotes as quotes too, and
// each of them is escaped by doubling (e.g. a folder "O'Brien").
QString ps_literal(const fs::path &path)
{
	QString quoted = "'";
	for (const QChar ch : QString::fromStdWString(path.wstring())) {
		quoted += ch;
		const bool is_quote = ch == u'\'' || (ch.unicode() >= 0x2018 && ch.unicode() <= 0x201B);
		if (is_quote) {
			quoted += ch;
		}
	}
	return quoted + "'";
}

// Returns the PowerShell exit code. No cmd.exe in between, so "%" in a path stays as it is.
// QA-06: Windows PowerShell must load its own modules, not whatever PSModulePath it inherited
// (a PowerShell 7 parent makes Compress-Archive fail to load).
int compress_folder(const fs::path &folder, const fs::path &zip)
{
	const QString script = "$env:PSModulePath = $PSHOME + '\\Modules'; Compress-Archive -Path " +
			       ps_literal(folder / "*") + " -DestinationPath " + ps_literal(zip) + " -Force";
	QProcess powershell;
	powershell.start("powershell", {"-NoProfile", "-NonInteractive", "-Command", script});
	if (!powershell.waitForFinished(120000)) {
		return -1;
	}
	return powershell.exitCode();
}
#else
// Stand-in for non-Windows test builds.
int compress_folder(const fs::path &, const fs::path &zip)
{
	write_text(zip, "ZIP_BUNDLE_MOCK");
	return 0;
}
#endif

fs::path make_staging_folder()
{
	std::error_code ec;
	fs::path temp_dir = fs::temp_directory_path(ec);
	if (ec) {
		temp_dir = to_path(".");
	}
	const auto now_ns = std::chrono::steady_clock::now().time_since_epoch().count();
	const fs::path staging = temp_dir / ("playtape_diag_" + std::to_string(now_ns));
	fs::create_directories(staging, ec);
	return ec ? fs::path() : staging;
}

} // namespace

std::string DiagnosticBundleService::health_report_json(const UnifiedRecordingDiagnostics &diag)
{
	const QJsonObject game{{"running", diag.game.is_running},
			       {"name", qstr(diag.game.game_name)},
			       {"pid", static_cast<qint64>(diag.game.pid)},
			       {"profile", qstr(diag.game.profile_name)}};
	const QJsonObject source{{"method", capture_method_to_string(diag.source.method)},
				 {"hooked", diag.source.is_hooked},
				 {"has_active_frames", diag.source.has_active_frames},
				 {"width", static_cast<qint64>(diag.source.width)},
				 {"height", static_cast<qint64>(diag.source.height)}};
	const QJsonObject replay{{"state", replay_state_to_string(diag.replay.state)},
				 {"buffer_seconds", static_cast<qint64>(diag.replay.buffer_seconds)},
				 {"encoder", qstr(diag.replay.encoder_name)}};
	const QJsonObject save{
		{"target_folder", qstr(DiagnosticsService::sanitize_text(diag.save.target_folder))},
		{"free_disk_space_gb", diag.save.free_disk_space_gb}};
	const QJsonObject root{{"health", health_level_to_string(diag.health)},
			       {"summary_pl", qstr(diag.status_summary_pl)},
			       {"summary_en", qstr(diag.status_summary_en)},
			       {"game", game},
			       {"source", source},
			       {"replay", replay},
			       {"save", save}};
	return QJsonDocument(root).toJson().toStdString();
}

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
	prev.file_entries.push_back(core_text("PlayTape.DiagBundle.FileHealth", "health_report.json (stan przechwytywania w 5 obszarach)"));
	prev.file_entries.push_back(core_text("PlayTape.DiagBundle.FileLog", "diagnostics.log (Zanonimizowane logi zdarzeń)"));
	prev.file_entries.push_back(core_text("PlayTape.DiagBundle.FileErrors", "recent_errors.json (Ostatnie błędy i ścieżka breadcrumbs)"));

	size_t estimated = 128 * 1024; // Base estimate ~128 KB for JSONs + logs

	if (include_crash_dumps) {
		for (const auto &file : crash_report_files()) {
			std::error_code ec;
			const auto size = std::filesystem::file_size(file, ec);
			prev.file_entries.push_back("crashes/" + to_utf8(file.filename()));
			estimated += ec ? 0 : static_cast<size_t>(size);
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

	const fs::path staging = make_staging_folder();
	if (staging.empty()) {
		error_msg = core_text("PlayTape.DiagBundle.TempDirFailed", "Nie udało się utworzyć tymczasowego katalogu przygotowawczego.");
		return false;
	}

	write_system_info(staging);
	write_text(staging / "health_report.json",
		   QByteArray::fromStdString(
			   health_report_json(RecordingDiagnosticsService::instance().query_current_status())));
	write_sanitized_log(staging);
	write_breadcrumbs(staging);
	if (include_crash_dumps) {
		copy_crash_reports(staging);
	}

	std::error_code ec;
	const fs::path out_zip = to_path(destination_zip_path);
	fs::remove(out_zip, ec);
	const int exit_code = compress_folder(staging, out_zip);
	fs::remove_all(staging, ec);
	if (exit_code != 0 && !fs::exists(out_zip, ec)) {
		error_msg = core_text_arg("PlayTape.DiagBundle.ZipFailed", "Błąd kompresji archiwum diagnostycznego (kod %1).", std::to_string(exit_code));
		return false;
	}

	DiagnosticsService::instance().info("DiagnosticBundle", "ExportSuccessful",
					   "Diagnostic report exported to " + destination_zip_path);
	return true;
}

} // namespace playtape::core
