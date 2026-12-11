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

#include <QFile>
#include "playtape/logic/grid_layout.hpp"
#include "playtape/logic/library_selection.hpp"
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
#include <cmath>
#include <utility>

namespace playtape::frontend {

namespace {

// I-01a: empty library hint with the real save hotkey (was a hardcoded "Alt+0").
QString empty_library_hint()
{
	const QString key = QString::fromStdString(
		core::HotkeyManager::instance().get_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay));
	if (key.isEmpty()) {
		return tr_text("PlayTape.Clips.EmptyHintNoKey",
			       "Uruchom grę i kliknij „Zapisz powtórkę” w nagłówku, aby zapisać pierwszy klip.");
	}
	return tr_text("PlayTape.Clips.EmptyHintKey",
		       "Włącz bufor powtórek, a potem zapisz klip skrótem %1.")
		.arg(key);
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

void ClipLibraryWidget::setup_ui()
{
	auto *main_layout = new QVBoxLayout(this);
	main_layout->setContentsMargins(24, 16, 24, 16);
	main_layout->setSpacing(12);

	// Header Bar
	auto *header_row = new QHBoxLayout();
	header_row->setSpacing(10);

	m_title_label = new QLabel(tr_text("PlayTape.Clips.Header", "Biblioteka klipów"), this);
	m_title_label->setObjectName("PlayTapeLibraryHeading");
	auto *heading = new QVBoxLayout();
	heading->setSpacing(2);
	heading->addWidget(m_title_label);
	auto *summary = new QHBoxLayout();
	summary->setSpacing(12);

	m_visible_count_label = new QLabel(tr_text("PlayTape.Clips.ShownOf", "Wyświetlane: %1 z %2").arg(0).arg(0), this);
	m_visible_count_label->setObjectName("PlayTapeLibraryCount");
	summary->addWidget(m_visible_count_label);

	m_size_label = new QLabel("0 MB", this);
	m_size_label->setObjectName("PlayTapeLibrarySize");
	summary->addWidget(m_size_label);
	summary->addStretch();
	heading->addLayout(summary);
	header_row->addLayout(heading);

	header_row->addStretch(1);

	m_refresh_btn = new QPushButton(tr_text("PlayTape.Clips.Refresh", "Odśwież"), this);
	m_refresh_btn->setIcon(IconHelper::refresh_icon(14, QColor("#B0BACC")));
	m_refresh_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_refresh_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_refresh_clicked);
	header_row->addWidget(m_refresh_btn);

	m_open_folder_btn = new QPushButton(tr_text("PlayTape.Clips.OpenRecFolder", "Otwórz folder nagrań"), this);
	m_open_folder_btn->setIcon(IconHelper::folder_icon(14, QColor("#B0BACC")));
	m_open_folder_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_open_folder_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_open_folder_clicked);
	header_row->addWidget(m_open_folder_btn);

	m_select_mode_btn = new QPushButton(tr_text("PlayTape.Clips.SelectMode", "Zaznacz"), this);
	m_select_mode_btn->setObjectName("PlayTapeLibrarySelectMode");
	m_select_mode_btn->setCheckable(true);
	m_select_mode_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_select_mode_btn->setToolTip(
		tr_text("PlayTape.Clips.SelectModeTip", "Zaznacz wiele klipów (Ctrl+klik działa też bez tego trybu)"));
	connect(m_select_mode_btn, &QPushButton::toggled, this, &ClipLibraryWidget::on_selection_mode_toggled);
	header_row->addWidget(m_select_mode_btn);

	main_layout->addLayout(header_row);

	// Filters & Search Toolbar Card (Two Logical Rows)
	auto *filter_card = new QFrame(this);
	filter_card->setObjectName("PlayTapeLibraryFilters");
	auto *filter_layout = new QVBoxLayout(filter_card);
	filter_layout->setContentsMargins(12, 10, 12, 10);
	filter_layout->setSpacing(10);

	// Row 1: Search Input + Category Pills
	auto *row1 = new QHBoxLayout();
	row1->setSpacing(10);

	m_search_input = new QLineEdit(filter_card);
	m_search_input->setPlaceholderText(tr_text("PlayTape.Clips.SearchPlaceholder", "Szukaj nagrań (nazwa pliku, gra)..."));
	m_search_input->setClearButtonEnabled(true);
	m_search_input->setAccessibleName(tr_text("PlayTape.Clips.SearchPlaceholder", "Szukaj klipów"));
	m_search_input->setMinimumWidth(230);
	m_search_input->setObjectName("PlayTapeLibrarySearch");
	connect(m_search_input, &QLineEdit::textChanged, this, &ClipLibraryWidget::on_search_text_changed);
	row1->addWidget(m_search_input, 1);

	m_cat_all_btn = new QPushButton(tr_text("PlayTape.Clips.CatAll", "Wszystkie"), filter_card);
	m_cat_all_btn->setCheckable(true);
	m_cat_all_btn->setChecked(true);
	m_cat_all_btn->setProperty("class", "PlayTapeLibraryCategory");
	row1->addWidget(m_cat_all_btn);

	m_fav_filter_btn = new QPushButton(tr_text("PlayTape.Clips.FavoritesBtn", "★ Ulubione"), filter_card);
	m_fav_filter_btn->setCheckable(true);
	m_fav_filter_btn->setProperty("class", "PlayTapeLibraryCategory");
	connect(m_fav_filter_btn, &QPushButton::toggled, this, &ClipLibraryWidget::on_favorites_toggled);
	row1->addWidget(m_fav_filter_btn);

	m_cat_smart_btn = new QPushButton(tr_text("PlayTape.Clips.SmartClips", "⚡ Smart Clips"), filter_card);
	m_cat_smart_btn->setCheckable(true);
	m_cat_smart_btn->setProperty("class", "PlayTapeLibraryCategory");
	row1->addWidget(m_cat_smart_btn);

