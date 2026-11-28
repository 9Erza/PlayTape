#pragma once

// UX-09: localized replay status texts shared by the header and the Games view.
// Hotkeys always come from HotkeyManager, never from literals.

#include "core/config.hpp"
#include "core/hotkey_manager.hpp"
#include "core/replay_controller.hpp"
#include "core/service_manager.hpp"
#include "frontend/tr_text.hpp"
#include "playtape/logic/replay_status.hpp"

#include <obs-frontend-api.h>

#include <QString>

namespace playtape::frontend {

inline QString hotkey_text(core::PlayTapeHotkeyId id)
{
	return QString::fromStdString(core::HotkeyManager::instance().get_hotkey_combo(id));
}

inline logic::ReplayStatusKind current_replay_status_kind(ReplayState state)
{
	const bool saving = state == ReplayState::Saving;
	const bool buffering = state == ReplayState::Buffering || state == ReplayState::ExternallyControlled;
	const bool auto_replay = ServiceManager::instance().replay_controller().is_auto_replay_enabled();
	return logic::replay_status_kind(buffering, saving, auto_replay);
}

// Long form for the Games view status line.
inline QString replay_status_line(logic::ReplayStatusKind kind, uint32_t duration_sec)
{
	switch (kind) {
	case logic::ReplayStatusKind::Buffering:
		return tr_text("PlayTape.ReplayStatus.Buffering", "Nagrywa w tle — ostatnie %1 s").arg(duration_sec);
	case logic::ReplayStatusKind::Saving:
		return tr_text("PlayTape.ReplayStatus.Saving", "Zapisywanie klipu…");
	case logic::ReplayStatusKind::WaitingForGame:
		return tr_text("PlayTape.ReplayStatus.Waiting", "Czeka na grę — bufor włączy się sam");
	case logic::ReplayStatusKind::Off:
	default: {
		const QString toggle = hotkey_text(core::PlayTapeHotkeyId::ToggleReplay);
		if (toggle.isEmpty()) {
			return tr_text("PlayTape.ReplayStatus.Off", "Bufor wyłączony");
		}
		return tr_text("PlayTape.ReplayStatus.OffHotkey", "Bufor wyłączony — włącz: %1").arg(toggle);
	}
	}
}

// Short form for the header pill.
inline QString replay_status_short(logic::ReplayStatusKind kind)
{
	switch (kind) {
	case logic::ReplayStatusKind::Buffering:
		return tr_text("PlayTape.Header.StatusBuffering", "Nagrywa w tle");
	case logic::ReplayStatusKind::Saving:
		return tr_text("PlayTape.Header.StatusSaving", "Zapisywanie…");
	case logic::ReplayStatusKind::WaitingForGame:
		return tr_text("PlayTape.Header.StatusReady", "Czeka na grę");
	case logic::ReplayStatusKind::Off:
	default:
		return tr_text("PlayTape.Header.StatusOff", "Bufor wyłączony");
	}
}

inline QString replay_activity_title(ReplayState state)
{
	switch (state) {
	case ReplayState::Preparing:
		return tr_text("PlayTape.ReplayState.Preparing", "Przygotowywanie...");
	case ReplayState::Starting:
		return tr_text("PlayTape.ReplayState.Starting", "Uruchamianie...");
	case ReplayState::Stopping:
		return tr_text("PlayTape.ReplayState.Stopping", "Zatrzymywanie...");
	case ReplayState::Error:
		return tr_text("PlayTape.ReplayState.Error", "Błąd konfiguracji");
	default:
		return replay_status_short(current_replay_status_kind(state));
	}
}

// "Save hotkey: Alt+0 — saves the last 120 s"
inline QString save_hotkey_line(uint32_t duration_sec)
{
	QString save = hotkey_text(core::PlayTapeHotkeyId::SaveReplay);
	if (save.isEmpty()) {
		save = tr_text("PlayTape.ReplayStatus.NoHotkey", "nie ustawiono");
	}
	return tr_text("PlayTape.ReplayStatus.HotkeyLine", "Skrót zapisu: %1 — zapisze ostatnie %2 s")
		.arg(save)
		.arg(duration_sec);
}

} // namespace playtape::frontend
