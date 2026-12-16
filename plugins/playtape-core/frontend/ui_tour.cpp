#include "frontend/ui_tour.hpp"
#include "frontend/views/dashboard_view.hpp"

#include "core/config.hpp"
#include "core/clip_export_service.hpp"
#include "core/clip_index_manager.hpp"
#include "core/ui_tour_fixture.hpp"
#include "core/logger.hpp"
#include "core/notification_manager.hpp"
#include "frontend/native_video_player.hpp"
#include "frontend/about_dialog.hpp"
#include "frontend/clip_editor_widget.hpp"
#include "frontend/clip_library_widget.hpp"
#include "frontend/crash_details_dialog.hpp"
#include "frontend/delete_clip_dialog.hpp"
#include "frontend/diagnostic_export_dialog.hpp"
#include "frontend/no_sources_dialog.hpp"
#include "frontend/overlay_toast.hpp"
#include "frontend/first_run_wizard.hpp"
#include "frontend/playtape_workspace.hpp"
#include "frontend/source_filters_dialog.hpp"
#include "frontend/source_properties_dialog.hpp"
#include "frontend/tray_manager.hpp"
#include "frontend/views/project_links_footer.hpp"
#include "frontend/views/studio_scene_dialog.hpp"
#include "frontend/views/games_view.hpp"
#include "frontend/views/studio_view.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/views/settings/recording_page.hpp"
#include "frontend/views/settings/smart_clips_page.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QDir>
#include <QLayout>
#include <QFile>
#include <QGuiApplication>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QPixmap>
#include <QPointer>
#include <QSize>
#include <QSignalBlocker>
#include <QScreen>
#include <QSaveFile>
#include <QTimer>

#include <chrono>
#include <functional>
#include <memory>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace playtape::frontend {

