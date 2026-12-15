#include "frontend/first_run_wizard.hpp"

#include "core/audio_manager.hpp"
#include "core/config.hpp"
#include "core/encoder_manager.hpp"
#include "core/hotkey_manager.hpp"
#include "frontend/hotkey_recorder_widget.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/pt_style.hpp"
#include "frontend/views/settings/settings_widgets.hpp"
#include "frontend/workspace_theme.hpp"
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
	set_pt_class(lbl, "ptWizardTitle");
	lbl->setWordWrap(true);
	return lbl;
}

QLabel *make_text(const QString &text, QWidget *parent)
{
	auto *lbl = new QLabel(text, parent);
	set_pt_class(lbl, "ptWizardText");
	lbl->setWordWrap(true);
	return lbl;
}

} // namespace

FirstRunWizard::FirstRunWizard(QWidget *parent) : QDialog(parent)
{
	setWindowTitle(tr_text("PlayTape.Wizard.WindowTitle", "Witaj w PlayTape"));
	setModal(true);
	setMinimumSize(920, 600);
	setObjectName("PlayTapeFirstRunWizard");
	setStyleSheet(get_workspace_stylesheet()); // AP-07b: top-level dialog outside the workspace stylesheet root

	auto *outer = new QHBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);
	outer->addWidget(build_rail());

	auto *right = new QWidget(this);
	auto *layout = new QVBoxLayout(right);
	layout->setContentsMargins(36, 28, 36, 24);
	layout->setSpacing(16);

	m_step_label = new QLabel(right);
	set_pt_class(m_step_label, "ptWizardStepLabel");

	m_pages = new QStackedWidget(right);
	m_pages->addWidget(build_hotkey_page());
	m_pages->addWidget(build_audio_page());
	m_pages->addWidget(build_clips_page());
	m_pages->addWidget(build_quality_page());
	layout->addWidget(m_pages, 1);

	auto *footer = new QFrame(right);
	footer->setObjectName("PlayTapeWizardFooter");
	auto *buttons = new QHBoxLayout(footer);
	buttons->setContentsMargins(0, 14, 0, 0);
	buttons->setSpacing(12);
	m_skip_btn = new QPushButton(tr_text("PlayTape.Wizard.Skip", "Pomiń (użyj zalecanych ustawień)"), right);
	m_skip_btn->setObjectName("PlayTapeWizardSkip");
	m_skip_btn->setProperty("class", "PlayTapeDashboardLink");
	connect(m_skip_btn, &QPushButton::clicked, this, [this]() { done(UseRecommended); });
	m_back_btn = new QPushButton(tr_text("PlayTape.Wizard.Back", "Wstecz"), right);
	m_back_btn->setProperty("class", "PlayTapeDashboardLink");
	connect(m_back_btn, &QPushButton::clicked, this, [this]() { show_page(m_pages->currentIndex() - 1); });
	m_next_btn = new QPushButton(right);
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
	m_next_btn->setIcon(IconHelper::arrow_right_icon(16, QColor("#FFFFFF")));
	m_next_btn->setLayoutDirection(Qt::RightToLeft);
	buttons->addWidget(m_skip_btn);
	buttons->addStretch(1);
	buttons->addWidget(m_step_label);
	buttons->addWidget(m_back_btn);
	buttons->addWidget(m_next_btn);
	layout->addWidget(footer);
	outer->addWidget(right, 1);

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
	m_hotkey_btn->setMinimumHeight(96);
	m_hotkey_btn->set_current_combo(
		QString::fromStdString(core::HotkeyManager::instance().get_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay)));
	connect(m_hotkey_btn, &HotkeyRecorderButton::combo_recorded, this,
		[this](const QString &combo) { update_hotkey_conflict(combo); });
	auto *hotkey_card = new QFrame(page);
	hotkey_card->setProperty("class", "PlayTapeCard");
	auto *hotkey_layout = new QVBoxLayout(hotkey_card);
	hotkey_layout->setContentsMargins(24, 24, 24, 24);
	hotkey_layout->addWidget(m_hotkey_btn);
	layout->addWidget(hotkey_card);

	m_hotkey_conflict = new QLabel(page);
	set_pt_class(m_hotkey_conflict, "ptWarnText");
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

	auto *mic_card = new QFrame(page);
	mic_card->setProperty("class", "PlayTapeCard");
	auto *mic_layout = new QVBoxLayout(mic_card);
	mic_layout->setContentsMargins(16, 14, 16, 14);
	mic_layout->setSpacing(8);
	m_mic_check = new ToggleCheck(tr_text("PlayTape.Wizard.Mic", "Nagrywaj mój mikrofon"), mic_card);
	m_mic_check->setChecked(core::AudioManager::instance().is_mic_enabled());
	mic_layout->addWidget(m_mic_check);
	mic_layout->addWidget(make_text(tr_text("PlayTape.Wizard.MicDesc",
		"Twój głos w klipach — tylko gdy włączysz. Wskaźnik w grze pokazuje aktywny mikrofon."), mic_card));
	layout->addWidget(mic_card);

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
	mic_layout->addWidget(m_mic_combo);

	auto *system_card = new QFrame(page);
	system_card->setProperty("class", "PlayTapeCard");
	auto *system_layout = new QVBoxLayout(system_card);
	system_layout->setContentsMargins(16, 14, 16, 14);
	system_layout->setSpacing(8);
	m_system_check = new ToggleCheck(
		tr_text("PlayTape.Wizard.System", "Nagrywaj też dźwięki systemu (Discord, przeglądarka, muzyka)"), system_card);
	m_system_check->setChecked(Config::instance().data().system_audio_enabled);
	system_layout->addWidget(m_system_check);
	system_layout->addWidget(make_text(tr_text("PlayTape.Wizard.SystemDesc", "Discord, przeglądarka, muzyka."), system_card));
	auto *warn = make_text(tr_text("PlayTape.Wizard.SystemWarn",
				       "Uwaga: dźwięk systemu zawiera też dźwięk gry, więc gra może być głośniejsza."),
			       system_card);
	set_pt_class(warn, "ptWarnText");
	warn->setVisible(m_system_check->isChecked());
	connect(m_system_check, &QCheckBox::toggled, warn, &QWidget::setVisible);
	system_layout->addWidget(warn);
	layout->addWidget(system_card);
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
	set_pt_class(m_folder_label, "ptDiagBox");
	folder_row->addWidget(m_folder_label, 1);
	auto *browse = new QPushButton(tr_text("PlayTape.Settings.Browse", "Przeglądaj..."), page);
	browse->setProperty("class", "PlayTapeSecondaryBtn");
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
	m_buffer_slider->setFixedHeight(16);
	m_buffer_slider->setValue(static_cast<int>(Config::instance().data().replay_buffer_seconds));
	m_buffer_value = new QLabel(page);
	m_buffer_value->setMinimumWidth(60);
	set_pt_class(m_buffer_value, "ptDiagValue");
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
		set_pt_class(radio, "ptCardTitle");
		m_quality_group->addButton(radio, static_cast<int>(opt.preset));
		card_layout->addWidget(radio);
		auto *desc = make_text(tr_text(opt.desc_key, opt.desc), card);
		set_pt_class(desc, "ptInfoText");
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

