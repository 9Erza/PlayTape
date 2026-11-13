#include "clip_library_widget.hpp"
#include "icon_helper.hpp"
#include "../core/logger.hpp"

#include <obs-frontend-api.h>
#include <util/bmem.h>

#include <QDesktopServices>
#include <QUrl>
#include <QFileInfo>
#include <QDir>
#include <QGuiApplication>
#include <QClipboard>
#include <QMessageBox>
#include <QInputDialog>
#include <QResizeEvent>
#include <cmath>

namespace playtape::frontend {

ClipLibraryWidget::ClipLibraryWidget(QWidget *parent)
	: QWidget(parent)
{
	setObjectName("PlayTapeClipLibrary");
	setStyleSheet("background-color: #0f1115;");

	setup_ui();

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
}

void ClipLibraryWidget::setup_ui()
{
	auto *main_layout = new QVBoxLayout(this);
	main_layout->setContentsMargins(20, 16, 20, 16);
	main_layout->setSpacing(12);

	// Header Bar
	auto *header_row = new QHBoxLayout();
	header_row->setSpacing(10);

	m_title_label = new QLabel("Biblioteka Nagrań i Klipów", this);
	m_title_label->setStyleSheet("font-size: 18px; font-weight: 800; color: #ffffff; letter-spacing: 0.5px;");
	header_row->addWidget(m_title_label);

	m_count_pill = new QLabel("0 klipów", this);
	m_count_pill->setStyleSheet(
		"background-color: #1a1e28;"
		"color: #00d2c4;"
		"border: 1px solid #282f3e;"
		"border-radius: 12px;"
		"padding: 3px 10px;"
		"font-size: 11px;"
		"font-weight: 700;"
	);
	header_row->addWidget(m_count_pill);

	m_size_pill = new QLabel("0 MB", this);
	m_size_pill->setStyleSheet(
		"background-color: #1a1e28;"
		"color: #94a3b8;"
		"border: 1px solid #282f3e;"
		"border-radius: 12px;"
		"padding: 3px 10px;"
		"font-size: 11px;"
	);
	header_row->addWidget(m_size_pill);

	header_row->addStretch(1);

	m_refresh_btn = new QPushButton("Odśwież", this);
	m_refresh_btn->setIcon(IconHelper::refresh_icon(14, QColor("#cbd5e1")));
	m_refresh_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_refresh_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_refresh_clicked);
	header_row->addWidget(m_refresh_btn);

