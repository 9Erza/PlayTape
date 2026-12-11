// QA-09a: construction of the "Nagrywanie" settings page (widgets, layout, signal wiring).
// Behaviour lives in recording_page.cpp (draft, apply) and recording_page_folder.cpp (output folder card).

#include "frontend/views/settings/recording_page.hpp"

#include "core/config.hpp"
#include "core/encoder_manager.hpp"
#include "frontend/encoder_label.hpp"
#include "frontend/tr_text.hpp"
#include "playtape/logic/encoder_selection.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

const char *kFieldLabelStyle = "color: #cbd5e1; font-weight: 600; font-size: 12px;";
const char *kWideFieldLabelStyle = "color: #cbd5e1; font-weight: 600; font-size: 12px; min-width: 150px;";
const char *kCardHeaderStyle = "font-weight: 700; color: #ffffff; font-size: 14px;";
const char *kHintStyle = "color: #64748b; font-size: 11px;";
const char *kInfoBadgeStyle =
	"background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 6px 12px; color: #38bdf8; font-size: 11px; font-weight: 600;";
const char *kGpuBadgeStyle =
	"background-color: #161922; border: 1px solid #232838; border-radius: 4px; padding: 6px 10px; color: #cbd5e1; font-size: 11px; font-weight: 600;";
const char *kEncoderBadgeStyle =
	"background-color: #064e3b; border: 1px solid #047857; border-radius: 4px; padding: 6px 10px; color: #34d399; font-size: 11px; font-weight: 600;";
const char *kAdvancedBoxStyle = "background-color: #131620; border: 1px solid #232838; border-radius: 6px; padding: 10px;";

constexpr int kComboMaxWidth = 480;

// Label in the first column of a form grid row.
QLabel *add_field_label(QGridLayout *grid, int row, const QString &text, QWidget *parent)
{
	auto *label = new QLabel(text, parent);
	label->setStyleSheet(kFieldLabelStyle);
	grid->addWidget(label, row, 0);
	return label;
}

QComboBox *add_field_combo(QGridLayout *grid, int row, QWidget *parent)
{
	auto *combo = new QComboBox(parent);
	combo->setMaximumWidth(kComboMaxWidth);
	grid->addWidget(combo, row, 1);
	return combo;
}

QLabel *make_hint(const QString &text, QWidget *parent)
{
	auto *hint = new QLabel(text, parent);
	hint->setWordWrap(true);
	hint->setStyleSheet(kHintStyle);
	return hint;
}

QCheckBox *make_checkbox(const QString &text, bool checked, QWidget *parent)
{
	auto *box = new QCheckBox(text, parent);
	box->setChecked(checked);
	return box;
}

QSpinBox *make_spin(int min, int max, int value, QWidget *parent)
{
	auto *spin = new QSpinBox(parent);
	spin->setRange(min, max);
	spin->setValue(value);
	return spin;
}

// E-04: the codec OBS really records with, so the page does not always start on H.264.
int current_codec_index(const QComboBox *combo)
{
	std::string current_id;
	EncoderManager::instance().current_recording_encoder(&current_id);
	return combo->findData(QString::fromStdString(logic::codec_of_encoder_id(current_id)));
}

} // namespace

RecordingSettingsPage::RecordingSettingsPage(QWidget *parent) : QWidget(parent)
{
	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(16);
	QVBoxLayout *form_layout = build_scaffold(outer);

	QFrame *recording_card = build_recording_card();
	QFrame *folder_card = build_folder_card();
	// Folder first: choosing where clips go is a more frequent decision than encoder tuning.
	form_layout->addWidget(folder_card);
	form_layout->addWidget(recording_card);

	build_action_bar(outer);

	for (auto *spin : {m_adv_width_spin, m_adv_height_spin, m_adv_fps_spin}) {
		connect(spin, &QSpinBox::valueChanged, this, &RecordingSettingsPage::update_summary);
	}
	connect(m_adv_scale_combo, &QComboBox::currentIndexChanged, this, &RecordingSettingsPage::update_draft_status);
	refresh_displays();
}

