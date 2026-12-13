// A-01: construction of the workspace shell (nav rail, header, banners, view stack), moved out
// of playtape_workspace.cpp. Only widget building and signal wiring; behaviour lives in the slots.

#include "playtape_workspace.hpp"
#include "frontend/overlay_toast.hpp"
#include "window_caption_buttons.hpp"
#include "clip_editor_widget.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "views/project_links_footer.hpp"
#include "../core/clip_index_manager.hpp"
#include "../core/config.hpp"
#include "../core/crash_recovery_manager.hpp"
#include "views/games_view.hpp"
#include "views/studio_view.hpp"

#include <obs-frontend-api.h>
#include <util/bmem.h>

#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QMainWindow>
#include <QMouseEvent>
#include <QWindow>
#include "workspace_window_frame.hpp"
#include <QMenu>
#include <QPushButton>
#include <QToolButton>
#include "clip_player_view.hpp"
#include <QShortcut>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTimer>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

QToolButton *add_nav_button(PlayTapeWorkspace *owner, QFrame *rail, QVBoxLayout *layout, const QString &text,
			    const QIcon &icon, void (PlayTapeWorkspace::*slot)(), const QString &tooltip = QString())
{
	auto *button = new QToolButton(rail);
	button->setText(text);
	button->setIcon(icon);
	button->setIconSize(QSize(20, 20));
	button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
	button->setFixedSize(68, 58);
	button->setProperty("class", "PlayTapeNavBtn");
	button->setCheckable(true);
	const QString tip = tooltip.isEmpty() ? text : tooltip;
	button->setToolTip(tip);
	button->setAccessibleName(tip);
	button->setCursor(Qt::PointingHandCursor);
	QObject::connect(button, &QToolButton::clicked, owner, slot);
	layout->addWidget(button);
	return button;
}

QLabel *make_header_pill(QWidget *parent, const QString &text)
{
	auto *pill = new QLabel(text, parent);
	pill->setProperty("class", "PlayTapePill");
	pill->setFixedHeight(28);
	return pill;
}

// Hidden helper button that only mirrors state for slots (kept for slot compatibility).
QPushButton *make_hidden_button(QWidget *parent, bool checkable)
{
	auto *button = new QPushButton(parent);
	button->setVisible(false);
	button->setCheckable(checkable);
	return button;
}


} // namespace

void PlayTapeWorkspace::setup_ui()
{
	auto *shell = new QHBoxLayout(this);
	shell->setContentsMargins(0, 0, 0, 0);
	shell->setSpacing(0);

	setup_nav_rail();
	shell->addWidget(m_nav_rail);

	auto *main_layout = new QVBoxLayout();
	main_layout->setContentsMargins(0, 0, 0, 0);
	main_layout->setSpacing(0);
	shell->addLayout(main_layout, 1);

	setup_header();
	main_layout->addWidget(m_header_frame);
	setup_notification_banner(main_layout);
	setup_crash_banner(main_layout);

	m_view_stack = new QStackedWidget(this);
	m_view_stack->setObjectName("PlayTapeViewStack");

	setup_games_view();
	setup_clips_view();
	setup_studio_view();
	setup_settings_view();
	refresh_display_settings();
	setup_clip_editor();
	setup_player_view();
	setup_mixer_view();

	m_view_stack->addWidget(m_games_view);          // Index 0
	m_view_stack->addWidget(m_clips_view);          // Index 1
	m_view_stack->addWidget(m_studio_view);         // Index 2
	m_view_stack->addWidget(m_settings_view);       // Index 3
	m_view_stack->addWidget(m_clip_editor_widget);  // Index 4
	m_view_stack->addWidget(m_player_view);       // Index 5
	m_view_stack->addWidget(m_mixer_view);        // Index 6
	main_layout->addWidget(m_view_stack, 1);

	switch_tab(WorkspaceTab::Games);
}

