#pragma once

#include <QObject>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>
#include <QMainWindow>
#include <QAbstractNativeEventFilter>
#include <windows.h>

namespace playtape::frontend {

class TrayManager : public QObject, public QAbstractNativeEventFilter {
	Q_OBJECT

public:
	static TrayManager &instance();

	bool initialize(QMainWindow *mainWindow);
	void teardown();

	void hide_to_tray();
	void restore_from_tray();
	void toggle_visibility();

	bool is_hidden_to_tray() const { return m_hidden_to_tray; }
	bool is_initialized() const { return m_initialized; }

	QSystemTrayIcon *tray_icon() { return m_tray_icon; }

	// Trigger clean application termination
	void request_exit();

	// Event filter to intercept QCloseEvent on main window
	bool eventFilter(QObject *watched, QEvent *event) override;

	// Native event filter for TaskbarCreated message (Explorer restart)
	bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

signals:
	void window_hidden();
	void window_restored();

private slots:
	void on_tray_activated(QSystemTrayIcon::ActivationReason reason);
	void update_menu_state();
	void on_action_open_triggered();
	void on_action_save_replay_triggered();
	void on_action_toggle_replay_triggered();
	void on_action_open_last_clip_triggered();
	void on_action_open_recordings_folder_triggered();
	void on_action_settings_triggered();
	void on_action_exit_triggered();

private:
	TrayManager();
	~TrayManager() override;

	TrayManager(const TrayManager &) = delete;
	TrayManager &operator=(const TrayManager &) = delete;

	void create_tray_icon();
	void create_tray_menu();
	void apply_menu_styling();

	QMainWindow *m_main_window = nullptr;
	QSystemTrayIcon *m_tray_icon = nullptr;
	QMenu *m_tray_menu = nullptr;

	QAction *m_action_toggle_window = nullptr;
	QAction *m_action_replay_status = nullptr;
	QAction *m_action_active_game = nullptr;
	QAction *m_action_save_replay = nullptr;
	QAction *m_action_toggle_replay = nullptr;
	QAction *m_action_open_last_clip = nullptr;
	QAction *m_action_open_recordings = nullptr;
	QAction *m_action_settings = nullptr;
	QAction *m_action_exit = nullptr;

	bool m_initialized = false;
	bool m_hidden_to_tray = false;
	bool m_is_quitting = false;
	UINT m_taskbar_created_msg = 0;
};

} // namespace playtape::frontend