namespace {

struct TourStep {
	QString name;
	std::function<void()> enter;
	int settle_ms = 0; // 0 = kSettleMs
	std::function<void()> exit; // called after the screenshot, before the next step
};

struct TourState {
	QPointer<PlayTapeWorkspace> workspace;
	QPointer<QMainWindow> window;
	QString out_dir;
	std::vector<QSize> sizes;
	std::vector<TourStep> steps;
	bool use_maximized_work_area = false;
	size_t size_index = 0;
	size_t step_index = 0;
	int saved = 0;
	QString editor_clip; // UI-02: the favorite sample clip
};

constexpr int kSettleMs = 900; // layout, thumbnails and timers settle before the grab

// UX-14: dialogs reachable in normal use, rendered off-screen (never shown, never modal) so the
// screenshots can be checked for OBS leftovers and untranslated text.
int grab_dialog(QDialog &dlg, const QString &out_dir, const QString &name)
{
	dlg.ensurePolished();
	if (dlg.layout()) {
		dlg.layout()->activate();
	}
	dlg.resize(dlg.sizeHint().expandedTo(dlg.minimumSize()));
	return dlg.grab().save(QDir(out_dir).filePath("dialog_" + name + ".png"), "PNG") ? 1 : 0;
}

void finish(const std::shared_ptr<TourState> &state);

// UI-02: scratch\ui-tour\index.html, every PNG with both sizes side by side.
void write_gallery(const QString &out_dir)
{
	std::vector<std::string> names;
	for (const QString &name : QDir(out_dir).entryList({QStringLiteral("*.png")}, QDir::Files, QDir::Name)) {
		names.push_back(name.toStdString());
	}
	QSaveFile file(QDir(out_dir).filePath(QStringLiteral("index.html")));
	if (file.open(QIODevice::WriteOnly)) {
		file.write(QByteArray::fromStdString(logic::tour_gallery_html(names)));
		file.commit();
	}
}

// UI-02: injected home page states (no game, no OBS output is started).
void set_tour_list_view(PlayTapeWorkspace *ws, bool list)
{
	if (ws && ws->clip_library()) ws->clip_library()->set_view_mode_for_demo(list);
}

void open_tour_player(PlayTapeWorkspace *ws, bool missing_file)
{
	if (!ws) return;
	if (missing_file) {
		ws->open_clip_player(QStringLiteral("/nonexistent/playtape-missing.mp4"));
		return;
	}
	const auto clips = core::ClipIndexManager::instance().get_all_clips();
	if (!clips.empty()) ws->open_clip_player(QString::fromStdString(clips.front().file_path));
}

void push_tour_player_steps(TourState &state, PlayTapeWorkspace *ws)
{
	state.steps.push_back({"player", [ws]() { open_tour_player(ws, false); }, 1800,
			       [ws]() { if (ws) ws->switch_tab(WorkspaceTab::Clips); }});
	state.steps.push_back({"player-error", [ws]() { open_tour_player(ws, true); }, 700,
			       [ws]() { if (ws) ws->switch_tab(WorkspaceTab::Clips); }});
}

void simulate_tour_editor_progress(PlayTapeWorkspace *ws)
{
	if (ws && ws->clip_editor()) ws->clip_editor()->simulate_progress_for_screenshot(68);
}

void simulate_tour_editor_idle(PlayTapeWorkspace *ws)
{
	if (ws && ws->clip_editor()) ws->clip_editor()->simulate_export_idle_for_screenshot();
}

void simulate_tour_editor_error(PlayTapeWorkspace *ws)
{
	if (ws && ws->clip_editor()) ws->clip_editor()->simulate_export_error_for_screenshot();
}

void scroll_tour_games(PlayTapeWorkspace *ws, bool to_bottom)
{
	if (!ws) return;
	if (auto *scroll = ws->findChild<QScrollArea *>("PlayTapeGamesScroll")) {
		auto *bar = scroll->verticalScrollBar();
		bar->setValue(to_bottom ? bar->maximum() : 0);
	}
}

void push_tour_games_integrations_step(TourState &state, PlayTapeWorkspace *ws)
{
	state.steps.push_back({"games-integrations",
			       [ws]() {
				       if (ws) ws->switch_tab(WorkspaceTab::Games);
				       scroll_tour_games(ws, true);
			       },
			       900, [ws]() { scroll_tour_games(ws, false); }});
}

// AP-08b: with PLAYTAPE_UI_TOUR_FORCE_SIZES the audit keeps the standard sizes also at DPI > 1.
bool tour_use_maximized_area(const QMainWindow *window)
{
	return window->devicePixelRatioF() > 1.0 && !qEnvironmentVariableIsSet("PLAYTAPE_UI_TOUR_FORCE_SIZES");
}

void push_tour_mixer_step(TourState &state, PlayTapeWorkspace *ws)
{
	state.steps.push_back({"mixer", [ws]() { if (ws) ws->switch_tab(WorkspaceTab::Mixer); }, 900});
}

void push_tour_editor_steps(TourState &state, PlayTapeWorkspace *ws)
{
	state.steps.push_back({"editor-exporting", [ws]() { simulate_tour_editor_progress(ws); }, 700,
			       [ws]() { simulate_tour_editor_idle(ws); }});
	state.steps.push_back({"editor-error", [ws]() { simulate_tour_editor_error(ws); }, 700,
			       [ws]() { simulate_tour_editor_idle(ws); }});
}

// The capture states of the A++ Start page, injected without starting any capture.
enum class HomeState { Buffering, Waiting, Recording, Saving, SaveFailed, LowDisk, Empty };

QString tour_game_icon()
{
	const QString art = qEnvironmentVariable("PLAYTAPE_UI_TOUR_ART");
	return art.isEmpty() ? QString() : art + QStringLiteral("/generated.png");
}

UiStateSnapshot game_snapshot()
{
	UiStateSnapshot snapshot;
	snapshot.active_game = true;
	snapshot.game_title = QStringLiteral("Counter-Strike 2"); // PT_DEV_ONLY
	snapshot.game_exe = QStringLiteral("cs2.exe"); // PT_DEV_ONLY
	snapshot.pid = 4242;
	snapshot.duration = QStringLiteral("00:42:17"); // PT_DEV_ONLY
	snapshot.session_seconds = 42 * 60 + 17;
	snapshot.game_source = QStringLiteral("Steam"); // PT_DEV_ONLY
	snapshot.game_icon = tour_game_icon();
	snapshot.profile_name = QStringLiteral("Counter-Strike 2"); // PT_DEV_ONLY
	snapshot.capture_state = core::CaptureState::Capturing;
	snapshot.capture_details = tr_text("PlayTape.CaptureState.Capturing", "Obraz: Aktywny") + " [1920x1080]";
	snapshot.replay_state = ReplayState::Buffering;
	snapshot.mark_ages = {12.0, 38.0};
	return snapshot;
}

UiStateSnapshot home_snapshot(HomeState state)
{
	UiStateSnapshot snapshot = game_snapshot();
	switch (state) {
	case HomeState::Waiting:
	case HomeState::Empty:
		snapshot = UiStateSnapshot();
		break;
	case HomeState::Recording:
		snapshot.recording_time = QStringLiteral("00:12:47"); // PT_DEV_ONLY
		snapshot.recording_size = QStringLiteral("2,1 GB"); // PT_DEV_ONLY
		snapshot.video = QStringLiteral("AV1 · 2560×1440 · 60 FPS"); // PT_DEV_ONLY
		break;
	case HomeState::Saving:
		snapshot.replay_state = ReplayState::Saving;
		break;
	case HomeState::SaveFailed:
		snapshot.save_failed = true;
		break;
	case HomeState::LowDisk:
		snapshot.free_space = QStringLiteral("212 MB"); // PT_DEV_ONLY
		break;
	default:
		break;
	}
	return snapshot;
}

void show_capture_state(PlayTapeWorkspace *ws, WorkspaceTab tab, HomeState state)
{
	ws->set_fixture_mode(true);
	ws->switch_tab(tab);
	auto *dashboard = ws->findChild<DashboardView *>();
	ws->apply_ui_state_snapshot(home_snapshot(state));
	if (dashboard) {
		dashboard->refresh_clips();
		if (state == HomeState::Empty) dashboard->show_empty_for_tour();
	}
	// The title bar says what the page shows: apply once more now that the page is filled.
	ws->apply_ui_state_snapshot(home_snapshot(state));
	if (state == HomeState::SaveFailed) ws->show_output_error(true, false, OBS_OUTPUT_BAD_PATH);
}

void leave_capture_state(PlayTapeWorkspace *ws)
{
	QMetaObject::invokeMethod(ws, "on_notification_close_clicked");
	ws->set_fixture_mode(false);
	if (auto *dashboard = ws->findChild<DashboardView *>()) dashboard->refresh_clips();
}

// UI-02: wait (at most ~20 s) until the sample clips are probed and have thumbnails.
void wait_for_samples(const std::shared_ptr<TourState> &state, int attempts_left, std::function<void()> done)
{
	auto &index = core::ClipIndexManager::instance();
	bool ready = index.pending_probe_count() == 0;
	for (const auto &clip : index.get_all_clips()) {
		ready = ready && !clip.thumbnail_path.empty() && QFile::exists(QString::fromStdString(clip.thumbnail_path));
	}
	if (ready || attempts_left <= 0) {
		if (!ready) {
			Logger::warning("UI tour: some sample thumbnails were not ready in time.");
		}
		done();
		return;
	}
	QTimer::singleShot(250, state->window, [state, attempts_left, done]() {
		wait_for_samples(state, attempts_left - 1, done);
	});
}

void capture_source_dialogs(const std::shared_ptr<TourState> &state)
{
	// DEV-05: only the PlayTape-owned dialogs are captured. The stock OBSBasicProperties/OBSBasicFilters
	// windows (obs_frontend_open_source_*) belong to the hidden OBS window, never got the off-screen
	// attribute and were never found by the tour; the product does not use them.
	// Private fixture: the real dialogs and plugin controls, without adding a scene item.
	auto *source = obs_source_create_private("color_source_v3", "PlayTape", nullptr);
	if (!source || !obs_source_configurable(source)) {
		obs_source_release(source);
		Logger::warning("UI tour: could not create the source dialog fixture.");
		finish(state);
		return;
	}

	// WIN-04: the PlayTape-owned properties dialog.
	{
		SourcePropertiesDialog dialog(source, nullptr);
		dialog.setAttribute(Qt::WA_DontShowOnScreen);
		dialog.show();
		QCoreApplication::processEvents();
		state->saved += grab_dialog(dialog, state->out_dir, "source_properties_playtape");
		dialog.close();
	}

	// WIN-05: the PlayTape-owned filters dialog, with one real filter.
	if (auto *filter = obs_source_create_private("color_filter_v2", "Color Correction", nullptr)) {
		obs_source_filter_add(source, filter);
		obs_source_release(filter);
	}
	{
		SourceFiltersDialog dialog(source, nullptr);
		dialog.setAttribute(Qt::WA_DontShowOnScreen);
		dialog.show();
		QCoreApplication::processEvents();
		state->saved += grab_dialog(dialog, state->out_dir, "source_filters_playtape");
		dialog.close();
	}
	obs_source_release(source);
	finish(state);
}

void grab_tour_menus(const std::shared_ptr<TourState> &state)
{
	if (auto *footer = state->workspace->findChild<ProjectLinksFooter *>()) {
		if (footer->grab().save(QDir(state->out_dir).filePath("project_footer.png"), "PNG")) {
			++state->saved;
		}
		auto *menu = footer->menu();
		menu->ensurePolished();
		menu->resize(menu->sizeHint());
		if (menu->grab().save(QDir(state->out_dir).filePath("menu_project_links.png"), "PNG")) {
			++state->saved;
		}
	}
	if (auto *scene_menu = state->workspace->findChild<QMenu *>("PlayTapeStudioSceneMenu")) {
		scene_menu->ensurePolished();
		scene_menu->resize(scene_menu->sizeHint());
		state->saved += scene_menu->grab().save(QDir(state->out_dir).filePath("menu_studio_scenes.png"), "PNG") ? 1 : 0;
	}
}

void finish(const std::shared_ptr<TourState> &state)
{
	// UX-02: every page of the first-run wizard (rendered off-screen, never shown).
	{
		FirstRunWizard wizard(state->window);
		state->saved += wizard.grab_pages(state->out_dir, "wizard");
	}
	{
		AboutDialog about(state->window);
		state->saved += grab_dialog(about, state->out_dir, "about");
		NoSourcesDialog no_sources(state->window);
		state->saved += grab_dialog(no_sources, state->out_dir, "no_sources");
		DeleteClipDialog del(QStringLiteral("Counter-Strike 2 2026-11-28 21-15-03"),
				     QStringLiteral("C:/Users/Player/Videos/PlayTape/Counter-Strike 2 2026-11-28 21-15-03.mp4"),
				     state->window);
		state->saved += grab_dialog(del, state->out_dir, "delete_clip");
		state->saved += grab_dialog(*SmartClipsSettingsPage::confirmation_dialog(state->window), state->out_dir,
					    "smart_clips_ack");
		DiagnosticExportDialog diag(state->window);
		state->saved += grab_dialog(diag, state->out_dir, "diagnostic_export");
		CrashDetailsDialog crash(state->window);
		state->saved += grab_dialog(crash, state->out_dir, "crash_details");
		using SceneAction = StudioSceneDialog::Action;
		const auto scene_name = tr_text("PlayTape.Studio.SceneDefaultName", "Scena %1").arg(2);
		StudioSceneDialog new_scene(SceneAction::Create, scene_name, state->workspace);
		state->saved += grab_dialog(new_scene, state->out_dir, "scene_create");
		StudioSceneDialog rename_scene(SceneAction::Rename, scene_name, state->workspace);
		state->saved += grab_dialog(rename_scene, state->out_dir, "scene_rename");
		StudioSceneDialog remove_scene(SceneAction::Remove, scene_name, state->workspace);
		state->saved += grab_dialog(remove_scene, state->out_dir, "scene_remove");
	}
	grab_tour_menus(state);
	// UX-12: the in-game toast is its own window; grab it directly (never the screen).
	OverlayToast::show_message(QString(QChar(0x2713)) + "  Klip zapisany " + QChar(0x00B7) + " 120 s " + QChar(0x00B7) + " Counter-Strike 2",
				   state->window->screen());
	if (QWidget *toast = OverlayToast::current()) {
		if (toast->grab().save(QDir(state->out_dir).filePath("toast.png"), "PNG")) {
			++state->saved;
		}
	}
	write_gallery(state->out_dir);
	Logger::info("UI tour: saved " + std::to_string(state->saved) + " screenshots to " +
			   state->out_dir.toStdString() + ", exiting.");
	TrayManager::instance().request_exit();
}

QRect client_screen_rect(QWidget *window)
{
#ifdef _WIN32
	const auto hwnd = reinterpret_cast<HWND>(window->winId());
	RECT client{};
	POINT top_left{};
	if (GetClientRect(hwnd, &client) && ClientToScreen(hwnd, &top_left)) {
		return QRect(top_left.x, top_left.y, client.right - client.left, client.bottom - client.top);
	}
#endif
	return window->geometry();
}

// One Win32 hit-test point against the host's native window tree; appends its route to hit_routes.
qint64 native_hit_test_at(QWidget *host, const QPoint &local, QString &hit_routes)
{
#ifdef _WIN32
	const auto hwnd = reinterpret_cast<HWND>(host->winId());
	const qreal scale = host->devicePixelRatioF();
	POINT point{qRound(local.x() * scale), qRound(local.y() * scale)};
	if (!ClientToScreen(hwnd, &point)) return static_cast<qint64>(HTNOWHERE);
	// Follow the native child windows that can receive the click ahead of the host.
	HWND receiver = hwnd;
	for (;;) {
		POINT childPoint = point;
		if (!ScreenToClient(receiver, &childPoint)) return static_cast<qint64>(HTNOWHERE);
		HWND child = ChildWindowFromPointEx(receiver, childPoint,
						  CWP_SKIPINVISIBLE | CWP_SKIPDISABLED | CWP_SKIPTRANSPARENT);
		if (!child || child == receiver) break;
		receiver = child;
	}
	const auto result = SendMessageW(receiver, WM_NCHITTEST, 0, MAKELPARAM(point.x, point.y));
	const QWidget *widget = QWidget::find(reinterpret_cast<WId>(receiver));
	hit_routes += QStringLiteral(" [%1=%2]").arg(widget ? widget->objectName() : QStringLiteral("?"))
			 .arg(static_cast<qint64>(result));
	return static_cast<qint64>(result);
#else
	Q_UNUSED(host);
	Q_UNUSED(local);
	Q_UNUSED(hit_routes);
	return 0;
#endif
}

// Win32 hit-test of the custom caption: title/gap must be HTCAPTION, a caption button HTCLIENT.
QString caption_hit_test_result(QWidget *host, QString &hit_routes)
{
	QString hit_test = QStringLiteral("native frame");
#ifdef _WIN32
	if (!host->property("playtapeCustomFrame").toBool()) {
		return hit_test;
	}
	const auto *header = host->findChild<QWidget *>(QStringLiteral("PlayTapeHeader"));
	const auto *title = host->findChild<QWidget *>(QStringLiteral("PlayTapeViewTitle"));
	const auto *save = host->findChild<QWidget *>(QStringLiteral("PlayTapeWindowMinimize"));
	const bool have_targets = header && title && save;
	if (!have_targets) {
		return QStringLiteral("FAIL");
	}
	auto hit = [&host, &hit_routes](const QPoint &local) {
		return native_hit_test_at(host, local, hit_routes);
	};
	const auto title_hit = hit(title->mapTo(host, title->rect().center()));
	const auto gap_hit = hit(header->mapTo(host, QPoint(header->width() / 3, header->height() / 2)));
	const auto save_hit = hit(save->mapTo(host, save->rect().center()));
	const bool caption_ok = (title_hit == HTCAPTION) && (gap_hit == HTCAPTION);
	const bool hit_ok = caption_ok && (save_hit == HTCLIENT);
	return hit_ok ? QStringLiteral("PASS") : QStringLiteral("FAIL");
#else
	Q_UNUSED(host);
	Q_UNUSED(hit_routes);
	return hit_test;
#endif
}

bool maximized_fits_work_area(QWidget *window, const QRect &work_area, const QRect &maximized)
{
	// Win32 includes invisible resize borders in the outer rect, hence the 1 px tolerance.
	const bool is_maximized = window->isMaximized();
	const bool inside = work_area.adjusted(-1, -1, 1, 1).contains(maximized);
	const bool edges_aligned = (qAbs(work_area.left() - maximized.left()) <= 1) &&
				   (qAbs(work_area.right() - maximized.right()) <= 1) &&
				   (qAbs(work_area.bottom() - maximized.bottom()) <= 1);
	return is_maximized && inside && edges_aligned;
}

QString describe_rect(const QRect &rect)
{
	return QString("%1,%2 %3x%4").arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height());
}

