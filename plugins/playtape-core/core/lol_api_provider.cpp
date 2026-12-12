#include "lol_api_provider.hpp"
#include "core_text.hpp"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkRequest>
#include <QUrl>
#include <QSslConfiguration>
#include <chrono>
#include <optional>

namespace playtape::core {

namespace {

constexpr const char *kApiBase = "https://127.0.0.1:2999/liveclientdata/";

int64_t system_now_ms()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
		.count();
}

// The API answers with a JSON string: "name".
QString unquoted(const QString &text)
{
	const bool quoted = text.length() >= 2 && text.startsWith('"') && text.endsWith('"');
	return quoted ? text.mid(1, text.length() - 2) : text;
}

struct Highlight {
	GameEventType type;
	const char *subtype;
	std::string description;
	int priority;
	int streak = 0;
};

Highlight multikill(int streak)
{
	const auto type = GameEventType::MultiKill;
	switch (streak) {
	case 2:
		return {type, "DoubleKill", core_text("PlayTape.Smart.LolDouble", "LoL: Podwójne zabójstwo (Double Kill)"),
			7, streak};
	case 3:
		return {type, "TripleKill", core_text("PlayTape.Smart.LolTriple", "LoL: Potrójne zabójstwo (Triple Kill)"),
			8, streak};
	case 4:
		return {type, "QuadraKill",
			core_text("PlayTape.Smart.LolQuadra", "LoL: Poczwórne zabójstwo (Quadra Kill)"), 9, streak};
	default:
		return {type, "PentaKill", "LoL: Pentakill!", 10, streak};
	}
}

// Kills count only for the local player; every event counts while the name is still unknown.
std::optional<Highlight> player_highlight(const QString &name, const QJsonObject &event)
{
	if (name == "ChampionKill") {
		return Highlight{GameEventType::Kill, "ChampionKill",
				 core_text("PlayTape.Smart.LolKill", "LoL: Zabójstwo wrogiego bohatera"), 4, 1};
	}
	if (name == "Multikill") {
		return multikill(event["KillStreak"].toInt(2));
	}
	return std::nullopt;
}

Highlight baron_highlight(const QJsonObject &event)
{
	const bool stolen = event["Stolen"].toString().toLower() == "true";
	return {GameEventType::Objective, "Baron",
		stolen ? core_text("PlayTape.Smart.LolBaronSteal", "LoL: Kradzież Barona Nashora (Steal!)")
		       : core_text("PlayTape.Smart.LolBaron", "LoL: Zabójstwo Barona Nashora"),
		9};
}

std::optional<Highlight> team_highlight(const QString &name, const QJsonObject &event)
{
	if (name == "BaronKill") {
		return baron_highlight(event);
	}
	if (name == "DragonKill") {
		const QString dragon = event["DragonType"].toString();
		return Highlight{GameEventType::Objective, "Dragon",
				 core_text_arg("PlayTape.Smart.LolDragon", "LoL: Zdobycie Smoka (%1)",
					       dragon.isEmpty() ? std::string("Dragon") : dragon.toStdString()),
				 8};
	}
	if (name == "HeraldKill") {
		return Highlight{GameEventType::Objective, "Herald",
				 core_text("PlayTape.Smart.LolHerald", "LoL: Zabójstwo Herolda"), 7};
	}
	if (name == "Ace") {
		return Highlight{GameEventType::Ace, "Ace",
				 core_text("PlayTape.Smart.LolAce", "LoL: As drużynowy (Ace)"), 9};
	}
	return std::nullopt;
}

GameEvent to_game_event(const Highlight &highlight, const QJsonObject &event, int64_t now_ms)
{
	GameEvent result;
	result.game_name = "League of Legends";
	result.game_id = "lol";
	result.provider_name = "lol_live_client";
	result.timestamp_ms = now_ms;
	result.type = highlight.type;
	result.subtype = highlight.subtype;
	result.description = highlight.description;
	result.priority = highlight.priority;
	if (highlight.streak > 0) {
		result.streak_count = highlight.streak;
	}
	result.details["event_id"] = std::to_string(event["EventID"].toInt(-1));
	result.details["event_name"] = event["EventName"].toString().toStdString();
	result.details["killer"] = event["KillerName"].toString().toStdString();
	return result;
}

} // namespace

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

