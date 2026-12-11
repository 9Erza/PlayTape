#include "frontend/views/settings/recording_page.hpp"

#include "core/config.hpp"
#include "core/clip_index_manager.hpp"
#include "core/encoder_manager.hpp"
#include "core/recording_profile.hpp"
#include "core/replay_controller.hpp"
#include "core/service_manager.hpp"
#include "frontend/encoder_label.hpp"
#include "frontend/tr_text.hpp"
#include "playtape/logic/encoder_selection.hpp"
#include "playtape/logic/obs_video_settings.hpp"

#include <obs-frontend-api.h>
#include <util/bmem.h>
#include <util/config-file.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QPointer>
#include <QScrollArea>
#include <QUuid>
#include <algorithm>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTimer>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

QString active_profile_name()
{
	char *name = obs_frontend_get_current_profile();
	const QString result = QString::fromUtf8(name);
	bfree(name);
	return result;
}

} // namespace

void RecordingSettingsPage::load_from_obs()
{
	if (!has_draft() && !m_apply_pending) {
		load_from_profile(obs_frontend_get_profile_config());
	}
}

void RecordingSettingsPage::load_from_profile(config_t *cfg)
{
	const QString name = cfg ? active_profile_name() : QString();
	if (cfg != m_baseline_profile || name != m_baseline_profile_name) {
		m_status_msg->clear();
		m_show_saved_message = false;
	}
	m_baseline_profile = cfg;
	m_baseline_profile_name = name;
	m_advanced_obs_profile = false;
	if (!cfg) {
		m_applied = read_draft();
		m_draft_ready = true;
		update_draft_status();
		return;
	}

	m_updating = true;

	// Output resolution: select it, or add a "current" entry when it is not a standard one.
	const auto out_w = static_cast<int>(config_get_uint(cfg, "Video", "OutputCX"));
	const auto out_h = static_cast<int>(config_get_uint(cfg, "Video", "OutputCY"));
	if (m_res_combo && out_w > 0 && out_h > 0) {
		int idx = m_res_combo->findData(QPoint(out_w, out_h));
		if (idx < 0) {
			m_res_combo->addItem(tr_text("PlayTape.Settings.CurrentResolution", "%1 × %2 (bieżąca)")
						     .arg(out_w)
						     .arg(out_h),
					     QPoint(out_w, out_h));
			idx = m_res_combo->count() - 1;
		}
		m_res_combo->setCurrentIndex(idx);
		if (m_adv_width_spin && m_adv_height_spin) {
			m_adv_width_spin->setValue(out_w);
			m_adv_height_spin->setValue(out_h);
		}
	}

	// FPS
	const char *fps_common = config_get_string(cfg, "Video", "FPSCommon");
	const uint32_t fps = logic::obs_fps_from_config(
		static_cast<int>(config_get_uint(cfg, "Video", "FPSType")), fps_common ? fps_common : "",
		static_cast<uint32_t>(config_get_uint(cfg, "Video", "FPSInt")),
		static_cast<uint32_t>(config_get_uint(cfg, "Video", "FPSNum")),
		static_cast<uint32_t>(config_get_uint(cfg, "Video", "FPSDen")));
	if (m_fps_combo && fps > 0) {
		int idx = m_fps_combo->findData(fps);
		if (idx < 0) {
			m_fps_combo->addItem(tr_text("PlayTape.Settings.CurrentFps", "%1 FPS (bieżące)").arg(fps), fps);
			idx = m_fps_combo->count() - 1;
		}
		m_fps_combo->setCurrentIndex(idx);
		if (m_adv_fps_spin) {
			m_adv_fps_spin->setValue(static_cast<int>(fps));
		}
	}

	// Rate control: Simple mode "Stream" quality = CBR, anything else = constant quality.
	const char *mode = config_get_string(cfg, "Output", "Mode");
	const bool advanced_mode = mode && QString::fromUtf8(mode).compare("Advanced", Qt::CaseInsensitive) == 0;
	m_advanced_obs_profile = advanced_mode;
	for (auto *control : {static_cast<QWidget *>(m_codec_combo), static_cast<QWidget *>(m_rc_combo),
			     static_cast<QWidget *>(m_cbr_spin)}) {
		control->setEnabled(!advanced_mode);
		control->setToolTip(advanced_mode ? tr_text("PlayTape.Rec.AdvancedObsOutput",
			"Zaawansowany profil OBS. Zmień kodek i kontrolę przepływności w trybie Klasyczny OBS.") : QString());
	}
	if (m_rc_combo && !advanced_mode) {
		const QString codec = QString::fromStdString(logic::codec_of_encoder_id(
			QString::fromUtf8(config_get_string(cfg, "SimpleOutput", "RecEncoder")).toStdString()));
		if (const int index = m_codec_combo->findData(codec); index >= 0) {
			m_codec_combo->setCurrentIndex(index);
		}
		const auto bitrate = config_get_uint(cfg, "SimpleOutput", "VBitrate");
		if (bitrate > 0) {
			m_cbr_spin->setValue(static_cast<int>(bitrate));
		}
		const char *quality = config_get_string(cfg, "SimpleOutput", "RecQuality");
		const bool cbr = quality && QString::fromUtf8(quality) == "Stream";
		m_rc_combo->setCurrentIndex(cbr ? 1 : 0);
		if (m_cbr_lbl) m_cbr_lbl->setVisible(cbr);
		if (m_cbr_spin) m_cbr_spin->setVisible(cbr);
	}

	// Replay buffer length lives in OBS (audit R-1).
	const auto rb_time = static_cast<int>(
		config_get_uint(cfg, advanced_mode ? "AdvOut" : "SimpleOutput", "RecRBTime"));
	if (rb_time > 0 && m_duration_spin && m_duration_slider) {
		m_duration_spin->blockSignals(true);
		m_duration_slider->blockSignals(true);
		m_duration_spin->setValue(rb_time);
		m_duration_slider->setValue(rb_time);
		m_duration_spin->blockSignals(false);
		m_duration_slider->blockSignals(false);
	}

	const QString scale = QString::fromUtf8(config_get_string(cfg, "Video", "ScaleType"));
	if (!scale.isEmpty()) {
		if (m_adv_scale_combo->findData(scale) < 0) {
			m_adv_scale_combo->addItem(scale, scale);
		}
		m_adv_scale_combo->setCurrentIndex(m_adv_scale_combo->findData(scale));
	}
	m_applied = read_draft();
	m_draft_ready = true;
	m_updating = false;
	update_summary();
}

