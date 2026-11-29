#pragma once

#include <QPointer>
#include <QWidget>

class QToolButton;

namespace playtape::frontend {

// PlayTape-owned window controls for the custom title bar. The native caption
// is hidden by workspace_window_frame; these buttons replace it.
class WindowCaptionButtons : public QWidget {
	Q_OBJECT

public:
	explicit WindowCaptionButtons(QWidget *parent = nullptr);

	// Shows the controls only when the window actually uses the custom frame
	// (the "playtapeCustomFrame" property set by set_workspace_window_frame).
	void set_window(QWidget *window);

	QToolButton *minimize_button() const { return m_minimize; }
	QToolButton *maximize_button() const { return m_maximize; }
	QToolButton *close_button() const { return m_close; }

protected:
	bool eventFilter(QObject *watched, QEvent *event) override;

private:
	void update_state();

	QPointer<QWidget> m_window;
	QToolButton *m_minimize = nullptr;
	QToolButton *m_maximize = nullptr;
	QToolButton *m_close = nullptr;
};

} // namespace playtape::frontend
