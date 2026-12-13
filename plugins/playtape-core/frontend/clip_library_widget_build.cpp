// QA-11a: construction of the clip library UI (header, filters, bulk bar, grid area, empty state).

#include "clip_library_widget.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "../core/config.hpp"
#include "../core/hotkey_manager.hpp"

#include <QButtonGroup>
#include <QFrame>
#include <QLabel>
#include <QScrollArea>
#include <QStackedWidget>
#include <QToolButton>

namespace playtape::frontend {

namespace {

QPushButton *make_button(const QString &text, QWidget *parent, const char *css_class)
{
	auto *button = new QPushButton(text, parent);
	if (css_class) button->setProperty("class", css_class);
	return button;
}

QPushButton *make_category_button(const QString &text, QWidget *parent)
{
	auto *button = make_button(text, parent, "PlayTapeLibraryCategory");
	button->setCheckable(true);
	return button;
}

struct BulkButtonSpec {
	QString text;
	const char *object_name;
	const char *css_class;
	QString tooltip;
};

QPushButton *make_bulk_button(const BulkButtonSpec &spec, QWidget *bar)
{
	auto *button = make_button(spec.text, bar, spec.css_class);
	button->setObjectName(spec.object_name);
	if (!spec.tooltip.isEmpty()) button->setToolTip(spec.tooltip);
	return button;
}

QPushButton *make_empty_state_button(const QString &text, QWidget *parent)
{
	auto *button = make_button(text, parent, "PlayTapePrimaryBtn");
	button->setMinimumHeight(38);
	return button;
}

void add_item(QComboBox *combo, const QString &text, int data)
{
	combo->addItem(text, data);
}

} // namespace

QString clip_library_empty_hint()
{
	const QString key = QString::fromStdString(
		core::HotkeyManager::instance().get_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay));
	if (key.isEmpty()) {
		return tr_text("PlayTape.Clips.EmptyHintNoKey",
			       "Uruchom grę i kliknij „Zapisz powtórkę” w nagłówku, aby zapisać pierwszy klip.");
	}
	return tr_text("PlayTape.Clips.EmptyHintKey", "Włącz bufor powtórek, a potem zapisz klip skrótem %1.").arg(key);
}

void ClipLibraryWidget::setup_ui()
{
	auto *main_layout = new QVBoxLayout(this);
	main_layout->setContentsMargins(24, 16, 24, 16);
	main_layout->setSpacing(12);

	build_header(main_layout);
	build_filter_card(main_layout);
	build_bulk_bar(main_layout);
	build_grid_area(main_layout);
}

QVBoxLayout *ClipLibraryWidget::build_title_block()
{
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
	return heading;
}

