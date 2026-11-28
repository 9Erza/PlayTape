#pragma once

#include <QPushButton>

namespace playtape::frontend {

class ProjectLinksButton final : public QPushButton {
	Q_OBJECT

public:
	explicit ProjectLinksButton(QWidget *parent = nullptr);

signals:
	void about_requested();
};

} // namespace playtape::frontend
