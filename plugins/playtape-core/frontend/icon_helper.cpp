// Icon shapes from Lucide (https://lucide.dev), ISC License, Copyright (c) Lucide Contributors;
// licence text in docs/playtape/release/licenses/LUCIDE-LICENSE.txt.

#include "icon_helper.hpp"

#include <QByteArray>
#include <QPainter>
#include <QSvgRenderer>

namespace playtape::frontend {

namespace {

constexpr const char *k_house = R"(<path d="M15 21v-8a1 1 0 0 0-1-1h-4a1 1 0 0 0-1 1v8"/><path d="M3 10a2 2 0 0 1 .709-1.528l7-5.999a2 2 0 0 1 2.582 0l7 5.999A2 2 0 0 1 21 10v9a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"/>)";
constexpr const char *k_clapperboard = R"(<path d="M20.2 6 3 11l-.9-2.4c-.3-1.1.3-2.2 1.3-2.5l13.5-4c1.1-.3 2.2.3 2.5 1.3Z"/><path d="m6.2 5.3 3.1 3.9"/><path d="m12.4 3.4 3.1 4"/><path d="M3 11h18v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2Z"/>)";
constexpr const char *k_layers = R"(<path d="m12.83 2.18a2 2 0 0 0-1.66 0L2.6 6.08a1 1 0 0 0 0 1.83l8.58 3.91a2 2 0 0 0 1.66 0l8.58-3.9a1 1 0 0 0 0-1.83Z"/><path d="m22 17.65-9.17 4.16a2 2 0 0 1-1.66 0L2 17.65"/><path d="m22 12.65-9.17 4.16a2 2 0 0 1-1.66 0L2 12.65"/>)";
constexpr const char *k_audio_lines = R"(<path d="M2 10v3"/><path d="M6 6v11"/><path d="M10 3v18"/><path d="M14 8v7"/><path d="M18 5v13"/><path d="M22 10v3"/>)";
constexpr const char *k_gamepad = R"(<path d="M6 11h4"/><path d="M8 9v4"/><path d="M15 12h.01"/><path d="M18 10h.01"/><path d="M17.32 5H6.68a4 4 0 0 0-3.978 3.59c-.006.052-.01.101-.017.152C2.604 9.416 2 14.456 2 16a3 3 0 0 0 3 3c1 0 1.5-.5 2-1l1.414-1.414A2 2 0 0 1 9.828 16h4.344a2 2 0 0 1 1.414.586L17 18c.5.5 1 1 2 1a3 3 0 0 0 3-3c0-1.545-.604-6.584-.685-7.258-.007-.05-.011-.1-.017-.151A4 4 0 0 0 17.32 5z"/>)";
constexpr const char *k_settings = R"(<path d="M12.22 2h-.44a2 2 0 0 0-2 2v.18a2 2 0 0 1-1 1.73l-.43.25a2 2 0 0 1-2 0l-.15-.08a2 2 0 0 0-2.73.73l-.22.38a2 2 0 0 0 .73 2.73l.15.1a2 2 0 0 1 1 1.72v.51a2 2 0 0 1-1 1.74l-.15.09a2 2 0 0 0-.73 2.73l.22.38a2 2 0 0 0 2.73.73l.15-.08a2 2 0 0 1 2 0l.43.25a2 2 0 0 1 1 1.73V20a2 2 0 0 0 2 2h.44a2 2 0 0 0 2-2v-.18a2 2 0 0 1 1-1.73l.43-.25a2 2 0 0 1 2 0l.15.08a2 2 0 0 0 2.73-.73l.22-.39a2 2 0 0 0-.73-2.73l-.15-.08a2 2 0 0 1-1-1.74v-.5a2 2 0 0 1 1-1.74l.15-.09a2 2 0 0 0 .73-2.73l-.22-.38a2 2 0 0 0-2.73-.73l-.15.08a2 2 0 0 1-2 0l-.43-.25a2 2 0 0 1-1-1.73V4a2 2 0 0 0-2-2z"/><circle cx="12" cy="12" r="3"/>)";
constexpr const char *k_activity = R"(<path d="M22 12h-2.48a2 2 0 0 0-1.93 1.46l-2.35 8.36a.25.25 0 0 1-.48 0L9.24 2.18a.25.25 0 0 0-.48 0l-2.35 8.36A2 2 0 0 1 4.49 12H2"/>)";
constexpr const char *k_zap = R"(<path d="M4 14a1 1 0 0 1-.78-1.63l9.9-10.2a.5.5 0 0 1 .86.46l-1.92 6.02A1 1 0 0 0 13 10h7a1 1 0 0 1 .78 1.63l-9.9 10.2a.5.5 0 0 1-.86-.46l1.92-6.02A1 1 0 0 0 11 14z"/>)";
constexpr const char *k_alert = R"(<path d="m21.73 18-8-14a2 2 0 0 0-3.48 0l-8 14A2 2 0 0 0 4 21h16a2 2 0 0 0 1.73-3"/><path d="M12 9v4"/><path d="M12 17h.01"/>)";
constexpr const char *k_send = R"(<path d="M14.536 21.686a.5.5 0 0 0 .937-.024l6.5-19a.496.496 0 0 0-.635-.635l-19 6.5a.5.5 0 0 0-.024.937l7.93 3.18a2 2 0 0 1 1.112 1.11z"/><path d="m21.854 2.147-10.94 10.939"/>)";
constexpr const char *k_grid = R"(<rect width="7" height="7" x="3" y="3" rx="1"/><rect width="7" height="7" x="14" y="3" rx="1"/><rect width="7" height="7" x="14" y="14" rx="1"/><rect width="7" height="7" x="3" y="14" rx="1"/>)";
constexpr const char *k_list = R"(<path d="M3 12h.01"/><path d="M3 18h.01"/><path d="M3 6h.01"/><path d="M8 12h13"/><path d="M8 18h13"/><path d="M8 6h13"/>)";
constexpr const char *k_arrow_left = R"(<path d="m12 19-7-7 7-7"/><path d="M19 12H5"/>)";
constexpr const char *k_arrow_right = R"(<path d="M5 12h14"/><path d="m12 5 7 7-7 7"/>)";
constexpr const char *k_arrow_up = R"(<path d="m5 12 7-7 7 7"/><path d="M12 19V5"/>)";
constexpr const char *k_arrow_down = R"(<path d="M12 5v14"/><path d="m19 12-7 7-7-7"/>)";
constexpr const char *k_eye = R"(<path d="M2.062 12.348a1 1 0 0 1 0-.696 10.75 10.75 0 0 1 19.876 0 1 1 0 0 1 0 .696 10.75 10.75 0 0 1-19.876 0"/><circle cx="12" cy="12" r="3"/>)";
constexpr const char *k_eye_off = R"(<path d="M10.733 5.076a10.744 10.744 0 0 1 11.205 6.575 1 1 0 0 1 0 .696 10.747 10.747 0 0 1-1.444 2.49"/><path d="M14.084 14.158a3 3 0 0 1-4.242-4.242"/><path d="M17.479 17.499a10.75 10.75 0 0 1-15.417-5.151 1 1 0 0 1 0-.696 10.75 10.75 0 0 1 4.446-5.143"/><path d="m2 2 20 20"/>)";
constexpr const char *k_lock = R"(<rect width="18" height="11" x="3" y="11" rx="2"/><path d="M7 11V7a5 5 0 0 1 10 0v4"/>)";
constexpr const char *k_lock_open = R"(<rect width="18" height="11" x="3" y="11" rx="2"/><path d="M7 11V7a5 5 0 0 1 9.9-1"/>)";
constexpr const char *k_save = R"(<path d="M15.2 3a2 2 0 0 1 1.4.6l3.8 3.8a2 2 0 0 1 .6 1.4V19a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2z"/><path d="M17 21v-7a1 1 0 0 0-1-1H8a1 1 0 0 0-1 1v7"/><path d="M7 3v4a1 1 0 0 0 1 1h7"/>)";
constexpr const char *k_pin = R"(<path d="M12 17v5"/><path d="M9 10.76a2 2 0 0 1-1.11 1.79l-1.78.9A2 2 0 0 0 5 15.24V16a1 1 0 0 0 1 1h12a1 1 0 0 0 1-1v-.76a2 2 0 0 0-1.11-1.79l-1.78-.9A2 2 0 0 1 15 10.76V7a1 1 0 0 1 1-1 2 2 0 0 0 0-4H8a2 2 0 0 0 0 4 1 1 0 0 1 1 1z"/>)";
constexpr const char *k_refresh = R"(<path d="M3 12a9 9 0 1 0 9-9 9.75 9.75 0 0 0-6.74 2.74L3 8"/><path d="M3 3v5h5"/>)";
constexpr const char *k_folder = R"(<path d="m6 14 1.5-2.9A2 2 0 0 1 9.24 10H20a2 2 0 0 1 1.94 2.5l-1.54 6a2 2 0 0 1-1.95 1.5H4a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h3.9a2 2 0 0 1 1.69.9l.81 1.2a2 2 0 0 0 1.67.9H18a2 2 0 0 1 2 2v2"/>)";
constexpr const char *k_play = R"(<polygon points="6 3 20 12 6 21 6 3"/>)";
constexpr const char *k_pause = R"(<rect x="14" y="4" width="4" height="16" rx="1"/><rect x="6" y="4" width="4" height="16" rx="1"/>)";
constexpr const char *k_square = R"(<rect width="18" height="18" x="3" y="3" rx="2"/>)";
constexpr const char *k_fit = R"(<path d="M8 3H5a2 2 0 0 0-2 2v3"/><path d="M21 8V5a2 2 0 0 0-2-2h-3"/><path d="M3 16v3a2 2 0 0 0 2 2h3"/><path d="M16 21h3a2 2 0 0 0 2-2v-3"/>)";
constexpr const char *k_center = R"(<circle cx="12" cy="12" r="10"/><path d="M22 12h-4"/><path d="M6 12H2"/><path d="M12 6V2"/><path d="M12 22v-4"/>)";
constexpr const char *k_stretch = R"(<path d="M15 3h6v6"/><path d="M9 21H3v-6"/><path d="m21 3-7 7"/><path d="m3 21 7-7"/>)";
constexpr const char *k_volume = R"(<path d="M11 4.702a.705.705 0 0 0-1.203-.498L6.413 7.587A1.4 1.4 0 0 1 5.416 8H3a1 1 0 0 0-1 1v6a1 1 0 0 0 1 1h2.416a1.4 1.4 0 0 1 .997.413l3.383 3.384A.705.705 0 0 0 11 19.298z"/><path d="M16 9a5 5 0 0 1 0 6"/><path d="M19.364 18.364a9 9 0 0 0 0-12.728"/>)";
constexpr const char *k_volume_x = R"(<path d="M11 4.702a.705.705 0 0 0-1.203-.498L6.413 7.587A1.4 1.4 0 0 1 5.416 8H3a1 1 0 0 0-1 1v6a1 1 0 0 0 1 1h2.416a1.4 1.4 0 0 1 .997.413l3.383 3.384A.705.705 0 0 0 11 19.298z"/><path d="m22 9-6 6"/><path d="m16 9 6 6"/>)";
constexpr const char *k_scissors = R"(<circle cx="6" cy="6" r="3"/><path d="M8.12 8.12 12 12"/><path d="M20 4 8.12 15.88"/><circle cx="6" cy="18" r="3"/><path d="M14.8 14.8 20 20"/>)";
constexpr const char *k_trash = R"(<path d="M3 6h18"/><path d="M19 6v14c0 1-1 2-2 2H7c-1 0-2-1-2-2V6"/><path d="M8 6V4c0-1 1-2 2-2h4c1 0 2 1 2 2v2"/><path d="M10 11v6"/><path d="M14 11v6"/>)";
constexpr const char *k_mic = R"(<path d="M12 2a3 3 0 0 0-3 3v7a3 3 0 0 0 6 0V5a3 3 0 0 0-3-3Z"/><path d="M19 10v2a7 7 0 0 1-14 0v-2"/><path d="M12 19v3"/>)";
constexpr const char *k_mic_off = R"(<path d="m2 2 20 20"/><path d="M18.89 13.23A7.12 7.12 0 0 0 19 12v-2"/><path d="M5 10v2a7 7 0 0 0 12 5"/><path d="M15 9.34V5a3 3 0 0 0-5.68-1.33"/><path d="M9 9v3a3 3 0 0 0 5.12 2.12"/><path d="M12 19v3"/>)";
constexpr const char *k_sliders = R"(<path d="M21 4h-7"/><path d="M10 4H3"/><path d="M21 12h-9"/><path d="M8 12H3"/><path d="M21 20h-5"/><path d="M12 20H3"/><path d="M14 2v4"/><path d="M8 10v4"/><path d="M16 18v4"/>)";
constexpr const char *k_chevron_down = R"(<path d="m6 9 6 6 6-6"/>)";
constexpr const char *k_chevron_up = R"(<path d="m18 15-6-6-6 6"/>)";
constexpr const char *k_chevron_right = R"(<path d="m9 18 6-6-6-6"/>)";
constexpr const char *k_plus = R"(<path d="M5 12h14"/><path d="M12 5v14"/>)";
constexpr const char *k_more_vert = R"(<circle cx="12" cy="12" r="1"/><circle cx="12" cy="5" r="1"/><circle cx="12" cy="19" r="1"/>)";
constexpr const char *k_star = R"(<path d="M11.525 2.295a.53.53 0 0 1 .95 0l2.31 4.679a2.123 2.123 0 0 0 1.595 1.16l5.166.756a.53.53 0 0 1 .294.904l-3.736 3.638a2.123 2.123 0 0 0-.611 1.878l.882 5.14a.53.53 0 0 1-.771.56l-4.618-2.428a2.122 2.122 0 0 0-1.973 0L6.396 21.01a.53.53 0 0 1-.77-.56l.881-5.139a2.122 2.122 0 0 0-.611-1.879L2.16 9.795a.53.53 0 0 1 .294-.906l5.165-.755a2.122 2.122 0 0 0 1.597-1.16z"/>)";
constexpr const char *k_close = R"(<path d="M18 6 6 18"/><path d="m6 6 12 12"/>)";
constexpr const char *k_minimize = R"(<path d="M5 12h14"/>)";
constexpr const char *k_maximize = R"(<rect width="14" height="14" x="5" y="5" rx="1.5"/>)";
constexpr const char *k_restore = R"(<rect width="12" height="12" x="8" y="8" rx="1.5"/><path d="M4 16V5.5A1.5 1.5 0 0 1 5.5 4H16"/>)";
constexpr const char *k_record = R"(<circle cx="12" cy="12" r="10"/><circle cx="12" cy="12" r="1"/>)";
constexpr const char *k_info = R"(<circle cx="12" cy="12" r="10"/><path d="M12 16v-4"/><path d="M12 8h.01"/>)";
constexpr const char *k_power = R"(<path d="M12 2v10"/><path d="M18.4 6.6a9 9 0 1 1-12.77.04"/>)";
constexpr const char *k_flag = R"(<path d="M4 15s1-1 4-1 5 2 8 2 4-1 4-1V3s-1 1-4 1-5-2-8-2-4 1-4 1z"/><path d="M4 22v-7"/>)";
constexpr const char *k_keyboard = R"(<path d="M10 8h.01"/><path d="M12 12h.01"/><path d="M14 8h.01"/><path d="M16 12h.01"/><path d="M18 8h.01"/><path d="M6 8h.01"/><path d="M7 16h10"/><path d="M8 12h.01"/><rect width="20" height="16" x="2" y="4" rx="2"/>)";
constexpr const char *k_search = R"(<circle cx="11" cy="11" r="8"/><path d="m21 21-4.3-4.3"/>)";
constexpr const char *k_search_x = R"(<path d="m13.5 8.5-5 5"/><path d="m8.5 8.5 5 5"/><circle cx="11" cy="11" r="8"/><path d="m21 21-4.3-4.3"/>)";
constexpr const char *k_copy = R"(<rect width="14" height="14" x="8" y="8" rx="2" ry="2"/><path d="M4 16c-1.1 0-2-.9-2-2V4c0-1.1.9-2 2-2h10c1.1 0 2 .9 2 2"/>)";
constexpr const char *k_external = R"(<path d="M15 3h6v6"/><path d="M10 14 21 3"/><path d="M18 13v6a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2h6"/>)";
constexpr const char *k_pencil = R"(<path d="M21.174 6.812a1 1 0 0 0-3.986-3.987L3.842 16.174a2 2 0 0 0-.5.83l-1.321 4.352a.5.5 0 0 0 .623.622l4.353-1.32a2 2 0 0 0 .83-.497z"/><path d="m15 5 4 4"/>)";
constexpr const char *k_link = R"(<path d="M10 13a5 5 0 0 0 7.54.54l3-3a5 5 0 0 0-7.07-7.07l-1.72 1.71"/><path d="M14 11a5 5 0 0 0-7.54-.54l-3 3a5 5 0 0 0 7.07 7.07l1.71-1.71"/>)";
constexpr const char *k_check_square = R"(<rect width="18" height="18" x="3" y="3" rx="2"/><path d="m9 12 2 2 4-4"/>)";
constexpr const char *k_file_x = R"(<path d="M15 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V7Z"/><path d="M14 2v4a2 2 0 0 0 2 2h4"/><path d="m14.5 12.5-5 5"/><path d="m9.5 12.5 5 5"/>)";

constexpr const char *k_skip_back = R"(<polygon points="19 20 9 12 19 4 19 20"/><line x1="5" x2="5" y1="19" y2="5"/>)";
constexpr const char *k_skip_forward = R"(<polygon points="5 4 15 12 5 20 5 4"/><line x1="19" x2="19" y1="5" y2="19"/>)";
constexpr const char *k_rewind = R"(<polygon points="11 19 2 12 11 5 11 19"/><polygon points="22 19 13 12 22 5 22 19"/>)";
constexpr const char *k_fast_forward = R"(<polygon points="13 19 22 12 13 5 13 19"/><polygon points="2 19 11 12 2 5 2 19"/>)";
constexpr const char *k_download = R"(<path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"/><polyline points="7 10 12 15 17 10"/><line x1="12" x2="12" y1="15" y2="3"/>)";
constexpr const char *k_zoom_in = R"(<circle cx="11" cy="11" r="8"/><path d="m21 21-4.3-4.3"/><path d="M11 8v6"/><path d="M8 11h6"/>)";

constexpr const char *k_enter_fullscreen = R"(<path d="M8 3H5a2 2 0 0 0-2 2v3"/><path d="M21 8V5a2 2 0 0 0-2-2h-3"/><path d="M3 16v3a2 2 0 0 0 2 2h3"/><path d="M16 21h3a2 2 0 0 0 2-2v-3"/>)";
constexpr const char *k_leave_fullscreen = R"(<path d="M8 3v3a2 2 0 0 1-2 2H3"/><path d="M21 8h-3a2 2 0 0 1-2-2V3"/><path d="M3 16h3a2 2 0 0 1 2 2v3"/><path d="M16 21v-3a2 2 0 0 1 2-2h3"/>)";

constexpr const char *k_monitor = R"(<rect width="20" height="14" x="2" y="3" rx="2"/><path d="M8 21h8"/><path d="M12 17v4"/>)";
constexpr const char *k_app_window = R"(<rect x="2" y="4" width="20" height="16" rx="2"/><path d="M10 4v4"/><path d="M2 8h20"/><path d="M6 4v4"/>)";
constexpr const char *k_video = R"(<path d="m16 13 5.223 3.482a.5.5 0 0 0 .777-.416V7.87a.5.5 0 0 0-.752-.432L16 10.5"/><rect x="2" y="6" width="14" height="12" rx="2"/>)";
constexpr const char *k_image = R"(<rect width="18" height="18" x="3" y="3" rx="2" ry="2"/><circle cx="9" cy="9" r="2"/><path d="m21 15-3.086-3.086a2 2 0 0 0-2.828 0L6 21"/>)";
constexpr const char *k_type = R"(<polyline points="4 7 4 4 20 4 20 7"/><line x1="9" x2="15" y1="20" y2="20"/><line x1="12" x2="12" y1="4" y2="20"/>)";
constexpr const char *k_globe = R"(<circle cx="12" cy="12" r="10"/><path d="M12 2a14.5 14.5 0 0 0 0 20 14.5 14.5 0 0 0 0-20"/><path d="M2 12h20"/>)";
// Rendered at three times the logical size so the icon stays sharp on scaled displays.
QIcon svg_icon(const char *shape, int size, const QColor &color, bool filled = false)
{
	const QByteArray hex = color.name(QColor::HexRgb).toLatin1();
	const QByteArray svg = QByteArray("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' stroke-width='2' "
					  "stroke-linecap='round' stroke-linejoin='round' stroke='") +
			       hex + "' fill='" + (filled ? hex : QByteArray("none")) + "'>" + shape + "</svg>";
	QSvgRenderer renderer(svg);
	QPixmap pm(size * 3, size * 3);
	pm.fill(Qt::transparent);
	QPainter painter(&pm);
	painter.setOpacity(color.alphaF());
	renderer.render(&painter);
	painter.end();
	return QIcon(pm);
}

} // namespace

