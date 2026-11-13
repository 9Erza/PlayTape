#include "diagnostic_export_dialog.hpp"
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
	setWindowTitle("Eksportuj raport diagnostyczny PlayTape");
	setFixedSize(580, 520);
	setStyleSheet(
		"QDialog { background-color: #0f1115; color: #f1f5f9; font-family: 'Segoe UI', sans-serif; }"
		"QLabel { color: #cbd5e1; font-size: 12px; }"
		"QTextEdit { background-color: #161922; border: 1px solid #232838; border-radius: 6px; color: #e2e8f0; font-family: 'Consolas', monospace; font-size: 11px; padding: 8px; }"
		"QCheckBox { color: #e2e8f0; font-size: 12px; spacing: 8px; }"
		"QCheckBox::indicator { width: 16px; height: 16px; border-radius: 4px; border: 1px solid #475569; background-color: #1e293b; }"
		"QCheckBox::indicator:checked { background-color: #00d2c4; border-color: #00d2c4; }"
		"QPushButton.PlayTapePrimaryBtn { background-color: #00d2c4; color: #000000; font-weight: 700; border-radius: 6px; padding: 8px 18px; border: none; font-size: 12px; }"
		"QPushButton.PlayTapePrimaryBtn:hover { background-color: #38bdf8; }"
		"QPushButton.PlayTapeSecondaryBtn { background-color: #1e293b; color: #f1f5f9; border-radius: 6px; padding: 8px 16px; border: 1px solid #334155; font-size: 12px; }"
		"QPushButton.PlayTapeSecondaryBtn:hover { background-color: #334155; }"
	);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(20, 20, 20, 20);
	layout->setSpacing(14);

	auto *hdr = new QLabel("Raport Diagnostyczny i Stanu Aplikacji", this);
	hdr->setStyleSheet("font-size: 16px; font-weight: 700; color: #ffffff;");
	layout->addWidget(hdr);

	auto *desc = new QLabel(
		"Wygenerowany raport zawiera zanonimizowane logi, parametry sprzętowe oraz stan potoków wideo i audio. "
		"Pliki nie zawierają nagrań wideo, haseł ani prywatnych danych. Raport jest zapisywany wyłącznie na Twoim dysku lokalnym.",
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

	m_include_dumps_check = new QCheckBox("Dołącz zrzuty pamięci awarii (minidump, opcjonalne)", this);
	m_include_dumps_check->setChecked(false);
	connect(m_include_dumps_check, &QCheckBox::toggled, this, &DiagnosticExportDialog::on_include_dumps_toggled);
	layout->addWidget(m_include_dumps_check);

	auto *btn_layout = new QHBoxLayout();
	btn_layout->addStretch(1);

	m_cancel_btn = new QPushButton("Anuluj", this);
	m_cancel_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_cancel_btn, &QPushButton::clicked, this, &DiagnosticExportDialog::on_cancel_clicked);
	btn_layout->addWidget(m_cancel_btn);

	m_save_btn = new QPushButton("Zapisz archiwum ZIP...", this);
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
		QString("Zawartość: %1 plików • Szacowany rozmiar paczki: ~%2 KB")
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
		msg.setWindowTitle("Eksport zakończony sukcesem");
		msg.setText("Raport diagnostyczny został pomyślnie wygenerowany i zapisany na dysku.");
		msg.setInformativeText(save_path);
		msg.setIcon(QMessageBox::Information);
		auto *open_folder_btn = msg.addButton("Pokaż w folderze", QMessageBox::ActionRole);
		msg.addButton("Zamknij", QMessageBox::AcceptRole);
		msg.exec();

		if (msg.clickedButton() == open_folder_btn) {
			QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(save_path).absolutePath()));
		}
		accept();
	} else {
		QMessageBox::critical(this, "Błąd eksportu", QString::fromStdString(error));
	}
}

} // namespace playtape::frontend