// Scrolling page with the heading; returns the layout the cards go into.
QVBoxLayout *RecordingSettingsPage::build_scaffold(QVBoxLayout *outer)
{
	auto *scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setFrameShape(QFrame::NoFrame);
	// Opaque viewport: otherwise a shorter page can reveal stale pixels from
	// the previously selected settings category at the bottom of the stack.
	scroll->setStyleSheet("QScrollArea, QWidget#qt_scrollarea_viewport { background: #0D1017; border: none; }");
	outer->addWidget(scroll, 1);

	auto *page = new QWidget(scroll);
	auto *page_layout = new QVBoxLayout(page);
	page_layout->setContentsMargins(0, 0, 16, 16);
	page_layout->setSpacing(16);
	auto *heading = new QLabel(tr_text("PlayTape.Ws.PageRecording", "Ustawienia Nagrywania i Akceleracji GPU"), page);
	heading->setObjectName("PlayTapeSettingsHeading");
	heading->setWordWrap(true);
	page_layout->addWidget(heading);
	scroll->setWidget(page);

	m_form_host = new QWidget(page);
	m_form_host->setMaximumWidth(960);
	m_form_host->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	auto *form_layout = new QVBoxLayout(m_form_host);
	form_layout->setContentsMargins(0, 0, 0, 0);
	form_layout->setSpacing(16);
	page_layout->addWidget(m_form_host);
	page_layout->addStretch(1);
	return form_layout;
}

// M4-E: video and encoder parameters, automation checkboxes, advanced section.
QFrame *RecordingSettingsPage::build_recording_card()
{
	auto *card = new QFrame(this);
	card->setProperty("class", "PlayTapeCard");
	auto *layout = new QVBoxLayout(card);
	layout->setSpacing(14);

	auto *header = new QLabel(tr_text("PlayTape.Rec.MainHeader", "Główne Parametry Nagrywania i Enkoderów"), card);
	header->setStyleSheet(kCardHeaderStyle);
	layout->addWidget(header);
	build_hardware_badges(layout, card);

	auto *grid = new QGridLayout();
	grid->setSpacing(10);
	build_buffer_row(grid, card);
	build_video_rows(grid, card);
	build_encoder_rows(grid, card);
	layout->addLayout(grid);

	layout->addWidget(make_hint(
		tr_text("PlayTape.Rec.DurationHint",
			"Długość bufora zmienia się od razu, gdy bufor jest zatrzymany. Podczas gry zmiana czeka na jego zatrzymanie."),
		card));

	m_ram_calc_lbl = new QLabel(
		tr_text("PlayTape.Rec.RamInitial", "Szacowane zużycie RAM bufora: ~256 MB (dynamicznie przydzielane)"), card);
	m_ram_calc_lbl->setStyleSheet(kInfoBadgeStyle);
	layout->addWidget(m_ram_calc_lbl);

	build_automation_checks(layout, card);
	build_advanced_section(layout, card);

	auto *reset_btn = new QPushButton(tr_text("PlayTape.Settings.RestoreRecommended", "Przywróć zalecane"), card);
	reset_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(reset_btn, &QPushButton::clicked, this, &RecordingSettingsPage::on_reset_clicked);
	layout->addWidget(reset_btn, 0, Qt::AlignLeft);
	return card;
}

// GPU name, the encoder OBS records with, and the "use the hardware encoder" shortcut.
void RecordingSettingsPage::build_hardware_badges(QVBoxLayout *layout, QWidget *card)
{
	auto *row = new QHBoxLayout();
	row->setSpacing(8);

	const std::string gpu_name = EncoderManager::instance().get_primary_gpu_name();
	m_hardware_gpu_label = new QLabel(QString::fromStdString("GPU: " + gpu_name), card);
	m_hardware_gpu_label->setVisible(!gpu_name.empty());
	m_hardware_gpu_label->setStyleSheet(kGpuBadgeStyle);
	row->addWidget(m_hardware_gpu_label);

	m_hardware_encoder_label =
		new QLabel(tr_text("PlayTape.Rec.EncoderPrefix", "Enkoder: ") + recording_encoder_label(), card);
	m_hardware_encoder_label->setObjectName(QStringLiteral("PlayTapeRecordingEncoderBadge"));
	m_hardware_encoder_label->setStyleSheet(kEncoderBadgeStyle);
	row->addWidget(m_hardware_encoder_label);

	m_use_hardware_btn = new QPushButton(card);
	m_use_hardware_btn->setObjectName(QStringLiteral("PlayTapeRecordingUseHardwareEncoder"));
	m_use_hardware_btn->setCursor(Qt::PointingHandCursor);
	m_use_hardware_btn->setVisible(false);
	connect(m_use_hardware_btn, &QPushButton::clicked, this, [this]() {
		m_use_hardware_requested = true;
		apply_draft(false);
		m_use_hardware_requested = false;
	});
	row->addWidget(m_use_hardware_btn);
	row->addStretch(1);
	layout->addLayout(row);
}

