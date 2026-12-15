#include "playtape/logic/capture_tick.hpp"

namespace playtape::logic {

FramelessAction decide_frameless_action(const FramelessInput &input)
{
	if (input.fallback_due) return FramelessAction::FallbackToWindowCapture;
	if (input.retry_count <= kFramelessGraceTicks) return FramelessAction::Connecting;
	if (!input.game_capture) return FramelessAction::MinimizedHint;
	return input.counter_strike ? FramelessAction::CounterStrikeHint : FramelessAction::AntiCheatHint;
}

bool needs_auto_fit(const AutoFitInput &input)
{
	if (input.manual_aspect) return false;
	if (!input.auto_fit_enabled) return false;
	if (input.last_width != input.width) return true;
	if (input.last_height != input.height) return true;
	return !input.was_hooked;
}

bool capture_lost_notice_due(int64_t now_sec, int64_t last_notice_sec)
{
	return now_sec - last_notice_sec >= kCaptureLostDebounceSec;
}

} // namespace playtape::logic
