#include "output_error_text.hpp"

#include "tr_text.hpp"
#include "workspace_theme.hpp"

#include <obs-defs.h>

namespace playtape::frontend {

QString output_error_text(bool replay, bool starting, int code)
{
	if (code == OBS_OUTPUT_SUCCESS) {
		return {};
	}

	QString summary;
	if (replay) {
		summary = starting ? tr_text("PlayTape.Output.ReplayStart", "Nie udało się uruchomić bufora powtórek.")
				   : tr_text("PlayTape.Output.ReplayStopped", "Bufor powtórek został przerwany.");
	} else {
		summary = starting ? tr_text("PlayTape.Output.RecordStart", "Nie udało się rozpocząć nagrywania.")
				   : tr_text("PlayTape.Output.RecordStopped", "Nagrywanie zostało przerwane.");
	}

	switch (code) {
	case OBS_OUTPUT_BAD_PATH:
		return summary + " " + tr_text("PlayTape.Output.BadPath", "Wybierz dostępny folder nagrań.");
	case OBS_OUTPUT_NO_SPACE:
		return summary + " " + tr_text("PlayTape.Output.NoSpace", "Zwolnij miejsce na dysku lub zmień folder nagrań.");
	case OBS_OUTPUT_UNSUPPORTED:
		return summary + " " + tr_text("PlayTape.Output.Unsupported", "Sprawdź format nagrywania i ścieżki dźwięku.");
	case OBS_OUTPUT_ENCODE_ERROR:
		return summary + " " + tr_text("PlayTape.Output.Encoder", "Sprawdź ustawienia enkodera.");
	default:
		return summary + " " + tr_text("PlayTape.Output.SeeDiagnostics", "Szczegóły znajdziesz w diagnostyce.");
	}
}

QString titled_error(const QString &message)
{
	const qsizetype cut = message.indexOf(QStringLiteral(". "));
	return cut < 0 ? message : message.left(cut) + '\n' + message.mid(cut + 2);
}

QString banner_markup(const QString &text)
{
	const qsizetype cut = text.indexOf('\n');
	if (cut < 0) return text;
	return QStringLiteral("<span style='color:%1; font-weight:700'>%2</span><br>" // PT_NO_LOC
			      "<span style='color:%3; font-weight:400'>%4</span>")        // PT_NO_LOC
		.arg(theme_color("@text@").name(), text.left(cut).toHtmlEscaped(), theme_color("@textSecondary@").name(),
		     text.mid(cut + 1).toHtmlEscaped());
}

} // namespace playtape::frontend
