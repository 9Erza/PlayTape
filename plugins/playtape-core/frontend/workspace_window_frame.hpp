#pragma once

#include <QRect>

class QWidget;

namespace playtape::frontend {

QRect fit_window_frame(const QRect &frame, const QRect &work_area);
bool is_workspace_caption_point(const QWidget *header, const QPoint &pos);
void sync_workspace_caption_window(QWidget *header);
void set_workspace_window_frame(QWidget *window, QWidget *header, bool enabled);

} // namespace playtape::frontend