QIcon IconHelper::gamepad_icon(int size, const QColor &color)
{
	return svg_icon(k_gamepad, size, color);
}

QIcon IconHelper::film_icon(int size, const QColor &color)
{
	return svg_icon(k_clapperboard, size, color);
}

QIcon IconHelper::studio_icon(int size, const QColor &color)
{
	return svg_icon(k_layers, size, color);
}

QIcon IconHelper::settings_icon(int size, const QColor &color)
{
	return svg_icon(k_settings, size, color);
}

QIcon IconHelper::home_icon(int size, const QColor &color)
{
	return svg_icon(k_house, size, color);
}

QIcon IconHelper::activity_icon(int size, const QColor &color)
{
	return svg_icon(k_activity, size, color);
}

QIcon IconHelper::zap_icon(int size, const QColor &color)
{
	return svg_icon(k_zap, size, color);
}

QIcon IconHelper::alert_icon(int size, const QColor &color)
{
	return svg_icon(k_alert, size, color);
}

QIcon IconHelper::send_icon(int size, const QColor &color)
{
	return svg_icon(k_send, size, color);
}

QIcon IconHelper::grid_icon(int size, const QColor &color)
{
	return svg_icon(k_grid, size, color);
}

QIcon IconHelper::list_icon(int size, const QColor &color)
{
	return svg_icon(k_list, size, color);
}

