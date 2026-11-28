#include "release_check.hpp"

#include "config.hpp"
#include "logger.hpp"
#include "playtape_version.hpp"
#include "update_manager.hpp"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

#include <cctype>

namespace playtape::core {

std::string normalize_release_tag(const std::string &tag)
{
	size_t begin = 0;
	size_t end = tag.size();
	while (begin < end && std::isspace(static_cast<unsigned char>(tag[begin]))) {
		++begin;
	}
	while (end > begin && std::isspace(static_cast<unsigned char>(tag[end - 1]))) {
		--end;
	}
	std::string out = tag.substr(begin, end - begin);
	if (!out.empty() && (out[0] == 'v' || out[0] == 'V')) {
		out.erase(0, 1);
	}
	return out;
}

bool parse_github_release(const QByteArray &json, ReleaseInfo &out, std::string &error)
{
	QJsonParseError parse_error{};
	const QJsonDocument doc = QJsonDocument::fromJson(json, &parse_error);
	if (parse_error.error != QJsonParseError::NoError || !doc.isObject()) {
		error = "invalid JSON";
		return false;
	}
	const QJsonObject obj = doc.object();
	if (obj.value("draft").toBool() || obj.value("prerelease").toBool()) {
		error = "draft or pre-release";
		return false;
	}
	const std::string version = normalize_release_tag(obj.value("tag_name").toString().toStdString());
	const QString url = obj.value("html_url").toString();
	if (version.empty() || !url.startsWith("https://github.com/")) {
		error = "missing tag_name or html_url";
		return false;
	}
	out.version = version;
	out.url = url.toStdString();
	out.name = obj.value("name").toString().toStdString();
	out.published_at = obj.value("published_at").toString().toStdString();
	return true;
}

ReleaseChecker &ReleaseChecker::instance()
{
	static ReleaseChecker s_instance;
	return s_instance;
}

bool ReleaseChecker::should_check_on_start() const
{
	const auto &cfg = Config::instance().data();
	if (!cfg.update_check_on_start) {
		return false;
	}
	const int64_t now = QDateTime::currentSecsSinceEpoch();
	return now - cfg.last_update_check_unix >= 24 * 3600;
}

void ReleaseChecker::check_now()
{
	if (running_) {
		return;
	}
	running_ = true;
	if (!network_) {
		network_ = new QNetworkAccessManager(this);
	}

	QNetworkRequest request{QUrl(QString::fromUtf8(kReleasesApiUrl))};
	// Generic client name only: no user, machine or account data is sent.
	request.setHeader(QNetworkRequest::UserAgentHeader, QString("PlayTape-UpdateCheck/%1").arg(playtape::version()));
	request.setRawHeader("Accept", "application/vnd.github+json");
	request.setTransferTimeout(10000);

	Logger::info("ReleaseChecker: checking GitHub Releases for a newer PlayTape version (REL-04).");
	QNetworkReply *reply = network_->get(request);
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		reply->deleteLater();
		running_ = false;
		Config::instance().update([](ConfigData &d) { d.last_update_check_unix = QDateTime::currentSecsSinceEpoch(); });

		if (reply->error() != QNetworkReply::NoError) {
			const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
			Logger::warning("ReleaseChecker: request failed (HTTP " + std::to_string(http) + "): " +
					reply->errorString().toStdString());
			emit finished(static_cast<int>(ReleaseCheckResult::Failed), QString(), QString(),
				      http == 404 ? QStringLiteral("no-public-release") : reply->errorString());
			return;
		}

		ReleaseInfo info;
		std::string error;
		if (!parse_github_release(reply->readAll(), info, error)) {
			Logger::warning("ReleaseChecker: unexpected response: " + error);
			emit finished(static_cast<int>(ReleaseCheckResult::Failed), QString(), QString(),
				      QString::fromStdString(error));
			return;
		}

		const bool newer = PlayTapeUpdateManager::is_newer_version(info.version, 0, playtape::version(),
									      playtape::build_number());
		emit finished(static_cast<int>(newer ? ReleaseCheckResult::NewerAvailable : ReleaseCheckResult::UpToDate),
			      QString::fromStdString(info.version), QString::fromStdString(info.url), QString());
	});
}

} // namespace playtape::core
