#include "frontend/views/studio_view.hpp"

#include "core/capture_state_manager.hpp"
#include "core/game_profile_manager.hpp"
#include "core/logger.hpp"
#include "core/service_manager.hpp"
#include "frontend/tr_text.hpp"
#include "playtape/logic/studio_source.hpp"

#include <obs-frontend-api.h>
#include <obs.h>

#include <QCursor>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>

#include <string>

namespace playtape::frontend {

namespace {

std::string get_unique_source_name(const std::string &base_name)
{
	std::string name = base_name;
	int index = 2;
	while (true) {
		obs_source_t *s = obs_get_source_by_name(name.c_str());
		if (!s) {
			break;
		}
		obs_source_release(s);
		name = base_name + " " + std::to_string(index++);
	}
	return name;
}

} // namespace

void StudioView::add_quick_source(const QString &id, const QString &name)
{
	obs_source_t *current_scene_source = obs_frontend_get_current_scene();
	if (!current_scene_source) return;

	obs_scene_t *scene = obs_scene_from_source(current_scene_source);
	if (!scene) {
		obs_source_release(current_scene_source);
		return;
	}

	std::string unique_name = get_unique_source_name(name.toStdString());
	obs_source_t *src = nullptr;

	if (id == "game_capture") {
		obs_data_t *settings = obs_data_create();
		obs_data_set_string(settings, "capture_mode", "any");
		src = obs_source_create("game_capture", unique_name.c_str(), settings, nullptr);
		obs_data_release(settings);
		if (src) {
			obs_sceneitem_t *item = obs_scene_add(scene, src);
			obs_sceneitem_set_order(item, OBS_ORDER_MOVE_BOTTOM);
			obs_source_release(src);
		}
	} else if (id == "window_capture") {
		src = obs_source_create("window_capture", unique_name.c_str(), nullptr, nullptr);
		if (src) {
			obs_scene_add(scene, src);
			obs_source_release(src);
		}
	} else if (id == "monitor_capture") {
		src = obs_source_create("monitor_capture", unique_name.c_str(), nullptr, nullptr);
		if (src) {
			obs_scene_add(scene, src);
			obs_source_release(src);
		}
	} else if (id == "dshow_input") {
		src = obs_source_create("dshow_input", unique_name.c_str(), nullptr, nullptr);
		if (src) {
			obs_sceneitem_t *item = obs_scene_add(scene, src);
			obs_video_info ovi;
			if (obs_get_video_info(&ovi)) {
				struct vec2 scale = {0.3f, 0.3f};
				struct vec2 pos = {static_cast<float>(ovi.base_width) - 520.0f,
				                   static_cast<float>(ovi.base_height) - 340.0f};
				obs_sceneitem_set_scale(item, &scale);
				obs_sceneitem_set_pos(item, &pos);
			}
			obs_source_release(src);
		}
	} else if (id == "image_source") {
		QString file = QFileDialog::getOpenFileName(
			this,
			tr_text("PlayTape.Studio.SelectImage", "Wybierz plik graficzny (PNG/JPG)"),
			QString(),
			"Obrazy (*.png *.jpg *.jpeg *.bmp *.webp);;Wszystkie pliki (*.*)");
		if (!file.isEmpty()) {
			obs_data_t *settings = obs_data_create();
			obs_data_set_string(settings, "file", file.toUtf8().constData());
			src = obs_source_create("image_source", unique_name.c_str(), settings, nullptr);
			obs_data_release(settings);
			if (src) {
				obs_scene_add(scene, src);
				obs_source_release(src);
			}
		}
	} else if (playtape::logic::is_text_source_id(id.toStdString())) {
		obs_data_t *settings = obs_data_create();
		obs_data_set_string(settings, "text",
				    tr_text("PlayTape.Studio.DefaultText", "PlayTape").toUtf8().constData());
		src = obs_source_create("text_gdiplus_v3", unique_name.c_str(), settings, nullptr);
		if (!src) {
			src = obs_source_create("text_gdiplus_v2", unique_name.c_str(), settings, nullptr);
		}
		if (!src) {
			src = obs_source_create("text_gdiplus", unique_name.c_str(), settings, nullptr);
		}
		obs_data_release(settings);
		if (src) {
			obs_scene_add(scene, src);
			obs_source_release(src);
		}
	} else if (id == "browser_source") {
		bool ok = false;
		QString url = QInputDialog::getText(
			this, tr_text("PlayTape.Studio.OverlayUrlTitle", "Dodaj nakładkę"),
			tr_text("PlayTape.Studio.OverlayUrlPrompt", "Adres nakładki (URL):"), QLineEdit::Normal,
			"https://", &ok);
		if (ok && !url.trimmed().isEmpty()) {
			obs_data_t *settings = obs_data_create();
			obs_data_set_string(settings, "url", url.trimmed().toUtf8().constData());
			obs_video_info ovi;
			if (obs_get_video_info(&ovi)) {
				obs_data_set_int(settings, "width", ovi.base_width);
				obs_data_set_int(settings, "height", ovi.base_height);
			}
			src = obs_source_create("browser_source", unique_name.c_str(), settings, nullptr);
			obs_data_release(settings);
			if (src) {
				obs_sceneitem_t *item = obs_scene_add(scene, src);
				if (item) {
					struct vec2 pos = {0.0f, 0.0f};
					struct vec2 scale = {1.0f, 1.0f};
					obs_sceneitem_set_pos(item, &pos);
					obs_sceneitem_set_scale(item, &scale);
				}
				obs_source_release(src);
			}
		}
	}

	obs_source_release(current_scene_source);
	obs_frontend_save();
	emit source_list_changed();
}

void StudioView::show_add_source_menu()
{
	QMenu menu(this);
	auto *act_game = menu.addAction("🎮  " + tr_text("PlayTape.Studio.SourceGameCapture", "Przechwytywanie gry"));
	auto *act_win = menu.addAction("🪟  " + tr_text("PlayTape.Studio.SourceWindowCapture", "Przechwytywanie okna"));
	auto *act_disp = menu.addAction("🖥  " + tr_text("PlayTape.Studio.SourceDisplayCapture", "Przechwytywanie ekranu (Pulpit)"));
	auto *act_cam = menu.addAction("📹  " + tr_text("PlayTape.Studio.SourceWebcam", "Kamera internetowa"));
	auto *act_img = menu.addAction("🖼  " + tr_text("PlayTape.Studio.SourceImage", "Obraz / Logo"));
	auto *act_text = menu.addAction("✍  " + tr_text("PlayTape.Studio.SourceText", "Tekst / Napis"));
	auto *act_overlay = menu.addAction("🌐  " + tr_text("PlayTape.Studio.SourceOverlay", "Nakładka (URL)"));
	auto *act_color = menu.addAction("🎨  " + tr_text("PlayTape.Studio.SourceColor", "Źródło koloru"));

	QAction *selected = menu.exec(QCursor::pos());
	if (!selected) return;

	obs_source_t *current_scene_source = obs_frontend_get_current_scene();
	if (!current_scene_source) return;

	obs_scene_t *scene = obs_scene_from_source(current_scene_source);
	if (!scene) {
		obs_source_release(current_scene_source);
		return;
	}

	if (selected == act_game) {
		std::string name = get_unique_source_name("Przechwytywanie gry");
		obs_data_t *settings = obs_data_create();
		obs_data_set_string(settings, "capture_mode", "any");
		obs_source_t *src = obs_source_create("game_capture", name.c_str(), settings, nullptr);
		obs_data_release(settings);
		if (src) {
			obs_sceneitem_t *item = obs_scene_add(scene, src);
			obs_sceneitem_set_order(item, OBS_ORDER_MOVE_BOTTOM);
			obs_source_release(src);
		}
	} else if (selected == act_win) {
		std::string name = get_unique_source_name("Przechwytywanie okna");
		obs_source_t *src = obs_source_create("window_capture", name.c_str(), nullptr, nullptr);
		if (src) {
			obs_scene_add(scene, src);
			obs_source_release(src);
		}
	} else if (selected == act_disp) {
		std::string name = get_unique_source_name("Przechwytywanie ekranu");
		obs_source_t *src = obs_source_create("monitor_capture", name.c_str(), nullptr, nullptr);
		if (src) {
			obs_scene_add(scene, src);
			obs_source_release(src);
		}
	} else if (selected == act_cam) {
		std::string name = get_unique_source_name("Kamera");
		obs_source_t *src = obs_source_create("dshow_input", name.c_str(), nullptr, nullptr);
		if (src) {
			obs_sceneitem_t *item = obs_scene_add(scene, src);
			// Position camera picture-in-picture in lower right by default
			obs_video_info ovi;
			if (obs_get_video_info(&ovi)) {
				struct vec2 scale = {0.3f, 0.3f};
				struct vec2 pos = {static_cast<float>(ovi.base_width) - 520.0f,
				                   static_cast<float>(ovi.base_height) - 340.0f};
				obs_sceneitem_set_scale(item, &scale);
				obs_sceneitem_set_pos(item, &pos);
			}
			obs_source_release(src);
		}
	} else if (selected == act_img) {
		QString file = QFileDialog::getOpenFileName(
			this,
			tr_text("PlayTape.Studio.SelectImage", "Wybierz plik graficzny (PNG/JPG)"),
			QString(),
			"Obrazy (*.png *.jpg *.jpeg *.bmp *.webp);;Wszystkie pliki (*.*)");

		if (!file.isEmpty()) {
			QFileInfo fi(file);
			std::string base = fi.baseName().isEmpty() ? "Logo" : fi.baseName().toStdString();
			std::string name = get_unique_source_name(base);

			obs_data_t *settings = obs_data_create();
			obs_data_set_string(settings, "file", file.toUtf8().constData());
			obs_source_t *src = obs_source_create("image_source", name.c_str(), settings, nullptr);
			obs_data_release(settings);
			if (src) {
				obs_scene_add(scene, src);
				obs_source_release(src);
			}
		}
	} else if (selected == act_text) {
		bool ok = false;
		QString text = QInputDialog::getText(
			this,
			tr_text("PlayTape.Studio.AddTextTitle", "Dodaj tekst"),
			tr_text("PlayTape.Studio.AddTextPrompt", "Wprowadź napis:"),
			QLineEdit::Normal,
			"PlayTape",
			&ok);

		if (ok && !text.isEmpty()) {
			std::string name = get_unique_source_name("Tekst");
			obs_data_t *settings = obs_data_create();
			obs_data_set_string(settings, "text", text.toUtf8().constData());
			obs_source_t *src = obs_source_create("text_gdiplus_v3", name.c_str(), settings, nullptr);
			if (!src) {
				src = obs_source_create("text_gdiplus_v2", name.c_str(), settings, nullptr);
			}
			if (!src) {
				src = obs_source_create("text_gdiplus", name.c_str(), settings, nullptr);
			}
			obs_data_release(settings);
			if (src) {
				obs_scene_add(scene, src);
				obs_source_release(src);
			}
		}
	} else if (selected == act_overlay) {
		obs_source_release(current_scene_source);
		add_quick_source("browser_source", tr_text("PlayTape.Studio.OverlayName", "Nakładka"));
		return;
	} else if (selected == act_color) {
		std::string name = get_unique_source_name(tr_text("PlayTape.Studio.ColorSourceName", "Źródło koloru").toStdString());
		obs_source_t *src = obs_source_create("color_source_v3", name.c_str(), nullptr, nullptr);
		if (src) {
			obs_scene_add(scene, src);
			obs_source_release(src);
		}
	}

	obs_source_release(current_scene_source);
	obs_frontend_save();
	emit source_list_changed();
}

void StudioView::remove_source(obs_sceneitem_t *item)
{
	if (item) {
		obs_source_t *src = obs_sceneitem_get_source(item);
		const QString name = src ? QString::fromUtf8(obs_source_get_name(src)) : tr_text("PlayTape.Studio.SourceFallback", "źródło");

		auto res = QMessageBox::question(
			this,
			tr_text("PlayTape.Studio.RemoveConfirmTitle", "Usunięcie źródła"),
			tr_text("PlayTape.Studio.RemoveConfirmMsg", "Czy na pewno chcesz usunąć źródło '%1' ze sceny?").arg(name),
			QMessageBox::Yes | QMessageBox::No,
			QMessageBox::No);

		if (res == QMessageBox::Yes) {
			obs_sceneitem_remove(item);
			obs_frontend_save();
			emit source_list_changed();
		}
	}
}

void StudioView::rename_source(obs_sceneitem_t *item)
{
	obs_source_t *src = item ? obs_sceneitem_get_source(item) : nullptr;
	if (src) {
		const char *name = obs_source_get_name(src);
		const std::string current_name = name ? name : "";
		bool ok = false;
		QString new_name = QInputDialog::getText(
			this,
			tr_text("PlayTape.Studio.RenameTitle", "Zmiana nazwy źródła"),
			tr_text("PlayTape.Studio.RenamePrompt", "Nowa nazwa źródła:"),
			QLineEdit::Normal,
			QString::fromUtf8(current_name.c_str()),
			&ok);

		if (ok && playtape::logic::source_rename_is_change(current_name, new_name.toStdString())) {
			const QString trimmed = new_name.trimmed();
			obs_source_set_name(src, trimmed.toUtf8().constData());
			obs_frontend_save();
			emit source_list_changed();
		}
	}
}

void StudioView::open_source_properties(obs_sceneitem_t *item)
{
	obs_source_t *src = item ? obs_sceneitem_get_source(item) : nullptr;
	if (src) {
		obs_frontend_open_source_properties(src);
	}
}

void StudioView::open_source_filters(obs_sceneitem_t *item)
{
	obs_source_t *src = item ? obs_sceneitem_get_source(item) : nullptr;
	if (src) {
		obs_frontend_open_source_filters(src);
	}
}

void StudioView::fit_source(obs_sceneitem_t *item)
{
	if (!item) {
		Logger::warning("PlayTapeWorkspace: FitToScreen called with no active scene item.");
		return;
	}

	obs_video_info ovi;
	if (obs_get_video_info(&ovi) && ovi.base_width > 0 && ovi.base_height > 0) {
		obs_source_t *src = obs_sceneitem_get_source(item);
		float sw = static_cast<float>(obs_source_get_width(src));
		float sh = static_cast<float>(obs_source_get_height(src));
		if (sw > 0.0f && sh > 0.0f) {
			float sx = static_cast<float>(ovi.base_width) / sw;
			float sy = static_cast<float>(ovi.base_height) / sh;
			float s = (sx < sy) ? sx : sy;
			struct vec2 scale = {s, s};
			struct vec2 pos = {(static_cast<float>(ovi.base_width) - sw * s) * 0.5f,
			                   (static_cast<float>(ovi.base_height) - sh * s) * 0.5f};
			obs_sceneitem_set_bounds_type(item, OBS_BOUNDS_NONE);
			obs_sceneitem_set_scale(item, &scale);
			obs_sceneitem_set_pos(item, &pos);
			obs_frontend_save();
			set_selected_source(item);

			// Synchronize with CaptureStateManager and GameProfile
			ServiceManager::instance().capture_manager().set_aspect_ratio_mode(core::AspectRatioMode::Fit);
			auto &pm = ServiceManager::instance().profile_manager();
			auto prof = pm.active_profile();
			prof.aspect_ratio_mode = core::AspectRatioMode::Fit;
			prof.manual_override = true;
			pm.save_or_update_profile(prof);

			emit aspect_mode_applied(0);

			Logger::info(QString("PlayTapeWorkspace: FitToScreen successfully applied: scale=(%1, %2), pos=(%3, %4) on canvas %5x%6")
			             .arg(s).arg(s).arg(pos.x).arg(pos.y).arg(ovi.base_width).arg(ovi.base_height).toStdString());
		}
	}
}

void StudioView::center_source(obs_sceneitem_t *item)
{
	if (!item) {
		Logger::warning("PlayTapeWorkspace: CenterToScreen called with no active scene item.");
		return;
	}

	obs_video_info ovi;
	if (obs_get_video_info(&ovi) && ovi.base_width > 0 && ovi.base_height > 0) {
		obs_source_t *src = obs_sceneitem_get_source(item);
		struct vec2 scale;
		obs_sceneitem_get_scale(item, &scale);
		float sw = static_cast<float>(obs_source_get_width(src)) * scale.x;
		float sh = static_cast<float>(obs_source_get_height(src)) * scale.y;
		struct vec2 pos = {(static_cast<float>(ovi.base_width) - sw) * 0.5f,
		                   (static_cast<float>(ovi.base_height) - sh) * 0.5f};
		obs_sceneitem_set_pos(item, &pos);
		obs_frontend_save();
		set_selected_source(item);

		// Synchronize Manual aspect ratio mode so tick() does not reposition it
		ServiceManager::instance().capture_manager().set_aspect_ratio_mode(core::AspectRatioMode::Manual);
		auto &pm = ServiceManager::instance().profile_manager();
		auto prof = pm.active_profile();
		prof.aspect_ratio_mode = core::AspectRatioMode::Manual;
		prof.manual_override = true;
		pm.save_or_update_profile(prof);

		emit aspect_mode_applied(3);

		Logger::info(QString("PlayTapeWorkspace: CenterToScreen successfully applied: pos=(%1, %2)").arg(pos.x).arg(pos.y).toStdString());
	}
}

void StudioView::stretch_source(obs_sceneitem_t *item)
{
	if (!item) {
		Logger::warning("PlayTapeWorkspace: StretchToScreen called with no active scene item.");
		return;
	}

	obs_video_info ovi;
	if (obs_get_video_info(&ovi) && ovi.base_width > 0 && ovi.base_height > 0) {
		obs_source_t *src = obs_sceneitem_get_source(item);
		float sw = static_cast<float>(obs_source_get_width(src));
		float sh = static_cast<float>(obs_source_get_height(src));
		if (sw > 0.0f && sh > 0.0f) {
			struct vec2 scale = {static_cast<float>(ovi.base_width) / sw,
			                     static_cast<float>(ovi.base_height) / sh};
			struct vec2 pos = {0.0f, 0.0f};
			obs_sceneitem_set_bounds_type(item, OBS_BOUNDS_NONE);
			obs_sceneitem_set_scale(item, &scale);
			obs_sceneitem_set_pos(item, &pos);
			obs_frontend_save();
			set_selected_source(item);

			// Synchronize with CaptureStateManager and GameProfile
			ServiceManager::instance().capture_manager().set_aspect_ratio_mode(core::AspectRatioMode::Stretch);
			auto &pm = ServiceManager::instance().profile_manager();
			auto prof = pm.active_profile();
			prof.aspect_ratio_mode = core::AspectRatioMode::Stretch;
			prof.manual_override = true;
			pm.save_or_update_profile(prof);

			emit aspect_mode_applied(2);

			Logger::info(QString("PlayTapeWorkspace: StretchToScreen successfully applied: scale=(%1, %2), pos=(0, 0)")
			             .arg(scale.x).arg(scale.y).toStdString());
		}
	}
}

void StudioView::reset_source(obs_sceneitem_t *item)
{
	if (!item) {
		Logger::warning("PlayTapeWorkspace: ResetTransform called with no active scene item.");
		return;
	}

	struct vec2 scale = {1.0f, 1.0f};
	struct vec2 pos = {0.0f, 0.0f};
	obs_sceneitem_set_bounds_type(item, OBS_BOUNDS_NONE);
	obs_sceneitem_set_scale(item, &scale);
	obs_sceneitem_set_pos(item, &pos);
	obs_frontend_save();
	set_selected_source(item);

	// In ResetTransform, switch to Manual so automated ticks do not overwrite
	ServiceManager::instance().capture_manager().set_aspect_ratio_mode(core::AspectRatioMode::Manual);
	auto &pm = ServiceManager::instance().profile_manager();
	auto prof = pm.active_profile();
	prof.aspect_ratio_mode = core::AspectRatioMode::Manual;
	prof.manual_override = true;
	pm.save_or_update_profile(prof);

	emit aspect_mode_applied(3);

	Logger::info("PlayTapeWorkspace: ResetTransform successfully applied: scale=(1, 1), pos=(0, 0)");
}

} // namespace playtape::frontend
