#include "no_sources_dialog.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

namespace playtape::frontend {

NoSourcesDialog::NoSourcesDialog(QWidget *parent)
	: QDialog(parent)
{
	setWindowTitle(tr("Brak źródeł wideo — PlayTape"));
	setModal(true);
	setFixedWidth(460);

	setStyleSheet(
		"QDialog { background-color: #12141c; color: #f1f5f9; border: 1px solid #282e40; border-radius: 12px; }"
		"QLabel { color: #f1f5f9; font-family: 'Segoe UI', system-ui, sans-serif; }"
		"QPushButton.PlayTapePrimaryBtn { background-color: #6366f1; color: #ffffff; border: none; border-radius: 6px; font-size: 12px; font-weight: 700; padding: 8px 16px; }"
		"QPushButton.PlayTapePrimaryBtn:hover { background-color: #4f46e5; }"
		"QPushButton.PlayTapeSecondaryBtn { background-color: #1e2230; border: 1px solid #2d3448; border-radius: 6px; color: #e2e8f0; font-size: 12px; font-weight: 600; padding: 8px 14px; }"
		"QPushButton.PlayTapeSecondaryBtn:hover { background-color: #272c3e; border-color: #3f4964; color: #ffffff; }"
	);

	auto *main_layout = new QVBoxLayout(this);
	main_layout->setContentsMargins(24, 24, 24, 24);
	main_layout->setSpacing(16);

	// Header row: Icon + Title
	auto *header_row = new QHBoxLayout();
	header_row->setSpacing(12);

	auto *icon_lbl = new QLabel("🎬", this);
	icon_lbl->setStyleSheet("font-size: 28px;");
	header_row->addWidget(icon_lbl);

	auto *title_vbox = new QVBoxLayout();
	title_vbox->setSpacing(2);

	auto *title_lbl = new QLabel(tr("Brak źródeł wideo w kompozycji"), this);
	title_lbl->setStyleSheet("font-size: 16px; font-weight: 800; color: #ffffff;");
	title_vbox->addWidget(title_lbl);

	auto *sub_lbl = new QLabel(tr("Oczekiwanie na uruchomienie gry lub dodanie źródła"), this);
	sub_lbl->setStyleSheet("font-size: 12px; color: #94a3b8;");
	title_vbox->addWidget(sub_lbl);

	header_row->addLayout(title_vbox, 1);
	main_layout->addLayout(header_row);

	// Description body
	auto *desc_lbl = new QLabel(
		tr("W obecnej scenie nie skonfigurowano jeszcze żadnego źródła przechwytywania (gry, okna ani ekranu) "
		   "oraz nie wykryto uruchomionej gry.\n\n"
		   "Możesz przejść do widoku Studio, aby dodać źródło, albo uruchomić bufor w tle."), this);
	desc_lbl->setWordWrap(true);
	desc_lbl->setStyleSheet("font-size: 12px; color: #cbd5e1; line-height: 1.4;");
	main_layout->addWidget(desc_lbl);

	// Action buttons row
	auto *btn_layout = new QVBoxLayout();
	btn_layout->setSpacing(8);

	auto *add_src_btn = new QPushButton(tr("+ Dodaj źródło do kompozycji"), this);
	add_src_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(add_src_btn, &QPushButton::clicked, this, [this]() {
		m_action = NoSourcesAction::AddSource;
		accept();
	});
	btn_layout->addWidget(add_src_btn);

	auto *studio_btn = new QPushButton(tr("🎛 Otwórz Studio i dostosuj scenę"), this);
	studio_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(studio_btn, &QPushButton::clicked, this, [this]() {
		m_action = NoSourcesAction::OpenStudio;
		accept();
	});
	btn_layout->addWidget(studio_btn);

	auto *bottom_row = new QHBoxLayout();
	bottom_row->setSpacing(8);

	auto *start_anyway_btn = new QPushButton(tr("Uruchom mimo to"), this);
	start_anyway_btn->setProperty("class", "PlayTapeSecondaryBtn");
	start_anyway_btn->setStyleSheet("font-size: 11px; padding: 6px 10px; color: #94a3b8;");
	connect(start_anyway_btn, &QPushButton::clicked, this, [this]() {
		m_action = NoSourcesAction::StartAnyway;
		accept();
	});
	bottom_row->addWidget(start_anyway_btn);

	bottom_row->addStretch(1);

	auto *cancel_btn = new QPushButton(tr("Anuluj"), this);
	cancel_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(cancel_btn, &QPushButton::clicked, this, [this]() {
		m_action = NoSourcesAction::Cancel;
		reject();
	});
	bottom_row->addWidget(cancel_btn);

	btn_layout->addLayout(bottom_row);
	main_layout->addLayout(btn_layout);
}

} // namespace playtape::frontend