// Banner for Replay save feedback.
void PlayTapeWorkspace::setup_notification_banner(QVBoxLayout *main_layout)
{
	m_notification_banner = new QFrame(this);
	m_notification_banner->setObjectName("PlayTapeNotificationBanner");
	m_notification_banner->setProperty("class", "ptBannerOk");
	m_notification_banner->setVisible(false);
	auto *layout = new QHBoxLayout(m_notification_banner);
	layout->setContentsMargins(8, 4, 8, 4);
	layout->setSpacing(12);

	m_notification_label = new QLabel(m_notification_banner);
	m_notification_label->setWordWrap(true);
	m_notification_label->setProperty("class", "ptBannerOkText");
	layout->addWidget(m_notification_label, 1);

	m_notification_action_btn = new QPushButton(m_notification_banner);
	m_notification_action_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_notification_action_btn->setVisible(false);
	connect(m_notification_action_btn, &QPushButton::clicked, [this]() {
		if (m_notification_action) {
			m_notification_action();
		}
		m_notification_banner->setVisible(false);
	});
	layout->addWidget(m_notification_action_btn);

	m_notification_close_btn = new QPushButton(m_notification_banner);
	m_notification_close_btn->setObjectName("PlayTapeNotificationDismiss");
	m_notification_close_btn->setFixedSize(28, 28);
	m_notification_close_btn->setIcon(IconHelper::close_icon());
	m_notification_close_btn->setIconSize(QSize(14, 14));
	const auto dismiss_label = tr_text("PlayTape.Output.Dismiss", "Zamknij komunikat");
	m_notification_close_btn->setAccessibleName(dismiss_label);
	m_notification_close_btn->setToolTip(dismiss_label);
	m_notification_close_btn->setCursor(Qt::PointingHandCursor);
	connect(m_notification_close_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_notification_close_clicked);
	layout->addWidget(m_notification_close_btn);

	m_notification_timer = new QTimer(this);
	m_notification_timer->setSingleShot(true);
	connect(m_notification_timer, &QTimer::timeout, this, &PlayTapeWorkspace::on_notification_close_clicked);

	main_layout->addWidget(m_notification_banner);
}

// Crash Recovery Notice Banner (M4-A / M4-D).
void PlayTapeWorkspace::setup_crash_banner(QVBoxLayout *main_layout)
{
	m_crash_recovery_banner = new QFrame(this);
	m_crash_recovery_banner->setObjectName("PlayTapeCrashBanner");
	m_crash_recovery_banner->setProperty("class", "ptBannerErr");
	m_crash_recovery_banner->setVisible(core::CrashRecoveryManager::instance().had_abnormal_shutdown());
	m_crash_recovery_banner->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	auto *layout = new QHBoxLayout(m_crash_recovery_banner);
	layout->setContentsMargins(14, 6, 8, 6);
	layout->setSpacing(10);

	auto *icon = new QLabel("⚠", m_crash_recovery_banner);
	icon->setProperty("class", "ptErrText");
	layout->addWidget(icon);

	auto *message = new QLabel(tr_text("PlayTape.Crash.NoticeShort", "Poprzednia sesja zakończyła się nieoczekiwanie. Twoje klipy i ustawienia są bezpieczne."), m_crash_recovery_banner);
	message->setProperty("class", "ptBannerErrText");
	message->setWordWrap(true);
	message->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	layout->addWidget(message, 1);

	auto *details_btn = new QPushButton(tr_text("PlayTape.Crash.DetailsBtn", "Pokaż szczegóły"), m_crash_recovery_banner);
	details_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(details_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_crash_details_clicked);
	layout->addWidget(details_btn);

	auto *dismiss_btn = new QPushButton("✕", m_crash_recovery_banner);
	dismiss_btn->setFixedSize(22, 22);
	dismiss_btn->setToolTip(tr_text("PlayTape.Crash.AckBtn", "Oznacz jako przeczytane"));
	dismiss_btn->setCursor(Qt::PointingHandCursor);
	dismiss_btn->setStyleSheet("background: transparent; border: none; color: #94a3b8; font-weight: 700;");
	connect(dismiss_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_crash_dismiss_clicked);
	layout->addWidget(dismiss_btn);

	main_layout->addWidget(m_crash_recovery_banner);
}

void PlayTapeWorkspace::setup_clip_editor()
{
	m_clip_editor_widget = new ClipEditorWidget(this);
	connect(m_clip_editor_widget, &ClipEditorWidget::back_to_library_requested, [this]() { switch_tab(WorkspaceTab::Clips); });
	connect(m_clip_editor_widget, &ClipEditorWidget::clip_exported, this, &PlayTapeWorkspace::on_clip_exported);
}

// An exported clip is registered next to its source so the library can group them.
void PlayTapeWorkspace::on_clip_exported(const QString &exported_path)
{
	auto &index = core::ClipIndexManager::instance();
	const auto source = index.get_clip_by_path(m_clip_editor_widget->current_clip_path().toStdString());
	index.register_exported_clip(exported_path.toStdString(), source ? source->id : "", source ? source->game_name : "");
	refresh_clips_library();
	show_notification(tr_text("PlayTape.Ws.Exported", "Klip został pomyślnie wyeksportowany!"), false, tr_text("PlayTape.Ws.OpenFolder", "Otwórz folder"));
}

