#pragma once

#include <QDialog>
#include <QTextEdit>
#include <QLabel>
#include <QPushButton>

namespace playtape::frontend {

class CrashDetailsDialog : public QDialog {
	Q_OBJECT

public:
	explicit CrashDetailsDialog(QWidget *parent = nullptr);
	~CrashDetailsDialog() override = default;

private slots:
	void on_open_folder_clicked();
	void on_close_clicked();

private:
	QTextEdit *m_breadcrumbs_text = nullptr;
	QLabel *m_reason_label = nullptr;
};

} // namespace playtape::frontend