QFrame *FirstRunWizard::build_rail()
{
	auto *rail = new QFrame(this);
	rail->setObjectName("PlayTapeWizardRail");
	rail->setFixedWidth(300);
	auto *layout = new QVBoxLayout(rail);
	layout->setContentsMargins(28, 28, 24, 24);
	layout->setSpacing(14);

	auto *logo = new QLabel(rail);
	logo->setAccessibleName(QStringLiteral("PlayTape"));
	const QPixmap wordmark(QStringLiteral(":/res/images/playtape-wordmark.png"));
	if (!wordmark.isNull()) {
		logo->setPixmap(wordmark.scaled(QSize(190, 64), Qt::KeepAspectRatio, Qt::SmoothTransformation));
	} else {
		logo->setText(QStringLiteral("PlayTape"));
		set_pt_class(logo, "ptWizardTitle");
	}
	layout->addWidget(logo);

	auto *tagline = new QLabel(tr_text("PlayTape.Wizard.Tagline", "Ostatnie momenty. Zawsze gotowe."), rail);
	tagline->setProperty("class", "ptWizardTagline");
	tagline->setWordWrap(true);
	layout->addWidget(tagline);
	layout->addSpacing(18);

	const struct {
		const char *key;
		const char *fallback;
	} steps[] = {
		{"PlayTape.Wizard.StepHotkey", "Skrót zapisu"},
		{"PlayTape.Wizard.StepAudio", "Audio i prywatność"},
		{"PlayTape.Wizard.StepClips", "Folder i długość bufora"},
		{"PlayTape.Wizard.StepQuality", "Jakość nagrania"},
	};
	for (int i = 0; i < 4; ++i) {
		auto *row_frame = new QFrame(rail);
		row_frame->setProperty("class", "ptWizardRow");
		auto *row = new QHBoxLayout(row_frame);
		row->setContentsMargins(10, 8, 10, 8);
		row->setSpacing(12);
		auto *circle = new QLabel(QString::number(i + 1), rail);
		circle->setFixedSize(26, 26);
		circle->setAlignment(Qt::AlignCenter);
		set_pt_class(circle, "ptWizardStepTodo");
		row->addWidget(circle);
		auto *name = new QLabel(tr_text(steps[i].key, steps[i].fallback), rail);
		name->setProperty("class", "ptWizardStepNameIdle");
		name->setWordWrap(true);
		row->addWidget(name, 1);
		layout->addWidget(row_frame);
		m_step_rows[i] = row_frame;
		m_step_circles[i] = circle;
		m_step_names[i] = name;
	}
	layout->addStretch(1);
	auto *privacy = new QLabel(tr_text("PlayTape.Wizard.Privacy", "Wszystko zostaje na tym komputerze — bez konta i bez chmury."), rail);
	set_pt_class(privacy, "ptWizardText");
	privacy->setWordWrap(true);
	layout->addWidget(privacy);
	return rail;
}

void FirstRunWizard::refresh_step_rows(int current, int count)
{
	for (int i = 0; i < count; ++i) {
		const bool done = i < current;
		const bool now = i == current;
		m_step_circles[i]->setText(done ? QStringLiteral("✓") : QString::number(i + 1));
		set_pt_class(m_step_circles[i], done ? "ptWizardStepDone" : now ? "ptWizardStepNow" : "ptWizardStepTodo");
		set_pt_class(m_step_rows[i], now ? "ptWizardRow ptWizardRowNow" : "ptWizardRow");
		set_pt_class(m_step_names[i], now ? "ptWizardStepNameNow" : "ptWizardStepNameIdle");
	}
}

void FirstRunWizard::update_buttons()
{
	const int idx = m_pages->currentIndex();
	const int count = m_pages->count();
	m_step_label->setText(tr_text("PlayTape.Wizard.Step", "Krok %1 z %2").arg(idx + 1).arg(count));
	refresh_step_rows(idx, count);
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
	resize(980, 620);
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
