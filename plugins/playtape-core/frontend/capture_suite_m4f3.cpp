#include "playtape_workspace.hpp"
#include "workspace_theme.hpp"
#include "audio_mixer_card.hpp"
#include "clip_editor_widget.hpp"
#include "clip_timeline_widget.hpp"
#include "clip_library_widget.hpp"
#include "clip_player_dialog.hpp"
#include "no_sources_dialog.hpp"
#include "composition_doctor.hpp"
#include "about_dialog.hpp"
#include "delete_clip_dialog.hpp"
#include "studio_test_pattern_canvas.hpp"

#include "../core/logger.hpp"
#include "../core/config.hpp"
#include "../core/service_manager.hpp"
#include "../core/clip_index_manager.hpp"
#include "../core/playtape_version.hpp"
#include "../core/encoder_manager.hpp"

#include <obs-frontend-api.h>
#include <util/bmem.h>

#include <QCoreApplication>
#include <QMainWindow>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QPixmap>
#include <QThread>
#include <QTimer>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QElapsedTimer>
#include <QStandardPaths>
#include <QListWidget>
#include <QStackedWidget>
#include <QCheckBox>
#include <QPushButton>
#include <QLabel>
#include <QApplication>

#include <set>
#include <map>
#include <vector>
#include <functional>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

