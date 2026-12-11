#include "test_game_discovery.hpp"
#include "../core/game_identity.hpp"
#include "../core/game_session.hpp"
#include "../core/game_catalog.hpp"
#include "../core/game_discovery_service.hpp"
#include "../core/config.hpp"
#include "../core/xbox_game_manifest.hpp"
#include "../platform/windows/game_process_monitor.hpp"

#include "pt_check.hpp"
#include <iostream>
#include <thread>
#include <vector>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include "../core/main_thread.hpp"
#include <windows.h>

namespace playtape::tests {

// QA-05: neither is a sibling folder that only shares the prefix of a game folder.
static void check_lookalikes_are_not_matched(GameCatalog &built_in)
{
	// Excluded executables never match.
	GameIdentity excluded;
	PT_CHECK(!built_in.match_game(L"C:\\Windows\\explorer.exe", "explorer.exe", "Explorer", excluded));

	GameCatalog catalog;
	catalog.add_manual_game("Hollow Knight", L"C:/Games/Hollow Knight");
	GameIdentity identity;
	PT_CHECK(catalog.match_game(L"C:\\Games\\Hollow Knight\\bin\\hk.exe", "hk.exe", "", identity));
	PT_CHECK(!catalog.match_game(L"C:\\Games\\Hollow Knight Tools\\editor.exe", "editor.exe", "", identity));
}

void run_game_discovery_tests()
{
	std::cout << "\n--- Running Game Discovery Tests ---" << std::endl;

	// D-01b2: a package identity authorizes only the executable the PC game actually declares.
	{
		const QByteArray manifest = R"XML(
			<Game configVersion="1">
				<Identity Name="Example.TestGame"/>
				<ExecutableList>
					<Executable Name="Binaries/Game.exe" TargetDeviceFamily="PC"/>
					<Executable Name="Console.exe" TargetDeviceFamily="XboxOne"/>
				</ExecutableList>
				<ShellVisuals DefaultDisplayName="Example Game"/>
			</Game>)XML";
		const auto match = core::match_xbox_game_manifest(manifest, u"Example.TestGame", u"binaries/game.exe");
		PT_CHECK(match == QStringLiteral("Example Game"));
		PT_CHECK(!core::match_xbox_game_manifest(manifest, u"Wrong.Identity", u"binaries/game.exe"));
		PT_CHECK(!core::match_xbox_game_manifest(manifest, u"Example.TestGame", u"launcher.exe"));
		PT_CHECK(!core::match_xbox_game_manifest(manifest, u"Example.TestGame", u"console.exe"));
		PT_CHECK(!core::match_xbox_game_manifest(manifest + "<Bad>", u"Example.TestGame", u"binaries/game.exe"));

		QTemporaryDir install;
		PT_CHECK(install.isValid());
		QFile config(install.filePath("MicrosoftGame.config"));
		const bool writable = config.open(QIODevice::WriteOnly);
		PT_CHECK(writable);
		if (writable) {
			PT_CHECK(config.write(manifest) == manifest.size());
			config.close();
			GameCatalog catalog;
			GameIdentity identity;
			const std::wstring path = install.filePath("Binaries/Game.exe").toStdWString();
			PT_CHECK(!catalog.match_game(path, "Game.exe", "", identity));
			PT_CHECK(catalog.match_game(path, "Game.exe", "", identity, "Example.TestGame_8wekyb3d8bbwe"));
			PT_CHECK(identity.source == GameSource::Xbox && identity.game_name == "Example Game");
			PT_CHECK(!catalog.match_game(path, "Game.exe", "", identity, "Other.TestGame_8wekyb3d8bbwe"));
			PT_CHECK(catalog.is_excluded(L"C:\\EA\\EADesktop.exe", "EADesktop.exe"));
			PT_CHECK(catalog.is_excluded(L"C:\\Xbox\\GamingApp.exe", "GamingApp.exe"));
		}
	}

