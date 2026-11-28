#include "cs2_gsi_provider.hpp"
#include "core_text.hpp"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QHostAddress>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QRandomGenerator>
#include <QTimer>
#include <chrono>

namespace playtape::core {

CS2GameEventProvider::CS2GameEventProvider(int port, const std::string &auth_token, QObject *parent)
	: QObject(parent), port_(port), auth_token_(auth_token)
{
}

CS2GameEventProvider::~CS2GameEventProvider()
{
	stop();
}

bool CS2GameEventProvider::start()
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (is_running_) return true;

	server_ = new QTcpServer(this);
	connect(server_, &QTcpServer::newConnection, this, &CS2GameEventProvider::handle_new_connection);

	if (!server_->listen(QHostAddress::LocalHost, static_cast<quint16>(port_))) {
		delete server_;
		server_ = nullptr;
		is_running_ = false;
		return false;
	}

	is_running_ = true;
	is_connected_ = false;
	return true;
}

void CS2GameEventProvider::stop()
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (server_) {
		server_->close();
		server_->deleteLater();
		server_ = nullptr;
	}
	is_running_ = false;
	is_connected_ = false;
	current_round_num_ = -1;
	prev_round_kills_ = 0;
	prev_mvps_ = 0;
}

void CS2GameEventProvider::set_event_callback(GameEventListener listener)
{
	std::lock_guard<std::mutex> lock(mutex_);
	listener_ = std::move(listener);
}

std::string CS2GameEventProvider::status_message() const
{
	if (!is_running_) {
		return core_text("PlayTape.Smart.Off", "Wyłączone");
	}

	int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();

	if (is_connected_ && (now_ms - last_payload_timestamp_ms_ < 10000)) {
		return core_text("PlayTape.Smart.Cs2Connected", "Połączono z CS2 GSI • Oczekiwanie na zdarzenia");
	}

	return core_text_arg("PlayTape.Smart.Cs2Listening", "Nasłuchuję na porcie %1 • Oczekiwanie na CS2", std::to_string(port_));
}

void CS2GameEventProvider::handle_new_connection()
{
	if (!server_) return;

	while (server_->hasPendingConnections()) {
		QTcpSocket *socket = server_->nextPendingConnection();
		if (!socket) continue;

		QHostAddress peer = socket->peerAddress();
		if (peer != QHostAddress::LocalHost &&
		    peer.toString() != "127.0.0.1" &&
		    peer.toString() != "::1") {
			socket->disconnectFromHost();
			socket->deleteLater();
			continue;
		}

		connect(socket, &QTcpSocket::readyRead, this, &CS2GameEventProvider::handle_socket_ready_read);
		// SC-02: drop connections that never complete a request
		QTimer::singleShot(kSocketTimeoutMs, socket, [this, socket]() {
			if (pending_requests_.contains(socket)) {
				pending_requests_.remove(socket);
				socket->abort();
			}
		});
		connect(socket, &QTcpSocket::disconnected, this, &CS2GameEventProvider::handle_socket_disconnected);
	}
}

void CS2GameEventProvider::handle_socket_ready_read()
{
	auto *socket = qobject_cast<QTcpSocket *>(sender());
	if (!socket) return;

	QByteArray &buffer = pending_requests_[socket];
	buffer.append(socket->readAll());

	QByteArray body;
	switch (try_extract_http_body(buffer, body)) {
	case HttpAssembleResult::Incomplete:
		return; // wait for more data (socket timeout guards against stalls)
	case HttpAssembleResult::TooLarge:
		pending_requests_.remove(socket);
		send_http_response(socket, 413, "Payload Too Large");
		return;
	case HttpAssembleResult::BadRequest:
		pending_requests_.remove(socket);
		send_http_response(socket, 400, "Bad Request");
		return;
	case HttpAssembleResult::Complete:
		pending_requests_.remove(socket);
		handle_http_body(socket, body);
		return;
	}
}

void CS2GameEventProvider::handle_socket_disconnected()
{
	auto *socket = qobject_cast<QTcpSocket *>(sender());
	if (socket) {
		pending_requests_.remove(socket);
		socket->deleteLater();
	}
}

