#pragma once

// A-01a: "Globalne skróty klawiszowe" settings page, extracted from PlayTapeWorkspace.

#include "core/hotkey_manager.hpp"

#include <QFrame>

#include <cstdint>
#include <vector>

class QPushButton;

namespace playtape::frontend {

class HotkeyRowWidget;

class HotkeysSettingsPage : public QFrame {
	Q_OBJECT

public:
	explicit HotkeysSettingsPage(QWidget *parent = nullptr);

	void update_descriptions(uint32_t duration_sec);

signals:
	void hotkeys_changed();
	void notification_requested(const QString &text);

private slots:
	void on_hotkey_changed(core::PlayTapeHotkeyId id, const QString &combo);
	void on_reset_all_clicked();

private:
	std::vector<HotkeyRowWidget *> m_rows;
};

} // namespace playtape::frontend