void ClipLibraryWidget::build_header(QVBoxLayout *root)
{
	auto *row = new QHBoxLayout();
	row->setSpacing(10);
	row->addLayout(build_title_block());
	row->addStretch(1);

	m_refresh_btn = make_button(tr_text("PlayTape.Clips.Refresh", "Odśwież"), this, "PlayTapeSecondaryBtn");
	m_refresh_btn->setIcon(IconHelper::refresh_icon(14, QColor("#B0BACC")));
	connect(m_refresh_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_refresh_clicked);
	row->addWidget(m_refresh_btn);

	m_open_folder_btn =
		make_button(tr_text("PlayTape.Clips.OpenRecFolder", "Otwórz folder nagrań"), this, "PlayTapeSecondaryBtn");
	m_open_folder_btn->setIcon(IconHelper::folder_icon(14, QColor("#B0BACC")));
	connect(m_open_folder_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_open_folder_clicked);
	row->addWidget(m_open_folder_btn);

	m_select_mode_btn = make_button(tr_text("PlayTape.Clips.SelectMode", "Zaznacz"), this, "PlayTapeSecondaryBtn");
	m_select_mode_btn->setObjectName("PlayTapeLibrarySelectMode");
	m_select_mode_btn->setCheckable(true);
	m_select_mode_btn->setToolTip(
		tr_text("PlayTape.Clips.SelectModeTip", "Zaznacz wiele klipów (Ctrl+klik działa też bez tego trybu)"));
	connect(m_select_mode_btn, &QPushButton::toggled, this, &ClipLibraryWidget::on_selection_mode_toggled);
	row->addWidget(m_select_mode_btn);

	// AP-04b: grid/list view toggle (grid remains the default for players).
	m_view_mode_group = new QButtonGroup(this);
	m_view_mode_group->setObjectName("PlayTapeLibraryViewModeGroup");
	m_view_grid_btn = new QToolButton(this);
	m_view_grid_btn->setObjectName("PlayTapeLibraryViewGrid");
	m_view_grid_btn->setIcon(IconHelper::grid_icon(16, QColor("#B79CFF")));
	m_view_grid_btn->setIconSize(QSize(16, 16));
	m_view_grid_btn->setFixedSize(34, 30);
	m_view_grid_btn->setCheckable(true);
	m_view_grid_btn->setChecked(true);
	m_view_grid_btn->setProperty("class", "PlayTapeViewToggle");
	m_view_grid_btn->setToolTip(tr_text("PlayTape.Clips.ViewGrid", "Widok siatki"));
	m_view_grid_btn->setAccessibleName(m_view_grid_btn->toolTip());
	m_view_mode_group->addButton(m_view_grid_btn, 0);
	row->addWidget(m_view_grid_btn);
	m_view_list_btn = new QToolButton(this);
	m_view_list_btn->setObjectName("PlayTapeLibraryViewList");
	m_view_list_btn->setIcon(IconHelper::list_icon(16, QColor("#B79CFF")));
	m_view_list_btn->setIconSize(QSize(16, 16));
	m_view_list_btn->setFixedSize(34, 30);
	m_view_list_btn->setCheckable(true);
	m_view_list_btn->setProperty("class", "PlayTapeViewToggle");
	m_view_list_btn->setToolTip(tr_text("PlayTape.Clips.ViewList", "Widok listy"));
	m_view_list_btn->setAccessibleName(m_view_list_btn->toolTip());
	m_view_mode_group->addButton(m_view_list_btn, 1);
	row->addWidget(m_view_list_btn);
	connect(m_view_mode_group, &QButtonGroup::idClicked, this, &ClipLibraryWidget::on_view_mode_changed);

	root->addLayout(row);
}

// Row 1 of the filter card: search input + category pills.
QHBoxLayout *ClipLibraryWidget::build_category_row(QWidget *parent)
{
	auto *row = new QHBoxLayout();
	row->setSpacing(10);

	m_search_input = new QLineEdit(parent);
	m_search_input->setPlaceholderText(tr_text("PlayTape.Clips.SearchPlaceholder", "Szukaj nagrań (nazwa pliku, gra)..."));
	m_search_input->setClearButtonEnabled(true);
	m_search_input->setAccessibleName(tr_text("PlayTape.Clips.SearchPlaceholder", "Szukaj klipów"));
	m_search_input->setMinimumWidth(230);
	m_search_input->setObjectName("PlayTapeLibrarySearch");
	connect(m_search_input, &QLineEdit::textChanged, this, &ClipLibraryWidget::on_search_text_changed);
	row->addWidget(m_search_input, 1);

	m_cat_all_btn = make_category_button(tr_text("PlayTape.Clips.CatAll", "Wszystkie"), parent);
	m_cat_all_btn->setChecked(true);
	m_fav_filter_btn = make_category_button(tr_text("PlayTape.Clips.FavoritesBtn", "★ Ulubione"), parent);
	connect(m_fav_filter_btn, &QPushButton::toggled, this, &ClipLibraryWidget::on_favorites_toggled);
	m_cat_smart_btn = make_category_button(tr_text("PlayTape.Clips.SmartClips", "⚡ Smart Clips"), parent);
	m_cat_manual_btn = make_category_button(tr_text("PlayTape.Clips.ManualReplays", "Ręczne powtórki"), parent);
	for (auto *button : {m_cat_all_btn, m_fav_filter_btn, m_cat_smart_btn, m_cat_manual_btn}) {
		row->addWidget(button);
	}

	m_source_group = new QButtonGroup(parent);
	m_source_group->setObjectName("PlayTapeLibrarySourceGroup");
	m_source_group->addButton(m_cat_all_btn, static_cast<int>(core::ClipSourceFilter::All));
	m_source_group->addButton(m_cat_smart_btn, static_cast<int>(core::ClipSourceFilter::SmartOnly));
	m_source_group->addButton(m_cat_manual_btn, static_cast<int>(core::ClipSourceFilter::ManualOnly));
	connect(m_source_group, &QButtonGroup::idClicked, this, &ClipLibraryWidget::on_source_filter_changed);
	return row;
}

