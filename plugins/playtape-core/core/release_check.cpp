#include "release_check.hpp"

#include "config.hpp"
#include "logger.hpp"
#include "playtape_version.hpp"
#include "playtape/logic/version_compare.hpp"

#include <QDateTime>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

#include <string_view>

namespace playtape::core {

bool parse_github_release(const QByteArray &json, ReleaseInfo &out, std::string &error)
{
	return logic::parse_release_json(std::string_view(json.constData(), static_cast<size_t>(json.size())), out,
					   error);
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

		const bool newer = logic::is_newer_version(info.version, 0, playtape::version(),
									      playtape::build_number());
		emit finished(static_cast<int>(newer ? ReleaseCheckResult::NewerAvailable : ReleaseCheckResult::UpToDate),
			      QString::fromStdString(info.version), QString::fromStdString(info.url), QString());
	});
}

} // namespace playtape::core
