#pragma once

#include "game_event.hpp"
#include "highlight_rules.hpp"
#include <QObject>
#include <QTimer>
#include <string>
#include <mutex>
#include <deque>
#include <optional>
#include <functional>

namespace playtape::core {

struct ScheduledClipTask {
	GameEvent primary_event;
	HighlightRule rule;
	int64_t event_time_ms = 0;       // Initial event time
	int64_t last_event_time_ms = 0;  // Latest event time merged
	int64_t deadline_ms = 0;         // When save should execute
	int merged_events_count = 1;
	std::string combined_description;
	double calculated_marker_sec = -1.0;
};

using SmartClipSavedListener = std::function<void(const std::string &path, const ScheduledClipTask &task)>;

class SmartClipScheduler : public QObject {
	Q_OBJECT

public:
	static SmartClipScheduler &instance();

	explicit SmartClipScheduler(QObject *parent = nullptr);
	~SmartClipScheduler() override;

	void set_test_mode(bool test) { test_mode_ = test; }
	bool is_test_mode() const { return test_mode_; }

	// Schedules or merges an event
	bool schedule_event(const GameEvent &event, const HighlightRule &rule, int64_t now_ms = 0);

	// Query scheduler state
	bool has_pending_task() const;
	std::optional<ScheduledClipTask> current_task() const;
	int session_clip_count() const { return session_clip_count_; }
	void reset_session_count() { session_clip_count_ = 0; }

	// Cancel any pending scheduled clip
	void cancel_pending();

	// Drop save requests still waiting for their file (e.g. the save never happened)
	void clear_awaiting_saves();

	// Manual trigger for testing / immediate execution
	void force_flush();

	// Called when a replay buffer file has just finished saving
	void on_replay_buffer_saved(const std::string &saved_file_path);

	// Listener for testing and telemetry
	void set_clip_saved_listener(SmartClipSavedListener listener);

private slots:
	void on_tick();

private:
	void execute_save(const ScheduledClipTask &task);

	bool test_mode_ = false;
	int session_clip_count_ = 0;
	QTimer *tick_timer_ = nullptr;
	mutable std::mutex mutex_;
	std::optional<ScheduledClipTask> pending_task_;
	std::deque<ScheduledClipTask> awaiting_file_tags_;
	SmartClipSavedListener saved_listener_;
};

} // namespace playtape::core
