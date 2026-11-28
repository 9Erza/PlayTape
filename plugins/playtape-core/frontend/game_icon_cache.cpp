#include "frontend/game_icon_cache.hpp"

#include "core/clip_index_manager.hpp"
#include "playtape/logic/clip_naming.hpp"

#include <QDir>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QIcon>
#include <QPixmap>

namespace playtape::frontend {

namespace {

QString icon_dir()
{
	const QString thumbs = QString::fromStdString(core::ClipIndexManager::instance().get_thumbnail_cache_dir());
	return QDir(thumbs).filePath("game_icons");
}

QString icon_file_for(const QString &game_name)
{
	const std::string safe = logic::sanitize_file_component(game_name.toStdString());
	return QDir(icon_dir()).filePath(QString::fromStdString(safe) + ".png");
}

} // namespace

void remember_game_icon(const QString &game_name, const QString &exe_path)
{
	if (game_name.isEmpty() || exe_path.isEmpty() || !QFileInfo::exists(exe_path)) {
		return;
	}
	const QString target = icon_file_for(game_name);
	if (QFileInfo::exists(target)) {
		return;
	}
	QFileIconProvider provider;
	const QIcon icon = provider.icon(QFileInfo(exe_path));
	const QPixmap pm = icon.pixmap(64, 64);
	if (pm.isNull()) {
		return;
	}
	QDir().mkpath(icon_dir());
	pm.save(target, "PNG");
}

QString game_icon_path(const QString &game_name)
{
	if (game_name.isEmpty()) {
		return {};
	}
	const QString path = icon_file_for(game_name);
	return QFileInfo::exists(path) ? path : QString();
}

} // namespace playtape::frontend