	m_open_folder_btn = new QPushButton("Otwórz folder nagrań", this);
	m_open_folder_btn->setIcon(IconHelper::folder_icon(14, QColor("#cbd5e1")));
	m_open_folder_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_open_folder_btn, &QPushButton::clicked, this, &ClipLibraryWidget::on_open_folder_clicked);
	header_row->addWidget(m_open_folder_btn);

	main_layout->addLayout(header_row);

	// Filters & Search Toolbar Card
	auto *filter_card = new QFrame(this);
	filter_card->setStyleSheet(
		"background-color: #141720;"
		"border: 1px solid #232834;"
		"border-radius: 8px;"
		"padding: 6px 12px;"
	);
	auto *filter_layout = new QHBoxLayout(filter_card);
	filter_layout->setContentsMargins(6, 6, 6, 6);
	filter_layout->setSpacing(10);

	// Search Input
	m_search_input = new QLineEdit(filter_card);
	m_search_input->setPlaceholderText("Szukaj nagrań (nazwa, gra)...");
	m_search_input->setClearButtonEnabled(true);
	m_search_input->setMinimumWidth(220);
	m_search_input->setStyleSheet(
		"QLineEdit {"
		"  background-color: #0b0d11;"
		"  color: #ffffff;"
		"  border: 1px solid #2a3040;"
		"  border-radius: 6px;"
		"  padding: 6px 10px;"
		"  font-size: 12px;"
		"}"
		"QLineEdit:focus {"
		"  border: 1px solid #00d2c4;"
		"}"
	);
	connect(m_search_input, &QLineEdit::textChanged, this, &ClipLibraryWidget::on_search_text_changed);
	filter_layout->addWidget(m_search_input, 2);

	// Game Filter Combo
	m_game_filter_combo = new QComboBox(filter_card);
	m_game_filter_combo->addItem("Wszystkie gry", "all");
	m_game_filter_combo->setMinimumWidth(150);
	connect(m_game_filter_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ClipLibraryWidget::on_game_filter_changed);
	filter_layout->addWidget(m_game_filter_combo, 1);

	// Source Filter Combo (M4-B)
	m_source_filter_combo = new QComboBox(filter_card);
	m_source_filter_combo->addItem("Wszystkie źródła", static_cast<int>(core::ClipSourceFilter::All));
	m_source_filter_combo->addItem("⚡ Tylko Smart Clips", static_cast<int>(core::ClipSourceFilter::SmartOnly));
	m_source_filter_combo->addItem("Ręczne powtórki", static_cast<int>(core::ClipSourceFilter::ManualOnly));
	m_source_filter_combo->setMinimumWidth(150);
	connect(m_source_filter_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ClipLibraryWidget::on_source_filter_changed);
	filter_layout->addWidget(m_source_filter_combo, 1);

	// Date Filter Combo
	m_date_filter_combo = new QComboBox(filter_card);
	m_date_filter_combo->addItem("Wszystkie daty", static_cast<int>(core::ClipDateFilter::All));
	m_date_filter_combo->addItem("Dzisiaj", static_cast<int>(core::ClipDateFilter::Today));
	m_date_filter_combo->addItem("Wczoraj", static_cast<int>(core::ClipDateFilter::Yesterday));
	m_date_filter_combo->addItem("Ostatnie 7 dni", static_cast<int>(core::ClipDateFilter::Last7Days));
	m_date_filter_combo->addItem("Ostatnie 30 dni", static_cast<int>(core::ClipDateFilter::Last30Days));
	m_date_filter_combo->setMinimumWidth(130);
	connect(m_date_filter_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ClipLibraryWidget::on_date_filter_changed);
	filter_layout->addWidget(m_date_filter_combo, 1);

	// Sort Combo
	m_sort_combo = new QComboBox(filter_card);
	m_sort_combo->addItem("Najnowsze", static_cast<int>(core::ClipSortMode::NewestFirst));
	m_sort_combo->addItem("Najstarsze", static_cast<int>(core::ClipSortMode::OldestFirst));
	m_sort_combo->addItem("Najdłuższe", static_cast<int>(core::ClipSortMode::DurationDesc));
	m_sort_combo->addItem("Najkrótsze", static_cast<int>(core::ClipSortMode::DurationAsc));
	m_sort_combo->addItem("Największe", static_cast<int>(core::ClipSortMode::SizeDesc));
	m_sort_combo->addItem("Najmniejsze", static_cast<int>(core::ClipSortMode::SizeAsc));
	m_sort_combo->addItem("Nazwa A-Z", static_cast<int>(core::ClipSortMode::NameAsc));
	m_sort_combo->addItem("Nazwa Z-A", static_cast<int>(core::ClipSortMode::NameDesc));
	m_sort_combo->setMinimumWidth(130);
	connect(m_sort_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ClipLibraryWidget::on_sort_mode_changed);
	filter_layout->addWidget(m_sort_combo, 1);

	// Favorites Only Button
	m_fav_filter_btn = new QPushButton("★ Ulubione", filter_card);
	m_fav_filter_btn->setCheckable(true);
	m_fav_filter_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_fav_filter_btn->setStyleSheet(
		"QPushButton {"
		"  padding: 6px 12px;"
		"  font-size: 12px;"
		"  font-weight: 700;"
		"}"
		"QPushButton:checked {"
		"  background-color: rgba(234, 179, 8, 0.2);"
		"  border: 1px solid #facc15;"
		"  color: #facc15;"
		"}"
	);
	connect(m_fav_filter_btn, &QPushButton::toggled, this, &ClipLibraryWidget::on_favorites_toggled);
	filter_layout->addWidget(m_fav_filter_btn);

	main_layout->addWidget(filter_card);

	// Scroll Area & Grid Container
	m_scroll_area = new QScrollArea(this);
	m_scroll_area->setWidgetResizable(true);
	m_scroll_area->setFrameShape(QFrame::NoFrame);
	m_scroll_area->setStyleSheet("background: transparent; border: none;");

	m_grid_container = new QWidget();
	m_grid_container->setStyleSheet("background: transparent;");

	auto *container_layout = new QVBoxLayout(m_grid_container);
	container_layout->setContentsMargins(0, 0, 8, 0);
	container_layout->setSpacing(16);

	m_grid_layout = new QGridLayout();
	m_grid_layout->setContentsMargins(0, 0, 0, 0);
	m_grid_layout->setSpacing(16);
	container_layout->addLayout(m_grid_layout);

	// Empty State Frame
	m_empty_state_frame = new QFrame(m_grid_container);
	m_empty_state_frame->setStyleSheet(
		"background-color: #141720;"
		"border: 1px dashed #282f3e;"
		"border-radius: 10px;"
		"padding: 40px 20px;"
	);
	auto *empty_layout = new QVBoxLayout(m_empty_state_frame);
	empty_layout->setSpacing(8);
	empty_layout->setAlignment(Qt::AlignCenter);

	m_empty_state_title = new QLabel("Brak zapisanych nagrań w bibliotece", m_empty_state_frame);
	m_empty_state_title->setStyleSheet("font-size: 16px; font-weight: 700; color: #ffffff;");
	m_empty_state_title->setAlignment(Qt::AlignCenter);
	empty_layout->addWidget(m_empty_state_title);

	m_empty_state_desc = new QLabel("Naciśnij klawisz F10 w grze lub kliknij 'Zapisz powtórkę' w nagłówku,\naby utworzyć klip i zobaczyć go w bibliotece.", m_empty_state_frame);
	m_empty_state_desc->setStyleSheet("color: #64748b; font-size: 13px; line-height: 1.5;");
	m_empty_state_desc->setAlignment(Qt::AlignCenter);
	empty_layout->addWidget(m_empty_state_desc);

	container_layout->addWidget(m_empty_state_frame);

	// Load More Button
	m_load_more_btn = new QPushButton("Pokaż więcej nagrań...", m_grid_container);
	m_load_more_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_load_more_btn->setStyleSheet("padding: 8px 20px; font-size: 12px; font-weight: 700; margin: 10px auto;");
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
	m_game_filter_combo->addItem("Wszystkie gry", "all");

	auto games = core::ClipIndexManager::instance().get_distinct_games();
	for (const auto &g : games) {
		m_game_filter_combo->addItem(QString::fromStdString(g), QString::fromStdString(g));
	}

	int idx = m_game_filter_combo->findData(cur_data);
	if (idx >= 0) {
		m_game_filter_combo->setCurrentIndex(idx);
	} else {
		m_game_filter_combo->setCurrentIndex(0);
	}
	m_game_filter_combo->blockSignals(false);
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
	m_count_pill->setText(QString("Wyświetlane: %1 z %2").arg(shown_clips).arg(total_clips));

	uint64_t total_bytes = core::ClipIndexManager::instance().total_library_size_bytes();
	double total_gb = static_cast<double>(total_bytes) / (1024.0 * 1024.0 * 1024.0);
	if (total_gb >= 0.1) {
		m_size_pill->setText(QString("Łącznie: %1 GB").arg(total_gb, 0, 'f', 1));
	} else {
		double total_mb = static_cast<double>(total_bytes) / (1024.0 * 1024.0);
		m_size_pill->setText(QString("Łącznie: %1 MB").arg(total_mb, 0, 'f', 1));
	}

	// Clear old cards from layout
	for (auto *card : m_card_widgets) {
		m_grid_layout->removeWidget(card);
		card->deleteLater();
	}
	m_card_widgets.clear();

	if (m_matching_clips.empty()) {
		m_empty_state_frame->setVisible(true);
		m_load_more_btn->setVisible(false);
		if (!m_current_filter.search_query.empty() || m_current_filter.favorites_only || m_current_filter.date_filter != core::ClipDateFilter::All) {
			m_empty_state_title->setText("Brak nagrań spełniających wybrane kryteria");
			m_empty_state_desc->setText("Zmień zapytanie wyszukiwania, wyłącz filtr ulubionych lub wybierz 'Wszystkie daty'.");
		} else {
			m_empty_state_title->setText("Brak zapisanych nagrań w bibliotece");
			m_empty_state_desc->setText("Naciśnij klawisz F10 w grze lub kliknij 'Zapisz powtórkę' w nagłówku,\naby utworzyć klip i zobaczyć go w bibliotece.");
		}
		return;
	}

	m_empty_state_frame->setVisible(false);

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

		// If thumbnail not yet ready, request generation
		if (meta.thumbnail_path.empty()) {
			core::ClipIndexManager::instance().request_thumbnail(meta.id);
		}

		m_card_widgets.push_back(card);
	}

	relayout_grid();
}