void RecordingSettingsPage::refresh_displays()
{
	if (m_apply_pending || has_draft()) {
		return;
	}

	if (m_display_combo) {
		m_display_combo->blockSignals(true);
		const QString previous = m_display_combo->currentData().toString();

		m_display_combo->clear();
		m_display_combo->addItem(tr_text("PlayTape.Rec.DisplayAuto", "Automatycznie — monitor główny (zalecane)"), QString());

		auto displays = core::RecordingProfileService::detect_displays();
		int select_index = 0; // Default to "Automatycznie — monitor główny"
		for (size_t i = 0; i < displays.size(); ++i) {
			const QString device = QString::fromStdString(displays[i].device_id);
			m_display_combo->addItem(QString::fromStdString(displays[i].name), device);
			if (!device.isEmpty() && previous == device) {
				select_index = static_cast<int>(i + 1);
			}
		}

		m_display_combo->setCurrentIndex(select_index);
		m_display_combo->blockSignals(false);
	}
	on_display_changed(m_display_combo->currentIndex());
	load_from_profile(obs_frontend_get_profile_config());
}

void RecordingSettingsPage::on_display_changed(int combo_index)
{
	if (m_updating || combo_index < 0) return;
	auto displays = core::RecordingProfileService::detect_displays();
	if (displays.empty()) return;

	const auto device = m_display_combo->itemData(combo_index).toString().toStdString();
	const auto selected = std::find_if(displays.begin(), displays.end(), [&device](const core::DisplayInfo &item) {
		return item.device_id == device;
	});
	const auto disp = selected == displays.end() ? core::RecordingProfileService::get_primary_display() : *selected;

	if (m_res_combo) {
		m_res_combo->blockSignals(true);

		QPoint prev_res = m_res_combo->currentData().toPoint();
		bool had_prev_res = (prev_res.x() > 0 && prev_res.y() > 0);

		m_res_combo->clear();

		auto standard_res = core::RecordingProfileService::get_standard_resolutions(disp.width, disp.height);
		int match_index = -1;
		for (size_t i = 0; i < standard_res.size(); ++i) {
			const auto &res = standard_res[i];
			QString label = QString("%1 × %2").arg(res.first).arg(res.second);
			if (res.first == disp.width && res.second == disp.height) {
				label += " (Natywna — zalecana)";
			} else if (res.second == 1080) {
				label += " (1080p Full HD)";
			} else if (res.second == 720) {
				label += " (720p HD)";
			} else if (res.second == 1440) {
				label += " (1440p QHD)";
			} else if (res.second == 2160) {
				label += " (4K UHD)";
			}
			m_res_combo->addItem(label, QPoint(res.first, res.second));

			if (had_prev_res && res.first == static_cast<uint32_t>(prev_res.x()) &&
			    res.second == static_cast<uint32_t>(prev_res.y())) {
				match_index = static_cast<int>(i);
			}
		}

		// P0-5: In AUTO mode (index 0 / Natywna), use native resolution (e.g. 2560x1440 on 1440p).
		// In MANUAL mode, preserve user's explicitly selected resolution if present.
		if (match_index >= 0 && had_prev_res &&
		    (prev_res.x() != static_cast<int>(disp.width) || prev_res.y() != static_cast<int>(disp.height))) {
			m_res_combo->setCurrentIndex(match_index);
		} else {
			m_res_combo->setCurrentIndex(0); // Native default
		}
		m_res_combo->blockSignals(false);
	}

	QPoint active_res = m_res_combo ? m_res_combo->currentData().toPoint() : QPoint(disp.width, disp.height);
	if (m_adv_width_spin && m_adv_height_spin) {
		m_adv_width_spin->setValue(active_res.x() > 0 ? active_res.x() : disp.width);
		m_adv_height_spin->setValue(active_res.y() > 0 ? active_res.y() : disp.height);
	}

	update_summary();
}