// Row 2 of the filter card: game, date and sort combos + reset.
QHBoxLayout *ClipLibraryWidget::build_secondary_filter_row(QWidget *parent)
{
	auto *row = new QHBoxLayout();
	row->setSpacing(10);

	m_game_filter_combo = new QComboBox(parent);
	m_game_filter_combo->setObjectName("PlayTapeLibraryGameFilter");
	m_game_filter_combo->addItem(tr_text("PlayTape.Clips.FilterAll", "Wszystkie gry"), "all");
	m_game_filter_combo->setMinimumWidth(150);
	connect(m_game_filter_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&ClipLibraryWidget::on_game_filter_changed);
	row->addWidget(m_game_filter_combo);

	m_date_filter_combo = new QComboBox(parent);
	add_item(m_date_filter_combo, tr_text("PlayTape.Clips.DateAll", "Wszystkie daty"), static_cast<int>(core::ClipDateFilter::All));
	add_item(m_date_filter_combo, tr_text("PlayTape.Clips.DateToday", "Dzisiaj"), static_cast<int>(core::ClipDateFilter::Today));
	add_item(m_date_filter_combo, tr_text("PlayTape.Clips.DateYesterday", "Wczoraj"), static_cast<int>(core::ClipDateFilter::Yesterday));
	add_item(m_date_filter_combo, tr_text("PlayTape.Clips.DateLast7Days", "Ostatnie 7 dni"), static_cast<int>(core::ClipDateFilter::Last7Days));
	add_item(m_date_filter_combo, tr_text("PlayTape.Clips.DateLast30Days", "Ostatnie 30 dni"), static_cast<int>(core::ClipDateFilter::Last30Days));
	m_date_filter_combo->setMinimumWidth(130);
	connect(m_date_filter_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&ClipLibraryWidget::on_date_filter_changed);
	row->addWidget(m_date_filter_combo);

	m_sort_combo = new QComboBox(parent);
	add_item(m_sort_combo, tr_text("PlayTape.Clips.SortNewestFirst", "Najnowsze pierwsze"), static_cast<int>(core::ClipSortMode::NewestFirst));
	add_item(m_sort_combo, tr_text("PlayTape.Clips.SortOldestFirst", "Najstarsze pierwsze"), static_cast<int>(core::ClipSortMode::OldestFirst));
	add_item(m_sort_combo, tr_text("PlayTape.Clips.SortDurationDesc", "Najdłuższe"), static_cast<int>(core::ClipSortMode::DurationDesc));
	add_item(m_sort_combo, tr_text("PlayTape.Clips.SortDurationAsc", "Najkrótsze"), static_cast<int>(core::ClipSortMode::DurationAsc));
	add_item(m_sort_combo, tr_text("PlayTape.Clips.SortSizeDesc", "Największe"), static_cast<int>(core::ClipSortMode::SizeDesc));
	add_item(m_sort_combo, tr_text("PlayTape.Clips.SortSizeAsc", "Najmniejsze"), static_cast<int>(core::ClipSortMode::SizeAsc));
	add_item(m_sort_combo, tr_text("PlayTape.Clips.SortTitleAsc", "Nazwa A-Z"), static_cast<int>(core::ClipSortMode::NameAsc));
	add_item(m_sort_combo, tr_text("PlayTape.Clips.SortTitleDesc", "Nazwa Z-A"), static_cast<int>(core::ClipSortMode::NameDesc));
	m_sort_combo->setMinimumWidth(140);
	connect(m_sort_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&ClipLibraryWidget::on_sort_mode_changed);
	row->addWidget(m_sort_combo);

	row->addStretch(1);

	m_reset_filters_btn = new QPushButton(tr_text("PlayTape.Clips.ResetFilters", "Wyczyść filtry"), parent);
	m_reset_filters_btn->setIcon(IconHelper::refresh_icon(12, QColor("#8995A9")));
	m_reset_filters_btn->setObjectName("PlayTapeLibraryReset");
	connect(m_reset_filters_btn, &QPushButton::clicked, this, &ClipLibraryWidget::reset_filters);
	row->addWidget(m_reset_filters_btn);
	return row;
}

