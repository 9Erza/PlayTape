#include "diagnostic_export_dialog.hpp"
#include "tr_text.hpp"
#include "../core/diagnostic_bundle_service.hpp"
#include "../core/playtape_version.hpp"

#include <QFileDialog>
#include <QMessageBox>
#include <QDesktopServices>
#include <QUrl>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QFrame>

namespace playtape::frontend {

DiagnosticExportDialog::DiagnosticExportDialog(QWidget *parent)
	: QDialog(parent)
{
	setWindowTitle(tr_text("PlayTape.DiagExport.WindowTitle", "Eksportuj raport diagnostyczny PlayTape"));
	setFixedSize(580, 520);
	setStyleSheet(
		"QDialog { background-color: #171C27; color: #F3F5FC; font-family: 'Segoe UI Variable Display', 'Segoe UI', sans-serif; border: 1px solid #303B4C; border-radius: 14px; }"
		"QLabel { color: #B0BACC; font-size: 12px; }"
		"QTextEdit { background-color: #1D2431; border: 1px solid #2B3545; border-radius: 8px; color: #F3F5FC; font-family: 'Consolas', monospace; font-size: 11px; padding: 8px; }"
		"QCheckBox { color: #E2E8F0; font-size: 12px; spacing: 8px; }"
		"QCheckBox::indicator { width: 18px; height: 18px; border-radius: 5px; border: 1px solid #2B3545; background-color: #171C27; }"
		"QCheckBox::indicator:checked { background-color: #8178FF; border-color: #8178FF; }"
		"QPushButton.PlayTapePrimaryBtn { background-color: #8178FF; color: #FFFFFF; font-weight: 700; border-radius: 8px; padding: 8px 18px; border: none; font-size: 12px; }"
		"QPushButton.PlayTapePrimaryBtn:hover { background-color: #9690FF; }"
		"QPushButton.PlayTapeSecondaryBtn { background-color: #1D2431; color: #E2E8F0; border-radius: 8px; padding: 8px 16px; border: 1px solid #2B3545; font-size: 12px; font-weight: 600; }"
		"QPushButton.PlayTapeSecondaryBtn:hover { background-color: #283244; border-color: #3B485E; color: #FFFFFF; }"
	);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(20, 20, 20, 20);
	layout->setSpacing(14);

	auto *hdr = new QLabel(tr_text("PlayTape.DiagExport.Header", "Raport Diagnostyczny i Stanu Aplikacji"), this);
	hdr->setStyleSheet("font-size: 16px; font-weight: 700; color: #ffffff;");
	layout->addWidget(hdr);

	auto *desc = new QLabel(
		tr_text("PlayTape.DiagExport.Desc", "Wygenerowany raport zawiera zanonimizowane logi, parametry sprzętowe oraz stan potoków wideo i audio. "
		"Pliki nie zawierają nagrań wideo, haseł ani prywatnych danych. Raport jest zapisywany wyłącznie na Twoim dysku lokalnym."),
		this
	);
	desc->setWordWrap(true);
	desc->setStyleSheet("color: #94a3b8; font-size: 11px; line-height: 1.4;");
	layout->addWidget(desc);

	m_preview_text = new QTextEdit(this);
	m_preview_text->setReadOnly(true);
	layout->addWidget(m_preview_text, 1);

	m_files_summary_label = new QLabel(this);
	m_files_summary_label->setStyleSheet("color: #38bdf8; font-weight: 600; font-size: 11px;");
	layout->addWidget(m_files_summary_label);

	m_include_dumps_check = new QCheckBox(tr_text("PlayTape.DiagExport.IncludeDumps", "Dołącz zrzuty pamięci awarii (minidump, opcjonalne)"), this);
	m_include_dumps_check->setChecked(false);
	connect(m_include_dumps_check, &QCheckBox::toggled, this, &DiagnosticExportDialog::on_include_dumps_toggled);
	layout->addWidget(m_include_dumps_check);

	auto *btn_layout = new QHBoxLayout();
	btn_layout->addStretch(1);

	m_cancel_btn = new QPushButton(tr_text("PlayTape.NoSources.Cancel", "Anuluj"), this);
	m_cancel_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_cancel_btn, &QPushButton::clicked, this, &DiagnosticExportDialog::on_cancel_clicked);
	btn_layout->addWidget(m_cancel_btn);

	m_save_btn = new QPushButton(tr_text("PlayTape.DiagExport.SaveZip", "Zapisz archiwum ZIP..."), this);
	m_save_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_save_btn, &QPushButton::clicked, this, &DiagnosticExportDialog::on_save_clicked);
	btn_layout->addWidget(m_save_btn);

	layout->addLayout(btn_layout);

	refresh_preview();
}

void DiagnosticExportDialog::refresh_preview()
{
	bool include_dumps = m_include_dumps_check ? m_include_dumps_check->isChecked() : false;
	auto preview = core::DiagnosticBundleService::instance().prepare_preview(include_dumps);

	QString txt = "=== INFORMACJE O SYSTEMIE ===\n" +
		      QString::fromStdString(preview.system_summary) +
		      "\n=== STAN NAGRYWANIA (5 DOMEN) ===\n" +
		      QString::fromStdString(preview.health_summary) +
		      "\n=== PLIKI DO ZAPAKOWANIA W ARCHIWUM ZIP ===\n";

	for (const auto &file : preview.file_entries) {
		txt += "  • " + QString::fromStdString(file) + "\n";
	}

	m_preview_text->setPlainText(txt);

	size_t kb = preview.estimated_size_bytes / 1024;
	m_files_summary_label->setText(
		QString(tr_text("PlayTape.DiagExport.Summary", "Zawartość: %1 plików • Szacowany rozmiar paczki: ~%2 KB"))
			.arg(preview.file_entries.size())
			.arg(kb)
	);
}

void DiagnosticExportDialog::on_include_dumps_toggled(bool)
{
	refresh_preview();
}

void DiagnosticExportDialog::on_cancel_clicked()
{
	reject();
}

void DiagnosticExportDialog::on_save_clicked()
{
	std::string def_name = core::DiagnosticBundleService::generate_default_filename();
	QString save_path = QFileDialog::getSaveFileName(
		this,
		"Zapisz raport diagnostyczny PlayTape",
		QString::fromStdString(def_name),
		"Archiwa ZIP (*.zip)"
	);

	if (save_path.isEmpty()) {
		return;
	}

	bool include_dumps = m_include_dumps_check->isChecked();
	std::string error;
	bool ok = core::DiagnosticBundleService::instance().export_bundle(save_path.toStdString(), include_dumps, error);

	if (ok) {
		QMessageBox msg(this);
		msg.setWindowTitle(tr_text("PlayTape.DiagExport.DoneTitle", "Eksport zakończony sukcesem"));
		msg.setText(tr_text("PlayTape.DiagExport.DoneText", "Raport diagnostyczny został pomyślnie wygenerowany i zapisany na dysku."));
		msg.setInformativeText(save_path);
		msg.setIcon(QMessageBox::Information);
		auto *open_folder_btn = msg.addButton(tr_text("PlayTape.Player.ShowInFolder", "Pokaż w folderze"), QMessageBox::ActionRole);
		msg.addButton("Zamknij", QMessageBox::AcceptRole);
		msg.exec();

		if (msg.clickedButton() == open_folder_btn) {
			QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(save_path).absolutePath()));
		}
		accept();
	} else {
		QMessageBox::critical(this, tr_text("PlayTape.DiagExport.ErrorTitle", "Błąd eksportu"), QString::fromStdString(error));
	}
}

} // namespace playtape::frontend
