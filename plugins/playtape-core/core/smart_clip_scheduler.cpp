#include "smart_clip_scheduler.hpp"
#include "config.hpp"
#include "replay_controller.hpp"
#include "clip_index_manager.hpp"
#include "notification_manager.hpp"
#include "logger.hpp"

#include <chrono>
#include <algorithm>
#include <filesystem>
#include <QFileInfo>

namespace playtape::core {

SmartClipScheduler &SmartClipScheduler::instance()
{
	static SmartClipScheduler scheduler;
	return scheduler;
}

SmartClipScheduler::SmartClipScheduler(QObject *parent)
	: QObject(parent)
{
	tick_timer_ = new QTimer(this);
	connect(tick_timer_, &QTimer::timeout, this, &SmartClipScheduler::on_tick);
}

SmartClipScheduler::~SmartClipScheduler()
{
	if (tick_timer_) {
		tick_timer_->stop();
	}
}

bool SmartClipScheduler::has_pending_task() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return pending_task_.has_value();
}

std::optional<ScheduledClipTask> SmartClipScheduler::current_task() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return pending_task_;
}

void SmartClipScheduler::cancel_pending()
{
	std::lock_guard<std::mutex> lock(mutex_);
	pending_task_.reset();
	if (tick_timer_) {
		tick_timer_->stop();
	}
}

void SmartClipScheduler::force_flush()
{
	std::optional<ScheduledClipTask> task_to_run;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (pending_task_.has_value()) {
			task_to_run = pending_task_;
			pending_task_.reset();
			if (tick_timer_) {
				tick_timer_->stop();
			}
		}
	}

	if (task_to_run.has_value()) {
		execute_save(*task_to_run);
	}
}

void SmartClipScheduler::set_clip_saved_listener(SmartClipSavedListener listener)
{
	std::lock_guard<std::mutex> lock(mutex_);
	saved_listener_ = std::move(listener);
}

bool SmartClipScheduler::schedule_event(const GameEvent &event, const HighlightRule &rule, int64_t now_ms)
{
	if (now_ms <= 0) {
		now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::system_clock::now().time_since_epoch()).count();
	}

	const auto &cfg = Config::instance().data();
	if (!cfg.smart_clips_active() && !test_mode_) {
		return false;
	}

	if (session_clip_count_ >= static_cast<int>(cfg.smart_clip_max_per_session) && !test_mode_) {
		Logger::warning("SmartClipScheduler: Session limit reached (" + std::to_string(cfg.smart_clip_max_per_session) + ")");
		return false;
	}

	// Disk threshold check
	if (!test_mode_ && !cfg.recordings_path.empty()) {
		try {
			std::error_code ec;
			auto space = std::filesystem::space(cfg.recordings_path, ec);
			if (!ec && space.available < 500 * 1024 * 1024) { // Less than 500MB free
				Logger::error("SmartClipScheduler: Insufficient disk space (< 500MB), aborting smart clip save");
				return false;
			}
		} catch (...) {
			// Ignore filesystem query exception
		}
	}

	int post_roll = rule.post_roll_sec > 0 ? rule.post_roll_sec : cfg.smart_clip_post_roll_seconds;
	int64_t deadline = now_ms + (static_cast<int64_t>(post_roll) * 1000);

	std::lock_guard<std::mutex> lock(mutex_);

	if (pending_task_.has_value()) {
		int64_t merge_window_ms = static_cast<int64_t>(cfg.smart_clip_merge_window_seconds) * 1000;
		if (now_ms - pending_task_->last_event_time_ms <= merge_window_ms) {
			// Merge into existing task
			pending_task_->merged_events_count++;
			pending_task_->last_event_time_ms = now_ms;
			pending_task_->deadline_ms = std::max(pending_task_->deadline_ms, deadline);

			// Upgrade description and priority if newer event is stronger
			if (event.priority > pending_task_->primary_event.priority || event.streak_count > pending_task_->primary_event.streak_count) {
				pending_task_->primary_event = event;
				pending_task_->rule = rule;
				pending_task_->combined_description = event.description;
			}

			Logger::info("SmartClipScheduler: Merged event into active task. Merged count: " +
			             std::to_string(pending_task_->merged_events_count) + ", new deadline in " +
			             std::to_string((pending_task_->deadline_ms - now_ms) / 1000) + "s");
			return true;
		}
	}

	// Schedule fresh task
	ScheduledClipTask task;
	task.primary_event = event;
	task.rule = rule;
	task.event_time_ms = now_ms;
	task.last_event_time_ms = now_ms;
	task.deadline_ms = deadline;
	task.merged_events_count = 1;
	task.combined_description = event.description;
	task.calculated_marker_sec = -1.0;

	pending_task_ = task;

	if (tick_timer_ && !tick_timer_->isActive()) {
		tick_timer_->start(200);
	}

	Logger::info("SmartClipScheduler: Scheduled new task for event '" + event.description +
	             "', waiting post-roll " + std::to_string(post_roll) + "s");
	return true;
}

