// APP-04: the Studio view: its centre (preview, empty scene) and its state.
// The top bar is in studio_view_top.cpp, the scene and layer lists in studio_view_layers.cpp.

#include "frontend/views/studio_view.hpp"

#include "core/config.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/studio_test_pattern_canvas.hpp"
#include "frontend/toggle_switch.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/views/selected_source_card.hpp"
#include "frontend/workspace_theme.hpp"

#include <obs.h>

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QResizeEvent>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

QLabel *make_text(const char *object_name, const QString &text, QWidget *parent)
{
	auto *label = new QLabel(text, parent);
	label->setObjectName(object_name);
	label->setAlignment(Qt::AlignCenter);
	label->setWordWrap(true);
	return label;
}

QPushButton *make_action(const char *css_class, const QString &text, const QIcon &icon, QWidget *parent)
{
	auto *button = new QPushButton(icon, text, parent);
	button->setProperty("class", css_class);
	button->setCursor(Qt::PointingHandCursor);
	button->setAccessibleName(text);
	return button;
}

} // namespace

StudioView::StudioView(QWidget *parent) : QWidget(parent)
{
	setObjectName("PlayTapeStudioView");
	setAttribute(Qt::WA_StyledBackground, true);
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(16, 8, 16, 12);
	layout->setSpacing(12);

	m_add_menu = build_add_source_menu();
	build_top_bar(layout);
	auto *body = new QHBoxLayout();
	body->setSpacing(12);
	layout->addLayout(body, 1);
	build_sidebar(body);
	build_center(body);
	set_selected_source(nullptr);
}

void StudioView::build_center(QHBoxLayout *body)
{
	m_center = new QStackedWidget(this);
	m_center->addWidget(build_preview_page());
	m_center->addWidget(build_empty_page());
	body->addWidget(m_center, 1);
}

// The picture and, under it, what can be done with the selected source.
QWidget *StudioView::build_preview_page()
{
	auto *page = new QWidget(m_center);
	auto *column = new QVBoxLayout(page);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(8);

	// Holds the native OBS canvas editor.
	m_canvas_holder = new QFrame(page);
	m_canvas_holder->setObjectName("StudioCanvasFrame");
	m_canvas_holder->setAttribute(Qt::WA_NativeWindow, true);
	auto *canvas_layout = new QVBoxLayout(m_canvas_holder);
	canvas_layout->setContentsMargins(0, 0, 0, 0);
	canvas_layout->setSpacing(0);
	build_preview_placeholder();
	build_dev_overlays();
	column->addWidget(m_canvas_holder, 1);

	m_selected_source_card = new SelectedSourceCard(page);
	auto *card = m_selected_source_card;
	connect(card, &SelectedSourceCard::fit_requested, this, &StudioView::fit_requested);
	connect(card, &SelectedSourceCard::center_requested, this, &StudioView::center_requested);
	connect(card, &SelectedSourceCard::stretch_requested, this, &StudioView::stretch_requested);
	connect(card, &SelectedSourceCard::reset_requested, this, &StudioView::reset_requested);
	connect(card, &SelectedSourceCard::up_requested, this, &StudioView::source_up_requested);
	connect(card, &SelectedSourceCard::down_requested, this, &StudioView::source_down_requested);
	connect(card, &SelectedSourceCard::properties_requested, this, &StudioView::properties_requested);
	connect(card, &SelectedSourceCard::filters_requested, this, &StudioView::filters_requested);
	connect(card, &SelectedSourceCard::remove_requested, this, &StudioView::source_remove_requested);
	column->addWidget(card);
	return page;
}

