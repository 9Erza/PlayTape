// A++: the Start page and the bottom capture bar (headless widgets, no capture is started).
#include "pt_check.hpp"

#include "../frontend/capture_deck.hpp"
#include "../frontend/output_error_text.hpp"
#include "../frontend/views/dashboard_view.hpp"
#include "../frontend/views/games_view.hpp"
#include "../frontend/views/settings/application_page.hpp"
#include "../frontend/views/settings/audio_page.hpp"
#include "../frontend/views/settings/diagnostics_page.hpp"
#include "../frontend/views/settings/hotkeys_page.hpp"
#include "../frontend/views/settings/recording_page.hpp"
#include "../frontend/views/settings/settings_widgets.hpp"
#include "../frontend/views/settings/smart_clips_page.hpp"
#include "../frontend/workspace_theme.hpp"

#include <QCoreApplication>
#include <QFont>
#include <QDir>
#include <QGridLayout>
#include <QResizeEvent>
#include <QVBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QPushButton>

#include <algorithm>
#include <iostream>
#include <string>

namespace {

using playtape::frontend::CaptureDeck;
using playtape::frontend::CaptureView;
using playtape::frontend::DashboardView;
using playtape::logic::DeckKind;

int clicks_of(QPushButton *button)
{
	int count = 0;
	const auto link = QObject::connect(button, &QPushButton::clicked, button, [&count]() { ++count; });
	button->click();
	QObject::disconnect(link);
	return count;
}

// Start owns the recent clips and the quick actions; the Games page keeps detection and integrations.
void check_games_page_keeps_detection()
{
	playtape::frontend::GamesView games;
	PT_CHECK(games.findChild<QPushButton *>("PlayTapeDashboardSave") == nullptr);
	PT_CHECK(games.findChild<QPushButton *>("PlayTapeManualReplay") == nullptr);
	PT_CHECK(games.findChild<QPushButton *>("PlayTapeDashboardStudio") != nullptr);
	PT_CHECK(games.findChild<QFrame *>("PlayTapeGamesIntegrations") != nullptr); // AP-06c section exists
}

void check_start_page_actions()
{
	DashboardView start;
	int opened = 0, shortened = 0, marked = 0;
	QObject::connect(&start, &DashboardView::library_requested, &start, [&opened]() { ++opened; });
	QObject::connect(&start, &DashboardView::short_clip_requested, &start, [&shortened]() { ++shortened; });
	QObject::connect(&start, &DashboardView::mark_moment_requested, &start, [&marked]() { ++marked; });
	auto *library = start.findChild<QPushButton *>("PlayTapeDashboardLibrary");
	auto *short_row = start.findChild<QPushButton *>("PlayTapeTileShortClip");
	auto *mark_row = start.findChild<QPushButton *>("PlayTapeTileMarkMoment");
	PT_CHECK(library != nullptr);
	PT_CHECK(short_row != nullptr);
	PT_CHECK(mark_row != nullptr);
	CaptureView capture;
	start.set_state({}, capture);
	PT_CHECK(!short_row->isEnabled()); // nothing to cut a short clip from
	capture.buffering = true;
	start.set_state({}, capture);
	library->click();
	short_row->click();
	mark_row->click();
	PT_CHECK(opened == 1);
	PT_CHECK(shortened == 1);
	PT_CHECK(marked == 1);
	std::cout << "[PASS] A++ start page actions" << std::endl;
}

CaptureView buffering_view()
{
	CaptureView view;
	view.kind = DeckKind::Buffering;
	view.buffering = true;
	view.toggle_enabled = true;
	view.save_hotkey = QStringLiteral("F8");
	view.buffer_seconds = 95;
	return view;
}

struct DeckButtons {
	QPushButton *save;
	QPushButton *record;
	QPushButton *buffer;
};

// Buffer and recording stay reachable in both sizes, with a spoken name when only an icon is left.
void check_deck_size(CaptureDeck &deck, const DeckButtons &buttons, bool compact)
{
	deck.set_compact(compact);
	deck.set_view(buffering_view());
	PT_CHECK(deck.height() == (compact ? CaptureDeck::kCompactHeight : CaptureDeck::kFullHeight));
	PT_CHECK(!buttons.record->isHidden());
	PT_CHECK(!buttons.buffer->isHidden());
	PT_CHECK(buttons.save->isEnabled());
	PT_CHECK(!buttons.record->accessibleName().isEmpty());
	PT_CHECK(!buttons.buffer->accessibleName().isEmpty());
}

// Buffer off: the primary button starts it, and there is no second button for the same action.
void check_deck_off_and_saving(CaptureDeck &deck, const DeckButtons &buttons)
{
	CaptureView view = buffering_view();
	view.kind = DeckKind::Off;
	view.buffering = false;
	deck.set_view(view);
	PT_CHECK(buttons.buffer->isHidden());
	int toggled = 0, saved = 0;
	const auto on_toggle = QObject::connect(&deck, &CaptureDeck::buffer_toggle_requested, &deck, [&toggled]() { ++toggled; });
	const auto on_save = QObject::connect(&deck, &CaptureDeck::save_requested, &deck, [&saved]() { ++saved; });
	buttons.save->click();
	PT_CHECK(toggled == 1);
	PT_CHECK(saved == 0);
	QObject::disconnect(on_toggle);
	QObject::disconnect(on_save);
	view.kind = DeckKind::Saving;
	deck.set_view(view);
	PT_CHECK(!buttons.save->isEnabled());
}

void check_capture_deck()
{
	CaptureDeck deck;
	const DeckButtons buttons{deck.findChild<QPushButton *>("PlayTapeDeckSave"),
				  deck.findChild<QPushButton *>("PlayTapeDeckRecord"),
				  deck.findChild<QPushButton *>("PlayTapeDeckBuffer")};
	auto *detail = deck.findChild<QLabel *>("PlayTapeDeckDetail");
	PT_CHECK(buttons.save != nullptr);
	PT_CHECK(buttons.record != nullptr);
	PT_CHECK(buttons.buffer != nullptr);
	PT_CHECK(detail != nullptr);
	check_deck_size(deck, buttons, false);
	check_deck_size(deck, buttons, true);
	PT_CHECK(detail->text().contains("95"));

	int saved = 0, recorded = 0, toggled = 0;
	QObject::connect(&deck, &CaptureDeck::save_requested, &deck, [&saved]() { ++saved; });
	QObject::connect(&deck, &CaptureDeck::record_requested, &deck, [&recorded]() { ++recorded; });
	QObject::connect(&deck, &CaptureDeck::buffer_toggle_requested, &deck, [&toggled]() { ++toggled; });
	for (QPushButton *button : {buttons.save, buttons.record, buttons.buffer}) PT_CHECK(clicks_of(button) == 1);
	PT_CHECK(saved == 1);
	PT_CHECK(recorded == 1);
	PT_CHECK(toggled == 1);
	check_deck_off_and_saving(deck, buttons);
	std::cout << "[PASS] A++ capture deck states" << std::endl;
}

// The error banner splits one message into title and advice, and shows markup as text.
void check_banner_text()
{
	using playtape::frontend::banner_markup;
	using playtape::frontend::titled_error;
	PT_CHECK(titled_error("Buffer stopped. Pick a folder.") == "Buffer stopped\nPick a folder.");
	PT_CHECK(titled_error("Buffer stopped.") == "Buffer stopped.");
	PT_CHECK(banner_markup("Saved.") == "Saved.");
	PT_CHECK(banner_markup("A<i>\nB").contains("A&lt;i&gt;"));
	std::cout << "[PASS] A++ banner text" << std::endl;
}

// A++ typography ships inside the module. The headless platform cannot load fonts, so this checks
// the resources; which family the app really uses is logged at start.
void check_embedded_fonts()
{
	playtape::frontend::get_workspace_stylesheet(); // registers the theme resources
	const QDir fonts(QStringLiteral(":/playtape/theme/fonts"));
	PT_CHECK(fonts.entryList({QStringLiteral("RedHatDisplay-*.ttf")}, QDir::Files).size() == 2);
	PT_CHECK(fonts.entryList({QStringLiteral("RedHatText-*.ttf")}, QDir::Files).size() == 4);
	PT_CHECK(fonts.entryList({QStringLiteral("RedHatMono-*.ttf")}, QDir::Files).size() == 3);
	std::cout << "[PASS] A++ embedded fonts" << std::endl;
}

} // namespace

