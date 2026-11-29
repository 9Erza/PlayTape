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

signals:
	void close_requested();

protected:
	void closeEvent(QCloseEvent *event) override;
};

} // namespace playtape::frontend
