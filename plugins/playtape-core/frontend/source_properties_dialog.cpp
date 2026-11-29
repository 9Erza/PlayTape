#include "source_properties_dialog.hpp"
#include "tr_text.hpp"
#include "workspace_theme.hpp"

#include <obs.hpp>
#include <obs-data.h>
#include <obs-frontend-api.h>
#include <properties-view.hpp>

#include <QApplication>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace playtape::frontend {

SourcePropertiesDialog::SourcePropertiesDialog(obs_source_t *source, QWidget *parent)
	: QDialog(parent)
{
	setObjectName(QStringLiteral("PlayTapeSourceProperties"));
	setWindowIcon(qApp->windowIcon());
	setWindowTitle(tr_text("PlayTape.SourceProperties.Title", "Właściwości źródła"));
	setMinimumSize(480, 420);
	setStyleSheet(get_playtape_source_dialog_stylesheet());

	m_source = source ? obs_source_get_ref(source) : nullptr;
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(18, 16, 18, 16);
	layout->setSpacing(12);

	if (!m_source) {
		auto *error = new QLabel(tr_text("PlayTape.SourceProperties.NoSource", "Brak wybranego źródła."), this);
		error->setWordWrap(true);
		layout->addWidget(error);
		m_buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
		connect(m_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
		layout->addWidget(m_buttons);
		return;
	}

	const char *name = obs_source_get_name(m_source);
	setWindowTitle(tr_text("PlayTape.SourceProperties.TitleNamed", "Właściwości: %1")
			       .arg(name ? QString::fromUtf8(name) : QStringLiteral("PlayTape")));

	auto *current = obs_source_get_settings(m_source);
	m_old_settings = obs_data_create();
	obs_data_apply(m_old_settings, current);

	m_view = new OBSPropertiesView(current, m_source, (PropertiesReloadCallback)obs_source_properties,
				       nullptr, (PropertiesVisualUpdateCb)obs_source_update);
	m_view->setMinimumHeight(220);
	connect(m_view, &OBSPropertiesView::Changed, this, [this]() { m_dirty = true; });
	layout->addWidget(m_view, 1);

	m_buttons = new QDialogButtonBox(this);
	auto *defaults = m_buttons->addButton(tr_text("PlayTape.SourceProperties.Defaults", "Domyślne"),
					      QDialogButtonBox::ResetRole);
	auto *ok = m_buttons->addButton(QDialogButtonBox::Ok);
	auto *cancel = m_buttons->addButton(QDialogButtonBox::Cancel);
	connect(defaults, &QPushButton::clicked, this, &SourcePropertiesDialog::restore_defaults);
	connect(ok, &QPushButton::clicked, this, [this]() { apply_or_revert(true); });
	connect(cancel, &QPushButton::clicked, this, [this]() { apply_or_revert(false); });
	layout->addWidget(m_buttons);

	obs_data_release(current);
}

SourcePropertiesDialog::~SourcePropertiesDialog()
{
	// Tear down the properties view before dropping the source reference; the
	// view keeps settings and a weak source reference alive until it is gone.
	delete m_view;
	m_view = nullptr;

	if (m_old_settings) {
		obs_data_release(m_old_settings);
		m_old_settings = nullptr;
	}
	if (m_source) {
		// Source settings are part of the scene collection; persist them like
		// the OBS properties dialog does when it closes.
		if (m_dirty) {
			obs_frontend_save();
		}
		obs_source_release(m_source);
		m_source = nullptr;
	}
}

void SourcePropertiesDialog::restore_defaults()
{
	if (!m_source || !m_view) return;
	obs_data_t *settings = obs_source_get_settings(m_source);
	obs_data_clear(settings);
	if (!m_view->DeferUpdate()) {
		obs_source_update(m_source, nullptr);
	}
	obs_data_release(settings);
	m_view->ReloadProperties();
	m_dirty = true;
}

void SourcePropertiesDialog::apply_or_revert(bool accept)
{
	if (m_source && m_view) {
		if (m_view->DeferUpdate()) {
			if (accept) {
				m_view->UpdateSettings();
			} else {
				// Deferred sources read their settings object, so revert
				// its contents instead of calling obs_source_update().
				obs_data_t *settings = obs_source_get_settings(m_source);
				obs_data_clear(settings);
				obs_data_apply(settings, m_old_settings);
				obs_data_release(settings);
			}
		} else if (!accept) {
			obs_source_update(m_source, m_old_settings);
		}
	}
	if (accept) {
		m_dirty = true;
		QDialog::accept();
	} else {
		QDialog::reject();
	}
}

} // namespace playtape::frontend