struct WindowGeometryReport {
	bool fits = false;
	bool returned = false;
	QString hit_test;
	QString hit_routes;
	QRect work_area;
	QRect maximized;
	QRect restored;
	QRect normal_client;
};

void write_window_geometry_report(const QString &out_dir, const WindowGeometryReport &report_data)
{
	QFile report(QDir(out_dir).filePath("window_geometry.txt"));
	if (!report.open(QIODevice::WriteOnly | QIODevice::Text)) {
		return;
	}
	const bool passed = report_data.fits && report_data.returned && report_data.hit_test != "FAIL";
	const QString result = QString("result=%1\nwork_area=%2\nmaximized_client=%3\nrestored=%4\n"
				       "caption_hit_test=%5\ninitial_normal_client=%6\nrestored_client=%7\n")
				       .arg(passed ? "PASS" : "FAIL", describe_rect(report_data.work_area),
					    describe_rect(report_data.maximized), report_data.returned ? "yes" : "no",
					    report_data.hit_test, describe_rect(report_data.restored),
					    describe_rect(report_data.normal_client));
	report.write(result.toUtf8());
	report.write(("caption_routes=" + report_data.hit_routes + "\n").toUtf8());
}

void check_window_geometry(const std::shared_ptr<TourState> &state)
{
	auto *window = state->window.data();
	const QRect restored = client_screen_rect(window);
	window->showMaximized();

	QTimer::singleShot(500, window, [state, restored]() {
		auto *window = state->window.data();
		const QRect work_area = window->screen()->availableGeometry();
		const QRect maximized = window->geometry();
		const bool fits = maximized_fits_work_area(window, work_area, maximized);
		if (window->grab().save(QDir(state->out_dir).filePath("window_maximized.png"), "PNG")) {
			++state->saved;
		}
		window->showNormal();
		QTimer::singleShot(250, window, [state, fits, restored, maximized, work_area]() {
			const QRect normal_client = client_screen_rect(state->window);
			const bool returned = !state->window->isMaximized() && normal_client == restored;
			QString hit_routes;
			const QString hit_test = caption_hit_test_result(state->window, hit_routes);
			write_window_geometry_report(state->out_dir,
						     {fits, returned, hit_test, hit_routes, work_area, maximized, restored, normal_client});
			capture_source_dialogs(state);
		});
	});
}