CS2GameEventProvider::HttpAssembleResult CS2GameEventProvider::try_extract_http_body(QByteArray &buffer,
										      QByteArray &body_out,
										      int max_bytes)
{
	if (buffer.size() > max_bytes) {
		return HttpAssembleResult::TooLarge;
	}

	int header_end = buffer.indexOf("\r\n\r\n");
	int sep_len = 4;
	if (header_end == -1) {
		header_end = buffer.indexOf("\n\n");
		sep_len = 2;
	}
	if (header_end == -1) {
		return HttpAssembleResult::Incomplete;
	}

	// Content-Length (case-insensitive); without it the body is whatever followed the headers.
	const QByteArray headers = buffer.left(header_end);
	qint64 content_length = -1;
	for (const QByteArray &line : headers.split('\n')) {
		const QByteArray trimmed = line.trimmed();
		if (trimmed.toLower().startsWith("content-length:")) {
			bool ok = false;
			content_length = trimmed.mid(15).trimmed().toLongLong(&ok);
			if (!ok || content_length < 0) {
				return HttpAssembleResult::BadRequest;
			}
		}
	}

	const int body_start = header_end + sep_len;
	if (content_length < 0) {
		body_out = buffer.mid(body_start);
		buffer.clear();
		return HttpAssembleResult::Complete;
	}
	if (content_length > max_bytes) {
		return HttpAssembleResult::TooLarge;
	}
	if (buffer.size() - body_start < content_length) {
		return HttpAssembleResult::Incomplete;
	}
	body_out = buffer.mid(body_start, static_cast<int>(content_length));
	buffer.remove(0, body_start + static_cast<int>(content_length));
	return HttpAssembleResult::Complete;
}

void CS2GameEventProvider::handle_http_body(QTcpSocket *socket, const QByteArray &body)
{
	if (body.isEmpty()) {
		send_http_response(socket, 200, "OK");
		return;
	}

	QJsonParseError err;
	QJsonDocument doc = QJsonDocument::fromJson(body, &err);
	if (err.error == QJsonParseError::NoError && doc.isObject()) {
		QJsonObject root = doc.object();
		process_json_payload(root);
		send_http_response(socket, 200, "OK");
	} else {
		send_http_response(socket, 400, "Bad Request");
	}
}

void CS2GameEventProvider::send_http_response(QTcpSocket *socket, int status_code, const QString &body)
{
	if (!socket || socket->state() != QAbstractSocket::ConnectedState) return;

	QString resp = QString("HTTP/1.1 %1 %2\r\n"
	                       "Content-Type: text/plain\r\n"
	                       "Content-Length: %3\r\n"
	                       "Connection: close\r\n\r\n%4")
	                   .arg(status_code)
	                   .arg(status_code == 200 ? "OK" : "Error")
	                   .arg(body.toUtf8().size())
	                   .arg(body);

	socket->write(resp.toUtf8());
	socket->flush();
	socket->disconnectFromHost();
}

