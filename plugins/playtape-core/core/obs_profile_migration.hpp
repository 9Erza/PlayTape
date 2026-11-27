#pragma once

#include <util/config-file.h>

namespace playtape::core {

// R-05: obs_frontend_ensure_replay_buffer_output() used to force RecQuality=HQ, output >= 1920 px
// and 60 FPS on every call, which undid the user's own choices (e.g. CBR via RecQuality=Stream,
// a 1280x720 output). That normalization now runs exactly once per installation for profiles
// created before PlayTape, guarded by Config::migrated_obs_defaults_v1.
//
// Returns true if any value in cfg was changed. Does not save cfg.
bool migrate_obs_profile_defaults_v1(config_t *cfg);

} // namespace playtape::core
