#pragma once

#include <QDialog>
#include <QString>

class QLabel;

namespace playtape::frontend {

// A PlayTape-owned top-level surface for the failure path. It must never fall
// back to the OBS main window when the workspace cannot be initialized.
class StartupRecoveryWindow : public QDialog {
	Q_OBJECT

public:
	explicit StartupRecoveryWindow(const QString &detail, QWidget *parent = nullptr);

	void set_detail(const QString &detail);

signals:
	void retry_requested();
	void open_logs_requested();

private:
	QLabel *m_detail = nullptr;
};

} // namespace playtape::frontend
