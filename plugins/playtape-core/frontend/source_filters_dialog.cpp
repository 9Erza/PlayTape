#include "source_filters_dialog.hpp"
#include "tr_text.hpp"
#include "workspace_theme.hpp"

#include <obs.hpp>
#include <obs-data.h>
#include <obs-frontend-api.h>
#include <properties-view.hpp>

#include <QAbstractItemModel>
#include <QApplication>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <QVector>

namespace playtape::frontend {

namespace {

obs_source *filter_from_item(QListWidgetItem *item)
{
	if (!item) return nullptr;
	return reinterpret_cast<obs_source *>(item->data(Qt::UserRole).value<quintptr>());
}

QString source_name(obs_source *source)
{
	const char *name = source ? obs_source_get_name(source) : nullptr;
	return name ? QString::fromUtf8(name) : QString();
}

// Mirrors OBSBasicFilters::filter_compatible. The dialog has one list, so a
// filter is offered when it is compatible as an effect or as an async filter.
bool filter_compatible(bool async, uint32_t source_flags, uint32_t filter_flags)
{
	const bool filter_video = (filter_flags & OBS_SOURCE_VIDEO) != 0;
	const bool filter_async = (filter_flags & OBS_SOURCE_ASYNC) != 0;
	const bool filter_audio = (filter_flags & OBS_SOURCE_AUDIO) != 0;
	const bool audio = (source_flags & OBS_SOURCE_AUDIO) != 0;
	const bool audio_only = (source_flags & OBS_SOURCE_VIDEO) == 0;
	const bool async_source = (source_flags & OBS_SOURCE_ASYNC) != 0;

	if (async && ((audio_only && filter_video) || (!audio && !async_source) || (filter_audio && !audio) ||
		      (!async_source && !filter_audio))) {
		return false;
	}

	return (async && (filter_audio || filter_async)) || (!async && !filter_audio && !filter_async);
}

QString unique_filter_name(obs_source *source, const QString &base)
{
	QString candidate = base;
	for (int i = 2;; ++i) {
		obs_source_t *existing = obs_source_get_filter_by_name(source, candidate.toUtf8().constData());
		if (!existing) {
			return candidate;
		}
		obs_source_release(existing);
		candidate = QStringLiteral("%1 %2").arg(base).arg(i);
	}
}

} // namespace

SourceFiltersDialog::SourceFiltersDialog(obs_source *source, QWidget *parent) : QDialog(parent)
{
	setObjectName(QStringLiteral("PlayTapeSourceFilters"));
	setWindowIcon(qApp->windowIcon());
	setWindowTitle(tr_text("PlayTape.Filters.Title", "Filtry źródła"));
	setMinimumSize(680, 460);
	setStyleSheet(get_playtape_source_dialog_stylesheet());

	m_source = source ? obs_source_get_ref(source) : nullptr;

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(18, 16, 18, 16);
	layout->setSpacing(12);

	if (!m_source) {
		auto *error = new QLabel(tr_text("PlayTape.Filters.NoSource", "Brak wybranego źródła."), this);
		error->setWordWrap(true);
		layout->addWidget(error);

		auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
		connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
		layout->addWidget(buttons);
		return;
	}

	setWindowTitle(tr_text("PlayTape.Filters.TitleNamed", "Filtry: %1").arg(source_name(m_source)));

	auto *body = new QHBoxLayout;
	body->setSpacing(14);

	auto *left = new QVBoxLayout;
	left->setSpacing(8);
	m_list = new QListWidget(this);
	m_list->setObjectName(QStringLiteral("PlayTapeFilterList"));
	m_list->setMinimumWidth(230);
	m_list->setDragDropMode(QAbstractItemView::InternalMove);
	m_list->setSelectionMode(QAbstractItemView::SingleSelection);
	left->addWidget(m_list, 1);

	auto *list_buttons = new QHBoxLayout;
	list_buttons->setSpacing(8);
	m_add = new QPushButton(tr_text("PlayTape.Filters.Add", "Dodaj filtr"), this);
	m_remove = new QPushButton(tr_text("PlayTape.Filters.Remove", "Usuń filtr"), this);
	list_buttons->addWidget(m_add);
	list_buttons->addWidget(m_remove);
	left->addLayout(list_buttons);

	m_defaults = new QPushButton(tr_text("PlayTape.Filters.Defaults", "Domyślne"), this);
	left->addWidget(m_defaults);
	body->addLayout(left, 0);

	m_properties_layout = new QVBoxLayout;
	m_properties_layout->setContentsMargins(0, 0, 0, 0);
	m_properties_layout->setSpacing(0);
	body->addLayout(m_properties_layout, 1);

	layout->addLayout(body, 1);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	layout->addWidget(buttons);

	connect(m_list, &QListWidget::currentItemChanged, this,
		[this](QListWidgetItem *current, QListWidgetItem *) { show_filter(filter_from_item(current)); });
	connect(m_list, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
		if (!m_refreshing) {
			set_filter_enabled(item);
		}
	});
	connect(m_list, &QListWidget::itemDoubleClicked, this,
		[this](QListWidgetItem *item) { rename_filter(item); });
	connect(m_list->model(), &QAbstractItemModel::rowsMoved, this, [this]() {
		if (m_refreshing) return;
		// Persist the visual order, highest index last.
		for (int i = 0; i < m_list->count(); ++i) {
			if (obs_source *filter = filter_from_item(m_list->item(i))) {
				obs_source_filter_set_index(m_source, filter, static_cast<size_t>(i));
			}
		}
		m_dirty = true;
	});
	connect(m_add, &QPushButton::clicked, this, &SourceFiltersDialog::add_filter);
	connect(m_remove, &QPushButton::clicked, this, &SourceFiltersDialog::remove_filter);
	connect(m_defaults, &QPushButton::clicked, this, &SourceFiltersDialog::restore_defaults);

