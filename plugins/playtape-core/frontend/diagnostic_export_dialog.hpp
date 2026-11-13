#pragma once

#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QTextEdit>
#include <QVBoxLayout>

namespace playtape::frontend {

class DiagnosticExportDialog : public QDialog {
	Q_OBJECT

public:
	explicit DiagnosticExportDialog(QWidget *parent = nullptr);
	~DiagnosticExportDialog() override = default;

private slots:
	void on_save_clicked();
	void on_cancel_clicked();
	void on_include_dumps_toggled(bool checked);

private:
	void refresh_preview();

	QTextEdit *m_preview_text = nullptr;
	QCheckBox *m_include_dumps_check = nullptr;
	QLabel *m_files_summary_label = nullptr;
	QPushButton *m_save_btn = nullptr;
	QPushButton *m_cancel_btn = nullptr;
};

} // namespace playtape::frontend
