#include "delete_clip_dialog.hpp"
#include "tr_text.hpp"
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
	setWindowTitle(tr_text("PlayTape.DeleteClip.WindowTitle", "Przenieś nagranie do Kosza"));
	setModal(true);
	setFixedWidth(480);
	setStyleSheet(
		"QDialog {"
		"  background-color: #161B26;"
		"  color: #F5F6FC;"
		"  border: 1px solid #303847;"
		"  border-radius: 14px;"
		"}"
		"QLabel { color: #B9C2D1; font-size: 12px; font-family: 'Segoe UI Variable Display', 'Segoe UI', system-ui, sans-serif; }"
	);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(24, 24, 24, 22);
	layout->setSpacing(16);

	// Header with red warning trash icon
	auto *header_row = new QHBoxLayout();
	header_row->setSpacing(12);

	auto *icon_frame = new QFrame(this);
	icon_frame->setFixedSize(42, 42);
	// UX-16: scoped, so the rule does not cascade onto child labels/buttons
	icon_frame->setObjectName("PlayTapeScoped_icon_frame");
	icon_frame->setStyleSheet("#PlayTapeScoped_icon_frame { background-color: rgba(240, 108, 125, 0.15); border: 1px solid #F06C7D; border-radius: 21px; }");
	auto *icon_layout = new QVBoxLayout(icon_frame);
	icon_layout->setContentsMargins(0, 0, 0, 0);
	icon_layout->setAlignment(Qt::AlignCenter);

	auto *icon_lbl = new QLabel(icon_frame);
	icon_lbl->setPixmap(IconHelper::trash_icon(20, QColor("#F06C7D")).pixmap(20, 20));
	icon_layout->addWidget(icon_lbl);
	header_row->addWidget(icon_frame);

	auto *title_box = new QVBoxLayout();
	title_box->setSpacing(2);

	auto *title_lbl = new QLabel(tr_text("PlayTape.DeleteClip.Title", "Przenieść to nagranie do Kosza?"), this);
	title_lbl->setStyleSheet("font-size: 16px; font-weight: 800; color: #F5F6FC;");
	title_box->addWidget(title_lbl);

	auto *sub_lbl = new QLabel(tr_text("PlayTape.DeleteClip.Sub", "Plik zostanie bezpiecznie przeniesiony do systemowego Kosza Windows."), this);
	sub_lbl->setStyleSheet("font-size: 11px; color: #8995A9;");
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
		"  border: 1px solid #303847;"
		"  border-radius: 10px;"
		"  padding: 12px;"
		"}"
	);
	auto *det_layout = new QVBoxLayout(details_card);
	det_layout->setContentsMargins(0, 0, 0, 0);
	det_layout->setSpacing(6);

	auto *clip_name_lbl = new QLabel(QString(tr_text("PlayTape.DeleteClip.Clip", "<b>Klip:</b> %1")).arg(clip_title), details_card);
	clip_name_lbl->setStyleSheet("color: #F5F6FC; font-size: 12px;");
	clip_name_lbl->setWordWrap(true);
	det_layout->addWidget(clip_name_lbl);

	auto *clip_path_lbl = new QLabel(QString(tr_text("PlayTape.DeleteClip.Path", "<b>Ścieżka:</b> <span style='color: #8995A9;'>%1</span>")).arg(file_path), details_card);
	clip_path_lbl->setStyleSheet("font-size: 11px;");
	clip_path_lbl->setWordWrap(true);
	det_layout->addWidget(clip_path_lbl);

	layout->addWidget(details_card);

	// Buttons row: [Anuluj] and [Przenieś do Kosza]
	auto *btn_row = new QHBoxLayout();
	btn_row->setSpacing(10);
	btn_row->addStretch(1);

	auto *cancel_btn = new QPushButton(tr_text("PlayTape.NoSources.Cancel", "Anuluj"), this);
	cancel_btn->setFixedHeight(36);
	cancel_btn->setDefault(true);
	cancel_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #1D2431;"
		"  color: #F5F6FC;"
		"  border: 1px solid #303847;"
		"  border-radius: 8px;"
		"  font-weight: 600;"
		"  font-size: 12px;"
		"  padding: 0 18px;"
		"}"
		"QPushButton:hover { background-color: #252D3C; border-color: #8B7BFF; }"
		"QPushButton:focus { border: 1px solid #CAB8FF; }"
	);
	connect(cancel_btn, &QPushButton::clicked, this, &QDialog::reject);
	btn_row->addWidget(cancel_btn);

	auto *delete_btn = new QPushButton(tr_text("PlayTape.DeleteClip.Confirm", "Przenieś do Kosza"), this);
	delete_btn->setFixedHeight(36);
	delete_btn->setAutoDefault(false);
	delete_btn->setIcon(IconHelper::trash_icon(14, QColor("#FFFFFF")));
	delete_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #F06C7D;"
		"  color: #FFFFFF;"
		"  border: none;"
		"  border-radius: 8px;"
		"  font-weight: 700;"
		"  font-size: 12px;"
		"  padding: 0 20px;"
		"}"
		"QPushButton:hover { background-color: #FF7F8E; }"
		"QPushButton:pressed { background-color: #D45465; }"
		"QPushButton:focus { border: 1px solid #CAB8FF; }"
	);
	connect(delete_btn, &QPushButton::clicked, this, &QDialog::accept);
	btn_row->addWidget(delete_btn);

	layout->addLayout(btn_row);
}

} // namespace playtape::frontend
