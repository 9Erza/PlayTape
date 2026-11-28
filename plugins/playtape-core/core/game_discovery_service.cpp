#include "game_discovery_service.hpp"
#include "config.hpp"
#include "playtape/logic/user_games.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
#include "logger.hpp"
#include "main_thread.hpp"

namespace playtape {

GameDiscoveryService &GameDiscoveryService::instance()
{
	static GameDiscoveryService s_instance;
	return s_instance;
}

GameDiscoveryService::GameDiscoveryService()
{
}

GameDiscoveryService::~GameDiscoveryService()
{
	shutdown();
}

bool GameDiscoveryService::initialize()
{
	if (initialized_.load()) {
		Logger::warning("GameDiscoveryService already initialized.");
		return true;
	}

	Logger::info("Initializing PlayTape GameDiscoveryService...");

	catalog_.initialize();
	apply_user_lists();

	stop_reconciliation_.store(false);
	reconciliation_thread_ = std::thread(&GameDiscoveryService::reconciliation_thread_proc, this);

	bool monitor_ok = monitor_.start([this](const platform::ForegroundWindowEvent &evt) {
		handle_foreground_event(evt);
	});

	if (!monitor_ok) {
		Logger::error("Failed to start GameProcessMonitor. Game discovery unavailable.");
		std::lock_guard<std::mutex> lock(state_mutex_);
		active_session_.state = GameSessionState::DetectionUnavailable;
		return false;
	}

	initialized_.store(true);
	Logger::info("GameDiscoveryService initialized successfully.");
	return true;
}

void GameDiscoveryService::shutdown()
{
	if (!initialized_.load()) {
		return;
	}

	Logger::info("Shutting down GameDiscoveryService...");
	initialized_.store(false);

	monitor_.stop();

	stop_reconciliation_.store(true);
	reconciliation_cv_.notify_all();

	if (reconciliation_thread_.joinable()) {
		reconciliation_thread_.join();
	}

	{
		std::lock_guard<std::mutex> lock(state_mutex_);
		active_session_.reset();
		current_candidate_.clear();
	}

	{
		std::lock_guard<std::mutex> lock(listeners_mutex_);
		listeners_.clear();
	}

	Logger::info("GameDiscoveryService shut down cleanly.");
}

GameSessionInfo GameDiscoveryService::current_session() const
{
	std::lock_guard<std::mutex> lock(state_mutex_);
	return active_session_;
}

GameIdentity GameDiscoveryService::current_candidate() const
{
	std::lock_guard<std::mutex> lock(state_mutex_);
	return current_candidate_;
}

void GameDiscoveryService::add_session_listener(void *subscriber, SessionStateCallback callback)
{
	std::lock_guard<std::mutex> lock(listeners_mutex_);
	listeners_[subscriber] = std::move(callback);
}

void GameDiscoveryService::remove_session_listener(void *subscriber)
{
	std::lock_guard<std::mutex> lock(listeners_mutex_);
	listeners_.erase(subscriber);
}

void GameDiscoveryService::notify_listeners(const GameSessionInfo &session)
{
	// R-04: listeners always run on the main thread; the session is copied into the task.
	core::post_to_main([this, session]() { deliver_to_listeners(session); });
}

void GameDiscoveryService::deliver_to_listeners(const GameSessionInfo &session)
{
	std::unordered_map<void *, SessionStateCallback> callbacks;
	{
		std::lock_guard<std::mutex> lock(listeners_mutex_);
		callbacks = listeners_;
	}

	for (const auto &[key, cb] : callbacks) {
		if (cb) {
			cb(session);
		}
	}
}

void GameDiscoveryService::trigger_process_event(const platform::ForegroundWindowEvent &evt)
{
	handle_foreground_event(evt);
}

void GameDiscoveryService::handle_foreground_event(const platform::ForegroundWindowEvent &evt)
{
	bool notify = false;
	GameSessionInfo session_to_notify;

	{
		std::lock_guard<std::mutex> lock(state_mutex_);

		// 1. Check if process is excluded
		if (catalog_.is_excluded(evt.exe_path, evt.exe_name)) {
			if (active_session_.has_active_game()) {
				if (active_session_.state == GameSessionState::GameRunningForeground) {
					active_session_.set_state(GameSessionState::GameRunningBackground);
					Logger::debug("Foreground switched to excluded app '" + evt.exe_name +
					             "'. Active game '" + active_session_.identity.game_name +
					             "' moved to background.");
					notify = true;
				}
			} else if (active_session_.state == GameSessionState::Candidate) {
				active_session_.reset();
				current_candidate_.clear();
				notify = true;
			}
			session_to_notify = active_session_;
		} else {
			// 2. Check if process matches a game in catalog
			GameIdentity matched;
			if (catalog_.match_game(evt.exe_path, evt.exe_name, evt.window_title, matched, evt.package_family)) {
				matched.pid = evt.pid;
				matched.creation_time = evt.creation_time;
				matched.exe_path = evt.exe_path;
				matched.exe_name = evt.exe_name;
				matched.window_title = evt.window_title;
				matched.window_class = evt.window_class;
				matched.window_handle = reinterpret_cast<uintptr_t>(evt.hwnd);

				if (active_session_.has_active_game()) {
					if (active_session_.identity.matches_process(evt.pid, evt.creation_time)) {
						if (active_session_.state == GameSessionState::GameRunningBackground) {
							active_session_.set_state(GameSessionState::GameRunningForeground);
							Logger::info("Game '" + active_session_.identity.game_name +
							             "' returned to foreground.");
							notify = true;
						}
					} else {
						// Different game switched to foreground!
						Logger::info("Switching active game from '" + active_session_.identity.game_name +
						             "' to '" + matched.game_name + "'.");
						active_session_.start(matched);
						current_candidate_.clear();
						reconciliation_cv_.notify_all();
						notify = true;
					}
				} else {
					// Fresh game session started
					Logger::info("Game detected: '" + matched.game_name +
					             "' (PID " + std::to_string(matched.pid) +
					             ", Source: " + game_source_to_string(matched.source) + ")");
					active_session_.start(matched);
					current_candidate_.clear();
					reconciliation_cv_.notify_all();
					notify = true;
				}
				session_to_notify = active_session_;
			} else {
				// 3. Unrecognized candidate
				GameIdentity candidate;
				candidate.pid = evt.pid;
				candidate.creation_time = evt.creation_time;
				candidate.exe_path = evt.exe_path;
				candidate.exe_name = evt.exe_name;
				candidate.game_name = evt.window_title.empty() ? evt.exe_name : evt.window_title;
				candidate.window_title = evt.window_title;
				candidate.window_class = evt.window_class;
				candidate.window_handle = reinterpret_cast<uintptr_t>(evt.hwnd);
				candidate.source = GameSource::UnknownCandidate;
				current_candidate_ = candidate;
#ifdef _WIN32
				// D-01a: remember unknown apps that run full screen so the user can mark them as games.
				RECT wr{};
				MONITORINFO mi{};
				mi.cbSize = sizeof(mi);
				// No title bar: maximized normal windows also cover the monitor, games do not have a caption.
				if (evt.hwnd && !(GetWindowLongW(evt.hwnd, GWL_STYLE) & WS_CAPTION) && GetWindowRect(evt.hwnd, &wr) &&
				    GetMonitorInfoW(MonitorFromWindow(evt.hwnd, MONITOR_DEFAULTTONEAREST), &mi) &&
				    logic::covers_monitor(logic::Rect{wr.left, wr.top, wr.right, wr.bottom},
							  logic::Rect{mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right,
								      mi.rcMonitor.bottom})) {
					pending_unknown_ = candidate;
					last_candidate_event_ = evt;
				}
#endif

				if (active_session_.has_active_game()) {
					if (active_session_.state == GameSessionState::GameRunningForeground) {
						active_session_.set_state(GameSessionState::GameRunningBackground);
						Logger::debug("Candidate '" + evt.exe_name + "' focused. Game '" +
						             active_session_.identity.game_name + "' in background.");
						notify = true;
					}
				} else {
					active_session_.state = GameSessionState::Candidate;
					active_session_.identity = candidate;
					notify = true;
				}
				session_to_notify = active_session_;
			}
		}
	}

	if (notify) {
		notify_listeners(session_to_notify);
	}
}

void GameDiscoveryService::apply_user_lists()
{
	const auto &cfg = Config::instance().data();
	for (const auto &[exe, name] : logic::parse_user_games(cfg.user_games)) {
		catalog_.add_manual_game(name, L"", exe);
	}
	for (const auto &exe : logic::parse_exe_list(cfg.never_record_exes)) {
		catalog_.add_custom_exclusion(exe);
	}
}

GameIdentity GameDiscoveryService::pending_unknown_game() const
{
	std::lock_guard<std::mutex> lock(state_mutex_);
	return pending_unknown_;
}

bool GameDiscoveryService::mark_candidate_as_game()
{
	platform::ForegroundWindowEvent evt;
	std::string name;
	{
		std::lock_guard<std::mutex> lock(state_mutex_);
		if (pending_unknown_.exe_name.empty()) {
			return false;
		}
		evt = last_candidate_event_;
		name = pending_unknown_.window_title.empty() ? pending_unknown_.exe_name : pending_unknown_.window_title;
		pending_unknown_.clear();
	}
	Config::instance().update([&](ConfigData &d) { d.user_games = logic::add_user_game(d.user_games, evt.exe_name, name); });
	catalog_.add_manual_game(name, L"", logic::lower_ascii(evt.exe_name));
	Logger::info("D-01a: '" + evt.exe_name + "' marked as a game ('" + name + "').");
	handle_foreground_event(evt); // now matches the manual entry and starts a session
	return true;
}

bool GameDiscoveryService::ignore_candidate()
{
	std::string exe;
	GameSessionInfo to_notify;
	bool notify = false;
	{
		std::lock_guard<std::mutex> lock(state_mutex_);
		exe = pending_unknown_.exe_name;
		if (exe.empty()) {
			return false;
		}
		pending_unknown_.clear();
		current_candidate_.clear();
		if (active_session_.state == GameSessionState::Candidate) {
			active_session_.reset();
			notify = true;
			to_notify = active_session_;
		}
	}
	Config::instance().update([&](ConfigData &d) { d.never_record_exes = logic::add_exe(d.never_record_exes, exe); });
	catalog_.add_custom_exclusion(logic::lower_ascii(exe));
	Logger::info("D-01a: '" + exe + "' will never be recorded.");
	if (notify) {
		notify_listeners(to_notify);
	}
	return true;
}

void GameDiscoveryService::reconciliation_thread_proc()
{
	while (!stop_reconciliation_.load()) {
		std::unique_lock<std::mutex> lock(state_mutex_);

		if (!active_session_.has_active_game()) {
			reconciliation_cv_.wait(lock, [this]() {
				return stop_reconciliation_.load() || active_session_.has_active_game();
			});
		} else {
			reconciliation_cv_.wait_for(lock, std::chrono::milliseconds(1500), [this]() {
				return stop_reconciliation_.load();
			});
		}

		if (stop_reconciliation_.load()) {
			break;
		}

		if (active_session_.has_active_game()) {
			uint32_t pid = active_session_.identity.pid;
			uint64_t creation_time = active_session_.identity.creation_time;
			std::string game_name = active_session_.identity.game_name;

			lock.unlock();
			bool alive = platform::GameProcessMonitor::is_process_alive(pid, creation_time);
			lock.lock();

			if (!alive && active_session_.has_active_game() && active_session_.identity.pid == pid) {
				Logger::info("Game process '" + game_name + "' (PID " + std::to_string(pid) +
				             ") has terminated. Session duration: " + active_session_.duration_formatted());
				active_session_.set_state(GameSessionState::GameExited);
				GameSessionInfo exit_info = active_session_;
				lock.unlock();

				notify_listeners(exit_info);

				// Keep GameExited visible for 1 s before NotRunning (R-04: timer on the main
				// thread instead of sleeping the reconciliation thread).
				core::post_to_main_delayed(1000, [this, pid]() { finish_exit_transition(pid); });

				lock.lock();
			}
		}
	}
}

void GameDiscoveryService::finish_exit_transition(uint32_t pid)
{
	GameSessionInfo reset_info;
	{
		std::lock_guard<std::mutex> lock(state_mutex_);
		if (active_session_.state != GameSessionState::GameExited || active_session_.identity.pid != pid) {
			return; // a new game started meanwhile
		}
		active_session_.reset();
		reset_info = active_session_;
	}
	deliver_to_listeners(reset_info);
}

} // namespace playtape
