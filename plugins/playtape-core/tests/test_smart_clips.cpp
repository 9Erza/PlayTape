#include "pt_check.hpp"
#include <iostream>
#include <vector>
#include <string>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QTcpSocket>
#include <QHostAddress>
#include <QDir>
#include <QDateTime>

#include "../core/game_event.hpp"
#include "../core/highlight_rules.hpp"
#include "../core/cs2_gsi_provider.hpp"
#include "../core/dota2_gsi_provider.hpp"
#include <QFile>
#include <QFileInfo>
#include "../core/lol_api_provider.hpp"
#include "../core/smart_clip_scheduler.hpp"
#include "../core/smart_clip_manager.hpp"
#include "../core/clip_metadata.hpp"
#include "../core/clip_index_manager.hpp"
#include "../core/config.hpp"

namespace playtape::tests {

void test_cs2_gsi_parsing()
{
	std::cout << "Testing CS2 Game State Integration Parser..." << std::endl;

	core::CS2GameEventProvider provider(31337, "SECRET_TEST_TOKEN");

	std::vector<core::GameEvent> emitted_events;
	provider.set_event_callback([&emitted_events](const core::GameEvent &ev) {
		emitted_events.push_back(ev);
	});

	// Payload 1: Bad auth token
	{
		QJsonObject root;
		QJsonObject auth;
		auth["token"] = "WRONG_TOKEN";
		root["auth"] = auth;

		bool ok = provider.process_json_payload(root, 1000);
		PT_CHECK(!ok); // Rejected due to wrong token
		PT_CHECK(emitted_events.empty());
	}

	// Payload 2: Round 1 Start, 0 kills
	{
		QJsonObject root;
		QJsonObject auth;
		auth["token"] = "SECRET_TEST_TOKEN";
		root["auth"] = auth;

		QJsonObject map_obj;
		map_obj["round"] = 1;
		map_obj["phase"] = "live";
		root["map"] = map_obj;

		QJsonObject player_obj;
		QJsonObject state_obj;
		state_obj["round_kills"] = 0;
		player_obj["state"] = state_obj;
		root["player"] = player_obj;

		bool ok = provider.process_json_payload(root, 2000);
		PT_CHECK(ok);
		PT_CHECK(emitted_events.empty());
	}

	// Payload 3: Kill 1 in Round 1
	{
		QJsonObject root;
		QJsonObject auth;
		auth["token"] = "SECRET_TEST_TOKEN";
		root["auth"] = auth;

		QJsonObject map_obj;
		map_obj["round"] = 1;
		root["map"] = map_obj;

		QJsonObject player_obj;
		QJsonObject state_obj;
		state_obj["round_kills"] = 1;
		state_obj["round_killhs"] = 1;
		player_obj["state"] = state_obj;
		root["player"] = player_obj;

		bool ok = provider.process_json_payload(root, 5000);
		PT_CHECK(ok);
		PT_CHECK(emitted_events.size() == 1);
		PT_CHECK(emitted_events.back().type == core::GameEventType::Kill);
		PT_CHECK(emitted_events.back().subtype == "SingleKill");
		PT_CHECK(emitted_events.back().streak_count == 1);
		PT_CHECK(emitted_events.back().details["round_killhs"] == "1");
	}

	// Payload 4: Kill 2 (Double Kill streak)
	{
		QJsonObject root;
		QJsonObject auth;
		auth["token"] = "SECRET_TEST_TOKEN";
		root["auth"] = auth;

		QJsonObject map_obj;
		map_obj["round"] = 1;
		root["map"] = map_obj;

		QJsonObject player_obj;
		QJsonObject state_obj;
		state_obj["round_kills"] = 2;
		player_obj["state"] = state_obj;
		root["player"] = player_obj;

		bool ok = provider.process_json_payload(root, 8000);
		PT_CHECK(ok);
		PT_CHECK(emitted_events.size() == 2);
		PT_CHECK(emitted_events.back().type == core::GameEventType::MultiKill);
		PT_CHECK(emitted_events.back().subtype == "DoubleKill");
		PT_CHECK(emitted_events.back().streak_count == 2);
	}

	// Payload 5: Kill 3 (Triple Kill streak)
	{
		QJsonObject root;
		QJsonObject auth;
		auth["token"] = "SECRET_TEST_TOKEN";
		root["auth"] = auth;

		QJsonObject map_obj;
		map_obj["round"] = 1;
		root["map"] = map_obj;

		QJsonObject player_obj;
		QJsonObject state_obj;
		state_obj["round_kills"] = 3;
		player_obj["state"] = state_obj;
		root["player"] = player_obj;

		bool ok = provider.process_json_payload(root, 11000);
		PT_CHECK(ok);
		PT_CHECK(emitted_events.size() == 3);
		PT_CHECK(emitted_events.back().type == core::GameEventType::MultiKill);
		PT_CHECK(emitted_events.back().subtype == "TripleKill");
		PT_CHECK(emitted_events.back().streak_count == 3);
	}

	// Payload 6: Kill 5 (Ace)
	{
		QJsonObject root;
		QJsonObject auth;
		auth["token"] = "SECRET_TEST_TOKEN";
		root["auth"] = auth;

		QJsonObject map_obj;
		map_obj["round"] = 1;
		root["map"] = map_obj;

		QJsonObject player_obj;
		QJsonObject state_obj;
		state_obj["round_kills"] = 5;
		player_obj["state"] = state_obj;
		root["player"] = player_obj;

		bool ok = provider.process_json_payload(root, 15000);
		PT_CHECK(ok);
		PT_CHECK(emitted_events.size() == 4);
		PT_CHECK(emitted_events.back().type == core::GameEventType::Ace);
		PT_CHECK(emitted_events.back().subtype == "Ace");
		PT_CHECK(emitted_events.back().streak_count == 5);
	}

	// Payload 7: Round transition to Round 2 (resets kills streak)
	{
		QJsonObject root;
		QJsonObject auth;
		auth["token"] = "SECRET_TEST_TOKEN";
		root["auth"] = auth;

		QJsonObject map_obj;
		map_obj["round"] = 2;
		root["map"] = map_obj;

		QJsonObject player_obj;
		QJsonObject state_obj;
		state_obj["round_kills"] = 0;
		player_obj["state"] = state_obj;
		root["player"] = player_obj;

		bool ok = provider.process_json_payload(root, 20000);
		PT_CHECK(ok);
		PT_CHECK(emitted_events.size() == 4); // No new kill event emitted on reset
	}

	std::cout << "[PASS] CS2 GSI Parsing (Auth, SingleKill, MultiKill streaks, Ace, Round reset)" << std::endl;

	// SC-01: token generation, config file consistency, empty token rejection
	{
		std::string tok;
		PT_CHECK(core::CS2GameEventProvider::ensure_auth_token(tok));
		PT_CHECK(tok.size() == 32);
		PT_CHECK(tok.find_first_not_of("0123456789abcdef") == std::string::npos);
		const std::string kept = tok;
		PT_CHECK(!core::CS2GameEventProvider::ensure_auth_token(tok));
		PT_CHECK(tok == kept);
		PT_CHECK(core::CS2GameEventProvider::generate_auth_token() != kept);

		// Empty config token -> manager generates and stores one
		auto &data = Config::instance().data();
		const std::string saved_token = data.cs2_gsi_auth_token;
		data.cs2_gsi_auth_token.clear();
		const std::string generated = core::SmartClipManager::ensure_cs2_gsi_token();
		PT_CHECK(generated.size() == 32 && data.cs2_gsi_auth_token == generated);
		data.cs2_gsi_auth_token = saved_token;

		// cfg file: missing -> not current; installed -> current; other token -> stale -> rewritten
		const QString dir = QDir::tempPath() + "/playtape_gsi_test_" + QString::number(QDateTime::currentMSecsSinceEpoch());
		const std::string d = dir.toStdString();
		PT_CHECK(!core::CS2GameEventProvider::is_gsi_config_current(31337, kept, d));
		PT_CHECK(!core::CS2GameEventProvider::install_gsi_config(31337, "", d)); // empty token refused
		PT_CHECK(core::CS2GameEventProvider::install_gsi_config(31337, "oldtoken", d));
		PT_CHECK(!core::CS2GameEventProvider::is_gsi_config_current(31337, kept, d));
		PT_CHECK(core::CS2GameEventProvider::install_gsi_config(31337, kept, d));
		PT_CHECK(core::CS2GameEventProvider::is_gsi_config_current(31337, kept, d));
		PT_CHECK(!core::CS2GameEventProvider::is_gsi_config_current(31338, kept, d));
		// SC-07: turning CS2 Smart Clips off removes only PlayTape's own cfg file.
		{
			QFile other(dir + "/gamestate_integration_other_tool.cfg");
			PT_CHECK(other.open(QIODevice::WriteOnly));
			other.write("x");
		}
		PT_CHECK(core::CS2GameEventProvider::is_gsi_config_installed(d));
		PT_CHECK(core::CS2GameEventProvider::uninstall_gsi_config(d));
		PT_CHECK(!core::CS2GameEventProvider::is_gsi_config_installed(d));
		PT_CHECK(QFile::exists(dir + "/gamestate_integration_other_tool.cfg"));
		PT_CHECK(core::CS2GameEventProvider::uninstall_gsi_config(d)); // already gone: still OK
		QDir(dir).removeRecursively();

		// Provider without a token rejects everything, including token-less payloads
		core::CS2GameEventProvider no_token(31337, "");
		QJsonObject root;
		PT_CHECK(!no_token.process_json_payload(root, 1000));
		QJsonObject auth;
		auth["token"] = "";
		root["auth"] = auth;
		PT_CHECK(!no_token.process_json_payload(root, 1000));
		PT_CHECK(!no_token.is_connected());
		std::cout << "[PASS] SC-01 CS2 GSI token generation, cfg consistency, empty token rejection" << std::endl;
	}

	// SC-02: HTTP request split across 3 TCP chunks -> one complete body -> one event
	{
		using P = core::CS2GameEventProvider;
		core::CS2GameEventProvider chunked(31337, "CHUNK_TOKEN");
		std::vector<core::GameEvent> events;
		chunked.set_event_callback([&events](const core::GameEvent &ev) { events.push_back(ev); });

		// Establish round 1 with 0 kills first (no event)
		const QByteArray base = R"({"auth":{"token":"CHUNK_TOKEN"},"map":{"round":1,"phase":"live"},"player":{"state":{"round_kills":0,"round_killhs":0},"match_stats":{"kills":0}}})";
		PT_CHECK(chunked.process_json_payload(QJsonDocument::fromJson(base).object(), 1000));

		const QByteArray body = R"({"auth":{"token":"CHUNK_TOKEN"},"map":{"round":1,"phase":"live"},"player":{"state":{"round_kills":1,"round_killhs":0},"match_stats":{"kills":1}}})";
		const QByteArray request = "POST / HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\nContent-Length: " +
					   QByteArray::number(body.size()) + "\r\n\r\n" + body;
		const int a = 20, b = static_cast<int>(request.size()) - 15; // split inside headers and inside body
		QByteArray buffer;
		QByteArray out;
		buffer.append(request.left(a));
		PT_CHECK(P::try_extract_http_body(buffer, out) == P::HttpAssembleResult::Incomplete);
		buffer.append(request.mid(a, b - a));
		PT_CHECK(P::try_extract_http_body(buffer, out) == P::HttpAssembleResult::Incomplete);
		buffer.append(request.mid(b));
		PT_CHECK(P::try_extract_http_body(buffer, out) == P::HttpAssembleResult::Complete);
		PT_CHECK(out == body);
		PT_CHECK(buffer.isEmpty());
		PT_CHECK(chunked.process_json_payload(QJsonDocument::fromJson(out).object(), 2000));
		PT_CHECK(events.size() == 1);

		// Oversized Content-Length -> 413, malformed -> 400
		QByteArray huge = "POST / HTTP/1.1\r\nContent-Length: 999999999\r\n\r\n{";
		PT_CHECK(P::try_extract_http_body(huge, out) == P::HttpAssembleResult::TooLarge);
		QByteArray bad = "POST / HTTP/1.1\r\nContent-Length: abc\r\n\r\n{}";
		PT_CHECK(P::try_extract_http_body(bad, out) == P::HttpAssembleResult::BadRequest);
		QByteArray big_no_header(P::kMaxRequestBytes + 1, 'x');
		PT_CHECK(P::try_extract_http_body(big_no_header, out) == P::HttpAssembleResult::TooLarge);
		std::cout << "[PASS] SC-02 GSI HTTP request assembled from 3 chunks, size limits enforced" << std::endl;
	}
}

void test_lol_api_parsing()
{
	std::cout << "Testing LoL Live Client Data API Parser..." << std::endl;

	core::LoLGameEventProvider provider(1000);
	provider.set_active_player_name("Eryk");

	std::vector<core::GameEvent> emitted_events;
	provider.set_event_callback([&emitted_events](const core::GameEvent &ev) {
		emitted_events.push_back(ev);
	});

	// Payload with multiple events
	QJsonObject root;
	QJsonArray events_arr;

	// Event 0: GameStart (ignored)
	{
		QJsonObject ev;
		ev["EventID"] = 0;
		ev["EventName"] = "GameStart";
		events_arr.append(ev);
	}

	// Event 1: ChampionKill by local player
	{
		QJsonObject ev;
		ev["EventID"] = 1;
		ev["EventName"] = "ChampionKill";
		ev["KillerName"] = "Eryk";
		ev["VictimName"] = "EnemyMid";
		events_arr.append(ev);
	}

	// Event 2: ChampionKill by other player (ignored)
	{
		QJsonObject ev;
		ev["EventID"] = 2;
		ev["EventName"] = "ChampionKill";
		ev["KillerName"] = "EnemyTop";
		ev["VictimName"] = "AllyTop";
		events_arr.append(ev);
	}

	// Event 3: Multikill streak 2 (Double Kill)
	{
		QJsonObject ev;
		ev["EventID"] = 3;
		ev["EventName"] = "Multikill";
		ev["KillerName"] = "Eryk";
		ev["KillStreak"] = 2;
		events_arr.append(ev);
	}

	// Event 4: BaronKill stolen
	{
		QJsonObject ev;
		ev["EventID"] = 4;
		ev["EventName"] = "BaronKill";
		ev["KillerName"] = "Eryk";
		ev["Stolen"] = "True";
		events_arr.append(ev);
	}

	// Event 5: DragonKill (Ocean)
	{
		QJsonObject ev;
		ev["EventID"] = 5;
		ev["EventName"] = "DragonKill";
		ev["KillerName"] = "AllyJungler";
		ev["DragonType"] = "Water";
		events_arr.append(ev);
	}

	// Event 6: Team Ace
	{
		QJsonObject ev;
		ev["EventID"] = 6;
		ev["EventName"] = "Ace";
		ev["Acerer"] = "Eryk";
		events_arr.append(ev);
	}

	root["Events"] = events_arr;

	bool ok = provider.process_json_payload(root, 30000);
	PT_CHECK(ok);

	// We expect 5 events emitted:
	// Event 1 (ChampionKill), Event 3 (Multikill), Event 4 (BaronKill), Event 5 (DragonKill), Event 6 (Ace)
	PT_CHECK(emitted_events.size() == 5);
	PT_CHECK(emitted_events[0].subtype == "ChampionKill");
	PT_CHECK(emitted_events[1].subtype == "DoubleKill");
	PT_CHECK(emitted_events[2].subtype == "Baron");
	PT_CHECK(emitted_events[2].description.find("Kradzież") != std::string::npos);
	PT_CHECK(emitted_events[3].subtype == "Dragon");
	PT_CHECK(emitted_events[4].type == core::GameEventType::Ace);

	// Deduplication test: re-feeding the same payload should NOT emit anything new
	emitted_events.clear();
	provider.process_json_payload(root, 31000);
	PT_CHECK(emitted_events.empty());

	std::cout << "[PASS] LoL Live Client Data API Parsing (Player Filtering, MultiKill, Baron Steal, Dragon, Ace, Deduplication)" << std::endl;
}

void test_highlight_rules_engine()
{
	std::cout << "Testing Highlight Rules Engine..." << std::endl;

	auto &engine = core::HighlightRulesEngine::instance();
	engine.load_defaults();
	engine.reset_cooldowns();

	// Test 1: Match CS2 MultiKill
	core::GameEvent cs2_ev;
	cs2_ev.game_name = "Counter-Strike 2";
	cs2_ev.type = core::GameEventType::MultiKill;
	cs2_ev.subtype = "DoubleKill";
	cs2_ev.streak_count = 2;

	auto match1 = engine.evaluate_event(cs2_ev, 100000);
	PT_CHECK(match1.has_value());
	PT_CHECK(match1->id == "cs2_multikill");
	PT_CHECK(match1->priority == 8);

	// Test 2: Cooldown check — repeating identical evaluation within 5 seconds must return nullopt
	auto match2 = engine.evaluate_event(cs2_ev, 102000); // Only 2s later, cooldown is 20s
	PT_CHECK(!match2.has_value());

	// After cooldown passes (25s later = 125000)
	auto match3 = engine.evaluate_event(cs2_ev, 125000);
	PT_CHECK(match3.has_value());

	// Test 3: LoL Objective Match
	core::GameEvent lol_baron;
	lol_baron.game_name = "League of Legends";
	lol_baron.type = core::GameEventType::Objective;
	lol_baron.subtype = "Baron";
	lol_baron.streak_count = 1;

	auto match_baron = engine.evaluate_event(lol_baron, 130000);
	PT_CHECK(match_baron.has_value());
	PT_CHECK(match_baron->id == "lol_objective");
	PT_CHECK(match_baron->priority == 9);

	// Test 4: JSON serialization and deserialization
	QJsonObject json = engine.to_json();
	PT_CHECK(json.contains("rules"));
	core::HighlightRulesEngine engine2;
	engine2.from_json(json);
	PT_CHECK(engine2.get_all_rules().size() >= 8);

	std::cout << "[PASS] Highlight Rules Engine (Priority Matching, Cooldowns, JSON persistence)" << std::endl;
}

void test_smart_clip_scheduler()
{
	std::cout << "Testing Smart Clip Scheduler..." << std::endl;

	auto &sched = core::SmartClipScheduler::instance();
	sched.set_test_mode(true);
	sched.reset_session_count();
	sched.cancel_pending();

	core::HighlightRule rule;
	rule.id = "test_rule";
	rule.name = "Test Rule";
	rule.pre_roll_sec = 15;
	rule.post_roll_sec = 8;
	rule.cooldown_sec = 20;

	core::GameEvent ev1;
	ev1.game_name = "Counter-Strike 2";
	ev1.type = core::GameEventType::MultiKill;
	ev1.subtype = "DoubleKill";
	ev1.description = "CS2: Double Kill";
	ev1.priority = 7;
	ev1.streak_count = 2;

	// Event 1 scheduled at T = 10000ms
	bool ok1 = sched.schedule_event(ev1, rule, 10000);
	PT_CHECK(ok1);
	PT_CHECK(sched.has_pending_task());
	auto t1 = sched.current_task();
	PT_CHECK(t1.has_value());
	PT_CHECK(t1->deadline_ms == 10000 + 8000); // 18000
	PT_CHECK(t1->merged_events_count == 1);

	// Event 2 arrives at T = 14000ms (within 12s merge window)
	core::GameEvent ev2;
	ev2.game_name = "Counter-Strike 2";
	ev2.type = core::GameEventType::MultiKill;
	ev2.subtype = "TripleKill";
	ev2.description = "CS2: Triple Kill";
	ev2.priority = 8;
	ev2.streak_count = 3;

	bool ok2 = sched.schedule_event(ev2, rule, 14000);
	PT_CHECK(ok2);
	auto t2 = sched.current_task();
	PT_CHECK(t2.has_value());
	PT_CHECK(t2->merged_events_count == 2);
	PT_CHECK(t2->deadline_ms == 14000 + 8000); // extended to 22000
	PT_CHECK(t2->combined_description == "CS2: Triple Kill"); // Upgraded!

	// Force flush
	sched.force_flush();
	PT_CHECK(!sched.has_pending_task());
	PT_CHECK(sched.session_clip_count() == 1);

	std::cout << "[PASS] Smart Clip Scheduler (Deadline Timing, Event Merging, Force Flush)" << std::endl;
}

void test_clip_metadata_and_library_smart_integration()
{
	std::cout << "Testing ClipMetadata & ClipIndexManager Smart Clips Integration..." << std::endl;

	core::ClipMetadata clip;
	clip.id = "smart_clip_test_01";
	clip.file_path = "C:/PlayTape/SmartClip_2026.mp4";
	clip.file_name = "SmartClip_2026.mp4";
	clip.duration_seconds = 60.0;
	clip.is_smart_clip = true;
	clip.smart_event_type = "MultiKill";
	clip.smart_event_description = "CS2: Triple Kill";
	clip.smart_provider = "cs2_gsi";
	clip.highlight_marker_sec = 42.5;

	// Badge test
	std::string badge = clip.smart_clip_badge();
	PT_CHECK(badge.find("MultiKill") != std::string::npos);

	// JSON Roundtrip test
	QJsonObject json = clip.to_json();
	PT_CHECK(json["is_smart_clip"].toBool() == true);
	PT_CHECK(json["smart_event_type"].toString() == "MultiKill");
	PT_CHECK(json["highlight_marker_sec"].toDouble() == 42.5);

	core::ClipMetadata restored = core::ClipMetadata::from_json(json);
	PT_CHECK(restored.is_smart_clip == true);
	PT_CHECK(restored.smart_event_description == "CS2: Triple Kill");
	PT_CHECK(restored.highlight_marker_sec == 42.5);

	// ClipIndexManager source filter test
	auto &idx = core::ClipIndexManager::instance();
	idx.set_test_mode(true);

	core::ClipMetadata manual_clip;
	manual_clip.id = "manual_clip_01";
	manual_clip.file_path = "C:/PlayTape/Manual_2026.mp4";
	manual_clip.file_name = "Manual_2026.mp4";
	manual_clip.is_smart_clip = false;

	idx.add_or_update_clip(clip);
	idx.add_or_update_clip(manual_clip);

	core::ClipFilterOptions filter_all;
	filter_all.source_filter = core::ClipSourceFilter::All;
	auto all_clips = idx.get_filtered_clips(filter_all);
	PT_CHECK(all_clips.size() >= 2);

	core::ClipFilterOptions filter_smart;
	filter_smart.source_filter = core::ClipSourceFilter::SmartOnly;
	auto smart_clips = idx.get_filtered_clips(filter_smart);
	for (const auto &c : smart_clips) {
		PT_CHECK(c.is_smart_clip);
	}

	core::ClipFilterOptions filter_manual;
	filter_manual.source_filter = core::ClipSourceFilter::ManualOnly;
	auto manual_clips = idx.get_filtered_clips(filter_manual);
	for (const auto &c : manual_clips) {
		PT_CHECK(!c.is_smart_clip);
	}

	std::cout << "[PASS] ClipMetadata & ClipIndexManager Smart Clips Integration (JSON, Badges, Filters)" << std::endl;
}

void test_smart_clips_manager_end_to_end()
{
	std::cout << "Testing SmartClipManager End-to-End Simulation..." << std::endl;

	auto &mgr = core::SmartClipManager::instance();
	mgr.set_test_mode(true);
	mgr.initialize();

	// Ensure config has smart clips enabled for this test
	auto &cfg = playtape::Config::instance().data();
	bool orig_enabled = cfg.smart_clips_enabled;
	cfg.smart_clips_enabled = true;
	cfg.smart_cs2_enabled = true;
	cfg.smart_lol_enabled = true;

	// SC-04: the LoL provider is tied to an active League of Legends match session,
	// not to the client or Smart Clips being enabled.
	{
		playtape::GameSessionInfo lol_session;
		lol_session.identity.game_name = "League of Legends";
		lol_session.identity.exe_name = "League of Legends.exe";
		lol_session.state = playtape::GameSessionState::GameRunningForeground;
		mgr.handle_game_session_changed(lol_session);
		PT_CHECK(mgr.has_lol_session());
		PT_CHECK(!mgr.is_lol_running()); // test mode never opens a socket

		playtape::GameSessionInfo other_session;
		other_session.identity.game_name = "Counter-Strike 2";
		other_session.state = playtape::GameSessionState::GameRunningForeground;
		mgr.handle_game_session_changed(other_session);
		PT_CHECK(!mgr.has_lol_session());

		playtape::GameSessionInfo exited = lol_session;
		exited.state = playtape::GameSessionState::GameExited;
		mgr.handle_game_session_changed(exited);
		PT_CHECK(!mgr.has_lol_session());
	}

	// Earlier scheduler tests force-flushed tasks in test mode that never got a file.
	core::SmartClipScheduler::instance().clear_awaiting_saves();

	// Telemetry query check
	std::string status = mgr.combined_telemetry_status();
	PT_CHECK(!status.empty());

	// Simulate receiving CS2 Ace event
	core::GameEvent ace_ev;
	ace_ev.game_name = "Counter-Strike 2";
	ace_ev.type = core::GameEventType::Ace;
	ace_ev.subtype = "Ace";
	ace_ev.streak_count = 5;
	ace_ev.description = "CS2: As rundy (Ace 5K)";
	ace_ev.priority = 10;
	ace_ev.timestamp_ms = 500000;

	bool saved_callback_invoked = false;
	core::SmartClipScheduler::instance().set_clip_saved_listener(
		[&saved_callback_invoked](const std::string &path, const core::ScheduledClipTask &task) {
			saved_callback_invoked = true;
			PT_CHECK(task.combined_description == "CS2: As rundy (Ace 5K)");
		}
	);

	mgr.handle_game_event(ace_ev);

	// Check scheduler caught it
	PT_CHECK(core::SmartClipScheduler::instance().has_pending_task());

	// Simulate Replay save trigger
	core::SmartClipScheduler::instance().force_flush();

	// Simulate OBS finishing replay buffer save
	core::SmartClipScheduler::instance().on_replay_buffer_saved("C:/PlayTape/Replay_Ace_CS2.mp4");
	PT_CHECK(saved_callback_invoked);

	// Verify clip was registered in index as a Smart Clip
	auto registered = core::ClipIndexManager::instance().get_clip_by_path("C:/PlayTape/Replay_Ace_CS2.mp4");
	PT_CHECK(registered.has_value());
	PT_CHECK(registered->is_smart_clip == true);
	PT_CHECK(registered->smart_event_description == "CS2: As rundy (Ace 5K)");

	// Restore config
	cfg.smart_clips_enabled = orig_enabled;

	std::cout << "[PASS] SmartClipManager End-to-End Simulation" << std::endl;
}

// SC-08: Dota 2 GSI through the shared CS2 server, rules and cfg install.
std::string dota2_body(const std::string &token, int appid, const std::string &match, int kills, int deaths)
{
	return "{\"provider\":{\"name\":\"Dota 2\",\"appid\":" + std::to_string(appid) + "},\"auth\":{\"token\":\"" +
	       token + "\"},\"map\":{\"matchid\":\"" + match +
	       "\",\"game_state\":\"DOTA_GAMERULES_STATE_GAME_IN_PROGRESS\"},\"player\":{\"kills\":" +
	       std::to_string(kills) + ",\"deaths\":" + std::to_string(deaths) + "}}";
}

void test_dota2_gsi()
{
	std::cout << "Testing Dota 2 Game State Integration (SC-08)..." << std::endl;
	core::Dota2GameEventProvider dota("DOTA_TOKEN");
	std::vector<core::GameEvent> events;
	dota.set_event_callback([&events](const core::GameEvent &ev) { events.push_back(ev); });

	// Not started, wrong token, wrong appid, empty token: rejected.
	PT_CHECK(!dota.process_body(dota2_body("DOTA_TOKEN", 570, "m1", 0, 0), 1000));
	PT_CHECK(dota.start());
	PT_CHECK(!dota.process_body(dota2_body("WRONG", 570, "m1", 0, 0), 1000));
	PT_CHECK(!dota.process_body(dota2_body("DOTA_TOKEN", 730, "m1", 0, 0), 1000));
	PT_CHECK(!dota.process_body("not json", 1000));
	PT_CHECK(!dota.is_connected());

	PT_CHECK(dota.process_body(dota2_body("DOTA_TOKEN", 570, "m1", 2, 1), 1000)); // baseline
	PT_CHECK(events.empty());
	PT_CHECK(dota.process_body(dota2_body("DOTA_TOKEN", 570, "m1", 3, 1), 5000));
	PT_CHECK(dota.process_body(dota2_body("DOTA_TOKEN", 570, "m1", 4, 2), 9000));
	PT_CHECK(events.size() == 3);
	if (events.size() == 3) {
		PT_CHECK(events[0].game_name == "Dota 2" && events[0].type == core::GameEventType::Kill);
		PT_CHECK(events[1].type == core::GameEventType::MultiKill && events[1].streak_count == 2 &&
			 events[1].subtype == "DoubleKill" && events[1].provider_name == "dota2_gsi");
		PT_CHECK(events[2].type == core::GameEventType::Death);

		// Default rules: the double kill is clipped, a single kill and a death are not.
		core::HighlightRulesEngine engine;
		engine.load_defaults();
		PT_CHECK(!engine.evaluate_event(events[0], 10000).has_value());
		const auto rule = engine.evaluate_event(events[1], 10000);
		PT_CHECK(rule.has_value() && rule->id == "dota2_multikill");
		PT_CHECK(!engine.evaluate_event(events[2], 10000).has_value());
	}
	dota.stop();
	PT_CHECK(!dota.process_body(dota2_body("DOTA_TOKEN", 570, "m1", 9, 2), 20000));

	// The CS2 server forwards appid 570 and keeps it out of the CS2 state.
	core::CS2GameEventProvider cs2(31337, "DOTA_TOKEN");
	std::vector<core::GameEvent> cs2_events;
	cs2.set_event_callback([&cs2_events](const core::GameEvent &ev) { cs2_events.push_back(ev); });
	int forwarded = 0;
	cs2.set_dota2_forwarder([&forwarded](std::string_view) {
		++forwarded;
		return true;
	});
	PT_CHECK(cs2.dispatch_gsi_body(dota2_body("DOTA_TOKEN", 570, "m1", 5, 0)));
	PT_CHECK(forwarded == 1 && !cs2.is_connected() && cs2_events.empty());
	const std::string cs2_kill = "{\"provider\":{\"appid\":730},\"auth\":{\"token\":\"DOTA_TOKEN\"},"
				     "\"map\":{\"round\":1},\"round\":{\"phase\":\"live\"},"
				     "\"player\":{\"state\":{\"round_kills\":1}}}";
	PT_CHECK(cs2.dispatch_gsi_body(cs2_kill));
	PT_CHECK(forwarded == 1 && cs2.is_connected() && cs2_events.size() == 1);
	PT_CHECK(!cs2.dispatch_gsi_body("not json"));
	cs2.set_dota2_forwarder(nullptr);
	PT_CHECK(cs2.dispatch_gsi_body(dota2_body("DOTA_TOKEN", 570, "m1", 6, 0))); // ignored, still 200

	// cfg install/remove in a folder with Polish letters; never with an empty token.
	const QString dir = QDir::tempPath() + "/playtape_sc08_ąćęłńóśźż_" + QString::number(QDateTime::currentMSecsSinceEpoch()) +
			    "/gamestate_integration";
	const std::string dir_utf8 = dir.toStdString();
	PT_CHECK(!core::Dota2GameEventProvider::install_gsi_config(31337, "", dir_utf8));
	PT_CHECK(!core::Dota2GameEventProvider::is_gsi_config_installed(dir_utf8));
	PT_CHECK(core::Dota2GameEventProvider::install_gsi_config(31338, "TOKEN_SC08", dir_utf8));
	PT_CHECK(core::Dota2GameEventProvider::is_gsi_config_installed(dir_utf8));
	QFile cfg(dir + "/gamestate_integration_playtape.cfg");
	PT_CHECK(cfg.open(QIODevice::ReadOnly));
	const QString content = QString::fromUtf8(cfg.readAll());
	cfg.close();
	PT_CHECK(content.contains("http://127.0.0.1:31338/") && content.contains("TOKEN_SC08") &&
		 content.contains("\"player\""));
	PT_CHECK(core::Dota2GameEventProvider::uninstall_gsi_config(dir_utf8));
	PT_CHECK(!core::Dota2GameEventProvider::is_gsi_config_installed(dir_utf8));
	QDir(QFileInfo(dir).absolutePath()).removeRecursively();
	std::cout << "  [PASS] Dota 2 GSI: auth, events, rules, shared server, cfg (SC-08)" << std::endl;
}

void run_smart_clips_tests()
{
	std::cout << "\n========================================" << std::endl;
	std::cout << "RUNNING SMART CLIPS & EVENT TESTS (M4-B)" << std::endl;
	std::cout << "========================================" << std::endl;

	test_cs2_gsi_parsing();
	test_lol_api_parsing();
	test_dota2_gsi();
	test_highlight_rules_engine();
	test_smart_clip_scheduler();
	test_clip_metadata_and_library_smart_integration();
	test_smart_clips_manager_end_to_end();

	std::cout << "All Smart Clips & Event tests PASSED!" << std::endl;
}

} // namespace playtape::tests
