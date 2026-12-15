#include "delete_clip_dialog.hpp"
#include "tr_text.hpp"
#include "icon_helper.hpp"
#include "pt_style.hpp"
#include "workspace_theme.hpp"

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
	setObjectName("PlayTapeDeleteClipDialog");
	setStyleSheet(get_workspace_stylesheet());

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
	auto *icon_layout = new QVBoxLayout(icon_frame);
	icon_layout->setContentsMargins(0, 0, 0, 0);
	icon_layout->setAlignment(Qt::AlignCenter);

	auto *icon_lbl = new QLabel(icon_frame);
	icon_lbl->setPixmap(IconHelper::trash_icon(20, QColor("#FF5C5C")).pixmap(20, 20));
	icon_layout->addWidget(icon_lbl);
	header_row->addWidget(icon_frame);

	auto *title_box = new QVBoxLayout();
	title_box->setSpacing(2);

	auto *title_lbl = new QLabel(tr_text("PlayTape.DeleteClip.Title", "Przenieść to nagranie do Kosza?"), this);
	title_lbl->setProperty("class", "ptDialogTitle");
	title_box->addWidget(title_lbl);

	auto *sub_lbl = new QLabel(tr_text("PlayTape.DeleteClip.Sub", "Plik zostanie bezpiecznie przeniesiony do systemowego Kosza Windows."), this);
	sub_lbl->setProperty("class", "ptInfoText");
	sub_lbl->setWordWrap(true);
	title_box->addWidget(sub_lbl);

	header_row->addLayout(title_box);
	header_row->addStretch(1);
	layout->addLayout(header_row);

	// Details Card
	auto *details_card = new QFrame(this);
	details_card->setProperty("class", "PlayTapeCard");
	auto *det_layout = new QVBoxLayout(details_card);
	det_layout->setContentsMargins(0, 0, 0, 0);
	det_layout->setSpacing(6);

	auto *clip_name_lbl = new QLabel(QString(tr_text("PlayTape.DeleteClip.Clip", "<b>Klip:</b> %1")).arg(clip_title), details_card);
	clip_name_lbl->setProperty("class", "ptDiagValue");
	clip_name_lbl->setWordWrap(true);
	det_layout->addWidget(clip_name_lbl);

	auto *clip_path_lbl = new QLabel(QString(tr_text("PlayTape.DeleteClip.Path", "<b>Ścieżka:</b> <span style='color: #A8A4C9;'>%1</span>")).arg(file_path), details_card);
	clip_path_lbl->setProperty("class", "ptInfoText");
	clip_path_lbl->setWordWrap(true);
	det_layout->addWidget(clip_path_lbl);

	layout->addWidget(details_card);

	// Buttons row: [Anuluj] and [Przenieś do Kosza]
	auto *btn_row = new QHBoxLayout();
	btn_row->setSpacing(10);

	auto *cancel_btn = new QPushButton(tr_text("PlayTape.NoSources.Cancel", "Anuluj"), this);
	cancel_btn->setFixedHeight(36);
	cancel_btn->setDefault(true);
	cancel_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(cancel_btn, &QPushButton::clicked, this, &QDialog::reject);

	auto *delete_btn = new QPushButton(tr_text("PlayTape.DeleteClip.Confirm", "Przenieś do Kosza"), this);
	delete_btn->setFixedHeight(36);
	delete_btn->setAutoDefault(false);
	delete_btn->setIcon(IconHelper::trash_icon(14, QColor("#FFFFFF")));
	delete_btn->setProperty("class", "ptDangerBtn");
	connect(delete_btn, &QPushButton::clicked, this, &QDialog::accept);
	btn_row->addWidget(delete_btn);
	btn_row->addWidget(cancel_btn);
	btn_row->addStretch(1);

	layout->addLayout(btn_row);
}

} // namespace playtape::frontend
