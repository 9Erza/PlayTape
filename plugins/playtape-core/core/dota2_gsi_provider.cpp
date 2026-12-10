#include "dota2_gsi_provider.hpp"

#include "core_text.hpp"
#include "logger.hpp"
#include "playtape/logic/vdf_parser.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStringList>

#include <chrono>

namespace playtape::core {

namespace {

constexpr const char *kCfgName = "gamestate_integration_playtape.cfg";
constexpr int64_t kConnectedWindowMs = 40000; // Dota sends a heartbeat every 30 s

int64_t now_milliseconds()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(
		       std::chrono::system_clock::now().time_since_epoch())
		.count();
}

// Steam library roots: the Steam folder from the registry plus libraryfolders.vdf entries.
QStringList steam_library_roots()
{
	QStringList roots;
#if defined(_WIN32)
	QSettings steam_reg("HKEY_CURRENT_USER\\Software\\Valve\\Steam", QSettings::NativeFormat);
	const QString steam_path = steam_reg.value("SteamPath").toString();
	if (!steam_path.isEmpty()) {
		roots << QDir::cleanPath(steam_path);
	}
#endif
	roots << "C:/Program Files (x86)/Steam";
	for (const QString &root : QStringList(roots)) {
		QFile vdf(root + "/steamapps/libraryfolders.vdf");
		if (!vdf.open(QIODevice::ReadOnly)) {
			continue;
		}
		for (const auto &[key, value] : logic::parse_vdf_key_values(vdf.readAll().toStdString())) {
			if (key == "path" && !value.empty()) {
				// VDF escapes backslashes; values are UTF-8 (L-12).
				QString path = QString::fromStdString(value);
				path.replace("\\\\", "/").replace('\\', '/');
				roots << QDir::cleanPath(path);
			}
		}
	}
	roots.removeDuplicates();
	return roots;
}

QString cfg_dir_or_default(const std::string &custom_dir)
{
	return QString::fromStdString(custom_dir.empty() ? Dota2GameEventProvider::find_dota2_gsi_dir() : custom_dir);
}

} // namespace

Dota2GameEventProvider::Dota2GameEventProvider(const std::string &auth_token) : auth_token_(auth_token) {}

bool Dota2GameEventProvider::is_connected() const
{
	const int64_t last = last_payload_ms_;
	return is_running_ && last > 0 && now_milliseconds() - last < kConnectedWindowMs;
}

std::string Dota2GameEventProvider::status_message() const
{
	if (!is_running_) {
		return core_text("PlayTape.Smart.Off", "Wyłączone");
	}
	if (is_connected()) {
		return core_text("PlayTape.Smart.Dota2Connected", "Połączono z Dota 2 GSI • Oczekiwanie na zdarzenia");
	}
	return core_text_arg("PlayTape.Smart.Dota2Listening", "Nasłuchuję na porcie %1 • Oczekiwanie na Dota 2",
			     std::to_string(port_));
}

bool Dota2GameEventProvider::start()
{
	is_running_ = true;
	return true;
}

void Dota2GameEventProvider::stop()
{
	std::lock_guard<std::mutex> lock(mutex_);
	is_running_ = false;
	last_payload_ms_ = 0;
	tracker_.reset();
}

void Dota2GameEventProvider::set_event_callback(GameEventListener listener)
{
	std::lock_guard<std::mutex> lock(mutex_);
	listener_ = std::move(listener);
}

void Dota2GameEventProvider::set_auth_token(const std::string &token)
{
	std::lock_guard<std::mutex> lock(mutex_);
	auth_token_ = token;
}

