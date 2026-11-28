#include "lol_api_provider.hpp"
#include "core_text.hpp"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkRequest>
#include <QUrl>
#include <QSslConfiguration>
#include <chrono>

namespace playtape::core {

LoLGameEventProvider::LoLGameEventProvider(int poll_interval_ms, QObject *parent)
	: QObject(parent), poll_interval_ms_(poll_interval_ms)
{
}

LoLGameEventProvider::~LoLGameEventProvider()
{
	stop();
}

bool LoLGameEventProvider::start()
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (is_running_) return true;

	if (!network_manager_) {
		network_manager_ = new QNetworkAccessManager(this);
	}

	if (!poll_timer_) {
		poll_timer_ = new QTimer(this);
		connect(poll_timer_, &QTimer::timeout, this, &LoLGameEventProvider::poll_api);
	}

	poll_timer_->start(poll_interval_ms_);
	is_running_ = true;
	is_connected_ = false;
	last_processed_event_id_ = -1;
	return true;
}

void LoLGameEventProvider::stop()
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (poll_timer_) {
		poll_timer_->stop();
	}
	is_running_ = false;
	is_connected_ = false;
	last_processed_event_id_ = -1;
}

void LoLGameEventProvider::set_event_callback(GameEventListener listener)
{
	std::lock_guard<std::mutex> lock(mutex_);
	listener_ = std::move(listener);
}

void LoLGameEventProvider::set_poll_interval_ms(int ms)
{
	poll_interval_ms_ = ms;
	if (poll_timer_ && poll_timer_->isActive()) {
		poll_timer_->setInterval(poll_interval_ms_);
	}
}

void LoLGameEventProvider::reset_state()
{
	std::lock_guard<std::mutex> lock(mutex_);
	last_processed_event_id_ = -1;
	active_player_name_.clear();
}

std::string LoLGameEventProvider::status_message() const
{
	if (!is_running_) {
		return core_text("PlayTape.Smart.Off", "Wyłączone");
	}

	int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();

	if (is_connected_ && (now_ms - last_success_timestamp_ms_ < 5000)) {
		std::string msg = core_text("PlayTape.Smart.LolConnected", "Połączono z Riot Live Client API");
		if (!active_player_name_.empty()) {
			msg += " (" + active_player_name_ + ")";
		}
		msg += " • Oczekiwanie na zdarzenia";
		return msg;
	}

	return "Oczekiwanie na mecz League of Legends (port 2999)";
}

void LoLGameEventProvider::poll_api()
{
	if (!is_running_ || !network_manager_) return;

	if (active_player_name_.empty()) {
		poll_active_player();
	}
	poll_events();
}

void LoLGameEventProvider::poll_active_player()
{
	QUrl url("https://127.0.0.1:2999/liveclientdata/activeplayername");
	QNetworkRequest req(url);
	req.setTransferTimeout(800);

	QNetworkReply *reply = network_manager_->get(req);
	connect(reply, &QNetworkReply::sslErrors, [reply](const QList<QSslError> &) {
		reply->ignoreSslErrors();
	});

	connect(reply, &QNetworkReply::finished, [this, reply]() {
		reply->deleteLater();
		if (reply->error() == QNetworkReply::NoError) {
			QByteArray data = reply->readAll();
			QString raw = QString::fromUtf8(data).trimmed();
			if (raw.startsWith("\"") && raw.endsWith("\"") && raw.length() >= 2) {
				raw = raw.mid(1, raw.length() - 2);
			}
			if (!raw.isEmpty()) {
				std::lock_guard<std::mutex> lock(mutex_);
				active_player_name_ = raw.toStdString();
			}
		}
	});
}

void LoLGameEventProvider::poll_events()
{
	QUrl url("https://127.0.0.1:2999/liveclientdata/eventdata");
	QNetworkRequest req(url);
	req.setTransferTimeout(800);

	QNetworkReply *reply = network_manager_->get(req);
	connect(reply, &QNetworkReply::sslErrors, [reply](const QList<QSslError> &) {
		reply->ignoreSslErrors();
	});

	connect(reply, &QNetworkReply::finished, [this, reply]() {
		reply->deleteLater();
		if (reply->error() == QNetworkReply::NoError) {
			QByteArray data = reply->readAll();
			QJsonParseError err;
			QJsonDocument doc = QJsonDocument::fromJson(data, &err);
			if (err.error == QJsonParseError::NoError && doc.isObject()) {
				int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
					std::chrono::system_clock::now().time_since_epoch()).count();
				last_success_timestamp_ms_ = now_ms;
				is_connected_ = true;
				process_json_payload(doc.object(), now_ms);
			}
		} else {
			is_connected_ = false;
		}
	});
}