// DEV-04: QT_QPA_PLATFORM=minimal:enable_fonts (or offscreen) creates no native windows.
bool is_windowless()
{
	const QString platform = QGuiApplication::platformName();
	return platform == QStringLiteral("minimal") || platform == QStringLiteral("offscreen");
}

void finish_after_maximize(const std::shared_ptr<TourState> &state)
{
	if (is_windowless()) {
		// No HWND and no screen: the native frame checks and the D3D preview cannot run here.
		QFile report(QDir(state->out_dir).filePath("window_geometry.txt"));
		if (report.open(QIODevice::WriteOnly | QIODevice::Text)) {
			report.write("result=SKIPPED\nwindow_geometry=SKIPPED\nobs_preview=SKIPPED\n");
		}
		capture_source_dialogs(state);
		return;
	}
	auto *window = state->window.data();
	window->showNormal();
	const QRect work_area = window->screen()->availableGeometry();
	window->resize(QSize(1120, 700).boundedTo(work_area.size() - QSize(48, 64)));
	window->move(work_area.topLeft() + QPoint(24, 24));
	// Give Qt a turn to reconcile the native client rect after move/resize.
	QTimer::singleShot(100, window, [state]() { check_window_geometry(state); });
}

void apply_tour_window_size(const std::shared_ptr<TourState> &state);
void capture_tour_step(const std::shared_ptr<TourState> &state);

