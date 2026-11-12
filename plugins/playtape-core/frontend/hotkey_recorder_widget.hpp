#pragma once

#include <QWidget>
#include <QPushButton>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QKeyEvent>
#include <QString>

#include "../core/hotkey_manager.hpp"

namespace playtape::frontend {

class HotkeyRecorderButton : public QPushButton {
	Q_OBJECT
public:
	explicit HotkeyRecorderButton(QWidget *parent = nullptr);

	void set_current_combo(const QString &combo);
	QString current_combo() const { return m_combo; }
	bool is_recording() const { return m_recording; }

signals:
	void combo_recorded(const QString &combo);
	void recording_cancelled();

protected:
	void keyPressEvent(QKeyEvent *event) override;
	void focusOutEvent(QFocusEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;

private:
	void start_recording();
	void stop_recording(bool cancel);
	void update_display();

	bool m_recording = false;
	QString m_combo;
};

class HotkeyRowWidget : public QWidget {
	Q_OBJECT
public:
	explicit HotkeyRowWidget(core::PlayTapeHotkeyId id,
	                        const QString &title,
	                        const QString &description,
	                        QWidget *parent = nullptr);

	void refresh_display();
	void set_description(const QString &description);
	core::PlayTapeHotkeyId hotkey_id() const { return m_id; }

signals:
	void hotkey_changed(core::PlayTapeHotkeyId id, const QString &new_combo);

private slots:
	void on_combo_recorded(const QString &combo);
	void on_clear_clicked();
	void on_reset_default_clicked();

private:
	core::PlayTapeHotkeyId m_id;
	QLabel *m_title_label = nullptr;
	QLabel *m_desc_label = nullptr;
	HotkeyRecorderButton *m_record_btn = nullptr;
	QPushButton *m_clear_btn = nullptr;
	QPushButton *m_reset_btn = nullptr;
	QLabel *m_conflict_label = nullptr;
};

} // namespace playtape::frontend