	refresh_list();
}

SourceFiltersDialog::~SourceFiltersDialog()
{
	// Destroy the properties view before dropping the source reference.
	delete m_view;
	m_view = nullptr;

	if (m_source) {
		// Filters are part of the scene collection; persist added, removed,
		// renamed and reordered filters when the dialog closes.
		if (m_dirty) {
			obs_frontend_save();
		}
		obs_source_release(m_source);
		m_source = nullptr;
	}
}

obs_source *SourceFiltersDialog::current_filter() const
{
	return m_list ? filter_from_item(m_list->currentItem()) : nullptr;
}

void SourceFiltersDialog::refresh_list(const QString &select_name)
{
	const QString previous_name = select_name.isEmpty() ? source_name(current_filter()) : select_name;

	m_refreshing = true;
	m_list->clear();
	obs_source_enum_filters(
		m_source,
		[](obs_source_t *, obs_source_t *filter, void *ptr) {
			auto *self = static_cast<SourceFiltersDialog *>(ptr);
			auto *item = new QListWidgetItem(source_name(filter));
			item->setData(Qt::UserRole, QVariant::fromValue(reinterpret_cast<quintptr>(filter)));
			item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
			item->setCheckState(obs_source_enabled(filter) ? Qt::Checked : Qt::Unchecked);
			self->m_list->addItem(item);
		},
		this);
	m_refreshing = false;

	int row = -1;
	for (int i = 0; i < m_list->count(); ++i) {
		if (m_list->item(i)->text() == previous_name) {
			row = i;
			break;
		}
	}
	if (row < 0 && m_list->count() > 0) {
		row = 0;
	}
	m_list->setCurrentRow(row);
	if (row < 0) {
		show_filter(nullptr);
	}
	update_actions();
}

void SourceFiltersDialog::update_actions()
{
	const bool has_filter = current_filter() != nullptr;
	m_remove->setEnabled(has_filter);
	m_defaults->setEnabled(has_filter);
}

void SourceFiltersDialog::show_filter(obs_source *filter)
{
	delete m_view;
	m_view = nullptr;
	update_actions();

	if (!filter) {
		return;
	}

	obs_data_t *settings = obs_source_get_settings(filter);
	m_view = new OBSPropertiesView(settings, filter, (PropertiesReloadCallback)obs_source_properties, nullptr,
				       (PropertiesVisualUpdateCb)obs_source_update);
	obs_data_release(settings);
	m_view->setMinimumHeight(220);
	connect(m_view, &OBSPropertiesView::Changed, this, [this]() { m_dirty = true; });
	m_properties_layout->addWidget(m_view);
}