QIcon IconHelper::back_icon(int size, const QColor &color)
{
	return svg_icon(k_arrow_left, size, color);
}

QIcon IconHelper::arrow_up_icon(int size, const QColor &color)
{
	return svg_icon(k_arrow_up, size, color);
}

QIcon IconHelper::arrow_down_icon(int size, const QColor &color)
{
	return svg_icon(k_arrow_down, size, color);
}

QIcon IconHelper::save_icon(int size, const QColor &color)
{
	return svg_icon(k_save, size, color);
}

QIcon IconHelper::refresh_icon(int size, const QColor &color)
{
	return svg_icon(k_refresh, size, color);
}

QIcon IconHelper::folder_icon(int size, const QColor &color)
{
	return svg_icon(k_folder, size, color);
}

QIcon IconHelper::play_icon(int size, const QColor &color)
{
	return svg_icon(k_play, size, color);
}

QIcon IconHelper::fit_icon(int size, const QColor &color)
{
	return svg_icon(k_fit, size, color);
}

QIcon IconHelper::center_icon(int size, const QColor &color)
{
	return svg_icon(k_center, size, color);
}

QIcon IconHelper::stretch_icon(int size, const QColor &color)
{
	return svg_icon(k_stretch, size, color);
}

QIcon IconHelper::reset_icon(int size, const QColor &color)
{
	return svg_icon(k_refresh, size, color);
}

