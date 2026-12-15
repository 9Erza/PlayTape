#pragma once

// APP-04: the action bar of the selected source, under the Studio preview.

#include <QFrame>

#include <obs.h>

class QHBoxLayout;
class QLabel;
class QPushButton;

namespace playtape::frontend {

class SelectedSourceCard : public QFrame {
	Q_OBJECT

public:
	explicit SelectedSourceCard(QWidget *parent = nullptr);

	void set_item(obs_sceneitem_t *item);
	void set_compact(bool compact); // a narrow window: properties and filters as icons

signals:
	void fit_requested();
	void center_requested();
	void stretch_requested();
	void reset_requested();
	void up_requested();
	void down_requested();
	void properties_requested();
	void filters_requested();
	void remove_requested();

private:
	void build_transforms(QHBoxLayout *bar);
	void build_object_actions(QHBoxLayout *bar);
	QPushButton *add_button(QHBoxLayout *bar, const char *css_class, const QString &text, const QString &tooltip,
				void (SelectedSourceCard::*signal)());

	QLabel *m_title = nullptr;
	QLabel *m_icon = nullptr;
	QWidget *m_actions_container = nullptr;
	QPushButton *m_properties_btn = nullptr;
	QPushButton *m_filters_btn = nullptr;
};

} // namespace playtape::frontend