void SourceFiltersDialog::add_filter()
{
	if (!m_source) return;

	const uint32_t source_flags = obs_source_get_output_flags(m_source);
	QStringList names;
	QVector<std::string> ids;
	const char *type_id = nullptr;
	size_t index = 0;
	while (obs_enum_filter_types(index++, &type_id)) {
		const uint32_t flags = obs_get_source_output_flags(type_id);
		if (flags & (OBS_SOURCE_DEPRECATED | OBS_SOURCE_CAP_DISABLED | OBS_SOURCE_CAP_OBSOLETE)) {
			continue;
		}
		if (!filter_compatible(true, source_flags, flags) && !filter_compatible(false, source_flags, flags)) {
			continue;
		}
		const char *display = obs_source_get_display_name(type_id);
		if (!display) continue;
		names << QString::fromUtf8(display);
		ids.emplace_back(type_id);
	}

	if (names.isEmpty()) {
		QMessageBox::information(this, tr_text("PlayTape.Filters.AddTitle", "Dodaj filtr"),
					 tr_text("PlayTape.Filters.NoCompatible",
						 "To źródło nie obsługuje żadnego dostępnego filtra."));
		return;
	}

	bool ok = false;
	const QString chosen = QInputDialog::getItem(this, tr_text("PlayTape.Filters.AddTitle", "Dodaj filtr"),
						     tr_text("PlayTape.Filters.AddPrompt", "Typ filtra:"), names, 0,
						     false, &ok);
	if (!ok || chosen.isEmpty()) return;

	const int picked = names.indexOf(chosen);
	if (picked < 0) return;
	const std::string id = ids[picked];

	bool name_ok = false;
	const QString default_name = unique_filter_name(m_source, chosen);
	const QString name = QInputDialog::getText(this, tr_text("PlayTape.Filters.NameTitle", "Nazwa filtra"),
						   tr_text("PlayTape.Filters.NamePrompt", "Nazwa:"),
						   QLineEdit::Normal, default_name, &name_ok)
				     .trimmed();
	if (!name_ok || name.isEmpty()) return;

	if (obs_source_t *duplicate = obs_source_get_filter_by_name(m_source, name.toUtf8().constData())) {
		obs_source_release(duplicate);
		QMessageBox::warning(this, tr_text("PlayTape.Filters.NameTitle", "Nazwa filtra"),
				     tr_text("PlayTape.Filters.NameExists",
					     "Filtr o tej nazwie już istnieje na tym źródle."));
		return;
	}

	obs_source_t *filter = obs_source_create(id.c_str(), name.toUtf8().constData(), nullptr, nullptr);
	if (!filter) {
		QMessageBox::warning(this, tr_text("PlayTape.Filters.AddTitle", "Dodaj filtr"),
				     tr_text("PlayTape.Filters.CreateFailed", "Nie udało się dodać filtra."));
		return;
	}
	obs_source_filter_add(m_source, filter);
	obs_source_release(filter);
	m_dirty = true;

	refresh_list(name);
}

void SourceFiltersDialog::remove_filter()
{
	obs_source *filter = current_filter();
	if (!m_source || !filter) return;

	const QString name = source_name(filter);
	if (QMessageBox::question(this, tr_text("PlayTape.Filters.RemoveTitle", "Usuń filtr"),
				  tr_text("PlayTape.Filters.RemoveText", "Usunąć filtr „%1”?").arg(name)) !=
	    QMessageBox::Yes) {
		return;
	}

	// Drop the selection before the filter is destroyed; refresh_list() reads
	// the current item to restore the selection.
	m_list->setCurrentRow(-1);
	obs_source_filter_remove(m_source, filter);
	m_dirty = true;
	refresh_list();
}

void SourceFiltersDialog::rename_filter(QListWidgetItem *item)
{
	obs_source *filter = filter_from_item(item);
	if (!m_source || !filter) return;

	bool ok = false;
	const QString name = QInputDialog::getText(this, tr_text("PlayTape.Filters.NameTitle", "Nazwa filtra"),
						   tr_text("PlayTape.Filters.NamePrompt", "Nazwa:"),
						   QLineEdit::Normal, source_name(filter), &ok)
				     .trimmed();
	if (!ok || name.isEmpty() || name == source_name(filter)) return;

	if (obs_source_t *duplicate = obs_source_get_filter_by_name(m_source, name.toUtf8().constData())) {
		obs_source_release(duplicate);
		QMessageBox::warning(this, tr_text("PlayTape.Filters.NameTitle", "Nazwa filtra"),
				     tr_text("PlayTape.Filters.NameExists",
					     "Filtr o tej nazwie już istnieje na tym źródle."));
		return;
	}

	obs_source_set_name(filter, name.toUtf8().constData());
	m_dirty = true;
	item->setText(name);
}

void SourceFiltersDialog::set_filter_enabled(QListWidgetItem *item)
{
	obs_source *filter = filter_from_item(item);
	if (!filter) return;
	obs_source_set_enabled(filter, item->checkState() == Qt::Checked);
	m_dirty = true;
}

void SourceFiltersDialog::restore_defaults()
{
	obs_source *filter = current_filter();
	if (!filter || !m_view) return;

	obs_data_t *settings = obs_source_get_settings(filter);
	obs_data_clear(settings);
	if (!m_view->DeferUpdate()) {
		obs_source_update(filter, nullptr);
	}
	obs_data_release(settings);
	m_view->ReloadProperties();
	m_dirty = true;
}

} // namespace playtape::frontend
