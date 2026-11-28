#pragma once

#include <QRect>

class QWidget;

namespace playtape::frontend {

QRect fit_window_frame(const QRect &frame, const QRect &work_area);
void set_workspace_window_frame(QWidget *window, QWidget *header, bool enabled);

} // namespace playtape::frontend
