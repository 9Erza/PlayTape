#include "single_instance_manager.hpp"
#include "../../core/logger.hpp"

namespace playtape::platform {

namespace {
UINT s_activate_msg = 0;

DWORD get_current_session_id()
{
	DWORD session_id = 0;
	if (!ProcessIdToSessionId(GetCurrentProcessId(), &session_id)) {
		session_id = 0;
	}
	return session_id;
}
}

UINT SingleInstanceManager::get_activate_window_message()
{
	if (s_activate_msg == 0) {
		s_activate_msg = RegisterWindowMessageW(L"PlayTape_ActivateWindow");
	}
	return s_activate_msg;
}

QString SingleInstanceManager::get_session_server_name()
{
	return QString("PlayTape_IPC_Session_%1").arg(get_current_session_id());
}

QString SingleInstanceManager::get_session_mutex_name()
{
	return QString("Local\\PlayTape_Mutex_Session_%1").arg(get_current_session_id());
}

SingleInstanceManager &SingleInstanceManager::instance()
{
	static SingleInstanceManager s_instance;
	return s_instance;
}

SingleInstanceManager::SingleInstanceManager()
	: QObject(nullptr)
{
}

SingleInstanceManager::~SingleInstanceManager()
{
	shutdown();
}

bool SingleInstanceManager::check_and_claim_instance(bool allow_multi)
{
	m_allow_multi = allow_multi;
	if (m_allow_multi) {
		Logger::info("SingleInstanceManager: --multi flag enabled, skipping single instance enforcement.");
		m_is_primary = true;
		return true;
	}

	QString mutex_name = get_session_mutex_name();
	m_mutex = CreateMutexW(nullptr, FALSE, mutex_name.toStdWString().c_str());
	DWORD err = GetLastError();

	if (m_mutex && err == ERROR_ALREADY_EXISTS) {
		Logger::info("SingleInstanceManager: Another instance already holds session mutex.");
		m_is_primary = false;
		return false;
	}

	m_is_primary = true;

	// Set up local server for IPC activation
	QString server_name = get_session_server_name();
	QLocalServer::removeServer(server_name);

	m_server = new QLocalServer(this);
	connect(m_server, &QLocalServer::newConnection, this, &SingleInstanceManager::on_new_connection);

	if (m_server->listen(server_name)) {
		Logger::info("SingleInstanceManager: Listening for IPC activations on: " + server_name.toStdString());
	} else {
		Logger::warning("SingleInstanceManager: Failed to listen on local server: " + m_server->errorString().toStdString());
	}

	return true;
}

bool SingleInstanceManager::try_activate_existing_instance()
{
	QString server_name = get_session_server_name();
	QLocalSocket socket;
	socket.connectToServer(server_name);

	bool ipc_connected = socket.waitForConnected(800);
	if (ipc_connected) {
		socket.write("ACTIVATE\n");
		socket.flush();
		socket.waitForBytesWritten(500);

		if (socket.waitForReadyRead(500)) {
			QByteArray resp = socket.readAll();
			Logger::info("SingleInstanceManager: Existing instance replied: " + resp.trimmed().toStdString());
		}

		socket.disconnectFromServer();
		Logger::info("SingleInstanceManager: Successfully signaled existing instance via IPC.");
		return true;
	}

	// Backup: Send Win32 broadcast message to top-level windows of current desktop
	UINT msg = get_activate_window_message();
	if (msg != 0) {
		PostMessageW(HWND_BROADCAST, msg, 0, 0);
		Logger::info("SingleInstanceManager: Broadcasted Win32 WM_PLAYTAPE_ACTIVATE to existing instance.");
		return true;
	}

	return false;
}

void SingleInstanceManager::on_new_connection()
{
	while (m_server && m_server->hasPendingConnections()) {
		QLocalSocket *client = m_server->nextPendingConnection();
		if (!client) {
			continue;
		}

		auto process_data = [this, client]() {
			QByteArray data = client->readAll();
			if (data.contains("ACTIVATE")) {
				Logger::info("SingleInstanceManager: Received ACTIVATE command from another instance.");
				emit activation_requested();
				client->write("OK\n");
				client->flush();
			} else if (data.contains("QUIT")) {
				Logger::info("SingleInstanceManager: Received QUIT command from IPC. Requesting clean shutdown.");
				emit quit_requested();
				client->write("OK\n");
				client->flush();
			}
		};

		connect(client, &QLocalSocket::readyRead, process_data);
		connect(client, &QLocalSocket::disconnected, [client, process_data]() {
			if (client->bytesAvailable() > 0) {
				process_data();
			}
			client->deleteLater();
		});

		if (client->bytesAvailable() > 0) {
			process_data();
		}
	}
}

void SingleInstanceManager::shutdown()
{
	if (m_server) {
		m_server->close();
		m_server->deleteLater();
		m_server = nullptr;
		QLocalServer::removeServer(get_session_server_name());
	}

	if (m_mutex) {
		CloseHandle(m_mutex);
		m_mutex = nullptr;
	}

	m_is_primary = false;
}

} // namespace playtape::platform
