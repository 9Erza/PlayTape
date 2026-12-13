#include "frontend/views/selected_source_card.hpp"

#include "frontend/icon_helper.hpp"
#include "frontend/tr_text.hpp"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace playtape::frontend {

SelectedSourceCard::SelectedSourceCard(QWidget *parent) : QFrame(parent)
{
	setObjectName("PlayTapeSelectedSourceCard");
	setProperty("class", "PlayTapeCard");
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(8, 8, 8, 8);
	layout->setSpacing(6);

	m_title = new QLabel(tr_text("PlayTape.Studio.SelectedNone", "Brak zaznaczonego źródła"), this);
	m_title->setProperty("class", "ptCardTitle");
	m_title->setWordWrap(true);
	m_title->setTextFormat(Qt::PlainText);
	layout->addWidget(m_title);

	const auto make_metadata = [this](const char *name) {
		auto *label = new QLabel(this);
		label->setObjectName(QString::fromLatin1(name));
		label->setTextFormat(Qt::PlainText);
		label->setWordWrap(true);
		return label;
	};

	m_type = make_metadata("PlayTapeStudioSourceType");
	layout->addWidget(m_type);

	auto *status_row = new QHBoxLayout();
	status_row->setSpacing(8);
	m_visibility = make_metadata("PlayTapeStudioSourceVisibility");
	m_lock = make_metadata("PlayTapeStudioSourceLock");
	status_row->addWidget(m_visibility, 1, Qt::AlignTop);
	status_row->addWidget(m_lock, 1, Qt::AlignTop);
	layout->addLayout(status_row);

	m_transform = make_metadata("PlayTapeStudioSourceTransform");
	layout->addWidget(m_transform);

	m_actions_container = new QWidget(this);
	m_actions_container->setObjectName("PlayTapeStudioSourceActions");
	auto *actions_layout = new QVBoxLayout(m_actions_container);
	actions_layout->setContentsMargins(0, 0, 0, 0);
	actions_layout->setSpacing(4);

	// Quick Transform Grid
	auto *trans_grid = new QGridLayout();
	trans_grid->setSpacing(4);

	m_fit_btn = new QPushButton(tr_text("PlayTape.Studio.FitToScreen", "Dopasuj"), this);
	m_fit_btn->setObjectName("PlayTapeStudioFitBtn");
	m_fit_btn->setIcon(IconHelper::fit_icon(13, QColor("#cbd5e1")));
	m_fit_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_fit_btn->setStyleSheet("font-size: 10px; padding: 2px 4px;");
	m_fit_btn->setIconSize(QSize(12, 12));
	m_fit_btn->setMinimumHeight(28);
	m_fit_btn->setToolTip(tr_text("PlayTape.Studio.FitTooltip", "Dopasuj do ekranu z zachowaniem proporcji"));
	connect(m_fit_btn, &QPushButton::clicked, this, &SelectedSourceCard::fit_requested);
	trans_grid->addWidget(m_fit_btn, 0, 0);

	m_center_btn = new QPushButton(tr_text("PlayTape.Studio.CenterToScreen", "Środek"), this);
	m_center_btn->setObjectName("PlayTapeStudioCenterBtn");
	m_center_btn->setIcon(IconHelper::center_icon(13, QColor("#cbd5e1")));
	m_center_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_center_btn->setStyleSheet("font-size: 10px; padding: 2px 4px;");
	m_center_btn->setIconSize(QSize(12, 12));
	m_center_btn->setMinimumHeight(28);
	m_center_btn->setToolTip(tr_text("PlayTape.Studio.CenterTooltip", "Wyśrodkuj źródło na ekranie"));
	connect(m_center_btn, &QPushButton::clicked, this, &SelectedSourceCard::center_requested);
	trans_grid->addWidget(m_center_btn, 0, 1);

	m_stretch_btn = new QPushButton(tr_text("PlayTape.Studio.StretchToScreen", "Rozciąg"), this);
	m_stretch_btn->setObjectName("PlayTapeStudioStretchBtn");
	m_stretch_btn->setIcon(IconHelper::stretch_icon(13, QColor("#cbd5e1")));
	m_stretch_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_stretch_btn->setStyleSheet("font-size: 10px; padding: 2px 4px;");
	m_stretch_btn->setIconSize(QSize(12, 12));
	m_stretch_btn->setMinimumHeight(28);
	m_stretch_btn->setToolTip(
		tr_text("PlayTape.Studio.StretchTooltip", "Rozciągnij do pełnego ekranu bez zachowania proporcji"));
	connect(m_stretch_btn, &QPushButton::clicked, this, &SelectedSourceCard::stretch_requested);
	trans_grid->addWidget(m_stretch_btn, 1, 0); // AP-06b: 2x2 grid fits the narrower properties panel

	m_reset_btn = new QPushButton(tr_text("PlayTape.Studio.ResetTransform", "Resetuj"), this);
	m_reset_btn->setObjectName("PlayTapeStudioResetBtn");
	m_reset_btn->setIcon(IconHelper::reset_icon(13, QColor("#cbd5e1")));
	m_reset_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_reset_btn->setStyleSheet("font-size: 10px; padding: 2px 4px;");
	m_reset_btn->setIconSize(QSize(12, 12));
	m_reset_btn->setMinimumHeight(28);
	m_reset_btn->setToolTip(
		tr_text("PlayTape.Studio.ResetTooltip", "Przywróć domyślny rozmiar i transformację 1:1"));
	connect(m_reset_btn, &QPushButton::clicked, this, &SelectedSourceCard::reset_requested);
	trans_grid->addWidget(m_reset_btn, 1, 1);

	actions_layout->addLayout(trans_grid);

	// Properties and Filters action buttons
	auto *btn_row = new QHBoxLayout();
	btn_row->setSpacing(6);

	m_properties_btn = new QPushButton(tr_text("PlayTape.Studio.Properties", "Właściwości..."), this);
	m_properties_btn->setIcon(IconHelper::settings_icon(12, QColor("#cbd5e1")));
	m_properties_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_properties_btn->setMinimumHeight(26);
	connect(m_properties_btn, &QPushButton::clicked, this, &SelectedSourceCard::properties_requested);
	btn_row->addWidget(m_properties_btn);

	m_filters_btn = new QPushButton(tr_text("PlayTape.Studio.Filters", "Filtry..."), this);
	m_filters_btn->setIcon(IconHelper::filters_icon(12, QColor("#cbd5e1")));
	m_filters_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_filters_btn->setMinimumHeight(26);
	connect(m_filters_btn, &QPushButton::clicked, this, &SelectedSourceCard::filters_requested);
	btn_row->addWidget(m_filters_btn);

	actions_layout->addLayout(btn_row);
	layout->addWidget(m_actions_container);
	set_item(nullptr);
}

