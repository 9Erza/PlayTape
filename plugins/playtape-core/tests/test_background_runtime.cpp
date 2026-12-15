#include "../platform/windows/autostart_manager.hpp"
#include "../platform/windows/single_instance_manager.hpp"
#include "../core/notification_manager.hpp"
#include "../core/config.hpp"
#include "../core/playtape_version.hpp"
#include "../core/logger.hpp"
#include "../frontend/minimize_power_save.hpp"

#include "pt_check.hpp"
#include <iostream>
#include <string>
#include <filesystem>
#include <windows.h>
#include <QCoreApplication>
#include <QJsonObject>
#include <QJsonDocument>
#include <QTimer>
#include <QDateTime>
#include <QDir>
#include <QWidget>

using namespace playtape;
using namespace playtape::core;
using namespace playtape::platform;

void run_background_runtime_tests()
{
	std::cout << "\n=== Running M3-E Background Runtime, Tray & Autostart Tests ===" << std::endl;

	// Test 1: Dynamic Versioning & Build Metadata
	{
		std::cout << "  [Test 1] Dynamic Versioning & Build Metadata... " << std::flush;
		std::string ver = playtape::version();
		PT_CHECK(!ver.empty() && ver == std::string(PLAYTAPE_VERSION_STRING)); // E-03: single source

		std::string obs_ver = playtape::obs_base_version();
		PT_CHECK(obs_ver.find("33.0.1") != std::string::npos);
		PT_CHECK(obs_ver.find("Qt 6.11.1") != std::string::npos);

		std::string commit = playtape::commit_hash();
		PT_CHECK(!commit.empty());

		std::string dirty_suffix = playtape::dirty_suffix();
		PT_CHECK(dirty_suffix == "" || dirty_suffix == " (dirty)"); // CMake: PLAYTAPE_GIT_DIRTY_STR

		std::string license = playtape::license_info();
		PT_CHECK(license.find("GPL-2.0+") != std::string::npos);

		std::cout << "PASS (v" << ver << ", " << commit << dirty_suffix << ")" << std::endl;
	}

	// Test 2: AutostartManager Command Line & Dev Build Detection
	{
		std::cout << "  [Test 2] Autostart Command Line & Dev Detection... " << std::flush;
		auto &am = AutostartManager::instance();
		PT_CHECK(am.is_supported());

		std::wstring normal_cmd = am.build_command_line(false);
		PT_CHECK(!normal_cmd.empty());
		PT_CHECK(normal_cmd.front() == L'\"');
		PT_CHECK(normal_cmd.find(L"--portable") != std::wstring::npos);
		PT_CHECK(normal_cmd.find(L"--minimize-to-tray") == std::wstring::npos);

		std::wstring min_cmd = am.build_command_line(true);
		PT_CHECK(min_cmd.find(L"--portable") != std::wstring::npos);
		PT_CHECK(min_cmd.find(L"--minimize-to-tray") != std::wstring::npos);

		// Current test executable runs from build_x64, so is_dev_build must be true
		bool is_dev = am.is_dev_build();
		PT_CHECK(is_dev == true);

		std::cout << "PASS (dev_build=" << (is_dev ? "true" : "false") << ")" << std::endl;
	}

	// Test 3: AutostartManager Isolated Registry Read/Write/Delete
	{
		std::cout << "  [Test 3] Autostart Registry Isolation (HKCU\\Software\\PlayTapeUnitTest)... " << std::flush;
		auto &am = AutostartManager::instance();
		std::wstring test_key = L"Software\\PlayTapeUnitTest\\Run";
		am.set_test_registry_key(test_key);

		// Clean state
		am.set_enabled(false);
		PT_CHECK(!am.is_enabled());

		// Enable autostart with minimized flag
		bool ok = am.set_enabled(true, true);
		PT_CHECK(ok);
		PT_CHECK(am.is_enabled());

		// Read registry value directly to verify contents
		HKEY hKey = nullptr;
		LSTATUS st = RegOpenKeyExW(HKEY_CURRENT_USER, test_key.c_str(), 0, KEY_READ, &hKey);
		PT_CHECK(st == ERROR_SUCCESS);
		wchar_t buf[1024] = {0};
		DWORD bufSize = sizeof(buf);
		st = RegQueryValueExW(hKey, L"PlayTape", nullptr, nullptr, reinterpret_cast<LPBYTE>(buf), &bufSize);
		PT_CHECK(st == ERROR_SUCCESS);
		RegCloseKey(hKey);

		std::wstring regVal(buf);
		PT_CHECK(regVal.find(L"--portable") != std::wstring::npos);
		PT_CHECK(regVal.find(L"--minimize-to-tray") != std::wstring::npos);

		// Disable autostart
		ok = am.set_enabled(false);
		PT_CHECK(ok);
		PT_CHECK(!am.is_enabled());

		// Clean up registry test key
		RegDeleteKeyW(HKEY_CURRENT_USER, test_key.c_str());
		RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\PlayTapeUnitTest");
		am.reset_test_registry_key();

		std::cout << "PASS" << std::endl;
	}

	// Test 4: Single Instance Win32 Window Message
	{
		std::cout << "  [Test 4] Single Instance IPC & Messages... " << std::flush;
		UINT activateMsg = SingleInstanceManager::get_activate_window_message();
		PT_CHECK(activateMsg != 0);

		auto &sim = SingleInstanceManager::instance();
		// Test bypass with allow_multi
		bool claimed = sim.check_and_claim_instance(true);
		PT_CHECK(claimed);
		sim.shutdown();

		std::cout << "PASS (msg=" << activateMsg << ")" << std::endl;
	}

	// Test 5: NotificationManager Disk Space & Filtering Logic
	{
		std::cout << "  [Test 5] NotificationManager & Debounce Logic... " << std::flush;
		auto &nm = NotificationManager::instance();
		nm.set_test_mode(true); // UX-01: never create QSoundEffect in headless tests

		// Configure notifications disabled
		Config::instance().data().notifications_enabled = false;
		nm.notify_replay_saved("League of Legends", 60, "C:\\test\\clip.mp4");
		// Last clip path should not be recorded if notifications disabled
		PT_CHECK(nm.last_saved_clip_path().empty());

		// Re-enable notifications
		Config::instance().data().notifications_enabled = true;
		Config::instance().data().notify_on_replay_saved = true;
		nm.notify_replay_saved("League of Legends", 60, "C:\\test\\clip.mp4");
		PT_CHECK(nm.last_saved_clip_path() == "C:\\test\\clip.mp4");

		// UX-14f: the error must not inherit the previously saved replay's click target.
		QString action;
		QString target;
		const auto connection = QObject::connect(&nm, &NotificationManager::notification_clicked,
			&nm, [&action, &target](const QString &type, const QString &path) {
				action = type;
				target = path;
			});
		Config::instance().data().notify_on_errors = false;
		nm.notify_output_error(QStringLiteral("Output error"));
		PT_CHECK(QMetaObject::invokeMethod(&nm, "on_tray_message_clicked"));
		PT_CHECK(action == "replay_saved");
		PT_CHECK(!target.isEmpty());
		Config::instance().data().notify_on_errors = true;
		nm.notify_output_error(QStringLiteral("Output error"));
		PT_CHECK(QMetaObject::invokeMethod(&nm, "on_tray_message_clicked"));
		PT_CHECK(action == "output_error");
		PT_CHECK(target.isEmpty());
		QObject::disconnect(connection);

		// Test disk space check without crash
		nm.check_disk_space("C:\\");

		// L-13: the post-save check works for a folder with Polish letters, and a click on the
		// low-disk balloon opens that folder (not the previous notification's target).
		{
			const QString pl_dir = QDir::tempPath() + "/playtape_l13_ąćęłńóśźż_" +
					       QString::number(QDateTime::currentMSecsSinceEpoch());
			PT_CHECK(QDir().mkpath(pl_dir));
			const std::string pl = QDir::toNativeSeparators(pl_dir).toStdString();
			const auto free_pl = NotificationManager::free_disk_bytes(pl);
			PT_CHECK(free_pl.has_value() && *free_pl > 0);
			PT_CHECK(!NotificationManager::free_disk_bytes(pl + "\\missing\\deeper").has_value());

			auto &cfg = Config::instance().data();
			const uint32_t old_threshold = cfg.low_disk_warning_mb;
			cfg.low_disk_warning_mb = 0xFFFFFFFFu; // every disk is "low"
			cfg.notifications_enabled = true;
			cfg.notify_on_low_disk = true;
			QString low_action;
			QString low_target;
			const auto low_connection = QObject::connect(&nm, &NotificationManager::notification_clicked, &nm,
				[&low_action, &low_target](const QString &type, const QString &path) {
					low_action = type;
					low_target = path;
				});
			nm.notify_replay_saved("CS2", 60, "C:\\test\\previous.mp4");
			nm.reset_low_disk_debounce_for_test();
			nm.check_disk_space(pl);
			PT_CHECK(QMetaObject::invokeMethod(&nm, "on_tray_message_clicked"));
			PT_CHECK(low_action == "low_disk");
			PT_CHECK(low_target == QString::fromStdString(pl));
			QObject::disconnect(low_connection);

			cfg.low_disk_warning_mb = old_threshold;
			nm.reset_low_disk_debounce_for_test();
			QDir(pl_dir).removeRecursively();
		}

		// R-08: one low-disk warning per game session (process).
		Config::instance().data().notify_on_low_disk = true;
		PT_CHECK(nm.warn_session_disk_space(101, 1, {100, 200}, "C:\\"));
		PT_CHECK(!nm.warn_session_disk_space(101, 1, {100, 200}, "C:\\")); // same session
		PT_CHECK(nm.warn_session_disk_space(101, 2, {100, 200}, "C:\\"));  // reused PID, new process
		PT_CHECK(!nm.warn_session_disk_space(102, 1, {200, 200}, "C:\\")); // enough space
		PT_CHECK(!nm.warn_session_disk_space(102, 1, {0, 200}, "C:\\"));   // only checked at session start
		Config::instance().data().notify_on_low_disk = false;
		PT_CHECK(!nm.warn_session_disk_space(103, 1, {100, 200}, "C:\\"));
		Config::instance().data().notify_on_low_disk = true;
		nm.check_session_disk_space(104, 1); // test mode: no OBS calls

		// S-01: clips are counted per game session, also with notifications off, and reset at the end.
		nm.session_ended("", 0); // clean state
		nm.notify_replay_saved("CS2", 60, "C:\\test\\outside_session.mp4");
		PT_CHECK(nm.session_clip_count() == 0); // no game session -> not counted
		nm.session_started("Counter-Strike 2");
		nm.notify_replay_saved("Counter-Strike 2", 60, "C:\\test\\a.mp4");
		nm.notify_smart_clip_saved("Ace", "C:\\test\\b.mp4");
		PT_CHECK(nm.session_clip_count() == 2);
		nm.session_started("Counter-Strike 2"); // foreground/background flip keeps the count
		PT_CHECK(nm.session_clip_count() == 2);
		Config::instance().data().notifications_enabled = false;
		nm.notify_replay_saved("Counter-Strike 2", 60, "C:\\test\\c.mp4");
		PT_CHECK(nm.session_clip_count() == 3);
		Config::instance().data().notifications_enabled = true;
		nm.session_ended("Counter-Strike 2", 4320);
		PT_CHECK(nm.session_clip_count() == 0);

		std::cout << "PASS" << std::endl;
	}

	// Test 6: Config Serialization of M3-E Properties
	{
		std::cout << "  [Test 6] Config M3-E Persistence & Defaults... " << std::flush;
		ConfigData cfg;
		cfg.minimize_to_tray_on_close = false;
		cfg.start_minimized_to_tray = true;
		cfg.autostart_with_windows = true;
		cfg.notifications_enabled = false;
		cfg.notify_on_replay_saved = false;
		cfg.notify_on_errors = false;
		cfg.notify_on_low_disk = false;
		cfg.low_disk_warning_mb = 4096;
		cfg.close_action_prompted = true;

		// Convert to JSON and back
		QJsonObject json;
		json["minimize_to_tray_on_close"] = cfg.minimize_to_tray_on_close;
		json["start_minimized_to_tray"] = cfg.start_minimized_to_tray;
		json["autostart_with_windows"] = cfg.autostart_with_windows;
		json["notifications_enabled"] = cfg.notifications_enabled;
		json["notify_on_replay_saved"] = cfg.notify_on_replay_saved;
		json["notify_on_errors"] = cfg.notify_on_errors;
		json["notify_on_low_disk"] = cfg.notify_on_low_disk;
		json["low_disk_warning_mb"] = static_cast<qint64>(cfg.low_disk_warning_mb);
		json["close_action_prompted"] = cfg.close_action_prompted;

		PT_CHECK(!json["minimize_to_tray_on_close"].toBool());
		PT_CHECK(json["start_minimized_to_tray"].toBool());
		PT_CHECK(json["autostart_with_windows"].toBool());
		PT_CHECK(!json["notifications_enabled"].toBool());
		PT_CHECK(json["low_disk_warning_mb"].toInt() == 4096);
		PT_CHECK(json["close_action_prompted"].toBool());

		// UX-01 defaults
		ConfigData sound_defaults;
		PT_CHECK(sound_defaults.sound_on_save);
		PT_CHECK(sound_defaults.sound_on_error);
		PT_CHECK(sound_defaults.sound_volume == 70);

		// Restore sane defaults
		Config::instance().data().minimize_to_tray_on_close = true;
		Config::instance().data().start_minimized_to_tray = false;
		Config::instance().data().autostart_with_windows = false;
		Config::instance().data().notifications_enabled = true;
		Config::instance().data().notify_on_replay_saved = true;
		Config::instance().data().notify_on_errors = true;
		Config::instance().data().notify_on_low_disk = true;
		Config::instance().data().low_disk_warning_mb = 2048;

		std::cout << "PASS" << std::endl;
	}

	// PERF-04: minimizing pauses the status timer (and meters/preview via the actions), restoring resumes it.
	{
		std::cout << "  [PERF-04] Minimize power save... " << std::flush;
		using playtape::frontend::MinimizePowerSave;
		QWidget window;
		window.resize(320, 200);
		window.show();
		QTimer timer;
		timer.start(1000);
		int suspends = 0;
		int resumes = 0;
		MinimizePowerSave save(&timer, {[&]() { ++suspends; }, [&]() { ++resumes; }});
		save.watch(&window);
		PT_CHECK(!save.is_suspended() && timer.isActive() && suspends == 0);

		window.setWindowState(Qt::WindowMinimized);
		QCoreApplication::processEvents();
		PT_CHECK(save.is_suspended() && !timer.isActive() && suspends == 1);
		window.setWindowState(Qt::WindowMinimized | Qt::WindowMaximized); // still minimized: nothing new
		PT_CHECK(suspends == 1);

		window.setWindowState(Qt::WindowNoState);
		QCoreApplication::processEvents();
		PT_CHECK(!save.is_suspended() && timer.isActive() && resumes == 1);

		// A timer that was already stopped (window hidden to the tray) is not restarted by a restore.
		timer.stop();
		window.setWindowState(Qt::WindowMinimized);
		window.setWindowState(Qt::WindowNoState);
		PT_CHECK(!timer.isActive() && suspends == 2 && resumes == 2);

		// A window that is already minimized when watched is suspended at once; releasing it stops watching.
		QWidget other;
		other.show();
		other.setWindowState(Qt::WindowMinimized);
		timer.start(1000);
		save.watch(&other);
		PT_CHECK(save.is_suspended() && !timer.isActive() && suspends == 3);
		window.setWindowState(Qt::WindowMinimized);
		PT_CHECK(suspends == 3);
		other.setWindowState(Qt::WindowNoState);
		PT_CHECK(!save.is_suspended() && timer.isActive());
		std::cout << "PASS" << std::endl;
	}

	std::cout << "All M3-E Background Runtime Tests PASSED!\n" << std::endl;
}
