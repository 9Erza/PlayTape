#include "frontend/workspace_theme.hpp"

#include "core/logger.hpp"

#include <QFile>
#include <QResource>

static void register_workspace_theme()
{
	Q_INIT_RESOURCE(playtape_theme);
}

namespace playtape::frontend {

namespace {

constexpr struct {
	const char *name;
	const char *value;
} workspace_palette[] = {
	{"@canvas@", "#101016"},
	{"@navigation@", "#15141D"},
	{"@surface@", "#1A1923"},
	{"@control@", "#242230"},
	{"@hover@", "#302C3D"},
	{"@stroke@", "#373340"},
	{"@strokeHover@", "#534C64"},
	{"@text@", "#F5F1FA"},
	{"@textSecondary@", "#C1BACD"},
	{"@textMuted@", "#A49BAF"},
	{"@accent@", "#A992FF"},
	{"@success@", "#35D5A1"},
	{"@warning@", "#F0B861"},
	{"@danger@", "#F06C7D"},
};

QString load_stylesheet(const QString &path)
{
	static const bool registered = [] {
		register_workspace_theme();
		return true;
	}();
	Q_UNUSED(registered);
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly)) {
		Logger::warning("PlayTape: could not load stylesheet " + path.toStdString());
		return {};
	}
	auto result = QString::fromUtf8(file.readAll());
	for (const auto &[name, value] : workspace_palette) {
		result.replace(QLatin1String(name), QLatin1String(value));
	}
	return result;
}

} // namespace

const QString &get_workspace_stylesheet()
{
	static const QString stylesheet = load_stylesheet(QStringLiteral(":/playtape/theme/playtape.qss"));
	return stylesheet;
}

const QString &get_source_dialog_stylesheet()
{
	static const QString stylesheet = load_stylesheet(QStringLiteral(":/playtape/theme/source_dialog.qss"));
	return stylesheet;
}

const QString &get_playtape_source_dialog_stylesheet()
{
	static const QString stylesheet = [] {
		QString result = get_source_dialog_stylesheet();
		result.replace(QStringLiteral("OBSBasicProperties"), QStringLiteral("PlayTapeSourceProperties"));
		result.replace(QStringLiteral("OBSBasicFilters"), QStringLiteral("PlayTapeSourceFilters"));
		return result;
	}();
	return stylesheet;
}

} // namespace playtape::frontend
