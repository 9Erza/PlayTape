#include "output_error_text.hpp"

#include "tr_text.hpp"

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

} // namespace playtape::frontend