QIcon IconHelper::pause_icon(int size, const QColor &color)
{
	return svg_icon(k_pause, size, color);
}

QIcon IconHelper::stop_icon(int size, const QColor &color)
{
	return svg_icon(k_square, size, color);
}

QIcon IconHelper::scissors_icon(int size, const QColor &color)
{
	return svg_icon(k_scissors, size, color);
}

QIcon IconHelper::trash_icon(int size, const QColor &color)
{
	return svg_icon(k_trash, size, color);
}

QIcon IconHelper::filters_icon(int size, const QColor &color)
{
	return svg_icon(k_sliders, size, color);
}

QIcon IconHelper::chevron_down_icon(int size, const QColor &color)
{
	return svg_icon(k_chevron_down, size, color);
}

QIcon IconHelper::chevron_up_icon(int size, const QColor &color)
{
	return svg_icon(k_chevron_up, size, color);
}

QIcon IconHelper::plus_icon(int size, const QColor &color)
{
	return svg_icon(k_plus, size, color);
}

QIcon IconHelper::more_vert_icon(int size, const QColor &color)
{
	return svg_icon(k_more_vert, size, color);
}

QIcon IconHelper::close_icon(int size, const QColor &color)
{
	return svg_icon(k_close, size, color);
}

QIcon IconHelper::minimize_icon(int size, const QColor &color)
{
	return svg_icon(k_minimize, size, color);
}