void ClipLibraryWidget::relayout_grid()
{
	int avail_w = m_scroll_area->viewport()->width();
	if (avail_w <= 0) avail_w = width();

	int card_w = 270;
	int spacing = 16;
	int cols = std::max(1, (avail_w - 20) / (card_w + spacing));

	for (size_t i = 0; i < m_card_widgets.size(); ++i) {
		int row = static_cast<int>(i) / cols;
		int col = static_cast<int>(i) % cols;
		m_grid_layout->addWidget(m_card_widgets[i], row, col);
	}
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

void ClipLibraryWidget::handle_play_requested(const QString &file_path)
{
	QDesktopServices::openUrl(QUrl::fromLocalFile(file_path));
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
	QString new_title = QInputDialog::getText(this, "Zmień nazwę klipu", "Wprowadź nową wyświetlaną nazwę klipu:",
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
	auto reply = QMessageBox::question(
		this,
		"Przenieś nagranie do Kosza",
		QString("Czy na pewno chcesz przenieść to nagranie do systemowego Kosza Windows?\n\nKlip: %1\nPlik: %2")
			.arg(name, QString::fromStdString(opt->file_path)),
		QMessageBox::Yes | QMessageBox::No,
		QMessageBox::No
	);

	if (reply == QMessageBox::Yes) {
		bool ok = core::ClipIndexManager::instance().delete_clip(clip_id.toStdString(), true);
		if (!ok) {
			QMessageBox::warning(this, "Błąd usuwania", "Nie udało się przenieść pliku do Kosza.");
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

} // namespace playtape::frontend
