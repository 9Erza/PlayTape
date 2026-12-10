#include "frontend/first_run_wizard.hpp"

#include "core/audio_manager.hpp"
#include "core/config.hpp"
#include "core/encoder_manager.hpp"
#include "core/hotkey_manager.hpp"
#include "frontend/hotkey_recorder_widget.hpp"
#include "frontend/tr_text.hpp"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QRadioButton>
#include <QSlider>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

QLabel *make_title(const QString &text, QWidget *parent)
{
	auto *lbl = new QLabel(text, parent);
	lbl->setStyleSheet("font-size: 20px; font-weight: 800; color: #F5F6FC;");
	lbl->setWordWrap(true);
	return lbl;
}

QLabel *make_text(const QString &text, QWidget *parent)
{
	auto *lbl = new QLabel(text, parent);
	lbl->setStyleSheet("font-size: 13px; color: #9AA5B8;");
	lbl->setWordWrap(true);
	return lbl;
}

} // namespace

FirstRunWizard::FirstRunWizard(QWidget *parent) : QDialog(parent)
{
	setWindowTitle(tr_text("PlayTape.Wizard.WindowTitle", "Witaj w PlayTape"));
	setModal(true);
	setMinimumSize(640, 460);
	setObjectName("PlayTapeFirstRunWizard");
	setStyleSheet(
		"#PlayTapeFirstRunWizard { background-color: #0D1017; }"
		"QCheckBox, QRadioButton { color: #E2E8F0; font-size: 13px; spacing: 8px; }"
		"QPushButton { background-color: #252D3C; border: 1px solid #303847; border-radius: 8px; color: #F5F6FC;"
		" font-size: 13px; font-weight: 600; padding: 8px 16px; }"
		"QPushButton:hover { background-color: #303847; }"
		"QPushButton#PlayTapeWizardNext { background-color: #8B7BFF; border: none; color: #FFFFFF; font-weight: 700; }"
		"QPushButton#PlayTapeWizardNext:hover { background-color: #A095FF; }"
		"QPushButton#PlayTapeWizardSkip { background: transparent; border: none; color: #8390A5; }"
		"QPushButton:focus, QPushButton#PlayTapeWizardNext:focus, QPushButton#PlayTapeWizardSkip:focus,"
		" QComboBox:focus { border: 1px solid #CAB8FF; }"
		"QComboBox { background-color: #161B26; border: 1px solid #303847; border-radius: 6px; color: #E2E8F0;"
		" padding: 6px 10px; }"
		"QFrame#PlayTapeWizardQuality { background-color: #161B26; border: 1px solid #303847; border-radius: 10px; }");

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(28, 24, 28, 20);
	outer->setSpacing(16);

	m_step_label = new QLabel(this);
	m_step_label->setStyleSheet("color: #8B7BFF; font-size: 12px; font-weight: 700; letter-spacing: 1px;");
	outer->addWidget(m_step_label);

	m_pages = new QStackedWidget(this);
	m_pages->addWidget(build_hotkey_page());
	m_pages->addWidget(build_audio_page());
	m_pages->addWidget(build_clips_page());
	m_pages->addWidget(build_quality_page());
	outer->addWidget(m_pages, 1);

	auto *buttons = new QHBoxLayout();
	m_skip_btn = new QPushButton(tr_text("PlayTape.Wizard.Skip", "Pomiń (użyj zalecanych ustawień)"), this);
	m_skip_btn->setObjectName("PlayTapeWizardSkip");
	connect(m_skip_btn, &QPushButton::clicked, this, [this]() { done(UseRecommended); });
	buttons->addWidget(m_skip_btn);
	buttons->addStretch(1);
	m_back_btn = new QPushButton(tr_text("PlayTape.Wizard.Back", "Wstecz"), this);
	connect(m_back_btn, &QPushButton::clicked, this, [this]() { show_page(m_pages->currentIndex() - 1); });
	buttons->addWidget(m_back_btn);
	m_next_btn = new QPushButton(this);
	m_next_btn->setObjectName("PlayTapeWizardNext");
	for (auto *button : findChildren<QPushButton *>()) {
		button->setAutoDefault(false);
	}
	m_next_btn->setDefault(true);
	connect(m_next_btn, &QPushButton::clicked, this, [this]() {
		if (m_pages->currentIndex() + 1 >= m_pages->count()) {
			accept();
		} else {
			show_page(m_pages->currentIndex() + 1);
		}
	});
	buttons->addWidget(m_next_btn);
	outer->addLayout(buttons);

	m_recommended_choices = choices();
	show_page(0);
}

