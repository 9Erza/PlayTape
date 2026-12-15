#pragma once

// How a clip is named and described on the Start page. Only what the library index knows.

#include "core/clip_metadata.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/workspace_theme.hpp"
#include "playtape/logic/clock_text.hpp"

#include <QDateTime>
#include <QLocale>
#include <QString>
#include <QStringList>

#include <obs.h>

namespace playtape::frontend {

inline QLocale ui_locale()
{
	const char *tag = obs_initialized() ? obs_get_locale() : nullptr; // headless tests run without libobs
	return tag ? QLocale(QString::fromUtf8(tag)) : QLocale();
}

// "0:12,4": a position in a clip, with the UI language's decimal mark.
inline QString clock_text(qint64 ms, int decimals)
{
	const char point = ui_locale().decimalPoint().startsWith(QLatin1Char(',')) ? ',' : '.';
	return QString::fromStdString(logic::format_clock(ms, decimals, point));
}

// The title bar line of a page inside the library: "Library › Game › Clip".
inline QString library_breadcrumb(const QStringList &parts)
{
	QString text = tr_text("PlayTape.Clips.Header", "Biblioteka").toHtmlEscaped();
	const QString muted = theme_color("@textMuted@").name();
	for (const QString &part : parts) {
		text += QStringLiteral("<span style='color:%1; font-weight:400'>  \u203a  %2</span>") // PT_NO_LOC
				.arg(muted, part.toHtmlEscaped());
	}
	return text;
}

inline QString clip_title(const core::ClipMetadata &clip)
{
	return QString::fromStdString(clip.display_title.empty() ? clip.file_name : clip.display_title);
}

inline QString clip_game(const core::ClipMetadata &clip)
{
	return clip.game_name.empty() ? tr_text("PlayTape.Clips.OtherRecordings", "Inne nagrania")
				      : QString::fromStdString(clip.game_name);
}

// "0:42", "2:00", "1:02:03"; empty while the duration is unknown.
inline QString clip_length(const core::ClipMetadata &clip)
{
	const int total = qRound(clip.duration_seconds);
	if (total <= 0) return QString();
	const QString seconds = QString::number(total % 60).rightJustified(2, QLatin1Char('0'));
	if (total < 3600) return QString::number(total / 60) + QLatin1Char(':') + seconds;
	return QString::number(total / 3600) + QLatin1Char(':') +
	       QString::number(total / 60 % 60).rightJustified(2, QLatin1Char('0')) + QLatin1Char(':') + seconds;
}

// "38,4 MB", "214 MB", "1,2 GB".
inline QString size_text(uint64_t bytes)
{
	const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
	if (mb >= 1024.0) return ui_locale().toString(mb / 1024.0, 'f', 1) + QStringLiteral(" GB"); // PT_NO_LOC
	return ui_locale().toString(mb, 'f', mb < 100.0 ? 1 : 0) + QStringLiteral(" MB");          // PT_NO_LOC
}

inline QString clip_size(const core::ClipMetadata &clip)
{
	return size_text(clip.file_size_bytes);
}

// "dziś 21:04", "wczoraj", "pon.", "9 gru".
inline QString clip_day(int64_t created_at, const QDateTime &now = QDateTime::currentDateTime())
{
	if (created_at <= 0) return QString();
	const QDateTime when = QDateTime::fromSecsSinceEpoch(created_at);
	const qint64 days = when.date().daysTo(now.date());
	if (days <= 0) {
		return tr_text("PlayTape.Home.Today", "dziś %1").arg(when.toString(QStringLiteral("HH:mm")));
	}
	if (days == 1) return tr_text("PlayTape.Home.Yesterday", "wczoraj");
	return ui_locale().toString(when.date(), days < 7 ? QStringLiteral("ddd") : QStringLiteral("d MMM"));
}

inline QString dotted(const QStringList &parts)
{
	QStringList known;
	for (const QString &part : parts) {
		if (!part.isEmpty()) known << part;
	}
	return known.join(QString::fromUtf8(" · "));
}

} // namespace playtape::frontend
