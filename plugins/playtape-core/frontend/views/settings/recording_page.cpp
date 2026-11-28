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
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTimer>
#include <QVBoxLayout>

namespace playtape::frontend {

RecordingSettingsPage::RecordingSettingsPage(QWidget *parent) : QWidget(parent)
{
	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(16);
	outer->setAlignment(Qt::AlignTop | Qt::AlignLeft);

	auto *form_host = new QWidget(this);
	form_host->setMaximumWidth(960);
	form_host->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	auto *form_layout = new QVBoxLayout(form_host);
	form_layout->setContentsMargins(0, 0, 0, 0);
	form_layout->setSpacing(16);
	outer->addWidget(form_host);

	// --- Recording parameters card (M4-E) ---
	auto *recording_card = new QFrame(this);
	recording_card->setProperty("class", "PlayTapeCard");
	auto *rec_layout = new QVBoxLayout(recording_card);
	rec_layout->setSpacing(14);

	auto *rec_hdr = new QLabel(tr_text("PlayTape.Rec.MainHeader", "Główne Parametry Nagrywania i Enkoderów"), recording_card);
	rec_hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 14px;");
	rec_layout->addWidget(rec_hdr);

	// Hardware detection badges row
	auto *hw_badges_row = new QHBoxLayout();
	hw_badges_row->setSpacing(8);

	std::string gpu_name = EncoderManager::instance().get_primary_gpu_name();

	m_hardware_gpu_label = new QLabel(QString::fromStdString("GPU: " + gpu_name), recording_card);
	m_hardware_gpu_label->setVisible(!gpu_name.empty());
	m_hardware_gpu_label->setStyleSheet(
		"background-color: #161922; border: 1px solid #232838; border-radius: 4px; padding: 6px 10px; color: #cbd5e1; font-size: 11px; font-weight: 600;");
	hw_badges_row->addWidget(m_hardware_gpu_label);

	m_hardware_encoder_label =
		new QLabel(tr_text("PlayTape.Rec.EncoderPrefix", "Enkoder: ") + recording_encoder_label() + " • Hybrid MP4", recording_card);
	m_hardware_encoder_label->setStyleSheet(
		"background-color: #064e3b; border: 1px solid #047857; border-radius: 4px; padding: 6px 10px; color: #34d399; font-size: 11px; font-weight: 600;");
	hw_badges_row->addWidget(m_hardware_encoder_label);
	hw_badges_row->addStretch(1);
	rec_layout->addLayout(hw_badges_row);

	// Grid for primary parameters
	auto *param_grid = new QGridLayout();
	param_grid->setSpacing(10);

	// 0. Replay duration (the most frequent decision, first)
	auto *dur_lbl = new QLabel(tr_text("PlayTape.Rec.BufferLength", "Długość bufora powtórek:"), recording_card);
	dur_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px;");
	param_grid->addWidget(dur_lbl, 0, 0);

	auto *dur_box = new QHBoxLayout();
	m_duration_slider = new QSlider(Qt::Horizontal, recording_card);
	m_duration_slider->setRange(15, 300);
	m_duration_slider->setValue(static_cast<int>(Config::instance().data().replay_buffer_seconds));
	dur_box->addWidget(m_duration_slider, 1);

	m_duration_spin = new QSpinBox(recording_card);
	m_duration_spin->setRange(15, 300);
	m_duration_spin->setSuffix(" s");
	m_duration_spin->setValue(static_cast<int>(Config::instance().data().replay_buffer_seconds));
	dur_box->addWidget(m_duration_spin);
	connect(m_duration_slider, &QSlider::valueChanged, m_duration_spin, &QSpinBox::setValue);
	connect(m_duration_spin, &QSpinBox::valueChanged, m_duration_slider, &QSlider::setValue);
	connect(m_duration_spin, &QSpinBox::valueChanged, this, &RecordingSettingsPage::on_duration_changed);
	param_grid->addLayout(dur_box, 0, 1);

	// 1. Display selection
	auto *disp_lbl = new QLabel(tr_text("PlayTape.Rec.SourceDisplay", "Ekran źródłowy:"), recording_card);
	disp_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px; min-width: 150px;");
	param_grid->addWidget(disp_lbl, 1, 0);

	m_display_combo = new QComboBox(recording_card);
	m_display_combo->setMaximumWidth(480);
	connect(m_display_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&RecordingSettingsPage::on_display_changed);
	param_grid->addWidget(m_display_combo, 1, 1);

	// 2. Output Resolution
	auto *res_lbl = new QLabel(tr_text("PlayTape.Rec.OutputResolution", "Rozdzielczość wyjściowa:"), recording_card);
	res_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px;");
	param_grid->addWidget(res_lbl, 2, 0);

	m_res_combo = new QComboBox(recording_card);
	m_res_combo->setMaximumWidth(480);
	connect(m_res_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&RecordingSettingsPage::on_res_changed);
	param_grid->addWidget(m_res_combo, 2, 1);

	// 3. FPS
	auto *fps_lbl = new QLabel(tr_text("PlayTape.Rec.Fps", "Płynność klatek (FPS):"), recording_card);
	fps_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px;");
	param_grid->addWidget(fps_lbl, 3, 0);

	m_fps_combo = new QComboBox(recording_card);
	m_fps_combo->setMaximumWidth(480);
	m_fps_combo->addItem(tr_text("PlayTape.Rec.Fps60", "60 FPS (Zalecane dla gier)"), 60);
	m_fps_combo->addItem(tr_text("PlayTape.Rec.Fps30", "30 FPS (Oszczędne dla słabszych GPU)"), 30);
	m_fps_combo->addItem(tr_text("PlayTape.Rec.Fps120", "120 FPS (Wysoka płynność / High Refresh)"), 120);
	m_fps_combo->setCurrentIndex(0);
	connect(m_fps_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&RecordingSettingsPage::on_fps_changed);
	param_grid->addWidget(m_fps_combo, 3, 1);

	// 4. Codec
	auto *codec_lbl = new QLabel(tr_text("PlayTape.Rec.Codec", "Kodek wideo:"), recording_card);
	codec_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px;");
	param_grid->addWidget(codec_lbl, 4, 0);

	m_codec_combo = new QComboBox(recording_card);
	m_codec_combo->setMaximumWidth(480);
	m_codec_combo->addItem(tr_text("PlayTape.Rec.CodecH264", "H.264 / AVC (Zalecany, maksymalna kompatybilność)"), "h264");
	m_codec_combo->addItem(tr_text("PlayTape.Rec.CodecAV1", "AV1 (Najlepsza jakość / rozmiar, nowszy sprzęt)"), "av1");
	m_codec_combo->addItem(tr_text("PlayTape.Rec.CodecHEVC", "HEVC / H.265 (Wysoka wydajność sprzętowa)"), "hevc");
	{
		// E-04: start from the codec OBS really records with, not always H.264.
		std::string current_id;
		EncoderManager::instance().current_recording_encoder(&current_id);
		const int idx = m_codec_combo->findData(
			QString::fromStdString(logic::codec_of_encoder_id(current_id)));
		if (idx >= 0) {
			m_codec_combo->setCurrentIndex(idx);
		}
	}
	connect(m_codec_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&RecordingSettingsPage::on_codec_changed);
	param_grid->addWidget(m_codec_combo, 4, 1);

	// 5. Rate Control
	auto *rc_lbl = new QLabel(tr_text("PlayTape.Rec.RateControl", "Tryb jakości (Rate Control):"), recording_card);
	rc_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px;");
	param_grid->addWidget(rc_lbl, 5, 0);

	m_rc_combo = new QComboBox(recording_card);
	m_rc_combo->setMaximumWidth(480);
	m_rc_combo->addItem(tr_text("PlayTape.Rec.RcCqp", "Stała jakość (CQP 22, zalecana — wysoka jakość wizualna)"), "cqp");
	m_rc_combo->addItem(tr_text("PlayTape.Rec.RcCbr", "Stały bitrate (CBR — zoptymalizowany pod rozdzielczość)"), "cbr");
	connect(m_rc_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&RecordingSettingsPage::on_rc_changed);
	param_grid->addWidget(m_rc_combo, 5, 1);

	// 6. CBR Bitrate (active when CBR selected)
	m_cbr_lbl = new QLabel(tr_text("PlayTape.Rec.CbrBitrate", "Przepływność CBR (kbps):"), recording_card);
	m_cbr_lbl->setStyleSheet("color: #cbd5e1; font-weight: 600; font-size: 12px;");
	param_grid->addWidget(m_cbr_lbl, 6, 0);

	m_cbr_spin = new QSpinBox(recording_card);
	m_cbr_spin->setRange(2000, 150000);
	m_cbr_spin->setMaximumWidth(220);
	m_cbr_spin->setSingleStep(500);
	m_cbr_spin->setSuffix(" kbps");
	m_cbr_spin->setValue(12000);
	connect(m_cbr_spin, QOverload<int>::of(&QSpinBox::valueChanged), this, &RecordingSettingsPage::on_cbr_changed);
	param_grid->addWidget(m_cbr_spin, 6, 1);
	m_cbr_lbl->setVisible(false);
	m_cbr_spin->setVisible(false);

	rec_layout->addLayout(param_grid);

	auto *duration_hint = new QLabel(
		tr_text("PlayTape.Rec.DurationHint",
			"Zmiana działa od razu przy zatrzymanym buforze. Podczas gry zostanie zastosowana po jego zatrzymaniu."),
		recording_card);
	duration_hint->setWordWrap(true);
	duration_hint->setStyleSheet("color: #64748b; font-size: 11px;");
	rec_layout->addWidget(duration_hint);

	// Dynamic RAM calculation badge
	m_ram_calc_lbl = new QLabel(tr_text("PlayTape.Rec.RamInitial", "Szacowane zużycie RAM bufora: ~256 MB (dynamicznie przydzielane)"), recording_card);
	m_ram_calc_lbl->setStyleSheet(
		"background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 6px 12px; color: #38bdf8; font-size: 11px; font-weight: 600;");
	rec_layout->addWidget(m_ram_calc_lbl);

	// Automation checkboxes
	m_auto_replay_check = new QCheckBox(
		tr_text("PlayTape.Settings.AutoReplay", "Automatycznie uruchamiaj bufor po wykryciu gry"), recording_card);
	m_auto_replay_check->setChecked(Config::instance().data().auto_replay_buffer);
	connect(m_auto_replay_check, &QCheckBox::toggled, this, &RecordingSettingsPage::on_auto_replay_toggled);
	rec_layout->addWidget(m_auto_replay_check);

	m_auto_save_check = new QCheckBox(
		tr_text("PlayTape.Settings.AutoSaveOnExit", "Automatycznie zapisuj klip po zakończeniu gry"), recording_card);
	m_auto_save_check->setChecked(Config::instance().data().auto_save_on_game_exit);
	{
		auto *name_check = new QCheckBox(
			tr_text("PlayTape.Settings.NameClipsAfterGame", "Nazywaj klipy nazwą gry i datą (np. „Counter-Strike 2 2026-11-28 21-15-03”)"),
			recording_card);
		name_check->setChecked(Config::instance().data().name_clips_after_game);
		connect(name_check, &QCheckBox::toggled, this, &RecordingSettingsPage::on_name_clips_toggled);
		rec_layout->addWidget(name_check);

		// L-02b: optional "<recordings>/<game>/" sub-folders.
		auto *folders_check = new QCheckBox(
			tr_text("PlayTape.Settings.GameFolders", "Zapisuj klipy w osobnym folderze dla każdej gry"), recording_card);
		folders_check->setChecked(Config::instance().data().clips_in_game_folders);
		connect(folders_check, &QCheckBox::toggled, this, [](bool checked) {
			Config::instance().update([&](ConfigData &d) { d.clips_in_game_folders = checked; });
		});
		rec_layout->addWidget(folders_check);
	}
	connect(m_auto_save_check, &QCheckBox::toggled, this, &RecordingSettingsPage::on_auto_save_toggled);
	rec_layout->addWidget(m_auto_save_check);

	// Advanced Settings Collapsible Container
	m_advanced_toggle =
		new QCheckBox(tr_text("PlayTape.Rec.Advanced", "Włącz zaawansowane parametry enkodera i skalowania (dla ekspertów)"), recording_card);
	m_advanced_toggle->setStyleSheet("font-weight: 700; color: #a855f7; margin-top: 6px;");
	connect(m_advanced_toggle, &QCheckBox::toggled, this, &RecordingSettingsPage::on_advanced_toggled);
	rec_layout->addWidget(m_advanced_toggle);

	m_advanced_container = new QWidget(recording_card);
	m_advanced_container->setStyleSheet(
		"background-color: #131620; border: 1px solid #232838; border-radius: 6px; padding: 10px;");
	m_advanced_container->setVisible(false);
	auto *adv_layout = new QGridLayout(m_advanced_container);
	adv_layout->setSpacing(10);

	// Custom WxH
	auto *c_res_lbl = new QLabel(tr_text("PlayTape.Rec.CustomRes", "Własna rozdzielczość (szer x wys):"), m_advanced_container);
	adv_layout->addWidget(c_res_lbl, 0, 0);
	auto *c_res_box = new QHBoxLayout();
	m_adv_width_spin = new QSpinBox(m_advanced_container);
	m_adv_width_spin->setRange(640, 7680);
	m_adv_width_spin->setValue(1920);
	m_adv_width_spin->setSingleStep(2);
	c_res_box->addWidget(m_adv_width_spin);
	auto *x_lbl = new QLabel("x", m_advanced_container);
	x_lbl->setAlignment(Qt::AlignCenter);
	c_res_box->addWidget(x_lbl);
	m_adv_height_spin = new QSpinBox(m_advanced_container);
	m_adv_height_spin->setRange(360, 4320);
	m_adv_height_spin->setValue(1080);
	m_adv_height_spin->setSingleStep(2);
	c_res_box->addWidget(m_adv_height_spin);
	adv_layout->addLayout(c_res_box, 0, 1);

	// Custom FPS
	auto *c_fps_lbl = new QLabel(tr_text("PlayTape.Rec.CustomFps", "Własny klatkaż FPS:"), m_advanced_container);
	adv_layout->addWidget(c_fps_lbl, 1, 0);
	m_adv_fps_spin = new QSpinBox(m_advanced_container);
	m_adv_fps_spin->setRange(15, 240);
	m_adv_fps_spin->setValue(60);
	adv_layout->addWidget(m_adv_fps_spin, 1, 1);

	// CQP quality factor
	auto *c_cqp_lbl = new QLabel(tr_text("PlayTape.Rec.CqpValue", "Wartość CQP (stała jakość, niższa = lepsza):"), m_advanced_container);
	adv_layout->addWidget(c_cqp_lbl, 2, 0);
	auto *c_cqp_box = new QHBoxLayout();
	m_adv_cqp_slider = new QSlider(Qt::Horizontal, m_advanced_container);
	m_adv_cqp_slider->setRange(15, 35);
	m_adv_cqp_slider->setValue(22);
	c_cqp_box->addWidget(m_adv_cqp_slider, 1);
	m_adv_cqp_spin = new QSpinBox(m_advanced_container);
	m_adv_cqp_spin->setRange(15, 35);
	m_adv_cqp_spin->setValue(22);
	c_cqp_box->addWidget(m_adv_cqp_spin);
	connect(m_adv_cqp_slider, &QSlider::valueChanged, m_adv_cqp_spin, &QSpinBox::setValue);
	connect(m_adv_cqp_spin, &QSpinBox::valueChanged, m_adv_cqp_slider, &QSlider::setValue);
	adv_layout->addLayout(c_cqp_box, 2, 1);

	// Keyframe interval
	auto *key_lbl = new QLabel(tr_text("PlayTape.Rec.Keyframe", "Interwał klatek kluczowych (Keyframe):"), m_advanced_container);
	adv_layout->addWidget(key_lbl, 3, 0);
	m_adv_keyint_spin = new QSpinBox(m_advanced_container);
	m_adv_keyint_spin->setRange(1, 5);
	m_adv_keyint_spin->setValue(2);
	m_adv_keyint_spin->setSuffix(" s");
	adv_layout->addWidget(m_adv_keyint_spin, 3, 1);

	// Encoder Preset
	auto *preset_lbl = new QLabel(tr_text("PlayTape.Rec.GpuPreset", "Preset kodowania GPU:"), m_advanced_container);
	adv_layout->addWidget(preset_lbl, 4, 0);
	m_adv_preset_combo = new QComboBox(m_advanced_container);
	m_adv_preset_combo->addItem(tr_text("PlayTape.Rec.PresetQuality", "Jakość (Quality — zalecana)"), "quality");
	m_adv_preset_combo->addItem(tr_text("PlayTape.Rec.PresetBalanced", "Zrównoważony (Balanced)"), "balanced");
	m_adv_preset_combo->addItem(tr_text("PlayTape.Rec.PresetSpeed", "Szybkość (Speed / Low Latency)"), "speed");
	adv_layout->addWidget(m_adv_preset_combo, 4, 1);

	// Downscale filter
	auto *scale_lbl = new QLabel(tr_text("PlayTape.Rec.ScaleFilter", "Filtr skalowania downscale:"), m_advanced_container);
	adv_layout->addWidget(scale_lbl, 5, 0);
	m_adv_scale_combo = new QComboBox(m_advanced_container);
	m_adv_scale_combo->addItem(tr_text("PlayTape.Rec.ScaleLanczos", "Lanczos (36 próbek, najwyższa ostrość detali)"), "lanczos");
	m_adv_scale_combo->addItem(tr_text("PlayTape.Rec.ScaleBicubic", "Bicubic (16 próbek, standardowy)"), "bicubic");
	adv_layout->addWidget(m_adv_scale_combo, 5, 1);

	rec_layout->addWidget(m_advanced_container);

	// Action buttons row: [Przywróć zalecane] and [Zastosuj parametry nagrywania]
	auto *action_btn_row = new QHBoxLayout();
	action_btn_row->setSpacing(10);

	m_reset_btn = new QPushButton(tr_text("PlayTape.Settings.RestoreRecommended", "Przywróć zalecane"),
				      recording_card);
	m_reset_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_reset_btn, &QPushButton::clicked, this, &RecordingSettingsPage::on_reset_clicked);
	action_btn_row->addWidget(m_reset_btn);

