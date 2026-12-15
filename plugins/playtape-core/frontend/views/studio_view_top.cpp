// APP-04: the Studio top bar: scene, game profile and the preview switch.

#include "frontend/views/studio_view.hpp"

#include "core/config.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/toggle_switch.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/workspace_theme.hpp"

#include <QAction>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

QLabel *make_prefix(const QString &text, QWidget *parent)
{
	auto *label = new QLabel(text, parent);
	label->setObjectName("PlayTapeStudioProfileLabel");
	return label;
}

// A square icon button of the bar.
QToolButton *make_tool(const char *object_name, const QIcon &icon, const QString &name, QWidget *parent)
{
	auto *button = new QToolButton(parent);
	button->setObjectName(object_name);
	button->setIcon(icon);
	button->setIconSize(QSize(16, 16));
	button->setFixedSize(36, 36);
	button->setFocusPolicy(Qt::StrongFocus);
	button->setToolTip(name);
	button->setAccessibleName(name);
	return button;
}

} // namespace

void StudioView::build_top_bar(QVBoxLayout *layout)
{
	auto *bar = new QHBoxLayout();
	bar->setSpacing(8);
	build_scene_controls(bar);
	bar->addSpacing(12);
	build_profile_controls(bar);
	bar->addStretch(1);
	build_preview_toggle(bar);
	layout->addLayout(bar);
}

// The user picks, creates, renames or removes a scene here (and picks in the list on the left).
void StudioView::build_scene_controls(QHBoxLayout *bar)
{
	bar->addWidget(make_prefix(tr_text("PlayTape.Studio.ScenePrefix", "Scena:"), this));
	m_scene_combo = new QComboBox(this);
	m_scene_combo->setObjectName("PlayTapeStudioSceneCombo");
	m_scene_combo->setEnabled(false);
	m_scene_combo->setMinimumWidth(120);
	m_scene_combo->setMaximumWidth(240);
	m_scene_combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	m_scene_combo->setToolTip(tr_text("PlayTape.Studio.SceneComboTip", "Przełącz scenę kompozycji (źródła i układ)"));
	m_scene_combo->setAccessibleName(tr_text("PlayTape.Studio.SceneLabel", "Scena"));
	connect(m_scene_combo, &QComboBox::currentTextChanged, this, [this](const QString &name) {
		if (!name.isEmpty()) {
			m_scene_combo->setToolTip(name);
			emit scene_name_selected(name);
		}
	});
	bar->addWidget(m_scene_combo, 1);

	auto *new_scene = make_tool("PlayTapeStudioSceneNew", IconHelper::plus_icon(16, theme_color("@text@")),
				    tr_text("PlayTape.Studio.SceneNewTip", "Utwórz nową scenę"), this);
	connect(new_scene, &QToolButton::clicked, this, &StudioView::scene_new_requested);
	bar->addWidget(new_scene);

	m_scene_actions_btn = make_tool("PlayTapeStudioSceneActions",
					IconHelper::more_vert_icon(16, theme_color("@text@")),
					tr_text("PlayTape.Studio.SceneActions", "Opcje sceny"), this);
	m_scene_actions_btn->setEnabled(false);
	auto *menu = new QMenu(m_scene_actions_btn);
	menu->setObjectName("PlayTapeStudioSceneMenu");
	m_scene_rename = menu->addAction(tr_text("PlayTape.Studio.SceneRename", "Zmień nazwę sceny..."));
	m_scene_remove = menu->addAction(tr_text("PlayTape.Studio.SceneDelete", "Usuń scenę..."));
	m_scene_rename->setEnabled(false);
	m_scene_remove->setEnabled(false);
	connect(m_scene_rename, &QAction::triggered, this, &StudioView::scene_rename_requested);
	connect(m_scene_remove, &QAction::triggered, this, &StudioView::scene_delete_requested);
	m_scene_actions_btn->setMenu(menu);
	m_scene_actions_btn->setPopupMode(QToolButton::InstantPopup);
	bar->addWidget(m_scene_actions_btn);

	m_scene_combo->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(m_scene_combo, &QComboBox::customContextMenuRequested, menu, [this, menu](const QPoint &pos) {
		if (m_scene_actions_btn->isEnabled()) menu->popup(m_scene_combo->mapToGlobal(pos));
	});
	setTabOrder(m_scene_combo, new_scene);
	setTabOrder(new_scene, m_scene_actions_btn);
}

