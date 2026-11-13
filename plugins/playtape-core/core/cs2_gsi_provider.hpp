#pragma once

#include "game_event.hpp"
#include <QTcpServer>
#include <QTcpSocket>
#include <QByteArray>
#include <QString>
#include <mutex>
#include <atomic>

namespace playtape::core {

class CS2GameEventProvider : public QObject, public IGameEventProvider {
	Q_OBJECT

public:
	explicit CS2GameEventProvider(int port = 31337, const std::string &auth_token = "PLAYTAPE_LOCAL_SECURE_TOKEN", QObject *parent = nullptr);
	~CS2GameEventProvider() override;

	// IGameEventProvider implementation
	std::string provider_name() const override { return "cs2_gsi"; }
	std::string target_game_name() const override { return "Counter-Strike 2"; }
	bool is_running() const override { return is_running_; }
	bool is_connected() const override { return is_connected_; }
	std::string status_message() const override;

	bool start() override;
	void stop() override;
	void set_event_callback(GameEventListener listener) override;

	int port() const { return port_; }
	void set_port(int p) { port_ = p; }
	std::string auth_token() const { return auth_token_; }
	void set_auth_token(const std::string &tok) { auth_token_ = tok; }

	// Manual JSON parser for unit testing and network payloads
	bool process_json_payload(const QJsonObject &root, int64_t now_ms = 0);

	// CS2 Config management
	static std::string find_cs2_cfg_dir();
	static bool install_gsi_config(int port = 31337, const std::string &auth_token = "PLAYTAPE_LOCAL_SECURE_TOKEN", const std::string &custom_dir = "");
	static bool uninstall_gsi_config(const std::string &custom_dir = "");
	static bool is_gsi_config_installed(const std::string &custom_dir = "");

private slots:
	void handle_new_connection();
	void handle_socket_ready_read();
	void handle_socket_disconnected();

private:
	void parse_http_request(QTcpSocket *socket, const QByteArray &data);
	void send_http_response(QTcpSocket *socket, int status_code, const QString &body);

	int port_ = 31337;
	std::string auth_token_ = "PLAYTAPE_LOCAL_SECURE_TOKEN";
	std::atomic<bool> is_running_{false};
	std::atomic<bool> is_connected_{false};
	int64_t last_payload_timestamp_ms_ = 0;

	QTcpServer *server_ = nullptr;
	GameEventListener listener_;
	mutable std::mutex mutex_;

	// Tracking game state
	int current_round_num_ = -1;
	std::string current_round_phase_;
	int prev_round_kills_ = 0;
	int prev_mvps_ = 0;
	int64_t last_kill_time_ms_ = 0;
};

} // namespace playtape::core
