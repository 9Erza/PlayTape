#include "clip_library_widget.hpp"
#include "clip_preview_cache.hpp"
#include "delete_clip_dialog.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "../core/hotkey_manager.hpp"
#include "../core/logger.hpp"
#include "../core/config.hpp"
#include "../core/ui_tour_fixture.hpp"

#include <obs-frontend-api.h>
#include <util/bmem.h>

#include <QScrollBar>
#include <QButtonGroup>
#include <QDesktopServices>
#include <QUrl>
#include <QFileInfo>
#include <QDir>
#include <QGuiApplication>
#include <QClipboard>
#include <QMimeData>
#include <QMessageBox>
#include <QInputDialog>
#include <QResizeEvent>
#include <QSignalBlocker>
#include <QDate>
#include <QDateTime>
#include <QLabel>
#include <QSignalBlocker>
#include <cmath>
#include <utility>

namespace playtape::frontend {

namespace {

// Runs `apply` on `widget` (when it exists) without its signals reaching the library.
template <typename Widget, typename Apply> void silently(Widget *widget, Apply &&apply)
{
	if (!widget) return;
	const QSignalBlocker blocker(widget);
	apply(widget);
}

QString size_error(const ClipCardWidget &card, size_t index)
{
	const QRect rect = card.geometry();
	if (rect.size() == card.sizeHint()) return QString();
	return QString("Card %1 has invalid size %2x%3").arg(index).arg(rect.width()).arg(rect.height()); // PT_DEV_ONLY
}

// The first card after `index` that overlaps card `index`, described for the diagnostics; empty if none.
QString overlap_error(const std::vector<ClipCardWidget *> &cards, size_t index)
{
	const QRect ra = cards[index]->geometry();
	for (size_t j = index + 1; j < cards.size(); ++j) {
		const QRect rb = cards[j]->geometry();
		if (!ra.intersects(rb)) continue;
		return QString("Overlapping cards detected: Card %1 (%2,%3 %4x%5) intersects Card %6 (%7,%8 %9x%10)") // PT_DEV_ONLY
			.arg(index).arg(ra.x()).arg(ra.y()).arg(ra.width()).arg(ra.height())
			.arg(j).arg(rb.x()).arg(rb.y()).arg(rb.width()).arg(rb.height());
	}
	return QString();
}

} // namespace

ClipLibraryWidget::ClipLibraryWidget(QWidget *parent)
	: QWidget(parent)
{
	setObjectName("PlayTapeClipLibrary");
	setAttribute(Qt::WA_StyledBackground, true);

	setup_ui();
	m_preview_cache = new ClipPreviewCache(this);

	m_search_debounce_timer = new QTimer(this);
	m_search_debounce_timer->setSingleShot(true);
	m_search_debounce_timer->setInterval(250);
	connect(m_search_debounce_timer, &QTimer::timeout, this, &ClipLibraryWidget::apply_filters_and_rebuild_grid);

	core::ClipIndexManager::instance().add_change_listener(this, [this]() {
		QMetaObject::invokeMethod(this, [this]() {
			update_game_filter_items();
			apply_filters_and_rebuild_grid();
		}, Qt::QueuedConnection);
	});

	core::ClipIndexManager::instance().add_thumbnail_listener(this, [this](const std::string &id, const std::string &thumb) {
		QMetaObject::invokeMethod(this, [this, id, thumb]() {
			handle_thumbnail_ready(id, thumb);
		}, Qt::QueuedConnection);
	});
}

ClipLibraryWidget::~ClipLibraryWidget()
{
	core::ClipIndexManager::instance().remove_change_listener(this);
	core::ClipIndexManager::instance().remove_thumbnail_listener(this);
	clear_grid_layout(true);
	m_card_widgets.clear();
}

void ClipLibraryWidget::showEvent(QShowEvent *event)
{
	QWidget::showEvent(event);
	prepare_previews();
}

void ClipLibraryWidget::hideEvent(QHideEvent *event)
{
	m_preview_cache->cancel();
	QWidget::hideEvent(event);
}

void ClipLibraryWidget::prepare_previews()
{
	if (!isVisible() || window()->isMinimized()) {
		return;
	}
	QList<ClipPreviewJob> jobs;
	for (auto *card : m_card_widgets) {
		const auto &clip = card->metadata();
		const QString source = QString::fromStdString(clip.file_path);
		const QString sprite = clip_preview_path(source);
		card->set_preview_path(sprite);
		jobs.append({source, sprite, clip.duration_seconds});
	}
	m_preview_cache->prepare(std::move(jobs));
}

bool ClipLibraryWidget::grab_preview_for_tour(const QString &path)
{
	for (auto *card : m_card_widgets) {
		if (card->show_preview_at(0.75)) {
			const bool saved = card->grab().save(path, "PNG");
			card->clear_preview();
			return saved;
		}
	}
	return false;
}

void ClipLibraryWidget::suspend_previews()
{
	if (m_preview_cache) {
		m_preview_cache->cancel();
	}
}

void ClipLibraryWidget::resume_previews()
{
	prepare_previews();
}

void ClipLibraryWidget::refresh_library(bool rescan_disk)
{
	char *rec_path_c = obs_frontend_get_current_record_output_path();
	QString rec_path = rec_path_c ? QString::fromUtf8(rec_path_c) : QString();
	if (rec_path_c) bfree(rec_path_c);
	if (const QString tour_clips = core::UiTourFixture::active_clips_folder(); !tour_clips.isEmpty()) {
		rec_path = tour_clips; // UI-02: the tour shows only its sample clips
	}

	if (rescan_disk) {
		core::ClipIndexManager::instance().scan_directory(rec_path.toStdString());
	}

	update_game_filter_items();
	apply_filters_and_rebuild_grid();
}

void ClipLibraryWidget::update_game_filter_items()
{
	m_game_filter_combo->blockSignals(true);
	QString cur_data = m_game_filter_combo->currentData().toString();

	m_game_filter_combo->clear();
	m_game_filter_combo->addItem(tr_text("PlayTape.Clips.FilterAll", "Wszystkie gry"), "all");

	auto games = core::ClipIndexManager::instance().get_distinct_games();
	for (const auto &g : games) {
		m_game_filter_combo->addItem(QString::fromStdString(g), QString::fromStdString(g));
	}
	if (core::ClipIndexManager::instance().has_clips_without_game()) { // L-02b
		m_game_filter_combo->addItem(tr_text("PlayTape.Clips.OtherGame", "Inne nagrania"),
					     QString::fromLatin1(core::ClipIndexManager::kOtherGamesFilter));
	}

	int idx = m_game_filter_combo->findData(cur_data);
	if (idx >= 0) {
		m_game_filter_combo->setCurrentIndex(idx);
	} else {
		m_game_filter_combo->setCurrentIndex(0);
	}
	m_game_filter_combo->blockSignals(false);
}

void ClipLibraryWidget::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	arrange_filters();
	if (!m_card_widgets.empty()) {
		relayout_grid();
	}
}


