#pragma once

#include <QMainWindow>

class QCloseEvent;

namespace playtape::frontend {

// Top-level window owned by PlayTape. The OBS main window remains an internal
// engine host and must never be shown as the product UI.
class PlayTapeMainWindow : public QMainWindow {
	Q_OBJECT

public:
	explicit PlayTapeMainWindow(QWidget *content, QWidget *parent = nullptr);
	void set_custom_frame(bool enabled);

signals:
	void close_requested();

protected:
	void closeEvent(QCloseEvent *event) override;
	void changeEvent(QEvent *event) override;
	void paintEvent(QPaintEvent *event) override;

private:
	void update_frame_inset();
	bool m_custom_frame = false;
};

} // namespace playtape::frontend