	// L-12: Steam libraries and Epic manifests are UTF-8; folders with Polish letters must match.
	{
		QTemporaryDir temp;
		PT_CHECK(temp.isValid());
		const QString root = temp.filePath(QStringLiteral(u"zażółć_gęślą"));
		const QString steam = root + "/Steam";
		const QString library = root + QStringLiteral(u"/Biblioteka_ąćęłńóśźż");
		const QString epic_game = root + QStringLiteral(u"/Epic_łódź");
		const QString manifests = root + "/Epic/EpicGamesLauncher/Data/Manifests";
		PT_CHECK(QDir().mkpath(steam + "/steamapps"));
		PT_CHECK(QDir().mkpath(library + "/steamapps"));
		PT_CHECK(QDir().mkpath(manifests));
		const auto write = [](const QString &path, const QString &text) {
			QFile file(path);
			PT_CHECK(file.open(QIODevice::WriteOnly));
			file.write(text.toUtf8());
		};
		write(steam + "/steamapps/libraryfolders.vdf",
		      QStringLiteral("\"libraryfolders\"\n{\n\"1\"\n{\n\"path\" \"%1\"\n}\n}\n").arg(library));
		write(library + "/steamapps/appmanifest_42.acf",
		      QString::fromUtf8("\"AppState\"\n{\n\"appid\" \"42\"\n\"name\" \"Źródło\"\n"
					"\"installdir\" \"Gra źdźbło\"\n}\n"));
		write(manifests + "/game.item",
		      QStringLiteral(R"({"DisplayName": "Epic Test", "InstallLocation": "%1", )"
				     R"("AppName": "epictest", "LaunchExecutable": "epic_l12.exe"})")
			      .arg(epic_game));

		GameCatalog catalog;
		PT_CHECK(catalog.refresh_steam_games(steam.toStdWString()));
		GameIdentity identity;
		PT_CHECK(catalog.match_game((library + QStringLiteral(u"/steamapps/common/Gra źdźbło/gra.exe")).toStdWString(),
					    "gra.exe", "", identity));
		PT_CHECK(identity.source == GameSource::Steam && identity.extra_id == "42");

		const wchar_t *program_data = _wgetenv(L"ProgramData");
		const std::wstring original = program_data ? program_data : L"";
		PT_CHECK(SetEnvironmentVariableW(L"ProgramData", root.toStdWString().c_str()));
		const bool epic_ok = catalog.refresh_epic_games();
		SetEnvironmentVariableW(L"ProgramData", original.c_str());
		PT_CHECK(epic_ok);
		GameIdentity epic_identity;
		PT_CHECK(catalog.match_game((epic_game + "/other.exe").toStdWString(), "other.exe", "", epic_identity));
		PT_CHECK(epic_identity.source == GameSource::EpicGames);
		std::cout << "[PASS] L-12: Steam and Epic folders with Polish letters" << std::endl;
	}

	// 1. GameIdentity & PID reuse protection test
	{
		GameIdentity id1;
		id1.pid = 1234;
		id1.creation_time = 999888777;
		id1.exe_name = "game.exe";
		id1.game_name = "Super Game";
		id1.source = GameSource::Steam;

		PT_CHECK(id1.is_valid());
		PT_CHECK(id1.matches_process(1234, 999888777));
		// Different PID
		PT_CHECK(!id1.matches_process(5678, 999888777));
		// PID reuse detection: same PID, different creation time
		PT_CHECK(!id1.matches_process(1234, 111222333));

		GameIdentity id2 = id1;
		PT_CHECK(id1 == id2);
		id2.pid = 9999;
		PT_CHECK(id1 != id2);

		std::cout << "[PASS] GameIdentity & PID reuse protection logic" << std::endl;
	}

	// 2. Exclusions logic test
	{
		GameCatalog catalog;
		// Built-in exclusions
		PT_CHECK(catalog.is_excluded(L"C:\\Windows\\explorer.exe", "explorer.exe"));
		PT_CHECK(catalog.is_excluded(L"C:\\Windows\\System32\\cmd.exe", "CMD.EXE"));
		PT_CHECK(catalog.is_excluded(L"C:\\Program Files\\Google\\Chrome\\chrome.exe", "chrome.exe"));
		PT_CHECK(catalog.is_excluded(L"C:\\OBS\\obs64.exe", "obs64.exe"));
		PT_CHECK(catalog.is_excluded(L"C:\\PlayTape\\PlayTape.exe", "PlayTape.exe"));
		PT_CHECK(catalog.is_excluded(L"C:\\Steam\\steam.exe", "steam.exe"));
		PT_CHECK(catalog.is_excluded(L"C:\\Discord\\Discord.exe", "discord.exe"));

		// Games must NOT be excluded
		PT_CHECK(!catalog.is_excluded(L"C:\\Games\\Doom\\Doom.exe", "Doom.exe"));
		PT_CHECK(!catalog.is_excluded(L"C:\\Steam\\steamapps\\common\\Half-Life 2\\hl2.exe", "hl2.exe"));

		// Custom exclusions
		catalog.add_custom_exclusion("specialtool.exe");
		PT_CHECK(catalog.is_excluded(L"D:\\tools\\specialtool.exe", "specialtool.exe"));
		catalog.clear_custom_exclusions();
		PT_CHECK(!catalog.is_excluded(L"D:\\tools\\specialtool.exe", "specialtool.exe"));

		std::cout << "[PASS] Catalog exclusions engine" << std::endl;
	}