void PlayTapeWorkspace::setup_header()
{
	m_header_frame = new QFrame(this);
	m_header_frame->setObjectName("PlayTapeHeader");

	auto *layout = new QHBoxLayout(m_header_frame);
	layout->setContentsMargins(24, 0, 24, 0);
	layout->setSpacing(12);

	m_header_view_title = new QLabel(m_header_frame);
	m_header_view_title->setObjectName("PlayTapeViewTitle");
	layout->addWidget(m_header_view_title);
	layout->addStretch(1);

	m_game_status_pill = make_header_pill(m_header_frame, tr_text("PlayTape.Header.NoGame", "Brak aktywnej gry"));
	m_game_status_pill->setMaximumWidth(224);
	m_game_status_pill->setTextFormat(Qt::PlainText);
	m_game_status_pill->setVisible(false); // UX-11: shown only while a game runs
	layout->addWidget(m_game_status_pill, 0, Qt::AlignVCenter);

	m_replay_status_pill = make_header_pill(m_header_frame, tr_text("PlayTape.Header.StatusReady", "Replay: Gotowy"));
	layout->addWidget(m_replay_status_pill, 0, Qt::AlignVCenter);

	m_header_hotkey_badge = new QLabel(m_header_frame);
	m_header_hotkey_badge->setProperty("class", "PlayTapeHotkeyBadge");
	m_header_hotkey_badge->setVisible(false); // UX-11: the hotkey is already on the save button
	m_header_hotkey_badge->setToolTip(tr_text("PlayTape.Ws.HotkeyBadgeTip", "Globalny skrót klawiszowy zapisu powtórki"));
	layout->addWidget(m_header_hotkey_badge);

	// AP-02: single capture cluster in the header (status pills + record + buffer toggle + save).
	m_record_toggle_btn = new QPushButton(tr_text("PlayTape.Header.Record", "Nagrywaj"), m_header_frame);
	m_record_toggle_btn->setObjectName("PlayTapeHeaderRecordToggle");
	m_record_toggle_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_record_toggle_btn->setIcon(IconHelper::play_icon(14, QColor("#B79CFF")));
	connect(m_record_toggle_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_record_toggle_clicked);
	layout->addWidget(m_record_toggle_btn, 0, Qt::AlignVCenter);

	m_toggle_replay_btn =
		new QPushButton(tr_text("PlayTape.Games.StartReplay", "Uruchom Replay"), m_header_frame);
	m_toggle_replay_btn->setObjectName("PlayTapeHeaderBufferToggle");
	m_toggle_replay_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_toggle_replay_btn->setIcon(IconHelper::play_icon(14, QColor("#B79CFF")));
	connect(m_toggle_replay_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_toggle_replay_clicked);
	layout->addWidget(m_toggle_replay_btn, 0, Qt::AlignVCenter);

	// Save Replay remains available from every view.
	m_save_replay_btn = new QPushButton(tr_text("PlayTape.Header.SaveReplay", "Zapisz klip (F8)"), m_header_frame);
	m_save_replay_btn->setIcon(IconHelper::scissors_icon(14, QColor("#FFFFFF")));
	m_save_replay_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_save_replay_btn->setObjectName("PlayTapeHeaderSave");
	connect(m_save_replay_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_save_replay_clicked);
	layout->addWidget(m_save_replay_btn);

	layout->addWidget(create_header_menu_button());

	// WIN-06: custom title bar controls; the native caption is hidden only for
	// the PlayTape host window (see set_workspace_window_frame).
	layout->addSpacing(4);
	m_caption_buttons = new WindowCaptionButtons(m_header_frame);
	layout->addWidget(m_caption_buttons, 0, Qt::AlignVCenter);

	create_hidden_header_controls();
	apply_compact_header();
	m_header_frame->installEventFilter(this);
	for (auto *label : m_header_frame->findChildren<QLabel *>(QString(), Qt::FindDirectChildrenOnly)) {
		label->installEventFilter(this);
	}
}

// AP-08a: below 1180px the header cluster narrows (spacing, button padding via QSS,
// shrinkable title/game pill with tooltips) instead of overflowing — capture stays reachable.
void PlayTapeWorkspace::restyle_header_children()
{
	for (auto *button : m_header_frame->findChildren<QPushButton *>()) {
		button->style()->unpolish(button);
		button->style()->polish(button);
		button->update();
	}
}