void RecordingSettingsPage::on_res_changed(int)
{
	if (m_updating || !m_res_combo) return;
	QPoint pt = m_res_combo->currentData().toPoint();
	if (pt.x() > 0 && pt.y() > 0 && m_adv_width_spin && m_adv_height_spin) {
		m_adv_width_spin->setValue(pt.x());
		m_adv_height_spin->setValue(pt.y());
	}
	update_summary();
}

void RecordingSettingsPage::on_fps_changed(int)
{
	if (m_updating || !m_fps_combo) return;
	if (m_adv_fps_spin) {
		m_adv_fps_spin->setValue(m_fps_combo->currentData().toInt());
	}
	update_summary();
}

void RecordingSettingsPage::on_codec_changed(int)
{
	if (m_updating) return;
	update_summary();
}

void RecordingSettingsPage::on_rc_changed(int index)
{
	if (m_updating) return;
	bool is_cbr = (index == 1);
	if (m_cbr_lbl) m_cbr_lbl->setVisible(is_cbr);
	if (m_cbr_spin) m_cbr_spin->setVisible(is_cbr);
	update_summary();
}

void RecordingSettingsPage::on_cbr_changed(int)
{
	if (m_updating) return;
	update_summary();
}

void RecordingSettingsPage::on_advanced_toggled(bool checked)
{
	if (m_advanced_container) {
		m_advanced_container->setVisible(checked);
	}
	update_summary();
}

void RecordingSettingsPage::update_summary()
{
	if (m_updating) {
		return;
	}

	uint32_t width = 1920;
	uint32_t height = 1080;
	if (m_advanced_toggle && m_advanced_toggle->isChecked() && m_adv_width_spin && m_adv_height_spin) {
		width = static_cast<uint32_t>(m_adv_width_spin->value());
		height = static_cast<uint32_t>(m_adv_height_spin->value());
	} else if (m_res_combo) {
		QPoint pt = m_res_combo->currentData().toPoint();
		if (pt.x() > 0 && pt.y() > 0) {
			width = pt.x();
			height = pt.y();
		}
	}

	uint32_t fps = 60;
	if (m_advanced_toggle->isChecked()) {
		fps = static_cast<uint32_t>(m_adv_fps_spin->value());
	} else if (m_fps_combo) {
		fps = m_fps_combo->currentData().toUInt();
	}

	std::string codec_str = "h264";
	if (m_codec_combo) {
		codec_str = m_codec_combo->currentData().toString().toStdString();
	}
	auto codec_enum = core::video_codec_from_string(codec_str);

	bool is_cbr = (m_rc_combo && m_rc_combo->currentIndex() == 1);
	auto rc_enum = is_cbr ? core::RateControlMode::CBR : core::RateControlMode::CQP;

	const uint32_t bitrate = static_cast<uint32_t>(m_cbr_spin->value());

	// Calculate dynamic RAM limit for Replay Buffer
	uint32_t dur = m_duration_spin ? static_cast<uint32_t>(m_duration_spin->value()) : 60;
	uint32_t ram_mb = core::RecordingProfileService::calculate_recommended_replay_memory_mb(
		dur, bitrate, rc_enum, width, height, fps, codec_enum);

	if (m_ram_calc_lbl) {
		m_ram_calc_lbl->setText(
			QString(tr_text("PlayTape.Rec.RamEstimate", "Szacowane zużycie RAM bufora: ~%1 MB (dynamicznie przydzielane dla %2x%3 @ %4 FPS, %5s)"))
				.arg(ram_mb)
				.arg(width)
				.arg(height)
				.arg(fps)
				.arg(dur));
	}

	update_draft_status();
}