void ClipLibraryWidget::build_filter_card(QVBoxLayout *root)
{
	auto *card = new QFrame(this);
	card->setObjectName("PlayTapeLibraryFilters");
	auto *layout = new QVBoxLayout(card);
	layout->setContentsMargins(12, 10, 12, 10);
	layout->setSpacing(10);

	layout->addLayout(build_category_row(card));
	set_smart_clips_unlocked(Config::instance().data().smart_clips_experimental_ack);
	layout->addLayout(build_secondary_filter_row(card));
	root->addWidget(card);
}

// UX-27: one bar for favorites, copying and Recycle Bin actions on the selection.
void ClipLibraryWidget::build_bulk_bar(QVBoxLayout *root)
{
	m_bulk_bar = new QFrame(this);
	m_bulk_bar->setObjectName("PlayTapeLibraryBulk");
	auto *layout = new QHBoxLayout(m_bulk_bar);
	layout->setContentsMargins(12, 8, 12, 8);
	layout->setSpacing(8);

	m_bulk_count_label = new QLabel(tr_text("PlayTape.Clips.SelectedCount", "Zaznaczono: %1").arg(0), m_bulk_bar);
	m_bulk_count_label->setObjectName("PlayTapeLibraryBulkCount");
	m_bulk_count_label->setStyleSheet("font-weight: 700; color: #E2E8F0;");
	layout->addWidget(m_bulk_count_label);

	m_bulk_select_all_btn = make_bulk_button({tr_text("PlayTape.Clips.SelectAll", "Zaznacz wszystkie"),
						  "PlayTapeLibraryBulkSelectAll", "PlayTapeSecondaryBtn", QString()},
						 m_bulk_bar);
	connect(m_bulk_select_all_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_bulk_select_all_clicked);

	m_bulk_fav_btn = make_bulk_button(
		{tr_text("PlayTape.Clips.BulkFavorite", "Ulubione"), "PlayTapeLibraryBulkFavorite", "PlayTapeSecondaryBtn",
		 tr_text("PlayTape.Clips.BulkFavoriteTip", "Dodaj zaznaczone do ulubionych lub usuń, jeśli wszystkie są ulubione")},
		m_bulk_bar);
	connect(m_bulk_fav_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_bulk_favorite_clicked);

	m_bulk_copy_btn = make_bulk_button(
		{tr_text("PlayTape.Clips.BulkCopyFiles", "Kopiuj pliki"), "PlayTapeLibraryBulkCopy", "PlayTapeSecondaryBtn",
		 tr_text("PlayTape.Clips.BulkCopyTip", "Skopiuj pliki zaznaczonych klipów (wklej w Discordzie lub folderze)")},
		m_bulk_bar);
	connect(m_bulk_copy_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_bulk_copy_clicked);

	m_bulk_delete_btn = make_bulk_button(
		{tr_text("PlayTape.Clips.BulkDelete", "Do Kosza..."), "PlayTapeLibraryBulkDelete", "PlayTapeDangerBtn",
		 tr_text("PlayTape.Clips.BulkDeleteTip", "Przenieś zaznaczone klipy do Kosza (nigdy nie usuwa trwale)")},
		m_bulk_bar);
	connect(m_bulk_delete_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_bulk_delete_clicked);

	m_bulk_clear_btn = make_bulk_button(
		{tr_text("PlayTape.Clips.BulkClear", "Wyczyść"), "PlayTapeLibraryBulkClear", "PlayTapeSecondaryBtn", QString()},
		m_bulk_bar);
	connect(m_bulk_clear_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_bulk_clear_clicked);

	for (auto *button : {m_bulk_select_all_btn, m_bulk_fav_btn, m_bulk_copy_btn, m_bulk_delete_btn, m_bulk_clear_btn}) {
		layout->addWidget(button);
	}

	m_bulk_status_label = new QLabel(m_bulk_bar);
	m_bulk_status_label->setObjectName("PlayTapeLibraryBulkStatus");
	m_bulk_status_label->setStyleSheet("color: #94A3B8; font-size: 11px;");
	m_bulk_status_label->setWordWrap(true);
	layout->addWidget(m_bulk_status_label, 1);

	m_bulk_bar->setVisible(false);
	root->addWidget(m_bulk_bar);
}

