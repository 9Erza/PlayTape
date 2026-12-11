// A-01: OBS scenes and scene items behind the Studio view (list, selection, scene dialogs),
// moved out of playtape_workspace.cpp. The workspace only mirrors OBS state; OBS stays the owner.

#include "playtape_workspace.hpp"
#include "tr_text.hpp"
#include "views/studio_scene_dialog.hpp"
#include "views/studio_view.hpp"
#include "../core/logger.hpp"

#include <obs-frontend-api.h>

#include <QBrush>
#include <QColor>
#include <QListWidget>
#include <QMainWindow>
#include <algorithm>
#include <utility>
#include <vector>

namespace playtape::frontend {

void PlayTapeWorkspace::refresh_scenes_list()
{
	if (!m_studio_view) {
		return;
	}

	struct obs_frontend_source_list scenes = {};
	obs_frontend_get_scenes(&scenes);
	obs_source_t *current = obs_frontend_get_current_scene();

	QStringList names;
	QString current_name;
	for (size_t i = 0; i < scenes.sources.num; ++i) {
		obs_source_t *source = scenes.sources.array[i];
		const char *name = source ? obs_source_get_name(source) : nullptr;
		if (!name) {
			continue;
		}
		const QString scene_name = QString::fromUtf8(name);
		names.append(scene_name);
		if (source == current) {
			current_name = scene_name;
		}
	}

	obs_frontend_source_list_free(&scenes);
	if (current) {
		obs_source_release(current);
	}

	m_studio_view->set_scenes(names, current_name);
}

void PlayTapeWorkspace::on_scene_name_selected(const QString &name)
{
	obs_source_t *source = obs_get_source_by_name(name.toUtf8().constData());
	if (!source) {
		return;
	}
	obs_frontend_set_current_scene(source);
	obs_source_release(source);
}

namespace {

bool scene_name_is_taken(const QString &name)
{
	auto *source = obs_get_source_by_name(name.toUtf8().constData());
	if (!source) {
		return false;
	}
	obs_source_release(source);
	return true;
}

QString scene_name_error(const QString &name)
{
	return scene_name_is_taken(name)
		? tr_text("PlayTape.Studio.SceneDuplicateName", "Tej nazwy używa już scena lub źródło.")
		: QString();
}

struct StudioSceneIdentity {
	QString uuid;
	QString name;
};

StudioSceneIdentity current_studio_scene()
{
	auto *source = obs_frontend_get_current_scene();
	if (!source) {
		return {};
	}
	StudioSceneIdentity scene{QString::fromUtf8(obs_source_get_uuid(source)),
				  QString::fromUtf8(obs_source_get_name(source))};
	obs_source_release(source);
	return scene;
}

// Calls one of the OBS main window's PlayTape scene slots; false when it is missing or reports failure.
template <typename... Args> bool call_scene_action(QMainWindow *window, const char *method, Args &&...args)
{
	bool done = false;
	if (!window) return false;
	if (!QMetaObject::invokeMethod(window, method, Q_RETURN_ARG(bool, done), std::forward<Args>(args)...)) return false;
	return done;
}

QString scene_action_failure()
{
	return tr_text("PlayTape.Studio.SceneActionFailed",
		       "Nie udało się zmienić sceny. Sprawdź wybraną scenę i spróbuj ponownie.");
}

} // namespace

void PlayTapeWorkspace::on_scene_new_requested()
{
	const auto format = tr_text("PlayTape.Studio.SceneDefaultName", "Scena %1");
	int index = 2;
	QString suggestion = format.arg(index);
	while (scene_name_is_taken(suggestion)) {
		suggestion = format.arg(++index);
	}
	StudioSceneDialog dialog(StudioSceneDialog::Action::Create, suggestion, this, scene_name_error);
	if (dialog.exec() != QDialog::Accepted) {
		return;
	}

	if (!call_scene_action(s_main_window, "PlayTapeCreateScene", Q_ARG(QString, dialog.scene_name()))) {
		show_notification(scene_action_failure(), true);
	}
}

void PlayTapeWorkspace::on_scene_rename_requested()
{
	const auto scene = current_studio_scene();
	if (scene.uuid.isEmpty()) {
		return;
	}
	StudioSceneDialog dialog(StudioSceneDialog::Action::Rename, scene.name, this,
		[&scene](const QString &name) { return name == scene.name ? QString() : scene_name_error(name); });
	if (dialog.exec() != QDialog::Accepted) return;
	if (dialog.scene_name() == scene.name) return;

	if (!call_scene_action(s_main_window, "PlayTapeRenameScene", Q_ARG(QString, scene.uuid),
			       Q_ARG(QString, dialog.scene_name()))) {
		show_notification(scene_action_failure(), true);
	}
}

void PlayTapeWorkspace::on_scene_delete_requested()
{
	const auto scene = current_studio_scene();
	if (scene.uuid.isEmpty()) {
		return;
	}
	StudioSceneDialog dialog(StudioSceneDialog::Action::Remove, scene.name, this);
	if (dialog.exec() != QDialog::Accepted) {
		return;
	}

	if (!call_scene_action(s_main_window, "PlayTapeRemoveScene", Q_ARG(QString, scene.uuid))) {
		show_notification(scene_action_failure(), true);
	}
}

namespace {

struct ItemContext {
	std::vector<obs_sceneitem_t *> *items;
	QListWidget *list;
	obs_sceneitem_t *first_selected;
};

// One list row per scene item: visibility and lock icons, then the source name.
void add_scene_item_row(ItemContext &ctx, obs_sceneitem_t *item)
{
	ctx.items->push_back(item);
	obs_source_t *source = obs_sceneitem_get_source(item);
	const char *name = source ? obs_source_get_name(source) : "Unnamed";
	const bool visible = obs_sceneitem_visible(item);
	if (obs_sceneitem_selected(item) && !ctx.first_selected) ctx.first_selected = item;

	const QString text = QString("%1 %2  %3")
				     .arg(visible ? "👁" : "🚫")
				     .arg(obs_sceneitem_locked(item) ? "🔒" : "  ")
				     .arg(QString::fromUtf8(name));
	auto *list_item = new QListWidgetItem(text, ctx.list);
	if (!visible) list_item->setForeground(QBrush(QColor("#64748b")));
}

// Fills the list from the scene; returns the first item OBS marks as selected (or nullptr).
obs_sceneitem_t *list_scene_items(obs_source_t *scene_source, std::vector<obs_sceneitem_t *> &items, QListWidget *list)
{
	obs_scene_t *scene = obs_scene_from_source(scene_source);
	if (!scene) return nullptr;
	ItemContext ctx{&items, list, nullptr};
	obs_scene_enum_items(
		scene,
		[](obs_scene_t *, obs_sceneitem_t *item, void *param) -> bool {
			add_scene_item_row(*static_cast<ItemContext *>(param), item);
			return true;
		},
		&ctx);
	return ctx.first_selected;
}

// Which row to select after a refresh: OBS selection first, then the previous row, then the first.
int row_to_select(const std::vector<obs_sceneitem_t *> &items, obs_sceneitem_t *first_selected, int prev_row)
{
	if (items.empty()) return -1;
	if (first_selected) {
		const auto it = std::find(items.begin(), items.end(), first_selected);
		return it == items.end() ? 0 : static_cast<int>(it - items.begin());
	}
	return prev_row >= 0 && prev_row < static_cast<int>(items.size()) ? prev_row : 0;
}

} // namespace

void PlayTapeWorkspace::refresh_sources_list()
{
	sources_list()->blockSignals(true);
	const int prev_row = sources_list()->currentRow();

	sources_list()->clear();
	m_current_scene_items.clear();

	obs_source_t *current_scene_source = obs_frontend_get_current_scene();
	if (!current_scene_source) {
		m_studio_view->set_scene_caption(tr_text("PlayTape.Studio.CurrentScene", "Scena:") + "  --");
		sources_list()->blockSignals(false);
		update_selected_source_properties(nullptr);
		disconnect_scene_signals();
		return;
	}

	connect_scene_signals(current_scene_source);
	m_studio_view->set_scene_caption(tr_text("PlayTape.Studio.CurrentScene", "Scena:") + "  " +
					 QString::fromUtf8(obs_source_get_name(current_scene_source)));
	obs_sceneitem_t *first_selected = list_scene_items(current_scene_source, m_current_scene_items, sources_list());
	obs_source_release(current_scene_source);

	const int row = row_to_select(m_current_scene_items, first_selected, prev_row);
	if (row >= 0) sources_list()->setCurrentRow(row);
	update_selected_source_properties(row >= 0 ? m_current_scene_items[row] : nullptr);
	m_studio_view->set_sources_available(!m_current_scene_items.empty());
	sources_list()->blockSignals(false);
}

void PlayTapeWorkspace::update_selected_source_properties(obs_sceneitem_t *item)
{
	m_studio_view->set_selected_source(item);
}
// OBS keeps one selected item: deselect the rest first, then select and show this one.
void PlayTapeWorkspace::select_only_scene_item(obs_sceneitem_t *item)
{
	m_syncing_selection = true;
	for (auto *other : m_current_scene_items) {
		if (other && other != item) obs_sceneitem_select(other, false);
	}
	obs_sceneitem_select(item, true);
	update_selected_source_properties(item);
	m_syncing_selection = false;
}

void PlayTapeWorkspace::on_source_item_selected(int row)
{
	if (m_syncing_selection) return;
	if (row < 0 || row >= static_cast<int>(m_current_scene_items.size())) {
		update_selected_source_properties(nullptr);
		return;
	}
	if (auto *item = m_current_scene_items[row]) select_only_scene_item(item);
}

void PlayTapeWorkspace::on_source_item_double_clicked(QListWidgetItem *)
{
	m_studio_view->open_source_properties(selected_scene_item());
}

// Applies a change to the selected item, saves the OBS profile and redraws the list.
void PlayTapeWorkspace::change_selected_item(void (*change)(obs_sceneitem_t *))
{
	auto *item = selected_scene_item();
	if (!item) return;
	change(item);
	obs_frontend_save();
	refresh_sources_list();
}

void PlayTapeWorkspace::on_source_toggle_visible_clicked()
{
	change_selected_item([](obs_sceneitem_t *item) { obs_sceneitem_set_visible(item, !obs_sceneitem_visible(item)); });
}

void PlayTapeWorkspace::on_source_toggle_lock_clicked()
{
	change_selected_item([](obs_sceneitem_t *item) { obs_sceneitem_set_locked(item, !obs_sceneitem_locked(item)); });
}

void PlayTapeWorkspace::on_source_order_up_clicked()
{
	change_selected_item([](obs_sceneitem_t *item) { obs_sceneitem_set_order(item, OBS_ORDER_MOVE_UP); });
}

void PlayTapeWorkspace::on_source_order_down_clicked()
{
	change_selected_item([](obs_sceneitem_t *item) { obs_sceneitem_set_order(item, OBS_ORDER_MOVE_DOWN); });
}

obs_sceneitem_t *PlayTapeWorkspace::selected_scene_item() const
{
	const int row = sources_list() ? sources_list()->currentRow() : -1;
	return row >= 0 && row < static_cast<int>(m_current_scene_items.size()) ? m_current_scene_items[row] : nullptr;
}

namespace {

// The item OBS marks as selected in the current scene, or nullptr.
obs_sceneitem_t *obs_selected_item_of_current_scene()
{
	obs_source_t *scene_source = obs_frontend_get_current_scene();
	if (!scene_source) return nullptr;
	obs_scene_t *scene = obs_scene_from_source(scene_source);
	obs_source_release(scene_source);
	if (!scene) return nullptr;

	obs_sceneitem_t *target = nullptr;
	obs_scene_enum_items(scene, [](obs_scene_t *, obs_sceneitem_t *item, void *param) {
		if (!obs_sceneitem_selected(item)) return true;
		*static_cast<obs_sceneitem_t **>(param) = item;
		return false;
	}, &target);
	return target;
}

} // namespace

obs_sceneitem_t *PlayTapeWorkspace::get_active_or_selected_scene_item() const
{
	if (auto *item = selected_scene_item()) return item;
	if (auto *item = obs_selected_item_of_current_scene()) return item;
	return m_current_scene_items.empty() ? nullptr : m_current_scene_items[0];
}

} // namespace playtape::frontend