// APP-05: settings toggles keep the QCheckBox API; the two settings columns stack when narrow.
void check_settings_widgets()
{
	playtape::frontend::ToggleCheck toggle(QStringLiteral("x"));
	toggle.setChecked(true);
	PT_CHECK(toggle.isChecked());
	toggle.toggle();
	PT_CHECK(!toggle.isChecked());

	playtape::frontend::TwoColumns columns;
	auto *left = new QFrame;
	auto *right = new QFrame;
	columns.add_left(left);
	columns.add_right(right);
	auto *grid = static_cast<QGridLayout *>(columns.layout());
	columns.resize(1000, 400);
	QResizeEvent wide(QSize(1000, 400), QSize(500, 400));
	QCoreApplication::sendEvent(&columns, &wide);
	PT_CHECK(grid->columnStretch(1) == 1);
	QResizeEvent narrow(QSize(600, 400), QSize(1000, 400));
	QCoreApplication::sendEvent(&columns, &narrow);
	PT_CHECK(grid->columnStretch(1) == 0);
}

// Furthest right edge of any visible control, in page coordinates.
int right_edge(const QWidget &page)
{
	int edge = 0;
	for (const auto *child : page.findChildren<QWidget *>()) {
		if (!child->isVisibleTo(&page) || child->width() <= 0) continue;
		edge = std::max(edge, child->mapTo(&page, QPoint(child->width(), 0)).x());
	}
	return edge;
}

