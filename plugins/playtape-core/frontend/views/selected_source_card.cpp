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
	setProperty("class", "PlayTapeCard");
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(8, 8, 8, 8);
	layout->setSpacing(6);

	m_title = new QLabel(tr_text("PlayTape.Studio.SelectedNone", "Brak zaznaczonego źródła"), this);
	m_title->setStyleSheet("font-size: 12px; font-weight: 700; color: #FFFFFF;");
	m_title->setWordWrap(true);
	layout->addWidget(m_title);

	m_details = new QLabel(tr_text("PlayTape.Studio.SelDetailsEmpty", "Typ: -- • Widoczne • Odblokowane"), this);
	m_details->setStyleSheet("color: #8995A9; font-size: 10px;");
	m_details->setWordWrap(false);
	layout->addWidget(m_details);

	m_transform = new QLabel(tr_text("PlayTape.Studio.SelTransformEmpty", "Pozycja: (0, 0) • Skala: (1.0, 1.0)"), this);
	m_transform->setStyleSheet("color: #8B7BFF; font-size: 10px; font-weight: 600;");
	m_transform->setWordWrap(false);
	layout->addWidget(m_transform);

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
	trans_grid->addWidget(m_stretch_btn, 0, 2);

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
	trans_grid->addWidget(m_reset_btn, 0, 3);

	layout->addLayout(trans_grid);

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

	layout->addLayout(btn_row);
}

void SelectedSourceCard::set_item(obs_sceneitem_t *item)
{
	if (!item) {
		m_title->setText(tr_text("PlayTape.Studio.SelectedNone", "Brak zaznaczonego źródła"));
		m_details->setText(tr_text("PlayTape.Studio.SelDetailsNone", "Typ: -- • -- • --"));
		m_transform->setText(tr_text("PlayTape.Studio.SelTransformNone", "Pozycja: -- • Skala: --"));
		m_properties_btn->setEnabled(false);
		m_filters_btn->setEnabled(false);
		m_fit_btn->setEnabled(false);
		m_center_btn->setEnabled(false);
		m_stretch_btn->setEnabled(false);
		m_reset_btn->setEnabled(false);
		return;
	}

	obs_source_t *source = obs_sceneitem_get_source(item);
	const char *name = source ? obs_source_get_name(source) : "Unnamed";
	const char *id = source ? obs_source_get_id(source) : "unknown";
	bool visible = obs_sceneitem_visible(item);
	bool locked = obs_sceneitem_locked(item);

	struct vec2 pos;
	struct vec2 scale;
	obs_sceneitem_get_pos(item, &pos);
	obs_sceneitem_get_scale(item, &scale);

	m_title->setText(
		tr_text("PlayTape.Studio.SelectedTitle", "Wybrane źródło: %1").arg(QString::fromUtf8(name)));
	QString vis_str = visible ? tr_text("PlayTape.Studio.SelectedVisible", "Widoczne")
				  : tr_text("PlayTape.Studio.SelectedHidden", "Ukryte");
	QString lock_str = locked ? tr_text("PlayTape.Studio.SelectedLocked", "Zablokowane")
				  : tr_text("PlayTape.Studio.SelectedUnlocked", "Odblokowane");

	m_details->setText(QString(tr_text("PlayTape.Studio.SelDetails", "Typ: %1 • %2 • %3")).arg(QString::fromUtf8(id)).arg(vis_str).arg(lock_str));
	m_details->setToolTip(m_details->text());
	m_transform->setText(QString(tr_text("PlayTape.Studio.SelTransform", "Pozycja: (%1, %2) • Skala: (%3, %4)"))
				     .arg(QString::number(pos.x, 'f', 0))
				     .arg(QString::number(pos.y, 'f', 0))
				     .arg(QString::number(scale.x, 'f', 2))
				     .arg(QString::number(scale.y, 'f', 2)));
	m_transform->setToolTip(m_transform->text());

	m_properties_btn->setEnabled(source != nullptr);
	m_filters_btn->setEnabled(source != nullptr);
	m_fit_btn->setEnabled(true);
	m_center_btn->setEnabled(true);
	m_stretch_btn->setEnabled(true);
	m_reset_btn->setEnabled(true);
}

} // namespace playtape::frontend
