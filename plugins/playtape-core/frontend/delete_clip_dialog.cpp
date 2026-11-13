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
		"  background-color: #171C27;"
		"  color: #F3F5FC;"
		"  border: 1px solid #303B4C;"
		"  border-radius: 14px;"
		"}"
		"QLabel { color: #B0BACC; font-size: 12px; }"
	);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(22, 22, 22, 20);
	layout->setSpacing(16);

	// Header with red warning trash icon
	auto *header_row = new QHBoxLayout();
	header_row->setSpacing(12);

	auto *icon_frame = new QFrame(this);
	icon_frame->setFixedSize(40, 40);
	icon_frame->setStyleSheet("background-color: rgba(241, 107, 122, 0.15); border: 1px solid #F16B7A; border-radius: 20px;");
	auto *icon_layout = new QVBoxLayout(icon_frame);
	icon_layout->setContentsMargins(0, 0, 0, 0);
	icon_layout->setAlignment(Qt::AlignCenter);

	auto *icon_lbl = new QLabel(icon_frame);
	icon_lbl->setPixmap(IconHelper::trash_icon(20, QColor("#F16B7A")).pixmap(20, 20));
	icon_layout->addWidget(icon_lbl);
	header_row->addWidget(icon_frame);

	auto *title_box = new QVBoxLayout();
	title_box->setSpacing(2);

	auto *title_lbl = new QLabel("Przenieść to nagranie do Kosza?", this);
	title_lbl->setStyleSheet("font-size: 15px; font-weight: 700; color: #FFFFFF;");
	title_box->addWidget(title_lbl);

	auto *sub_lbl = new QLabel("Plik zostanie bezpiecznie przeniesiony do systemowego Kosza Windows.", this);
	sub_lbl->setStyleSheet("font-size: 11px; color: #8390A5;");
	sub_lbl->setWordWrap(true);
	title_box->addWidget(sub_lbl);

	header_row->addLayout(title_box);
	header_row->addStretch(1);
	layout->addLayout(header_row);

	// Details Card
	auto *details_card = new QFrame(this);
	details_card->setStyleSheet(
		"QFrame {"
		"  background-color: #1D2431;"
		"  border: 1px solid #2B3545;"
		"  border-radius: 8px;"
		"  padding: 10px;"
		"}"
	);
	auto *det_layout = new QVBoxLayout(details_card);
	det_layout->setContentsMargins(0, 0, 0, 0);
	det_layout->setSpacing(6);

	auto *clip_name_lbl = new QLabel(QString("<b>Klip:</b> %1").arg(clip_title), details_card);
	clip_name_lbl->setStyleSheet("color: #F3F5FC; font-size: 12px;");
	clip_name_lbl->setWordWrap(true);
	det_layout->addWidget(clip_name_lbl);

	auto *clip_path_lbl = new QLabel(QString("<b>Ścieżka:</b> <span style='color: #8390A5;'>%1</span>").arg(file_path), details_card);
	clip_path_lbl->setStyleSheet("font-size: 11px;");
	clip_path_lbl->setWordWrap(true);
	det_layout->addWidget(clip_path_lbl);

	layout->addWidget(details_card);

	// Buttons row: [Anuluj] and [Przenieś do Kosza]
	auto *btn_row = new QHBoxLayout();
	btn_row->setSpacing(10);
	btn_row->addStretch(1);

	auto *cancel_btn = new QPushButton("Anuluj", this);
	cancel_btn->setFixedHeight(34);
	cancel_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #1D2431;"
		"  color: #B0BACC;"
		"  border: 1px solid #2B3545;"
		"  border-radius: 6px;"
		"  font-weight: 600;"
		"  font-size: 12px;"
		"  padding: 0 16px;"
		"}"
		"QPushButton:hover { background-color: #232B3A; color: #FFFFFF; border-color: #3B485E; }"
	);
	connect(cancel_btn, &QPushButton::clicked, this, &QDialog::reject);
	btn_row->addWidget(cancel_btn);

	auto *delete_btn = new QPushButton("Przenieś do Kosza", this);
	delete_btn->setFixedHeight(34);
	delete_btn->setIcon(IconHelper::trash_icon(14, QColor("#FFFFFF")));
	delete_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #F16B7A;"
		"  color: #FFFFFF;"
		"  border: none;"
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