	m_cat_manual_btn = new QPushButton(tr_text("PlayTape.Clips.ManualReplays", "Ręczne powtórki"), filter_card);
	m_cat_manual_btn->setCheckable(true);
	m_cat_manual_btn->setProperty("class", "PlayTapeLibraryCategory");
	row1->addWidget(m_cat_manual_btn);

	m_source_group = new QButtonGroup(filter_card);
	m_source_group->addButton(m_cat_all_btn, static_cast<int>(core::ClipSourceFilter::All));
	m_source_group->addButton(m_cat_smart_btn, static_cast<int>(core::ClipSourceFilter::SmartOnly));
	m_source_group->addButton(m_cat_manual_btn, static_cast<int>(core::ClipSourceFilter::ManualOnly));
	connect(m_source_group, &QButtonGroup::idClicked, this, &ClipLibraryWidget::on_source_filter_changed);

	filter_layout->addLayout(row1);
	set_smart_clips_unlocked(Config::instance().data().smart_clips_experimental_ack);

	// Row 2: Secondary Filters (Game, Date, Sort) + Reset
	auto *row2 = new QHBoxLayout();
	row2->setSpacing(10);

	// Game Filter Combo
	m_game_filter_combo = new QComboBox(filter_card);
	m_game_filter_combo->setObjectName("PlayTapeLibraryGameFilter");
	m_game_filter_combo->addItem(tr_text("PlayTape.Clips.FilterAll", "Wszystkie gry"), "all");
	m_game_filter_combo->setMinimumWidth(150);
	connect(m_game_filter_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ClipLibraryWidget::on_game_filter_changed);
	row2->addWidget(m_game_filter_combo);

	// Date Filter Combo
	m_date_filter_combo = new QComboBox(filter_card);
	m_date_filter_combo->addItem(tr_text("PlayTape.Clips.DateAll", "Wszystkie daty"), static_cast<int>(core::ClipDateFilter::All));
	m_date_filter_combo->addItem(tr_text("PlayTape.Clips.DateToday", "Dzisiaj"), static_cast<int>(core::ClipDateFilter::Today));
	m_date_filter_combo->addItem(tr_text("PlayTape.Clips.DateYesterday", "Wczoraj"), static_cast<int>(core::ClipDateFilter::Yesterday));
	m_date_filter_combo->addItem(tr_text("PlayTape.Clips.DateLast7Days", "Ostatnie 7 dni"), static_cast<int>(core::ClipDateFilter::Last7Days));
	m_date_filter_combo->addItem(tr_text("PlayTape.Clips.DateLast30Days", "Ostatnie 30 dni"), static_cast<int>(core::ClipDateFilter::Last30Days));
	m_date_filter_combo->setMinimumWidth(130);
	connect(m_date_filter_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ClipLibraryWidget::on_date_filter_changed);
	row2->addWidget(m_date_filter_combo);

	// Sort Combo
	m_sort_combo = new QComboBox(filter_card);
	m_sort_combo->addItem(tr_text("PlayTape.Clips.SortNewestFirst", "Najnowsze pierwsze"), static_cast<int>(core::ClipSortMode::NewestFirst));
	m_sort_combo->addItem(tr_text("PlayTape.Clips.SortOldestFirst", "Najstarsze pierwsze"), static_cast<int>(core::ClipSortMode::OldestFirst));
	m_sort_combo->addItem(tr_text("PlayTape.Clips.SortDurationDesc", "Najdłuższe"), static_cast<int>(core::ClipSortMode::DurationDesc));
	m_sort_combo->addItem(tr_text("PlayTape.Clips.SortDurationAsc", "Najkrótsze"), static_cast<int>(core::ClipSortMode::DurationAsc));
	m_sort_combo->addItem(tr_text("PlayTape.Clips.SortSizeDesc", "Największe"), static_cast<int>(core::ClipSortMode::SizeDesc));
	m_sort_combo->addItem(tr_text("PlayTape.Clips.SortSizeAsc", "Najmniejsze"), static_cast<int>(core::ClipSortMode::SizeAsc));
	m_sort_combo->addItem(tr_text("PlayTape.Clips.SortTitleAsc", "Nazwa A-Z"), static_cast<int>(core::ClipSortMode::NameAsc));
	m_sort_combo->addItem(tr_text("PlayTape.Clips.SortTitleDesc", "Nazwa Z-A"), static_cast<int>(core::ClipSortMode::NameDesc));
	m_sort_combo->setMinimumWidth(140);
	connect(m_sort_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ClipLibraryWidget::on_sort_mode_changed);
	row2->addWidget(m_sort_combo);

	row2->addStretch(1);

	// Reset Filters Button
	m_reset_filters_btn = new QPushButton(tr_text("PlayTape.Clips.ResetFilters", "Wyczyść filtry"), filter_card);
	m_reset_filters_btn->setIcon(IconHelper::refresh_icon(12, QColor("#8995A9")));
	m_reset_filters_btn->setObjectName("PlayTapeLibraryReset");
	connect(m_reset_filters_btn, &QPushButton::clicked, this, &ClipLibraryWidget::reset_filters);
	row2->addWidget(m_reset_filters_btn);

	filter_layout->addLayout(row2);

	main_layout->addWidget(filter_card);

	// UX-27: one bar for favorites, copying and Recycle Bin actions on the selection.
	m_bulk_bar = new QFrame(this);
	m_bulk_bar->setObjectName("PlayTapeLibraryBulk");
	auto *bulk_layout = new QHBoxLayout(m_bulk_bar);
	bulk_layout->setContentsMargins(12, 8, 12, 8);
	bulk_layout->setSpacing(8);

	m_bulk_count_label = new QLabel(tr_text("PlayTape.Clips.SelectedCount", "Zaznaczono: %1").arg(0), m_bulk_bar);
	m_bulk_count_label->setObjectName("PlayTapeLibraryBulkCount");
	m_bulk_count_label->setStyleSheet("font-weight: 700; color: #E2E8F0;");
	bulk_layout->addWidget(m_bulk_count_label);

