#include "core/xbox_game_manifest.hpp"

#include <QDir>
#include <QXmlStreamReader>

namespace playtape::core {

std::optional<QString> match_xbox_game_manifest(QByteArrayView xml, QStringView identity,
					      QStringView relative_executable)
{
	if (identity.isEmpty() || relative_executable.isEmpty()) {
		return std::nullopt;
	}
	QXmlStreamReader reader(xml);
	if (!reader.readNextStartElement() || reader.name() != QLatin1String("Game")) {
		return std::nullopt;
	}
	const QString executable = QDir::cleanPath(QDir::fromNativeSeparators(relative_executable.toString()));
	QString declared_identity;
	QString display_name;
	bool matched_executable = false;
	while (reader.readNextStartElement()) {
		const auto attributes = reader.attributes();
		if (reader.name() == QLatin1String("ExecutableList")) {
			while (reader.readNextStartElement()) {
				if (reader.name() == QLatin1String("Executable")) {
					const auto fields = reader.attributes();
					const auto platform = fields.value(QLatin1String("TargetDeviceFamily"));
					const QString path = QDir::cleanPath(QDir::fromNativeSeparators(
						fields.value(QLatin1String("Name")).toString()));
					const bool pc = platform.isEmpty() ||
							platform.compare(QLatin1String("PC"), Qt::CaseInsensitive) == 0;
					matched_executable |= pc && path.compare(executable, Qt::CaseInsensitive) == 0;
				}
				reader.skipCurrentElement();
			}
			continue;
		}
		if (reader.name() == QLatin1String("Identity")) {
			declared_identity = attributes.value(QLatin1String("Name")).toString();
		} else if (reader.name() == QLatin1String("ShellVisuals")) {
			display_name = attributes.value(QLatin1String("DefaultDisplayName")).toString().trimmed();
		}
		reader.skipCurrentElement();
	}
	while (!reader.atEnd()) {
		reader.readNext();
	}
	if (reader.hasError() || !matched_executable || declared_identity.compare(identity, Qt::CaseInsensitive) != 0) {
		return std::nullopt;
	}
	if (display_name.startsWith(QLatin1String("ms-resource:"), Qt::CaseInsensitive)) {
		display_name.clear();
	}
	return display_name;
}

} // namespace playtape::core
