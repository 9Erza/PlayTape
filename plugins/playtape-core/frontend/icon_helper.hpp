#pragma once

#include <QIcon>
#include <QPixmap>
#include <QColor>
#include <QSize>

namespace playtape::frontend {

class IconHelper {
public:
	// Navigation icons
	static QIcon gamepad_icon(int size = 18, const QColor &color = QColor("#b9c2d1"));
	static QIcon film_icon(int size = 18, const QColor &color = QColor("#b9c2d1"));
	static QIcon studio_icon(int size = 18, const QColor &color = QColor("#b9c2d1"));
	static QIcon settings_icon(int size = 18, const QColor &color = QColor("#b9c2d1"));
	static QIcon home_icon(int size = 18, const QColor &color = QColor("#b9c2d1"));
	static QIcon activity_icon(int size = 18, const QColor &color = QColor("#b9c2d1"));
	static QIcon zap_icon(int size = 18, const QColor &color = QColor("#b9c2d1"));
	static QIcon alert_icon(int size = 18, const QColor &color = QColor("#b9c2d1"));
	static QIcon send_icon(int size = 18, const QColor &color = QColor("#b9c2d1"));
	static QIcon grid_icon(int size = 18, const QColor &color = QColor("#b9c2d1"));
	static QIcon list_icon(int size = 18, const QColor &color = QColor("#b9c2d1"));
	static QIcon back_icon(int size = 18, const QColor &color = QColor("#8995a9"));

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
	static QIcon scissors_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon trash_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon mic_icon(bool muted, int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon filters_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon chevron_down_icon(int size = 14, const QColor &color = QColor("#94a3b8"));
	static QIcon chevron_up_icon(int size = 14, const QColor &color = QColor("#94a3b8"));
	static QIcon plus_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon more_vert_icon(int size = 16, const QColor &color = QColor("#cbd5e1"));
	static QIcon star_icon(bool filled, int size = 16, const QColor &color = QColor("#facc15"));
	static QIcon close_icon(int size = 14, const QColor &color = QColor("#cbd5e1"));
	static QIcon minimize_icon(int size = 14, const QColor &color = QColor("#cbd5e1"));
	static QIcon maximize_icon(int size = 14, const QColor &color = QColor("#cbd5e1"));
	static QIcon restore_icon(int size = 14, const QColor &color = QColor("#cbd5e1"));

	// A++ shell: navigation, capture deck and Start page
	static QIcon search_icon(int size, const QColor &color);
	static QIcon search_x_icon(int size, const QColor &color);
	static QIcon copy_icon(int size, const QColor &color);
	static QIcon external_icon(int size, const QColor &color);
	static QIcon pencil_icon(int size, const QColor &color);
	static QIcon link_icon(int size, const QColor &color);
	static QIcon check_square_icon(int size, const QColor &color);
	static QIcon file_x_icon(int size, const QColor &color);
	static QIcon jump_icon(bool forward, int size, const QColor &color); // to the range's start or end
	static QIcon seek_icon(bool forward, int size, const QColor &color); // a few seconds back or ahead
	static QIcon download_icon(int size, const QColor &color);
	static QIcon zoom_in_icon(int size, const QColor &color);
	static QIcon source_icon(const QString &source_id, int size, const QColor &color); // by OBS source type
	static QIcon fullscreen_icon(bool enter, int size, const QColor &color);
	static QIcon audio_lines_icon(int size, const QColor &color);
	static QIcon record_icon(int size, const QColor &color);
	static QIcon power_icon(int size, const QColor &color);
	static QIcon info_icon(int size, const QColor &color);
	static QIcon flag_icon(int size, const QColor &color);
	static QIcon keyboard_icon(int size, const QColor &color);
	static QIcon arrow_right_icon(int size, const QColor &color);
	static QIcon chevron_right_icon(int size, const QColor &color);
};

} // namespace playtape::frontend
