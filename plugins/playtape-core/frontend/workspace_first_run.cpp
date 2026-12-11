// A-02b: the first-run wizard flow of PlayTapeWorkspace, moved out of playtape_workspace.cpp.

#include "playtape_workspace.hpp"
#include "frontend/first_run_wizard.hpp"
#include "views/settings/recording_page.hpp"
#include "tr_text.hpp"
#include "../core/audio_manager.hpp"
#include "../core/config.hpp"
#include "../core/hotkey_manager.hpp"
#include "../core/logger.hpp"
#include "../core/recording_profile.hpp"
#include "playtape/logic/quality_preset.hpp"

#include <QMessageBox>

namespace playtape::frontend {

void PlayTapeWorkspace::run_first_run_wizard()
{
	// REL-10: applying the folder and profile must succeed before the wizard is
	// marked as completed. A failed choice keeps the previous working folder and
	// reopens the wizard so the user can pick another one.
	for (;;) {
		FirstRunWizard wizard(this);
		const int result = wizard.exec();
		if (result == QDialog::Rejected) {
			return;
		}

		const FirstRunChoices c = result == FirstRunWizard::UseRecommended ?
			wizard.recommended_choices() : wizard.choices();
		if (m_recording_page) {
			QString error;
			if (!m_recording_page->set_output_folder(c.clips_folder, &error)) {
				QMessageBox::warning(
					this, tr_text("PlayTape.Wizard.FolderErrorTitle", "Nie udało się wybrać folderu"),
					error.isEmpty()
						? tr_text("PlayTape.Wizard.FolderErrorText",
							  "Poprzedni katalog pozostaje aktywny. Wybierz inny folder.")
						: error);
				continue;
			}
		} else if (!RecordingSettingsPage::prepare_output_folder(c.clips_folder)) {
			QMessageBox::warning(this, tr_text("PlayTape.Wizard.FolderErrorTitle", "Nie udało się wybrać folderu"),
					     tr_text("PlayTape.Wizard.FolderErrorText",
						     "Poprzedni katalog pozostaje aktywny. Wybierz inny folder."));
			continue;
		}

		if (m_recording_page && !c.video_codec.isEmpty()) {
			const auto display = core::RecordingProfileService::get_primary_display();
			const auto out = logic::preset_output(c.quality, display.width, display.height);
			if (!m_recording_page->apply_quick_preset({static_cast<int>(out.width), static_cast<int>(out.height),
							       out.fps, c.buffer_seconds, c.video_codec})) {
				QMessageBox::warning(this, tr_text("PlayTape.Wizard.QualityTitle", "Jakość nagrań"),
					tr_text("PlayTape.Wizard.RecordingError", "Nie udało się zastosować ustawień nagrywania. "
						"Sprawdź ustawienia lub zatrzymaj działające nagrywanie i bufor."));
				return;
			}
		}

		if (!c.save_hotkey.isEmpty()) {
			core::HotkeyManager::instance().set_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay,
									c.save_hotkey.toStdString());
		}
		auto &audio = core::AudioManager::instance();
		if (!c.mic_device_id.isEmpty()) {
			audio.set_mic_device(c.mic_device_id.toStdString());
		}
		audio.set_mic_enabled(c.mic_enabled);
		audio.set_system_audio_enabled(c.system_audio);
		Config::instance().update([&](ConfigData &d) { d.system_audio_enabled = c.system_audio; });

		Config::instance().update([](ConfigData &d) { d.first_run_completed = true; });
		update_hotkey_labels();
		update_replay_status_ui();
		Logger::info("UX-02: first-run wizard applied (hotkey, audio, folder, quality preset).");
		return;
	}
}

} // namespace playtape::frontend