GameEvent Dota2GameEventProvider::to_game_event(const logic::Dota2Highlight &highlight, int64_t now_ms)
{
	using Kind = logic::Dota2Highlight::Kind;
	GameEvent ev;
	ev.game_name = "Dota 2";
	ev.game_id = "steam:570";
	ev.provider_name = "dota2_gsi";
	ev.timestamp_ms = now_ms;
	ev.subtype = highlight.subtype;
	ev.streak_count = highlight.kind == Kind::Death ? 1 : highlight.multi_kill;
	ev.details["kills"] = std::to_string(highlight.kills);
	ev.details["deaths"] = std::to_string(highlight.deaths);

	if (highlight.kind == Kind::Death) {
		ev.type = GameEventType::Death;
		ev.priority = 3;
		ev.description = core_text("PlayTape.Smart.Dota2Death", "Dota 2: Śmierć bohatera");
		return ev;
	}
	switch (highlight.multi_kill) {
	case 1:
		ev.type = GameEventType::Kill;
		ev.priority = 4;
		ev.description = core_text("PlayTape.Smart.Dota2Kill", "Dota 2: Zabójstwo bohatera");
		break;
	case 2:
		ev.type = GameEventType::MultiKill;
		ev.priority = 7;
		ev.description = core_text("PlayTape.Smart.Dota2Double", "Dota 2: Podwójne zabójstwo (Double Kill)");
		break;
	case 3:
		ev.type = GameEventType::MultiKill;
		ev.priority = 8;
		ev.description = core_text("PlayTape.Smart.Dota2Triple", "Dota 2: Potrójne zabójstwo (Triple Kill)");
		break;
	case 4:
		ev.type = GameEventType::MultiKill;
		ev.priority = 9;
		ev.description = core_text("PlayTape.Smart.Dota2Ultra", "Dota 2: Poczwórne zabójstwo (Ultra Kill)");
		break;
	default:
		ev.type = GameEventType::MultiKill;
		ev.priority = 10;
		ev.description = core_text("PlayTape.Smart.Dota2Rampage", "Dota 2: Rampage (5 zabójstw)");
		break;
	}
	return ev;
}

bool Dota2GameEventProvider::process_body(std::string_view body, int64_t now_ms)
{
	logic::Dota2GsiPayload payload;
	return logic::parse_dota2_gsi(body, payload) && process_payload(payload, now_ms);
}

bool Dota2GameEventProvider::process_payload(const logic::Dota2GsiPayload &payload, int64_t now_ms)
{
	if (now_ms <= 0) {
		now_ms = now_milliseconds();
	}
	std::vector<logic::Dota2Highlight> highlights;
	GameEventListener cb;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		// SC-01: always authenticate; an unset token rejects everything.
		if (!is_running_ || auth_token_.empty() || payload.auth_token != auth_token_ ||
		    payload.appid != logic::kDota2AppId) {
			return false;
		}
		last_payload_ms_ = now_ms;
		highlights = tracker_.update(payload, now_ms);
		cb = listener_;
	}
	if (cb) {
		for (const auto &highlight : highlights) {
			cb(to_game_event(highlight, now_ms));
		}
	}
	return true;
}

std::string Dota2GameEventProvider::find_dota2_gsi_dir()
{
	for (const QString &root : steam_library_roots()) {
		const QString cfg = root + "/steamapps/common/dota 2 beta/game/dota/cfg";
		if (QDir(cfg).exists()) {
			return (cfg + "/gamestate_integration").toStdString();
		}
	}
	return "";
}

QString Dota2GameEventProvider::gsi_config_content(int port, const std::string &auth_token)
{
	return QString("\"PlayTape Dota 2 Integration\"\n"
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
		       "        \"provider\"  \"1\"\n"
		       "        \"map\"       \"1\"\n"
		       "        \"player\"    \"1\"\n"
		       "    }\n"
		       "}\n")
		.arg(port)
		.arg(QString::fromStdString(auth_token));
}

bool Dota2GameEventProvider::install_gsi_config(int port, const std::string &auth_token, const std::string &custom_dir)
{
	if (auth_token.empty()) {
		return false;
	}
	const QString dir = cfg_dir_or_default(custom_dir);
	if (dir.isEmpty() || !QDir().mkpath(dir)) {
		return false;
	}
	QFile f(dir + "/" + kCfgName);
	if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
		return false;
	}
	f.write(gsi_config_content(port, auth_token).toUtf8());
	Logger::info("SC-08: Dota 2 GSI cfg written to " + (dir + "/" + kCfgName).toStdString());
	return true;
}

bool Dota2GameEventProvider::uninstall_gsi_config(const std::string &custom_dir)
{
	const QString dir = cfg_dir_or_default(custom_dir);
	if (dir.isEmpty()) {
		return false;
	}
	const QString path = dir + "/" + kCfgName;
	return !QFile::exists(path) || QFile::remove(path);
}

bool Dota2GameEventProvider::is_gsi_config_installed(const std::string &custom_dir)
{
	const QString dir = cfg_dir_or_default(custom_dir);
	return !dir.isEmpty() && QFile::exists(dir + "/" + kCfgName);
}

} // namespace playtape::core
