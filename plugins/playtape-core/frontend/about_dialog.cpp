#include "about_dialog.hpp"
#include "../core/playtape_version.hpp"
#include <QHBoxLayout>
#include <QFrame>

namespace playtape::frontend {

AboutDialog::AboutDialog(QWidget *parent)
	: QDialog(parent)
{
	setWindowTitle(tr("O programie PlayTape"));
	setModal(true);
	setFixedSize(520, 480);
	setStyleSheet("background-color: #0c0e12; color: #ffffff;");
	setup_ui();
}

void AboutDialog::setup_ui()
{
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(28, 24, 28, 24);
	layout->setSpacing(14);

	// 1. Header / Logo
	auto *title_label = new QLabel("PLAYTAPE", this);
	title_label->setStyleSheet("font-family: 'Segoe UI', sans-serif; font-size: 26px; font-weight: 800; color: #6366f1; letter-spacing: 2px;");
	layout->addWidget(title_label);

	auto *subtitle_label = new QLabel(tr("Natywny Replay Buffer & Studio Klipów dla Windows 11"), this);
	subtitle_label->setStyleSheet("color: #94a3b8; font-size: 13px; font-weight: 500;");
	layout->addWidget(subtitle_label);

	auto *sep1 = new QFrame(this);
	sep1->setFrameShape(QFrame::HLine);
	sep1->setStyleSheet("color: #232838;");
	layout->addWidget(sep1);

	// 2. Info Grid / Card
	auto *card = new QWidget(this);
	card->setStyleSheet("background-color: #141722; border: 1px solid #232838; border-radius: 8px; padding: 14px;");
	auto *card_layout = new QVBoxLayout(card);
	card_layout->setSpacing(10);

	auto make_row = [this, card_layout](const QString &label, const QString &val, const QString &color = "#ffffff") {
		auto *row = new QHBoxLayout();
		auto *lbl = new QLabel(label, this);
		lbl->setStyleSheet("color: #64748b; font-size: 12px; font-weight: 600; min-width: 140px;");
		auto *v = new QLabel(val, this);
		v->setStyleSheet(QString("color: %1; font-size: 12px; font-weight: 500;").arg(color));
		v->setTextInteractionFlags(Qt::TextSelectableByMouse);
		row->addWidget(lbl);
		row->addWidget(v, 1);
		card_layout->addLayout(row);
	};

	make_row(tr("Wersja aplikacji:"), QString("v%1").arg(playtape::version()), "#6366f1");
	make_row(tr("Commit Git:"), QString::fromStdString(std::string(playtape::commit_hash()) + playtape::dirty_suffix()), "#38bdf8");
	make_row(tr("Konfiguracja builda:"), QString::fromLatin1(playtape::build_config()), "#a78bfa");
	make_row(tr("Data kompilacji:"), QString::fromLatin1(playtape::build_date()), "#e2e8f0");
	make_row(tr("Baza silnika:"), QString::fromLatin1(playtape::obs_base_version()), "#e2e8f0");
	make_row(tr("Licencja:"), QString::fromLatin1(playtape::license_info()), "#10b981");

	layout->addWidget(card);

	// 3. Licensing / Notes
	auto *notes_label = new QLabel(
		tr("PlayTape jest rozwijany jako niezależny, natywny fork OBS Studio 33.0.1 zoptymalizowany dla graczy PC.\n"
		   "Wszystkie prawa autorskie OBS Studio należą do ich twórców (GPLv2+)."),
		this
	);
	notes_label->setWordWrap(true);
	notes_label->setStyleSheet("color: #64748b; font-size: 11px; line-height: 1.4;");
	layout->addWidget(notes_label);

	layout->addStretch();

	// 4. Close Button
	auto *btn_layout = new QHBoxLayout();
	btn_layout->addStretch();
	auto *close_btn = new QPushButton(tr("Zamknij"), this);
	close_btn->setCursor(Qt::PointingHandCursor);
	close_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #6366f1;"
		"  color: #ffffff;"
		"  font-weight: 600;"
		"  font-size: 13px;"
		"  padding: 8px 24px;"
		"  border: none;"
		"  border-radius: 6px;"
		"}"
		"QPushButton:hover {"
		"  background-color: #4f46e5;"
		"}"
	);
	connect(close_btn, &QPushButton::clicked, this, &QDialog::accept);
	btn_layout->addWidget(close_btn);

	layout->addLayout(btn_layout);
}

} // namespace playtape::frontend
