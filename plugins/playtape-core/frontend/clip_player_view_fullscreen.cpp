// APP-03: full screen is the picture alone; the controls lie over it and hide after two idle seconds.

#include "clip_player_view.hpp"
#include "native_video_player.hpp"
#include "workspace_theme.hpp"

#include <QEvent>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include "icon_helper.hpp"

namespace playtape::frontend {

void ClipPlayerView::set_immersive(bool on)
{
	if (on == m_immersive) return;
	m_immersive = on;

	apply_immersive_layout(on);

	emit fullscreen_changed(on);
	if (QWidget *win = window(); on) {
		m_restore_state = win->windowState();
		win->showFullScreen();
		setFocus();
	} else {
		win->setWindowState(m_restore_state);
	}
	show_overlay();
	fit_controls();
}

// Header away, controls over the picture, black around it; and back.
void ClipPlayerView::apply_immersive_layout(bool on)
{
	m_header->setVisible(!on);
	m_caption->setVisible(on);
	m_exit_hint->setVisible(on);
	m_root->setContentsMargins(on ? QMargins() : QMargins(24, 12, 24, 12));
	m_root->setSpacing(on ? 0 : 12);
	m_overlay->layout()->setContentsMargins(on ? QMargins(32, 48, 32, 24) : QMargins());
	if (on) {
		m_root->removeWidget(m_overlay);
		m_video_stack->addWidget(m_overlay, 0, 0, Qt::AlignBottom);
		m_overlay->raise();
		m_exit_hint->raise();
	} else {
		m_video_stack->removeWidget(m_overlay);
		m_root->addWidget(m_overlay);
	}
	m_overlay->setProperty("immersive", on);
	m_overlay->style()->unpolish(m_overlay);
	m_overlay->style()->polish(m_overlay);
	m_player->set_frame_style(on ? QColor(Qt::black) : theme_color("@canvas@"), on ? 0 : 10);
	m_fullscreen_btn->setIcon(IconHelper::fullscreen_icon(!on, 18, theme_color("@text@")));
}

void ClipPlayerView::show_overlay()
{
	m_overlay->show();
	m_exit_hint->setVisible(m_immersive);
	m_player->unsetCursor();
	if (m_immersive) {
		m_overlay_timer->start();
	} else {
		m_overlay_timer->stop();
	}
}

void ClipPlayerView::hide_overlay()
{
	if (!m_immersive || m_overlay->underMouse()) return;
	m_overlay->hide();
	m_exit_hint->hide();
	m_player->setCursor(Qt::BlankCursor);
}

bool ClipPlayerView::eventFilter(QObject *watched, QEvent *event)
{
	if (watched == m_player && event->type() == QEvent::Resize) fit_controls();
	if (m_immersive && event->type() == QEvent::MouseMove) show_overlay();
	return QWidget::eventFilter(watched, event);
}

} // namespace playtape::frontend
