#include "frontend/views/settings/hotkeys_page.hpp"

#include "frontend/hotkey_recorder_widget.hpp"
#include "frontend/tr_text.hpp"
#include "core/config.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace playtape::frontend {

HotkeysSettingsPage::HotkeysSettingsPage(QWidget *parent) : QFrame(parent)
{
	setProperty("class", "PlayTapeCard");
	auto *layout = new QVBoxLayout(this);
	layout->setSpacing(12);

	auto *header_row = new QHBoxLayout();
	auto *hdr = new QLabel(tr_text("PlayTape.Settings.HotkeysGroup", "Skróty Klawiszowe (Globalne Hotkeye)"), this);
	hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	hdr->setWordWrap(true);
	header_row->addWidget(hdr, 1);

	auto *reset_all_btn = new QPushButton(tr_text("PlayTape.Settings.ResetAllHotkeys", "Przywróć domyślne"), this);
	reset_all_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(reset_all_btn, &QPushButton::clicked, this, &HotkeysSettingsPage::on_reset_all_clicked);
	header_row->addWidget(reset_all_btn);
	layout->addLayout(header_row);

	auto *sub = new QLabel(
		tr_text("PlayTape.Settings.HotkeysSub",
			"Globalne skróty klawiszowe działają w trakcie gry oraz przy zminimalizowanej aplikacji."),
		this);
	sub->setStyleSheet("color: #64748b; font-size: 11px; margin-bottom: 4px;");
	sub->setWordWrap(true);
	layout->addWidget(sub);

	struct HotkeyInfo {
		core::PlayTapeHotkeyId id;
		QString title;
		QString desc;
	};

	std::vector<HotkeyInfo> infos = {
		{core::PlayTapeHotkeyId::SaveReplay, tr_text("PlayTape.Hotkeys.SaveReplay", "Zapisz powtórkę"),
		 tr_text("PlayTape.Hotkeys.SaveReplayDescN", "Zapisuje ostatnie %1 s gry do pliku")
			 .arg(Config::instance().data().replay_buffer_seconds)},
		{core::PlayTapeHotkeyId::MarkMoment, tr_text("PlayTape.Hotkeys.MarkMoment", "Oznacz moment"),
		 tr_text("PlayTape.Hotkeys.MarkMomentDesc",
			 "Zapamiętuje chwilę w grze; w następnym zapisanym klipie pojawi się znacznik na osi edytora")},
		{core::PlayTapeHotkeyId::SaveShortReplay,
		 tr_text("PlayTape.Hotkeys.SaveShort", "Zapisz krótki klip"),
		 tr_text("PlayTape.Hotkeys.SaveShortDesc", "Zapisuje tylko ostatnie %1 s (pełny zapis trafia do Kosza)")
			 .arg(Config::instance().data().short_clip_seconds)},
		{core::PlayTapeHotkeyId::ToggleReplay,
		 tr_text("PlayTape.Hotkeys.ToggleReplay", "Włącz / Wyłącz bufor powtórek"),
		 tr_text("PlayTape.Hotkeys.ToggleReplayDesc", "Ręczne włączanie lub zatrzymanie bufora Replay")},
		{core::PlayTapeHotkeyId::TogglePreview,
		 tr_text("PlayTape.Hotkeys.TogglePreview", "Przełącz podgląd wideo"),
		 tr_text("PlayTape.Hotkeys.TogglePreviewDesc", "Włącza lub wyłącza renderowanie podglądu OBS")},
		{core::PlayTapeHotkeyId::ToggleMicMute,
		 tr_text("PlayTape.Hotkeys.ToggleMicMute", "Wycisz / Odcisz mikrofon"),
		 tr_text("PlayTape.Hotkeys.ToggleMicMuteDesc", "Przełącza wyciszenie aktywnego mikrofonu")},
		{core::PlayTapeHotkeyId::PushToTalk,
		 tr_text("PlayTape.Hotkeys.PushToTalk", "Naciśnij, aby mówić (Push-to-Talk)"),
		 tr_text("PlayTape.Hotkeys.PushToTalkDesc", "Aktywuje mikrofon tylko podczas przytrzymania klawisza")},
		{core::PlayTapeHotkeyId::PushToMute,
		 tr_text("PlayTape.Hotkeys.PushToMute", "Naciśnij, aby wyciszyć (Push-to-Mute)"),
		 tr_text("PlayTape.Hotkeys.PushToMuteDesc", "Wycisza mikrofon podczas przytrzymania klawisza")},
		{core::PlayTapeHotkeyId::ToggleRecording,
		 tr_text("PlayTape.Hotkeys.ToggleRecording", "Rozpocznij / Zatrzymaj nagrywanie"),
		 tr_text("PlayTape.Hotkeys.ToggleRecordingDesc", "Pełne nagrywanie sesji gry (Hybrid MP4)")}};

	for (const auto &info : infos) {
		auto *row = new HotkeyRowWidget(info.id, info.title, info.desc, this);
		connect(row, &HotkeyRowWidget::hotkey_changed, this, &HotkeysSettingsPage::on_hotkey_changed);
		m_rows.push_back(row);
		layout->addWidget(row);
	}
}

void HotkeysSettingsPage::update_descriptions(uint32_t duration_sec)
{
	for (auto *row : m_rows) {
		if (row && row->hotkey_id() == core::PlayTapeHotkeyId::SaveReplay) {
			row->set_description(tr_text("PlayTape.Hotkeys.SaveReplayDescN", "Zapisuje ostatnie %1 s gry do pliku").arg(duration_sec));
		}
	}
}

void HotkeysSettingsPage::on_hotkey_changed(core::PlayTapeHotkeyId, const QString &)
{
	for (auto *row : m_rows) {
		if (row) {
			row->refresh_display();
		}
	}
	emit hotkeys_changed();
}

void HotkeysSettingsPage::on_reset_all_clicked()
{
	auto all = core::HotkeyManager::instance().get_all_hotkeys();
	for (const auto &hk : all) {
		core::HotkeyManager::instance().reset_to_default(hk.id);
	}
	for (auto *row : m_rows) {
		if (row) {
			row->refresh_display();
		}
	}
	emit hotkeys_changed();
	emit notification_requested(tr_text("PlayTape.Hotkeys.Restored", "Przywrócono domyślne skróty klawiszowe."));
}

} // namespace playtape::frontend