// A narrow window moves the pills to a second row and hides game and date behind "Filters".
void ClipLibraryWidget::arrange_filters()
{
	const int margin = width() >= kLibraryWideWidth ? 32 : 24;
	layout()->setContentsMargins(margin, 12, margin, 0);
	const bool narrow = width() < kLibraryNarrowWidth;
	if (narrow != m_filters_narrow) {
		m_filters_narrow = narrow;
		QHBoxLayout *from = narrow ? m_filter_row : m_filter_row_narrow;
		from->removeWidget(m_chips);
		from->removeWidget(m_extra_filters);
		if (narrow) {
			m_filter_row_narrow->insertWidget(0, m_chips);
			m_filter_row_narrow->insertWidget(1, m_extra_filters);
		} else {
			m_filter_row->insertWidget(1, m_chips);
			m_filter_row->insertWidget(m_filter_row->indexOf(m_filters_btn), m_extra_filters);
		}
	}
	m_filters_btn->setVisible(narrow);
	m_extra_filters->setVisible(!narrow || m_filters_btn->isChecked());
}

void ClipLibraryWidget::on_search_text_changed(const QString &)
{
	m_search_debounce_timer->start();
}

void ClipLibraryWidget::on_game_filter_changed(int)
{
	apply_filters_and_rebuild_grid();
}

void ClipLibraryWidget::on_date_filter_changed(int)
{
	apply_filters_and_rebuild_grid();
}

void ClipLibraryWidget::on_source_filter_changed(int)
{
	apply_filters_and_rebuild_grid();
}

void ClipLibraryWidget::on_sort_mode_changed(int)
{
	apply_filters_and_rebuild_grid();
}

void ClipLibraryWidget::on_favorites_toggled(bool)
{
	apply_filters_and_rebuild_grid();
}

void ClipLibraryWidget::on_refresh_clicked()
{
	refresh_library(true);
}

void ClipLibraryWidget::on_open_folder_clicked()
{
	char *rec_path_c = obs_frontend_get_current_record_output_path();
	if (rec_path_c) {
		QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromUtf8(rec_path_c)));
		bfree(rec_path_c);
	}
}


