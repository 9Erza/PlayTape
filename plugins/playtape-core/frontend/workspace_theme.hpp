#pragma once

#include <QColor>
#include <QString>
#include <QStringList>

namespace playtape::frontend {

const QString &get_workspace_stylesheet();
// A palette token ("@accentStrong@") as a colour, for the custom-painted widgets.
QColor theme_color(const char *token);
// Timecodes and key names in painted widgets; the stylesheet lists the same fallbacks.
QStringList mono_families();
const QString &get_source_dialog_stylesheet();
// The shared source-dialog theme is scoped to the OBS dialog object names.
// This variant retargets it to the PlayTape-owned dialogs (WIN-04).
const QString &get_playtape_source_dialog_stylesheet();

} // namespace playtape::frontend
