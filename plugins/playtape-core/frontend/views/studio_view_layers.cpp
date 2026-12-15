// APP-04: the Studio's left column: scenes and the layers of the current scene.

#include "frontend/views/studio_view.hpp"

#include "frontend/icon_helper.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/workspace_theme.hpp"

#include <QAction>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

// "Sceny 3": a section name with its count on the right.
QLabel *add_heading(QVBoxLayout *column, const QString &text, const char *count_name, QWidget *parent)
{
	auto *row = new QHBoxLayout();
	auto *title = new QLabel(text, parent);
	title->setObjectName("PlayTapeStudioSourcesTitle");
	row->addWidget(title, 1);
	auto *count = new QLabel(QStringLiteral("0"), parent);
	count->setObjectName(count_name);
	count->setProperty("class", "PlayTapeStudioCount");
	row->addWidget(count);
	column->addLayout(row);
	return count;
}

QPushButton *make_toggle(const QIcon &icon, const QString &name, QWidget *parent)
{
	auto *button = new QPushButton(icon, QString(), parent);
	button->setProperty("class", "PlayTapeLayerToggle");
	button->setFixedSize(28, 28);
	button->setFocusPolicy(Qt::TabFocus);
	button->setToolTip(name);
	button->setAccessibleName(name);
	return button;
}

} // namespace

void StudioView::build_sidebar(QHBoxLayout *body)
{
	m_sidebar = new QFrame(this);
	m_sidebar->setObjectName("StudioSidebar");
	m_sidebar->setFixedWidth(248);
	auto *column = new QVBoxLayout(m_sidebar);
	column->setContentsMargins(8, 12, 8, 8);
	column->setSpacing(8);
	build_scene_list(column);
	build_layer_list(column);
	body->addWidget(m_sidebar);
}

void StudioView::build_scene_list(QVBoxLayout *column)
{
	m_scene_section = new QWidget(m_sidebar);
	m_scene_section->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
	auto *section = new QVBoxLayout(m_scene_section);
	section->setContentsMargins(0, 0, 0, 0);
	section->setSpacing(6);
	m_scene_count = add_heading(section, tr_text("PlayTape.Studio.ScenesHeader", "Sceny"), "PlayTapeStudioSceneCount",
				    m_scene_section);
	m_scene_list = new QListWidget(m_scene_section);
	m_scene_list->setObjectName("PlayTapeStudioScenes");
	m_scene_list->setAccessibleName(tr_text("PlayTape.Studio.ScenesHeader", "Sceny"));
	// The combo holds the choice; the list only mirrors it.
	connect(m_scene_list, &QListWidget::currentRowChanged, this, [this](int row) {
		if (row >= 0) m_scene_combo->setCurrentIndex(row);
	});
	connect(m_scene_combo, &QComboBox::currentIndexChanged, m_scene_list,
		qOverload<int>(&QListWidget::setCurrentRow));
	section->addWidget(m_scene_list);
	auto *divider = new QFrame(m_scene_section);
	divider->setObjectName("PlayTapeStudioDivider");
	divider->setFixedHeight(1);
	section->addWidget(divider);
	column->addWidget(m_scene_section);
}

void StudioView::build_layer_list(QVBoxLayout *column)
{
	m_layer_count = add_heading(column, tr_text("PlayTape.Studio.LayersCaption", "Warstwy"), "PlayTapeStudioLayerCount",
				    m_sidebar);
	m_sources_list = new QListWidget(m_sidebar);
	m_sources_list->setObjectName("PlayTapeStudioLayers");
	m_sources_list->setAccessibleName(tr_text("PlayTape.Studio.LayersCaption", "Warstwy"));
	connect(m_sources_list, &QListWidget::currentRowChanged, this, &StudioView::source_selected);
	connect(m_sources_list, &QListWidget::itemDoubleClicked, this, &StudioView::source_double_clicked);
	build_layer_actions();
	column->addWidget(m_sources_list, 100);

	m_sources_empty_card = new QFrame(m_sidebar);
	m_sources_empty_card->setObjectName("PlayTapeStudioNoLayers");
	auto *empty = new QVBoxLayout(m_sources_empty_card);
	empty->setContentsMargins(8, 24, 8, 24);
	auto *icon = new QLabel(m_sources_empty_card);
	icon->setPixmap(IconHelper::studio_icon(24, theme_color("@textMuted@")).pixmap(24, 24));
	empty->addWidget(icon, 0, Qt::AlignCenter);
	auto *none = new QLabel(tr_text("PlayTape.Studio.NoLayers", "Brak warstw"), m_sources_empty_card);
	none->setProperty("class", "PlayTapeStudioCount");
	empty->addWidget(none, 0, Qt::AlignCenter);
	column->addWidget(m_sources_empty_card);
	m_sources_empty_card->setVisible(false);

	auto *add = new QPushButton(IconHelper::plus_icon(14, theme_color("@text@")),
				    tr_text("PlayTape.Studio.AddSource", "Dodaj źródło"), m_sidebar);
	add->setObjectName("PlayTapeStudioAddSource");
	add->setProperty("class", "PlayTapeSecondaryBtn");
	add->setToolTip(tr_text("PlayTape.Studio.AddSourceTip", "Dodaj źródło do sceny"));
	connect(add, &QPushButton::clicked, this, &StudioView::show_add_source_menu);
	column->addWidget(add);
	column->addStretch(1);
}