void ClipLibraryWidget::reset_filters()
{
	if (m_search_debounce_timer) m_search_debounce_timer->stop();
	silently(m_search_input, [](QLineEdit *input) { input->clear(); });
	silently(m_game_filter_combo, [](QComboBox *combo) { combo->setCurrentIndex(0); });
	silently(m_date_filter_combo, [](QComboBox *combo) { combo->setCurrentIndex(0); });
	silently(m_sort_combo, [](QComboBox *combo) { combo->setCurrentIndex(0); });
	silently(m_fav_filter_btn, [](QPushButton *button) { button->setChecked(false); });
	m_cat_all_btn->setChecked(true);
	apply_filters_and_rebuild_grid();
}

void ClipLibraryWidget::handle_play_requested(const QString &file_path)
{
	emit play_clip_requested(file_path);
}

void ClipLibraryWidget::handle_edit_requested(const QString &file_path)
{
	emit edit_clip_requested(file_path);
}

void ClipLibraryWidget::handle_favorite_toggled(const QString &clip_id, bool favorite)
{
	core::ClipIndexManager::instance().set_favorite(clip_id.toStdString(), favorite);
}

void ClipLibraryWidget::handle_rename_requested(const QString &clip_id)
{
	auto opt = core::ClipIndexManager::instance().get_clip_by_id(clip_id.toStdString());
	if (!opt) return;

	bool ok = false;
	QString cur_title = QString::fromStdString(opt->display_title.empty() ? opt->file_name : opt->display_title);
	QString new_title = QInputDialog::getText(this, tr_text("PlayTape.Clips.RenameTitle", "Zmień nazwę klipu"), tr_text("PlayTape.Clips.RenamePrompt", "Wprowadź nową wyświetlaną nazwę klipu:"),
	                                         QLineEdit::Normal, cur_title, &ok);
	if (ok && !new_title.trimmed().isEmpty()) {
		core::ClipIndexManager::instance().set_display_title(clip_id.toStdString(), new_title.trimmed().toStdString());
	}
}

void ClipLibraryWidget::handle_delete_requested(const QString &clip_id)
{
	auto opt = core::ClipIndexManager::instance().get_clip_by_id(clip_id.toStdString());
	if (!opt) return;

	QString name = QString::fromStdString(opt->display_title.empty() ? opt->file_name : opt->display_title);
	DeleteClipDialog dlg(name, QString::fromStdString(opt->file_path), this);

	if (dlg.exec() == QDialog::Accepted) {
		bool ok = core::ClipIndexManager::instance().delete_clip(clip_id.toStdString());
		if (!ok) {
			QMessageBox::warning(this, tr_text("PlayTape.Clips.DeleteErrorTitle", "Błąd usuwania"), tr_text("PlayTape.Clips.DeleteErrorText", "Nie udało się przenieść pliku do Kosza."));
		}
	}
}

void ClipLibraryWidget::handle_show_folder_requested(const QString &file_path)
{
	QFileInfo fi(file_path);
	QDesktopServices::openUrl(QUrl::fromLocalFile(fi.absolutePath()));
}

void ClipLibraryWidget::handle_copy_path_requested(const QString &file_path)
{
	QGuiApplication::clipboard()->setText(file_path);
}

void ClipLibraryWidget::handle_thumbnail_ready(const std::string &clip_id, const std::string &thumb_path)
{
	for (auto *card : m_card_widgets) {
		if (card && card->clip_id() == clip_id) {
			card->update_thumbnail(QString::fromStdString(thumb_path));
			break;
		}
	}
}

void ClipLibraryWidget::set_smart_clips_unlocked(bool unlocked)
{
	const QString name = tr_text("PlayTape.Clips.SmartClips", "Smart Clips");
	m_cat_smart_btn->setText(unlocked ? name
					  : name + QStringLiteral(" · ") + tr_text("PlayTape.Smart.ExperimentalShort", "eksp."));
	m_cat_smart_btn->setToolTip(unlocked ? QString()
					     : tr_text("PlayTape.Smart.LockedTip",
						       "Funkcja eksperymentalna — włącz w Ustawienia → Smart Clips"));
	m_cat_smart_btn->setEnabled(unlocked);
	if (!unlocked && m_cat_smart_btn->isChecked()) {
		m_cat_all_btn->setChecked(true);
		apply_filters_and_rebuild_grid();
	}
}

bool ClipLibraryWidget::verify_grid_geometries(QString *error_out) const
{
	for (size_t i = 0; i < m_card_widgets.size(); ++i) {
		QString error = size_error(*m_card_widgets[i], i);
		if (error.isEmpty()) error = overlap_error(m_card_widgets, i);
		if (error.isEmpty()) continue;
		if (error_out) *error_out = error;
		return false;
	}
	return true;
}

} // namespace playtape::frontend