void next_step(const std::shared_ptr<TourState> &state)
{
	if (!state->workspace || !state->window) {
		return;
	}
	if (state->step_index >= state->steps.size()) {
		state->step_index = 0;
		++state->size_index;
	}
	if (state->size_index >= state->sizes.size()) {
		finish_after_maximize(state);
		return;
	}
	if (state->step_index == 0) {
		apply_tour_window_size(state);
	}

	const TourStep &step = state->steps[state->step_index];
	step.enter();

	QTimer::singleShot(step.settle_ms > 0 ? step.settle_ms : kSettleMs, state->window, [state]() {
		capture_tour_step(state);
	});
}

void apply_tour_window_size(const std::shared_ptr<TourState> &state)
{
	if (state->use_maximized_work_area) {
		state->window->showMaximized();
		return;
	}
	state->window->showNormal();
	state->window->resize(state->sizes[state->size_index]);
}

// Site images: PLAYTAPE_UI_TOUR_WEBP=<quality> also writes .webp next to the PNG (the build has no webp tool).
bool save_tour_shot(const QPixmap &shot, const QString &png_path)
{
	if (const int quality = qEnvironmentVariableIntValue("PLAYTAPE_UI_TOUR_WEBP"); quality > 0) {
		shot.save(QString(png_path).replace(QStringLiteral(".png"), QStringLiteral(".webp")), "WEBP", quality);
	}
	return shot.save(png_path, "PNG");
}