	action_btn_row->addStretch(1);

	m_status_msg = new QLabel("", recording_card);
	m_status_msg->setStyleSheet("color: #4ade80; font-weight: 600; font-size: 11px;");
	action_btn_row->addWidget(m_status_msg);

	m_apply_btn = new QPushButton(tr_text("PlayTape.Rec.Apply", "Zastosuj parametry nagrywania"), recording_card);
	m_apply_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_apply_btn, &QPushButton::clicked, this, &RecordingSettingsPage::on_apply_clicked);
	action_btn_row->addWidget(m_apply_btn);

	rec_layout->addLayout(action_btn_row);

	// --- Output folder card ---
	auto *folder_card = new QFrame(this);
	folder_card->setProperty("class", "PlayTapeCard");
	auto *folder_layout = new QVBoxLayout(folder_card);
	folder_layout->setSpacing(10);

	auto *folder_hdr =
		new QLabel(tr_text("PlayTape.Settings.FolderGroup", "Katalog Zapisu Nagrań i Klipów"), folder_card);
	folder_hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	folder_layout->addWidget(folder_hdr);

	auto *folder_desc = new QLabel(
		tr_text("PlayTape.Settings.FolderDesc",
			"Miejsce na dysku, w którym zapisywane są powtórki (Replay Buffer) oraz pełne nagrania."),
		folder_card);
	folder_desc->setStyleSheet("color: #94a3b8; font-size: 11px;");
	folder_layout->addWidget(folder_desc);

	auto *path_row = new QHBoxLayout();
	char *rec_path = obs_frontend_get_current_record_output_path();
	QString current_path = rec_path ? QString::fromUtf8(rec_path) : "";
	if (rec_path) {
		bfree(rec_path);
	}

	if (current_path.isEmpty()) {
		current_path = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + "/PlayTape";
	}

	m_output_folder_label = new QLabel(current_path, folder_card);
	m_output_folder_label->setStyleSheet(
		"background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 6px 10px; color: #cbd5e1;");
	path_row->addWidget(m_output_folder_label, 1);

	auto *browse_btn = new QPushButton(tr_text("PlayTape.Settings.Browse", "Przeglądaj..."), folder_card);
	browse_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(browse_btn, &QPushButton::clicked, this, &RecordingSettingsPage::on_browse_folder_clicked);
	path_row->addWidget(browse_btn);

	auto *reset_folder_btn =
		new QPushButton(tr_text("PlayTape.Settings.ResetFolder", "Ustaw domyślny"), folder_card);
	reset_folder_btn->setProperty("class", "PlayTapeSecondaryBtn");
	reset_folder_btn->setToolTip(tr_text("PlayTape.Rec.ResetFolderTip", "Przywróć domyślny folder (%USERPROFILE%\\Videos\\PlayTape)"));
	connect(reset_folder_btn, &QPushButton::clicked, this, &RecordingSettingsPage::on_reset_folder_clicked);
	path_row->addWidget(reset_folder_btn);

	folder_layout->addLayout(path_row);

	// Warning badge if folder points to internal build directory
	bool is_test_dir = current_path.contains("test-output", Qt::CaseInsensitive) ||
			   current_path.contains("RelWithDebInfo", Qt::CaseInsensitive);
	m_folder_warning_badge = new QLabel(
		tr_text("PlayTape.Settings.FolderWarning",
			"Uwaga: katalog wskazuje na folder deweloperski kompilacji! Kliknij 'Ustaw domyślny'."),
		folder_card);
	m_folder_warning_badge->setStyleSheet("color: #f87171; font-size: 11px; font-weight: 600; padding: 4px;");
	m_folder_warning_badge->setVisible(is_test_dir);
	folder_layout->addWidget(m_folder_warning_badge);

	auto *folder_hint = new QLabel(
		tr_text("PlayTape.Rec.FolderHint",
			"Nowe nagrania trafią tutaj od razu. Istniejące pliki nie są przenoszone ani usuwane."),
		folder_card);
	folder_hint->setWordWrap(true);
	folder_hint->setStyleSheet("color: #64748b; font-size: 11px;");
	folder_layout->addWidget(folder_hint);

	// UX-07b: optional library size limit; over it the oldest non-favorite clips go to the Recycle Bin.
	{
		auto *limit_row = new QHBoxLayout();
		auto *limit_lbl = new QLabel(tr_text("PlayTape.Settings.LibraryLimit", "Maksymalny rozmiar biblioteki:"), folder_card);
		limit_lbl->setStyleSheet("font-weight: 600;");
		auto *limit_spin = new QSpinBox(folder_card);
		limit_spin->setRange(0, 10000);
		limit_spin->setSingleStep(10);
		limit_spin->setSuffix(" GB");
		limit_spin->setSpecialValueText(tr_text("PlayTape.Settings.LibraryLimitOff", "bez limitu"));
		limit_spin->setValue(Config::instance().data().library_limit_gb);
		limit_spin->setMinimumWidth(130);
		limit_row->addWidget(limit_lbl);
		limit_row->addWidget(limit_spin);
		limit_row->addStretch(1);
		folder_layout->addLayout(limit_row);
		m_limit_preview = new QLabel(folder_card);
		m_limit_preview->setWordWrap(true);
		m_limit_preview->setStyleSheet("color: #94a3b8; font-size: 11px;");
		folder_layout->addWidget(m_limit_preview);
		connect(limit_spin, &QSpinBox::valueChanged, this, [this](int gb) {
			Config::instance().update([gb](ConfigData &d) { d.library_limit_gb = gb; });
			update_limit_preview(gb);
		});
		update_limit_preview(limit_spin->value());
	}

	// Folder first: choosing where clips go is a more frequent decision than encoder tuning.
	form_layout->addWidget(folder_card);
	form_layout->addWidget(recording_card);

	refresh_displays();
}

