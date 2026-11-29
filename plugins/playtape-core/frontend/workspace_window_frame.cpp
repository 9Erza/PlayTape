#include "frontend/workspace_window_frame.hpp"
#include "frontend/playtape_main_window.hpp"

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

bool is_workspace_caption_point(const QWidget *header, const QPoint &pos)
{
	if (!header->rect().contains(pos)) return false;
	const QWidget *child = header->childAt(pos);
	return !child || qobject_cast<const QLabel *>(child);
}

#ifdef _WIN32
namespace {

constexpr UINT_PTR frame_subclass_id = 1;

bool caption_at_screen_point(const QWidget *header, HWND host, POINT point)
{
	if (!header->isVisible() || !ScreenToClient(host, &point)) return false;

	// Win32 coordinates are physical pixels; QWidget uses logical pixels.
	const QWidget *window = header->window();
	const qreal scale = window->devicePixelRatioF();
	const QPoint local = header->mapFrom(window, QPoint(qFloor(point.x / scale), qFloor(point.y / scale)));
	return is_workspace_caption_point(header, local);
}

bool is_caption_click(UINT message, WPARAM hit)
{
	return hit == HTCAPTION && (message == WM_NCLBUTTONDOWN || message == WM_NCLBUTTONDBLCLK);
}

LRESULT CALLBACK workspace_caption_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id, DWORD_PTR data)
{
	if (message == WM_NCDESTROY) {
		RemoveWindowSubclass(hwnd, workspace_caption_proc, id);
	} else if (message == WM_NCHITTEST || is_caption_click(message, wparam)) {
		const auto *header = reinterpret_cast<const QWidget *>(data);
		const QWidget *window = header->window();
		const auto host = reinterpret_cast<HWND>(window->internalWinId());
		if (host != hwnd && window->property("playtapeCustomFrame").toBool() &&
		    caption_at_screen_point(header, host, POINT{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)})) {
			if (message == WM_NCHITTEST) return HTCAPTION;
			return DefWindowProcW(host, message, wparam, lparam);
		}
	}
	return DefSubclassProc(hwnd, message, wparam, lparam);
}

LRESULT CALLBACK workspace_frame_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id, DWORD_PTR data)
{
	if (message == WM_NCDESTROY) {
		RemoveWindowSubclass(hwnd, workspace_frame_proc, id);
	}

	if (is_caption_click(message, wparam)) {
		return DefWindowProcW(hwnd, message, wparam, lparam);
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

	if (message != WM_NCHITTEST) {
		return DefSubclassProc(hwnd, message, wparam, lparam);
	}

	POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
	if (!IsZoomed(hwnd)) {
		RECT window_rect{};
		if (GetWindowRect(hwnd, &window_rect)) {
			const UINT dpi = GetDpiForWindow(hwnd);
			const int padding = GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
			const int border_x = GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) + padding;
			const int border_y = GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + padding;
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

	return caption_at_screen_point(reinterpret_cast<const QWidget *>(data), hwnd, point) ? HTCAPTION : HTCLIENT;
}

} // namespace
#endif

void sync_workspace_caption_window(QWidget *header)
{
#ifdef _WIN32
	if (!header) return;
	// Qt can give the header its own child HWND when a sibling needs a native surface.
	// Use the existing handle to avoid making an alien widget native ourselves.
	if (const auto hwnd = reinterpret_cast<HWND>(header->internalWinId())) {
		if (header->window()->property("playtapeCustomFrame").toBool()) {
			SetWindowSubclass(hwnd, workspace_caption_proc, frame_subclass_id, reinterpret_cast<DWORD_PTR>(header));
		} else {
			RemoveWindowSubclass(hwnd, workspace_caption_proc, frame_subclass_id);
		}
	}
#else
	Q_UNUSED(header);
#endif
}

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
	const auto hwnd = reinterpret_cast<HWND>(window->winId());
	const bool custom = enabled && header && !high_contrast && !force_native &&
			    SetWindowSubclass(hwnd, workspace_frame_proc, frame_subclass_id,
					      reinterpret_cast<DWORD_PTR>(header));
	if (!custom) {
		RemoveWindowSubclass(hwnd, workspace_frame_proc, frame_subclass_id);
	}
	if (auto *host = qobject_cast<PlayTapeMainWindow *>(window)) {
		host->set_custom_frame(custom);
	}
	sync_workspace_caption_window(header);
	constexpr COLORREF system_color = DWMWA_COLOR_DEFAULT;
	const COLORREF background = custom ? RGB(16, 16, 22) : system_color;
	const COLORREF foreground = custom ? RGB(245, 241, 250) : system_color;
	DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &background, sizeof(background));
	DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &foreground, sizeof(foreground));
	DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &system_color, sizeof(system_color));
	BOOL dark = custom ? TRUE : FALSE;
	DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));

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
