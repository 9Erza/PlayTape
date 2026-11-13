#pragma once

#include <QIcon>
#include <QPixmap>
#include <QColor>
#include <QSize>

namespace playtape::frontend {

class IconHelper {
public:
	// Palette defaults
	static constexpr const char *COLOR_DEFAULT = "#94a3b8";
	static constexpr const char *COLOR_ACCENT = "#00d2c4";
	static constexpr const char *COLOR_ACTIVE = "#ffffff";
	static constexpr const char *COLOR_MUTED = "#ef4444";
	static constexpr const char *COLOR_SUCCESS = "#22c55e";

	// Navigation icons
	static QIcon gamepad_icon(int size = 18, const QColor &color = QColor("#94a3b8"));
	static QIcon film_icon(int size = 18, const QColor &color = QColor("#94a3b8"));
	static QIcon studio_icon(int size = 18, const QColor &color = QColor("#94a3b8"));
	static QIcon settings_icon(int size = 18, const QColor &color = QColor("#94a3b8"));
	static QIcon back_icon(int size = 18, const QColor &color = QColor("#94a3b8"));

	// Layer & Tool icons
	static QIcon eye_icon(bool visible, int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon lock_icon(bool locked, int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon arrow_up_icon(int size = 14, const QColor &color = QColor("#cbd5e1"));
	static QIcon arrow_down_icon(int size = 14, const QColor &color = QColor("#cbd5e1"));
	static QIcon save_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon pin_icon(bool pinned, int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon refresh_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon folder_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon play_icon(int size = 16, const QColor &color = QColor("#081318"));

	// Transform icons
	static QIcon fit_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon center_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon stretch_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon reset_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));

	// Audio & status icons
	static QIcon volume_icon(bool muted, int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon audio_icon(int size = 16, const QColor &color = QColor("#cbd5e1")) { return volume_icon(false, size, color); }
	static QIcon mute_icon(int size = 16, const QColor &color = QColor("#cbd5e1")) { return volume_icon(true, size, color); }
	static QIcon pause_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon stop_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon edit_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon scissors_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon trash_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon mic_icon(bool muted, int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon filters_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon chevron_down_icon(int size = 14, const QColor &color = QColor("#94a3b8"));
	static QIcon chevron_up_icon(int size = 14, const QColor &color = QColor("#94a3b8"));
};

} // namespace playtape::frontend