QWidget *FirstRunWizard::build_hotkey_page()
{
	auto *page = new QWidget(this);
	auto *layout = new QVBoxLayout(page);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(12);
	layout->addWidget(make_title(tr_text("PlayTape.Wizard.HotkeyTitle", "Jeden skrót, żeby zapisać najlepszy moment"), page));
	layout->addWidget(make_text(
		tr_text("PlayTape.Wizard.HotkeyText",
			"PlayTape nagrywa w tle ostatnie sekundy gry. Gdy stanie się coś ciekawego, naciśnij skrót, a klip "
			"trafi do biblioteki. Kliknij przycisk poniżej i naciśnij wybrane klawisze."),
		page));

	m_hotkey_btn = new HotkeyRecorderButton(page);
	m_hotkey_btn->setMinimumHeight(44);
	m_hotkey_btn->set_current_combo(
		QString::fromStdString(core::HotkeyManager::instance().get_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay)));
	connect(m_hotkey_btn, &HotkeyRecorderButton::combo_recorded, this,
		[this](const QString &combo) { update_hotkey_conflict(combo); });
	layout->addWidget(m_hotkey_btn);

	m_hotkey_conflict = new QLabel(page);
	m_hotkey_conflict->setStyleSheet("color: #facc15; font-size: 12px;");
	m_hotkey_conflict->setWordWrap(true);
	layout->addWidget(m_hotkey_conflict);
	layout->addWidget(make_text(tr_text("PlayTape.Wizard.HotkeyTip",
					    "Wskazówka: unikaj Alt+F9/Alt+F10 (NVIDIA) i klawiszy używanych w grach."),
				    page));
	layout->addStretch(1);
	return page;
}

QWidget *FirstRunWizard::build_audio_page()
{
	auto *page = new QWidget(this);
	auto *layout = new QVBoxLayout(page);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(12);
	layout->addWidget(make_title(tr_text("PlayTape.Wizard.AudioTitle", "Co ma być słychać w klipach?"), page));
	layout->addWidget(make_text(tr_text("PlayTape.Wizard.AudioText",
					    "Dźwięk gry jest nagrywany zawsze. Mikrofon i inne dźwięki są domyślnie "
					    "wyłączone dla prywatności."),
				    page));

	m_mic_check = new QCheckBox(tr_text("PlayTape.Wizard.Mic", "Nagrywaj mój mikrofon"), page);
	m_mic_check->setChecked(core::AudioManager::instance().is_mic_enabled());
	layout->addWidget(m_mic_check);

	m_mic_combo = new QComboBox(page);
	for (const auto &dev : core::AudioManager::instance().get_available_microphones()) {
		m_mic_combo->addItem(QString::fromStdString(dev.name), QString::fromStdString(dev.id));
	}
	const int cur = m_mic_combo->findData(QString::fromStdString(core::AudioManager::instance().get_mic_device_id()));
	if (cur >= 0) {
		m_mic_combo->setCurrentIndex(cur);
	}
	m_mic_combo->setEnabled(m_mic_check->isChecked());
	connect(m_mic_check, &QCheckBox::toggled, m_mic_combo, &QWidget::setEnabled);
	layout->addWidget(m_mic_combo);

	m_system_check = new QCheckBox(
		tr_text("PlayTape.Wizard.System", "Nagrywaj też dźwięki systemu (Discord, przeglądarka, muzyka)"), page);
	m_system_check->setChecked(Config::instance().data().system_audio_enabled);
	layout->addWidget(m_system_check);
	auto *warn = make_text(tr_text("PlayTape.Wizard.SystemWarn",
				       "Uwaga: dźwięk systemu zawiera też dźwięk gry, więc gra może być głośniejsza."),
			       page);
	warn->setStyleSheet("font-size: 12px; color: #facc15;");
	warn->setVisible(m_system_check->isChecked());
	connect(m_system_check, &QCheckBox::toggled, warn, &QWidget::setVisible);
	layout->addWidget(warn);
	layout->addStretch(1);
	return page;
}