	m_bulk_select_all_btn = new QPushButton(tr_text("PlayTape.Clips.SelectAll", "Zaznacz wszystkie"), m_bulk_bar);
	m_bulk_select_all_btn->setObjectName("PlayTapeLibraryBulkSelectAll");
	m_bulk_select_all_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_bulk_select_all_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_bulk_select_all_clicked);
	bulk_layout->addWidget(m_bulk_select_all_btn);

	m_bulk_fav_btn = new QPushButton(tr_text("PlayTape.Clips.BulkFavorite", "Ulubione"), m_bulk_bar);
	m_bulk_fav_btn->setObjectName("PlayTapeLibraryBulkFavorite");
	m_bulk_fav_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_bulk_fav_btn->setToolTip(
		tr_text("PlayTape.Clips.BulkFavoriteTip", "Dodaj zaznaczone do ulubionych lub usuń, jeśli wszystkie są ulubione"));
	connect(m_bulk_fav_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_bulk_favorite_clicked);
	bulk_layout->addWidget(m_bulk_fav_btn);

	m_bulk_copy_btn = new QPushButton(tr_text("PlayTape.Clips.BulkCopyFiles", "Kopiuj pliki"), m_bulk_bar);
	m_bulk_copy_btn->setObjectName("PlayTapeLibraryBulkCopy");
	m_bulk_copy_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_bulk_copy_btn->setToolTip(
		tr_text("PlayTape.Clips.BulkCopyTip", "Skopiuj pliki zaznaczonych klipów (wklej w Discordzie lub folderze)"));
	connect(m_bulk_copy_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_bulk_copy_clicked);
	bulk_layout->addWidget(m_bulk_copy_btn);

	m_bulk_delete_btn = new QPushButton(tr_text("PlayTape.Clips.BulkDelete", "Do Kosza..."), m_bulk_bar);
	m_bulk_delete_btn->setObjectName("PlayTapeLibraryBulkDelete");
	m_bulk_delete_btn->setProperty("class", "PlayTapeDangerBtn");
	m_bulk_delete_btn->setToolTip(
		tr_text("PlayTape.Clips.BulkDeleteTip", "Przenieś zaznaczone klipy do Kosza (nigdy nie usuwa trwale)"));
	connect(m_bulk_delete_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_bulk_delete_clicked);
	bulk_layout->addWidget(m_bulk_delete_btn);

	m_bulk_clear_btn = new QPushButton(tr_text("PlayTape.Clips.BulkClear", "Wyczyść"), m_bulk_bar);
	m_bulk_clear_btn->setObjectName("PlayTapeLibraryBulkClear");
	m_bulk_clear_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_bulk_clear_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_bulk_clear_clicked);
	bulk_layout->addWidget(m_bulk_clear_btn);

	m_bulk_status_label = new QLabel(m_bulk_bar);
	m_bulk_status_label->setObjectName("PlayTapeLibraryBulkStatus");
	m_bulk_status_label->setStyleSheet("color: #94A3B8; font-size: 11px;");
	m_bulk_status_label->setWordWrap(true);
	bulk_layout->addWidget(m_bulk_status_label, 1);

	m_bulk_bar->setVisible(false);
	main_layout->addWidget(m_bulk_bar);

	// Scroll Area & Grid Container
	m_scroll_area = new QScrollArea(this);
	m_scroll_area->setWidgetResizable(true);
	m_scroll_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_scroll_area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_scroll_area->setFrameShape(QFrame::NoFrame);
	m_scroll_area->setStyleSheet("QScrollArea, QWidget#qt_scrollarea_viewport { background: transparent; border: none; }");

	m_grid_container = new QWidget();

	auto *container_layout = new QVBoxLayout(m_grid_container);
	container_layout->setContentsMargins(0, 0, 0, 0);
	container_layout->setSpacing(16);

	m_grid_layout = new QGridLayout();
	m_grid_layout->setContentsMargins(0, 0, 0, 0);
	m_grid_layout->setSpacing(16);
	m_grid_layout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
	container_layout->addLayout(m_grid_layout);

	// Empty State Frame
	m_empty_state_frame = new QFrame(m_grid_container);
	m_empty_state_frame->setObjectName("PlayTapeLibraryEmpty");
	auto *empty_layout = new QVBoxLayout(m_empty_state_frame);
	empty_layout->setSpacing(10);
	empty_layout->setContentsMargins(24, 36, 24, 28);
	empty_layout->setAlignment(Qt::AlignCenter);

	auto *empty_icon = new QLabel(m_empty_state_frame);
	empty_icon->setPixmap(IconHelper::film_icon(24, QColor("#AAA0C1")).pixmap(24, 24));
	empty_layout->addWidget(empty_icon, 0, Qt::AlignHCenter);

	m_empty_state_title = new QLabel(tr_text("PlayTape.Clips.NoneYetTitle", "Nie masz jeszcze nagrań"), m_empty_state_frame);
	m_empty_state_title->setObjectName("PlayTapeLibraryEmptyTitle");
	m_empty_state_title->setAlignment(Qt::AlignCenter);
	empty_layout->addWidget(m_empty_state_title);

	m_empty_state_desc = new QLabel(empty_library_hint(), m_empty_state_frame);
	m_empty_state_desc->setObjectName("PlayTapeLibraryEmptyDescription");
	m_empty_state_desc->setWordWrap(true);
	m_empty_state_desc->setAlignment(Qt::AlignCenter);
	m_empty_state_desc->setMaximumWidth(420);
	empty_layout->addWidget(m_empty_state_desc, 0, Qt::AlignHCenter);

	m_empty_state_reset_btn = new QPushButton(tr_text("PlayTape.Clips.ResetAndShowAll", "Wyczyść filtry i pokaż wszystkie nagrania"), m_empty_state_frame);
	m_empty_state_reset_btn->setIcon(IconHelper::refresh_icon(14, QColor("#FFFFFF")));
	m_empty_state_reset_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_empty_state_reset_btn->setMinimumHeight(38);
	m_empty_state_reset_btn->setVisible(false);
	connect(m_empty_state_reset_btn, &QPushButton::clicked, this, &ClipLibraryWidget::reset_filters);
	empty_layout->addWidget(m_empty_state_reset_btn, 0, Qt::AlignCenter);

	m_empty_state_capture_btn = new QPushButton(tr_text("PlayTape.Clips.OpenCapture", "Przejdź do przechwytywania"), m_empty_state_frame);
	m_empty_state_capture_btn->setObjectName("PlayTapeLibraryOpenCapture");
	m_empty_state_capture_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_empty_state_capture_btn->setMinimumHeight(38);
	connect(m_empty_state_capture_btn, &QPushButton::clicked, this, &ClipLibraryWidget::capture_requested);
	empty_layout->addWidget(m_empty_state_capture_btn, 0, Qt::AlignCenter);

	container_layout->addWidget(m_empty_state_frame);

	// Load More Button
	m_load_more_btn = new QPushButton(tr_text("PlayTape.Clips.LoadMore", "Pokaż więcej nagrań..."), m_grid_container);
	m_load_more_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_load_more_btn->setVisible(false);
	connect(m_load_more_btn, &QPushButton::clicked, [this]() {
		m_visible_limit += 60;
		apply_filters_and_rebuild_grid();
	});
	container_layout->addWidget(m_load_more_btn, 0, Qt::AlignCenter);

	container_layout->addStretch(1);
	m_scroll_area->setWidget(m_grid_container);
	main_layout->addWidget(m_scroll_area, 1);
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

