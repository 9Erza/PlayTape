#include "frontend/views/selected_source_card.hpp"

#include "frontend/icon_helper.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/workspace_theme.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

namespace playtape::frontend {

SelectedSourceCard::SelectedSourceCard(QWidget *parent) : QFrame(parent)
{
	setObjectName("PlayTapeSelectedSourceCard");
	setFixedHeight(48);
	auto *bar = new QHBoxLayout(this);
	bar->setContentsMargins(12, 0, 6, 0);
	bar->setSpacing(8);

	m_icon = new QLabel(this);
	bar->addWidget(m_icon);
	m_title = new QLabel(this);
	m_title->setObjectName("PlayTapeStudioSelectedName");
	m_title->setTextFormat(Qt::PlainText);
	m_title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	m_title->setMinimumWidth(60);
	bar->addWidget(m_title, 1);

	m_actions_container = new QWidget(this);
	m_actions_container->setObjectName("PlayTapeStudioSourceActions");
	auto *actions = new QHBoxLayout(m_actions_container);
	actions->setContentsMargins(0, 0, 0, 0);
	actions->setSpacing(4);
	build_transforms(actions);
	actions->addSpacing(12);
	build_object_actions(actions);
	bar->addWidget(m_actions_container);
	set_item(nullptr);
}

QPushButton *SelectedSourceCard::add_button(QHBoxLayout *bar, const char *css_class, const QString &text,
					    const QString &tooltip, void (SelectedSourceCard::*signal)())
{
	auto *button = new QPushButton(text, m_actions_container);
	button->setProperty("class", css_class);
	button->setCursor(Qt::PointingHandCursor);
	button->setToolTip(tooltip);
	button->setAccessibleName(tooltip);
	connect(button, &QPushButton::clicked, this, signal);
	bar->addWidget(button);
	return button;
}

void SelectedSourceCard::build_transforms(QHBoxLayout *bar)
{
	add_button(bar, "PlayTapeLinkBtn", tr_text("PlayTape.Studio.FitToScreen", "Dopasuj"),
		   tr_text("PlayTape.Studio.FitTooltip", "Dopasuj do ekranu z zachowaniem proporcji"),
		   &SelectedSourceCard::fit_requested)
		->setObjectName("PlayTapeStudioFitBtn");
	add_button(bar, "PlayTapeLinkBtn", tr_text("PlayTape.Studio.CenterToScreen", "Środek"),
		   tr_text("PlayTape.Studio.CenterTooltip", "Wyśrodkuj źródło na ekranie"),
		   &SelectedSourceCard::center_requested)
		->setObjectName("PlayTapeStudioCenterBtn");
	add_button(bar, "PlayTapeLinkBtn", tr_text("PlayTape.Studio.StretchToScreen", "Rozciąg"),
		   tr_text("PlayTape.Studio.StretchTooltip", "Rozciągnij do pełnego ekranu bez zachowania proporcji"),
		   &SelectedSourceCard::stretch_requested)
		->setObjectName("PlayTapeStudioStretchBtn");
	add_button(bar, "PlayTapeLinkBtn", tr_text("PlayTape.Studio.ResetTransform", "Resetuj"),
		   tr_text("PlayTape.Studio.ResetTooltip", "Przywróć domyślny rozmiar i transformację 1:1"),
		   &SelectedSourceCard::reset_requested)
		->setObjectName("PlayTapeStudioResetBtn");
}

// Layer order, the OBS dialogs and removal.
void SelectedSourceCard::build_object_actions(QHBoxLayout *bar)
{
	const QColor ink = theme_color("@text@");
	add_button(bar, "PlayTapeSecondaryBtn", {}, tr_text("PlayTape.Studio.MoveUp", "Przesuń warstwę w górę"),
		   &SelectedSourceCard::up_requested)
		->setIcon(IconHelper::arrow_up_icon(14, ink));
	add_button(bar, "PlayTapeSecondaryBtn", {}, tr_text("PlayTape.Studio.MoveDown", "Przesuń warstwę w dół"),
		   &SelectedSourceCard::down_requested)
		->setIcon(IconHelper::arrow_down_icon(14, ink));
	m_properties_btn = add_button(bar, "PlayTapeSecondaryBtn", {},
				      tr_text("PlayTape.Studio.Properties", "Właściwości..."),
				      &SelectedSourceCard::properties_requested);
	m_properties_btn->setIcon(IconHelper::settings_icon(14, ink));
	m_filters_btn = add_button(bar, "PlayTapeSecondaryBtn", {}, tr_text("PlayTape.Studio.Filters", "Filtry..."),
				   &SelectedSourceCard::filters_requested);
	m_filters_btn->setIcon(IconHelper::filters_icon(14, ink));
	add_button(bar, "PlayTapeDangerBtn", {},
		   tr_text("PlayTape.Studio.RemoveTooltip", "Usuń zaznaczone źródło z kompozycji"),
		   &SelectedSourceCard::remove_requested)
		->setIcon(IconHelper::trash_icon(14, theme_color("@danger@")));
	set_compact(false);
}

void SelectedSourceCard::set_compact(bool compact)
{
	for (auto *button : {m_properties_btn, m_filters_btn}) {
		button->setText(compact ? QString() : button->toolTip().remove(QLatin1String("...")));
	}
}

void SelectedSourceCard::set_item(obs_sceneitem_t *item)
{
	m_actions_container->setVisible(item != nullptr);
	m_actions_container->setEnabled(item != nullptr);
	m_icon->setVisible(item != nullptr);
	if (!item) {
		m_title->setText(tr_text("PlayTape.Studio.SelectedNone", "Brak zaznaczonego źródła"));
		m_title->setToolTip({});
		return;
	}

	obs_source_t *source = obs_sceneitem_get_source(item);
	const char *name = source ? obs_source_get_name(source) : nullptr;
	const char *id = source ? obs_source_get_id(source) : nullptr;
	const auto source_name = name ? QString::fromUtf8(name) : tr_text("PlayTape.Studio.SourceFallback", "źródło");
	m_title->setText(source_name);
	m_title->setToolTip(source_name);
	const QColor accent = theme_color("@accent@");
	m_icon->setPixmap(IconHelper::source_icon(QString::fromUtf8(id ? id : ""), 16, accent).pixmap(16, 16));
	m_properties_btn->setEnabled(source != nullptr);
	m_filters_btn->setEnabled(source != nullptr);
}

} // namespace playtape::frontend