// A scene without sources has nothing to preview: offer the two usual captures and the rest.
QWidget *StudioView::build_empty_page()
{
	auto *page = new QFrame(m_center);
	page->setObjectName("PlayTapeStudioEmptyScene");
	auto *column = new QVBoxLayout(page);
	column->setAlignment(Qt::AlignCenter);
	column->setSpacing(12);

	auto *icon = new QLabel(page);
	icon->setPixmap(IconHelper::studio_icon(48, theme_color("@accent@")).pixmap(48, 48));
	column->addWidget(icon, 0, Qt::AlignCenter);
	column->addWidget(make_text("PlayTapeStudioEmptyTitle",
				    tr_text("PlayTape.Studio.EmptyTitle", "Ta scena nie ma jeszcze źródeł"), page));
	column->addWidget(make_text(
		"PlayTapeStudioEmptyDescription",
		tr_text("PlayTape.Studio.EmptyDesc",
			"Dodaj źródło, aby zobaczyć obraz. Do większości gier wystarczy przechwytywanie okna."),
		page));

	auto *row = new QHBoxLayout();
	row->setAlignment(Qt::AlignCenter);
	row->setSpacing(8);
	auto *game = make_action("PlayTapePrimaryBtn",
				 tr_text("PlayTape.Studio.SourceWindowCapture", "Przechwytywanie okna"),
				 IconHelper::gamepad_icon(14, Qt::white), page);
	connect(game, &QPushButton::clicked, this, [this, game]() { add_source("window_capture", game->text()); });
	auto *screen = make_action("PlayTapeSecondaryBtn",
				   tr_text("PlayTape.Studio.SourceDisplayShort", "Przechwytywanie ekranu"),
				   IconHelper::source_icon(QStringLiteral("monitor_capture"), 14, theme_color("@text@")),
				   page);
	connect(screen, &QPushButton::clicked, this, [this, screen]() { add_source("monitor_capture", screen->text()); });
	auto *other = make_action("PlayTapeLinkBtn",
				  tr_text("PlayTape.Studio.OtherSource", "Inne źródło…"),
				  IconHelper::plus_icon(14, theme_color("@accent@")), page);
	connect(other, &QPushButton::clicked, this, &StudioView::show_add_source_menu);
	game->setObjectName("PlayTapeStudioAddGame");
	screen->setObjectName("PlayTapeStudioAddDisplay");
	other->setObjectName("PlayTapeStudioAddOther");
	for (auto *button : {game, screen, other}) row->addWidget(button);
	column->addLayout(row);
	return page;
}

// Studio preview is off until asked for, so it costs no GPU time.
void StudioView::build_preview_placeholder()
{
	m_preview_placeholder = new QWidget(m_canvas_holder);
	m_preview_placeholder->setObjectName("PlayTapeStudioPreviewPlaceholder");
	auto *column = new QVBoxLayout(m_preview_placeholder);
	column->setAlignment(Qt::AlignCenter);
	column->setContentsMargins(20, 20, 20, 20);
	column->setSpacing(12);

	auto *icon = new QLabel(m_preview_placeholder);
	icon->setObjectName("PlayTapeStudioPreviewIcon");
	icon->setFixedSize(72, 72);
	icon->setPixmap(IconHelper::eye_icon(false, 32, theme_color("@accent@")).pixmap(32, 32));
	icon->setAlignment(Qt::AlignCenter);
	column->addWidget(icon, 0, Qt::AlignCenter);
	auto *title = make_text("PlayTapeStudioPreviewTitle",
				tr_text("PlayTape.Studio.PreviewPausedTitle", "Podgląd sceny wstrzymany"),
				m_preview_placeholder);
	title->setWordWrap(false);
	column->addWidget(title);
	column->addWidget(make_text("PlayTapeStudioPreviewDescription",
				    tr_text("PlayTape.Studio.PreviewPausedDesc",
					    "Karta graficzna nie rysuje sceny — więcej zasobów dla gry. "
					    "Bufor powtórek działa dalej."),
				    m_preview_placeholder));

	auto *enable = make_action("PlayTapePrimaryBtn",
				   tr_text("PlayTape.Studio.PreviewEnable", "Włącz podgląd"),
				   IconHelper::eye_icon(true, 14, Qt::white), m_preview_placeholder);
	enable->setObjectName("PlayTapeStudioPreviewEnable");
	const QString tip = tr_text("PlayTape.Studio.PreviewEnableTip", "Włącz podgląd sceny w Studio");
	enable->setToolTip(tip);
	enable->setAccessibleName(tip);
	connect(enable, &QPushButton::clicked, this, [this]() { emit preview_requested(true); });
	column->addWidget(enable, 0, Qt::AlignCenter);

	m_canvas_holder->layout()->addWidget(m_preview_placeholder);
	m_preview_placeholder->setVisible(!Config::instance().data().preview_enabled);
}