QIcon IconHelper::maximize_icon(int size, const QColor &color)
{
	return svg_icon(k_maximize, size, color);
}

QIcon IconHelper::restore_icon(int size, const QColor &color)
{
	return svg_icon(k_restore, size, color);
}

QIcon IconHelper::record_icon(int size, const QColor &color)
{
	return svg_icon(k_record, size, color);
}

QIcon IconHelper::info_icon(int size, const QColor &color)
{
	return svg_icon(k_info, size, color);
}

QIcon IconHelper::power_icon(int size, const QColor &color)
{
	return svg_icon(k_power, size, color);
}

QIcon IconHelper::flag_icon(int size, const QColor &color)
{
	return svg_icon(k_flag, size, color);
}

QIcon IconHelper::keyboard_icon(int size, const QColor &color)
{
	return svg_icon(k_keyboard, size, color);
}

QIcon IconHelper::arrow_right_icon(int size, const QColor &color)
{
	return svg_icon(k_arrow_right, size, color);
}

QIcon IconHelper::chevron_right_icon(int size, const QColor &color)
{
	return svg_icon(k_chevron_right, size, color);
}

QIcon IconHelper::eye_icon(bool visible, int size, const QColor &color)
{
	return svg_icon(visible ? k_eye : k_eye_off, size, color);
}