// Replay duration: the most frequent decision, so it comes first.
void RecordingSettingsPage::build_buffer_row(QGridLayout *grid, QWidget *card)
{
	add_field_label(grid, 0, tr_text("PlayTape.Rec.BufferLength", "Długość bufora powtórek:"), card);

	const int seconds = static_cast<int>(Config::instance().data().replay_buffer_seconds);
	auto *box = new QHBoxLayout();
	m_duration_slider = new QSlider(Qt::Horizontal, card);
	m_duration_slider->setRange(15, 300);
	m_duration_slider->setValue(seconds);
	box->addWidget(m_duration_slider, 1);

	m_duration_spin = make_spin(15, 300, seconds, card);
	m_duration_spin->setSuffix(" s");
	box->addWidget(m_duration_spin);
	connect(m_duration_slider, &QSlider::valueChanged, m_duration_spin, &QSpinBox::setValue);
	connect(m_duration_spin, &QSpinBox::valueChanged, m_duration_slider, &QSlider::setValue);
	connect(m_duration_spin, &QSpinBox::valueChanged, this, &RecordingSettingsPage::on_duration_changed);
	grid->addLayout(box, 0, 1);
}

// Display, output resolution and FPS.
void RecordingSettingsPage::build_video_rows(QGridLayout *grid, QWidget *card)
{
	auto *display_label = add_field_label(grid, 1, tr_text("PlayTape.Rec.SourceDisplay", "Ekran źródłowy:"), card);
	display_label->setStyleSheet(kWideFieldLabelStyle); // keeps the first column from shrinking
	m_display_combo = add_field_combo(grid, 1, card);
	connect(m_display_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&RecordingSettingsPage::on_display_changed);

	add_field_label(grid, 2, tr_text("PlayTape.Rec.OutputResolution", "Rozdzielczość wyjściowa:"), card);
	m_res_combo = add_field_combo(grid, 2, card);
	connect(m_res_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&RecordingSettingsPage::on_res_changed);

	add_field_label(grid, 3, tr_text("PlayTape.Rec.Fps", "Płynność klatek (FPS):"), card);
	m_fps_combo = add_field_combo(grid, 3, card);
	m_fps_combo->setObjectName("PlayTapeRecordingFps");
	m_fps_combo->addItem(tr_text("PlayTape.Rec.Fps60", "60 FPS (Zalecane dla gier)"), 60);
	m_fps_combo->addItem(tr_text("PlayTape.Rec.Fps30", "30 FPS (Oszczędne dla słabszych GPU)"), 30);
	m_fps_combo->addItem(tr_text("PlayTape.Rec.Fps120", "120 FPS (Wysoka płynność / High Refresh)"), 120);
	m_fps_combo->setCurrentIndex(0);
	connect(m_fps_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&RecordingSettingsPage::on_fps_changed);
}

