// PERF-04 / P-02 / M3-E: resource throttling of PlayTapeWorkspace while the window is hidden in the
// tray or minimized (status timer, audio meters, OBS preview). Moved out of playtape_workspace.cpp.

#include "playtape_workspace.hpp"
#include "frontend/minimize_power_save.hpp"
#include "audio_mixer_card.hpp"
#include "clip_editor_widget.hpp"
#include "clip_library_widget.hpp"
#include "../core/logger.hpp"

#include <QStackedWidget>
#include <QTimer>

#include <utility>

namespace playtape::frontend {

void PlayTapeWorkspace::setup_minimize_power_save()
{
	MinimizePowerSave::Actions actions;
	actions.suspend = [this]() { suspend_for_minimize(); };
	actions.resume = [this]() { resume_from_minimize(); };
	m_minimize_power_save = new MinimizePowerSave(m_refresh_timer, std::move(actions), this);
}

void PlayTapeWorkspace::suspend_for_minimize()
{
	m_preview_before_minimize = is_preview_display_enabled();
	if (m_preview_before_minimize) {
		set_preview_display_enabled(false);
	}
	if (auto *mixer = audio_mixer()) {
		mixer->set_meter_updates_enabled(false);
	}
	if (auto *library = clip_library()) {
		library->suspend_previews();
	}
}

void PlayTapeWorkspace::resume_from_minimize()
{
	if (auto *library = clip_library()) {
		library->resume_previews();
	}
	if (auto *mixer = audio_mixer()) {
		mixer->set_meter_updates_enabled(!isHidden() && m_view_stack &&
						 (m_view_stack->currentIndex() == static_cast<int>(WorkspaceTab::Studio) || m_view_stack->currentIndex() == static_cast<int>(WorkspaceTab::Mixer)));
	}
	if (std::exchange(m_preview_before_minimize, false)) {
		set_preview_display_enabled(true);
	}
	refresh_status();
}

void PlayTapeWorkspace::watch_window_for_power_save(QWidget *window)
{
	if (m_minimize_power_save) {
		m_minimize_power_save->watch(window);
	}
}

void PlayTapeWorkspace::on_window_hidden_to_tray()
{
	Logger::info("PlayTapeWorkspace: Window hidden to tray, enabling resource throttling.");
	m_preview_before_minimize = false; // like before PERF-04: the tray does not bring the preview back
	if (!isHidden()) {
		set_preview_display_enabled(false);
	}
	if (auto *mixer = audio_mixer()) {
		mixer->set_meter_updates_enabled(false);
	}
	if (m_clip_editor_widget) {
		m_clip_editor_widget->unload_clip();
	}
	if (m_refresh_timer && m_refresh_timer->isActive()) {
		m_refresh_timer->stop(); // P-02: no periodic UI wakeups while hidden in the tray
	}
}

void PlayTapeWorkspace::on_window_restored_from_tray()
{
	Logger::info("PlayTapeWorkspace: Window restored from tray, restoring standard UI timers.");
	if (auto *mixer = audio_mixer()) {
		mixer->set_meter_updates_enabled(!isHidden() && m_view_stack &&
			(m_view_stack->currentIndex() == static_cast<int>(WorkspaceTab::Studio) || m_view_stack->currentIndex() == static_cast<int>(WorkspaceTab::Mixer)));
	}
	if (m_refresh_timer) {
		m_refresh_timer->setInterval(1000); // Restore normal 1 Hz refresh
		if (!m_refresh_timer->isActive()) {
			m_refresh_timer->start();
		}
	}
	refresh_status();
}

} // namespace playtape::frontend
