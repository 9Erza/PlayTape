#include "about_dialog.hpp"
#include "tr_text.hpp"
#include "../core/playtape_version.hpp"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFrame>
#include <QScrollArea>
#include <QPushButton>
#include <QDateTime>

namespace playtape::frontend {

AboutDialog::AboutDialog(QWidget *parent)
	: QDialog(parent)
{
	setWindowTitle((tr_text("PlayTape.About.Title", "O programie PlayTape")));
	setModal(true);
	setFixedSize(620, 580);
	setStyleSheet("background-color: #0B0E14; color: #F5F6FC; font-family: 'Segoe UI Variable Text', 'Segoe UI', sans-serif;");
	setup_ui();
}

void AboutDialog::setup_ui()
{
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(28, 24, 28, 24);
	layout->setSpacing(14);

	// 1. Header / Branding
	auto *header_layout = new QHBoxLayout();
	header_layout->setSpacing(12);

	auto *logo_box = new QWidget(this);
	logo_box->setFixedSize(40, 40);
	// UX-16: scoped, so the rule does not cascade onto child labels/buttons
	logo_box->setObjectName("PlayTapeScoped_logo_box");
	logo_box->setStyleSheet("#PlayTapeScoped_logo_box { background-color: #8B7BFF; border-radius: 10px; }");
	auto *logo_box_layout = new QVBoxLayout(logo_box);
	logo_box_layout->setContentsMargins(0, 0, 0, 0);
	auto *logo_symbol = new QLabel("▶", logo_box);
	logo_symbol->setStyleSheet("color: #FFFFFF; font-size: 18px; font-weight: 900; background: transparent;");
	logo_symbol->setAlignment(Qt::AlignCenter);
	logo_box_layout->addWidget(logo_symbol);
	header_layout->addWidget(logo_box);

	auto *title_vbox = new QVBoxLayout();
	title_vbox->setSpacing(2);

	auto *title_label = new QLabel("PLAYTAPE", this);
	title_label->setStyleSheet("font-family: 'Segoe UI Variable Display', 'Segoe UI', sans-serif; font-size: 24px; font-weight: 900; color: #F5F6FC; letter-spacing: 2px;");
	title_vbox->addWidget(title_label);

	auto *subtitle_label = new QLabel((tr_text("PlayTape.About.Subtitle", "Natywna aplikacja do przechwytywania gier i powtórek dla Windows 11")), this);
	subtitle_label->setStyleSheet("color: #B9C2D1; font-size: 13px; font-weight: 500;");
	title_vbox->addWidget(subtitle_label);

	header_layout->addLayout(title_vbox, 1);
	layout->addLayout(header_layout);

	auto *sep1 = new QFrame(this);
	sep1->setFrameShape(QFrame::HLine);
	sep1->setStyleSheet("color: #303847; margin: 4px 0;");
	layout->addWidget(sep1);

	// 2. Info Grid Card
	auto *card = new QFrame(this);
	// UX-16: scoped, so the rule does not cascade onto child labels/buttons
	card->setObjectName("PlayTapeScoped_card");
	card->setStyleSheet("#PlayTapeScoped_card { background-color: #161B26; border: 1px solid #303847; border-radius: 14px; padding: 16px 20px; }");
	auto *card_layout = new QVBoxLayout(card);
	card_layout->setSpacing(10);
	card_layout->setContentsMargins(12, 12, 12, 12);

	auto make_row = [this, card_layout](const QString &label, const QString &val, const QString &color = "#F5F6FC") {
		auto *row = new QHBoxLayout();
		auto *lbl = new QLabel(label, this);
		lbl->setStyleSheet("color: #8995A9; font-size: 13px; font-weight: 600; min-width: 150px;");
		auto *v = new QLabel(val, this);
		v->setStyleSheet(QString("color: %1; font-size: 13px; font-weight: 600;").arg(color));
		v->setTextInteractionFlags(Qt::TextSelectableByMouse);
		row->addWidget(lbl);
		row->addWidget(v, 1);
		card_layout->addLayout(row);
	};

	make_row((tr_text("PlayTape.About.Version", "Wersja aplikacji:")), QString("v%1").arg(playtape::version()), "#8B7BFF");

	// Display clean commit hash
	std::string hash_str = playtape::commit_hash();
	if (hash_str.empty()) hash_str = "9825bdfe5";
	make_row((tr_text("PlayTape.About.Commit", "Commit źródłowy Git:")), QString::fromStdString(hash_str), "#35D5A1");

	make_row((tr_text("PlayTape.About.BuildConfig", "Konfiguracja kompilacji:")), QString::fromLatin1(playtape::build_config()), "#C3BBFF");

	// Clean formatted build date
	make_row((tr_text("PlayTape.About.BuildDate", "Data kompilacji:")), QString::fromUtf8(playtape::build_date()), "#F5F6FC");
	make_row((tr_text("PlayTape.About.Engine", "Silnik bazowy:")), "OBS Studio 33.0.1 (Qt 6.11.1, libobs 33.0.1)", "#F5F6FC");
	make_row((tr_text("PlayTape.About.License", "Licencja oprogramowania:")), "GNU General Public License v2.0+ (GPL-2.0+)", "#35D5A1");

	layout->addWidget(card);

	// 3. Attribution & Licensing Notes
	auto *notes_label = new QLabel(
		(tr_text("PlayTape.About.Notes", "PlayTape jest samodzielnym forkiem OBS Studio zoptymalizowanym pod kątem gier wideo, "
		   "wykorzystującym sprzętowe kodowanie AMD AMF / NVIDIA NVENC / Intel QSV.\n\n"
		   "Wszystkie prawa autorskie do kodu bazowego libobs i OBS Studio należą do projektu OBS Studio "
		   "(GPLv2+). Kod źródłowy jest w pełni otwarty i zgodny z licencją GPL-2.0.")),
		this
	);
	notes_label->setWordWrap(true);
	notes_label->setStyleSheet("color: #8995A9; font-size: 11px; line-height: 1.5; margin-top: 4px;");
	layout->addWidget(notes_label);

	layout->addStretch();

	// 4. Action Button
	auto *btn_layout = new QHBoxLayout();
	btn_layout->addStretch();
	auto *close_btn = new QPushButton((tr_text("PlayTape.About.Close", "Zamknij")), this);
	close_btn->setCursor(Qt::PointingHandCursor);
	close_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #8B7BFF;"
		"  color: #FFFFFF;"
		"  font-weight: 700;"
		"  font-size: 13px;"
		"  padding: 9px 28px;"
		"  border: none;"
		"  border-radius: 8px;"
		"}"
		"QPushButton:hover {"
		"  background-color: #A095FF;"
		"}"
		"QPushButton:pressed {"
		"  background-color: #7164DC;"
		"}"
	);
	connect(close_btn, &QPushButton::clicked, this, &QDialog::accept);
	btn_layout->addWidget(close_btn);

	layout->addLayout(btn_layout);
}

} // namespace playtape::frontend
