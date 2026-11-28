#pragma once

#include <QFrame>

class QMenu;

namespace playtape::frontend {

class ProjectLinksFooter final : public QFrame {
	Q_OBJECT

public:
	explicit ProjectLinksFooter(QWidget *parent = nullptr);
	QMenu *menu() const { return m_menu; }

signals:
	void about_requested();

private:
	QMenu *m_menu = nullptr;
};

} // namespace playtape::frontend