void ClipLibraryWidget::clear_grid_layout(bool delete_widgets)
{
	if (m_grid_layout) {
		QLayoutItem *item = nullptr;
		while ((item = m_grid_layout->takeAt(0)) != nullptr) {
			if (delete_widgets && item->widget()) {
				QWidget *w = item->widget();
				w->hide();
				w->setParent(nullptr);
				delete w;
			}
			delete item;
		}
		delete m_grid_layout;
		m_grid_layout = new QGridLayout();
		m_grid_layout->setContentsMargins(0, 0, 0, 0);
		m_grid_layout->setSpacing(16);
		m_grid_layout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
		auto *container_layout = qobject_cast<QVBoxLayout *>(m_grid_container ? m_grid_container->layout() : nullptr);
		if (container_layout) {
			container_layout->insertLayout(0, m_grid_layout);
		}
	}
	if (delete_widgets && m_grid_container) {
		m_grid_container->setMinimumHeight(0);
	}
}

void ClipLibraryWidget::apply_filters_and_rebuild_grid()
{
	const auto previous_filter = m_current_filter;
	m_current_filter.search_query = m_search_input->text().trimmed().toStdString();
	m_current_filter.game_filter = m_game_filter_combo->currentData().toString().toStdString();
	m_current_filter.source_filter = static_cast<core::ClipSourceFilter>(m_source_group->checkedId());
	m_current_filter.date_filter = static_cast<core::ClipDateFilter>(m_date_filter_combo->currentData().toInt());
	m_current_filter.sort_mode = static_cast<core::ClipSortMode>(m_sort_combo->currentData().toInt());
	m_current_filter.favorites_only = m_fav_filter_btn->isChecked();

	const int revision = ++m_grid_revision;
	const bool same_filter = previous_filter == m_current_filter;
	const int previous_scroll = same_filter ? m_scroll_area->verticalScrollBar()->value() : 0;
	std::string anchor;
	int anchor_offset = 0;
	if (previous_scroll > 0) {
		for (auto *card : m_card_widgets) {
			if (card->geometry().bottom() >= previous_scroll) {
				anchor = card->metadata().id;
				anchor_offset = previous_scroll - card->y();
				break;
			}
		}
	}
	m_matching_clips = core::ClipIndexManager::instance().get_filtered_clips(m_current_filter);
	prune_selection();

	// Update pills
	size_t total_clips = core::ClipIndexManager::instance().total_clip_count();
	size_t shown_clips = m_matching_clips.size();
	m_visible_count_label->setText(tr_text("PlayTape.Clips.ShownOf", "Wyświetlane: %1 z %2").arg(shown_clips).arg(total_clips));

	uint64_t total_bytes = core::ClipIndexManager::instance().total_library_size_bytes();
	double total_gb = static_cast<double>(total_bytes) / (1024.0 * 1024.0 * 1024.0);
	if (total_gb >= 0.1) {
		m_size_label->setText(tr_text("PlayTape.Clips.TotalGB", "Łącznie: %1 GB").arg(total_gb, 0, 'f', 1));
	} else {
		double total_mb = static_cast<double>(total_bytes) / (1024.0 * 1024.0);
		m_size_label->setText(tr_text("PlayTape.Clips.TotalMB", "Łącznie: %1 MB").arg(total_mb, 0, 'f', 1));
	}

	// Clean out existing card widgets completely
	clear_grid_layout(true);
	m_card_widgets.clear();

	m_scroll_area->setVerticalScrollBarPolicy(m_matching_clips.empty() ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAlwaysOn);
	if (m_matching_clips.empty()) {
		m_preview_cache->cancel();
		m_empty_state_frame->setVisible(true);
		m_load_more_btn->setVisible(false);
		m_empty_state_capture_btn->setVisible(total_clips == 0);
		if (total_clips == 0) {
			m_empty_state_title->setText(tr_text("PlayTape.Clips.NoneYetTitle", "Nie masz jeszcze nagrań"));
			m_empty_state_desc->setText(empty_library_hint());
			if (m_empty_state_reset_btn) m_empty_state_reset_btn->setVisible(false);
		} else {
			m_empty_state_title->setText(tr_text("PlayTape.Clips.NoMatchTitle", "Nie znaleziono nagrań"));
			m_empty_state_desc->setText(tr_text("PlayTape.Clips.NoMatchText", "Zmień wyszukiwanie lub wyczyść filtry."));
			if (m_empty_state_reset_btn) m_empty_state_reset_btn->setVisible(true);
		}
		return;
	}

	m_empty_state_frame->setVisible(false);
	if (m_empty_state_reset_btn) m_empty_state_reset_btn->setVisible(false);

	int limit = std::min(static_cast<int>(m_matching_clips.size()), m_visible_limit);
	m_load_more_btn->setVisible(m_matching_clips.size() > static_cast<size_t>(limit));

	for (int i = 0; i < limit; ++i) {
		const auto &meta = m_matching_clips[i];
		auto *card = new ClipCardWidget(meta, m_grid_container);
		connect(card, &ClipCardWidget::play_requested, this, &ClipLibraryWidget::handle_play_requested);
		connect(card, &ClipCardWidget::edit_requested, this, &ClipLibraryWidget::handle_edit_requested);
		connect(card, &ClipCardWidget::favorite_toggled, this, &ClipLibraryWidget::handle_favorite_toggled);
		connect(card, &ClipCardWidget::rename_requested, this, &ClipLibraryWidget::handle_rename_requested);
		connect(card, &ClipCardWidget::delete_requested, this, &ClipLibraryWidget::handle_delete_requested);
		connect(card, &ClipCardWidget::show_in_folder_requested, this, &ClipLibraryWidget::handle_show_folder_requested);
		connect(card, &ClipCardWidget::copy_path_requested, this, &ClipLibraryWidget::handle_copy_path_requested);
		connect(card, &ClipCardWidget::copy_file_requested, this, [](const QString &file_path) {
			// L-10: a file (not text) on the clipboard: Ctrl+V in Discord uploads it, in Explorer copies it.
			auto *mime = new QMimeData();
			mime->setUrls({QUrl::fromLocalFile(file_path)});
			QGuiApplication::clipboard()->setMimeData(mime);
		});
		connect(card, &ClipCardWidget::selection_toggled, this, &ClipLibraryWidget::handle_selection_toggled);
		card->set_selection_mode(m_selection_mode);
		card->set_selected(m_selected_ids.contains(QString::fromStdString(meta.id)));

		// If thumbnail not yet ready (or its cached file was removed), request generation
		if (meta.thumbnail_path.empty() || !QFile::exists(QString::fromStdString(meta.thumbnail_path))) {
			core::ClipIndexManager::instance().request_thumbnail(meta.id);
		}

		m_card_widgets.push_back(card);
	}

	relayout_grid();
	QTimer::singleShot(0, this, [this, revision, anchor, anchor_offset, previous_scroll] {
		if (revision != m_grid_revision) {
			return;
		}
		int value = previous_scroll;
		for (const auto *card : m_card_widgets) {
			if (!anchor.empty() && card->metadata().id == anchor) {
				value = card->y() + anchor_offset;
				break;
			}
		}
		m_scroll_area->verticalScrollBar()->setValue(value);
	});
	prepare_previews();
}

