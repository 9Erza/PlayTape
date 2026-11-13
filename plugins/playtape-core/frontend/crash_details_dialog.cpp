#include "crash_details_dialog.hpp"
#include "../core/crash_recovery_manager.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDesktopServices>
#include <QUrl>

namespace playtape::frontend {

CrashDetailsDialog::CrashDetailsDialog(QWidget *parent)
	: QDialog(parent)
{
	setWindowTitle("Szczegóły nieoczekiwanego zamknięcia PlayTape");
	setFixedSize(540, 420);
	setStyleSheet(
		"QDialog { background-color: #0f1115; color: #f1f5f9; font-family: 'Segoe UI', sans-serif; }"
		"QLabel { color: #cbd5e1; font-size: 12px; }"
		"QTextEdit { background-color: #161922; border: 1px solid #232838; border-radius: 6px; color: #f87171; font-family: 'Consolas', monospace; font-size: 11px; padding: 8px; }"
		"QPushButton.PlayTapeSecondaryBtn { background-color: #1e293b; color: #f1f5f9; border-radius: 6px; padding: 6px 14px; border: 1px solid #334155; font-size: 12px; }"
		"QPushButton.PlayTapeSecondaryBtn:hover { background-color: #334155; }"
	);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(20, 20, 20, 20);
	layout->setSpacing(12);

	auto *hdr = new QLabel("Diagnostyka Ostatniej Awarii / Zamknięcia", this);
	hdr->setStyleSheet("font-size: 15px; font-weight: 700; color: #f87171;");
	layout->addWidget(hdr);

	const auto &info = core::CrashRecoveryManager::instance().last_crash_info();

	m_reason_label = new QLabel(this);
	m_reason_label->setText(QString("Powód: %1\nCzas rejestracji: %2 • Sesja: %3")
					.arg(QString::fromStdString(info.reason))
					.arg(QString::fromStdString(info.crash_time_iso))
					.arg(QString::fromStdString(info.session_id.empty() ? "nieznana" : info.session_id)));
	m_reason_label->setWordWrap(true);
	m_reason_label->setStyleSheet("color: #e2e8f0; font-size: 12px;");
	layout->addWidget(m_reason_label);

	auto *bc_hdr = new QLabel("Ostatnie zarejestrowane operacje (Breadcrumbs):", this);
	bc_hdr->setStyleSheet("font-weight: 600; color: #94a3b8; font-size: 11px;");
	layout->addWidget(bc_hdr);

	m_breadcrumbs_text = new QTextEdit(this);
	m_breadcrumbs_text->setReadOnly(true);

	QString bcs;
	if (info.last_breadcrumbs.empty()) {
		bcs = "[Brak zarejestrowanych operacji w pliku stanu sesji]";
	} else {
		for (const auto &b : info.last_breadcrumbs) {
			bcs += QString::fromStdString(b) + "\n";
		}
	}
	m_breadcrumbs_text->setPlainText(bcs);
	layout->addWidget(m_breadcrumbs_text, 1);

	auto *btn_layout = new QHBoxLayout();
	auto *open_folder_btn = new QPushButton("Otwórz katalog awarii...", this);
	open_folder_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(open_folder_btn, &QPushButton::clicked, this, &CrashDetailsDialog::on_open_folder_clicked);
	btn_layout->addWidget(open_folder_btn);

	btn_layout->addStretch(1);

	auto *close_btn = new QPushButton("Zamknij", this);
	close_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(close_btn, &QPushButton::clicked, this, &CrashDetailsDialog::on_close_clicked);
	btn_layout->addWidget(close_btn);

	layout->addLayout(btn_layout);
}

void CrashDetailsDialog::on_open_folder_clicked()
{
	std::string crash_dir = core::CrashRecoveryManager::instance().crash_directory();
	QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(crash_dir)));
}

void CrashDetailsDialog::on_close_clicked()
{
	accept();
}

} // namespace playtape::frontend
