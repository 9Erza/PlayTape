#include "startup_recovery_window.hpp"
#include "tr_text.hpp"
#include "workspace_theme.hpp"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

namespace playtape::frontend {

StartupRecoveryWindow::StartupRecoveryWindow(const QString &detail, QWidget *parent)
	: QDialog(parent)
{
	setObjectName(QStringLiteral("PlayTapeStartupRecovery"));
	setWindowTitle(tr_text("PlayTape.Startup.Title", "PlayTape — problem ze startem"));
	setWindowIcon(qApp->windowIcon());
	setMinimumWidth(520);
	setStyleSheet(get_workspace_stylesheet() +
		      QStringLiteral("QDialog#PlayTapeStartupRecovery { background-color: #0D1017; }"));
	setAttribute(Qt::WA_StyledBackground, true);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(28, 26, 28, 24);
	layout->setSpacing(14);

	auto *header = new QHBoxLayout();
	header->setSpacing(12);
	auto *icon = new QLabel(this);
	icon->setObjectName(QStringLiteral("PlayTapeStartupIcon"));
	const QPixmap icon_pixmap = qApp->windowIcon().pixmap(44, 44);
	if (!icon_pixmap.isNull()) {
		icon->setPixmap(icon_pixmap);
	}
	icon->setFixedSize(44, 44);
	header->addWidget(icon);

	auto *title = new QLabel(tr_text("PlayTape.Startup.Heading", "PlayTape nie może wystartować"), this);
	title->setObjectName(QStringLiteral("PlayTapeStartupHeading"));
	title->setWordWrap(true);
	title->setStyleSheet("font-size: 20px; font-weight: 700; color: #F5F1FA; background: transparent;");
	header->addWidget(title, 1);
	layout->addLayout(header);

	auto *description = new QLabel(
		tr_text("PlayTape.Startup.Body",
			"Nie udało się przygotować interfejsu aplikacji. Możesz spróbować ponownie albo otworzyć logi, "
			"żeby znaleźć przyczynę. Ustawienia i nagrania nie zostały zmienione."),
		this);
	description->setWordWrap(true);
	description->setStyleSheet("font-size: 13px; color: #C1BACD; background: transparent;");
	layout->addWidget(description);

	m_detail = new QLabel(detail, this);
	m_detail->setObjectName(QStringLiteral("PlayTapeStartupDetail"));
	m_detail->setWordWrap(true);
	m_detail->setTextInteractionFlags(Qt::TextSelectableByMouse);
	m_detail->setStyleSheet(
		"background-color: #171C27; border: 1px solid #2B3545; border-radius: 8px; "
		"color: #D8D2E6; font-family: Consolas, monospace; font-size: 11px; padding: 10px;");
	layout->addWidget(m_detail);

	auto *actions = new QHBoxLayout();
	actions->setSpacing(8);
	auto *logs = new QPushButton(tr_text("PlayTape.Startup.OpenLogs", "Otwórz logi"), this);
	logs->setObjectName(QStringLiteral("PlayTapeStartupOpenLogs"));
	logs->setProperty("class", "PlayTapeSecondaryBtn");
	connect(logs, &QPushButton::clicked, this, &StartupRecoveryWindow::open_logs_requested);
	actions->addWidget(logs);
	actions->addStretch(1);

	auto *quit = new QPushButton(tr_text("PlayTape.Startup.Quit", "Zamknij"), this);
	quit->setObjectName(QStringLiteral("PlayTapeStartupQuit"));
	quit->setProperty("class", "PlayTapeSecondaryBtn");
	connect(quit, &QPushButton::clicked, this, &QDialog::reject);
	actions->addWidget(quit);

	auto *retry = new QPushButton(tr_text("PlayTape.Startup.Retry", "Spróbuj ponownie"), this);
	retry->setObjectName(QStringLiteral("PlayTapeStartupRetry"));
	retry->setProperty("class", "PlayTapePrimaryBtn");
	retry->setDefault(true);
	connect(retry, &QPushButton::clicked, this, &StartupRecoveryWindow::retry_requested);
	actions->addWidget(retry);
	layout->addLayout(actions);
}

void StartupRecoveryWindow::set_detail(const QString &detail)
{
	if (m_detail) {
		m_detail->setText(detail);
	}
}

} // namespace playtape::frontend