void PlayTapeWorkspace::apply_header_geometry(bool compact)
{
	if (auto *layout = qobject_cast<QHBoxLayout *>(m_header_frame->layout())) {
		layout->setSpacing(compact ? 8 : 12);
		layout->setContentsMargins(compact ? 14 : 24, 0, compact ? 14 : 24, 0);
	}
	apply_header_policies(compact);
}

void PlayTapeWorkspace::apply_header_policies(bool compact)
{
	if (m_header_view_title) {
		m_header_view_title->setSizePolicy(compact ? QSizePolicy::Ignored : QSizePolicy::Preferred, QSizePolicy::Preferred);
		m_header_view_title->setMinimumWidth(compact ? 150 : 0);
	}
	apply_header_pills(compact);
}

void PlayTapeWorkspace::apply_header_pills(bool compact)
{
	if (m_game_status_pill) {
		// AP-08a: the game pill yields its space in compact mode (the game is named on the home card);
		// workspace_status re-shows it only when not compact.
		m_game_status_pill->setVisible(!compact && m_game_status_pill->isVisible());
		m_game_status_pill->setMaximumWidth(compact ? 150 : 224);
		m_game_status_pill->setMinimumWidth(0);
		m_game_status_pill->setSizePolicy(compact ? QSizePolicy::Ignored : QSizePolicy::Preferred, QSizePolicy::Fixed);
	}
	if (m_replay_status_pill) {
		// AP-08a: hidden in compact mode — the buffer toggle button text carries the same state.
		m_replay_status_pill->setVisible(!compact);
		m_replay_status_pill->setSizePolicy(compact ? QSizePolicy::Ignored : QSizePolicy::Preferred, QSizePolicy::Fixed);
		m_replay_status_pill->setMinimumWidth(0);
	}
}

void PlayTapeWorkspace::apply_compact_header()
{
	const bool compact = width() < 1180;
	if (compact == m_compact_header || !m_header_frame) return;
	m_compact_header = compact;
	m_header_frame->setProperty("compactHeader", compact);
	m_header_frame->style()->unpolish(m_header_frame);
	m_header_frame->style()->polish(m_header_frame);
	restyle_header_children();
	apply_header_geometry(compact);
}

// Overflow menu: quick buffer options and application actions.
QPushButton *PlayTapeWorkspace::create_header_menu_button()
{
	auto *button = new QPushButton(m_header_frame);
	button->setIcon(IconHelper::more_vert_icon(16, QColor("#B0BACC")));
	button->setProperty("class", "PlayTapeSecondaryBtn");
	button->setObjectName("PlayTapeHeaderMenu");
	button->setFixedWidth(38);
	const QString tip = tr_text("PlayTape.Ws.MenuTip", "Opcje nagrywania i akcje aplikacji");
	button->setAccessibleName(tip);
	button->setToolTip(tip);

	auto *menu = new QMenu(button);
	menu->addAction(tr_text("PlayTape.Ws.MenuToggleBuffer", "▶ / ⏹  Uruchom / Zatrzymaj bufor powtórek"), this, &PlayTapeWorkspace::on_toggle_replay_clicked);
	menu->addAction(tr_text("PlayTape.Ws.MenuAutoReplay", "⚡  Przełącz Auto-Replay"), this, &PlayTapeWorkspace::on_auto_replay_toggle_clicked);
	menu->addAction(tr_text("PlayTape.Ws.MenuPreview", "👁  Przełącz podgląd wideo"), this, &PlayTapeWorkspace::on_preview_toggle_clicked);
	menu->addSeparator();
	menu->addAction(tr_text("PlayTape.Ws.MenuFolder", "📁  Otwórz folder nagrań"), this, &PlayTapeWorkspace::on_clips_open_folder_clicked);
	menu->addAction(tr_text("PlayTape.Ws.MenuSettings", "⚙  Ustawienia PlayTape"), this, &PlayTapeWorkspace::on_nav_settings_clicked);
	menu->addSeparator();
	menu->addAction(tr_text("PlayTape.Ws.MenuAbout", "ℹ  O programie PlayTape"), this, &PlayTapeWorkspace::on_about_playtape_clicked);
	menu->addAction(tr_text("PlayTape.Ws.MenuQuit", "🚪  Zakończ PlayTape"), []() {
		if (s_main_window) s_main_window->close();
	});

	connect(button, &QPushButton::clicked, [button, menu]() {
		menu->popup(button->mapToGlobal(QPoint(button->width() - menu->sizeHint().width(), button->height() + 4)));
	});
	return button;
}

