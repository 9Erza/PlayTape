// QA-09b: reading the OBS profile and the connected displays into the "Nagrywanie" controls.

#include "frontend/views/settings/recording_page.hpp"

#include "core/recording_profile.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/views/settings/recording_combo_util.hpp"
#include "playtape/logic/encoder_selection.hpp"
#include "playtape/logic/obs_video_settings.hpp"
#include "playtape/logic/resolution_choice.hpp"

#include <obs-frontend-api.h>
#include <util/config-file.h>

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QSlider>
#include <QSpinBox>
#include <algorithm>

namespace playtape::frontend {

namespace {

constexpr int kRateControlCbr = 1;

QString tag_suffix(logic::ResolutionTag tag)
{
	switch (tag) {
	case logic::ResolutionTag::Native:
		return " " + tr_text("PlayTape.Rec.ResNative", "(Natywna — zalecana)");
	case logic::ResolutionTag::FullHd:
		return " " + tr_text("PlayTape.Rec.ResFullHd", "(1080p Full HD)");
	case logic::ResolutionTag::Hd720:
		return " " + tr_text("PlayTape.Rec.ResHd", "(720p HD)");
	case logic::ResolutionTag::Qhd:
		return " " + tr_text("PlayTape.Rec.ResQhd", "(1440p QHD)");
	case logic::ResolutionTag::Uhd:
		return " " + tr_text("PlayTape.Rec.ResUhd", "(4K UHD)");
	case logic::ResolutionTag::None:
		break;
	}
	return QString();
}

QString read_string(config_t *cfg, const char *section, const char *name)
{
	const char *value = config_get_string(cfg, section, name);
	return value ? QString::fromUtf8(value) : QString();
}

// The connected display with this device id; the primary one when it is gone (or "automatic" is chosen).
core::DisplayInfo display_or_primary(const std::vector<core::DisplayInfo> &displays, const std::string &device)
{
	const auto it = std::find_if(displays.begin(), displays.end(),
				     [&device](const core::DisplayInfo &item) { return item.device_id == device; });
	return it == displays.end() ? core::RecordingProfileService::get_primary_display() : *it;
}

} // namespace

void RecordingSettingsPage::remember_baseline(config_t *cfg, const QString &profile_name)
{
	if (cfg != m_baseline_profile || profile_name != m_baseline_profile_name) {
		m_status_msg->clear();
		m_show_saved_message = false;
	}
	m_baseline_profile = cfg;
	m_baseline_profile_name = profile_name;
	m_advanced_obs_profile = false;
}

void RecordingSettingsPage::load_from_profile(config_t *cfg)
{
	remember_baseline(cfg, cfg ? active_profile_name() : QString());
	if (!cfg) {
		m_applied = read_draft();
		m_draft_ready = true;
		update_draft_status();
		return;
	}

	m_updating = true;
	load_resolution_from(cfg);
	load_fps_from(cfg);
	const bool advanced_mode = load_rate_control_from(cfg);
	load_buffer_length_from(cfg, advanced_mode);
	load_scale_from(cfg);
	m_applied = read_draft();
	m_draft_ready = true;
	m_updating = false;
	update_summary();
}

// Output resolution: select it, or add a "current" entry when it is not a standard one.
void RecordingSettingsPage::load_resolution_from(config_t *cfg)
{
	const auto width = static_cast<int>(config_get_uint(cfg, "Video", "OutputCX"));
	const auto height = static_cast<int>(config_get_uint(cfg, "Video", "OutputCY"));
	if (width <= 0 || height <= 0) return;

	select_or_add(m_res_combo, QPoint(width, height),
		      tr_text("PlayTape.Settings.CurrentResolution", "%1 × %2 (bieżąca)").arg(width).arg(height));
	m_adv_width_spin->setValue(width);
	m_adv_height_spin->setValue(height);
}

void RecordingSettingsPage::load_fps_from(config_t *cfg)
{
	const char *fps_common = config_get_string(cfg, "Video", "FPSCommon");
	const uint32_t fps = logic::obs_fps_from_config(
		static_cast<int>(config_get_uint(cfg, "Video", "FPSType")), fps_common ? fps_common : "",
		static_cast<uint32_t>(config_get_uint(cfg, "Video", "FPSInt")),
		static_cast<uint32_t>(config_get_uint(cfg, "Video", "FPSNum")),
		static_cast<uint32_t>(config_get_uint(cfg, "Video", "FPSDen")));
	if (fps == 0) return;

	select_or_add(m_fps_combo, fps, tr_text("PlayTape.Settings.CurrentFps", "%1 FPS (bieżące)").arg(fps));
	m_adv_fps_spin->setValue(static_cast<int>(fps));
}

// Codec, rate control and bitrate belong to Simple mode; an Advanced profile keeps them read-only here.
// Returns whether the profile uses Advanced output.
bool RecordingSettingsPage::load_rate_control_from(config_t *cfg)
{
	const bool advanced_mode = read_string(cfg, "Output", "Mode").compare("Advanced", Qt::CaseInsensitive) == 0;
	m_advanced_obs_profile = advanced_mode;
	const QString tooltip = tr_text("PlayTape.Rec.AdvancedObsOutput",
					"Zaawansowany profil OBS. Zmień kodek i kontrolę przepływności w trybie Klasyczny OBS.");
	for (auto *control : {static_cast<QWidget *>(m_codec_combo), static_cast<QWidget *>(m_rc_combo),
			      static_cast<QWidget *>(m_cbr_spin)}) {
		control->setEnabled(!advanced_mode);
		control->setToolTip(advanced_mode ? tooltip : QString());
	}
	if (!advanced_mode) load_simple_encoder_from(cfg);
	return advanced_mode;
}

// Simple mode "Stream" quality = CBR, anything else = constant quality.
void RecordingSettingsPage::load_simple_encoder_from(config_t *cfg)
{
	const QString codec = QString::fromStdString(
		logic::codec_of_encoder_id(read_string(cfg, "SimpleOutput", "RecEncoder").toStdString()));
	if (const int index = m_codec_combo->findData(codec); index >= 0) m_codec_combo->setCurrentIndex(index);

	const auto bitrate = config_get_uint(cfg, "SimpleOutput", "VBitrate");
	if (bitrate > 0) m_cbr_spin->setValue(static_cast<int>(bitrate));

	const bool cbr = read_string(cfg, "SimpleOutput", "RecQuality") == "Stream";
	m_rc_combo->setCurrentIndex(cbr ? kRateControlCbr : 0);
	m_cbr_lbl->setVisible(cbr);
	m_cbr_spin->setVisible(cbr);
}

// Replay buffer length lives in OBS (audit R-1); showing it must not write it back.
void RecordingSettingsPage::load_buffer_length_from(config_t *cfg, bool advanced_mode)
{
	const auto seconds = static_cast<int>(config_get_uint(cfg, advanced_mode ? "AdvOut" : "SimpleOutput", "RecRBTime"));
	if (seconds <= 0) return;

	const QSignalBlocker spin_blocker(m_duration_spin);
	const QSignalBlocker slider_blocker(m_duration_slider);
	m_duration_spin->setValue(seconds);
	m_duration_slider->setValue(seconds);
}

void RecordingSettingsPage::load_scale_from(config_t *cfg)
{
	const QString scale = read_string(cfg, "Video", "ScaleType");
	if (scale.isEmpty()) return;
	if (m_adv_scale_combo->findData(scale) < 0) m_adv_scale_combo->addItem(scale, scale);
	m_adv_scale_combo->setCurrentIndex(m_adv_scale_combo->findData(scale));
}

void RecordingSettingsPage::refresh_displays()
{
	if (m_apply_pending || has_draft()) return;

	fill_display_combo();
	on_display_changed(m_display_combo->currentIndex());
	load_from_profile(obs_frontend_get_profile_config());
}

// "Automatic" first, then every connected display; the previous choice stays selected when still connected.
void RecordingSettingsPage::fill_display_combo()
{
	const QSignalBlocker blocker(m_display_combo);
	const QString previous = m_display_combo->currentData().toString();

	m_display_combo->clear();
	m_display_combo->addItem(tr_text("PlayTape.Rec.DisplayAuto", "Automatycznie — monitor główny (zalecane)"), QString());

	const auto displays = core::RecordingProfileService::detect_displays();
	int select_index = 0;
	for (size_t i = 0; i < displays.size(); ++i) {
		const QString device = QString::fromStdString(displays[i].device_id);
		m_display_combo->addItem(QString::fromStdString(displays[i].name), device);
		if (!device.isEmpty() && previous == device) select_index = static_cast<int>(i + 1);
	}
	m_display_combo->setCurrentIndex(select_index);
}

// The resolutions offered for this display; P0-5: AUTO follows the native size, a manual pick is kept.
void RecordingSettingsPage::fill_resolution_combo(const core::DisplayInfo &display)
{
	const QSignalBlocker blocker(m_res_combo);
	const QPoint previous = m_res_combo->currentData().toPoint();
	m_res_combo->clear();

	const auto offered = core::RecordingProfileService::get_standard_resolutions(display.width, display.height);
	for (const auto &res : offered) {
		const QString label = QString("%1 × %2").arg(res.first).arg(res.second) +
				      tag_suffix(logic::resolution_tag(res.first, res.second, display.width, display.height));
		m_res_combo->addItem(label, QPoint(res.first, res.second));
	}
	m_res_combo->setCurrentIndex(
		logic::resolution_index_to_keep(offered, {previous.x(), previous.y()}, {display.width, display.height}));
}

void RecordingSettingsPage::on_display_changed(int combo_index)
{
	if (m_updating || combo_index < 0) return;
	const auto displays = core::RecordingProfileService::detect_displays();
	if (displays.empty()) return;

	const auto device = m_display_combo->itemData(combo_index).toString().toStdString();
	const core::DisplayInfo display = display_or_primary(displays, device);
	fill_resolution_combo(display);

	const QPoint active = m_res_combo->currentData().toPoint();
	m_adv_width_spin->setValue(active.x() > 0 ? active.x() : static_cast<int>(display.width));
	m_adv_height_spin->setValue(active.y() > 0 ? active.y() : static_cast<int>(display.height));
	update_summary();
}

} // namespace playtape::frontend