void RecordingSettingsPage::refresh_encoder_badge()
{
	if (!m_hardware_encoder_label || !m_use_hardware_btn) {
		return;
	}
	// UX-28: show the encoder OBS records with, the same one as on the home page.
	m_hardware_encoder_label->setText(tr_text("PlayTape.Rec.EncoderPrefix", "Enkoder: ") +
					  recording_encoder_label());

	auto &encoders = EncoderManager::instance();
	const auto candidate = encoders.find_best_for_codec(m_codec_combo->currentData().toString().toStdString());
	const bool offer = !m_advanced_obs_profile &&
			   offers_hardware_encoder(encoders.current_recording_encoder(), candidate);
	m_use_hardware_btn->setVisible(offer);
	if (offer) {
		m_use_hardware_btn->setText(tr_text("PlayTape.Rec.UseHardwareEncoder", "Dostępny %1 — użyj")
						    .arg(QString::fromStdString(candidate->display_name)));
	}
}

bool RecordingSettingsPage::Draft::operator==(const Draft &other) const
{
	return display == other.display && output_resolution() == other.output_resolution() &&
	       output_fps() == other.output_fps() && codec == other.codec && rate_control == other.rate_control &&
	       (rate_control != 1 || bitrate == other.bitrate) && scale_filter == other.scale_filter;
}

RecordingSettingsPage::Draft RecordingSettingsPage::read_draft() const
{
	const bool custom = m_advanced_toggle->isChecked();
	return {m_display_combo->currentData().toString(), m_res_combo->currentData().toPoint(),
		m_fps_combo->currentData().toUInt(), m_codec_combo->currentData().toString(),
		m_rc_combo->currentIndex(), m_cbr_spin->value(), custom,
		QPoint(m_adv_width_spin->value(), m_adv_height_spin->value()), m_adv_fps_spin->value(),
		m_adv_scale_combo->currentData().toString()};
}

bool RecordingSettingsPage::has_draft() const
{
	return m_draft_ready && read_draft() != m_applied;
}

void RecordingSettingsPage::update_draft_status()
{
	if (m_updating || !m_apply_btn) {
		return;
	}
	const bool dirty = has_draft();
	refresh_encoder_badge();
	// Switching the encoder must not apply other unsaved edits along with it.
	m_use_hardware_btn->setEnabled(!dirty && !m_apply_pending);
	if (dirty && m_show_saved_message) {
		m_status_msg->clear();
		m_show_saved_message = false;
	}
	m_draft_state->setText(m_apply_pending ? tr_text("PlayTape.Rec.ApplyingDraft", "Zapisywanie ustawień…")
			       : dirty ? tr_text("PlayTape.Rec.UnsavedDraft", "Niezapisane zmiany")
				       : tr_text("PlayTape.Rec.CleanDraft", "Ustawienia nagrywania"));
	m_status_msg->setVisible(!m_status_msg->text().isEmpty());
	m_apply_btn->setEnabled(dirty && !m_apply_pending);
	m_discard_btn->setEnabled(dirty && !m_apply_pending);
	m_form_host->setEnabled(!m_apply_pending);
}