QIcon IconHelper::lock_icon(bool locked, int size, const QColor &color)
{
	return svg_icon(locked ? k_lock : k_lock_open, size, color);
}

QIcon IconHelper::volume_icon(bool muted, int size, const QColor &color)
{
	return svg_icon(muted ? k_volume_x : k_volume, size, color);
}

QIcon IconHelper::mic_icon(bool muted, int size, const QColor &color)
{
	return svg_icon(muted ? k_mic_off : k_mic, size, color);
}

QIcon IconHelper::pin_icon(bool pinned, int size, const QColor &color)
{
	return svg_icon(k_pin, size, color, pinned);
}

QIcon IconHelper::star_icon(bool filled, int size, const QColor &color)
{
	return svg_icon(k_star, size, color, filled);
}

QIcon IconHelper::search_icon(int size, const QColor &color)
{
	return svg_icon(k_search, size, color);
}

QIcon IconHelper::search_x_icon(int size, const QColor &color)
{
	return svg_icon(k_search_x, size, color);
}

QIcon IconHelper::copy_icon(int size, const QColor &color)
{
	return svg_icon(k_copy, size, color);
}

QIcon IconHelper::external_icon(int size, const QColor &color)
{
	return svg_icon(k_external, size, color);
}

QIcon IconHelper::pencil_icon(int size, const QColor &color)
{
	return svg_icon(k_pencil, size, color);
}