void RecordingSettingsPage::load_from_obs()
{
	config_t *cfg = obs_frontend_get_profile_config();
	if (!cfg) {
		return; // tests / no profile: keep the defaults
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
	if (m_rc_combo && !advanced_mode) {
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

	m_updating = false;
	update_summary();
}

void RecordingSettingsPage::refresh_displays()
{
	if (m_display_combo) {
		m_display_combo->blockSignals(true);
		int prev_data = m_display_combo->currentData().toInt();

		m_display_combo->clear();
		m_display_combo->addItem(tr_text("PlayTape.Rec.DisplayAuto", "Automatycznie — monitor główny (zalecane)"), -1);

		auto displays = core::RecordingProfileService::detect_displays();
		int select_index = 0; // Default to "Automatycznie — monitor główny"
		for (size_t i = 0; i < displays.size(); ++i) {
			m_display_combo->addItem(QString::fromStdString(displays[i].name), static_cast<int>(i));
			if (prev_data >= 0 && prev_data == static_cast<int>(i)) {
				select_index = static_cast<int>(i + 1);
			}
		}

		m_display_combo->setCurrentIndex(select_index);
		m_display_combo->blockSignals(false);
	}
	on_display_changed(m_display_combo ? m_display_combo->currentIndex() : 0);
	load_from_obs();
}

void RecordingSettingsPage::on_display_changed(int combo_index)
{
	if (m_updating || combo_index < 0) return;
	auto displays = core::RecordingProfileService::detect_displays();
	if (displays.empty()) return;

	int chosen_data = m_display_combo ? m_display_combo->itemData(combo_index).toInt() : -1;
	core::DisplayInfo disp;
	if (chosen_data < 0 || chosen_data >= static_cast<int>(displays.size())) {
		disp = core::RecordingProfileService::get_primary_display();
	} else {
		disp = displays[chosen_data];
	}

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
	m_updating = true;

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
	if (m_fps_combo) {
		fps = m_fps_combo->currentData().toUInt();
	}

	std::string codec_str = "h264";
	if (m_codec_combo) {
		codec_str = m_codec_combo->currentData().toString().toStdString();
	}
	auto codec_enum = core::video_codec_from_string(codec_str);

	bool is_cbr = (m_rc_combo && m_rc_combo->currentIndex() == 1);
	auto rc_enum = is_cbr ? core::RateControlMode::CBR : core::RateControlMode::CQP;

	// Calculate canonical or interpolated CBR bitrate
	uint32_t calc_cbr = core::RecordingProfileService::calculate_cbr_bitrate_kbps(width, height, fps, codec_enum);
	if (m_cbr_spin) {
		m_cbr_spin->blockSignals(true);
		m_cbr_spin->setValue(calc_cbr);
		m_cbr_spin->blockSignals(false);
	}

	// Calculate dynamic RAM limit for Replay Buffer
	uint32_t dur = m_duration_spin ? static_cast<uint32_t>(m_duration_spin->value()) : 60;
	uint32_t ram_mb = core::RecordingProfileService::calculate_recommended_replay_memory_mb(
		dur, calc_cbr, rc_enum, width, height, fps, codec_enum);

	if (m_ram_calc_lbl) {
		m_ram_calc_lbl->setText(
			QString(tr_text("PlayTape.Rec.RamEstimate", "Szacowane zużycie RAM bufora: ~%1 MB (dynamicznie przydzielane dla %2x%3 @ %4 FPS, %5s)"))
				.arg(ram_mb)
				.arg(width)
				.arg(height)
				.arg(fps)
				.arg(dur));
	}

	// Update Encoder badge
	auto best_enc = EncoderManager::instance().find_best_for_codec(codec_str);
	if (m_hardware_encoder_label) {
		QString enc_disp = best_enc ? QString::fromStdString(best_enc->display_name)
					    : tr_text("PlayTape.Encoder.Unknown", "nieznany");
		if (best_enc && logic::codec_of_encoder_id(best_enc->simple_name) != codec_str) {
			enc_disp += " — " + tr_text("PlayTape.Encoder.CodecUnavailable",
						     "wybrany kodek nie jest dostępny sprzętowo");
		}
		m_hardware_encoder_label->setText(tr_text("PlayTape.Rec.EncoderPrefix", "Enkoder: ") + enc_disp + " • Format: Hybrid MP4");
	}

	m_updating = false;
}

void RecordingSettingsPage::on_reset_clicked()
{
	m_updating = true;
	auto defaults = core::RecordingProfileService::get_recommended_settings();

	if (m_display_combo) m_display_combo->setCurrentIndex(0); // tr_text("PlayTape.Rec.DisplayAuto", "Automatycznie — monitor główny (zalecane)")
	on_display_changed(0);

	if (m_fps_combo) m_fps_combo->setCurrentIndex(0);     // 60 FPS
	if (m_codec_combo) m_codec_combo->setCurrentIndex(0); // H.264 (DEC-1)
	if (m_rc_combo) {
		m_rc_combo->setCurrentIndex(0); // CQP
		if (m_cbr_lbl) m_cbr_lbl->setVisible(false);
		if (m_cbr_spin) m_cbr_spin->setVisible(false);
	}
	if (m_duration_slider) m_duration_slider->setValue(60);
	if (m_duration_spin) m_duration_spin->setValue(60);
	if (m_advanced_toggle) {
		m_advanced_toggle->setChecked(false);
		if (m_advanced_container) m_advanced_container->setVisible(false);
	}
	if (m_adv_cqp_slider) m_adv_cqp_slider->setValue(22);
	if (m_adv_cqp_spin) m_adv_cqp_spin->setValue(22);
	if (m_adv_keyint_spin) m_adv_keyint_spin->setValue(2);
	if (m_adv_preset_combo) m_adv_preset_combo->setCurrentIndex(0);
	if (m_adv_scale_combo) m_adv_scale_combo->setCurrentIndex(0);

	m_updating = false;
	update_summary();

	if (m_status_msg) {
		m_status_msg->setText(tr_text("PlayTape.Settings.RestoredRecommended",
					      "Przywrócono zalecane parametry. Kliknij „Zastosuj”, aby je zapisać."));
		QTimer::singleShot(3000, this, [this]() {
			if (m_status_msg) m_status_msg->clear();
		});
	}
}

void RecordingSettingsPage::on_apply_clicked()
{
	core::RecordingSettings s;
	auto displays = core::RecordingProfileService::detect_displays();
	int chosen_data = m_display_combo ? m_display_combo->currentData().toInt() : -1;
	core::DisplayInfo disp;
	if (chosen_data < 0 || chosen_data >= static_cast<int>(displays.size())) {
		disp = core::RecordingProfileService::get_primary_display();
		s.monitor_id = disp.id;
	} else {
		disp = displays[chosen_data];
		s.monitor_id = disp.id;
	}

	s.base_width = disp.width;
	s.base_height = disp.height;

	if (m_advanced_toggle && m_advanced_toggle->isChecked() && m_adv_width_spin && m_adv_height_spin) {
		s.output_width = static_cast<uint32_t>(m_adv_width_spin->value());
		s.output_height = static_cast<uint32_t>(m_adv_height_spin->value());
		s.fps = static_cast<uint32_t>(m_adv_fps_spin ? m_adv_fps_spin->value() : 60);
		s.quality_cqp = m_adv_cqp_spin ? m_adv_cqp_spin->value() : 22;
		s.keyframe_interval_sec = m_adv_keyint_spin ? m_adv_keyint_spin->value() : 2;
		s.preset = m_adv_preset_combo
			? core::encoder_preset_from_string(m_adv_preset_combo->currentData().toString().toStdString())
			: core::EncoderPreset::Quality;
		s.advanced_mode_enabled = true;
	} else {
		QPoint pt = m_res_combo ? m_res_combo->currentData().toPoint() : QPoint(disp.width, disp.height);
		s.output_width = (pt.x() > 0) ? pt.x() : disp.width;
		s.output_height = (pt.y() > 0) ? pt.y() : disp.height;
		s.fps = m_fps_combo ? m_fps_combo->currentData().toUInt() : 60;
		s.quality_cqp = 22;
		s.keyframe_interval_sec = 2;
		s.preset = core::EncoderPreset::Quality;
		s.advanced_mode_enabled = false;
	}

	std::string codec_str = m_codec_combo ? m_codec_combo->currentData().toString().toStdString() : "h264";
	s.codec = core::video_codec_from_string(codec_str);
	s.rate_control = (m_rc_combo && m_rc_combo->currentIndex() == 1) ? core::RateControlMode::CBR
									  : core::RateControlMode::CQP;
	s.target_bitrate_kbps = m_cbr_spin ? static_cast<uint32_t>(m_cbr_spin->value()) : 12000;
	s.replay_duration_sec = m_duration_spin ? static_cast<uint32_t>(m_duration_spin->value()) : 60;
	s.replay_memory_mb = core::RecordingProfileService::calculate_recommended_replay_memory_mb(
		s.replay_duration_sec, s.target_bitrate_kbps, s.rate_control, s.output_width, s.output_height, s.fps,
		s.codec);

	auto enc = EncoderManager::instance().find_best_for_codec(codec_str);
	s.encoder_id = enc ? enc->simple_name : "x264";

	if (m_output_folder_label) {
		s.output_path = m_output_folder_label->text().toStdString();
	}

	// Safe Change Check: If Replay buffer is active, warn and gracefully restart
	auto &replay = ServiceManager::instance().replay_controller();
	bool replay_active = (replay.state() == ReplayState::Buffering) || obs_frontend_replay_buffer_active();

	auto apply_routine = [this, s]() {
		core::RecordingProfileService::apply_settings_to_obs(s);

		config_t *cfg = obs_frontend_get_profile_config();
		if (cfg) {
			config_set_uint(cfg, "Video", "BaseCX", s.base_width);
			config_set_uint(cfg, "Video", "BaseCY", s.base_height);
			config_set_uint(cfg, "Video", "OutputCX", s.output_width);
			config_set_uint(cfg, "Video", "OutputCY", s.output_height);
			config_set_uint(cfg, "Video", "FPSCommon", s.fps);
			config_set_uint(cfg, "Video", "FPSInt", s.fps);
			config_set_uint(cfg, "Video", "FPSNum", s.fps);
			config_set_uint(cfg, "Video", "FPSDen", 1);
			config_set_string(cfg, "Video", "ScaleType", "lanczos");

			config_set_string(cfg, "SimpleOutput", "RecFormat2", "hybrid_mp4");
			config_set_string(cfg, "SimpleOutput", "RecEncoder", s.encoder_id.c_str());
			config_set_string(cfg, "SimpleOutput", "RecQuality",
					  (s.rate_control == core::RateControlMode::CBR) ? "Stream" : "HQ");
			if (s.rate_control == core::RateControlMode::CBR) {
				config_set_uint(cfg, "SimpleOutput", "VBitrate", s.target_bitrate_kbps);
			}
			config_set_uint(cfg, "SimpleOutput", "RecRBTime", s.replay_duration_sec);
			config_set_uint(cfg, "SimpleOutput", "RecRBSize", s.replay_memory_mb);
			config_save(cfg);
		}

		if (m_status_msg) {
			m_status_msg->setText(tr_text("PlayTape.Rec.Applied", "Zastosowano parametry nagrywania!"));
			QTimer::singleShot(3500, this, [this]() {
				if (m_status_msg) m_status_msg->clear();
			});
		}
	};

	if (replay_active) {
		auto reply = QMessageBox::question(
			this, tr_text("PlayTape.Rec.RestartTitle", "Aktywny bufor powtórek"),
			tr_text("PlayTape.Rec.RestartText",
				"Bufor powtórek działa. Aby zastosować nowe ustawienia (rozdzielczość, FPS, kodek), zostanie on "
				"bezpiecznie uruchomiony ponownie.\n\nUruchomić go ponownie teraz?"),
			QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
		if (reply != QMessageBox::Yes) {
			return;
		}

		// R-06: stop -> wait for REPLAY_BUFFER_STOPPED -> apply -> ResetVideo/ResetOutputs
		// -> start again with the same ownership. Never a fixed sleep.
		if (!replay.restart_with(apply_routine)) {
			// Buffer is controlled outside PlayTape: save settings, but do not touch it.
			apply_routine();
			if (m_status_msg) {
				m_status_msg->setText(
					tr_text("PlayTape.Rec.SavedExternal", "Zapisano ustawienia. Bufor powtórek jest kontrolowany poza PlayTape — zrestartuj go ręcznie."));
			}
		}
	} else {
		replay.restart_with(apply_routine);
	}
}

void RecordingSettingsPage::on_duration_changed(int value)
{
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
	update_limit_preview(Config::instance().data().library_limit_gb);
}

void RecordingSettingsPage::update_limit_preview(int gb)
{
	if (!m_limit_preview) {
		return;
	}
	const auto &idx = core::ClipIndexManager::instance();
	const auto plan = idx.plan_size_limit(logic::gigabytes_to_bytes(gb));
	const double total_gb = static_cast<double>(plan.total_bytes) / (1024.0 * 1024.0 * 1024.0);
	QString text;
	if (gb <= 0) {
		text = tr_text("PlayTape.Settings.LibraryLimitNone",
			       "Biblioteka zajmuje %1 GB. Bez limitu PlayTape nigdy sam nie usuwa klipów.")
			       .arg(total_gb, 0, 'f', 1);
	} else if (plan.ids.empty()) {
		text = tr_text("PlayTape.Settings.LibraryLimitOk",
			       "Biblioteka zajmuje %1 GB, mieści się w limicie. Po przekroczeniu najstarsze klipy (poza ulubionymi) trafią do Kosza.")
			       .arg(total_gb, 0, 'f', 1);
	} else {
		text = tr_text("PlayTape.Settings.LibraryLimitPreview",
			       "Biblioteka zajmuje %1 GB. Przy następnym zapisie do Kosza trafi %2 najstarszych klipów (%3 GB). Ulubione zostają.")
			       .arg(total_gb, 0, 'f', 1)
			       .arg(plan.ids.size())
			       .arg(static_cast<double>(plan.freed_bytes) / (1024.0 * 1024.0 * 1024.0), 0, 'f', 1);
	}
	m_limit_preview->setText(text);
}

void RecordingSettingsPage::on_name_clips_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.name_clips_after_game = checked; });
}