// Codec, rate control and the CBR bitrate (visible only for CBR).
void RecordingSettingsPage::build_encoder_rows(QGridLayout *grid, QWidget *card)
{
	add_field_label(grid, 4, tr_text("PlayTape.Rec.Codec", "Kodek wideo:"), card);
	m_codec_combo = add_field_combo(grid, 4, card);
	m_codec_combo->addItem(tr_text("PlayTape.Rec.CodecH264", "H.264 / AVC (największa zgodność)"), "h264");
	m_codec_combo->addItem(tr_text("PlayTape.Rec.CodecAV1", "AV1 (Najlepsza jakość / rozmiar, nowszy sprzęt)"), "av1");
	m_codec_combo->addItem(tr_text("PlayTape.Rec.CodecHEVC", "HEVC / H.265 (Wysoka wydajność sprzętowa)"), "hevc");
	if (const int idx = current_codec_index(m_codec_combo); idx >= 0) m_codec_combo->setCurrentIndex(idx);
	connect(m_codec_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&RecordingSettingsPage::on_codec_changed);

	add_field_label(grid, 5, tr_text("PlayTape.Rec.RateControl", "Tryb jakości (Rate Control):"), card);
	m_rc_combo = add_field_combo(grid, 5, card);
	m_rc_combo->addItem(tr_text("PlayTape.Rec.RcCqp", "Stała jakość (CQP 22, zalecana — wysoka jakość wizualna)"), "cqp");
	m_rc_combo->addItem(tr_text("PlayTape.Rec.RcCbr", "Stały bitrate (CBR — zoptymalizowany pod rozdzielczość)"), "cbr");
	connect(m_rc_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&RecordingSettingsPage::on_rc_changed);

	m_cbr_lbl = add_field_label(grid, 6, tr_text("PlayTape.Rec.CbrBitrate", "Przepływność CBR (kbps):"), card);
	m_cbr_spin = make_spin(2000, 150000, 12000, card);
	m_cbr_spin->setObjectName("PlayTapeRecordingBitrate");
	m_cbr_spin->setMaximumWidth(220);
	m_cbr_spin->setSingleStep(500);
	m_cbr_spin->setSuffix(" kbps");
	connect(m_cbr_spin, QOverload<int>::of(&QSpinBox::valueChanged), this, &RecordingSettingsPage::on_cbr_changed);
	grid->addWidget(m_cbr_spin, 6, 1);
	m_cbr_lbl->setVisible(false);
	m_cbr_spin->setVisible(false);
}

void RecordingSettingsPage::build_automation_checks(QVBoxLayout *layout, QWidget *card)
{
	const auto &config = Config::instance().data();
	m_auto_replay_check = make_checkbox(
		tr_text("PlayTape.Settings.AutoReplay", "Automatycznie uruchamiaj bufor po wykryciu gry"),
		config.auto_replay_buffer, card);
	connect(m_auto_replay_check, &QCheckBox::toggled, this, &RecordingSettingsPage::on_auto_replay_toggled);
	layout->addWidget(m_auto_replay_check);

	m_auto_save_check = make_checkbox(
		tr_text("PlayTape.Settings.AutoSaveOnExit", "Automatycznie zapisuj klip po zakończeniu gry"),
		config.auto_save_on_game_exit, card);

	auto *name_check = make_checkbox(
		tr_text("PlayTape.Settings.NameClipsAfterGame", "Nazywaj klipy nazwą gry i datą (np. „Counter-Strike 2 2026-11-28 21-15-03”)"),
		config.name_clips_after_game, card);
	connect(name_check, &QCheckBox::toggled, this, &RecordingSettingsPage::on_name_clips_toggled);
	layout->addWidget(name_check);

	// L-02b: optional "<recordings>/<game>/" sub-folders.
	auto *folders_check = make_checkbox(
		tr_text("PlayTape.Settings.GameFolders", "Zapisuj klipy w osobnym folderze dla każdej gry"),
		config.clips_in_game_folders, card);
	connect(folders_check, &QCheckBox::toggled, this, [](bool checked) {
		Config::instance().update([&](ConfigData &d) { d.clips_in_game_folders = checked; });
	});
	layout->addWidget(folders_check);

	connect(m_auto_save_check, &QCheckBox::toggled, this, &RecordingSettingsPage::on_auto_save_toggled);
	layout->addWidget(m_auto_save_check);
}