// Hidden child controls: they only mirror state, the visible ones live in the views and the menu.
void PlayTapeWorkspace::create_hidden_header_controls()
{
	m_capture_status_pill = new QLabel(m_header_frame);
	m_capture_status_pill->setVisible(false);

	m_auto_replay_toggle_btn = make_hidden_button(m_header_frame, true);
	connect(m_auto_replay_toggle_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_auto_replay_toggle_clicked);
	m_preview_toggle_btn = make_hidden_button(m_header_frame, true);
	connect(m_preview_toggle_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_preview_toggle_clicked);
}

void PlayTapeWorkspace::setup_nav_rail()
{
	m_nav_rail = new QFrame(this);
	m_nav_rail->setObjectName("PlayTapeNavRail");

	auto *layout = new QVBoxLayout(m_nav_rail);
	layout->setContentsMargins(4, 10, 4, 10);
	layout->setSpacing(6);

	auto *logo = new QLabel(m_nav_rail);
	logo->setObjectName("PlayTapeLogo");
	logo->setAccessibleName(QStringLiteral("PlayTape"));
	logo->setToolTip(QStringLiteral("PlayTape"));
	// AP-02: the 76px rail shows only the symbol cropped from the wordmark.
	const QPixmap wordmark_pm(QStringLiteral(":/res/images/playtape-wordmark.png"));
	if (wordmark_pm.isNull()) {
		logo->setText(QStringLiteral("PT"));
	} else {
		const int side = wordmark_pm.height();
		logo->setPixmap(wordmark_pm.copy(0, 0, side, side)
					.scaled(QSize(40, 40), Qt::KeepAspectRatio, Qt::SmoothTransformation));
	}
	logo->setFixedSize(48, 48);
	logo->setAlignment(Qt::AlignCenter);
	layout->addWidget(logo, 0, Qt::AlignHCenter);
	layout->addSpacing(10);

	const QColor idle("#B0BACC");
	m_nav_games_btn = add_nav_button(this, m_nav_rail, layout, tr_text("PlayTape.NavShort.Home", "Panel"),
					 IconHelper::home_icon(20, idle), &PlayTapeWorkspace::on_nav_games_clicked,
					 tr_text("PlayTape.Nav.Capture", "Przechwytywanie"));
	m_nav_clips_btn = add_nav_button(this, m_nav_rail, layout, tr_text("PlayTape.Nav.Clips", "Klipy"),
					 IconHelper::film_icon(20, idle), &PlayTapeWorkspace::on_nav_clips_clicked);
	m_nav_games_discovery_btn =
		add_nav_button(this, m_nav_rail, layout, tr_text("PlayTape.Nav.Games", "Gry"),
				   IconHelper::gamepad_icon(20, idle), &PlayTapeWorkspace::on_nav_games_discovery_clicked);
	m_nav_studio_btn = add_nav_button(this, m_nav_rail, layout, tr_text("PlayTape.Nav.Studio", "Studio"),
					  IconHelper::studio_icon(20, idle), &PlayTapeWorkspace::on_nav_studio_clicked);
	m_nav_mixer_btn = add_nav_button(this, m_nav_rail, layout, tr_text("PlayTape.NavShort.Mixer", "Mikser"),
				   IconHelper::audio_icon(20, idle), &PlayTapeWorkspace::on_nav_mixer_clicked);
	m_nav_diagnostics_btn =
		add_nav_button(this, m_nav_rail, layout, tr_text("PlayTape.NavShort.Diagnostics", "Diagnostyka"),
				   IconHelper::activity_icon(20, idle), &PlayTapeWorkspace::on_nav_diagnostics_clicked);
	layout->addStretch(1);
	m_nav_settings_btn = add_nav_button(this, m_nav_rail, layout, tr_text("PlayTape.Nav.Settings", "Ustawienia"),
					    IconHelper::settings_icon(20, idle), &PlayTapeWorkspace::on_nav_settings_clicked);

	// Classic Mode Fallback Button
	m_nav_classic_btn = new QPushButton(m_nav_rail);
	m_nav_classic_btn->setIcon(IconHelper::back_icon(18, QColor("#A8A4C9")));
	m_nav_classic_btn->setIconSize(QSize(18, 18));
	m_nav_classic_btn->setFixedSize(44, 44);
	const QString classic_tip = tr_text("PlayTape.Nav.ClassicOBS", "Klasyczny OBS");
	m_nav_classic_btn->setToolTip(classic_tip);
	m_nav_classic_btn->setAccessibleName(classic_tip);
	m_nav_classic_btn->setProperty("class", "PlayTapeNavBottomBtn");
	connect(m_nav_classic_btn, &QPushButton::clicked, this, &PlayTapeWorkspace::on_nav_classic_clicked);
	layout->addWidget(m_nav_classic_btn);

	auto *project_links = new ProjectLinksFooter(m_nav_rail);
	connect(project_links, &ProjectLinksFooter::about_requested, this, &PlayTapeWorkspace::on_about_playtape_clicked);
	// AP-02: the 76px rail keeps only the footer menu button (About/version stay in the header menu).
	if (auto *version = project_links->findChild<QLabel *>(QStringLiteral("PlayTapeFooterVersion")))
		version->setVisible(false);
	for (const char *name : {"PlayTapeFooterRepository", "PlayTapeFooterSupport"}) {
		if (auto *btn = project_links->findChild<QToolButton *>(QString::fromLatin1(name)))
			btn->setVisible(false);
	}
	project_links->setFixedHeight(36);
	layout->addWidget(project_links, 0, Qt::AlignHCenter);

	install_tab_shortcuts();
	apply_studio_visibility();
}