QIcon IconHelper::link_icon(int size, const QColor &color)
{
	return svg_icon(k_link, size, color);
}

QIcon IconHelper::check_square_icon(int size, const QColor &color)
{
	return svg_icon(k_check_square, size, color);
}

QIcon IconHelper::file_x_icon(int size, const QColor &color)
{
	return svg_icon(k_file_x, size, color);
}

QIcon IconHelper::jump_icon(bool forward, int size, const QColor &color)
{
	return svg_icon(forward ? k_skip_forward : k_skip_back, size, color);
}

QIcon IconHelper::seek_icon(bool forward, int size, const QColor &color)
{
	return svg_icon(forward ? k_fast_forward : k_rewind, size, color);
}

QIcon IconHelper::download_icon(int size, const QColor &color)
{
	return svg_icon(k_download, size, color);
}

QIcon IconHelper::zoom_in_icon(int size, const QColor &color)
{
	return svg_icon(k_zoom_in, size, color);
}

QIcon IconHelper::fullscreen_icon(bool enter, int size, const QColor &color)
{
	return svg_icon(enter ? k_enter_fullscreen : k_leave_fullscreen, size, color);
}

QIcon IconHelper::source_icon(const QString &source_id, int size, const QColor &color)
{
	static const std::pair<const char *, const char *> shapes[] = {
		{"window_capture", k_app_window}, {"monitor_capture", k_monitor}, {"dshow_input", k_video},
		{"image_source", k_image},        {"text_", k_type},              {"browser_source", k_globe},
	};
	if (source_id == QLatin1String("game_capture")) return gamepad_icon(size, color);
	for (const auto &[prefix, shape] : shapes) {
		if (source_id.startsWith(QLatin1String(prefix))) return svg_icon(shape, size, color);
	}
	return svg_icon(k_square, size, color);
}

QIcon IconHelper::audio_lines_icon(int size, const QColor &color)
{
	return svg_icon(k_audio_lines, size, color);
}

} // namespace playtape::frontend
