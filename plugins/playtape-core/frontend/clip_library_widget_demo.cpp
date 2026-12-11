// QA-11a: demo / acceptance-test helpers of the clip library (UI tour, fixtures, layout checks).

#include "clip_library_widget.hpp"
#include "tr_text.hpp"

#include <QButtonGroup>
#include <QLabel>

#include <algorithm>
#include <string>
#include <vector>

namespace playtape::frontend {

namespace {

bool valid_index(const QComboBox *combo, int index)
{
	return combo && index >= 0 && index < combo->count();
}

// The i-th fixture clip: deterministic games, titles, sizes and favourite / smart flags.
core::ClipMetadata demo_clip(int i)
{
	static const std::vector<std::string> games = {"Counter-Strike 2", "League of Legends", "Cyberpunk 2077", "Valorant",
						       "Apex Legends"};
	static const std::vector<std::string> events = {"Ace 5K", "Triple Kill", "Clutch 1v3", "Baron Steal", "Dragon Steal",
							"Headshot Combo"};
	core::ClipMetadata m;
	m.id = "demo_clip_" + std::to_string(i + 1);
	m.game_name = games[i % games.size()];
	m.file_name = m.game_name + "_Highlight_" + std::to_string(i + 1) + ".mp4";
	m.display_title = m.game_name + " — " + events[i % events.size()];
	m.file_path = "C:\\Videos\\PlayTape\\" + m.file_name;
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
	return m;
}

} // namespace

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
	if (m_search_input) m_search_input->setText(text);
}

void ClipLibraryWidget::toggle_favorites_for_demo(bool checked)
{
	if (!m_fav_filter_btn) return;
	m_fav_filter_btn->setChecked(checked);
	on_favorites_toggled(checked);
}

void ClipLibraryWidget::select_game_filter_for_demo(int index)
{
	if (valid_index(m_game_filter_combo, index)) m_game_filter_combo->setCurrentIndex(index);
}

void ClipLibraryWidget::select_source_filter_for_demo(int index)
{
	constexpr core::ClipSourceFilter sources[] = {
		core::ClipSourceFilter::All, core::ClipSourceFilter::SmartOnly, core::ClipSourceFilter::ManualOnly,
	};
	if (index < 0 || index >= 3) return;
	const int id = static_cast<int>(sources[index]);
	m_source_group->button(id)->setChecked(true);
	on_source_filter_changed(id);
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
	m_empty_state_desc->setText(tr_text(
		"PlayTape.Clips.NoMatchText",
		"Żadne nagranie nie spełnia wprowadzonych kryteriów wyszukiwania lub aktywnych filtrów.\nSpróbuj zmienić zapytanie lub zresetuj aktywne filtry."));
	if (m_empty_state_reset_btn) m_empty_state_reset_btn->setVisible(true);
	if (m_load_more_btn) m_load_more_btn->setVisible(false);
	if (m_grid_container) m_grid_container->setMinimumHeight(0);
}

void ClipLibraryWidget::populate_fixture_clips_for_demo(int count)
{
	clear_grid_layout(true);
	m_card_widgets.clear();
	m_matching_clips.clear();

	m_matching_clips.reserve(count);
	for (int i = 0; i < count; ++i) {
		m_matching_clips.push_back(demo_clip(i));
	}

	const int limit = std::min(count, m_visible_limit);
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

} // namespace playtape::frontend