// Instant view switching: F1 Games, F2 Clips, F3 Studio, F4 Settings, F6 newest recording in the editor.
void PlayTapeWorkspace::install_tab_shortcuts()
{
	const struct {
		Qt::Key key;
		WorkspaceTab tab;
	} tabs[] = {{Qt::Key_F1, WorkspaceTab::Games},
		    {Qt::Key_F2, WorkspaceTab::Clips},
		    {Qt::Key_F3, WorkspaceTab::Studio},
		    {Qt::Key_F4, WorkspaceTab::Settings}};
	for (const auto &entry : tabs) {
		const WorkspaceTab tab = entry.tab;
		new QShortcut(QKeySequence(entry.key), this, [this, tab]() { switch_tab(tab); });
	}
	new QShortcut(QKeySequence(Qt::Key_F6), this, [this]() { open_newest_recording_in_editor(); });
}

void PlayTapeWorkspace::apply_studio_visibility()
{
	// Studio is a core screen now (scenes, sources, camera, overlays), always visible.
	if (m_nav_studio_btn) {
		m_nav_studio_btn->setVisible(true);
	}
	if (m_nav_classic_btn) {
		// Classic is a developer-only fallback; normal users never see it.
#ifdef PLAYTAPE_DEV_TOOLS
		m_nav_classic_btn->setVisible(Config::instance().data().studio_advanced_visible);
#else
		m_nav_classic_btn->setVisible(false);
#endif
	}
	if (m_games_view_page) {
		m_games_view_page->set_studio_available(true);
	}
}

bool PlayTapeWorkspace::is_header_or_direct_child(const QWidget *widget) const
{
	return widget == m_header_frame || widget->parentWidget() == m_header_frame;
}

// A left press or double click on the header outside its buttons: the custom title bar of the host window.
bool PlayTapeWorkspace::is_caption_click(QObject *watched, QEvent *event) const
{
	const auto type = event->type();
	if (type != QEvent::MouseButtonPress && type != QEvent::MouseButtonDblClick) return false;
	const auto *mouse = static_cast<QMouseEvent *>(event);
	const auto *widget = qobject_cast<QWidget *>(watched);
	if (mouse->button() != Qt::LeftButton) return false;
	if (!widget || !m_header_frame) return false;
	if (!is_header_or_direct_child(widget)) return false;
	return is_workspace_caption_point(m_header_frame, widget->mapTo(m_header_frame, mouse->position().toPoint()));
}

bool PlayTapeWorkspace::eventFilter(QObject *watched, QEvent *event)
{
	if (watched == m_header_frame && event->type() == QEvent::WinIdChange) {
		sync_workspace_caption_window(m_header_frame);
	}
	if (!is_caption_click(watched, event)) return QWidget::eventFilter(watched, event);

	QWidget *host = m_header_frame->window();
#ifdef _WIN32
	if (!host->property("playtapeCustomFrame").toBool()) return QWidget::eventFilter(watched, event);
#endif
	if (event->type() == QEvent::MouseButtonDblClick) {
		if (host->isMaximized()) host->showNormal();
		else host->showMaximized();
		return true;
	}
	return host->windowHandle() && host->windowHandle()->startSystemMove();
}

} // namespace playtape::frontend
