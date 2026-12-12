#pragma once

#include "game_event.hpp"
#include <QObject>
#include <QTimer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSslError>
#include <QByteArray>
#include <mutex>
#include <atomic>

namespace playtape::core {

class LoLGameEventProvider : public QObject, public IGameEventProvider {
	Q_OBJECT

public:
	explicit LoLGameEventProvider(int poll_interval_ms = 1000, QObject *parent = nullptr);
	~LoLGameEventProvider() override;

	// IGameEventProvider implementation
	std::string provider_name() const override { return "lol_live_client"; }
	std::string target_game_name() const override { return "League of Legends"; }
	bool is_running() const override { return is_running_; }
	bool is_connected() const override { return is_connected_; }
	std::string status_message() const override;

	bool start() override;
	void stop() override;
	void set_event_callback(GameEventListener listener) override;

	int poll_interval_ms() const { return poll_interval_ms_; }

	std::string active_player_name() const { return active_player_name_; }
	void set_active_player_name(const std::string &name) { active_player_name_ = name; }

	// Manual JSON parser for unit testing and API data
	bool process_json_payload(const QJsonObject &root, int64_t now_ms = 0);

private slots:
	void poll_api();

private:
	QNetworkReply *get_local(const char *resource);
	void poll_events();
	void poll_active_player();
	void read_events(QNetworkReply *reply);
	void read_active_player(QNetworkReply *reply);
	void process_event(const QJsonObject &event, int64_t now_ms);
	void emit_event(const GameEvent &event);

	int poll_interval_ms_ = 1000;
	std::atomic<bool> is_running_{false};
	std::atomic<bool> is_connected_{false};
	int64_t last_success_timestamp_ms_ = 0;

	QTimer *poll_timer_ = nullptr;
	QNetworkAccessManager *network_manager_ = nullptr;
	GameEventListener listener_;
	mutable std::mutex mutex_;

	int last_processed_event_id_ = -1;
	std::string active_player_name_;
};

} // namespace playtape::core