void RecordingSettingsPage::discard_draft()
{
	if (m_apply_pending) {
		return;
	}
	m_status_msg->clear();
	if (obs_frontend_get_profile_config() != m_baseline_profile ||
	    (m_baseline_profile && active_profile_name() != m_baseline_profile_name)) {
		m_draft_ready = false;
		refresh_displays();
		return;
	}
	const Draft saved = m_applied;
	m_updating = true;
	m_display_combo->setCurrentIndex(qMax(0, m_display_combo->findData(saved.display)));
	m_updating = false;
	on_display_changed(m_display_combo->currentIndex());
	m_updating = true;
	int resolution = m_res_combo->findData(saved.resolution);
	if (resolution < 0 && !saved.resolution.isNull()) {
		m_res_combo->addItem(QString("%1 × %2").arg(saved.resolution.x()).arg(saved.resolution.y()), saved.resolution);
		resolution = m_res_combo->count() - 1;
	}
	m_res_combo->setCurrentIndex(resolution);
	m_fps_combo->setCurrentIndex(m_fps_combo->findData(saved.fps));
	m_codec_combo->setCurrentIndex(m_codec_combo->findData(saved.codec));
	m_rc_combo->setCurrentIndex(saved.rate_control);
	m_cbr_lbl->setVisible(saved.rate_control == 1);
	m_cbr_spin->setVisible(saved.rate_control == 1);
	m_cbr_spin->setValue(saved.bitrate);
	m_advanced_toggle->setChecked(saved.custom_video);
	m_adv_width_spin->setValue(saved.custom_resolution.x());
	m_adv_height_spin->setValue(saved.custom_resolution.y());
	m_adv_fps_spin->setValue(saved.custom_fps);
	m_adv_scale_combo->setCurrentIndex(m_adv_scale_combo->findData(saved.scale_filter));
	m_updating = false;
	update_summary();
}

void RecordingSettingsPage::on_reset_clicked()
{
	m_status_msg->clear();
	m_display_combo->setCurrentIndex(0);
	m_res_combo->setCurrentIndex(0);
	m_fps_combo->setCurrentIndex(0);
	if (!m_advanced_obs_profile) {
		m_codec_combo->setCurrentIndex(0);
		m_rc_combo->setCurrentIndex(0);
		m_cbr_spin->setValue(12000);
	}
	m_advanced_toggle->setChecked(false);
	const QPoint resolution = m_res_combo->currentData().toPoint();
	if (!resolution.isNull()) {
		m_adv_width_spin->setValue(resolution.x());
		m_adv_height_spin->setValue(resolution.y());
	}
	m_adv_fps_spin->setValue(m_fps_combo->currentData().toInt());
	m_adv_scale_combo->setCurrentIndex(0);
	update_summary();
}

void RecordingSettingsPage::on_apply_clicked()
{
	apply_draft(false);
}

