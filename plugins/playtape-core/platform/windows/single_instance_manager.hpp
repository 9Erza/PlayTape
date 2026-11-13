#pragma once

#include <QObject>
#include <QString>
#include <QLocalServer>
#include <QLocalSocket>
#include <windows.h>

namespace playtape::platform {

class SingleInstanceManager : public QObject {
	Q_OBJECT

public:
	static SingleInstanceManager &instance();

	// Check if an instance is already running in current session.
	// If allow_multi is true (e.g. --multi flag), single instance check is bypassed.
	// Returns true if this process is the primary instance and claimed ownership.
	// Returns false if another instance is already running.
	bool check_and_claim_instance(bool allow_multi = false);

	// Try to contact and activate the primary running instance.
	// Returns true if primary instance was successfully notified.
	static bool try_activate_existing_instance();

	// Cleanly shut down IPC server and release mutex
	void shutdown();

	bool is_primary_instance() const { return m_is_primary; }
	bool is_listening() const { return m_server && m_server->isListening(); }

	// Message identifier for Win32 backup activation
	static UINT get_activate_window_message();

signals:
	void activation_requested();
	void quit_requested();

private slots:
	void on_new_connection();

private:
	SingleInstanceManager();
	~SingleInstanceManager() override;

	SingleInstanceManager(const SingleInstanceManager &) = delete;
	SingleInstanceManager &operator=(const SingleInstanceManager &) = delete;

	static QString get_session_server_name();
	static QString get_session_mutex_name();

	HANDLE m_mutex = nullptr;
	QLocalServer *m_server = nullptr;
	bool m_is_primary = false;
	bool m_allow_multi = false;
};

} // namespace playtape::platform
