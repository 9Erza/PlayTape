#include "frontend/workspace_theme.hpp"

#include "core/logger.hpp"

#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QFontInfo>
#include <QResource>

static void register_workspace_theme()
{
	Q_INIT_RESOURCE(playtape_theme);
}

namespace playtape::frontend {

namespace {

// A++ design tokens: the QSS placeholders and the colours of the painted widgets.
constexpr struct {
	const char *name;
	const char *value;
} workspace_palette[] = {
	{"@canvas@", "#0B0B0F"},
	{"@navigation@", "#101015"},
	{"@surface@", "#15151C"},
	{"@surface2@", "#1C1C25"},
	{"@control@", "#1C1C25"},
	{"@hover@", "#23232E"},
	{"@stroke@", "#24242F"},
	{"@strokeHover@", "#353546"},
	{"@text@", "#F3F2F8"},
	{"@textSecondary@", "#BEBCCB"},
	{"@textMuted@", "#8E8CA0"},
	{"@accent@", "#B79CFF"},
	{"@accentStrong@", "#7354F7"},
	{"@accentStrongHover@", "#7D60FA"},
	{"@record@", "#FF4D5E"},
	{"@success@", "#3DD68C"},
	{"@warning@", "#F5B13D"},
	{"@danger@", "#FF6B6B"},
	{"@video@", "#050507"},
};

// Red Hat (SIL OFL 1.1) ships inside the module: registered for this process only, never installed.
void register_theme_fonts()
{
	const QDir fonts(QStringLiteral(":/playtape/theme/fonts"));
	for (const QString &file : fonts.entryList({QStringLiteral("*.ttf")}, QDir::Files)) {
		if (QFontDatabase::addApplicationFont(fonts.filePath(file)) < 0) {
			Logger::warning("PlayTape: could not load font " + file.toStdString());
		}
	}
	// Says in the log whether the UI really gets the family or a fallback.
	const QString used = QFontInfo(QFont(QStringLiteral("Red Hat Text"))).family();
	Logger::info("PlayTape: UI font family " + used.toStdString());
}

QString load_stylesheet(const QString &path)
{
	static const bool registered = [] {
		register_workspace_theme();
		register_theme_fonts();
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

QStringList mono_families()
{
	return {QStringLiteral("Red Hat Mono"), QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas")}; // PT_NO_LOC
}

QColor theme_color(const char *token)
{
	for (const auto &[name, value] : workspace_palette) {
		if (qstrcmp(name, token) == 0) {
			return QColor(QLatin1String(value));
		}
	}
	Q_ASSERT_X(false, "theme_color", token);
	return {};
}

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