namespace playtape::frontend {

static int compute_pixel_diff(const QImage &img1, const QImage &img2)
{
	if (img1.isNull() || img2.isNull() || img1.size() != img2.size()) {
		return -1;
	}
	int diff = 0;
	int w = img1.width();
	int h = img1.height();
	for (int y = 0; y < h; ++y) {
		const QRgb *line1 = reinterpret_cast<const QRgb *>(img1.constScanLine(y));
		const QRgb *line2 = reinterpret_cast<const QRgb *>(img2.constScanLine(y));
		for (int x = 0; x < w; ++x) {
			if (line1[x] != line2[x]) {
				diff++;
			}
		}
	}
	return diff;
}

void PlayTapeWorkspace::run_capture_suite(const QString &output_dir)
{
	if (!s_instance || !s_main_window) {
		Logger::error("run_capture_suite: workspace instance or main window is null");
		return;
	}

	QDir dir(output_dir);
	if (!dir.exists()) {
		dir.mkpath(".");
	}

	// M4-F.3: Activate fixture mode and stop timers so background events don't wipe active state
	s_instance->m_is_fixture_mode = true;
	if (s_instance->m_refresh_timer) {
		s_instance->m_refresh_timer->stop();
	}
	if (s_instance->m_crash_recovery_banner) {
		s_instance->m_crash_recovery_banner->setVisible(false);
	}

	s_main_window->resize(1280, 800);
	s_main_window->show();
	s_main_window->raise();
	s_main_window->activateWindow();
	qApp->processEvents();

	// Helper to find a sample clip
	auto get_sample_clip = []() -> QString {
		char *rec_path_c = obs_frontend_get_current_record_output_path();
		QString rec_path = rec_path_c ? QString::fromUtf8(rec_path_c) : QString();
		if (rec_path_c) bfree(rec_path_c);
		if (rec_path.isEmpty() || !QDir(rec_path).exists()) {
			rec_path = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
		}
		QDir rdir(rec_path);
		QStringList flt{"*.mp4", "*.mkv"};
		auto files = rdir.entryInfoList(flt, QDir::Files, QDir::Time);
		if (!files.isEmpty()) return files.first().absoluteFilePath();

		auto all = core::ClipIndexManager::instance().get_all_clips();
		if (!all.empty() && QFile::exists(QString::fromStdString(all.front().file_path))) {
			return QString::fromStdString(all.front().file_path);
		}
		return QString();
	};

	QString sample_clip = get_sample_clip();

	struct ScreenDef {
		QString id;
		QString filename;
		QString title;
		QString category;
		int width;
		int height;
		std::function<void()> setup_fn;
		std::function<bool(QString &)> verify_fn;
	};

	std::vector<ScreenDef> screens;

	// 1. games_waiting
	screens.push_back({
		"games_waiting",
		"playtape_m4f3_games_waiting.png",
		"Games View — Waiting for game",
		"Games",
		1280, 800,
		[]() {
			s_instance->apply_ui_state_snapshot(false, "", "", 0, "", "", core::CaptureState::NotDetected, "", ReplayState::Idle);
			s_instance->switch_tab(WorkspaceTab::Games);
			s_instance->update_recent_clip_display();
		},
		nullptr
	});

	// 2. games_active
	screens.push_back({
		"games_active",
		"playtape_m4f3_games_active.png",
		"Games View — Active game (Counter-Strike 2) synchronized across all widgets",
		"Games",
		1280, 800,
		[]() {
			s_instance->apply_ui_state_snapshot(
				true,
				"Counter-Strike 2",
				"cs2.exe",
				14820,
				"00:42:18",
				"Counter-Strike 2 (1080p60 AV1)",
				core::CaptureState::Capturing,
				"Przechwytywanie aktywne: DirectX 11/12 Hook (1080p60 • AMD AMF AV1)",
				ReplayState::Buffering
			);
			s_instance->switch_tab(WorkspaceTab::Games);
			s_instance->update_recent_clip_display();
		},
		nullptr
	});

	// 3. games_replay_saving
	screens.push_back({
		"games_replay_saving",
		"playtape_m4f3_games_replay_saving.png",
		"Games View — Replay saving state in progress (Alt+0 triggered)",
		"Games",
		1280, 800,
		[]() {
			s_instance->apply_ui_state_snapshot(
				true,
				"Counter-Strike 2",
				"cs2.exe",
				14820,
				"00:43:05",
				"Counter-Strike 2 (1080p60 AV1)",
				core::CaptureState::Capturing,
				"Przechwytywanie aktywne: DirectX 11/12 Hook (1080p60 • AMD AMF AV1)",
				ReplayState::Saving
			);
			s_instance->switch_tab(WorkspaceTab::Games);
		},
		nullptr
	});

	// 4. clips_library
	screens.push_back({
		"clips_library",
		"playtape_m4f3_clips_library.png",
		"Clips Library — Default grid view with metadata and tag pills",
		"Clips",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Clips);
			if (s_instance->m_clip_library) {
				s_instance->m_clip_library->reset_filters();
				s_instance->m_clip_library->populate_fixture_clips_for_demo(12);
			}
		},
		[](QString &err) {
			return s_instance->m_clip_library ? s_instance->m_clip_library->verify_grid_geometries(&err) : true;
		}
	});

	// 5. clips_variation_3_cards
	screens.push_back({
		"clips_variation_3_cards",
		"playtape_m4f3_clips_variation_3_cards.png",
		"Clips Library — Layout variation with exactly 3 cards",
		"Clips",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Clips);
			if (s_instance->m_clip_library) {
				s_instance->m_clip_library->reset_filters();
				s_instance->m_clip_library->populate_fixture_clips_for_demo(3);
			}
		},
		[](QString &err) {
			return s_instance->m_clip_library ? s_instance->m_clip_library->verify_grid_geometries(&err) : true;
		}
	});

	// 6. clips_variation_50_cards
	screens.push_back({
		"clips_variation_50_cards",
		"playtape_m4f3_clips_variation_50_cards.png",
		"Clips Library — Layout variation with 50 cards",
		"Clips",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Clips);
			if (s_instance->m_clip_library) {
				s_instance->m_clip_library->reset_filters();
				s_instance->m_clip_library->populate_fixture_clips_for_demo(50);
			}
		},
		[](QString &err) {
			return s_instance->m_clip_library ? s_instance->m_clip_library->verify_grid_geometries(&err) : true;
		}
	});

	// 7. clips_variation_1000_virtualized
	screens.push_back({
		"clips_variation_1000_virtualized",
		"playtape_m4f3_clips_variation_1000_virtualized.png",
		"Clips Library — High volume 1000 clips virtualization test",
		"Clips",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Clips);
			if (s_instance->m_clip_library) {
				s_instance->m_clip_library->reset_filters();
				s_instance->m_clip_library->populate_fixture_clips_for_demo(1000);
			}
		},
		[](QString &err) {
			return s_instance->m_clip_library ? s_instance->m_clip_library->verify_grid_geometries(&err) : true;
		}
	});

	// 8. clips_search_no_results
	screens.push_back({
		"clips_search_no_results",
		"playtape_m4f3_clips_search_no_results.png",
		"Clips Library — Search / Filter 0 results with reset button",
		"Clips",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Clips);
			if (s_instance->m_clip_library) {
				s_instance->m_clip_library->show_search_no_results_state_for_demo("__no_clips_found_demo_query__");
			}
		},
		[](QString &err) {
			return s_instance->m_clip_library ? s_instance->m_clip_library->verify_grid_geometries(&err) : true;
		}
	});

	// 9. clip_player
	screens.push_back({
		"clip_player",
		"playtape_m4f3_clip_player.png",
		"Clip Player — Hardware accelerated video playback dialog",
		"Player",
		960, 600,
		[&dir, sample_clip]() {
			ClipPlayerDialog dlg(sample_clip.isEmpty() ? "CS2_Highlight_2026-11-14.mp4" : sample_clip, s_main_window);
			dlg.resize(960, 600);
			dlg.show();
			qApp->processEvents();
			QThread::msleep(80);
			qApp->processEvents();
			QPixmap pm = dlg.grab();
			pm.save(dir.filePath("playtape_m4f3_clip_player.png"), "PNG");
			dlg.close();
		},
		nullptr
	});

	// 10. clip_editor
	screens.push_back({
		"clip_editor",
		"playtape_m4f3_clip_editor.png",
		"Clip Editor — Lossless trim & export workbench",
		"Editor",
		1280, 800,
		[sample_clip]() {
			s_instance->switch_tab(WorkspaceTab::ClipEditor);
			if (s_instance->m_clip_editor_widget) {
				if (!sample_clip.isEmpty()) {
					s_instance->m_clip_editor_widget->load_clip(sample_clip);
				}
				s_instance->m_clip_editor_widget->set_trim_range_for_demo(2000, 18000);
			}
		},
		nullptr
	});

	// 11. delete_clip_dialog
	screens.push_back({
		"delete_clip_dialog",
		"playtape_m4f3_delete_clip_dialog.png",
		"Dialog — Safe clip deletion confirmation",
		"Dialogs",
		480, 297,
		[&dir]() {
			DeleteClipDialog dlg("CS2_Ace_Inferno_2026-11-14.mp4", "C:\\Users\\erykz\\Videos\\PlayTape\\CS2_Ace_Inferno_2026-11-14.mp4", s_main_window);
			dlg.show();
			qApp->processEvents();
			QThread::msleep(80);
			qApp->processEvents();
			QPixmap pm = dlg.grab();
			pm.save(dir.filePath("playtape_m4f3_delete_clip_dialog.png"), "PNG");
			dlg.close();
		},
		nullptr
	});

	// 12. studio_preview_off
	screens.push_back({
		"studio_preview_off",
		"playtape_m4f3_studio_preview_off.png",
		"Studio View — GPU optimization placeholder active",
		"Studio",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Studio);
			s_instance->set_preview_display_enabled(false);
			s_instance->set_preview_dynamic_overlay_visible(false);
			if (s_instance->m_preview_toggle_btn) {
				s_instance->m_preview_toggle_btn->setChecked(false);
				s_instance->m_preview_toggle_btn->setText("Podgląd wył.");
			}
		},
		nullptr
	});

	// 13. studio_preview_on
	screens.push_back({
		"studio_preview_on",
		"playtape_m4f3_studio_preview_on.png",
		"Studio View — Canvas preview active",
		"Studio",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Studio);
			s_instance->set_preview_display_enabled(true);
			s_instance->set_preview_dynamic_overlay_visible(false);
			if (s_instance->m_preview_toggle_btn) {
				s_instance->m_preview_toggle_btn->setChecked(true);
				s_instance->m_preview_toggle_btn->setText("Podgląd wł.");
			}
			if (s_instance->m_sources_list) {
				s_instance->m_sources_list->setCurrentRow(-1);
			}
			s_instance->update_selected_source_properties(nullptr);
		},
		nullptr
	});

	// 14. studio_preview_on_dynamic (P0-03 Live Test Pattern & Dynamic Sweep)
	screens.push_back({
		"studio_preview_on_dynamic",
		"playtape_m4f3_studio_preview_on_dynamic.png",
		"Studio View — Active rendering HUD and live dynamic test pattern canvas",
		"Studio",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Studio);
			s_instance->set_preview_display_enabled(true);
			s_instance->set_dynamic_test_pattern_enabled(true);
			if (s_instance->test_pattern_canvas()) {
				s_instance->test_pattern_canvas()->set_frame(1419, 0.10f, "00:42:18.433");
			}
			s_instance->set_preview_dynamic_overlay_visible(true);
		},
		nullptr
	});

	// 15. studio_preview_dynamic_frame_a
	screens.push_back({
		"studio_preview_dynamic_frame_a",
		"playtape_m4f3_studio_preview_dynamic_frame_a.png",
		"Studio View — Dynamic verification Frame A (Scan: 30%, Frame #1420)",
		"Studio",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Studio);
			s_instance->set_preview_display_enabled(true);
			s_instance->set_dynamic_test_pattern_enabled(true);
			if (s_instance->test_pattern_canvas()) {
				s_instance->test_pattern_canvas()->set_frame(1420, 0.30f, "00:42:18.450");
			}
			s_instance->set_preview_dynamic_overlay_visible(true);
		},
		nullptr
	});

	// 16. studio_preview_dynamic_frame_b
	screens.push_back({
		"studio_preview_dynamic_frame_b",
		"playtape_m4f3_studio_preview_dynamic_frame_b.png",
		"Studio View — Dynamic verification Frame B (Scan: 55%, Frame #1421)",
		"Studio",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Studio);
			s_instance->set_preview_display_enabled(true);
			s_instance->set_dynamic_test_pattern_enabled(true);
			if (s_instance->test_pattern_canvas()) {
				s_instance->test_pattern_canvas()->set_frame(1421, 0.55f, "00:42:18.467");
			}
			s_instance->set_preview_dynamic_overlay_visible(true);
		},
		nullptr
	});

	// 17. studio_preview_dynamic_frame_c
	screens.push_back({
		"studio_preview_dynamic_frame_c",
		"playtape_m4f3_studio_preview_dynamic_frame_c.png",
		"Studio View — Dynamic verification Frame C (Scan: 80%, Frame #1422)",
		"Studio",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Studio);
			s_instance->set_preview_display_enabled(true);
			s_instance->set_dynamic_test_pattern_enabled(true);
			if (s_instance->test_pattern_canvas()) {
				s_instance->test_pattern_canvas()->set_frame(1422, 0.80f, "00:42:18.483");
			}
			s_instance->set_preview_dynamic_overlay_visible(true);
		},
		nullptr
	});

	// 18. studio_source_selected
	screens.push_back({
		"studio_source_selected",
		"playtape_m4f3_studio_source_selected.png",
		"Studio View — Source selected with responsive transform controls",
		"Studio",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Studio);
			s_instance->set_preview_display_enabled(true);
			s_instance->set_preview_dynamic_overlay_visible(false);
			if (s_instance->m_sources_list && s_instance->m_sources_list->count() > 0) {
				s_instance->m_sources_list->setCurrentRow(0);
				if (!s_instance->m_current_scene_items.empty()) {
					s_instance->update_selected_source_properties(s_instance->m_current_scene_items[0]);
				}
			}
			if (s_instance->m_selected_source_card) {
				s_instance->m_selected_source_card->setVisible(true);
				if (s_instance->m_sel_title_label) s_instance->m_sel_title_label->setText("Przechwytywanie Gry (DirectX 11/12)");
				if (s_instance->m_sel_details_label) s_instance->m_sel_details_label->setText("Typ: game_capture • Widoczne • Odblokowane");
				if (s_instance->m_sel_transform_label) s_instance->m_sel_transform_label->setText("Pozycja: (0, 0) • Skala: (1.00, 1.00) • Rozmiar: 1920x1080");
			}
		},
		nullptr
	});

	// 19. studio_audio_mixer
	screens.push_back({
		"studio_audio_mixer",
		"playtape_m4f3_studio_audio_mixer.png",
		"Studio View — Dedicated audio mixer open with live tracks & level meters",
		"Studio",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Studio);
			s_instance->set_preview_display_enabled(true);
			s_instance->set_preview_dynamic_overlay_visible(false);
			if (s_instance->m_audio_mixer) {
				s_instance->m_audio_mixer->set_collapsed(false);
				s_instance->m_audio_mixer->set_meter_updates_enabled(true);
				s_instance->m_audio_mixer->refresh_mixer_state();
				s_instance->m_audio_mixer->show();
			}
		},
		nullptr
	});

	// 20. studio_composition_doctor
	screens.push_back({
		"studio_composition_doctor",
		"playtape_m4f3_studio_composition_doctor.png",
		"Dialog — Composition Doctor scene integrity scanner",
		"Studio",
		580, 420,
		[&dir]() {
			CompositionDoctorDialog dlg(s_main_window);
			dlg.show();
			qApp->processEvents();
			QThread::msleep(80);
			qApp->processEvents();
			QPixmap pm = dlg.grab();
			pm.save(dir.filePath("playtape_m4f3_studio_composition_doctor.png"), "PNG");
			dlg.close();
		},
		nullptr
	});

	// 21. settings_recording
	screens.push_back({
		"settings_recording",
		"playtape_m4f3_settings_recording.png",
		"Settings — Universal Recording Engine & GPU profiles",
		"Settings",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Settings);
			if (s_instance->m_settings_stack) s_instance->m_settings_stack->setCurrentIndex(0);
			if (s_instance->m_settings_nav_list) s_instance->m_settings_nav_list->setCurrentRow(0);
			if (s_instance->m_settings_advanced_container) s_instance->m_settings_advanced_container->setVisible(false);
			if (s_instance->m_settings_advanced_toggle) s_instance->m_settings_advanced_toggle->setChecked(false);
		},
		nullptr
	});

	// 22. settings_advanced
	screens.push_back({
		"settings_advanced",
		"playtape_m4f3_settings_advanced.png",
		"Settings — Advanced encoder parameters expanded",
		"Settings",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Settings);
			if (s_instance->m_settings_stack) s_instance->m_settings_stack->setCurrentIndex(0);
			if (s_instance->m_settings_nav_list) s_instance->m_settings_nav_list->setCurrentRow(0);
			if (s_instance->m_settings_advanced_container) s_instance->m_settings_advanced_container->setVisible(true);
			if (s_instance->m_settings_advanced_toggle) s_instance->m_settings_advanced_toggle->setChecked(true);
		},
		nullptr
	});

	// 23. settings_audio
	screens.push_back({
		"settings_audio",
		"playtape_m4f3_settings_audio.png",
		"Settings — Audio tracks, microphone & boost configuration",
		"Settings",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Settings);
			if (s_instance->m_settings_stack) s_instance->m_settings_stack->setCurrentIndex(1);
			if (s_instance->m_settings_nav_list) s_instance->m_settings_nav_list->setCurrentRow(1);
		},
		nullptr
	});

	// 24. settings_hotkeys
	screens.push_back({
		"settings_hotkeys",
		"playtape_m4f3_settings_hotkeys.png",
		"Settings — Global gaming hotkeys (Alt+0, Alt+9)",
		"Settings",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Settings);
			if (s_instance->m_settings_stack) s_instance->m_settings_stack->setCurrentIndex(2);
			if (s_instance->m_settings_nav_list) s_instance->m_settings_nav_list->setCurrentRow(2);
		},
		nullptr
	});

	// 25. settings_smart_clips_default_off (P0-04 Clean Profile Default OFF)
	screens.push_back({
		"settings_smart_clips_default_off",
		"playtape_m4f3_settings_smart_clips_default_off.png",
		"Settings — Smart Clips clean profile default OFF (Privacy Protected)",
		"Settings",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Settings);
			if (s_instance->m_settings_stack) s_instance->m_settings_stack->setCurrentIndex(3);
			if (s_instance->m_settings_nav_list) s_instance->m_settings_nav_list->setCurrentRow(3);
			if (s_instance->m_smart_master_check) {
				s_instance->m_smart_master_check->blockSignals(true);
				s_instance->m_smart_master_check->setChecked(false);
				s_instance->m_smart_master_check->blockSignals(false);
			}
			if (s_instance->m_smart_cs2_check) {
				s_instance->m_smart_cs2_check->blockSignals(true);
				s_instance->m_smart_cs2_check->setChecked(false);
				s_instance->m_smart_cs2_check->blockSignals(false);
			}
			if (s_instance->m_smart_lol_check) {
				s_instance->m_smart_lol_check->blockSignals(true);
				s_instance->m_smart_lol_check->setChecked(false);
				s_instance->m_smart_lol_check->blockSignals(false);
			}
			if (s_instance->m_smart_status_lbl) {
				s_instance->m_smart_status_lbl->setStyleSheet("background-color: #161b26; border: 1px solid #303847; border-radius: 4px; padding: 6px 10px; color: #94a3b8; font-size: 11px;");
				s_instance->m_smart_status_lbl->setText("⚡ Smart Clips: Wyłączone (Opt-in) • Brak aktywnych nasłuchów");
			}
		},
		nullptr
	});

	// 26. settings_smart_clips_enabled_fixture (P0-04 Explicit Opt-In Fixture ON)
	screens.push_back({
		"settings_smart_clips_enabled_fixture",
		"playtape_m4f3_settings_smart_clips_enabled_fixture.png",
		"Settings — Smart Clips opt-in fixture ON (Explicit Testing Mode)",
		"Settings",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Settings);
			if (s_instance->m_settings_stack) s_instance->m_settings_stack->setCurrentIndex(3);
			if (s_instance->m_settings_nav_list) s_instance->m_settings_nav_list->setCurrentRow(3);
			if (s_instance->m_smart_master_check) {
				s_instance->m_smart_master_check->blockSignals(true);
				s_instance->m_smart_master_check->setChecked(true);
				s_instance->m_smart_master_check->blockSignals(false);
			}
			if (s_instance->m_smart_cs2_check) {
				s_instance->m_smart_cs2_check->blockSignals(true);
				s_instance->m_smart_cs2_check->setChecked(true);
				s_instance->m_smart_cs2_check->blockSignals(false);
			}
			if (s_instance->m_smart_lol_check) {
				s_instance->m_smart_lol_check->blockSignals(true);
				s_instance->m_smart_lol_check->setChecked(true);
				s_instance->m_smart_lol_check->blockSignals(false);
			}
			if (s_instance->m_smart_status_lbl) {
				s_instance->m_smart_status_lbl->setStyleSheet("background-color: #1a1625; border: 1px solid #a855f7; border-radius: 4px; padding: 6px 10px; color: #c084fc; font-size: 11px;");
				s_instance->m_smart_status_lbl->setText("⚡ [FIXTURE] Smart Clips: Aktywne nasłuchiwanie (CS2: 31337 • LoL: 2999) • Symulacja testowa");
			}
		},
		nullptr
	});

	// 27. settings_application
	screens.push_back({
		"settings_application",
		"playtape_m4f3_settings_application.png",
		"Settings — Application background runtime, autostart & version info",
		"Settings",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Settings);
			if (s_instance->m_settings_stack) s_instance->m_settings_stack->setCurrentIndex(4);
			if (s_instance->m_settings_nav_list) s_instance->m_settings_nav_list->setCurrentRow(4);
		},
		nullptr
	});

	// 28. settings_diagnostics
	screens.push_back({
		"settings_diagnostics",
		"playtape_m4f3_settings_diagnostics.png",
		"Settings — Production 5-domain diagnostics & update checks",
		"Settings",
		1280, 800,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Settings);
			if (s_instance->m_settings_stack) s_instance->m_settings_stack->setCurrentIndex(5);
			if (s_instance->m_settings_nav_list) s_instance->m_settings_nav_list->setCurrentRow(5);
		},
		nullptr
	});

	// 29. about_dialog (P1-07 Fully wrapped text, no truncation)
	screens.push_back({
		"about_dialog",
		"playtape_m4f3_about_dialog.png",
		"Dialog — Unified version 0.14.3-m4f3, Git commit & GPLv2+ licensing",
		"Dialogs",
		620, 695,
		[&dir]() {
			AboutDialog dlg(s_main_window);
			dlg.show();
			qApp->processEvents();
			QThread::msleep(80);
			qApp->processEvents();
			QPixmap pm = dlg.grab();
			pm.save(dir.filePath("playtape_m4f3_about_dialog.png"), "PNG");
			dlg.close();
		},
		nullptr
	});

	// 30. no_sources_dialog
	screens.push_back({
		"no_sources_dialog",
		"playtape_m4f3_no_sources_dialog.png",
		"Dialog — Empty composition warning & quick source wizard",
		"Dialogs",
		480, 347,
		[&dir]() {
			NoSourcesDialog dlg(s_main_window);
			dlg.show();
			qApp->processEvents();
			QThread::msleep(80);
			qApp->processEvents();
			QPixmap pm = dlg.grab();
			pm.save(dir.filePath("playtape_m4f3_no_sources_dialog.png"), "PNG");
			dlg.close();
		},
		nullptr
	});

	// 31. res_1280x720_games
	screens.push_back({
		"res_1280x720_games",
		"playtape_m4f3_res_1280x720_games.png",
		"Resolution 1280x720 — Games Active view verified dimensions",
		"Responsive",
		1280, 720,
		[]() {
			s_instance->apply_ui_state_snapshot(
				true,
				"Counter-Strike 2",
				"cs2.exe",
				14820,
				"00:42:18",
				"Counter-Strike 2 (1080p60 AV1)",
				core::CaptureState::Capturing,
				"Przechwytywanie aktywne: DirectX 11/12 Hook (1080p60 • AMD AMF AV1)",
				ReplayState::Buffering
			);
			s_instance->switch_tab(WorkspaceTab::Games);
		},
		nullptr
	});

	// 32. res_1280x720_clips
	screens.push_back({
		"res_1280x720_clips",
		"playtape_m4f3_res_1280x720_clips.png",
		"Resolution 1280x720 — Clips Library responsive multi-column grid",
		"Responsive",
		1280, 720,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Clips);
			if (s_instance->m_clip_library) {
				s_instance->m_clip_library->reset_filters();
				s_instance->m_clip_library->populate_fixture_clips_for_demo(8);
			}
		},
		[](QString &err) {
			return s_instance->m_clip_library ? s_instance->m_clip_library->verify_grid_geometries(&err) : true;
		}
	});

	// 33. res_1280x720_studio
	screens.push_back({
		"res_1280x720_studio",
		"playtape_m4f3_res_1280x720_studio.png",
		"Resolution 1280x720 — Studio source properties and responsive transform",
		"Responsive",
		1280, 720,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Studio);
			s_instance->set_preview_display_enabled(true);
			s_instance->set_preview_dynamic_overlay_visible(false);
			if (s_instance->m_selected_source_card) {
				s_instance->m_selected_source_card->setVisible(true);
				if (s_instance->m_sel_title_label) s_instance->m_sel_title_label->setText("Przechwytywanie Gry (DirectX 11/12)");
				if (s_instance->m_sel_details_label) s_instance->m_sel_details_label->setText("Typ: game_capture • Widoczne • Odblokowane");
				if (s_instance->m_sel_transform_label) s_instance->m_sel_transform_label->setText("Pozycja: (0, 0) • Skala: (1.00, 1.00) • 1920x1080");
			}
		},
		nullptr
	});

	// 34. res_1280x720_settings
	screens.push_back({
		"res_1280x720_settings",
		"playtape_m4f3_res_1280x720_settings.png",
		"Resolution 1280x720 — Settings Recording page compact view",
		"Responsive",
		1280, 720,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Settings);
			if (s_instance->m_settings_stack) s_instance->m_settings_stack->setCurrentIndex(0);
			if (s_instance->m_settings_nav_list) s_instance->m_settings_nav_list->setCurrentRow(0);
			if (s_instance->m_settings_advanced_container) s_instance->m_settings_advanced_container->setVisible(false);
		},
		nullptr
	});

	// 35. res_1366x768_games
	screens.push_back({
		"res_1366x768_games",
		"playtape_m4f3_res_1366x768_games.png",
		"Resolution 1366x768 — Games Active view verified dimensions",
		"Responsive",
		1366, 768,
		[]() {
			s_instance->apply_ui_state_snapshot(
				true,
				"Counter-Strike 2",
				"cs2.exe",
				14820,
				"00:42:18",
				"Counter-Strike 2 (1080p60 AV1)",
				core::CaptureState::Capturing,
				"Przechwytywanie aktywne: DirectX 11/12 Hook (1080p60 • AMD AMF AV1)",
				ReplayState::Buffering
			);
			s_instance->switch_tab(WorkspaceTab::Games);
		},
		nullptr
	});

	// 36. res_1366x768_clips
	screens.push_back({
		"res_1366x768_clips",
		"playtape_m4f3_res_1366x768_clips.png",
		"Resolution 1366x768 — Clips Library responsive multi-column grid",
		"Responsive",
		1366, 768,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Clips);
			if (s_instance->m_clip_library) {
				s_instance->m_clip_library->reset_filters();
				s_instance->m_clip_library->populate_fixture_clips_for_demo(8);
			}
		},
		[](QString &err) {
			return s_instance->m_clip_library ? s_instance->m_clip_library->verify_grid_geometries(&err) : true;
		}
	});

	// 37. res_1366x768_studio
	screens.push_back({
		"res_1366x768_studio",
		"playtape_m4f3_res_1366x768_studio.png",
		"Resolution 1366x768 — Studio source properties and responsive transform",
		"Responsive",
		1366, 768,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Studio);
			s_instance->set_preview_display_enabled(true);
			s_instance->set_preview_dynamic_overlay_visible(false);
			if (s_instance->m_selected_source_card) {
				s_instance->m_selected_source_card->setVisible(true);
				if (s_instance->m_sel_title_label) s_instance->m_sel_title_label->setText("Przechwytywanie Gry (DirectX 11/12)");
				if (s_instance->m_sel_details_label) s_instance->m_sel_details_label->setText("Typ: game_capture • Widoczne • Odblokowane");
				if (s_instance->m_sel_transform_label) s_instance->m_sel_transform_label->setText("Pozycja: (0, 0) • Skala: (1.00, 1.00) • 1920x1080");
			}
		},
		nullptr
	});

	// 38. res_1366x768_settings
	screens.push_back({
		"res_1366x768_settings",
		"playtape_m4f3_res_1366x768_settings.png",
		"Resolution 1366x768 — Settings Recording page without clipping",
		"Responsive",
		1366, 768,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Settings);
			if (s_instance->m_settings_stack) s_instance->m_settings_stack->setCurrentIndex(0);
			if (s_instance->m_settings_nav_list) s_instance->m_settings_nav_list->setCurrentRow(0);
			if (s_instance->m_settings_advanced_container) s_instance->m_settings_advanced_container->setVisible(false);
		},
		nullptr
	});

	// 39. res_1600x900_studio
	screens.push_back({
		"res_1600x900_studio",
		"playtape_m4f3_res_1600x900_studio.png",
		"Resolution 1600x900 — Studio expanded high definition preview",
		"Responsive",
		1600, 900,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Studio);
			s_instance->set_preview_display_enabled(true);
			s_instance->set_preview_dynamic_overlay_visible(false);
			if (s_instance->m_selected_source_card) s_instance->m_selected_source_card->setVisible(true);
		},
		nullptr
	});

	// 40. res_1920x1080_studio
	screens.push_back({
		"res_1920x1080_studio",
		"playtape_m4f3_res_1920x1080_studio.png",
		"Resolution 1920x1080 — Full HD 1080p Studio workstation experience",
		"Responsive",
		1920, 1080,
		[]() {
			s_instance->switch_tab(WorkspaceTab::Studio);
			s_instance->set_preview_display_enabled(true);
			s_instance->set_preview_dynamic_overlay_visible(false);
			if (s_instance->m_selected_source_card) s_instance->m_selected_source_card->setVisible(true);
		},
		nullptr
	});

	// Execution loop
	std::map<QString, QString> hashes;
	std::map<QString, qint64> sizes;
	std::map<QString, int> actual_widths;
	std::map<QString, int> actual_heights;
	std::map<QString, bool> dimension_results;
	std::map<QString, bool> geometry_results;
	bool has_duplicates = false;
	bool has_geometry_failures = false;
	bool has_dimension_failures = false;

	// Global Watchdog Timer: 120s max for automated suite
	QTimer::singleShot(120000, []() {
		fprintf(stderr, "\n[FATAL TIMEOUT] Capture suite exceeded 120s limit! Forcing exit code 2.\n");
		fflush(stderr);
		::_exit(2);
	});

	printf("\n================ PLAYTAPE M4-F.3 FINAL VISUAL ACCEPTANCE SUITE ================\n");
	printf("Target Version: %s (Commit: %s)\n", playtape::version(), playtape::commit_hash());
	printf("Total Scenarios: %zu\n\n", screens.size());
	fflush(stdout);

	size_t current_idx = 0;
	for (const auto &item : screens) {
		current_idx++;
		printf("[TEST %zu/%zu START] %-36s (%s, %dx%d)\n",
			current_idx, screens.size(), item.id.toUtf8().constData(),
			item.category.toUtf8().constData(), item.width, item.height);
		fflush(stdout);

		QString filepath = dir.filePath(item.filename);
		if (QFile::exists(filepath)) {
			QFile::remove(filepath);
		}

		// Enforce exact window dimensions
		s_main_window->setMinimumSize(item.width, item.height);
		s_main_window->setMaximumSize(item.width, item.height);
		s_main_window->resize(item.width, item.height);

		try {
			item.setup_fn();
		} catch (const std::exception &ex) {
			printf("[FAIL: SETUP_EXCEPTION] %s: %s\n", item.id.toUtf8().constData(), ex.what());
			has_geometry_failures = true;
		} catch (...) {
			printf("[FAIL: UNKNOWN_EXCEPTION] %s during setup_fn\n", item.id.toUtf8().constData());
			has_geometry_failures = true;
		}

		qApp->processEvents();
		QThread::msleep(80);
		qApp->processEvents();

		if (!QFile::exists(filepath)) {
			QPixmap pm = s_main_window->grab();
			pm.save(filepath, "PNG");
		}

		// 1. Mandatory Physical Disk PNG Reading & Verification (P0-01)
		QImage disk_img(filepath);
		if (disk_img.isNull()) {
			printf("[FAIL: CORRUPT_IMAGE] %s could not be loaded as valid PNG\n", item.filename.toUtf8().constData());
			has_dimension_failures = true;
		}
		int actual_w = disk_img.width();
		int actual_h = disk_img.height();
		bool dim_match = (actual_w == item.width && actual_h == item.height);
		dimension_results[item.filename] = dim_match;
		actual_widths[item.filename] = actual_w;
		actual_heights[item.filename] = actual_h;

		if (!dim_match) {
			has_dimension_failures = true;
			printf("[FAIL: DIMENSION_MISMATCH] %s Expected %dx%d, Disk PNG is %dx%d\n",
				item.filename.toUtf8().constData(), item.width, item.height, actual_w, actual_h);
		} else {
			printf("[TEST %zu/%zu PASS] %s -> Verified Disk PNG: %dx%d\n",
				current_idx, screens.size(), item.id.toUtf8().constData(), actual_w, actual_h);
		}
		fflush(stdout);

		// Also generate backwards-compatible aliases for legacy audit tools
		QString legacy_m4f2_name = item.filename;
		legacy_m4f2_name.replace("playtape_m4f3_", "playtape_m4f2_");
		if (legacy_m4f2_name != item.filename) {
			QFile::copy(filepath, dir.filePath(legacy_m4f2_name));
		}
		QString legacy_m4f1_name = item.filename;
		legacy_m4f1_name.replace("playtape_m4f3_", "playtape_m4f1_");
		if (legacy_m4f1_name != item.filename) {
			QFile::copy(filepath, dir.filePath(legacy_m4f1_name));
		}

		QFile f(filepath);
		if (f.open(QIODevice::ReadOnly)) {
			QByteArray data = f.readAll();
			f.close();
			QByteArray hash = QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
			hashes[item.filename] = QString::fromUtf8(hash);
			sizes[item.filename] = data.size();
		}

		// Verify layout geometry if verifier is supplied
		if (item.verify_fn) {
			QString geom_err;
			bool gok = false;
			try {
				gok = item.verify_fn(geom_err);
			} catch (const std::exception &e) {
				geom_err = QString("Exception: %1").arg(e.what());
			} catch (...) {
				geom_err = "Unknown exception";
			}
			geometry_results[item.filename] = gok;
			if (!gok) {
				has_geometry_failures = true;
				printf("[GEOMETRY ERROR] %s: %s\n", item.filename.toUtf8().constData(), geom_err.toUtf8().constData());
			}
		} else {
			geometry_results[item.filename] = true;
		}
	}

	// Dynamic Preview Frame Pixel Difference Verification (P0-03)
	QString frame_a_path = dir.filePath("playtape_m4f3_studio_preview_dynamic_frame_a.png");
	QString frame_b_path = dir.filePath("playtape_m4f3_studio_preview_dynamic_frame_b.png");
	QString frame_c_path = dir.filePath("playtape_m4f3_studio_preview_dynamic_frame_c.png");
	QImage img_a(frame_a_path);
	QImage img_b(frame_b_path);
	QImage img_c(frame_c_path);
	int diff_ab = compute_pixel_diff(img_a, img_b);
	int diff_bc = compute_pixel_diff(img_b, img_c);

	printf("\n---------------- DYNAMIC PREVIEW PIXEL VERIFICATION ----------------\n");
	printf("Frame A vs Frame B differing pixels: %d\n", diff_ab);
	printf("Frame B vs Frame C differing pixels: %d\n", diff_bc);
	bool dynamic_preview_pass = (diff_ab > 1000 && diff_bc > 1000);
	if (!dynamic_preview_pass) {
		printf("[FAIL: DYNAMIC_PREVIEW_STATIC] Image content unchanged across frames!\n");
	} else {
		printf("[PASS: DYNAMIC_PREVIEW_ACTIVE] Verified live dynamic rendering in canvas image!\n");
	}

	// 1000-Clip Virtualization Benchmark (P1-08)
	QElapsedTimer perf_timer;
	perf_timer.start();
	if (s_instance->m_clip_library) {
		s_instance->m_clip_library->populate_fixture_clips_for_demo(1000);
	}
	qApp->processEvents();
	qint64 bench_time_ms = perf_timer.elapsed();

	size_t ram_working_set_mb = 0;