// The innermost control that asks for the most width (no child asks for half of it), to name the culprit.
std::string widest_minimum(const QWidget &page)
{
	std::string name;
	int widest = 0;
	for (const auto *widget : page.findChildren<QWidget *>()) {
		const int width = widget->minimumSizeHint().width();
		bool has_wide_child = false;
		for (const auto *child : widget->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
			has_wide_child |= child->minimumSizeHint().width() * 2 > width;
		if (has_wide_child || width <= widest) continue;
		widest = width;
		name = std::string(widget->metaObject()->className()) + " " + widget->objectName().toStdString() + " " + std::to_string(width);
	}
	return name;
}

// A settings page has no horizontal scrollbar, so what sticks out is cut off. At every window width the
// pages must fit their viewport: the compact 960 px window (585 px of content) up to a wide one, with the
// text scaled like Windows 125% and 150%.
void check_settings_pages_fit(QWidget &page, const char *name)
{
	page.setStyleSheet(playtape::frontend::get_workspace_stylesheet());
	const QFont base = page.font();
	for (const double scale : {1.0, 1.25, 1.5}) {
		QFont font = base;
		font.setPointSizeF(base.pointSizeF() * scale);
		page.setFont(font);
		for (const int viewport : {585, 800, 1100}) {
			const int width = std::max(viewport, page.minimumSizeHint().width());
			page.resize(width, 3000);
			page.show();
			QCoreApplication::processEvents();
			const bool fits = width == viewport && right_edge(page) <= viewport;
			if (!fits) std::cout << name << ": scale " << scale << ", viewport " << viewport << " needs " << std::max(width, right_edge(page)) << " (widest: " << widest_minimum(page) << ")" << std::endl;
			PT_CHECK(fits);
			page.hide();
		}
	}
}

void check_all_settings_pages_fit()
{
	using namespace playtape::frontend;
	RecordingSettingsPage recording;
	ApplicationSettingsPage application;
	AudioSettingsPage audio;
	HotkeysSettingsPage hotkeys;
	SmartClipsSettingsPage smart;
	DiagnosticsSettingsPage diagnostics;
	check_settings_pages_fit(recording, "recording");
	check_settings_pages_fit(application, "application");
	check_settings_pages_fit(audio, "audio");
	check_settings_pages_fit(hotkeys, "hotkeys");
	check_settings_pages_fit(smart, "smart clips");
	check_settings_pages_fit(diagnostics, "diagnostics");
	std::cout << "[PASS] settings pages fit 585-1100 px at 100/125/150% text" << std::endl;
}

void run_start_page_tests()
{
	check_settings_widgets();
	check_all_settings_pages_fit();
	check_games_page_keeps_detection();
	check_start_page_actions();
	check_capture_deck();
	check_banner_text();
	check_embedded_fonts();
}