QWidget *FirstRunWizard::build_clips_page()
{
	auto *page = new QWidget(this);
	auto *layout = new QVBoxLayout(page);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(12);
	layout->addWidget(make_title(tr_text("PlayTape.Wizard.ClipsTitle", "Gdzie zapisywać klipy i jak długie?"), page));

	QString folder = QString::fromStdString(Config::instance().data().recordings_path);
	if (folder.isEmpty()) {
		folder = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + "/PlayTape";
	}
	auto *folder_row = new QHBoxLayout();
	m_folder_label = new QLabel(QDir::toNativeSeparators(folder), page);
	m_folder_label->setProperty("path", folder);
	m_folder_label->setStyleSheet("background-color: #161B26; border: 1px solid #303847; border-radius: 6px;"
				      " color: #E2E8F0; padding: 8px 10px;");
	folder_row->addWidget(m_folder_label, 1);
	auto *browse = new QPushButton(tr_text("PlayTape.Settings.Browse", "Przeglądaj..."), page);
	connect(browse, &QPushButton::clicked, this, [this]() {
		const QString dir = QFileDialog::getExistingDirectory(this, QString(), m_folder_label->property("path").toString());
		if (!dir.isEmpty()) {
			m_folder_label->setProperty("path", dir);
			m_folder_label->setText(QDir::toNativeSeparators(dir));
		}
	});
	folder_row->addWidget(browse);
	layout->addLayout(folder_row);

	layout->addWidget(make_text(tr_text("PlayTape.Wizard.BufferText",
					    "Ile ostatnich sekund ma zawierać klip po naciśnięciu skrótu?"),
				    page));
	auto *buffer_row = new QHBoxLayout();
	m_buffer_slider = new QSlider(Qt::Horizontal, page);
	m_buffer_slider->setRange(15, 300);
	m_buffer_slider->setSingleStep(15);
	m_buffer_slider->setPageStep(30);
	m_buffer_slider->setValue(static_cast<int>(Config::instance().data().replay_buffer_seconds));
	m_buffer_value = new QLabel(page);
	m_buffer_value->setMinimumWidth(60);
	m_buffer_value->setStyleSheet("color: #F5F6FC; font-size: 14px; font-weight: 700;");
	auto update_value = [this](int v) { m_buffer_value->setText(QString("%1 s").arg(v)); };
	update_value(m_buffer_slider->value());
	connect(m_buffer_slider, &QSlider::valueChanged, this, update_value);
	buffer_row->addWidget(m_buffer_slider, 1);
	buffer_row->addWidget(m_buffer_value);
	layout->addLayout(buffer_row);
	layout->addWidget(make_text(tr_text("PlayTape.Wizard.BufferTip",
					    "Dłuższy bufor zajmuje więcej pamięci RAM. 60 s wystarcza na większość akcji."),
				    page));
	layout->addStretch(1);
	return page;
}