void capture_tour_step(const std::shared_ptr<TourState> &state)
{
	if (!state->window) {
		return;
	}
	const QSize sz = state->sizes[state->size_index];
	const TourStep &current = state->steps[state->step_index];
	const QString file = QDir(state->out_dir)
				     .filePath(QString("%1x%2_%3_%4.png")
						       .arg(sz.width())
						       .arg(sz.height())
						       .arg(state->step_index + 1, 2, 10, QChar('0'))
						       .arg(current.name));
	if (save_tour_shot(state->window->grab(), file)) {
		++state->saved;
	} else {
		Logger::warning("UI tour: could not save " + file.toStdString());
	}
	if (current.name == "clips" && state->size_index == 0) {
		if (auto *library = state->workspace->clip_library();
		    library && library->grab_preview_for_tour(QDir(state->out_dir).filePath("clip_hover_preview.png"))) {
			++state->saved;
		}
	}
	if (current.exit) {
		current.exit();
	}
	++state->step_index;
	next_step(state);
}

void push_tour_library_steps(const std::shared_ptr<TourState> &state, QPointer<PlayTapeWorkspace> ws)
{
	state->steps.push_back({"clips", [ws]() { if (ws) ws->switch_tab(WorkspaceTab::Clips); }, 2200});
	// UX-27: selection bar and card checkboxes; the exit callback restores the normal library.
	state->steps.push_back({"clips-selected", [ws]() {
					if (ws && ws->clip_library()) {
						ws->clip_library()->set_selection_mode_for_demo(true);
						ws->clip_library()->select_all_matching_for_demo();
					}
				}, 700, [ws]() {
					if (ws && ws->clip_library()) {
						ws->clip_library()->set_selection_mode_for_demo(false);
					}
				}});
	// AP-04b: list view of the same library model (exit restores the grid).
	state->steps.push_back({"clips-list", [ws]() { set_tour_list_view(ws, true); }, 900,
				[ws]() { set_tour_list_view(ws, false); }});
}

void push_tour_home_steps(const std::shared_ptr<TourState> &state, QPointer<PlayTapeWorkspace> ws)
{
	static const struct {
		const char *name;
		HomeState state;
	} starts[] = {{"start-buffering", HomeState::Buffering}, {"start-empty", HomeState::Empty},
		      {"start-waiting", HomeState::Waiting},     {"start-recording", HomeState::Recording},
		      {"start-saving", HomeState::Saving},       {"start-error", HomeState::SaveFailed},
		      {"start-lowdisk", HomeState::LowDisk}}; // PT_NO_LOC
	for (const auto &start : starts) {
		const HomeState value = start.state;
		state->steps.push_back(
			{start.name,
			 [ws, value]() { if (ws) show_capture_state(ws, WorkspaceTab::Home, value); }, 900,
			 [ws]() { if (ws) leave_capture_state(ws); }});
	}
	state->steps.push_back({"games", [ws]() { if (ws) ws->switch_tab(WorkspaceTab::Games); }});
	state->steps.push_back({"games-detected",
				[ws]() { if (ws) show_capture_state(ws, WorkspaceTab::Games, HomeState::Buffering); },
				700, [ws]() { if (ws) leave_capture_state(ws); }});
	// AP-06c: integrations section at the bottom of the home scroll area.
	push_tour_games_integrations_step(*state, ws);
	push_tour_library_steps(state, ws);
}

void enter_source_lock_demo(PlayTapeWorkspace *ws, const std::shared_ptr<obs_scene_t> &fixture_scene,
			    obs_sceneitem_t *item, bool locked)
{
	if (!ws || !fixture_scene) return;
	obs_sceneitem_set_locked(item, locked);
	obs_sceneitem_set_visible(item, !locked);
	auto *studio = ws->findChild<StudioView *>();
	if (!studio) return;
	auto *list = studio->sources_list();
	const QSignalBlocker blocker(list);
	list->clear();
	studio->set_layer_row(new QListWidgetItem(list), {"text_gdiplus_v2", "Napis", true, false}); // PT_DEV_ONLY
	studio->set_layer_row(new QListWidgetItem(list), {"browser_source", "Nakładka", false, false}); // PT_DEV_ONLY
	studio->set_layer_row(new QListWidgetItem(list), {"color_source_v3", "PlayTape", !locked, locked}); // PT_DEV_ONLY
	studio->set_layer_row(new QListWidgetItem(list), {"window_capture", "Gra", true, true}); // PT_DEV_ONLY
	list->setCurrentRow(2);
	studio->set_sources_available(true);
	studio->set_selected_source(item);
}