void RecordingSettingsPage::on_auto_save_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.auto_save_on_game_exit = checked; });
}

void RecordingSettingsPage::on_browse_folder_clicked()
{
	QString dir =
		QFileDialog::getExistingDirectory(this, tr_text("PlayTape.Settings.FolderGroup", "Katalog Nagrań"));
	set_output_folder(dir);
}

void RecordingSettingsPage::set_output_folder(const QString &dir)
{
	if (!dir.isEmpty()) {
		m_output_folder_label->setText(dir);
		QDir().mkpath(dir);

		config_t *profile_cfg = obs_frontend_get_profile_config();
		if (profile_cfg) {
			config_set_string(profile_cfg, "SimpleOutput", "FilePath", dir.toUtf8().constData());
			config_set_string(profile_cfg, "AdvOut", "RecFilePath", dir.toUtf8().constData());
			config_save_safe(profile_cfg, "tmp", "bak");
		}

		Config::instance().update([&](ConfigData &d) { d.recordings_path = dir.toStdString(); });

		bool is_test = dir.contains("test-output", Qt::CaseInsensitive) ||
			       dir.contains("RelWithDebInfo", Qt::CaseInsensitive);
		if (m_folder_warning_badge) {
			m_folder_warning_badge->setVisible(is_test);
		}
	}
}

