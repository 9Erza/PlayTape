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
	{"@canvas@", "#0A0914"},
	{"@navigation@", "#120E26"},
	{"@surface@", "#171233"},
	{"@surface2@", "#211A4D"},
	{"@control@", "#211A4D"},
	{"@hover@", "#2A2450"},
	{"@stroke@", "#332B63"},
	{"@strokeHover@", "#4F4390"},
	{"@text@", "#F3F1FF"},
	{"@textSecondary@", "#A8A4C9"},
	{"@textMuted@", "#8F8AB0"},
	{"@accent@", "#B79CFF"},
	{"@accentStrong@", "#7A5CFF"},
	{"@accentStrongHover@", "#8A6FFF"},
	{"@record@", "#FF4655"},
	{"@success@", "#35D49A"},
	{"@warning@", "#F5B544"},
	{"@danger@", "#FF5C5C"},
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