// The canvas hint, and the fixtures the capture suite draws over the preview.
void StudioView::build_dev_overlays()
{
	auto *canvas_layout = static_cast<QVBoxLayout *>(m_canvas_holder->layout());
	// M4-F.3: dynamic test pattern for live Studio verification.
	m_test_pattern_canvas = new StudioTestPatternCanvas(m_canvas_holder);
	m_test_pattern_canvas->setVisible(false);
	canvas_layout->addWidget(m_test_pattern_canvas, 1);

	// Explains a black canvas while waiting for a game.
	m_studio_canvas_hint = make_text(
		"PlayTapeStudioCanvasHint",
		tr_text("PlayTape.Studio.CanvasHint",
			"Podgląd sceny\nObraz pojawi się po wykryciu gry lub uruchomieniu przechwytywania."),
		m_canvas_holder);
	m_studio_canvas_hint->setMaximumWidth(560);
	canvas_layout->addWidget(m_studio_canvas_hint, 0, Qt::AlignCenter);
	update_canvas_hint();

	// M4-F.2: active-preview HUD.
	m_preview_dynamic_overlay = new QFrame(m_canvas_holder);
	m_preview_dynamic_overlay->setObjectName("PlayTapeStudioPreviewOverlay");
	auto *row = new QHBoxLayout(m_preview_dynamic_overlay);
	row->setContentsMargins(10, 4, 10, 4);
	row->setSpacing(10);
	auto *dot = new QLabel("●", m_preview_dynamic_overlay);
	dot->setObjectName("PlayTapeStudioPreviewDot");
	row->addWidget(dot);
	auto *data = new QLabel("AKTYWNY PODGLĄD SCENY • 1920x1080 @ 60 FPS • D3D11 SWAPCHAIN LIVE • KLATKA: 1420", m_preview_dynamic_overlay); // PT_DEV_ONLY: capture-suite fixture
	data->setObjectName("PlayTapeStudioPreviewData");
	data->setWordWrap(true);
	row->addWidget(data, 1);
	auto *badge = new QLabel("DIRECTX 12 HOOK", m_preview_dynamic_overlay);
	badge->setObjectName("PlayTapeStudioPreviewBadge");
	row->addWidget(badge);
	canvas_layout->addWidget(m_preview_dynamic_overlay, 0, Qt::AlignTop);
	m_preview_dynamic_overlay->setVisible(false);
}

// Below about 1100 px of window the scene list steps aside (the combo stays) and labels shrink.
void StudioView::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	const bool narrow = event->size().width() < 1000;
	m_sidebar->setFixedWidth(narrow ? 196 : 248);
	m_scene_section->setVisible(!narrow);
	m_preview_label->setVisible(!narrow);
	m_selected_source_card->set_compact(narrow);
}

QWidget *StudioView::canvas_container() const
{
	return m_canvas_holder;
}

void StudioView::set_canvas_hint_visible(bool visible)
{
	m_canvas_hint_wanted = visible;
	update_canvas_hint();
}

// One message at a time: the paused preview already explains the empty canvas.
void StudioView::update_canvas_hint()
{
	m_studio_canvas_hint->setVisible(m_canvas_hint_wanted && m_preview_placeholder->isHidden());
}

void StudioView::set_preview_enabled(bool enabled)
{
	m_preview_placeholder->setVisible(!enabled);
	m_preview_toggle->setChecked(enabled);
	update_canvas_hint();
}

void StudioView::refresh_profile_tooltip()
{
	const int index = m_profile_combo->currentIndex();
	const QString full = index >= 0 ? m_profile_combo->itemData(index, Qt::ToolTipRole).toString() : QString();
	m_profile_combo->setToolTip(full.isEmpty() ? m_profile_combo->currentText() : full);
}

void StudioView::set_sources_available(bool available)
{
	m_sources_empty_card->setVisible(!available);
	m_sources_list->setVisible(available);
	const int layers = available ? m_sources_list->count() : 0;
	m_layer_count->setText(QString::number(layers));
	m_sources_list->setMaximumHeight(layers * 42 + 4); // the add button follows the last layer
	m_center->setCurrentIndex(available ? 0 : 1);
}

void StudioView::set_profile_pin(bool pinned, const QString &text)
{
	m_profile_pin_btn->setToolTip(text);
	m_profile_pin_btn->setAccessibleName(text);
	m_profile_pin_btn->setIcon(IconHelper::pin_icon(pinned, 15, theme_color(pinned ? "@warning@" : "@textSecondary@")));
	if (m_profile_pin_btn->property("profilePinned").toBool() != pinned) {
		m_profile_pin_btn->setProperty("profilePinned", pinned);
		m_profile_pin_btn->style()->unpolish(m_profile_pin_btn);
		m_profile_pin_btn->style()->polish(m_profile_pin_btn);
		m_profile_pin_btn->update();
	}
}

void StudioView::show_profile_saved()
{
	m_profile_saved_indicator->setVisible(true);
	QTimer::singleShot(2500, this, [this]() { m_profile_saved_indicator->setVisible(false); });
}

void StudioView::set_selected_source(obs_sceneitem_t *item)
{
	m_selected_source_card->set_item(item);
}

void StudioView::set_preview_dynamic_overlay_visible(bool visible)
{
	m_preview_dynamic_overlay->setVisible(visible);
	if (visible) {
		m_preview_dynamic_overlay->raise();
	}
	set_dynamic_test_pattern_enabled(visible);
}

void StudioView::set_dynamic_test_pattern_enabled(bool enabled)
{
	m_test_pattern_canvas->setVisible(enabled);
	if (enabled) {
		m_test_pattern_canvas->raise();
		m_test_pattern_canvas->update();
		m_preview_placeholder->setVisible(false);
	}
}

} // namespace playtape::frontend
