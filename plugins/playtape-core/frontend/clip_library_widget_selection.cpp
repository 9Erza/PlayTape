// QA-11a: selection mode and bulk actions (favorite, copy files, move to Recycle Bin) of the clip library.

#include "clip_library_widget.hpp"
#include "tr_text.hpp"
#include "views/clip_text.hpp"

#include "playtape/logic/library_selection.hpp"

#include <QClipboard>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLabel>
#include <QMessageBox>
#include <QMimeData>
#include <QSignalBlocker>
#include <QUrl>

namespace playtape::frontend {

namespace {

void set_enabled(QWidget *widget, bool enabled)
{
	if (widget) widget->setEnabled(enabled);
}

logic::LibrarySelectionEntry delete_entry(const core::ClipMetadata &clip)
{
	logic::LibrarySelectionEntry entry;
	entry.id = clip.id;
	entry.size_bytes = clip.file_size_bytes;
	entry.file_exists = QFileInfo::exists(QString::fromStdString(clip.file_path));
	entry.recycle_bin_accepts =
		entry.file_exists && core::ClipIndexManager::recycle_bin_accepts(clip.file_path, clip.file_size_bytes);
	return entry;
}

std::vector<logic::LibrarySelectionEntry> delete_entries(const std::vector<core::ClipMetadata> &clips)
{
	std::vector<logic::LibrarySelectionEntry> entries;
	entries.reserve(clips.size());
	for (const auto &clip : clips) {
		entries.push_back(delete_entry(clip));
	}
	return entries;
}

int plan_total(const logic::LibraryDeletePlan &plan)
{
	return static_cast<int>(plan.deletable_ids.size() + plan.missing_ids.size() + plan.not_recyclable_ids.size());
}

// What stays selected after a bulk delete: everything that was not moved to the Recycle Bin.
QSet<QString> ids_left_selected(const logic::LibraryDeletePlan &plan, const std::vector<std::string> &failed)
{
	QSet<QString> keep;
	for (const auto &id : plan.missing_ids) keep.insert(QString::fromStdString(id));
	for (const auto &id : plan.not_recyclable_ids) keep.insert(QString::fromStdString(id));
	for (const auto &id : failed) keep.insert(QString::fromStdString(id));
	return keep;
}

} // namespace

// ---------------------------------------------------------------------------------------------
// Selection mode

std::vector<ClipItemWidget *> ClipLibraryWidget::all_clip_items() const
{
	std::vector<ClipItemWidget *> items;
	items.reserve(m_card_widgets.size() + m_list_rows.size());
	for (auto *card : m_card_widgets) items.push_back(card);
	for (auto *row : m_list_rows) items.push_back(row);
	return items;
}

void ClipLibraryWidget::apply_selection_mode(bool enabled)
{
	m_selection_mode = enabled;
	if (!enabled) m_selected_ids.clear();
	for (auto *item : all_clip_items()) item->set_selection_mode(enabled);
}

void ClipLibraryWidget::sync_select_mode_button(bool enabled)
{
	if (!m_select_mode_btn || m_select_mode_btn->isChecked() == enabled) return;
	const QSignalBlocker blocker(m_select_mode_btn);
	m_select_mode_btn->setChecked(enabled);
}

void ClipLibraryWidget::show_bulk_hint()
{
	if (!m_bulk_status_label) return;
	m_bulk_status_label->setText(tr_text("PlayTape.Clips.BulkHint", "Ctrl+klik lub „Zaznacz wszystkie”."));
}

bool ClipLibraryWidget::bulk_status_empty() const
{
	return m_bulk_status_label && m_bulk_status_label->text().isEmpty();
}

void ClipLibraryWidget::set_selection_mode(bool enabled)
{
	if (m_selection_mode != enabled) apply_selection_mode(enabled);
	sync_select_mode_button(enabled);
	if (m_bulk_bar) m_bulk_bar->setVisible(enabled);
	if (enabled && bulk_status_empty()) show_bulk_hint();
	update_bulk_actions();
}

void ClipLibraryWidget::refresh_card_selection()
{
	for (auto *item : all_clip_items()) {
		if (item) item->set_selected(m_selected_ids.contains(QString::fromStdString(item->clip_id())));
	}
}

void ClipLibraryWidget::handle_selection_toggled(const QString &clip_id, bool selected)
{
	if (!m_selection_mode) set_selection_mode(true);
	if (selected) {
		m_selected_ids.insert(clip_id);
	} else {
		m_selected_ids.remove(clip_id);
	}
	if (auto *card = card_for(clip_id.toStdString())) card->set_selected(selected);
	if (m_bulk_status_label) m_bulk_status_label->clear();
	update_bulk_actions();
}

void ClipLibraryWidget::on_selection_mode_toggled(bool enabled)
{
	set_selection_mode(enabled);
}

void ClipLibraryWidget::on_bulk_select_all_clicked()
{
	if (!m_selection_mode) set_selection_mode(true);
	m_selected_ids.clear();
	for (const auto &clip : m_matching_clips) {
		m_selected_ids.insert(QString::fromStdString(clip.id));
	}
	refresh_card_selection();
	if (m_bulk_status_label) m_bulk_status_label->clear();
	update_bulk_actions();
}

void ClipLibraryWidget::on_bulk_clear_clicked()
{
	m_selected_ids.clear();
	refresh_card_selection();
	show_bulk_hint();
	update_bulk_actions();
}

void ClipLibraryWidget::prune_selection()
{
	if (!m_selected_ids.isEmpty()) {
		QSet<QString> visible;
		for (const auto &clip : m_matching_clips) {
			visible.insert(QString::fromStdString(clip.id));
		}
		m_selected_ids.intersect(visible);
	}
	update_bulk_actions();
}

void ClipLibraryWidget::update_bulk_actions()
{
	if (!m_bulk_bar || !m_bulk_count_label) return;
	const int count = static_cast<int>(m_selected_ids.size());
	uint64_t bytes = 0;
	for (const auto &clip : selected_clips()) bytes += clip.file_size_bytes;
	const QString selected = tr_text("PlayTape.Clips.SelectedCount", "Zaznaczono: %1").arg(count);
	m_bulk_count_label->setText(count > 0 ? dotted({selected, size_text(bytes)}) : selected);
	const bool has_selection = count > 0;
	set_enabled(m_bulk_fav_btn, has_selection);
	set_enabled(m_bulk_copy_btn, has_selection);
	set_enabled(m_bulk_delete_btn, has_selection);
	set_enabled(m_bulk_clear_btn, m_selection_mode);
	set_enabled(m_bulk_select_all_btn, !m_matching_clips.empty());
	m_bulk_bar->setVisible(m_selection_mode);
}

// ---------------------------------------------------------------------------------------------
// Bulk actions

// The selected clips the index still knows about.
std::vector<core::ClipMetadata> ClipLibraryWidget::selected_clips() const
{
	std::vector<core::ClipMetadata> clips;
	for (const auto &id : m_selected_ids) {
		if (auto clip = core::ClipIndexManager::instance().get_clip_by_id(id.toStdString())) {
			clips.push_back(std::move(*clip));
		}
	}
	return clips;
}

int ClipLibraryWidget::set_favorite_selected_for_demo(bool favorite)
{
	std::vector<std::string> ids;
	for (const auto &clip : selected_clips()) {
		ids.push_back(clip.id);
	}
	const int changed = core::ClipIndexManager::instance().set_favorites(ids, favorite);
	if (m_bulk_status_label) {
		m_bulk_status_label->setText(
			tr_text("PlayTape.Clips.BulkFavoriteDone", "Zaktualizowano ulubione: %1").arg(changed));
	}
	update_bulk_actions();
	return changed;
}

void ClipLibraryWidget::on_bulk_favorite_clicked()
{
	std::vector<bool> favorites;
	for (const auto &clip : selected_clips()) {
		favorites.push_back(clip.is_favorite);
	}
	if (favorites.empty()) return;
	set_favorite_selected_for_demo(logic::bulk_favorite_target(favorites));
}

int ClipLibraryWidget::copy_selected_files()
{
	QList<QUrl> urls;
	int missing = static_cast<int>(m_selected_ids.size());
	for (const auto &clip : selected_clips()) {
		const QString path = QString::fromStdString(clip.file_path);
		if (!QFileInfo::exists(path)) continue;
		urls.append(QUrl::fromLocalFile(path));
		--missing;
	}
	if (!urls.isEmpty()) {
		auto *mime = new QMimeData();
		mime->setUrls(urls);
		QGuiApplication::clipboard()->setMimeData(mime);
	}
	if (m_bulk_status_label) {
		m_bulk_status_label->setText(tr_text("PlayTape.Clips.BulkCopyDone", "Skopiowano pliki: %1 (pominięto: %2)")
						     .arg(urls.size())
						     .arg(missing));
	}
	update_bulk_actions();
	return urls.size();
}

void ClipLibraryWidget::on_bulk_copy_clicked()
{
	copy_selected_files();
}

bool ClipLibraryWidget::confirm_bulk_delete(int total)
{
	const auto answer = QMessageBox::question(
		this, tr_text("PlayTape.Clips.BulkDeleteTitle", "Przenieść do Kosza?"),
		tr_text("PlayTape.Clips.BulkDeleteText",
			"Przenieść %1 klipów do Kosza?\nPliki trafią do Kosza systemowego; PlayTape nie usuwa ich trwale.")
			.arg(total),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
	return answer == QMessageBox::Yes;
}

void ClipLibraryWidget::report_bulk_delete(int moved, int skipped)
{
	m_bulk_status_label->setText(tr_text("PlayTape.Clips.BulkDeleteDone", "Przeniesiono do Kosza: %1. Pominięto: %2.")
					     .arg(moved)
					     .arg(skipped));
}

void ClipLibraryWidget::on_bulk_delete_clicked()
{
	if (m_selected_ids.isEmpty()) return;

	const auto plan = logic::plan_library_bulk_delete(delete_entries(selected_clips()));
	if (plan.empty()) {
		m_bulk_status_label->setText(tr_text("PlayTape.Clips.BulkDeleteNothing", "Nie ma czego przenieść do Kosza."));
		return;
	}
	if (!confirm_bulk_delete(plan_total(plan))) return;

	std::vector<std::string> failed;
	const int moved = core::ClipIndexManager::instance().delete_clips(plan.deletable_ids, &failed);

	m_selected_ids = ids_left_selected(plan, failed);
	refresh_card_selection();
	report_bulk_delete(moved, static_cast<int>(plan.missing_ids.size() + plan.not_recyclable_ids.size() + failed.size()));
	update_bulk_actions();
}

} // namespace playtape::frontend
