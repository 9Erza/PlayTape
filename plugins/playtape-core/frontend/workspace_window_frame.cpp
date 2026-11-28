#include "frontend/workspace_window_frame.hpp"

#include <QLabel>
#include <QWidget>
#include <QtMath>
#include <algorithm>

#ifdef _WIN32
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <windowsx.h>
#endif

namespace playtape::frontend {

QRect fit_window_frame(const QRect &frame, const QRect &work_area)
{
	if (!frame.isValid() || !work_area.isValid()) {
		return frame;
	}

	const QSize size = frame.size().boundedTo(work_area.size());
	return QRect(QPoint(std::clamp(frame.x(), work_area.x(), work_area.right() - size.width() + 1),
			    std::clamp(frame.y(), work_area.y(), work_area.bottom() - size.height() + 1)),
		     size);
}

#ifdef _WIN32
namespace {

constexpr UINT_PTR frame_subclass_id = 1;

LRESULT CALLBACK workspace_frame_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id, DWORD_PTR data)
{
	if (message == WM_NCDESTROY) {
		RemoveWindowSubclass(hwnd, workspace_frame_proc, id);
	}

	const LRESULT native = DefSubclassProc(hwnd, message, wparam, lparam);
	if (message != WM_NCHITTEST || native != HTCLIENT) {
		return native;
	}

	const auto *header = reinterpret_cast<const QWidget *>(data);
	if (!header->isVisible()) {
		return native;
	}

	// ScreenToClient works in native pixels, QWidget hit testing in logical pixels.
	POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
	if (!ScreenToClient(hwnd, &point)) {
		return native;
	}
	const qreal scale = header->window()->devicePixelRatioF();
	const QPoint local = header->mapFrom(header->window(), QPoint(qFloor(point.x / scale), qFloor(point.y / scale)));
	if (!header->rect().contains(local)) {
		return native;
	}
	const QWidget *child = header->childAt(local);
	return !child || qobject_cast<const QLabel *>(child) ? HTCAPTION : native;
}

} // namespace
#endif

void set_workspace_window_frame(QWidget *window, QWidget *header, bool enabled)
{
#ifdef _WIN32
	if (!window) {
		return;
	}

	const auto hwnd = reinterpret_cast<HWND>(window->winId());
	// Keep the system caption buttons, resize borders, Snap and keyboard window menu.
	HIGHCONTRASTW contrast{sizeof(contrast)};
	const bool high_contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
				   (contrast.dwFlags & HCF_HIGHCONTRASTON);
	const bool themed = enabled && !high_contrast;
	constexpr COLORREF system_color = DWMWA_COLOR_DEFAULT;
	const COLORREF background = themed ? RGB(16, 16, 22) : system_color;
	const COLORREF foreground = themed ? RGB(245, 241, 250) : system_color;
	DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &background, sizeof(background));
	DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &foreground, sizeof(foreground));

	if (enabled && header) {
		SetWindowSubclass(hwnd, workspace_frame_proc, frame_subclass_id, reinterpret_cast<DWORD_PTR>(header));
	} else {
		RemoveWindowSubclass(hwnd, workspace_frame_proc, frame_subclass_id);
	}
#else
	Q_UNUSED(window);
	Q_UNUSED(header);
	Q_UNUSED(enabled);
#endif
}

} // namespace playtape::frontend