void ClipLibraryWidget::build_grid_area(QVBoxLayout *root)
{
	m_scroll_area = new QScrollArea(this);
	m_scroll_area->setWidgetResizable(true);
	m_scroll_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_scroll_area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_scroll_area->setFrameShape(QFrame::NoFrame);
	m_scroll_area->setStyleSheet("QScrollArea, QWidget#qt_scrollarea_viewport { background: transparent; border: none; }");

	// AP-04b: grid and list pages in one stack; the empty state lives in the grid page.
	m_view_stack = new QStackedWidget(m_scroll_area);
	m_grid_container = new QWidget();
	auto *container_layout = new QVBoxLayout(m_grid_container);
	container_layout->setContentsMargins(0, 0, 0, 0);
	container_layout->setSpacing(16);
	install_fresh_grid_layout();

	build_empty_state(container_layout);
	container_layout->addStretch(1);
	m_view_stack->addWidget(m_grid_container);

	m_list_container = new QWidget();
	m_list_layout = new QVBoxLayout(m_list_container);
	m_list_layout->setContentsMargins(0, 0, 0, 0);
	m_list_layout->setSpacing(8);
	m_list_layout->setAlignment(Qt::AlignTop);
	m_view_stack->addWidget(m_list_container);

	m_load_more_btn = make_button(tr_text("PlayTape.Clips.LoadMore", "Pokaż więcej nagrań..."), this,
				    "PlayTapeSecondaryBtn");
	m_load_more_btn->setVisible(false);
	connect(m_load_more_btn, &QPushButton::clicked, [this]() {
		m_visible_limit += kLibraryPageSize;
		apply_filters_and_rebuild_grid();
	});

	m_scroll_area->setWidget(m_view_stack);
	root->addWidget(m_scroll_area, 1);
	root->addWidget(m_load_more_btn, 0, Qt::AlignCenter);
}

void ClipLibraryWidget::build_empty_state(QVBoxLayout *container_layout)
{
	m_empty_state_frame = new QFrame(m_grid_container);
	m_empty_state_frame->setObjectName("PlayTapeLibraryEmpty");
	auto *layout = new QVBoxLayout(m_empty_state_frame);
	layout->setSpacing(10);
	layout->setContentsMargins(24, 36, 24, 28);
	layout->setAlignment(Qt::AlignCenter);

	auto *icon = new QLabel(m_empty_state_frame);
	icon->setPixmap(IconHelper::film_icon(24, QColor("#AAA0C1")).pixmap(24, 24));
	layout->addWidget(icon, 0, Qt::AlignHCenter);

	m_empty_state_title = new QLabel(tr_text("PlayTape.Clips.NoneYetTitle", "Nie masz jeszcze nagrań"), m_empty_state_frame);
	m_empty_state_title->setObjectName("PlayTapeLibraryEmptyTitle");
	m_empty_state_title->setAlignment(Qt::AlignCenter);
	layout->addWidget(m_empty_state_title);

	m_empty_state_desc = new QLabel(clip_library_empty_hint(), m_empty_state_frame);
	m_empty_state_desc->setObjectName("PlayTapeLibraryEmptyDescription");
	m_empty_state_desc->setWordWrap(true);
	m_empty_state_desc->setAlignment(Qt::AlignCenter);
	m_empty_state_desc->setMaximumWidth(420);
	layout->addWidget(m_empty_state_desc, 0, Qt::AlignHCenter);

	m_empty_state_reset_btn = make_empty_state_button(
		tr_text("PlayTape.Clips.ResetAndShowAll", "Wyczyść filtry i pokaż wszystkie nagrania"), m_empty_state_frame);
	m_empty_state_reset_btn->setIcon(IconHelper::refresh_icon(14, QColor("#FFFFFF")));
	m_empty_state_reset_btn->setVisible(false);
	connect(m_empty_state_reset_btn, &QPushButton::clicked, this, &ClipLibraryWidget::reset_filters);
	layout->addWidget(m_empty_state_reset_btn, 0, Qt::AlignCenter);

	m_empty_state_capture_btn =
		make_empty_state_button(tr_text("PlayTape.Clips.OpenCapture", "Przejdź do przechwytywania"), m_empty_state_frame);
	m_empty_state_capture_btn->setObjectName("PlayTapeLibraryOpenCapture");
	connect(m_empty_state_capture_btn, &QPushButton::clicked, this, &ClipLibraryWidget::capture_requested);
	layout->addWidget(m_empty_state_capture_btn, 0, Qt::AlignCenter);

	container_layout->addWidget(m_empty_state_frame);
}

} // namespace playtape::frontend
