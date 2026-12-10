#pragma once

// REL-04 (DEC-6): update check = notification only. Asks GitHub Releases for the latest
// release, compares versions and offers a link to the release page. Never downloads or
// installs anything. Runs only when the user clicks "Check now" or opted in to a daily check.

#include <QByteArray>
#include <QObject>
#include <QString>

#include <string>

class QNetworkAccessManager;

namespace playtape::core {

constexpr const char *kReleasesApiUrl = "https://api.github.com/repos/9Erza/PlayTape/releases/latest";
constexpr const char *kReleasesPageUrl = "https://github.com/9Erza/PlayTape/releases";

struct ReleaseInfo {
	std::string version;      // "0.19.0-m6" (tag without a leading "v")
	std::string url;          // release page (html_url)
	std::string name;         // release title
	std::string published_at; // ISO 8601
};

// "v0.19.0" -> "0.19.0"; surrounding spaces removed.
std::string normalize_release_tag(const std::string &tag);

// Parses the JSON of GET /repos/{owner}/{repo}/releases/latest. Drafts and pre-releases are rejected.
bool parse_github_release(const QByteArray &json, ReleaseInfo &out, std::string &error);

enum class ReleaseCheckResult { NewerAvailable = 0, UpToDate = 1, Failed = 2 };

class ReleaseChecker : public QObject {
	Q_OBJECT

public:
	static ReleaseChecker &instance();

	// Starts one HTTPS request (ignored while another one is running).
	void check_now();
	// True when the user opted in and the last check is older than 24 h.
	bool should_check_on_start() const;
	bool is_running() const { return running_; }

signals:
	void finished(int result, const QString &version, const QString &url, const QString &message);

private:
	ReleaseChecker() = default;
	QNetworkAccessManager *network_ = nullptr;
	bool running_ = false;
};

} // namespace playtape::core
