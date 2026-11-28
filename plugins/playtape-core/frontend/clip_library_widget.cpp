#include "clip_library_widget.hpp"
#include "clip_preview_cache.hpp"
#include "delete_clip_dialog.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "../core/hotkey_manager.hpp"
#include "../core/logger.hpp"

#include <obs-frontend-api.h>
#include <util/bmem.h>

#include <QFile>
#include "playtape/logic/grid_layout.hpp"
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
		       "Uruchom grę i zapisz pierwszą powtórkę skrótem %1\nlub kliknij „Zapisz powtórkę” w nagłówku.")
		.arg(key);
}

} // namespace

ClipLibraryWidget::ClipLibraryWidget(QWidget *parent)
	: QWidget(parent)
{
	setObjectName("PlayTapeClipLibrary");
	setAttribute(Qt::WA_StyledBackground, true);
	setStyleSheet("QWidget#PlayTapeClipLibrary { background-color: #0D1017; }");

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

void ClipLibraryWidget::setup_ui()
{
	auto *main_layout = new QVBoxLayout(this);
	main_layout->setContentsMargins(20, 16, 20, 16);
	main_layout->setSpacing(12);

	// Header Bar
	auto *header_row = new QHBoxLayout();
	header_row->setSpacing(10);

	m_title_label = new QLabel(tr_text("PlayTape.Clips.Header", "Biblioteka Nagrań i Klipów"), this);
	m_title_label->setStyleSheet("font-size: 18px; font-weight: 800; color: #FFFFFF; letter-spacing: 0.5px;");
	header_row->addWidget(m_title_label);

	m_count_pill = new QLabel(tr_text("PlayTape.Clips.ShownOf", "Wyświetlane: %1 z %2").arg(0).arg(0), this);
	m_count_pill->setStyleSheet(
		"background-color: rgba(129, 120, 255, 0.15);"
		"color: #8178FF;"
		"border: 1px solid #8178FF;"
		"border-radius: 12px;"
		"padding: 3px 10px;"
		"font-size: 11px;"
		"font-weight: 700;"
	);
	header_row->addWidget(m_count_pill);

	m_size_pill = new QLabel("0 MB", this);
	m_size_pill->setStyleSheet(
		"background-color: #171C27;"
		"color: #B0BACC;"
		"border: 1px solid #2B3545;"
		"border-radius: 12px;"
		"padding: 3px 10px;"
		"font-size: 11px;"
	);
	header_row->addWidget(m_size_pill);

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

	main_layout->addLayout(header_row);

	// Filters & Search Toolbar Card (Two Logical Rows)
	auto *filter_card = new QFrame(this);
	filter_card->setStyleSheet(
		"background-color: #161B26;"
		"border: 1px solid #303847;"
		"border-radius: 12px;"
		"padding: 10px 14px;"
	);
	auto *filter_layout = new QVBoxLayout(filter_card);
	filter_layout->setContentsMargins(4, 4, 4, 4);
	filter_layout->setSpacing(10);

	// Row 1: Search Input + Category Pills
	auto *row1 = new QHBoxLayout();
	row1->setSpacing(10);

	m_search_input = new QLineEdit(filter_card);
	m_search_input->setPlaceholderText(tr_text("PlayTape.Clips.SearchPlaceholder", "Szukaj nagrań (nazwa pliku, gra)..."));
	m_search_input->setClearButtonEnabled(true);
	m_search_input->setMinimumWidth(280);
	m_search_input->setStyleSheet(
		"QLineEdit {"
		"  background-color: #1D2431;"
		"  color: #F5F6FC;"
		"  border: 1px solid #303847;"
		"  border-radius: 8px;"
		"  padding: 7px 12px;"
		"  font-size: 12px;"
		"}"
		"QLineEdit:focus {"
		"  border: 1px solid #8B7BFF;"
		"}"
	);
	connect(m_search_input, &QLineEdit::textChanged, this, &ClipLibraryWidget::on_search_text_changed);
	row1->addWidget(m_search_input, 1);

	// Category Pills Styling
	const QString pill_style =
		"QPushButton {"
		"  background-color: #1D2431;"
		"  border: 1px solid #303847;"
		"  border-radius: 8px;"
		"  color: #B9C2D1;"
		"  padding: 6px 14px;"
		"  font-size: 12px;"
		"  font-weight: 600;"
		"}"
		"QPushButton:hover {"
		"  background-color: #252D3C;"
		"  color: #F5F6FC;"
		"}"
		"QPushButton:checked {"
		"  background-color: rgba(139, 123, 255, 0.18);"
		"  border: 1px solid #8B7BFF;"
		"  color: #8B7BFF;"
		"  font-weight: 700;"
		"}";

	m_cat_all_btn = new QPushButton(tr_text("PlayTape.Clips.CatAll", "Wszystkie"), filter_card);
	m_cat_all_btn->setCheckable(true);
	m_cat_all_btn->setChecked(true);
	m_cat_all_btn->setStyleSheet(pill_style);
	row1->addWidget(m_cat_all_btn);

	m_fav_filter_btn = new QPushButton(tr_text("PlayTape.Clips.FavoritesBtn", "★ Ulubione"), filter_card);
	m_fav_filter_btn->setCheckable(true);
	m_fav_filter_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #1D2431;"
		"  border: 1px solid #303847;"
		"  border-radius: 8px;"
		"  color: #B9C2D1;"
		"  padding: 6px 14px;"
		"  font-size: 12px;"
		"  font-weight: 600;"
		"}"
		"QPushButton:hover { background-color: #252D3C; color: #F5F6FC; }"
		"QPushButton:checked {"
		"  background-color: rgba(240, 184, 97, 0.18);"
		"  border: 1px solid #F0B861;"
		"  color: #F0B861;"
		"  font-weight: 700;"
		"}"
	);
	connect(m_fav_filter_btn, &QPushButton::toggled, this, &ClipLibraryWidget::on_favorites_toggled);
	row1->addWidget(m_fav_filter_btn);

	m_cat_smart_btn = new QPushButton(tr_text("PlayTape.Clips.SmartClips", "⚡ Smart Clips"), filter_card);
	m_cat_smart_btn->setCheckable(true);
	m_cat_smart_btn->setStyleSheet(pill_style);
	row1->addWidget(m_cat_smart_btn);

	m_cat_manual_btn = new QPushButton(tr_text("PlayTape.Clips.ManualReplays", "Ręczne powtórki"), filter_card);
	m_cat_manual_btn->setCheckable(true);
	m_cat_manual_btn->setStyleSheet(pill_style);
	row1->addWidget(m_cat_manual_btn);

	// Connect pill exclusivity and source combo
	auto update_source_pills = [this](int source_mode) {
		m_cat_all_btn->blockSignals(true);
		m_cat_smart_btn->blockSignals(true);
		m_cat_manual_btn->blockSignals(true);
		m_cat_all_btn->setChecked(source_mode == static_cast<int>(core::ClipSourceFilter::All));
		m_cat_smart_btn->setChecked(source_mode == static_cast<int>(core::ClipSourceFilter::SmartOnly));
		m_cat_manual_btn->setChecked(source_mode == static_cast<int>(core::ClipSourceFilter::ManualOnly));
		m_cat_all_btn->blockSignals(false);
		m_cat_smart_btn->blockSignals(false);
		m_cat_manual_btn->blockSignals(false);
		if (m_source_filter_combo && m_source_filter_combo->currentIndex() != source_mode) {
			m_source_filter_combo->setCurrentIndex(source_mode);
		}
	};

	connect(m_cat_all_btn, &QPushButton::clicked, [this, update_source_pills]() {
		update_source_pills(static_cast<int>(core::ClipSourceFilter::All));
		on_source_filter_changed(static_cast<int>(core::ClipSourceFilter::All));
	});
	connect(m_cat_smart_btn, &QPushButton::clicked, [this, update_source_pills]() {
		update_source_pills(static_cast<int>(core::ClipSourceFilter::SmartOnly));
		on_source_filter_changed(static_cast<int>(core::ClipSourceFilter::SmartOnly));
	});
	connect(m_cat_manual_btn, &QPushButton::clicked, [this, update_source_pills]() {
		update_source_pills(static_cast<int>(core::ClipSourceFilter::ManualOnly));
		on_source_filter_changed(static_cast<int>(core::ClipSourceFilter::ManualOnly));
	});

	filter_layout->addLayout(row1);

	// Row 2: Secondary Filters (Game, Date, Sort) + Reset
	auto *row2 = new QHBoxLayout();
	row2->setSpacing(10);

	auto *filter_lbl = new QLabel(tr_text("PlayTape.Clips.Filters", "Filtry:"), filter_card);
	filter_lbl->setStyleSheet("color: #8995A9; font-size: 11px; font-weight: 600;");
	row2->addWidget(filter_lbl);

	// Game Filter Combo
	m_game_filter_combo = new QComboBox(filter_card);
	m_game_filter_combo->addItem(tr_text("PlayTape.Clips.FilterAll", "Wszystkie gry"), "all");
	m_game_filter_combo->setMinimumWidth(150);
	connect(m_game_filter_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ClipLibraryWidget::on_game_filter_changed);
	row2->addWidget(m_game_filter_combo);

	// Hidden source combo for internal state sync
	m_source_filter_combo = new QComboBox(filter_card);
	m_source_filter_combo->addItem(tr_text("PlayTape.Clips.SourceAll", "Wszystkie źródła"), static_cast<int>(core::ClipSourceFilter::All));
	m_source_filter_combo->addItem(tr_text("PlayTape.Clips.SmartClips", "⚡ Smart Clips"), static_cast<int>(core::ClipSourceFilter::SmartOnly));
	m_source_filter_combo->addItem(tr_text("PlayTape.Clips.SourceManual", "Ręczne"), static_cast<int>(core::ClipSourceFilter::ManualOnly));
	m_source_filter_combo->setVisible(false);
	connect(m_source_filter_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ClipLibraryWidget::on_source_filter_changed);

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
	m_reset_filters_btn->setStyleSheet(
		"QPushButton {"
		"  background: transparent;"
		"  border: 1px solid #303847;"
		"  border-radius: 6px;"
		"  color: #8995A9;"
		"  font-size: 11px;"
		"  font-weight: 600;"
		"  padding: 5px 12px;"
		"}"
		"QPushButton:hover {"
		"  background-color: #1D2431;"
		"  color: #F5F6FC;"
		"  border-color: #8B7BFF;"
		"}"
	);
	connect(m_reset_filters_btn, &QPushButton::clicked, this, &ClipLibraryWidget::reset_filters);
	row2->addWidget(m_reset_filters_btn);

	filter_layout->addLayout(row2);

	main_layout->addWidget(filter_card);

	// Scroll Area & Grid Container
	m_scroll_area = new QScrollArea(this);
	m_scroll_area->setWidgetResizable(true);
	m_scroll_area->setFrameShape(QFrame::NoFrame);
	m_scroll_area->setStyleSheet("QScrollArea, QWidget#qt_scrollarea_viewport { background: transparent; border: none; }");

	m_grid_container = new QWidget();

	auto *container_layout = new QVBoxLayout(m_grid_container);
	container_layout->setContentsMargins(0, 0, 8, 0);
	container_layout->setSpacing(16);

	m_grid_layout = new QGridLayout();
	m_grid_layout->setContentsMargins(0, 0, 0, 0);
	m_grid_layout->setSpacing(16);
	m_grid_layout->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
	container_layout->addLayout(m_grid_layout);

	// Empty State Frame
	m_empty_state_frame = new QFrame(m_grid_container);
	m_empty_state_frame->setStyleSheet(
		"background-color: #161B26;"
		"border: 1px dashed #303847;"
		"border-radius: 12px;"
		"padding: 40px 20px;"
	);
	auto *empty_layout = new QVBoxLayout(m_empty_state_frame);
	empty_layout->setSpacing(10);
	empty_layout->setAlignment(Qt::AlignCenter);

	m_empty_state_title = new QLabel(tr_text("PlayTape.Clips.NoneYetTitle", "Nie masz jeszcze nagrań"), m_empty_state_frame);
	m_empty_state_title->setStyleSheet("font-size: 16px; font-weight: 700; color: #FFFFFF;");
	m_empty_state_title->setAlignment(Qt::AlignCenter);
	empty_layout->addWidget(m_empty_state_title);

	m_empty_state_desc = new QLabel(empty_library_hint(), m_empty_state_frame);
	m_empty_state_desc->setStyleSheet("color: #8995A9; font-size: 13px; line-height: 1.5;");
	m_empty_state_desc->setAlignment(Qt::AlignCenter);
	empty_layout->addWidget(m_empty_state_desc);

	m_empty_state_reset_btn = new QPushButton(tr_text("PlayTape.Clips.ResetAndShowAll", "Wyczyść filtry i pokaż wszystkie nagrania"), m_empty_state_frame);
	m_empty_state_reset_btn->setIcon(IconHelper::refresh_icon(14, QColor("#FFFFFF")));
	m_empty_state_reset_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_empty_state_reset_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #8B7BFF;"
		"  color: #FFFFFF;"
		"  font-size: 12px;"
		"  font-weight: 700;"
		"  padding: 8px 18px;"
		"  border-radius: 6px;"
		"  margin-top: 8px;"
		"}"
		"QPushButton:hover {"
		"  background-color: #A095FF;"
		"}"
	);
	m_empty_state_reset_btn->setVisible(false);
	connect(m_empty_state_reset_btn, &QPushButton::clicked, this, &ClipLibraryWidget::reset_filters);
	empty_layout->addWidget(m_empty_state_reset_btn, 0, Qt::AlignCenter);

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

	if (rescan_disk && !rec_path.isEmpty()) {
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
		m_grid_layout->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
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
	m_current_filter.search_query = m_search_input->text().trimmed().toStdString();
	m_current_filter.game_filter = m_game_filter_combo->currentData().toString().toStdString();
	m_current_filter.source_filter = static_cast<core::ClipSourceFilter>(m_source_filter_combo->currentData().toInt());
	m_current_filter.date_filter = static_cast<core::ClipDateFilter>(m_date_filter_combo->currentData().toInt());
	m_current_filter.sort_mode = static_cast<core::ClipSortMode>(m_sort_combo->currentData().toInt());
	m_current_filter.favorites_only = m_fav_filter_btn->isChecked();

	m_matching_clips = core::ClipIndexManager::instance().get_filtered_clips(m_current_filter);

	// Update pills
	size_t total_clips = core::ClipIndexManager::instance().total_clip_count();
	size_t shown_clips = m_matching_clips.size();
	m_count_pill->setText(tr_text("PlayTape.Clips.ShownOf", "Wyświetlane: %1 z %2").arg(shown_clips).arg(total_clips));

	uint64_t total_bytes = core::ClipIndexManager::instance().total_library_size_bytes();
	double total_gb = static_cast<double>(total_bytes) / (1024.0 * 1024.0 * 1024.0);
	if (total_gb >= 0.1) {
		m_size_pill->setText(tr_text("PlayTape.Clips.TotalGB", "Łącznie: %1 GB").arg(total_gb, 0, 'f', 1));
	} else {
		double total_mb = static_cast<double>(total_bytes) / (1024.0 * 1024.0);
		m_size_pill->setText(tr_text("PlayTape.Clips.TotalMB", "Łącznie: %1 MB").arg(total_mb, 0, 'f', 1));
	}

	// Clean out existing card widgets completely
	clear_grid_layout(true);
	m_card_widgets.clear();

	if (m_matching_clips.empty()) {
		m_preview_cache->cancel();
		m_empty_state_frame->setVisible(true);
		m_load_more_btn->setVisible(false);
		if (total_clips == 0) {
			m_empty_state_title->setText(tr_text("PlayTape.Clips.NoneYetTitle", "Nie masz jeszcze nagrań"));
			m_empty_state_desc->setText(empty_library_hint());
			if (m_empty_state_reset_btn) m_empty_state_reset_btn->setVisible(false);
		} else {
			m_empty_state_title->setText(tr_text("PlayTape.Clips.NoMatchTitle", "Nie znaleziono nagrań"));
			m_empty_state_desc->setText(tr_text("PlayTape.Clips.NoMatchText", "Żadne nagranie nie spełnia wprowadzonych kryteriów wyszukiwania lub aktywnych filtrów.\nSpróbuj zmienić zapytanie lub zresetuj aktywne filtry."));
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

		// If thumbnail not yet ready (or its cached file was removed), request generation
		if (meta.thumbnail_path.empty() || !QFile::exists(QString::fromStdString(meta.thumbnail_path))) {
			core::ClipIndexManager::instance().request_thumbnail(meta.id);
		}

		m_card_widgets.push_back(card);
	}

	relayout_grid();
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

	int avail_w = m_scroll_area->viewport()->width();
	if (avail_w <= 0) avail_w = width();

	int card_w = 270;
	int card_h = 275;
	int spacing = 16;
	// L-08a: spread the columns over the whole width (no empty strip on the right).
	const auto fit = logic::fit_grid(avail_w - 4, card_w, spacing, 40);
	int cols = fit.columns;

	// Recreate QGridLayout to completely reset rowCount and row heights
	delete m_grid_layout;
	m_grid_layout = new QGridLayout();
	m_grid_layout->setContentsMargins(0, 0, 0, 0);
	m_grid_layout->setHorizontalSpacing(fit.spacing);
	m_grid_layout->setVerticalSpacing(spacing);
	m_grid_layout->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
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
				header->setStyleSheet("color: #F5F6FC; font-size: 15px; font-weight: 800; padding: 6px 2px 0 2px;");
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
	if (m_source_filter_combo) {
		m_source_filter_combo->blockSignals(true);
		m_source_filter_combo->setCurrentIndex(0);
		m_source_filter_combo->blockSignals(false);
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
	if (m_cat_all_btn) {
		m_cat_all_btn->blockSignals(true);
		m_cat_all_btn->setChecked(true);
		m_cat_all_btn->blockSignals(false);
	}
	if (m_cat_smart_btn) {
		m_cat_smart_btn->blockSignals(true);
		m_cat_smart_btn->setChecked(false);
		m_cat_smart_btn->blockSignals(false);
	}
	if (m_cat_manual_btn) {
		m_cat_manual_btn->blockSignals(true);
		m_cat_manual_btn->setChecked(false);
		m_cat_manual_btn->blockSignals(false);
	}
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

void ClipLibraryWidget::select_source_filter_for_demo(int index)
{
	if (m_source_filter_combo && index >= 0 && index < m_source_filter_combo->count()) {
		m_source_filter_combo->setCurrentIndex(index);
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
	m_count_pill->setText(tr_text("PlayTape.Clips.ShownOf", "Wyświetlane: %1 z %2").arg(0).arg(8));
	m_size_pill->setText(tr_text("PlayTape.Clips.TotalGB", "Łącznie: %1 GB").arg(1.2, 0, 'f', 1));
	m_empty_state_frame->setVisible(true);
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
	m_count_pill->setText(tr_text("PlayTape.Clips.ShownOf", "Wyświetlane: %1 z %2").arg(limit).arg(count));
	m_size_pill->setText(tr_text("PlayTape.Clips.TotalGB", "Łącznie: %1 GB").arg(count * 0.12, 0, 'f', 1));

	m_empty_state_frame->setVisible(false);
	if (m_empty_state_reset_btn) m_empty_state_reset_btn->setVisible(false);
	if (m_load_more_btn) m_load_more_btn->setVisible(count > limit);

	for (int i = 0; i < limit; ++i) {
		const auto &meta = m_matching_clips[i];
		auto *card = new ClipCardWidget(meta, m_grid_container);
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
		if (ra.width() != 270 || ra.height() != 275) {
			if (error_out) {
				*error_out = QString("Card %1 has invalid size %2x%3 (expected 270x275)")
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
