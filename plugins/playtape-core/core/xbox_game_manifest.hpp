#pragma once

#include <QByteArrayView>
#include <QString>
#include <QStringView>

#include <optional>

namespace playtape::core {

// An empty display name still matches when the manifest declares the running executable.
std::optional<QString> match_xbox_game_manifest(QByteArrayView xml, QStringView identity,
					      QStringView relative_executable);

} // namespace playtape::core
