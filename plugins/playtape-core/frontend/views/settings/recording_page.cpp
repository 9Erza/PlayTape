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

void RecordingSettingsPage::load_from_obs()
{
	if (!has_draft() && !m_apply_pending) {
		load_from_profile(obs_frontend_get_profile_config());
	}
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

// Resolution the summary is computed for: the custom size when advanced, else the selected one (1080p fallback).
QPoint RecordingSettingsPage::summary_resolution() const
{
	if (m_advanced_toggle->isChecked()) return QPoint(m_adv_width_spin->value(), m_adv_height_spin->value());
	const QPoint selected = m_res_combo->currentData().toPoint();
	return selected.x() > 0 && selected.y() > 0 ? selected : QPoint(1920, 1080);
}

unsigned RecordingSettingsPage::summary_fps() const
{
	return m_advanced_toggle->isChecked() ? static_cast<unsigned>(m_adv_fps_spin->value())
					      : m_fps_combo->currentData().toUInt();
}

void RecordingSettingsPage::update_summary()
{
	if (m_updating) return;

	const QPoint resolution = summary_resolution();
	const uint32_t width = static_cast<uint32_t>(resolution.x());
	const uint32_t height = static_cast<uint32_t>(resolution.y());
	const uint32_t fps = summary_fps();
	const auto codec = core::video_codec_from_string(m_codec_combo->currentData().toString().toStdString());
	const auto rate_control = m_rc_combo->currentIndex() == 1 ? core::RateControlMode::CBR : core::RateControlMode::CQP;
	const auto bitrate = static_cast<uint32_t>(m_cbr_spin->value());

	// Dynamic RAM limit for the replay buffer.
	const auto seconds = static_cast<uint32_t>(m_duration_spin->value());
	const uint32_t ram_mb = core::RecordingProfileService::calculate_recommended_replay_memory_mb(
		seconds, bitrate, rate_control, width, height, fps, codec);
	m_ram_calc_lbl->setText(
		QString(tr_text("PlayTape.Rec.RamEstimate", "Szacowane zużycie RAM bufora: ~%1 MB (dynamicznie przydzielane dla %2x%3 @ %4 FPS, %5s)"))
			.arg(ram_mb)
			.arg(width)
			.arg(height)
			.arg(fps)
			.arg(seconds));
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

// True when OBS now has another profile than the one the draft was read from.
static bool profile_changed_since(const config_data *baseline, const QString &baseline_name)
{
	return obs_frontend_get_profile_config() != baseline ||
	       (baseline && RecordingSettingsPage::active_profile_name() != baseline_name);
}

void RecordingSettingsPage::discard_draft()
{
	if (m_apply_pending) return;
	m_status_msg->clear();
	if (profile_changed_since(m_baseline_profile, m_baseline_profile_name)) {
		m_draft_ready = false;
		refresh_displays();
		return;
	}
	restore_draft_controls(m_applied);
}

void RecordingSettingsPage::restore_draft_controls(const Draft &saved)
{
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
	if (profile_changed_since(m_baseline_profile, m_baseline_profile_name)) load_from_obs();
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

} // namespace playtape::frontend
