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

#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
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

	// WIN-06: the client area covers the whole window. The PlayTape header is
	// the title bar; Windows keeps the native Snap, shadow and window menu.
	if (message == WM_NCCALCSIZE && wparam == TRUE) {
		auto *params = reinterpret_cast<NCCALCSIZE_PARAMS *>(lparam);
		if (params && IsZoomed(hwnd)) {
			// The native maximized rect includes the invisible resize frame.
			// Align the client with the monitor work area so the header and the
			// taskbar stay visible.
			MONITORINFO monitor{sizeof(monitor)};
			if (GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor)) {
				params->rgrc[0] = monitor.rcWork;
			}
		}
		return 0;
	}

	const LRESULT native = DefSubclassProc(hwnd, message, wparam, lparam);
	if (message != WM_NCHITTEST || native != HTCLIENT) {
		return native;
	}

	POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
	if (!IsZoomed(hwnd)) {
		RECT window_rect{};
		if (GetWindowRect(hwnd, &window_rect)) {
			const int border_x =
				GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
			const int border_y =
				GetSystemMetrics(SM_CYSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
			const bool left = point.x < window_rect.left + border_x;
			const bool right = point.x >= window_rect.right - border_x;
			const bool top = point.y < window_rect.top + border_y;
			const bool bottom = point.y >= window_rect.bottom - border_y;
			if (top && left) return HTTOPLEFT;
			if (top && right) return HTTOPRIGHT;
			if (bottom && left) return HTBOTTOMLEFT;
			if (bottom && right) return HTBOTTOMRIGHT;
			if (left) return HTLEFT;
			if (right) return HTRIGHT;
			if (top) return HTTOP;
			if (bottom) return HTBOTTOM;
		}
	}

	const auto *header = reinterpret_cast<const QWidget *>(data);
	if (!header->isVisible()) {
		return native;
	}

	// ScreenToClient works in native pixels, QWidget hit testing in logical pixels.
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

	HIGHCONTRASTW contrast{sizeof(contrast)};
	const bool high_contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
				   (contrast.dwFlags & HCF_HIGHCONTRASTON);
	// WIN-06: draw a PlayTape title bar instead of the native caption. High
	// contrast keeps the system frame so accessibility features still work.
	// The environment variable is an escape hatch if a window manager or a
	// remote-desktop session cannot handle the custom frame.
	const bool force_native = qEnvironmentVariableIsSet("PLAYTAPE_NATIVE_CAPTION");
	const bool custom = enabled && header && !high_contrast && !force_native;
	window->setProperty("playtapeCustomFrame", custom);

	const auto hwnd = reinterpret_cast<HWND>(window->winId());
	constexpr COLORREF system_color = DWMWA_COLOR_DEFAULT;
	const COLORREF background = custom ? RGB(16, 16, 22) : system_color;
	const COLORREF foreground = custom ? RGB(245, 241, 250) : system_color;
	DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &background, sizeof(background));
	DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &foreground, sizeof(foreground));
	DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &background, sizeof(background));
	BOOL dark = custom ? TRUE : FALSE;
	DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));

	if (custom) {
		SetWindowSubclass(hwnd, workspace_frame_proc, frame_subclass_id,
				  reinterpret_cast<DWORD_PTR>(header));
	} else {
		RemoveWindowSubclass(hwnd, workspace_frame_proc, frame_subclass_id);
	}
	// Recompute the client area after installing/removing the subclass.
	SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
		     SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
#else
	Q_UNUSED(window);
	Q_UNUSED(header);
	Q_UNUSED(enabled);
	if (window) {
		window->setProperty("playtapeCustomFrame", false);
	}
#endif
}

} // namespace playtape::frontend