bool LoLGameEventProvider::process_json_payload(const QJsonObject &root, int64_t now_ms)
{
	if (now_ms <= 0) {
		now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::system_clock::now().time_since_epoch()).count();
	}

	QJsonArray events = root["Events"].toArray();
	if (events.isEmpty()) return true;

	for (const auto &val : events) {
		QJsonObject ev = val.toObject();
		int event_id = ev["EventID"].toInt(-1);
		if (event_id <= last_processed_event_id_) {
			continue;
		}
		last_processed_event_id_ = event_id;

		QString event_name = ev["EventName"].toString();
		QString killer = ev["KillerName"].toString();

		bool is_local = true;
		if (!active_player_name_.empty()) {
			is_local = (killer.toStdString() == active_player_name_);
		}

		GameEvent gev;
		gev.game_name = "League of Legends";
		gev.game_id = "lol";
		gev.provider_name = "lol_live_client";
		gev.timestamp_ms = now_ms;
		gev.details["event_id"] = std::to_string(event_id);
		gev.details["event_name"] = event_name.toStdString();
		gev.details["killer"] = killer.toStdString();

		bool should_emit = false;

		if (event_name == "ChampionKill") {
			if (is_local) {
				gev.type = GameEventType::Kill;
				gev.subtype = "ChampionKill";
				gev.description = core_text("PlayTape.Smart.LolKill", "LoL: Zabójstwo wrogiego bohatera");
				gev.priority = 4;
				gev.streak_count = 1;
				should_emit = true;
			}
		} else if (event_name == "Multikill") {
			if (is_local) {
				int streak = ev["KillStreak"].toInt(2);
				gev.type = GameEventType::MultiKill;
				gev.streak_count = streak;
				if (streak == 2) {
					gev.subtype = "DoubleKill";
					gev.description = core_text("PlayTape.Smart.LolDouble", "LoL: Podwójne zabójstwo (Double Kill)");
					gev.priority = 7;
				} else if (streak == 3) {
					gev.subtype = "TripleKill";
					gev.description = core_text("PlayTape.Smart.LolTriple", "LoL: Potrójne zabójstwo (Triple Kill)");
					gev.priority = 8;
				} else if (streak == 4) {
					gev.subtype = "QuadraKill";
					gev.description = core_text("PlayTape.Smart.LolQuadra", "LoL: Poczwórne zabójstwo (Quadra Kill)");
					gev.priority = 9;
				} else {
					gev.subtype = "PentaKill";
					gev.description = "LoL: Pentakill!";
					gev.priority = 10;
				}
				should_emit = true;
			}
		} else if (event_name == "BaronKill") {
			gev.type = GameEventType::Objective;
			gev.subtype = "Baron";
			gev.priority = 9;
			bool stolen = ev["Stolen"].toString().toLower() == "true";
			gev.description = stolen ? core_text("PlayTape.Smart.LolBaronSteal", "LoL: Kradzież Barona Nashora (Steal!)") : core_text("PlayTape.Smart.LolBaron", "LoL: Zabójstwo Barona Nashora");
			should_emit = true;
		} else if (event_name == "DragonKill") {
			gev.type = GameEventType::Objective;
			gev.subtype = "Dragon";
			gev.priority = 8;
			QString d_type = ev["DragonType"].toString();
			gev.description = core_text_arg("PlayTape.Smart.LolDragon", "LoL: Zdobycie Smoka (%1)", d_type.isEmpty() ? std::string("Dragon") : d_type.toStdString());
			should_emit = true;
		} else if (event_name == "HeraldKill") {
			gev.type = GameEventType::Objective;
			gev.subtype = "Herald";
			gev.priority = 7;
			gev.description = core_text("PlayTape.Smart.LolHerald", "LoL: Zabójstwo Herolda");
			should_emit = true;
		} else if (event_name == "Ace") {
			gev.type = GameEventType::Ace;
			gev.subtype = "Ace";
			gev.priority = 9;
			gev.description = core_text("PlayTape.Smart.LolAce", "LoL: As drużynowy (Ace)");
			should_emit = true;
		}

		if (should_emit) {
			GameEventListener cb;
			{
				std::lock_guard<std::mutex> lock(mutex_);
				cb = listener_;
			}
			if (cb) {
				cb(gev);
			}
		}
	}

	return true;
}

} // namespace playtape::core