QWidget *FirstRunWizard::build_quality_page()
{
	auto *page = new QWidget(this);
	auto *layout = new QVBoxLayout(page);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(10);
	layout->addWidget(make_title(tr_text("PlayTape.Wizard.QualityTitle", "Jakość nagrań"), page));
	auto &encoders = EncoderManager::instance();
	const auto recommended = encoders.highest_quality_hardware_encoder();
	m_video_codec = new QComboBox(page);
	m_video_codec->setObjectName("PlayTapeWizardHardwareEncoder");
	m_video_codec->setAccessibleName(tr_text("PlayTape.Wizard.EncoderName", "Enkoder sprzętowy"));
	if (recommended) {
		layout->addWidget(make_text(tr_text("PlayTape.Wizard.EncoderHint",
			"H.264 zapewnia największą zgodność. Wybraliśmy najnowszy kodek obsługiwany przez Twój sprzęt."), page));
		for (const char *codec : {"h264", "hevc", "av1"}) {
			if (const auto encoder = encoders.find_best_for_codec(codec)) {
				QString label = QString::fromStdString(encoder->display_name);
				if (encoder->simple_name == recommended->simple_name) {
					label = tr_text("PlayTape.Wizard.EncoderRecommended", "%1 (zalecany)").arg(label);
					m_video_codec->addItem(label, QString::fromLatin1(codec));
					m_video_codec->setCurrentIndex(m_video_codec->count() - 1);
				} else {
					m_video_codec->addItem(label, QString::fromLatin1(codec));
				}
			}
		}
		layout->addWidget(m_video_codec);
	} else {
		m_video_codec->hide();
		layout->addWidget(make_text(tr_text("PlayTape.Encoder.HardwareRequired",
			"Nagrywanie wymaga dostępnego enkodera sprzętowego. Sprawdź sterownik karty graficznej."), page));
	}

	m_quality_group = new QButtonGroup(this);
	struct Option {
		logic::QualityPreset preset;
		const char *key;
		const char *title;
		const char *desc_key;
		const char *desc;
	};
	const Option options[] = {
		{logic::QualityPreset::Light, "PlayTape.Wizard.QLight", "Lekka", "PlayTape.Wizard.QLightDesc",
		 "Do 720p, 30 FPS — najmniejszy wpływ na wydajność i małe pliki."},
		{logic::QualityPreset::Standard, "PlayTape.Wizard.QStandard", "Standard (zalecana)",
		 "PlayTape.Wizard.QStandardDesc", "Do 1080p, 60 FPS — płynne klipy w rozsądnym rozmiarze."},
		{logic::QualityPreset::High, "PlayTape.Wizard.QHigh", "Wysoka", "PlayTape.Wizard.QHighDesc",
		 "Natywna rozdzielczość monitora, 60 FPS — najlepszy obraz, większe pliki."},
	};
	for (const auto &opt : options) {
		auto *card = new QFrame(page);
		card->setObjectName("PlayTapeWizardQuality");
		auto *card_layout = new QVBoxLayout(card);
		card_layout->setContentsMargins(14, 10, 14, 10);
		auto *radio = new QRadioButton(tr_text(opt.key, opt.title), card);
		radio->setStyleSheet("font-weight: 700;");
		m_quality_group->addButton(radio, static_cast<int>(opt.preset));
		card_layout->addWidget(radio);
		auto *desc = make_text(tr_text(opt.desc_key, opt.desc), card);
		desc->setStyleSheet("font-size: 12px; color: #8390A5; padding-left: 26px;");
		card_layout->addWidget(desc);
		layout->addWidget(card);
	}
	if (auto *standard = m_quality_group->button(static_cast<int>(logic::QualityPreset::Standard))) {
		standard->setChecked(true);
	}
	layout->addStretch(1);
	return page;
}

void FirstRunWizard::update_hotkey_conflict(const QString &combo)
{
	core::PlayTapeHotkeyId other{};
	if (!combo.isEmpty() &&
	    core::HotkeyManager::instance().check_conflict(core::PlayTapeHotkeyId::SaveReplay, combo.toStdString(), other)) {
		m_hotkey_conflict->setText(
			tr_text("PlayTape.Wizard.HotkeyConflict", "Ten skrót jest już używany przez inną akcję PlayTape."));
	} else {
		m_hotkey_conflict->clear();
	}
}

void FirstRunWizard::show_page(int index)
{
	if (index < 0 || index >= m_pages->count()) {
		return;
	}
	m_pages->setCurrentIndex(index);
	update_buttons();
}

void FirstRunWizard::update_buttons()
{
	const int idx = m_pages->currentIndex();
	const int count = m_pages->count();
	m_step_label->setText(tr_text("PlayTape.Wizard.Step", "KROK %1 Z %2").arg(idx + 1).arg(count));
	m_back_btn->setVisible(idx > 0);
	m_next_btn->setText(idx + 1 >= count ? tr_text("PlayTape.Wizard.Finish", "Gotowe — zaczynamy")
					     : tr_text("PlayTape.Wizard.Next", "Dalej"));
}

FirstRunChoices FirstRunWizard::choices() const
{
	FirstRunChoices c;
	c.save_hotkey = m_hotkey_btn->current_combo();
	c.mic_enabled = m_mic_check->isChecked();
	c.mic_device_id = m_mic_combo->currentData().toString();
	c.system_audio = m_system_check->isChecked();
	c.clips_folder = m_folder_label->property("path").toString();
	c.buffer_seconds = m_buffer_slider->value();
	c.video_codec = m_video_codec->currentData().toString();
	const int id = m_quality_group->checkedId();
	c.quality = id >= 0 ? static_cast<logic::QualityPreset>(id) : logic::QualityPreset::Standard;
	return c;
}

int FirstRunWizard::grab_pages(const QString &out_dir, const QString &prefix)
{
	int saved = 0;
	resize(720, 500);
	for (int i = 0; i < m_pages->count(); ++i) {
		show_page(i);
		if (grab().save(QDir(out_dir).filePath(QString("%1_%2.png").arg(prefix).arg(i + 1)), "PNG")) {
			++saved;
		}
	}
	show_page(0);
	return saved;
}

} // namespace playtape::frontend