void ClipLibraryWidget::relayout_grid()
{
	if (!m_grid_layout) return;

	// Remove all layout items first
	QLayoutItem *item = nullptr;
	while ((item = m_grid_layout->takeAt(0)) != nullptr) {
		delete item;
	}

	if (m_card_widgets.empty()) {
		if (m_grid_container) {
			m_grid_container->setMinimumHeight(0);
		}
		return;
	}

	const int available_width = m_scroll_area->viewport()->width();
	constexpr int spacing = 16;
	constexpr int min_card_width = 260;
	const int cols = std::min(5, logic::fit_grid(available_width, min_card_width, spacing, spacing).columns);
	const int card_w = std::max(min_card_width, (available_width - spacing * (cols - 1)) / cols);
	for (auto *card : m_card_widgets) {
		card->set_card_width(card_w);
	}
	const int card_h = m_card_widgets.front()->height();

	// Recreate QGridLayout to completely reset rowCount and row heights
	delete m_grid_layout;
	m_grid_layout = new QGridLayout();
	m_grid_layout->setContentsMargins(0, 0, 0, 0);
	m_grid_layout->setHorizontalSpacing(spacing);
	m_grid_layout->setVerticalSpacing(spacing);
	m_grid_layout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
	auto *container_layout = qobject_cast<QVBoxLayout *>(m_grid_container ? m_grid_container->layout() : nullptr);
	if (container_layout) {
		container_layout->insertLayout(0, m_grid_layout);
	}

	for (int c = 0; c < cols; ++c) {
		m_grid_layout->setColumnMinimumWidth(c, card_w);
	}

	// L-08b: when sorted by date, start a new row with a section header for each day group.
	for (const auto &header : m_group_headers) {
		if (header) {
			header->hide();
			header->deleteLater();
		}
	}
	m_group_headers.clear();
	const int sort_mode = m_sort_combo ? m_sort_combo->currentData().toInt() : -1;
	const bool group_by_date = sort_mode == static_cast<int>(core::ClipSortMode::NewestFirst) ||
				   sort_mode == static_cast<int>(core::ClipSortMode::OldestFirst);
	const QDate today = QDate::currentDate();
	const int header_h = 34;

	int row = 0;
	int col = 0;
	int card_rows = 0;
	int header_rows = 0;
	int last_group = -1;
	for (size_t i = 0; i < m_card_widgets.size(); ++i) {
		if (group_by_date) {
			const QDate day = QDateTime::fromSecsSinceEpoch(m_card_widgets[i]->metadata().created_at).date();
			const int group = static_cast<int>(logic::date_group_for_days_ago(day.daysTo(today)));
			if (group != last_group) {
				if (col != 0) {
					++row;
					col = 0;
				}
				static const char *keys[] = {"PlayTape.Clips.GroupToday", "PlayTape.Clips.GroupYesterday",
							     "PlayTape.Clips.GroupWeek", "PlayTape.Clips.GroupMonth",
							     "PlayTape.Clips.GroupOlder"};
				static const char *fallbacks[] = {"Dziś", "Wczoraj", "Ostatnie 7 dni", "Ostatnie 30 dni",
								  "Wcześniej"};
				auto *header = new QLabel(tr_text(keys[group], fallbacks[group]), m_grid_container);
				header->setObjectName("PlayTapeLibraryDate");
				header->setFixedHeight(header_h);
				m_grid_layout->addWidget(header, row, 0, 1, cols, Qt::AlignLeft | Qt::AlignBottom);
				m_grid_layout->setRowMinimumHeight(row, header_h);
				m_group_headers.push_back(header);
				++header_rows;
				++row;
				last_group = group;
			}
		}
		if (col == 0) {
			m_grid_layout->setRowMinimumHeight(row, card_h);
			++card_rows;
		}
		m_grid_layout->addWidget(m_card_widgets[i], row, col, Qt::AlignTop | Qt::AlignLeft);
		if (++col >= cols) {
			col = 0;
			++row;
		}
	}
	const int rows = card_rows + header_rows;

	int total_h = card_rows * card_h + header_rows * header_h + std::max(0, rows - 1) * spacing + 60;
	m_grid_container->setMinimumHeight(total_h);
	m_grid_container->updateGeometry();
	m_grid_layout->activate();
}