void RecordingSettingsPage::apply_quick_preset(int width, int height, uint32_t fps, int buffer_seconds)
{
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
		const int idx = m_codec_combo->findData("h264"); // DEC-1
		if (idx >= 0) m_codec_combo->setCurrentIndex(idx);
	}
	if (m_rc_combo) {
		m_rc_combo->setCurrentIndex(0); // constant quality
		if (m_cbr_lbl) m_cbr_lbl->setVisible(false);
		if (m_cbr_spin) m_cbr_spin->setVisible(false);
	}
	if (m_duration_spin && buffer_seconds > 0) {
		m_duration_spin->setValue(buffer_seconds);
	}
	m_updating = false;
	update_summary();
	on_apply_clicked();
}

void RecordingSettingsPage::on_reset_folder_clicked()
{
	QString default_path = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + "/PlayTape";
	QDir().mkpath(default_path);
	m_output_folder_label->setText(default_path);

	config_t *profile_cfg = obs_frontend_get_profile_config();
	if (profile_cfg) {
		config_set_string(profile_cfg, "SimpleOutput", "FilePath", default_path.toUtf8().constData());
		config_set_string(profile_cfg, "AdvOut", "RecFilePath", default_path.toUtf8().constData());
		config_save_safe(profile_cfg, "tmp", "bak");
	}

	Config::instance().update([&](ConfigData &d) { d.recordings_path = default_path.toStdString(); });

	if (m_folder_warning_badge) {
		m_folder_warning_badge->setVisible(false);
	}
	emit notification_requested(tr_text("PlayTape.Rec.FolderReset", "Przywrócono domyślny folder nagrań: ") + default_path);
}

} // namespace playtape::frontend
