#pragma once

// A-01d1: selected source card (labels + transform/properties/filters actions).

#include <QFrame>

#include <obs.h>

class QLabel;
class QPushButton;

namespace playtape::frontend {

class SelectedSourceCard : public QFrame {
	Q_OBJECT

public:
	explicit SelectedSourceCard(QWidget *parent = nullptr);

	void set_item(obs_sceneitem_t *item);

signals:
	void fit_requested();
	void center_requested();
	void stretch_requested();
	void reset_requested();
	void properties_requested();
	void filters_requested();

private:
	QLabel *m_title = nullptr;
	QLabel *m_type = nullptr;
	QLabel *m_visibility = nullptr;
	QLabel *m_lock = nullptr;
	QLabel *m_transform = nullptr;
	QWidget *m_actions_container = nullptr;
	QPushButton *m_fit_btn = nullptr;
	QPushButton *m_center_btn = nullptr;
	QPushButton *m_stretch_btn = nullptr;
	QPushButton *m_reset_btn = nullptr;
	QPushButton *m_properties_btn = nullptr;
	QPushButton *m_filters_btn = nullptr;
};

} // namespace playtape::frontend
