#include "no_sources_dialog.hpp"
#include "tr_text.hpp"
#include "icon_helper.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

namespace playtape::frontend {

NoSourcesDialog::NoSourcesDialog(QWidget *parent)
	: QDialog(parent)
{
	setWindowTitle((tr_text("PlayTape.NoSources.WindowTitle", "Brak źródeł wideo — PlayTape")));
	setModal(true);
	setFixedWidth(480);

	setStyleSheet(
		"QDialog { background-color: #161B26; color: #F5F6FC; border: 1px solid #303847; border-radius: 14px; }"
		"QLabel { color: #F5F6FC; font-family: 'Segoe UI Variable Display', 'Segoe UI', system-ui, sans-serif; }"
		"QPushButton.PlayTapePrimaryBtn { background-color: #8B7BFF; color: #FFFFFF; border: none; border-radius: 8px; font-size: 12px; font-weight: 700; padding: 9px 18px; }"
		"QPushButton.PlayTapePrimaryBtn:hover { background-color: #A095FF; }"
		"QPushButton.PlayTapeSecondaryBtn { background-color: #1D2431; border: 1px solid #303847; border-radius: 8px; color: #F5F6FC; font-size: 12px; font-weight: 600; padding: 8px 14px; }"
		"QPushButton.PlayTapeSecondaryBtn:hover { background-color: #252D3C; border-color: #8B7BFF; color: #FFFFFF; }"
		"QPushButton.PlayTapePrimaryBtn:focus, QPushButton.PlayTapeSecondaryBtn:focus { border: 1px solid #CAB8FF; }"
	);

	auto *main_layout = new QVBoxLayout(this);
	main_layout->setContentsMargins(24, 24, 24, 24);
	main_layout->setSpacing(16);

	// Header row: Icon + Title
	auto *header_row = new QHBoxLayout();
	header_row->setSpacing(12);

	auto *icon_lbl = new QLabel(this);
	icon_lbl->setPixmap(IconHelper::film_icon(32, QColor("#8B7BFF")).pixmap(32, 32));
	header_row->addWidget(icon_lbl);

	auto *title_vbox = new QVBoxLayout();
	title_vbox->setSpacing(2);

	auto *title_lbl = new QLabel((tr_text("PlayTape.NoSources.Title", "Brak źródeł wideo w kompozycji")), this);
	title_lbl->setWordWrap(true);
	title_lbl->setStyleSheet("font-size: 16px; font-weight: 800; color: #FFFFFF;");
	title_vbox->addWidget(title_lbl);

	auto *sub_lbl = new QLabel((tr_text("PlayTape.NoSources.Subtitle", "Oczekiwanie na uruchomienie gry lub dodanie źródła")), this);
	sub_lbl->setWordWrap(true);
	sub_lbl->setStyleSheet("font-size: 12px; color: #8390A5;");
	title_vbox->addWidget(sub_lbl);

	header_row->addLayout(title_vbox, 1);
	main_layout->addLayout(header_row);

	// Description body
	auto *desc_lbl = new QLabel(
		(tr_text("PlayTape.NoSources.Desc", "W obecnej scenie nie skonfigurowano jeszcze żadnego źródła przechwytywania (gry, okna ani ekranu) "
		   "oraz nie wykryto uruchomionej gry.\n\n"
		   "Możesz przejść do widoku Studio, aby dodać źródło, albo uruchomić bufor w tle.")), this);
	desc_lbl->setWordWrap(true);
	desc_lbl->setStyleSheet("font-size: 12px; color: #B0BACC; line-height: 1.4;");
	main_layout->addWidget(desc_lbl);

	// Action buttons row
	auto *btn_layout = new QVBoxLayout();
	btn_layout->setSpacing(8);

	auto *add_src_btn = new QPushButton((tr_text("PlayTape.NoSources.AddSource", "+ Dodaj źródło do kompozycji")), this);
	add_src_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(add_src_btn, &QPushButton::clicked, this, [this]() {
		m_action = NoSourcesAction::AddSource;
		accept();
	});
	btn_layout->addWidget(add_src_btn);

	auto *studio_btn = new QPushButton((tr_text("PlayTape.NoSources.OpenStudio", "Otwórz Studio i dostosuj scenę")), this);
	studio_btn->setIcon(IconHelper::studio_icon(14, QColor("#E2E8F0")));
	studio_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(studio_btn, &QPushButton::clicked, this, [this]() {
		m_action = NoSourcesAction::OpenStudio;
		accept();
	});
	btn_layout->addWidget(studio_btn);

	auto *bottom_row = new QHBoxLayout();
	bottom_row->setSpacing(8);

	auto *start_anyway_btn = new QPushButton((tr_text("PlayTape.NoSources.StartAnyway", "Uruchom mimo to")), this);
	start_anyway_btn->setProperty("class", "PlayTapeSecondaryBtn");
	start_anyway_btn->setStyleSheet("font-size: 11px; padding: 6px 10px; color: #8390A5;");
	connect(start_anyway_btn, &QPushButton::clicked, this, [this]() {
		m_action = NoSourcesAction::StartAnyway;
		accept();
	});
	bottom_row->addWidget(start_anyway_btn);

	bottom_row->addStretch(1);

	auto *cancel_btn = new QPushButton((tr_text("PlayTape.NoSources.Cancel", "Anuluj")), this);
	cancel_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(cancel_btn, &QPushButton::clicked, this, [this]() {
		m_action = NoSourcesAction::Cancel;
		reject();
	});
	bottom_row->addWidget(cancel_btn);

	btn_layout->addLayout(bottom_row);
	main_layout->addLayout(btn_layout);

	for (auto *button : findChildren<QPushButton *>()) {
		button->setAutoDefault(false);
	}
	add_src_btn->setDefault(true);
}

} // namespace playtape::frontend
