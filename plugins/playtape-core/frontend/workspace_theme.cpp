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
	{"@canvas@", "#0B0E14"},
	{"@navigation@", "#10141D"},
	{"@surface@", "#161B26"},
	{"@control@", "#1D2431"},
	{"@hover@", "#252D3C"},
	{"@stroke@", "#303847"},
	{"@strokeHover@", "#455166"},
	{"@text@", "#F5F6FC"},
	{"@textSecondary@", "#B9C2D1"},
	{"@textMuted@", "#8995A9"},
	{"@accent@", "#8B7BFF"},
	{"@success@", "#35D5A1"},
	{"@warning@", "#F0B861"},
	{"@danger@", "#F06C7D"},
};

} // namespace

const QString &get_workspace_stylesheet()
{
	static const QString stylesheet = [] {
		register_workspace_theme();
		QFile file(QStringLiteral(":/playtape/theme/playtape.qss"));
		if (!file.open(QIODevice::ReadOnly)) {
			Logger::warning("PlayTape: could not load the workspace stylesheet.");
			return QString();
		}
		auto result = QString::fromUtf8(file.readAll());
		for (const auto &[name, value] : workspace_palette) {
			result.replace(QLatin1String(name), QLatin1String(value));
		}
		return result;
	}();
	return stylesheet;
}

} // namespace playtape::frontend