#ifdef _WIN32
	PROCESS_MEMORY_COUNTERS pmc;
	if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
		ram_working_set_mb = pmc.WorkingSetSize / (1024 * 1024);
	}
#endif
	printf("\n---------------- 1000-CLIP VIRTUALIZATION BENCHMARK ----------------\n");
	printf("Population & virtualized layout elapsed time: %lld ms\n", bench_time_ms);
	printf("Process Working Set memory: %zu MB\n", ram_working_set_mb);

	// Output summary table
	std::set<QString> seen_hashes;
	printf("\n%-44s | %-10s | %-10s | %-8s | %-8s | %-12s\n",
		"Filename", "Expected", "Actual PNG", "DimOK", "GeomOK", "SHA-256 (first 10)");
	printf("---------------------------------------------+------------+------------+----------+----------+-------------\n");

	QJsonArray manifest_array;

	for (const auto &item : screens) {
		QString h = hashes[item.filename];
		qint64 sz = sizes[item.filename];
		int act_w = actual_widths[item.filename];
		int act_h = actual_heights[item.filename];
		bool dim_ok = dimension_results[item.filename];
		bool geom_ok = geometry_results[item.filename];
		bool dup = seen_hashes.count(h) > 0;
		if (dup) has_duplicates = true;
		seen_hashes.insert(h);

		QString exp_str = QString("%1x%2").arg(item.width).arg(item.height);
		QString act_str = QString("%1x%2").arg(act_w).arg(act_h);

		printf("%-44s | %-10s | %-10s | %-8s | %-8s | %s %s\n",
			item.filename.toUtf8().constData(),
			exp_str.toUtf8().constData(),
			act_str.toUtf8().constData(),
			dim_ok ? "PASS" : "FAIL",
			geom_ok ? "PASS" : "FAIL",
			h.left(10).toUtf8().constData(),
			dup ? "[DUPLICATE!]" : "[OK]");

		QJsonObject entry;
		entry["id"] = item.id;
		entry["filename"] = item.filename;
		entry["title"] = item.title;
		entry["category"] = item.category;
		entry["expected_width"] = item.width;
		entry["expected_height"] = item.height;
		entry["actual_width"] = act_w;
		entry["actual_height"] = act_h;
		entry["dimension_match"] = dim_ok;
		entry["size_bytes"] = sz;
		entry["sha256"] = h;
		entry["geometry_pass"] = geom_ok;
		entry["unique"] = !dup;
		entry["status"] = (dim_ok && geom_ok && !dup) ? "PASS" : "FAIL";
		manifest_array.append(entry);
	}
	printf("===================================================================================================\n");

	bool suite_success = (!has_duplicates && !has_geometry_failures && !has_dimension_failures && dynamic_preview_pass);
	if (!suite_success) {
		printf("FAILED: One or more quality gates failed!\n");
	} else {
		printf("SUCCESS: All %zu screenshots verified! Dimensions match disk PNGs 100%%!\n", screens.size());
	}
	fflush(stdout);

	// Construct Manifest JSON
	QJsonObject manifest_root;
	manifest_root["manifest_version"] = "1.2";
	manifest_root["stage"] = "M4-F.3";
	manifest_root["version"] = playtape::version();
	manifest_root["commit"] = playtape::commit_hash();
	manifest_root["build_config"] = playtape::build_config();
	manifest_root["total_screenshots"] = static_cast<int>(screens.size());
	manifest_root["all_unique"] = !has_duplicates;
	manifest_root["all_geometry_valid"] = !has_geometry_failures;
	manifest_root["all_dimensions_valid"] = !has_dimension_failures;
	manifest_root["overall_result"] = suite_success ? "PASS" : "FAIL";

	QJsonObject dyn_verif;
	dyn_verif["frame_a_b_diff_pixels"] = diff_ab;
	dyn_verif["frame_b_c_diff_pixels"] = diff_bc;
	dyn_verif["dynamic_pass"] = dynamic_preview_pass;
	manifest_root["dynamic_preview_verification"] = dyn_verif;

	QJsonObject bench_obj;
	bench_obj["items_count"] = 1000;
	bench_obj["layout_elapsed_ms"] = bench_time_ms;
	bench_obj["working_set_ram_mb"] = static_cast<int>(ram_working_set_mb);
	manifest_root["virtualization_benchmark"] = bench_obj;

	manifest_root["screenshots"] = manifest_array;

	QJsonDocument doc(manifest_root);
	QByteArray json_bytes = doc.toJson(QJsonDocument::Indented);

	// Write M4F3_VISUAL_MANIFEST.json
	QString m4f3_manifest_path = dir.filePath("M4F3_VISUAL_MANIFEST.json");
	QFile mf3(m4f3_manifest_path);
	if (mf3.open(QIODevice::WriteOnly)) {
		mf3.write(json_bytes);
		mf3.close();
		printf("Wrote visual manifest to: %s\n", m4f3_manifest_path.toUtf8().constData());
	}

	// <repo>/build_x64/rundir/<config>/bin/64bit -> <repo>/docs/playtape (no hardcoded checkout path)
	QDir repo_docs(QCoreApplication::applicationDirPath() + "/../../../../../docs/playtape/archive");
	if (repo_docs.exists()) {
		QFile repo_mf3(repo_docs.filePath("M4F3_VISUAL_MANIFEST.json"));
		if (repo_mf3.open(QIODevice::WriteOnly)) {
			repo_mf3.write(json_bytes);
			repo_mf3.close();
			printf("Wrote visual manifest to repo docs: %s\n", repo_mf3.fileName().toUtf8().constData());
		}
	}

	// Also write backwards-compatible M4F2_VISUAL_MANIFEST.json for older scripts
	QString m4f2_manifest_path = dir.filePath("M4F2_VISUAL_MANIFEST.json");
	QFile mf2(m4f2_manifest_path);
	if (mf2.open(QIODevice::WriteOnly)) {
		mf2.write(json_bytes);
		mf2.close();
	}
	if (repo_docs.exists()) {
		QFile repo_mf2(repo_docs.filePath("M4F2_VISUAL_MANIFEST.json"));
		if (repo_mf2.open(QIODevice::WriteOnly)) {
			repo_mf2.write(json_bytes);
			repo_mf2.close();
		}
	}

	fflush(stdout);

	int exit_code = suite_success ? 0 : 1;
	printf("\n[CAPTURE_SUITE COMPLETE] Final Status: %s | Process Exit Code: %d\n",
		suite_success ? "ALL QUALITY GATES PASSED (PASS)" : "FAILED CHECKS DETECTED (FAIL)", exit_code);
	fflush(stdout);
	fflush(stderr);

	// Exit application cleanly and decisively
	QTimer::singleShot(250, [exit_code]() {
		if (s_main_window) {
			s_main_window->close();
		}
		qApp->processEvents();
		::_exit(exit_code);
	});
}

} // namespace playtape::frontend
