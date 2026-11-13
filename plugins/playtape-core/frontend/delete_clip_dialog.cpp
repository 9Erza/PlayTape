#include "delete_clip_dialog.hpp"
#include "icon_helper.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QFrame>

namespace playtape::frontend {

DeleteClipDialog::DeleteClipDialog(const QString &clip_title, const QString &file_path, QWidget *parent)
	: QDialog(parent)
{
	setup_ui(clip_title, file_path);
}

void DeleteClipDialog::setup_ui(const QString &clip_title, const QString &file_path)
{
	setWindowTitle("Przenieś nagranie do Kosza");
	setModal(true);
	setFixedWidth(460);
	setStyleSheet(
		"QDialog {"
		"  background-color: #0f1117;"
		"  color: #f1f5f9;"
		"  border: 1px solid #232838;"
		"  border-radius: 10px;"
		"}"
		"QLabel { color: #cbd5e1; font-size: 12px; }"
	);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(20, 20, 20, 18);
	layout->setSpacing(14);

	// Header with red warning trash icon
	auto *header_row = new QHBoxLayout();
	header_row->setSpacing(12);

	auto *icon_frame = new QFrame(this);
	icon_frame->setFixedSize(40, 40);
	icon_frame->setStyleSheet("background-color: #450a0a; border: 1px solid #7f1d1d; border-radius: 20px;");
	auto *icon_layout = new QVBoxLayout(icon_frame);
	icon_layout->setContentsMargins(0, 0, 0, 0);
	icon_layout->setAlignment(Qt::AlignCenter);

	auto *icon_lbl = new QLabel(icon_frame);
	icon_lbl->setPixmap(IconHelper::trash_icon(20, QColor("#ef4444")).pixmap(20, 20));
	icon_layout->addWidget(icon_lbl);
	header_row->addWidget(icon_frame);

	auto *title_box = new QVBoxLayout();
	title_box->setSpacing(2);

	auto *title_lbl = new QLabel("Przenieść to nagranie do Kosza?", this);
	title_lbl->setStyleSheet("font-size: 15px; font-weight: 700; color: #ffffff;");
	title_box->addWidget(title_lbl);

	auto *sub_lbl = new QLabel("Plik zostanie bezpiecznie przeniesiony do systemowego Kosza Windows.", this);
	sub_lbl->setStyleSheet("font-size: 11px; color: #94a3b8;");
	sub_lbl->setWordWrap(true);
	title_box->addWidget(sub_lbl);

	header_row->addLayout(title_box);
	header_row->addStretch(1);
	layout->addLayout(header_row);

	// Details Card
	auto *details_card = new QFrame(this);
	details_card->setStyleSheet(
		"QFrame {"
		"  background-color: #141722;"
		"  border: 1px solid #23283a;"
		"  border-radius: 6px;"
		"  padding: 10px;"
		"}"
	);
	auto *det_layout = new QVBoxLayout(details_card);
	det_layout->setContentsMargins(0, 0, 0, 0);
	det_layout->setSpacing(6);

	auto *clip_name_lbl = new QLabel(QString("<b>Klip:</b> %1").arg(clip_title), details_card);
	clip_name_lbl->setStyleSheet("color: #f8fafc; font-size: 12px;");
	clip_name_lbl->setWordWrap(true);
	det_layout->addWidget(clip_name_lbl);

	auto *clip_path_lbl = new QLabel(QString("<b>Ścieżka:</b> <span style='color: #94a3b8;'>%1</span>").arg(file_path), details_card);
	clip_path_lbl->setStyleSheet("font-size: 11px;");
	clip_path_lbl->setWordWrap(true);
	det_layout->addWidget(clip_path_lbl);

	layout->addWidget(details_card);

	// Buttons row: [Anuluj] and [Przenieś do Kosza]
	auto *btn_row = new QHBoxLayout();
	btn_row->setSpacing(10);
	btn_row->addStretch(1);

	auto *cancel_btn = new QPushButton("Anuluj", this);
	cancel_btn->setFixedHeight(32);
	cancel_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #1a1e28;"
		"  color: #cbd5e1;"
		"  border: 1px solid #2d3548;"
		"  border-radius: 6px;"
		"  font-weight: 600;"
		"  font-size: 12px;"
		"  padding: 0 16px;"
		"}"
		"QPushButton:hover { background-color: #242a38; color: #ffffff; }"
	);
	connect(cancel_btn, &QPushButton::clicked, this, &QDialog::reject);
	btn_row->addWidget(cancel_btn);

	auto *delete_btn = new QPushButton("Przenieś do Kosza", this);
	delete_btn->setFixedHeight(32);
	delete_btn->setIcon(IconHelper::trash_icon(14, QColor("#ffffff")));
	delete_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #dc2626;"
		"  color: #ffffff;"
		"  border: 1px solid #b91c1c;"
		"  border-radius: 6px;"
		"  font-weight: 700;"
		"  font-size: 12px;"
		"  padding: 0 16px;"
		"}"
		"QPushButton:hover { background-color: #ef4444; }"
		"QPushButton:pressed { background-color: #991b1b; }"
	);
	connect(delete_btn, &QPushButton::clicked, this, &QDialog::accept);
	btn_row->addWidget(delete_btn);

	layout->addLayout(btn_row);
}

} // namespace playtape::frontend