void push_tour_source_lock_steps(const std::shared_ptr<TourState> &state, QPointer<PlayTapeWorkspace> ws)
{
	// Exercise the card with both lock states on a private scene, away from the active collection.
	auto fixture_scene = std::shared_ptr<obs_scene_t>(obs_scene_create_private("PlayTape"), obs_scene_release);
	auto *source = obs_source_create_private("color_source_v3", "PlayTape", nullptr);
	auto *item = fixture_scene && source ? obs_scene_add(fixture_scene.get(), source) : nullptr;
	obs_source_release(source);
	if (!item) {
		Logger::warning("UI tour: could not create the selected source fixture.");
		return;
	}
	for (const bool locked : {false, true}) {
		state->steps.push_back({locked ? "studio-source-locked" : "studio-source-unlocked",
			[ws, fixture_scene, item, locked]() { enter_source_lock_demo(ws, fixture_scene, item, locked); },
			220, [ws]() {
				if (ws) ws->refresh_sources_list();
			}});
	}
}

void push_tour_studio_steps(const std::shared_ptr<TourState> &state, QPointer<PlayTapeWorkspace> ws)
{
	// Studio is always available: scenes, sources, camera and overlays.
	state->steps.push_back({"studio", [ws]() { if (ws) ws->switch_tab(WorkspaceTab::Studio); }, 1400});
	push_tour_source_lock_steps(state, ws);
}

void push_tour_settings_pages(const std::shared_ptr<TourState> &state, QPointer<PlayTapeWorkspace> ws)
{
	const char *pages[] = {"settings-recording", "settings-audio",       "settings-hotkeys",
			       "settings-smartclips", "settings-application", "settings-diagnostics"};
	for (int i = 0; i < 6; ++i) {
		state->steps.push_back({pages[i], [ws, i]() {
					if (!ws) return;
					ws->switch_tab(WorkspaceTab::Settings);
					if (auto *nav = ws->settings_nav()) nav->setCurrentRow(i);
				}});
	}
}

void push_tour_smart_ack_step(const std::shared_ptr<TourState> &state, QPointer<PlayTapeWorkspace> ws)
{
	// UI-04: the Smart Clips page after the acknowledgement; the choice is restored right away.
	const bool smart_ack = Config::instance().data().smart_clips_experimental_ack;
	state->steps.push_back({"settings-smartclips-ack", [ws]() {
					 if (!ws) return;
					 ws->switch_tab(WorkspaceTab::Settings);
					 if (auto *nav = ws->settings_nav()) nav->setCurrentRow(3);
					 if (auto *page = ws->findChild<SmartClipsSettingsPage *>()) page->set_experimental_ack(true);
				 }, 400, [ws, smart_ack]() {
					 if (!ws) return;
					 if (auto *page = ws->findChild<SmartClipsSettingsPage *>()) page->set_experimental_ack(smart_ack);
				 }});
}

void enter_recording_draft_demo(PlayTapeWorkspace *ws)
{
	if (!ws) return;
	ws->switch_tab(WorkspaceTab::Settings);
	if (auto *nav = ws->settings_nav()) nav->setCurrentRow(0);
	auto *page = ws->findChild<RecordingSettingsPage *>();
	if (!page) return;
	auto *fps = page->findChild<QComboBox *>("PlayTapeRecordingFps");
	const bool fps_usable = fps && fps->isEnabled();
	if (fps_usable && fps->count() > 1) {
		fps->setCurrentIndex((fps->currentIndex() + 1) % fps->count());
	}
}

void exit_recording_draft_demo(PlayTapeWorkspace *ws)
{
	if (!ws) return;
	if (auto *discard = ws->findChild<QPushButton *>("PlayTapeRecordingDiscard")) {
		discard->click();
	}
}

void push_tour_recording_draft_step(const std::shared_ptr<TourState> &state, QPointer<PlayTapeWorkspace> ws)
{
	// UX-03: preview the pending actions with a reversible edit in the portable UI tour.
	state->steps.push_back({"recording-draft", [ws]() { enter_recording_draft_demo(ws); }, 400,
				[ws]() { exit_recording_draft_demo(ws); }});
}

void push_tour_settings_steps(const std::shared_ptr<TourState> &state, QPointer<PlayTapeWorkspace> ws)
{
	push_tour_settings_pages(state, ws);
	push_tour_smart_ack_step(state, ws);
	push_tour_recording_draft_step(state, ws);
}

void close_tour_notification(QPointer<PlayTapeWorkspace> ws)
{
	if (ws) QMetaObject::invokeMethod(ws, "on_notification_close_clicked");
}

