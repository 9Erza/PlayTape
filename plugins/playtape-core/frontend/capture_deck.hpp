#pragma once

// The one place with visible capture controls (A++ shell): status, buffer tape, save, record,
// buffer on/off and the overflow menu. Presenter only: it emits intentions, the workspace acts
// through the replay controller and the hotkey manager that own the state.

#include "frontend/capture_view.hpp"

#include <QFrame>

class QLabel;
class QMenu;
class QPushButton;
class QToolButton;

namespace playtape::frontend {

class BufferTape;
class Keycaps;

class CaptureDeck : public QFrame {
	Q_OBJECT

public:
	static constexpr int kFullHeight = 88;
	static constexpr int kCompactHeight = 52;

	explicit CaptureDeck(QWidget *parent = nullptr);

	void set_view(const CaptureView &view);
	void set_compact(bool compact);
	bool is_compact() const { return m_compact; }
	void set_menu(QMenu *menu);

signals:
	void save_requested();
	void record_requested();
	void buffer_toggle_requested();
	void open_folder_requested();

private:
	void build();
	void apply();
	void apply_status();
	void apply_primary();
	void apply_record();
	void apply_buffer();
	void on_primary_clicked();
	QString headline() const;
	QString detail() const;
	QString recording_detail() const;
	const char *tone() const;

	CaptureView m_view;
	bool m_compact = false;
	QWidget *m_status = nullptr;
	QLabel *m_dot = nullptr;
	QLabel *m_title = nullptr;
	QLabel *m_detail = nullptr;
	BufferTape *m_tape = nullptr;
	QWidget *m_spacer = nullptr;
	Keycaps *m_keys = nullptr;
	QPushButton *m_primary = nullptr;
	QPushButton *m_folder = nullptr;
	QPushButton *m_record = nullptr;
	QPushButton *m_buffer = nullptr;
	QToolButton *m_more = nullptr;
};

} // namespace playtape::frontend