void ClipLibraryWidget::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	if (!m_card_widgets.empty()) {
		relayout_grid();
	}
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
	if (m_search_input) {
		m_search_input->blockSignals(true);
		m_search_input->clear();
		m_search_input->blockSignals(false);
	}
	if (m_game_filter_combo) {
		m_game_filter_combo->blockSignals(true);
		m_game_filter_combo->setCurrentIndex(0);
		m_game_filter_combo->blockSignals(false);
	}
	if (m_date_filter_combo) {
		m_date_filter_combo->blockSignals(true);
		m_date_filter_combo->setCurrentIndex(0);
		m_date_filter_combo->blockSignals(false);
	}
	if (m_sort_combo) {
		m_sort_combo->blockSignals(true);
		m_sort_combo->setCurrentIndex(0);
		m_sort_combo->blockSignals(false);
	}
	if (m_fav_filter_btn) {
		m_fav_filter_btn->blockSignals(true);
		m_fav_filter_btn->setChecked(false);
		m_fav_filter_btn->blockSignals(false);
	}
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
		bool ok = core::ClipIndexManager::instance().delete_clip(clip_id.toStdString(), true);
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

void ClipLibraryWidget::set_selection_mode(bool enabled)
{
	if (m_selection_mode != enabled) {
		m_selection_mode = enabled;
		if (!enabled) {
			m_selected_ids.clear();
		}
		for (auto *card : m_card_widgets) {
			if (card) {
				card->set_selection_mode(enabled);
				if (!enabled) {
					card->set_selected(false);
				}
			}
		}
	}
	if (m_select_mode_btn && m_select_mode_btn->isChecked() != enabled) {
		const QSignalBlocker blocker(m_select_mode_btn);
		m_select_mode_btn->setChecked(enabled);
	}
	if (m_bulk_bar) {
		m_bulk_bar->setVisible(enabled);
	}
	if (enabled && m_bulk_status_label && m_bulk_status_label->text().isEmpty()) {
		m_bulk_status_label->setText(
			tr_text("PlayTape.Clips.BulkHint", "Ctrl+klik lub „Zaznacz wszystkie”."));
	}
	update_bulk_actions();
}

void ClipLibraryWidget::handle_selection_toggled(const QString &clip_id, bool selected)
{
	if (!m_selection_mode) {
		set_selection_mode(true);
	}
	if (selected) {
		m_selected_ids.insert(clip_id);
	} else {
		m_selected_ids.remove(clip_id);
	}
	for (auto *card : m_card_widgets) {
		if (card && QString::fromStdString(card->clip_id()) == clip_id) {
			card->set_selected(selected);
			break;
		}
	}
	if (m_bulk_status_label) {
		m_bulk_status_label->clear();
	}
	update_bulk_actions();
}

void ClipLibraryWidget::on_selection_mode_toggled(bool enabled)
{
	set_selection_mode(enabled);
}

void ClipLibraryWidget::on_bulk_select_all_clicked()
{
	if (!m_selection_mode) {
		set_selection_mode(true);
	}
	m_selected_ids.clear();
	for (const auto &clip : m_matching_clips) {
		m_selected_ids.insert(QString::fromStdString(clip.id));
	}
	for (auto *card : m_card_widgets) {
		if (card) {
			card->set_selected(m_selected_ids.contains(QString::fromStdString(card->clip_id())));
		}
	}
	if (m_bulk_status_label) {
		m_bulk_status_label->clear();
	}
	update_bulk_actions();
}

void ClipLibraryWidget::on_bulk_clear_clicked()
{
	m_selected_ids.clear();
	for (auto *card : m_card_widgets) {
		if (card) {
			card->set_selected(false);
		}
	}
	if (m_bulk_status_label) {
		m_bulk_status_label->setText(
			tr_text("PlayTape.Clips.BulkHint", "Ctrl+klik lub „Zaznacz wszystkie”."));
	}
	update_bulk_actions();
}

void ClipLibraryWidget::prune_selection()
{
	if (m_selected_ids.isEmpty()) {
		update_bulk_actions();
		return;
	}
	QSet<QString> visible;
	for (const auto &clip : m_matching_clips) {
		visible.insert(QString::fromStdString(clip.id));
	}
	m_selected_ids.intersect(visible);
	update_bulk_actions();
}

void ClipLibraryWidget::update_bulk_actions()
{
	if (!m_bulk_bar || !m_bulk_count_label) {
		return;
	}
	const int count = static_cast<int>(m_selected_ids.size());
	m_bulk_count_label->setText(tr_text("PlayTape.Clips.SelectedCount", "Zaznaczono: %1").arg(count));
	const bool has_selection = count > 0;
	if (m_bulk_fav_btn) m_bulk_fav_btn->setEnabled(has_selection);
	if (m_bulk_copy_btn) m_bulk_copy_btn->setEnabled(has_selection);
	if (m_bulk_delete_btn) m_bulk_delete_btn->setEnabled(has_selection);
	if (m_bulk_clear_btn) m_bulk_clear_btn->setEnabled(m_selection_mode);
	if (m_bulk_select_all_btn) m_bulk_select_all_btn->setEnabled(!m_matching_clips.empty());
	m_bulk_bar->setVisible(m_selection_mode);
}