void RecordingSettingsPage::apply_draft(bool from_wizard)
{
	if (m_apply_pending || (!from_wizard && !m_use_hardware_requested && !has_draft())) {
		return;
	}
	auto *profile = obs_frontend_get_profile_config();
	const auto fail = [this](const QString &message) {
		m_status_msg->setText(message);
		update_draft_status();
	};
	const QString profile_name = profile ? active_profile_name() : QString();
	if (!profile || profile != m_baseline_profile || profile_name != m_baseline_profile_name) {
		fail(tr_text("PlayTape.Rec.DraftProfileChanged", "Profil nagrywania jest niedostępny lub się zmienił. Cofnij zmiany i wybierz ustawienia ponownie."));
		return;
	}
	if (obs_frontend_recording_active() || obs_frontend_streaming_active()) {
		fail(tr_text("PlayTape.Rec.DraftOutputBusy", "Zatrzymaj nagrywanie lub transmisję, aby zastosować zmiany."));
		return;
	}

	const Draft draft = read_draft();
	const auto displays = core::RecordingProfileService::detect_displays();
	const auto selected = std::find_if(displays.begin(), displays.end(), [&draft](const core::DisplayInfo &display) {
		return display.device_id == draft.display.toStdString();
	});
	if (!draft.display.isEmpty() && selected == displays.end()) {
		fail(tr_text("PlayTape.Rec.DraftDisplayMissing", "Wybrany ekran jest niedostępny. Cofnij zmiany lub podłącz ekran ponownie."));
		return;
	}
	const auto display = selected == displays.end() ? core::RecordingProfileService::get_primary_display() : *selected;
	const QPoint resolution = draft.output_resolution();
	if (draft.custom_video && (resolution.x() % 2 != 0 || resolution.y() % 2 != 0)) {
		fail(tr_text("PlayTape.Rec.DraftEvenDimensions", "Podaj parzystą szerokość i wysokość obrazu."));
		return;
	}
	core::RecordingSettings settings;
	settings.base_width = display.width;
	settings.base_height = display.height;
	settings.output_width = resolution.x() > 0 ? static_cast<uint32_t>(resolution.x()) : display.width;
	settings.output_height = resolution.y() > 0 ? static_cast<uint32_t>(resolution.y()) : display.height;
	settings.fps = draft.output_fps();
	settings.codec = core::video_codec_from_string(draft.codec.toStdString());
	settings.rate_control = draft.rate_control == 1 ? core::RateControlMode::CBR : core::RateControlMode::CQP;
	settings.target_bitrate_kbps = static_cast<uint32_t>(draft.bitrate);
	settings.scale_type = draft.scale_filter.toStdString();
	settings.replay_duration_sec = static_cast<uint32_t>(m_duration_spin->value());
	settings.replay_memory_mb = core::RecordingProfileService::calculate_recommended_replay_memory_mb(
		settings.replay_duration_sec, settings.target_bitrate_kbps, settings.rate_control,
		settings.output_width, settings.output_height, settings.fps, settings.codec);
	const auto encoder = EncoderManager::instance().find_best_for_codec(draft.codec.toStdString());
	const Draft &saved = m_applied;
	const bool changes_encoder = from_wizard || (!m_advanced_obs_profile &&
		(m_use_hardware_requested || draft.codec != saved.codec || draft.rate_control != saved.rate_control));
	if (changes_encoder && !encoder) {
		fail(tr_text("PlayTape.Encoder.CodecUnavailable", "wybrany kodek nie jest dostępny sprzętowo"));
		return;
	}
	if (encoder) {
		settings.encoder_id = encoder->simple_name;
		settings.advanced_encoder_id = encoder->obs_encoder_id;
	}
	const core::RecordingProfileChanges changes{
		.base_dimensions = from_wizard || draft.display != saved.display,
		.output_dimensions = from_wizard || resolution != saved.output_resolution(),
		.fps = from_wizard || settings.fps != saved.output_fps(),
		.scale = from_wizard || draft.scale_filter != saved.scale_filter,
		.encoder = changes_encoder,
		.rate_control = from_wizard || draft.rate_control != saved.rate_control,
		.bitrate = from_wizard || draft.bitrate != saved.bitrate,
	};

	auto &replay = ServiceManager::instance().replay_controller();
	const auto state = replay.state();
	const bool active = obs_frontend_replay_buffer_active();
	const bool external = state == ReplayState::ExternallyControlled ||
			      (active && (state == ReplayState::Idle || state == ReplayState::Disabled || state == ReplayState::Error));
	if (active && !external && QMessageBox::question(
		this, tr_text("PlayTape.Rec.RestartTitle", "Aktywny bufor powtórek"),
		tr_text("PlayTape.Rec.RestartText", "Uruchomić ponownie bufor powtórek, aby zastosować nowe ustawienia?"),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
		return;
	}

	m_status_msg->clear();
	m_show_saved_message = false;
	m_apply_pending = true;
	update_draft_status();
	const auto save = [page = QPointer<RecordingSettingsPage>(this), profile, profile_name, draft, settings, changes, external]() {
		if (!page) {
			return;
		}
		page->m_apply_pending = false;
		if (profile != obs_frontend_get_profile_config() || profile_name != active_profile_name() ||
		    !core::RecordingProfileService::save_settings(profile, settings, changes)) {
			page->m_status_msg->setText(tr_text("PlayTape.Rec.DraftSaveFailed", "Zapis nie powiódł się. Zmiany robocze zostały zachowane."));
		} else {
			page->m_applied = draft;
			page->m_show_saved_message = true;
			page->m_status_msg->setText(external
				? tr_text("PlayTape.Rec.SavedExternal", "Zapisano ustawienia. Uruchom ponownie zewnętrzny bufor.")
				: tr_text("PlayTape.Rec.Applied", "Zastosowano parametry nagrywania!"));
		}
		page->update_draft_status();
	};
	if (external) {
		save();
	} else if (!replay.restart_with(save)) {
		m_apply_pending = false;
		fail(tr_text("PlayTape.Rec.DraftReplayBusy", "Bufor zmienia stan. Spróbuj zastosować ustawienia ponownie."));
	}
}

void RecordingSettingsPage::on_duration_changed(int value)
{
	if (m_updating) {
		return;
	}
	update_summary();
	Config::instance().update([&](ConfigData &d) { d.replay_buffer_seconds = static_cast<uint32_t>(value); });
	emit replay_duration_changed(value);

	// Debounce: the slider fires on every step; apply to OBS 500 ms after the last change.
	if (!m_duration_apply_timer) {
		m_duration_apply_timer = new QTimer(this);
		m_duration_apply_timer->setSingleShot(true);
		connect(m_duration_apply_timer, &QTimer::timeout, this, [this]() {
			const auto result =
				ReplayController::instance().apply_buffer_length(Config::instance().data().replay_buffer_seconds);
			if (result == ReplayController::BufferLengthResult::Deferred) {
				emit notification_requested(tr_text("PlayTape.Notif.BufferLengthDeferred",
								    "Zmiana długości bufora zadziała po zatrzymaniu bufora."));
			}
		});
	}
	m_duration_apply_timer->start(500);
}

void RecordingSettingsPage::on_auto_replay_toggled(bool checked)
{
	ServiceManager::instance().replay_controller().set_auto_replay_enabled(checked);
	emit auto_replay_changed(checked);
}

void RecordingSettingsPage::showEvent(QShowEvent *event)
{
	QWidget::showEvent(event);
	if (obs_frontend_get_profile_config() != m_baseline_profile ||
	    (m_baseline_profile && active_profile_name() != m_baseline_profile_name)) {
		load_from_obs();
	}
	update_limit_preview(Config::instance().data().library_limit_gb);
}

void RecordingSettingsPage::on_name_clips_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.name_clips_after_game = checked; });
}