void SelectedSourceCard::set_item(obs_sceneitem_t *item)
{
	if (!item) {
		m_title->setText(tr_text("PlayTape.Studio.SelectedNone", "Brak zaznaczonego źródła"));
		m_type->hide();
		m_visibility->hide();
		m_lock->hide();
		m_transform->hide();
		m_transform->setToolTip({});
		m_properties_btn->setEnabled(false);
		m_filters_btn->setEnabled(false);
		m_fit_btn->setEnabled(false);
		m_center_btn->setEnabled(false);
		m_stretch_btn->setEnabled(false);
		m_reset_btn->setEnabled(false);
		m_actions_container->hide();
		return;
	}

	obs_source_t *source = obs_sceneitem_get_source(item);
	const char *name = source ? obs_source_get_name(source) : nullptr;
	const char *id = source ? obs_source_get_id(source) : nullptr;
	const char *type = id ? obs_source_get_display_name(id) : nullptr;
	bool visible = obs_sceneitem_visible(item);
	bool locked = obs_sceneitem_locked(item);

	struct vec2 pos;
	struct vec2 scale;
	obs_sceneitem_get_pos(item, &pos);
	obs_sceneitem_get_scale(item, &scale);

	const auto source_name = name ? QString::fromUtf8(name) : tr_text("PlayTape.Studio.SourceFallback", "źródło");
	m_title->setText(tr_text("PlayTape.Studio.SelectedTitle", "Wybrane źródło: %1").arg(source_name));
	m_type->setText(tr_text("PlayTape.Studio.SelectedType", "Typ: %1")
				.arg(type && *type ? QString::fromUtf8(type) : QString::fromUtf8(id ? id : "—")));
	m_visibility->setText(visible ? tr_text("PlayTape.Studio.SelectedVisible", "Widoczność: Widoczne")
				      : tr_text("PlayTape.Studio.SelectedHidden", "Widoczność: Ukryte"));
	m_lock->setText(locked ? tr_text("PlayTape.Studio.SelectedLocked", "Blokada: Zablokowane")
			       : tr_text("PlayTape.Studio.SelectedUnlocked", "Blokada: Odblokowane"));
	m_transform->setText(tr_text("PlayTape.Studio.SelTransform", "Pozycja: (%1, %2) • Skala: (%3, %4)")
				     .arg(QString::number(pos.x, 'f', 0), QString::number(pos.y, 'f', 0),
					  QString::number(scale.x, 'f', 2), QString::number(scale.y, 'f', 2)));
	m_type->show();
	m_visibility->show();
	m_lock->show();
	m_transform->show();
	m_transform->setToolTip(m_transform->text());

	m_properties_btn->setEnabled(source != nullptr);
	m_filters_btn->setEnabled(source != nullptr);
	m_fit_btn->setEnabled(true);
	m_center_btn->setEnabled(true);
	m_stretch_btn->setEnabled(true);
	m_reset_btn->setEnabled(true);
	m_actions_container->show();
}

} // namespace playtape::frontend