std::string LoLGameEventProvider::status_message() const
{
	if (!is_running_) {
		return core_text("PlayTape.Smart.Off", "Wyłączone");
	}

	if (is_connected_ && (system_now_ms() - last_success_timestamp_ms_ < 5000)) {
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

// A local request to the game client, which uses its own self-signed certificate.
QNetworkReply *LoLGameEventProvider::get_local(const char *resource)
{
	QNetworkRequest request(QUrl(QString(kApiBase) + resource));
	request.setTransferTimeout(800);
	QNetworkReply *reply = network_manager_->get(request);
	connect(reply, &QNetworkReply::sslErrors, reply, [reply](const QList<QSslError> &) { reply->ignoreSslErrors(); });
	return reply;
}

void LoLGameEventProvider::poll_active_player()
{
	QNetworkReply *reply = get_local("activeplayername");
	connect(reply, &QNetworkReply::finished, this, [this, reply]() { read_active_player(reply); });
}

void LoLGameEventProvider::read_active_player(QNetworkReply *reply)
{
	reply->deleteLater();
	if (reply->error() != QNetworkReply::NoError) {
		return;
	}
	const QString name = unquoted(QString::fromUtf8(reply->readAll()).trimmed());
	if (!name.isEmpty()) {
		std::lock_guard<std::mutex> lock(mutex_);
		active_player_name_ = name.toStdString();
	}
}

void LoLGameEventProvider::poll_events()
{
	QNetworkReply *reply = get_local("eventdata");
	connect(reply, &QNetworkReply::finished, this, [this, reply]() { read_events(reply); });
}

void LoLGameEventProvider::read_events(QNetworkReply *reply)
{
	reply->deleteLater();
	// A reply arriving after stop() would replay the whole match: stop() forgot the last event.
	if (!is_running_) {
		return;
	}
	if (reply->error() != QNetworkReply::NoError) {
		is_connected_ = false;
		return;
	}
	QJsonParseError error;
	const QJsonDocument document = QJsonDocument::fromJson(reply->readAll(), &error);
	if (error.error != QJsonParseError::NoError || !document.isObject()) {
		return;
	}
	last_success_timestamp_ms_ = system_now_ms();
	is_connected_ = true;
	process_json_payload(document.object(), last_success_timestamp_ms_);
}

bool LoLGameEventProvider::process_json_payload(const QJsonObject &root, int64_t now_ms)
{
	if (now_ms <= 0) {
		now_ms = system_now_ms();
	}
	const QJsonArray events = root["Events"].toArray();
	for (const auto &value : events) {
		process_event(value.toObject(), now_ms);
	}
	return true;
}

void LoLGameEventProvider::process_event(const QJsonObject &event, int64_t now_ms)
{
	const int event_id = event["EventID"].toInt(-1);
	if (event_id <= last_processed_event_id_) {
		return;
	}
	last_processed_event_id_ = event_id;

	const QString name = event["EventName"].toString();
	std::optional<Highlight> highlight = player_highlight(name, event);
	const bool by_other_player = !active_player_name_.empty() &&
				     event["KillerName"].toString().toStdString() != active_player_name_;
	if (highlight && by_other_player) {
		return;
	}
	if (!highlight) {
		highlight = team_highlight(name, event);
	}
	if (highlight) {
		emit_event(to_game_event(*highlight, event, now_ms));
	}
}

void LoLGameEventProvider::emit_event(const GameEvent &event)
{
	GameEventListener callback;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		callback = listener_;
	}
	if (callback) {
		callback(event);
	}
}

} // namespace playtape::core