void SmartClipScheduler::on_tick()
{
	int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();

	std::optional<ScheduledClipTask> task_to_run;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (pending_task_.has_value() && now_ms >= pending_task_->deadline_ms) {
			task_to_run = pending_task_;
			pending_task_.reset();
			if (tick_timer_) {
				tick_timer_->stop();
			}
		}
	}

	if (task_to_run.has_value()) {
		execute_save(*task_to_run);
	}
}

void SmartClipScheduler::execute_save(const ScheduledClipTask &task)
{
	session_clip_count_++;
	Logger::info("SmartClipScheduler: Executing save for '" + task.combined_description +
	             "' (session count: " + std::to_string(session_clip_count_) + ")");

	{
		std::lock_guard<std::mutex> lock(mutex_);
		awaiting_file_tags_.push_back(task);
		if (awaiting_file_tags_.size() > 10) {
			awaiting_file_tags_.pop_front();
		}
	}

	if (test_mode_) {
		Logger::info("SmartClipScheduler: [TEST MODE] Simulated replay save request");
		return;
	}

	// Trigger real Replay Buffer save
	bool ok = playtape::ReplayController::instance().RequestSaveReplay("smart_clip");
	if (!ok) {
		// No save will produce a file for this tag; drop it so the next (e.g. manual) save
		// is not mislabelled as this smart clip.
		{
			std::lock_guard<std::mutex> lock(mutex_);
			if (!awaiting_file_tags_.empty()) {
				awaiting_file_tags_.pop_back();
			}
		}
		Logger::warning("SmartClipScheduler: ReplayController::RequestSaveReplay returned false (buffer not active?)");
	}
}

void SmartClipScheduler::clear_awaiting_saves()
{
	std::lock_guard<std::mutex> lock(mutex_);
	awaiting_file_tags_.clear();
}

void SmartClipScheduler::on_replay_buffer_saved(const std::string &saved_file_path)
{
	ScheduledClipTask task;
	bool has_task = false;

	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (!awaiting_file_tags_.empty()) {
			task = awaiting_file_tags_.front();
			awaiting_file_tags_.pop_front();
			has_task = true;
		}
	}

	if (!has_task) {
		// Not triggered by SmartClip, regular manual replay
		return;
	}

	// Calculate highlight marker offset inside clip
	int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();

	// The highlight event occurred this long before the save; the clip duration is probed later (PERF-03).
	const double elapsed_sec = static_cast<double>(now_ms - task.event_time_ms) / 1000.0;

	GameIdentity identity;
	identity.game_name = task.primary_event.game_name;

	ClipIndexManager::instance().register_smart_clip(
		saved_file_path,
		identity,
		SmartClipEvent{task.primary_event.type_to_string(), task.combined_description,
			       task.primary_event.provider_name, task.rule.id, task.event_time_ms}
	);
	ClipIndexManager::instance().when_probed(saved_file_path, [elapsed_sec](const ClipMetadata &probed) {
		const double duration = probed.duration_seconds > 0.0 ? probed.duration_seconds : 60.0;
		ClipMetadata marked = probed;
		marked.highlight_marker_sec = std::clamp(duration - elapsed_sec, 0.0, duration);
		ClipIndexManager::instance().add_or_update_clip(marked);
		Logger::info("SmartClipScheduler: Smart Clip marker at " + std::to_string(marked.highlight_marker_sec) +
		             "s: " + probed.file_path);
	});

	Logger::info("SmartClipScheduler: Registered Smart Clip: " + saved_file_path +
	             " [event: " + task.combined_description + "]");

	NotificationManager::instance().notify_smart_clip_saved(task.combined_description, saved_file_path);

	SmartClipSavedListener cb;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		cb = saved_listener_;
	}
	if (cb) {
		cb(saved_file_path, task);
	}
}

} // namespace playtape::core
