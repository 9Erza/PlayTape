// QA-09b: applying the "Nagrywanie" draft to the OBS profile (validation, settings, replay buffer restart).

#include "frontend/views/settings/recording_page.hpp"

#include "core/encoder_manager.hpp"
#include "core/recording_profile.hpp"
#include "core/replay_controller.hpp"
#include "core/service_manager.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/views/settings/recording_combo_util.hpp"
#include "playtape/logic/resolution_choice.hpp"

#include <obs-frontend-api.h>
#include <util/bmem.h>
#include <util/config-file.h>

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QMessageBox>
#include <QPointer>
#include <QSpinBox>
#include <algorithm>

namespace playtape::frontend {

// Everything save_settings needs, captured when the user pressed Apply.
struct RecordingApplyPlan {
	config_t *profile = nullptr;
	QString profile_name;
	RecordingDraft draft;
	core::RecordingSettings settings;
	core::RecordingProfileChanges changes;
	bool external = false; // the replay buffer is run by someone else: save only, no restart
};

namespace {

constexpr int kRateControlCbr = 1;

// What the draft is applied against: the last applied values and how the page was started.
struct ApplyContext {
	const RecordingDraft &saved;
	bool from_wizard = false;
	bool hardware_requested = false;
	bool advanced_obs_profile = false;
	uint32_t replay_seconds = 0;
};

bool profile_unavailable(config_t *profile, config_t *baseline, const QString &profile_name, const QString &baseline_name)
{
	if (!profile) return true;
	return profile != baseline || profile_name != baseline_name;
}

// Why the OBS profile cannot take the draft right now; empty when it can.
QString profile_blocker(config_t *profile, config_t *baseline, const QString &profile_name, const QString &baseline_name)
{
	if (profile_unavailable(profile, baseline, profile_name, baseline_name)) {
		return tr_text("PlayTape.Rec.DraftProfileChanged",
			       "Profil nagrywania jest niedostępny lub się zmienił. Cofnij zmiany i wybierz ustawienia ponownie.");
	}
	if (obs_frontend_recording_active() || obs_frontend_streaming_active()) {
		return tr_text("PlayTape.Rec.DraftOutputBusy", "Zatrzymaj nagrywanie lub transmisję, aby zastosować zmiany.");
	}
	return QString();
}

const core::DisplayInfo *find_display(const std::vector<core::DisplayInfo> &displays, const QString &device)
{
	const auto it = std::find_if(displays.begin(), displays.end(), [&device](const core::DisplayInfo &display) {
		return display.device_id == device.toStdString();
	});
	return it == displays.end() ? nullptr : &*it;
}

core::RecordingSettings make_settings(const RecordingDraft &draft, const core::DisplayInfo &display, uint32_t replay_seconds)
{
	const QPoint resolution = draft.output_resolution();
	core::RecordingSettings settings;
	settings.base_width = display.width;
	settings.base_height = display.height;
	settings.output_width = resolution.x() > 0 ? static_cast<uint32_t>(resolution.x()) : display.width;
	settings.output_height = resolution.y() > 0 ? static_cast<uint32_t>(resolution.y()) : display.height;
	settings.fps = draft.output_fps();
	settings.codec = core::video_codec_from_string(draft.codec.toStdString());
	settings.rate_control = draft.rate_control == kRateControlCbr ? core::RateControlMode::CBR : core::RateControlMode::CQP;
	settings.target_bitrate_kbps = static_cast<uint32_t>(draft.bitrate);
	settings.scale_type = draft.scale_filter.toStdString();
	settings.replay_duration_sec = replay_seconds;
	settings.replay_memory_mb = core::RecordingProfileService::calculate_recommended_replay_memory_mb(
		settings.replay_duration_sec, settings.target_bitrate_kbps, settings.rate_control, settings.output_width,
		settings.output_height, settings.fps, settings.codec);
	return settings;
}

// Which parts of the profile the draft changes; everything changes when the wizard applies a preset.
core::RecordingProfileChanges make_changes(const RecordingDraft &draft, const ApplyContext &ctx, uint32_t fps, bool encoder)
{
	const RecordingDraft &saved = ctx.saved;
	const bool all = ctx.from_wizard;
	return {
		.base_dimensions = all || draft.display != saved.display,
		.output_dimensions = all || draft.output_resolution() != saved.output_resolution(),
		.fps = all || fps != saved.output_fps(),
		.scale = all || draft.scale_filter != saved.scale_filter,
		.encoder = encoder,
		.rate_control = all || draft.rate_control != saved.rate_control,
		.bitrate = all || draft.bitrate != saved.bitrate,
	};
}

bool changes_encoder(const RecordingDraft &draft, const ApplyContext &ctx)
{
	if (ctx.from_wizard) return true;
	if (ctx.advanced_obs_profile) return false;
	return ctx.hardware_requested || draft.codec != ctx.saved.codec || draft.rate_control != ctx.saved.rate_control;
}

// The draft names a display that is gone, or a custom size the encoder cannot take.
QString draft_input_error(const RecordingDraft &draft, const core::DisplayInfo *selected)
{
	if (!draft.display.isEmpty() && !selected) {
		return tr_text("PlayTape.Rec.DraftDisplayMissing",
			       "Wybrany ekran jest niedostępny. Cofnij zmiany lub podłącz ekran ponownie.");
	}
	const QPoint resolution = draft.output_resolution();
	if (draft.custom_video && logic::has_odd_dimension(resolution.x(), resolution.y())) {
		return tr_text("PlayTape.Rec.DraftEvenDimensions", "Podaj parzystą szerokość i wysokość obrazu.");
	}
	return QString();
}

// Validates the draft against the connected displays and the available encoders and fills the plan;
// returns the message for the user when it cannot be applied.
QString plan_settings(const RecordingDraft &draft, const ApplyContext &ctx, RecordingApplyPlan *plan)
{
	const auto displays = core::RecordingProfileService::detect_displays();
	const core::DisplayInfo *selected = find_display(displays, draft.display);
	if (const QString error = draft_input_error(draft, selected); !error.isEmpty()) return error;

	const core::DisplayInfo display = selected ? *selected : core::RecordingProfileService::get_primary_display();
	plan->settings = make_settings(draft, display, ctx.replay_seconds);

	const auto encoder = EncoderManager::instance().find_best_for_codec(draft.codec.toStdString());
	const bool encoder_changes = changes_encoder(draft, ctx);
	if (encoder_changes && !encoder) {
		return tr_text("PlayTape.Encoder.CodecUnavailable", "wybrany kodek nie jest dostępny sprzętowo");
	}
	if (encoder) {
		plan->settings.encoder_id = encoder->simple_name;
		plan->settings.advanced_encoder_id = encoder->obs_encoder_id;
	}
	plan->changes = make_changes(draft, ctx, plan->settings.fps, encoder_changes);
	return QString();
}

// The buffer is run by another program (or is in a state we do not own): only save, never restart it.
bool is_external_replay(ReplayState state, bool buffer_active)
{
	if (state == ReplayState::ExternallyControlled) return true;
	const bool unowned = state == ReplayState::Idle || state == ReplayState::Disabled || state == ReplayState::Error;
	return buffer_active && unowned;
}

bool needs_restart_confirmation(bool external, bool buffer_active)
{
	return buffer_active && !external;
}

bool user_confirms_restart(QWidget *parent)
{
	return QMessageBox::question(parent, tr_text("PlayTape.Rec.RestartTitle", "Aktywny bufor powtórek"),
				     tr_text("PlayTape.Rec.RestartText",
					     "Uruchomić ponownie bufor powtórek, aby zastosować nowe ustawienia?"),
				     QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}

} // namespace

QString RecordingSettingsPage::active_profile_name()
{
	char *name = obs_frontend_get_current_profile();
	const QString result = QString::fromUtf8(name);
	bfree(name);
	return result;
}

void RecordingSettingsPage::fail_apply(const QString &message)
{
	m_status_msg->setText(message);
	update_draft_status();
}

// Checks the page and the draft; fills `plan` and returns an empty string, or returns the reason not to apply.
QString RecordingSettingsPage::prepare_apply(bool from_wizard, RecordingApplyPlan *plan)
{
	plan->profile = obs_frontend_get_profile_config();
	plan->profile_name = plan->profile ? active_profile_name() : QString();
	const QString blocked =
		profile_blocker(plan->profile, m_baseline_profile, plan->profile_name, m_baseline_profile_name);
	if (!blocked.isEmpty()) return blocked;

	plan->draft = read_draft();
	const ApplyContext ctx{m_applied, from_wizard, m_use_hardware_requested, m_advanced_obs_profile,
			       static_cast<uint32_t>(m_duration_spin->value())};
	return plan_settings(plan->draft, ctx, plan);
}

bool RecordingSettingsPage::nothing_to_apply(bool from_wizard) const
{
	if (m_apply_pending) return true;
	if (from_wizard || m_use_hardware_requested) return false;
	return !has_draft();
}

void RecordingSettingsPage::apply_draft(bool from_wizard)
{
	if (nothing_to_apply(from_wizard)) return;

	RecordingApplyPlan plan;
	const QString error = prepare_apply(from_wizard, &plan);
	if (!error.isEmpty()) {
		fail_apply(error);
		return;
	}

	auto &replay = ServiceManager::instance().replay_controller();
	const bool buffer_active = obs_frontend_replay_buffer_active();
	plan.external = is_external_replay(replay.state(), buffer_active);
	if (needs_restart_confirmation(plan.external, buffer_active) && !user_confirms_restart(this)) return;
	start_apply(plan, replay);
}

// Marks the page busy and saves now (external buffer) or once the replay buffer has restarted.
void RecordingSettingsPage::start_apply(const RecordingApplyPlan &plan, ReplayController &replay)
{
	m_status_msg->clear();
	m_show_saved_message = false;
	m_apply_pending = true;
	update_draft_status();

	const auto save = [page = QPointer<RecordingSettingsPage>(this), plan]() {
		if (page) page->finish_apply(plan);
	};
	if (plan.external) {
		save();
	} else if (!replay.restart_with(save)) {
		m_apply_pending = false;
		fail_apply(tr_text("PlayTape.Rec.DraftReplayBusy", "Bufor zmienia stan. Spróbuj zastosować ustawienia ponownie."));
	}
}

// Runs once the replay buffer is stopped: writes the profile, or keeps the draft when anything changed meanwhile.
void RecordingSettingsPage::finish_apply(const RecordingApplyPlan &plan)
{
	m_apply_pending = false;
	const bool same_profile = plan.profile == obs_frontend_get_profile_config() && plan.profile_name == active_profile_name();
	if (!same_profile || !core::RecordingProfileService::save_settings(plan.profile, plan.settings, plan.changes)) {
		m_status_msg->setText(tr_text("PlayTape.Rec.DraftSaveFailed", "Zapis nie powiódł się. Zmiany robocze zostały zachowane."));
	} else {
		m_applied = plan.draft;
		m_show_saved_message = true;
		m_status_msg->setText(plan.external
			? tr_text("PlayTape.Rec.SavedExternal", "Zapisano ustawienia. Uruchom ponownie zewnętrzny bufor.")
			: tr_text("PlayTape.Rec.Applied", "Zastosowano parametry nagrywania!"));
	}
	update_draft_status();
}

// A preset cannot be applied while the buffer runs or the page is saving.
bool RecordingSettingsPage::quick_preset_blocked() const
{
	if (m_apply_pending || obs_frontend_replay_buffer_active()) return true;
	const auto state = ServiceManager::instance().replay_controller().state();
	return state != ReplayState::Idle && state != ReplayState::Disabled && state != ReplayState::Error;
}

void RecordingSettingsPage::fill_quick_preset(const QuickPreset &preset)
{
	m_advanced_toggle->setChecked(false);
	m_advanced_container->setVisible(false);
	select_or_add(m_res_combo, QPoint(preset.width, preset.height),
		      QString("%1 × %2").arg(preset.width).arg(preset.height));
	select_or_add(m_fps_combo, preset.fps, QString("%1 FPS").arg(preset.fps));
	if (const int idx = m_codec_combo->findData(preset.codec); idx >= 0) m_codec_combo->setCurrentIndex(idx);
	if (!m_advanced_obs_profile) {
		m_rc_combo->setCurrentIndex(0); // constant quality
		m_cbr_lbl->setVisible(false);
		m_cbr_spin->setVisible(false);
	}
	if (preset.buffer_seconds > 0) m_duration_spin->setValue(preset.buffer_seconds);
}

bool RecordingSettingsPage::apply_quick_preset(const QuickPreset &preset)
{
	if (quick_preset_blocked()) return false;
	if (m_baseline_profile != obs_frontend_get_profile_config()) load_from_obs();

	m_show_saved_message = false;
	m_updating = true;
	fill_quick_preset(preset);
	m_updating = false;
	update_summary();
	apply_draft(true);
	if (m_show_saved_message && preset.buffer_seconds > 0) on_duration_changed(m_duration_spin->value());
	return m_show_saved_message;
}

} // namespace playtape::frontend
