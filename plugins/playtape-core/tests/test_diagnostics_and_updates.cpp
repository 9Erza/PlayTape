#include "pt_check.hpp"
#include <iostream>
#include <filesystem>
#include <fstream>
#include <vector>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include "../core/diagnostics_service.hpp"
#include "../core/recording_diagnostics.hpp"
#include "../core/crash_recovery_manager.hpp"
#include "../core/diagnostic_bundle_service.hpp"
#include "playtape/logic/version_compare.hpp"
#include "../core/release_check.hpp"
#include "../core/config.hpp"
#include "../core/path_utils.hpp"
#include "../core/clip_index_manager.hpp"
#include "../core/game_identity.hpp"

namespace fs = std::filesystem;

namespace playtape::tests {

void check_health_assessment()
{
	using core::HealthLevel;
	core::UnifiedRecordingDiagnostics diag;
	const auto health = [&diag]() {
		core::RecordingDiagnosticsService::assess_health(diag);
		return diag.health;
	};

	PT_CHECK(health() == HealthLevel::Idle);
	diag.game.is_running = true;
	PT_CHECK(health() == HealthLevel::Warning); // game found, not captured yet
	diag.replay.state = playtape::ReplayState::Buffering;
	PT_CHECK(health() == HealthLevel::Error); // recording without a game picture
	diag.source.has_active_frames = true;
	diag.save.free_disk_space_gb = 100.0;
	PT_CHECK(health() == HealthLevel::Healthy);
	diag.save.free_disk_space_gb = 1.0;
	PT_CHECK(health() == HealthLevel::Warning);
	diag.replay.state = playtape::ReplayState::Error;
	PT_CHECK(health() == HealthLevel::Error);
	PT_CHECK(!diag.status_summary_pl.empty() && !diag.status_summary_en.empty());
}

void test_diagnostics_service()
{
	std::cout << "Testing DiagnosticsService (M4-A)..." << std::endl;

	auto &diag = core::DiagnosticsService::instance();
	// DEV-08: a test run must not write into the real %APPDATA%.
	static const QTemporaryDir log_sandbox;
	PT_CHECK(log_sandbox.isValid());
	diag.initialize(log_sandbox.path().toStdString());

	// Test 1: Anonymization / Sanitization
	std::string raw_path = R"(C:\Users\JohnDoe\AppData\Roaming\PlayTape\logs\session.log)";
	std::string sanitized_path = core::DiagnosticsService::sanitize_text(raw_path);
	PT_CHECK(sanitized_path.find("JohnDoe") == std::string::npos);
	PT_CHECK(sanitized_path.find("<user>") != std::string::npos);

	std::string token_str = "Authorization: Bearer secret_token_1234567890abcdef";
	std::string sanitized_token = core::DiagnosticsService::sanitize_text(token_str);
	PT_CHECK(sanitized_token.find("secret_token") == std::string::npos);
	PT_CHECK(sanitized_token.find("<masked_token>") != std::string::npos);

	// Test 2: Logging and Correlation IDs
	std::string test_op = "TEST_OP_001";
	diag.log(core::DiagnosticLevel::Info, "TestCategory", "Test action", "Test message for diagnostics", test_op);
	diag.log(core::DiagnosticLevel::Warning, "Capture", "FrameDrop", "Potential dropped frames detected", test_op);
	diag.log(core::DiagnosticLevel::Error, "Disk", "DiskWrite", "Simulated write error", test_op);

	// Test 3: Breadcrumbs
	diag.add_breadcrumb("Lifecycle", "SessionStart", "Session started");
	diag.add_breadcrumb("GameDetector", "GameFound", "Game League of Legends detected");
	diag.add_breadcrumb("ReplayController", "BufferStart", "Replay buffer started");

	auto crumbs = diag.get_breadcrumbs(10);
	PT_CHECK(crumbs.size() >= 3);
	bool found_game_crumb = false;
	for (const auto &c : crumbs) {
		if (c.find("League of Legends") != std::string::npos) {
			found_game_crumb = true;
			break;
		}
	}
	PT_CHECK(found_game_crumb);

	auto records = diag.get_recent_records(10);
	PT_CHECK(!records.empty());

	std::cout << "[PASS] DiagnosticsService logging, sanitization and breadcrumbs" << std::endl;
}

void test_recording_diagnostics()
{
	std::cout << "Testing RecordingDiagnosticsService (M4-A 5 Domains & Health)..." << std::endl;

	auto &rec_diag = core::RecordingDiagnosticsService::instance();

	// Test 1: Disk Free Space Assessment
	double free_gb = core::RecordingDiagnosticsService::get_free_disk_space_gb("C:\\");
	PT_CHECK(free_gb >= 0.0);

	// Test 2: Query current status
	auto status = rec_diag.query_current_status();
	PT_CHECK(!status.save.target_folder.empty());

	// Test 3: STRICT INVARIANT
	// If Replay is active, but video source has NO confirmed active frames,
	// overall health MUST NOT be Healthy (must be Error or Warning).
	check_health_assessment();

	std::cout << "[PASS] RecordingDiagnosticsService 5 domains and strict capture invariant" << std::endl;
}

void test_crash_recovery_manager()
{
	std::cout << "Testing CrashRecoveryManager (M4-A)..." << std::endl;

	auto &crm = core::CrashRecoveryManager::instance();
	const QTemporaryDir sandbox;
	PT_CHECK(sandbox.isValid());
	if (!sandbox.isValid()) return;
	PT_CHECK(crm.initialize(sandbox.path().toStdString()));

	// Test simulation of abnormal shutdown
	crm.simulate_abnormal_shutdown_for_test("Unit Test Simulated Crash");
	PT_CHECK(crm.had_abnormal_shutdown());
	PT_CHECK(crm.last_crash_info().reason == "Unit Test Simulated Crash");

	crm.acknowledge_crash();

	// Clean shutdown mark
	crm.shutdown_cleanly();

	std::cout << "[PASS] CrashRecoveryManager sentinel lifecycle and breadcrumbs" << std::endl;
}

// L-05: non-ASCII (Polish) directories must work regardless of the process ANSI code page.
// The test exe has no UTF-8 manifest, so this exercises the explicit UTF-8 path conversions.
void test_unicode_paths()
{
	std::cout << "Testing L-05 Unicode paths..." << std::endl;

	const fs::path root = fs::temp_directory_path() / fs::path(u8"playtape_Łódź_ąę_test");
	std::error_code ec;
	fs::remove_all(root, ec);
	fs::create_directories(root, ec);
	PT_CHECK(fs::exists(root));
	const std::string root_utf8 = core::to_utf8(root);
	PT_CHECK(root_utf8.find(reinterpret_cast<const char *>(u8"Łódź_ąę")) != std::string::npos);
	PT_CHECK(core::to_path(root_utf8) == root);

	// RecordingDiagnostics: free disk space on a Unicode directory
	PT_CHECK(core::RecordingDiagnosticsService::get_free_disk_space_gb(root_utf8) > 0.0);
	// The clips folder does not exist before the first save: the drive still has space.
	PT_CHECK(core::RecordingDiagnosticsService::get_free_disk_space_gb(root_utf8 + "\\not\\created") > 0.0);

	// CrashRecoveryManager: config dir, sentinel and ack file under a Unicode path
	{
		auto &crm = core::CrashRecoveryManager::instance();
		const std::string crash_cfg = core::to_utf8(root / "crash_cfg");
		PT_CHECK(crm.initialize(crash_cfg));
		crm.simulate_abnormal_shutdown_for_test("Unicode path test");
		PT_CHECK(fs::exists(root / "crash_cfg" / "session_sentinel.json"));
		crm.acknowledge_crash();
		PT_CHECK(fs::exists(root / "crash_cfg" / "crashes" / "last_acknowledged_crash.txt"));
		crm.shutdown_cleanly();
	}

	// ClipIndexManager: index file and clip registration inside a Unicode directory
	{
		auto &idx = core::ClipIndexManager::instance();
		idx.shutdown();
		const std::string index_dir = core::to_utf8(root / "index");
		PT_CHECK(idx.initialize(index_dir));
		const fs::path clip = root / fs::path(u8"klip_żółw.mp4");
		{
			std::ofstream f(clip, std::ios::binary);
			f << "x";
		}
		auto meta = idx.register_new_replay(core::to_utf8(clip), GameIdentity{});
		PT_CHECK(!meta.id.empty());
		PT_CHECK(meta.file_name == core::to_utf8(clip.filename()));
		auto found = idx.get_clip_by_path(core::to_utf8(clip));
		PT_CHECK(found.has_value() && !found->is_missing);
		PT_CHECK(fs::exists(root / "index" / "clips_index.json"));
		idx.remove_clip(meta.id);
		idx.shutdown();
		idx.initialize(); // back to the default test index for later suites
	}

	// L-05b: diagnostic bundle export under a Unicode path
	{
		const fs::path zip = root / fs::path(u8"paczka_łąka.zip");
		std::string err;
		PT_CHECK(core::DiagnosticBundleService::instance().export_bundle(core::to_utf8(zip), false, err));
		PT_CHECK(fs::exists(zip) && fs::file_size(zip) > 0);
	}

	fs::remove_all(root, ec);
	std::cout << "[PASS] L-05 Unicode paths (RecordingDiagnostics, CrashRecoveryManager, ClipIndexManager)" << std::endl;
}

// QA-06: a foreign Compress-Archive on PSModulePath and a quote in the path must not break the export.
static void check_bundle_ignores_inherited_module_path()
{
	QTemporaryDir dir;
	const fs::path root = fs::path(dir.path().toStdWString());
	const fs::path module = root / "modules" / "Microsoft.PowerShell.Archive";
	fs::create_directories(module);
	std::ofstream(module / "Microsoft.PowerShell.Archive.psm1") << "function Compress-Archive { exit 1 }";

	const QByteArray previous = qgetenv("PSModulePath");
	qputenv("PSModulePath", QByteArray::fromStdString((root / "modules").string()));
	// A typographic quote ends a PowerShell literal too; cmd.exe would expand %TEMP%.
	const fs::path zip = root / fs::path(u8"O'Brien \u2019 %TEMP%.zip");
	std::string err;
	const bool exported = core::DiagnosticBundleService::instance().export_bundle(core::to_utf8(zip), false, err);
	qputenv("PSModulePath", previous);

	PT_CHECK(exported);
	PT_CHECK(fs::exists(zip));
}

// The report stays valid JSON for Windows paths and quotes, without the user's name.
static void check_health_report_json()
{
	core::UnifiedRecordingDiagnostics diag;
	diag.game.game_name = "Say \"hi\" \\ bye";
	diag.save.target_folder = "C:\\Users\\Jan Kowalski\\Videos";

	const std::string json = core::DiagnosticBundleService::health_report_json(diag);
	const QJsonObject root = QJsonDocument::fromJson(QByteArray::fromStdString(json)).object();
	PT_CHECK(root["game"].toObject()["name"].toString() == QString::fromStdString(diag.game.game_name));
	PT_CHECK(root["save"].toObject()["target_folder"].toString() == "C:\\Users\\<user>\\Videos");
}

void test_diagnostic_bundle_service()
{
	std::cout << "Testing DiagnosticBundleService (M4-A)..." << std::endl;

	auto &bundle = core::DiagnosticBundleService::instance();
	auto preview = bundle.prepare_preview(false);

	PT_CHECK(!preview.file_entries.empty());
	PT_CHECK(!preview.system_summary.empty());

	// Export bundle to temporary test zip
	fs::path tmp_zip = fs::temp_directory_path() / "playtape_test_bundle.zip";
	if (fs::exists(tmp_zip)) {
		fs::remove(tmp_zip);
	}

	std::string err;
	bool exported = bundle.export_bundle(tmp_zip.string(), false, err);
	PT_CHECK(exported);
	PT_CHECK(fs::exists(tmp_zip));
	PT_CHECK(fs::file_size(tmp_zip) > 0);

	// Cleanup
	fs::remove(tmp_zip);

	check_bundle_ignores_inherited_module_path();
	check_health_report_json();

	std::cout << "[PASS] DiagnosticBundleService preview and zip generation" << std::endl;
}

static void test_release_check()
{
	using namespace playtape::core;
	PT_CHECK(normalize_release_tag("v0.19.0") == "0.19.0");
	PT_CHECK(normalize_release_tag(" V1.2.3-m6 ") == "1.2.3-m6");
	PT_CHECK(normalize_release_tag("0.18.2") == "0.18.2");

	ReleaseInfo info;
	std::string err;
	const QByteArray ok = R"({"tag_name":"v99.0.0","html_url":"https://github.com/9Erza/PlayTape/releases/tag/v99.0.0",
		"name":"PlayTape 99","published_at":"2027-01-01T00:00:00Z","draft":false,"prerelease":false})";
	PT_CHECK(parse_github_release(ok, info, err));
	PT_CHECK(info.version == "99.0.0");
	PT_CHECK(info.url == "https://github.com/9Erza/PlayTape/releases/tag/v99.0.0");
	PT_CHECK(logic::is_newer_version(info.version, 0, "0.18.2-m5f", 1));

	PT_CHECK(!parse_github_release(R"({"tag_name":"v1.0.0","html_url":"https://github.com/x","prerelease":true})", info, err));
	PT_CHECK(!parse_github_release(R"({"tag_name":"v1.0.0","html_url":"https://evil.example/x"})", info, err));
	PT_CHECK(!parse_github_release("not json", info, err));
	PT_CHECK(!parse_github_release(R"({"message":"Not Found"})", info, err));
	std::cout << "[PASS] REL-04 GitHub release parsing (notification-only update check)" << std::endl;
}

void run_diagnostics_and_updates_tests()
{
	test_release_check();
	std::cout << "\n==========================================" << std::endl;
	std::cout << "Starting M4-A Diagnostics & Updates Unit Tests" << std::endl;
	std::cout << "==========================================" << std::endl;

	test_diagnostics_service();
	test_recording_diagnostics();
	test_crash_recovery_manager();
	test_unicode_paths();
	test_diagnostic_bundle_service();

	std::cout << "==========================================" << std::endl;
	std::cout << "All M4-A Diagnostics & Updates tests PASSED!" << std::endl;
	std::cout << "==========================================\n" << std::endl;
}

} // namespace playtape::tests
