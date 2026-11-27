#pragma once

// E-04: human-readable name of the encoder OBS really uses for recording.
// Never invents a name: unknown stays "unknown".

#include "core/encoder_manager.hpp"
#include "frontend/tr_text.hpp"

#include <QString>

#include <string>

namespace playtape::frontend {

inline QString recording_encoder_label()
{
	std::string raw_id;
	auto enc = EncoderManager::instance().current_recording_encoder(&raw_id);
	if (enc) {
		return QString::fromStdString(enc->display_name);
	}
	if (!raw_id.empty()) {
		return QString::fromStdString(raw_id);
	}
	return tr_text("PlayTape.Encoder.Unknown", "nieznany");
}

} // namespace playtape::frontend