bool CS2GameEventProvider::process_json_payload(const QJsonObject &root, int64_t now_ms)
{
	if (now_ms <= 0) {
		now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::system_clock::now().time_since_epoch()).count();
	}

	// SC-01: always authenticate; an unset token rejects everything.
	{
		QJsonObject auth = root["auth"].toObject();
		std::string incoming_token = auth["token"].toString().toStdString();
		if (auth_token_.empty() || incoming_token != auth_token_) {
			return false;
		}
	}

	last_payload_timestamp_ms_ = now_ms;
	is_connected_ = true;

	QJsonObject map_obj = root["map"].toObject();
	QJsonObject round_obj = root["round"].toObject();
	QJsonObject player_obj = root["player"].toObject();
	QJsonObject state_obj = player_obj["state"].toObject();
	QJsonObject match_stats = player_obj["match_stats"].toObject();

	int round_num = map_obj["round"].toInt(-1);
	std::string round_phase = round_obj["phase"].toString().toStdString();
	if (round_phase.empty()) {
		round_phase = map_obj["phase"].toString().toStdString();
	}

	// Detect round change or freezetime reset
	if (round_num != current_round_num_ && round_num >= 0) {
		current_round_num_ = round_num;
		prev_round_kills_ = 0;
	}
	if (round_phase == "freezetime") {
		prev_round_kills_ = 0;
	}
	current_round_phase_ = round_phase;

	// Evaluate player kills in current round
	int round_kills = state_obj["round_kills"].toInt(0);
	int round_killhs = state_obj["round_killhs"].toInt(0);

	if (round_kills > prev_round_kills_) {
		int streak = round_kills;
		last_kill_time_ms_ = now_ms;

		GameEvent ev;
		ev.game_name = "Counter-Strike 2";
		ev.game_id = "steam:730";
		ev.provider_name = "cs2_gsi";
		ev.timestamp_ms = now_ms;
		ev.streak_count = streak;

		if (streak == 1) {
			ev.type = GameEventType::Kill;
			ev.subtype = "SingleKill";
			ev.description = core_text("PlayTape.Smart.Cs2Kill", "CS2: Zabójstwo przeciwnika");
			ev.priority = 4;
		} else if (streak == 2) {
			ev.type = GameEventType::MultiKill;
			ev.subtype = "DoubleKill";
			ev.description = core_text("PlayTape.Smart.Cs2Double", "CS2: Podwójne zabójstwo (Double Kill)");
			ev.priority = 7;
		} else if (streak == 3) {
			ev.type = GameEventType::MultiKill;
			ev.subtype = "TripleKill";
			ev.description = core_text("PlayTape.Smart.Cs2Triple", "CS2: Potrójne zabójstwo (Triple Kill)");
			ev.priority = 8;
		} else if (streak == 4) {
			ev.type = GameEventType::MultiKill;
			ev.subtype = "QuadraKill";
			ev.description = core_text("PlayTape.Smart.Cs2Quadra", "CS2: Poczwórne zabójstwo (Quadra Kill)");
			ev.priority = 9;
		} else { // 5 or more
			ev.type = GameEventType::Ace;
			ev.subtype = "Ace";
			ev.description = "CS2: As rundy (Ace 5K)";
			ev.priority = 10;
		}

		ev.details["round"] = std::to_string(round_num);
		ev.details["round_kills"] = std::to_string(round_kills);
		ev.details["round_killhs"] = std::to_string(round_killhs);

		prev_round_kills_ = round_kills;

		GameEventListener cb;
		{
			std::lock_guard<std::mutex> lock(mutex_);
			cb = listener_;
		}
		if (cb) {
			cb(ev);
		}
	}

	// Detect MVP / Round Win
	int mvps = match_stats["mvps"].toInt(0);
	if (round_phase == "over") {
		if (mvps > prev_mvps_ && prev_mvps_ > 0) {
			GameEvent ev;
			ev.game_name = "Counter-Strike 2";
			ev.game_id = "steam:730";
			ev.provider_name = "cs2_gsi";
			ev.type = GameEventType::RoundEnd;
			ev.subtype = "Win";
			ev.description = "CS2: Gwiazda MVP rundy";
			ev.timestamp_ms = now_ms;
			ev.priority = 6;
			ev.details["round"] = std::to_string(round_num);
			ev.details["mvps"] = std::to_string(mvps);

			GameEventListener cb;
			{
				std::lock_guard<std::mutex> lock(mutex_);
				cb = listener_;
			}
			if (cb) {
				cb(ev);
			}
		}
	}
	prev_mvps_ = mvps;

	return true;
}

std::string CS2GameEventProvider::find_cs2_cfg_dir()
{
	std::vector<std::string> candidate_paths = {
		"C:/Program Files (x86)/Steam/steamapps/common/Counter-Strike Global Offensive/game/csgo/cfg",
		"C:/SteamLibrary/steamapps/common/Counter-Strike Global Offensive/game/csgo/cfg",
		"D:/SteamLibrary/steamapps/common/Counter-Strike Global Offensive/game/csgo/cfg",
		"E:/SteamLibrary/steamapps/common/Counter-Strike Global Offensive/game/csgo/cfg",
		"F:/SteamLibrary/steamapps/common/Counter-Strike Global Offensive/game/csgo/cfg",
		"G:/SteamLibrary/steamapps/common/Counter-Strike Global Offensive/game/csgo/cfg"
	};

	for (const auto &p : candidate_paths) {
		if (QDir(QString::fromStdString(p)).exists()) {
			return p;
		}
	}

	// Try reading Steam installation path from Registry
#if defined(_WIN32)
	QSettings steam_reg("HKEY_CURRENT_USER\\Software\\Valve\\Steam", QSettings::NativeFormat);
	QString steam_path = steam_reg.value("SteamPath").toString();
	if (!steam_path.isEmpty()) {
		QString cs2_cfg = steam_path + "/steamapps/common/Counter-Strike Global Offensive/game/csgo/cfg";
		if (QDir(cs2_cfg).exists()) {
			return cs2_cfg.toStdString();
		}
	}
#endif

	return "";
}

