// A-01: switching between the PlayTape workspace and the classic OBS window,
// moved out of playtape_workspace.cpp. The OBS widgets involved (docks, canvas editor,
// menu and status bar) are owned by OBS; PlayTape only re-parents and shows/hides them.

#include "playtape_workspace.hpp"
#include "playtape_main_window.hpp"
#include "window_caption_buttons.hpp"
#include "workspace_window_frame.hpp"
#include "clip_editor_widget.hpp"
#include "../core/config.hpp"
#include "../core/logger.hpp"

#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QMainWindow>
#include <QMenuBar>
#include <QStatusBar>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

void set_visible_if(QWidget *widget, bool visible)
{
	if (widget) widget->setVisible(visible);
}

void start_status_timer(QTimer *timer)
{
	if (timer && !timer->isActive()) timer->start(1000);
}

void stop_status_timer(QTimer *timer)
{
	if (timer) timer->stop();
}

} // namespace

void PlayTapeWorkspace::set_playtape_mode(bool enable)
{
	if (enable) {
		enter_playtape_mode();
	} else {
		leave_playtape_mode();
	}
}

void PlayTapeWorkspace::set_classic_chrome_visible(bool visible)
{
	for (auto &dock : s_hidden_docks) {
		set_visible_if(dock, visible);
	}
	set_visible_if(s_context_container, visible);
	if (!s_main_window) return;
	set_visible_if(s_main_window->menuBar(), visible);
	set_visible_if(s_main_window->statusBar(), visible);
}

// Moves the OBS canvas editor into the studio view of the workspace.
void PlayTapeWorkspace::adopt_canvas_editor()
{
	QWidget *container = studio_canvas_container();
	if (!container) return;
	if (auto *orig_layout = qobject_cast<QVBoxLayout *>(s_original_centralwidget->layout())) {
		orig_layout->removeWidget(s_canvas_editor);
	}
	s_canvas_editor->setParent(container);
	if (!container->layout()) {
		auto *layout = new QVBoxLayout(container);
		layout->setContentsMargins(0, 0, 0, 0);
		layout->setSpacing(0);
		layout->addWidget(s_canvas_editor, 1);
	} else {
		container->layout()->addWidget(s_canvas_editor);
	}
	s_canvas_editor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	s_canvas_editor->setVisible(false);
}

// The PlayTape host window is created once and closes the OBS window when it is closed.
QMainWindow *PlayTapeWorkspace::ensure_host_window()
{
	if (!s_host_window) {
		auto *host = new PlayTapeMainWindow(this);
		s_host_window = host;
		QObject::connect(host, &PlayTapeMainWindow::close_requested, host, []() {
			if (s_main_window) s_main_window->close();
		});
	}
	if (s_host_window->centralWidget() != this) s_host_window->setCentralWidget(this);
	return s_host_window;
}

// Gives the PlayTape workspace its own top-level window and swaps it in for the OBS one.
void PlayTapeWorkspace::show_host_window()
{
	QMainWindow *host = ensure_host_window();
	host->setWindowTitle(QStringLiteral("PlayTape"));
	host->setWindowIcon(qApp->windowIcon());
	set_workspace_window_frame(host, m_header_frame, true);
	if (m_caption_buttons) m_caption_buttons->set_window(host);
	if (s_main_window && s_main_window->isVisible()) {
		s_main_window->hide();
		host->show();
		host->raise();
		host->activateWindow();
	}
}

void PlayTapeWorkspace::enter_playtape_mode()
{
	Logger::info("Switching to PlayTape Gaming UI mode.");

	if (!s_original_centralwidget || !s_canvas_editor) {
		Logger::error("Cannot enable PlayTape mode: centralwidget or canvasEditor missing.");
		return;
	}

	if (!s_instance) {
		s_instance = new PlayTapeWorkspace(s_original_centralwidget);
		if (auto *vlayout = qobject_cast<QVBoxLayout *>(s_original_centralwidget->layout())) {
			vlayout->addWidget(s_instance, 1);
		}
	}

	s_instance->set_classic_chrome_visible(false);
	s_instance->adopt_canvas_editor();
	s_instance->setVisible(true);
	// PlayTape owns the visible canvas. Do not leave the Classic preview
	// rendering hidden behind the workspace when entering Gaming mode.
	s_instance->set_preview_display_enabled(false);
	s_instance->show_host_window();

	if (s_view_menu_action) s_view_menu_action->setChecked(true);
	Config::instance().update([](ConfigData &d) { d.classic_ui = false; });

	start_status_timer(s_instance ? s_instance->m_refresh_timer : nullptr);
	s_instance->refresh_status();
	s_instance->refresh_profiles_list();
	s_instance->refresh_scenes_list();
	s_instance->refresh_sources_list();
	s_instance->refresh_clips_library();
	s_instance->update_hotkey_labels();
	s_instance->update_window_title();
}

// Hands the OBS canvas editor back to the classic central widget.
void PlayTapeWorkspace::release_canvas_editor()
{
	s_canvas_editor->setParent(s_original_centralwidget);
	if (auto *vlayout = qobject_cast<QVBoxLayout *>(s_original_centralwidget->layout())) {
		vlayout->insertWidget(0, s_canvas_editor);
	}
	s_canvas_editor->setVisible(true);
	setVisible(false);
	QMetaObject::invokeMethod(s_main_window, "RestoreClassicPreviewDisplay");
}

// Back to the OBS window: drops the workspace window frame and the clip editor's open file.
void PlayTapeWorkspace::detach_from_window_frame()
{
	set_workspace_window_frame(s_host_window ? s_host_window.data() : s_main_window.data(), nullptr, false);
	if (m_caption_buttons) m_caption_buttons->set_window(nullptr);
	if (clip_editor()) clip_editor()->unload_clip();
	if (s_original_centralwidget && s_canvas_editor) release_canvas_editor();
}

void PlayTapeWorkspace::leave_playtape_mode()
{
	Logger::info("Switching to Classic OBS Studio mode.");
	if (s_instance) s_instance->set_preview_display_enabled(false);
	stop_status_timer(s_instance ? s_instance->m_refresh_timer : nullptr); // no 1 Hz UI wakeups in Classic
	if (s_host_window) s_host_window->hide();
	if (s_main_window) {
		s_main_window->show();
		s_main_window->raise();
		s_main_window->activateWindow();
	}
	if (s_instance) s_instance->detach_from_window_frame();

	set_classic_chrome_visible(true);
	if (s_view_menu_action) s_view_menu_action->setChecked(false);
	Config::instance().update([](ConfigData &d) { d.classic_ui = true; });
}

} // namespace playtape::frontend