void push_tour_editor_open_step(const std::shared_ptr<TourState> &state, QPointer<PlayTapeWorkspace> ws)
{
	std::weak_ptr<TourState> weak_state = state; // the steps live in the state: no shared_ptr cycle
	state->steps.push_back({"editor", [ws, weak_state]() {
					if (!ws) return;
					const auto tour = weak_state.lock();
					const bool has_tour_clip = tour && !tour->editor_clip.isEmpty() && QFile::exists(tour->editor_clip);
					if (has_tour_clip) {
						ws->open_clip_editor(tour->editor_clip);
						return;
					}
					auto clips = core::ClipIndexManager::instance().get_all_clips();
					for (const auto &clip : clips) {
						const QString path = QString::fromStdString(clip.file_path);
						if (QFile::exists(path)) {
							ws->open_clip_editor(path);
							return;
						}
					}
					ws->switch_tab(WorkspaceTab::ClipEditor);
				}, 3000}); // the timeline filmstrip (ED-03) needs ~1-2 s of ffmpeg
}

void push_tour_notice_steps(const std::shared_ptr<TourState> &state, QPointer<PlayTapeWorkspace> ws)
{
	// UX-14d: exercise the same notification slot without starting a capture or filling the drive.
	state->steps.push_back({"replay-output-error", [ws]() {
					if (!ws) return;
					ws->switch_tab(WorkspaceTab::Games);
					ws->show_output_error(true, true, OBS_OUTPUT_BAD_PATH);
				}, 400, [ws]() { close_tour_notification(ws); }});
	state->steps.push_back({"smartclips-notice", [ws]() {
					if (!ws) return;
					ws->switch_tab(WorkspaceTab::Games);
					ws->show_smart_clips_notice();
				}, 400, [ws]() { close_tour_notification(ws); }});
	push_tour_editor_open_step(state, ws);
	push_tour_editor_steps(*state, ws);
	push_tour_mixer_step(*state, ws);
}

// UI-02: sample clips in the tour's own temp folder (core/ui_tour_fixture.hpp).
void create_tour_samples(const std::shared_ptr<TourState> &state, PlayTapeWorkspace *workspace)
{
	const QString fixture_root = core::UiTourFixture::active_root();
	if (fixture_root.isEmpty()) return;
	const auto now = std::chrono::duration_cast<std::chrono::seconds>(
				 std::chrono::system_clock::now().time_since_epoch()).count();
	const QString art = qEnvironmentVariable("PLAYTAPE_UI_TOUR_ART"); // mockup pictures, dev only
	core::UiTourFixture::create_sample_clips(
		fixture_root, core::ClipExportService::find_ffmpeg_executable(),
		art.isEmpty() ? logic::tour_sample_clips() : logic::tour_design_clips(art.toStdString(), qEnvironmentVariable("PLAYTAPE_UI_TOUR_LOCALE").startsWith(QStringLiteral("en"))), now, true);
	for (const auto &clip : core::ClipIndexManager::instance().get_all_clips()) {
		if (clip.is_favorite) {
			state->editor_clip = QString::fromStdString(clip.file_path);
		}
	}
	workspace->refresh_clips_library();
}

void build_tour_steps(const std::shared_ptr<TourState> &state, QPointer<PlayTapeWorkspace> ws)
{
	push_tour_home_steps(state, ws);
	push_tour_player_steps(*state, ws);
	push_tour_studio_steps(state, ws);
	push_tour_settings_steps(state, ws);
	push_tour_notice_steps(state, ws);
	state->steps.push_back({"studio", [ws]() { if (ws) ws->switch_tab(WorkspaceTab::Studio); }});
}

} // namespace

void run_ui_tour(PlayTapeWorkspace *workspace, QMainWindow *main_window, const QString &out_dir)
{
	if (!workspace || !main_window) {
		return;
	}
	// QP-09: tour renders are silent (no audio device, no notification sounds),
	// whatever the production settings say. The process exits after the tour.
	NativeVideoPlayer::set_test_mode(true);
	core::NotificationManager::instance().set_test_mode(true);
	QDir().mkpath(out_dir);

	auto state = std::make_shared<TourState>();
	state->workspace = workspace;
	state->window = main_window;
	state->out_dir = QDir(out_dir).absolutePath();
	state->use_maximized_work_area = tour_use_maximized_area(main_window);
	if (state->use_maximized_work_area) {
		// Screenshot the real usable viewport at this scale, not oversized logical test windows.
		state->sizes = {main_window->screen()->availableGeometry().size()};
	} else {
		state->sizes = {QSize(960, 540), QSize(1024, 640), QSize(1280, 720), QSize(1440, 900), QSize(1920, 1080)}; // AP-08a: compact reflow guard; 960x540 is the window minimum
	}

	QPointer<PlayTapeWorkspace> ws = workspace;
	build_tour_steps(state, ws);

	create_tour_samples(state, workspace);

	Logger::info("UI tour: starting, output " + state->out_dir.toStdString());
	wait_for_samples(state, 80, [state]() {
		if (state->workspace) {
			state->workspace->refresh_clips_library();
		}
		next_step(state);
	});
}

} // namespace playtape::frontend
