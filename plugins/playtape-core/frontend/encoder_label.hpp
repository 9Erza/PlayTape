#pragma once

// E-04: human-readable name of the encoder OBS really uses for recording.
// Never invents a name: unknown stays "unknown".

#include "core/encoder_manager.hpp"
#include "frontend/tr_text.hpp"

#include <QString>

#include <optional>
#include <string>

namespace playtape::frontend {

inline QString encoder_label(const std::optional<HardwareEncoder> &encoder, const std::string &raw_id)
{
	if (encoder) {
		return QString::fromStdString(encoder->display_name);
	}
	if (!raw_id.empty()) {
		return QString::fromStdString(raw_id);
	}
	return tr_text("PlayTape.Encoder.Unknown", "nieznany");
}

// UX-28: a hardware encoder is offered only while OBS records with a software one.
// An unknown current encoder gets no suggestion.
inline bool offers_hardware_encoder(const std::optional<HardwareEncoder> &current,
				    const std::optional<HardwareEncoder> &candidate)
{
	return current && !current->is_hardware && candidate && candidate->is_hardware;
}

inline QString recording_encoder_label()
{
	std::string raw_id;
	auto enc = EncoderManager::instance().current_recording_encoder(&raw_id);
	return encoder_label(enc, raw_id);
}

} // namespace playtape::frontend