// Collapsible expert section: custom resolution, FPS and the downscale filter.
void RecordingSettingsPage::build_advanced_section(QVBoxLayout *layout, QWidget *card)
{
	m_advanced_toggle = new QCheckBox(
		tr_text("PlayTape.Rec.Advanced", "Włącz zaawansowane parametry enkodera i skalowania (dla ekspertów)"), card);
	m_advanced_toggle->setStyleSheet("font-weight: 700; color: #a855f7; margin-top: 6px;");
	connect(m_advanced_toggle, &QCheckBox::toggled, this, &RecordingSettingsPage::on_advanced_toggled);
	layout->addWidget(m_advanced_toggle);

	m_advanced_container = new QWidget(card);
	m_advanced_container->setStyleSheet(kAdvancedBoxStyle);
	m_advanced_container->setVisible(false);
	auto *adv = new QGridLayout(m_advanced_container);
	adv->setSpacing(10);

	adv->addWidget(new QLabel(tr_text("PlayTape.Rec.CustomRes", "Własna rozdzielczość (szer x wys):"), m_advanced_container), 0, 0);
	auto *size_box = new QHBoxLayout();
	m_adv_width_spin = make_spin(640, 7680, 1920, m_advanced_container);
	m_adv_width_spin->setSingleStep(2);
	size_box->addWidget(m_adv_width_spin);
	auto *times = new QLabel("x", m_advanced_container);
	times->setAlignment(Qt::AlignCenter);
	size_box->addWidget(times);
	m_adv_height_spin = make_spin(360, 4320, 1080, m_advanced_container);
	m_adv_height_spin->setSingleStep(2);
	size_box->addWidget(m_adv_height_spin);
	adv->addLayout(size_box, 0, 1);

	adv->addWidget(new QLabel(tr_text("PlayTape.Rec.CustomFps", "Własny klatkaż FPS:"), m_advanced_container), 1, 0);
	m_adv_fps_spin = make_spin(15, 240, 60, m_advanced_container);
	adv->addWidget(m_adv_fps_spin, 1, 1);

	adv->addWidget(new QLabel(tr_text("PlayTape.Rec.ScaleFilter", "Filtr skalowania downscale:"), m_advanced_container), 2, 0);
	m_adv_scale_combo = new QComboBox(m_advanced_container);
	m_adv_scale_combo->addItem(tr_text("PlayTape.Rec.ScaleLanczos", "Lanczos (36 próbek, najwyższa ostrość detali)"), "lanczos");
	m_adv_scale_combo->addItem(tr_text("PlayTape.Rec.ScaleBicubic", "Bicubic (16 próbek, standardowy)"), "bicubic");
	adv->addWidget(m_adv_scale_combo, 2, 1);

	auto *encoder_note = new QLabel(tr_text("PlayTape.Rec.EncoderOptionsClassic",
		"Ustawienia jakości enkodera i klatek kluczowych są dostępne w trybie Klasyczny OBS."), m_advanced_container);
	encoder_note->setWordWrap(true);
	adv->addWidget(encoder_note, 3, 0, 1, 2);

	layout->addWidget(m_advanced_container);
}

// Draft state, status message and the Discard / Apply buttons under the scroll area.
void RecordingSettingsPage::build_action_bar(QVBoxLayout *outer)
{
	auto *actions = new QFrame(this);
	actions->setObjectName("PlayTapeRecordingActions");
	actions->setMaximumWidth(960);
	actions->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	auto *row = new QHBoxLayout(actions);
	row->setContentsMargins(12, 6, 12, 6);
	row->setSpacing(8);

	auto *messages = new QVBoxLayout();
	messages->setSpacing(2);
	m_draft_state = new QLabel(actions);
	m_draft_state->setWordWrap(true);
	messages->addWidget(m_draft_state);
	m_status_msg = new QLabel(actions);
	m_status_msg->setObjectName("PlayTapeRecordingSaveStatus");
	m_status_msg->setWordWrap(true);
	m_status_msg->hide();
	messages->addWidget(m_status_msg);
	row->addLayout(messages, 1);

	m_discard_btn = new QPushButton(tr_text("PlayTape.Rec.DiscardDraft", "Cofnij"), actions);
	m_discard_btn->setObjectName("PlayTapeRecordingDiscard");
	m_discard_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_discard_btn, &QPushButton::clicked, this, &RecordingSettingsPage::discard_draft);
	row->addWidget(m_discard_btn);

	m_apply_btn = new QPushButton(tr_text("PlayTape.Rec.CommitDraft", "Zastosuj"), actions);
	m_apply_btn->setObjectName("PlayTapeRecordingApply");
	m_apply_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_apply_btn, &QPushButton::clicked, this, &RecordingSettingsPage::on_apply_clicked);
	row->addWidget(m_apply_btn);
	outer->addWidget(actions);
}

} // namespace playtape::frontend