QString CS2GameEventProvider::gsi_config_content(int port, const std::string &auth_token)
{
	return QString(
		"\"PlayTape CS2 Integration\"\n"
		"{\n"
		"    \"uri\" \"http://127.0.0.1:%1/\"\n"
		"    \"timeout\" \"5.0\"\n"
		"    \"buffer\"  \"0.1\"\n"
		"    \"throttle\" \"0.1\"\n"
		"    \"heartbeat\" \"30.0\"\n"
		"    \"auth\"\n"
		"    {\n"
		"        \"token\" \"%2\"\n"
		"    }\n"
		"    \"data\"\n"
		"    {\n"
		"        \"provider\"            \"1\"\n"
		"        \"map\"                 \"1\"\n"
		"        \"round\"               \"1\"\n"
		"        \"player_id\"           \"1\"\n"
		"        \"player_state\"        \"1\"\n"
		"        \"player_weapons\"      \"0\"\n"
		"        \"player_match_stats\"  \"1\"\n"
		"    }\n"
		"}\n"
	).arg(port).arg(QString::fromStdString(auth_token));
}

std::string CS2GameEventProvider::generate_auth_token()
{
	static const char hex[] = "0123456789abcdef";
	std::string token;
	token.reserve(32);
	auto *rng = QRandomGenerator::system();
	for (int i = 0; i < 32; ++i) {
		token.push_back(hex[rng->bounded(16)]);
	}
	return token;
}

bool CS2GameEventProvider::ensure_auth_token(std::string &token)
{
	if (!token.empty()) {
		return false;
	}
	token = generate_auth_token();
	return true;
}

bool CS2GameEventProvider::is_gsi_config_current(int port, const std::string &auth_token, const std::string &custom_dir)
{
	std::string cfg_dir = custom_dir.empty() ? find_cs2_cfg_dir() : custom_dir;
	if (cfg_dir.empty() || auth_token.empty()) {
		return false;
	}
	QFile f(QString::fromStdString(cfg_dir) + "/gamestate_integration_playtape.cfg");
	if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
		return false;
	}
	return QString::fromUtf8(f.readAll()) == gsi_config_content(port, auth_token);
}

bool CS2GameEventProvider::install_gsi_config(int port, const std::string &auth_token, const std::string &custom_dir)
{
	if (auth_token.empty()) {
		return false;
	}
	std::string cfg_dir = custom_dir.empty() ? find_cs2_cfg_dir() : custom_dir;
	if (cfg_dir.empty()) {
		return false;
	}

	QDir dir(QString::fromStdString(cfg_dir));
	if (!dir.exists()) {
		dir.mkpath(".");
	}

	QString file_path = QString::fromStdString(cfg_dir) + "/gamestate_integration_playtape.cfg";
	QFile f(file_path);
	if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
		return false;
	}

	QString content = gsi_config_content(port, auth_token);

	f.write(content.toUtf8());
	f.close();
	return true;
}

bool CS2GameEventProvider::uninstall_gsi_config(const std::string &custom_dir)
{
	std::string cfg_dir = custom_dir.empty() ? find_cs2_cfg_dir() : custom_dir;
	if (cfg_dir.empty()) return false;

	QString file_path = QString::fromStdString(cfg_dir) + "/gamestate_integration_playtape.cfg";
	if (QFile::exists(file_path)) {
		return QFile::remove(file_path);
	}
	return true;
}

bool CS2GameEventProvider::is_gsi_config_installed(const std::string &custom_dir)
{
	std::string cfg_dir = custom_dir.empty() ? find_cs2_cfg_dir() : custom_dir;
	if (cfg_dir.empty()) return false;
	QString file_path = QString::fromStdString(cfg_dir) + "/gamestate_integration_playtape.cfg";
	return QFile::exists(file_path);
}

} // namespace playtape::core