	// 3. Match built-in and manually registered games without scanning launchers.
	{
		GameCatalog catalog;

		// Match built-in known game
		GameIdentity matched_known;
		bool ok = catalog.match_game(
			L"C:\\Riot Games\\League of Legends\\Game\\League of Legends.exe",
			"League of Legends.exe",
			"League of Legends (TM) Client",
			matched_known
		);
		PT_CHECK(ok);
		PT_CHECK(matched_known.source == GameSource::KnownList);
		PT_CHECK(matched_known.game_name == "League of Legends");

		// D-02: the LoL client is not a game session
		GameIdentity matched_client;
		PT_CHECK(!catalog.match_game(L"C:\\Riot Games\\League of Legends\\LeagueClientUx.exe",
					     "LeagueClientUx.exe", "League of Legends Client", matched_client));

		// D-02: javaw.exe only counts as Minecraft when the window title says so
		GameIdentity matched_java;
		PT_CHECK(!catalog.match_game(L"C:\\Java\\bin\\javaw.exe", "javaw.exe", "Some Java Tool", matched_java));
		PT_CHECK(catalog.match_game(L"C:\\Java\\bin\\javaw.exe", "javaw.exe", "Minecraft 1.21", matched_java));
		PT_CHECK(matched_java.game_name == "Minecraft");

		// Register and match manual custom game
		catalog.add_manual_game("Hollow Knight", L"C:/Games/Hollow Knight", "hollow_knight.exe");
		GameIdentity matched_manual;
		ok = catalog.match_game(
			L"C:\\Games\\Hollow Knight\\hollow_knight.exe",
			"hollow_knight.exe",
			"Hollow Knight",
			matched_manual
		);
		PT_CHECK(ok);
		PT_CHECK(matched_manual.source == GameSource::ManualCustom);
		PT_CHECK(matched_manual.game_name == "Hollow Knight");

		check_lookalikes_are_not_matched(catalog);

		std::cout << "[PASS] Catalog game matching & manual registration" << std::endl;
	}

	// 4. Safe Win32 Process Query & Aliveness (running against current process)
	{
		DWORD my_pid = GetCurrentProcessId();
		uint64_t creation_time = 0;
		std::wstring exe_path;
		std::string exe_name;

		bool q_ok = platform::GameProcessMonitor::query_process_info(my_pid, creation_time, exe_path, exe_name);
		PT_CHECK(q_ok);
		PT_CHECK(creation_time != 0);
		PT_CHECK(!exe_path.empty());
		PT_CHECK(!exe_name.empty());
		PT_CHECK(exe_name.find(".exe") != std::string::npos);

		// Current process is alive
		PT_CHECK(platform::GameProcessMonitor::is_process_alive(my_pid, creation_time));
		// Creation time mismatch flags process as not matching (PID reuse protection)
		PT_CHECK(!platform::GameProcessMonitor::is_process_alive(my_pid, creation_time + 99999));
		// Invalid PID is not alive
		PT_CHECK(!platform::GameProcessMonitor::is_process_alive(0, 0));

		std::cout << "[PASS] Safe Win32 process query and PID reuse aliveness checks" << std::endl;
	}

	// 5. GameDiscoveryService State Machine transitions
	{
		auto &discovery = GameDiscoveryService::instance();
		// Register a manual game in catalog for testing
		discovery.catalog().add_manual_game("Test Action Game", L"C:/Games/TestAction", "test_action.exe");

		int state_change_count = 0;
		GameSessionState last_state = GameSessionState::NotRunning;

		void *listener_key = reinterpret_cast<void *>(0x1234);
		discovery.add_session_listener(listener_key, [&](const GameSessionInfo &info) {
			state_change_count++;
			last_state = info.state;
		});

		// Initial state
		PT_CHECK(discovery.current_session().state == GameSessionState::NotRunning);

		// Transition 1: Game enters foreground
		platform::ForegroundWindowEvent evt1;
		evt1.pid = 4444;
		evt1.creation_time = 5000000;
		evt1.exe_path = L"C:\\Games\\TestAction\\test_action.exe";
		evt1.exe_name = "test_action.exe";
		evt1.window_title = "Test Action Game v1.0";

		discovery.trigger_process_event(evt1);
		PT_CHECK(discovery.current_session().state == GameSessionState::GameRunningForeground);
		PT_CHECK(discovery.current_session().identity.game_name == "Test Action Game");
		PT_CHECK(discovery.current_session().identity.pid == 4444);
		PT_CHECK(last_state == GameSessionState::GameRunningForeground);

		// Transition 2: User Alt+Tabs to Explorer (an excluded app)
		platform::ForegroundWindowEvent evt2;
		evt2.pid = 1000;
		evt2.creation_time = 100000;
		evt2.exe_path = L"C:\\Windows\\explorer.exe";
		evt2.exe_name = "explorer.exe";
		evt2.window_title = "File Explorer";

		discovery.trigger_process_event(evt2);
		// Active game must stay alive in Background state!
		PT_CHECK(discovery.current_session().state == GameSessionState::GameRunningBackground);
		PT_CHECK(discovery.current_session().identity.game_name == "Test Action Game");
		PT_CHECK(discovery.current_session().has_active_game());
		PT_CHECK(last_state == GameSessionState::GameRunningBackground);

		// Transition 3: User refocuses the game
		discovery.trigger_process_event(evt1);
		PT_CHECK(discovery.current_session().state == GameSessionState::GameRunningForeground);
		PT_CHECK(last_state == GameSessionState::GameRunningForeground);

		// Transition 4: User focuses an unknown candidate process
		platform::ForegroundWindowEvent evt3;
		evt3.pid = 8888;
		evt3.creation_time = 300000;
		evt3.exe_path = L"C:\\Apps\\UnknownTool\\unknown_tool.exe";
		evt3.exe_name = "unknown_tool.exe";
		evt3.window_title = "Unknown Tool";

		discovery.trigger_process_event(evt3);
		// Game moves to background, candidate is tracked
		PT_CHECK(discovery.current_session().state == GameSessionState::GameRunningBackground);
		PT_CHECK(discovery.current_candidate().exe_name == "unknown_tool.exe");

		discovery.remove_session_listener(listener_key);
		std::cout << "[PASS] GameDiscoveryService state transitions (Foreground -> Alt+Tab Background -> Refocus -> Candidate)" << std::endl;
	}

