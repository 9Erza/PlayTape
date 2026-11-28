#pragma once

// UX-07a: cuts the last N seconds out of a freshly saved replay (stream copy, ~1 s), registers the
// short clip and moves the full-length original to the Recycle Bin only when the cut succeeded.
// Runs its own ffmpeg process so it never interferes with an export in the clip editor.

#include "core/game_identity.hpp"

#include <QString>

namespace playtape::frontend {

// Returns false when nothing was started (clip already short enough, ffmpeg missing, ...);
// the full clip then simply stays as saved.
bool trim_saved_clip_to_last_seconds(const QString &clip_path, double duration_seconds, int keep_seconds,
				     const GameIdentity &identity,
				     double mark_seconds_before_end = -1.0);

} // namespace playtape::frontend