// Profile = the game's recording and audio settings; a scene is the layout of sources.
void StudioView::build_profile_controls(QHBoxLayout *bar)
{
	auto *prefix = make_prefix(tr_text("PlayTape.Profile.Header", "Profil:"), this);
	prefix->setToolTip(tr_text(
		"PlayTape.Profile.HeaderTip",
		"Profil gry: ustawienia nagrywania i dźwięku dla tej gry. Scena kompozycji to układ źródeł w Studio."));
	bar->addWidget(prefix);
	m_profile_combo = new QComboBox(this);
	m_profile_combo->setMinimumWidth(140);
	m_profile_combo->setMaximumWidth(280);
	m_profile_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	m_profile_combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	connect(m_profile_combo, &QComboBox::currentIndexChanged, this, &StudioView::profile_index_changed);
	connect(m_profile_combo, &QComboBox::currentIndexChanged, this, [this]() { refresh_profile_tooltip(); });
	bar->addWidget(m_profile_combo, 1);

	m_profile_pin_btn = new QPushButton(this);
	m_profile_pin_btn->setObjectName("PlayTapeStudioProfilePin");
	m_profile_pin_btn->setProperty("profilePinned", false);
	m_profile_pin_btn->setFixedSize(36, 36);
	set_profile_pin(false, tr_text("PlayTape.Profile.PinTooltip", "Zapobiegaj automatycznemu przełączaniu profilu"));
	connect(m_profile_pin_btn, &QPushButton::clicked, this, &StudioView::profile_pin_requested);
	bar->addWidget(m_profile_pin_btn);

	auto *save = new QToolButton(this);
	save->setObjectName("PlayTapeStudioProfileSave");
	save->setText(tr_text("PlayTape.Profile.Save", "Zapisz"));
	save->setIcon(IconHelper::save_icon(14, theme_color("@text@")));
	save->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
	save->setFocusPolicy(Qt::StrongFocus);
	auto *more = new QMenu(save);
	more->addAction(tr_text("PlayTape.Profile.New", "+ Profil"), this, &StudioView::profile_new_requested);
#ifdef PLAYTAPE_DEV_TOOLS
	more->addAction(tr_text("PlayTape.Studio.Doctor", "Diagnostyka"), this, &StudioView::composition_doctor_requested);
#endif
	save->setMenu(more);
	save->setPopupMode(QToolButton::MenuButtonPopup);
	connect(save, &QToolButton::clicked, this, &StudioView::profile_save_requested);
	bar->addWidget(save);

	m_profile_saved_indicator = new QLabel(tr_text("PlayTape.Profile.SavedNotice", "Profil zapisany!"), this);
	m_profile_saved_indicator->setObjectName("PlayTapeStudioSaved");
	m_profile_saved_indicator->setVisible(false);
	bar->addWidget(m_profile_saved_indicator);
}

void StudioView::build_preview_toggle(QHBoxLayout *bar)
{
	m_preview_label = make_prefix(tr_text("PlayTape.Studio.PreviewLabel", "Podgląd"), this);
	bar->addWidget(m_preview_label);
	m_preview_toggle = new ToggleSwitch(this);
	m_preview_toggle->setObjectName("PlayTapeStudioPreviewToggle");
	m_preview_toggle->setChecked(Config::instance().data().preview_enabled);
	const QString tip = tr_text("PlayTape.Studio.PreviewToggleTip", "Przełącz podgląd wideo na żywo (DirectX 11 swapchain)");
	m_preview_toggle->setToolTip(tip);
	m_preview_toggle->setAccessibleName(tip);
	connect(m_preview_toggle, &QAbstractButton::clicked, this,
		[this]() { emit preview_requested(!Config::instance().data().preview_enabled); });
	bar->addWidget(m_preview_toggle);
}

} // namespace playtape::frontend