	// R-04: listeners are never called on a worker thread
	{
		auto &discovery = GameDiscoveryService::instance();
		core::set_main_thread_dispatch(core::MainThreadDispatch::Queued);

		const std::thread::id main_id = std::this_thread::get_id();
		std::vector<std::thread::id> callback_threads;
		void *key = reinterpret_cast<void *>(0x5678);
		discovery.add_session_listener(key, [&](const GameSessionInfo &) {
			callback_threads.push_back(std::this_thread::get_id());
		});

		platform::ForegroundWindowEvent evt;
		evt.pid = 4444;
		evt.creation_time = 5000000;
		evt.exe_path = L"C:\\Games\\TestAction\\test_action.exe";
		evt.exe_name = "test_action.exe";
		evt.window_title = "Test Action Game v1.0";

		// Make the event a state change: put the game in the background first
		platform::ForegroundWindowEvent explorer;
		explorer.pid = 1000;
		explorer.creation_time = 100000;
		explorer.exe_path = L"C:\\Windows\\explorer.exe";
		explorer.exe_name = "explorer.exe";
		explorer.window_title = "File Explorer";
		discovery.trigger_process_event(explorer);
		QCoreApplication::processEvents();
		callback_threads.clear();

		std::thread worker([&]() { discovery.trigger_process_event(evt); });
		worker.join();
		PT_CHECK(callback_threads.empty()); // queued, not run on the worker
		QCoreApplication::processEvents();
		PT_CHECK(callback_threads.size() == 1);
		PT_CHECK(!callback_threads.empty() && callback_threads.front() == main_id);

		discovery.remove_session_listener(key);
		core::set_main_thread_dispatch(core::MainThreadDispatch::Immediate);
		discovery.trigger_process_event(explorer); // leave the game in background like before
		std::cout << "[PASS] R-04: GameDiscoveryService listeners run on the main thread" << std::endl;
	}

	// D-01a: games marked by the user (Config.user_games) are recognised after apply_user_lists().
	{
		auto &discovery = GameDiscoveryService::instance();
		core::set_main_thread_dispatch(core::MainThreadDispatch::Immediate);
		const std::string saved_games = Config::instance().data().user_games;
		Config::instance().data().user_games = "my_indie_game.exe\tMy Indie Game\n";
		discovery.apply_user_lists();

		platform::ForegroundWindowEvent evt;
		evt.pid = 7777;
		evt.creation_time = 7000000;
		evt.exe_path = L"D:\\Indie\\my_indie_game.exe";
		evt.exe_name = "my_indie_game.exe";
		evt.window_title = "My Indie Game";
		discovery.trigger_process_event(evt);
		PT_CHECK(discovery.current_session().has_active_game());
		PT_CHECK(discovery.current_session().identity.game_name == "My Indie Game");
		PT_CHECK(discovery.pending_unknown_game().exe_name.empty());
		PT_CHECK(!discovery.ignore_candidate()); // nothing pending -> no change

		Config::instance().data().user_games = saved_games;
		platform::ForegroundWindowEvent explorer;
		explorer.pid = 1000;
		explorer.exe_path = L"C:\\Windows\\explorer.exe";
		explorer.exe_name = "explorer.exe";
		discovery.trigger_process_event(explorer);
		std::cout << "[PASS] D-01a: user-marked game recognised from config" << std::endl;
	}

	std::cout << "All Game Discovery tests PASSED successfully!\n" << std::endl;
}

} // namespace playtape::tests
