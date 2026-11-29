#pragma once

#include <QString>

namespace playtape::frontend {

const QString &get_workspace_stylesheet();
const QString &get_source_dialog_stylesheet();
// The shared source-dialog theme is scoped to the OBS dialog object names.
// This variant retargets it to the PlayTape-owned dialogs (WIN-04).
const QString &get_playtape_source_dialog_stylesheet();

} // namespace playtape::frontend