int ClipLibraryWidget::set_favorite_selected_for_demo(bool favorite)
{
	std::vector<std::string> ids;
	ids.reserve(static_cast<size_t>(m_selected_ids.size()));
	for (const auto &id : m_selected_ids) {
		if (core::ClipIndexManager::instance().get_clip_by_id(id.toStdString())) {
			ids.push_back(id.toStdString());
		}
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
	for (const auto &id : m_selected_ids) {
		if (auto clip = core::ClipIndexManager::instance().get_clip_by_id(id.toStdString())) {
			favorites.push_back(clip->is_favorite);
		}
	}
	if (favorites.empty()) {
		return;
	}
	const bool target = logic::bulk_favorite_target(favorites);
	set_favorite_selected_for_demo(target);
}

int ClipLibraryWidget::copy_selected_files()
{
	QList<QUrl> urls;
	int missing = 0;
	for (const auto &id : m_selected_ids) {
		auto clip = core::ClipIndexManager::instance().get_clip_by_id(id.toStdString());
		if (!clip) {
			++missing;
			continue;
		}
		const QString path = QString::fromStdString(clip->file_path);
		if (!QFileInfo::exists(path)) {
			++missing;
			continue;
		}
		urls.append(QUrl::fromLocalFile(path));
	}
	if (!urls.isEmpty()) {
		auto *mime = new QMimeData();
		mime->setUrls(urls);
		QGuiApplication::clipboard()->setMimeData(mime);
	}
	if (m_bulk_status_label) {
		m_bulk_status_label->setText(
			tr_text("PlayTape.Clips.BulkCopyDone", "Skopiowano pliki: %1 (pominięto: %2)")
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

void ClipLibraryWidget::on_bulk_delete_clicked()
{
	if (m_selected_ids.isEmpty()) {
		return;
	}

	std::vector<logic::LibrarySelectionEntry> entries;
	for (const auto &id : m_selected_ids) {
		auto clip = core::ClipIndexManager::instance().get_clip_by_id(id.toStdString());
		if (!clip) {
			continue;
		}
		logic::LibrarySelectionEntry entry;
		entry.id = clip->id;
		entry.size_bytes = clip->file_size_bytes;
		entry.file_exists = QFileInfo::exists(QString::fromStdString(clip->file_path));
		entry.recycle_bin_accepts =
			entry.file_exists &&
			core::ClipIndexManager::recycle_bin_accepts(clip->file_path, clip->file_size_bytes);
		entries.push_back(entry);
	}
	const auto plan = logic::plan_library_bulk_delete(entries);
	if (plan.empty()) {
		m_bulk_status_label->setText(
			tr_text("PlayTape.Clips.BulkDeleteNothing", "Nie ma czego przenieść do Kosza."));
		return;
	}

	const int total = static_cast<int>(plan.deletable_ids.size() + plan.missing_ids.size() +
					   plan.not_recyclable_ids.size());
	const auto answer = QMessageBox::question(
		this, tr_text("PlayTape.Clips.BulkDeleteTitle", "Przenieść do Kosza?"),
		tr_text("PlayTape.Clips.BulkDeleteText",
			"Przenieść %1 klipów do Kosza?\nPliki trafią do Kosza systemowego; PlayTape nie usuwa ich trwale.")
			.arg(total),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
	if (answer != QMessageBox::Yes) {
		return;
	}

	std::vector<std::string> failed;
	const int moved = core::ClipIndexManager::instance().delete_clips(plan.deletable_ids, &failed);

	QSet<QString> keep;
	for (const auto &id : plan.missing_ids) keep.insert(QString::fromStdString(id));
	for (const auto &id : plan.not_recyclable_ids) keep.insert(QString::fromStdString(id));
	for (const auto &id : failed) keep.insert(QString::fromStdString(id));
	m_selected_ids = keep;
	for (auto *card : m_card_widgets) {
		if (card) {
			card->set_selected(m_selected_ids.contains(QString::fromStdString(card->clip_id())));
		}
	}

	const int skipped = static_cast<int>(plan.missing_ids.size() + plan.not_recyclable_ids.size() + failed.size());
	m_bulk_status_label->setText(
		tr_text("PlayTape.Clips.BulkDeleteDone", "Przeniesiono do Kosza: %1. Pominięto: %2.")
			.arg(moved)
			.arg(skipped));
	update_bulk_actions();
}

void ClipLibraryWidget::set_selection_mode_for_demo(bool enabled)
{
	set_selection_mode(enabled);
}

void ClipLibraryWidget::select_all_matching_for_demo()
{
	on_bulk_select_all_clicked();
}

void ClipLibraryWidget::set_search_query_for_demo(const QString &text)
{
	if (m_search_input) {
		m_search_input->setText(text);
	}
}

void ClipLibraryWidget::toggle_favorites_for_demo(bool checked)
{
	if (m_fav_filter_btn) {
		m_fav_filter_btn->setChecked(checked);
		on_favorites_toggled(checked);
	}
}

void ClipLibraryWidget::select_game_filter_for_demo(int index)
{
	if (m_game_filter_combo && index >= 0 && index < m_game_filter_combo->count()) {
		m_game_filter_combo->setCurrentIndex(index);
	}
}

void ClipLibraryWidget::set_smart_clips_unlocked(bool unlocked)
{
	const QString name = tr_text("PlayTape.Clips.SmartClips", "⚡ Smart Clips");
	m_cat_smart_btn->setText(unlocked ? name
					  : name + QStringLiteral(" (") +
						    tr_text("PlayTape.Smart.ExperimentalShort", "eksp.") + QLatin1Char(')'));
	m_cat_smart_btn->setToolTip(unlocked ? QString()
					     : tr_text("PlayTape.Smart.LockedTip",
						       "Funkcja eksperymentalna — włącz w Ustawienia → Smart Clips"));
	m_cat_smart_btn->setEnabled(unlocked);
	if (!unlocked && m_cat_smart_btn->isChecked()) {
		m_cat_all_btn->setChecked(true);
		apply_filters_and_rebuild_grid();
	}
}

void ClipLibraryWidget::select_source_filter_for_demo(int index)
{
	constexpr core::ClipSourceFilter sources[] = {
		core::ClipSourceFilter::All, core::ClipSourceFilter::SmartOnly, core::ClipSourceFilter::ManualOnly,
	};
	if (index >= 0 && index < 3) {
		const int id = static_cast<int>(sources[index]);
		m_source_group->button(id)->setChecked(true);
		on_source_filter_changed(id);
	}
}

void ClipLibraryWidget::show_search_no_results_state_for_demo(const QString &query)
{
	clear_grid_layout(true);
	m_card_widgets.clear();
	m_matching_clips.clear();
	if (m_search_input) {
		m_search_input->blockSignals(true);
		m_search_input->setText(query);
		m_search_input->blockSignals(false);
	}
	m_visible_count_label->setText(tr_text("PlayTape.Clips.ShownOf", "Wyświetlane: %1 z %2").arg(0).arg(8));
	m_size_label->setText(tr_text("PlayTape.Clips.TotalGB", "Łącznie: %1 GB").arg(1.2, 0, 'f', 1));
	m_empty_state_frame->setVisible(true);
	m_empty_state_capture_btn->hide();
	m_empty_state_title->setText(tr_text("PlayTape.Clips.NoMatchTitle", "Nie znaleziono nagrań"));
	m_empty_state_desc->setText(tr_text("PlayTape.Clips.NoMatchText", "Żadne nagranie nie spełnia wprowadzonych kryteriów wyszukiwania lub aktywnych filtrów.\nSpróbuj zmienić zapytanie lub zresetuj aktywne filtry."));
	if (m_empty_state_reset_btn) m_empty_state_reset_btn->setVisible(true);
	if (m_load_more_btn) m_load_more_btn->setVisible(false);
	if (m_grid_container) m_grid_container->setMinimumHeight(0);
}

void ClipLibraryWidget::populate_fixture_clips_for_demo(int count)
{
	clear_grid_layout(true);
	m_card_widgets.clear();
	m_matching_clips.clear();

	std::vector<std::string> games = {"Counter-Strike 2", "League of Legends", "Cyberpunk 2077", "Valorant", "Apex Legends"};
	std::vector<std::string> events = {"Ace 5K", "Triple Kill", "Clutch 1v3", "Baron Steal", "Dragon Steal", "Headshot Combo"};

	m_matching_clips.reserve(count);
	for (int i = 0; i < count; ++i) {
		core::ClipMetadata m;
		m.id = "demo_clip_" + std::to_string(i + 1);
		m.game_name = games[i % games.size()];
		m.file_name = m.game_name + "_Highlight_" + std::to_string(i + 1) + ".mp4";
		m.display_title = m.game_name + " — " + events[i % events.size()];
		m.file_path = "C:\\Users\\erykz\\Videos\\PlayTape\\" + m.file_name;
		m.duration_seconds = 15.0 + (i % 45);
		m.file_size_bytes = 1024ULL * 1024ULL * (45 + (i * 12) % 350);
		m.width = 1920;
		m.height = 1080;
		m.fps = 60;
		m.video_codec = "av1";
		m.is_favorite = (i % 4 == 0);
		m.is_smart_clip = (i % 2 == 1);
		if (m.is_smart_clip) {
			m.smart_event_type = events[i % events.size()];
			m.smart_event_description = "Automatycznie wykryte zdarzenie gry";
		}
		m_matching_clips.push_back(m);
	}

	int limit = std::min(count, m_visible_limit);
	m_visible_count_label->setText(tr_text("PlayTape.Clips.ShownOf", "Wyświetlane: %1 z %2").arg(limit).arg(count));
	m_size_label->setText(tr_text("PlayTape.Clips.TotalGB", "Łącznie: %1 GB").arg(count * 0.12, 0, 'f', 1));

	m_empty_state_frame->setVisible(false);
	if (m_empty_state_reset_btn) m_empty_state_reset_btn->setVisible(false);
	if (m_load_more_btn) m_load_more_btn->setVisible(count > limit);

	for (int i = 0; i < limit; ++i) {
		const auto &meta = m_matching_clips[i];
		auto *card = new ClipCardWidget(meta, m_grid_container);
		card->set_selection_mode(m_selection_mode);
		card->set_selected(m_selected_ids.contains(QString::fromStdString(meta.id)));
		m_card_widgets.push_back(card);
	}

	relayout_grid();
}

bool ClipLibraryWidget::verify_grid_geometries(QString *error_out) const
{
	if (m_card_widgets.empty()) return true;

	for (size_t i = 0; i < m_card_widgets.size(); ++i) {
		const auto *card_a = m_card_widgets[i];
		QRect ra = card_a->geometry();
		if (ra.size() != card_a->sizeHint()) {
			if (error_out) {
				*error_out = QString("Card %1 has invalid size %2x%3")
					.arg(i).arg(ra.width()).arg(ra.height());
			}
			return false;
		}

		for (size_t j = i + 1; j < m_card_widgets.size(); ++j) {
			const auto *card_b = m_card_widgets[j];
			QRect rb = card_b->geometry();
			if (ra.intersects(rb)) {
				if (error_out) {
					*error_out = QString("Overlapping cards detected: Card %1 (%2,%3 %4x%5) intersects Card %6 (%7,%8 %9x%10)")
						.arg(i).arg(ra.x()).arg(ra.y()).arg(ra.width()).arg(ra.height())
						.arg(j).arg(rb.x()).arg(rb.y()).arg(rb.width()).arg(rb.height());
				}
				return false;
			}
		}
	}
	return true;
}

} // namespace playtape::frontend