// Right-click (or F2 / Delete) on a layer: the rarer actions.
void StudioView::build_layer_actions()
{
	const auto add = [this](const QString &text, const QKeySequence &keys, void (StudioView::*signal)()) {
		auto *action = new QAction(text, m_sources_list);
		action->setShortcut(keys);
		action->setShortcutContext(Qt::WidgetShortcut);
		connect(action, &QAction::triggered, this, signal);
		m_sources_list->addAction(action);
	};
	add(tr_text("PlayTape.Studio.RenameSource", "Zmień nazwę"), Qt::Key_F2, &StudioView::source_rename_requested);
	add(tr_text("PlayTape.Studio.Properties", "Właściwości..."), {}, &StudioView::properties_requested);
	add(tr_text("PlayTape.Studio.Filters", "Filtry..."), {}, &StudioView::filters_requested);
	add(tr_text("PlayTape.Studio.RemoveSource", "Usuń"), QKeySequence::Delete, &StudioView::source_remove_requested);
	m_sources_list->setContextMenuPolicy(Qt::ActionsContextMenu);
}

// One layer: what it is, its name, shown or hidden, locked or free.
void StudioView::set_layer_row(QListWidgetItem *item, const LayerRow &layer)
{
	const auto &[source_id, name, visible, locked] = layer;
	auto *row = new QWidget(m_sources_list);
	auto *layout = new QHBoxLayout(row);
	layout->setContentsMargins(8, 0, 4, 0);
	layout->setSpacing(6);

	const QColor ink = theme_color(visible ? "@text@" : "@textMuted@");
	auto *icon = new QLabel(row);
	icon->setPixmap(IconHelper::source_icon(source_id, 14, ink).pixmap(14, 14));
	layout->addWidget(icon);
	auto *label = new QLabel(name, row);
	label->setTextFormat(Qt::PlainText);
	label->setProperty("class", visible ? "PlayTapeLayerName" : "PlayTapeLayerNameOff");
	label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	layout->addWidget(label, 1);

	auto *eye = make_toggle(IconHelper::eye_icon(visible, 14, theme_color("@textSecondary@")),
				tr_text("PlayTape.Studio.VisibleTip", "Przełącz widoczność źródła"), row);
	auto *lock = make_toggle(IconHelper::lock_icon(locked, 14, theme_color(locked ? "@warning@" : "@textSecondary@")),
				 tr_text("PlayTape.Studio.LockTip", "Przełącz blokadę przekształceń"), row);
	connect(eye, &QPushButton::clicked, this, [this, item]() {
		m_sources_list->setCurrentItem(item);
		emit source_visibility_requested();
	});
	connect(lock, &QPushButton::clicked, this, [this, item]() {
		m_sources_list->setCurrentItem(item);
		emit source_lock_requested();
	});
	layout->addWidget(eye);
	layout->addWidget(lock);

	item->setSizeHint(QSize(0, 40));
	item->setToolTip(name);
	item->setData(Qt::AccessibleTextRole, name);
	m_sources_list->setItemWidget(item, row);
}

void StudioView::set_scenes(const QStringList &names, const QString &current)
{
	const QSignalBlocker blocker(m_scene_combo);
	const QSignalBlocker list_blocker(m_scene_list);
	m_scene_combo->clear();
	m_scene_combo->addItems(names);
	const int index = m_scene_combo->findText(current);
	if (index >= 0) m_scene_combo->setCurrentIndex(index);
	m_scene_list->clear();
	const QIcon icon = IconHelper::grid_icon(14, theme_color("@textSecondary@"));
	for (const QString &name : names) m_scene_list->addItem(new QListWidgetItem(icon, name));
	m_scene_list->setCurrentRow(m_scene_combo->currentIndex());
	m_scene_list->ensurePolished();
	m_scene_list->setFixedHeight(qMin<int>(names.size(), 4) * m_scene_list->sizeHintForRow(0) + 4);
	m_scene_count->setText(QString::number(names.size()));

	const bool has_scene = m_scene_combo->currentIndex() >= 0;
	m_scene_combo->setEnabled(has_scene);
	m_scene_combo->setToolTip(has_scene ? m_scene_combo->currentText()
					    : tr_text("PlayTape.Studio.SceneComboTip", "Przełącz scenę"));
	m_scene_actions_btn->setEnabled(has_scene);
	m_scene_rename->setEnabled(has_scene);
	m_scene_remove->setEnabled(m_scene_combo->count() > 1);
}

} // namespace playtape::frontend