void RecordingSettingsPage::on_auto_save_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.auto_save_on_game_exit = checked; });
}

bool RecordingSettingsPage::apply_quick_preset(int width, int height, uint32_t fps, int buffer_seconds, const QString &codec)
{
	const auto replay_state = ServiceManager::instance().replay_controller().state();
	if (m_apply_pending || obs_frontend_replay_buffer_active() ||
	    (replay_state != ReplayState::Idle && replay_state != ReplayState::Disabled &&
	     replay_state != ReplayState::Error)) {
		return false;
	}
	if (m_baseline_profile != obs_frontend_get_profile_config()) {
		load_from_obs();
	}
	m_show_saved_message = false;
	m_updating = true;
	if (m_advanced_toggle) {
		m_advanced_toggle->setChecked(false);
		if (m_advanced_container) m_advanced_container->setVisible(false);
	}
	if (m_res_combo) {
		int idx = m_res_combo->findData(QPoint(width, height));
		if (idx < 0) {
			m_res_combo->addItem(QString("%1 × %2").arg(width).arg(height), QPoint(width, height));
			idx = m_res_combo->count() - 1;
		}
		m_res_combo->setCurrentIndex(idx);
	}
	if (m_fps_combo) {
		int idx = m_fps_combo->findData(fps);
		if (idx < 0) {
			m_fps_combo->addItem(QString("%1 FPS").arg(fps), fps);
			idx = m_fps_combo->count() - 1;
		}
		m_fps_combo->setCurrentIndex(idx);
	}
	if (m_codec_combo) {
		const int idx = m_codec_combo->findData(codec);
		if (idx >= 0) m_codec_combo->setCurrentIndex(idx);
	}
	if (m_rc_combo && !m_advanced_obs_profile) {
		m_rc_combo->setCurrentIndex(0); // constant quality
		if (m_cbr_lbl) m_cbr_lbl->setVisible(false);
		if (m_cbr_spin) m_cbr_spin->setVisible(false);
	}
	if (m_duration_spin && buffer_seconds > 0) {
		m_duration_spin->setValue(buffer_seconds);
	}
	m_updating = false;
	update_summary();
	apply_draft(true);
	if (m_show_saved_message && buffer_seconds > 0) {
		on_duration_changed(m_duration_spin->value());
	}
	return m_show_saved_message;
}

} // namespace playtape::frontend
