#include "tray_manager.hpp"
#include "playtape_workspace.hpp"
#include "clip_editor_widget.hpp"
#include "tr_text.hpp"
#include "../core/logger.hpp"
#include "../core/config.hpp"
#include "../core/replay_controller.hpp"
#include "../core/service_manager.hpp"
#include "../core/game_discovery_service.hpp"
#include "../core/clip_index_manager.hpp"
#include "../core/hotkey_manager.hpp"
#include <QApplication>
#include <QDesktopServices>
#include <QUrl>
#include <QCloseEvent>
#include <QFileInfo>
#include <QTimer>

namespace playtape::frontend {

TrayManager &TrayManager::instance()
{
	static TrayManager s_instance;
	return s_instance;
}

TrayManager::TrayManager()
	: QObject(nullptr)
{
	m_taskbar_created_msg = RegisterWindowMessageW(L"TaskbarCreated");
}

TrayManager::~TrayManager()
{
	teardown();
}

bool TrayManager::initialize(QMainWindow *mainWindow)
{
	if (m_initialized) {
		return true;
	}

	if (!mainWindow) {
		Logger::error("TrayManager::initialize: mainWindow is null.");
		return false;
	}

	m_main_window = mainWindow;
	m_main_window->installEventFilter(this);
	qApp->installNativeEventFilter(this);

	create_tray_icon();
	create_tray_menu();

	m_initialized = true;
	Logger::info("TrayManager initialized successfully with native system tray.");
	return true;
}

void TrayManager::teardown()
{
	if (!m_initialized) {
		return;
	}

	qApp->removeNativeEventFilter(this);

	if (m_main_window) {
		m_main_window->removeEventFilter(this);
		m_main_window = nullptr;
	}

	if (m_tray_icon) {
		m_tray_icon->hide();
		delete m_tray_icon;
		m_tray_icon = nullptr;
	}

	m_initialized = false;
	m_hidden_to_tray = false;
	m_is_quitting = false;
	Logger::info("TrayManager torn down cleanly.");
}

void TrayManager::create_tray_icon()
{
	QIcon icon(":/res/images/playtape.png");
	if (icon.isNull()) {
		icon = qApp->windowIcon();
	}

	m_tray_icon = new QSystemTrayIcon(icon, this);
	m_tray_icon->setToolTip("PlayTape — Replay & Clipping");

	connect(m_tray_icon, &QSystemTrayIcon::activated, this, &TrayManager::on_tray_activated);
	m_tray_icon->show();
}

void TrayManager::apply_menu_styling()
{
	if (!m_tray_menu) {
		return;
	}

	m_tray_menu->setStyleSheet(
		"QMenu {"
		"  background-color: #171C27;"
		"  color: #F3F5FC;"
		"  border: 1px solid #303B4C;"
		"  border-radius: 8px;"
		"  padding: 6px 4px;"
		"  font-family: 'Segoe UI Variable Display', 'Segoe UI', sans-serif;"
		"  font-size: 13px;"
		"}"
		"QMenu::item {"
		"  padding: 6px 24px 6px 12px;"
		"  border-radius: 4px;"
		"}"
		"QMenu::item:selected {"
		"  background-color: #8178FF;"
		"  color: #FFFFFF;"
		"}"
		"QMenu::item:disabled {"
		"  color: #8390A5;"
		"  background-color: transparent;"
		"}"
		"QMenu::separator {"
		"  height: 1px;"
		"  background-color: #2B3545;"
		"  margin: 4px 6px;"
		"}"
	);
}

void TrayManager::create_tray_menu()
{
	m_tray_menu = new QMenu();
	apply_menu_styling();

	m_action_toggle_window = m_tray_menu->addAction(tr_text("PlayTape.Tray.Open", "Otwórz PlayTape"), this, &TrayManager::on_action_open_triggered);
	QFont boldFont = m_action_toggle_window->font();
	boldFont.setBold(true);
	m_action_toggle_window->setFont(boldFont);

	m_tray_menu->addSeparator();

	m_action_replay_status = m_tray_menu->addAction(tr_text("PlayTape.Tray.ReplayChecking", "Replay: Sprawdzanie..."));
	m_action_replay_status->setEnabled(false);

	m_action_active_game = m_tray_menu->addAction(tr_text("PlayTape.Tray.GameNone", "Gra: Brak"));
	m_action_active_game->setEnabled(false);

	m_tray_menu->addSeparator();

	m_action_save_replay = m_tray_menu->addAction(tr_text("PlayTape.Tray.Save", "Zapisz powtórkę"), this, &TrayManager::on_action_save_replay_triggered);
	m_action_toggle_replay = m_tray_menu->addAction(tr_text("PlayTape.Tray.StartBuffer", "Włącz Replay Buffer"), this, &TrayManager::on_action_toggle_replay_triggered);

	m_tray_menu->addSeparator();

	m_action_open_last_clip = m_tray_menu->addAction(tr_text("PlayTape.Tray.OpenLastClip", "Otwórz ostatni klip"), this, &TrayManager::on_action_open_last_clip_triggered);
	m_action_open_recordings = m_tray_menu->addAction(tr_text("PlayTape.Tray.OpenFolder", "Otwórz folder nagrań"), this, &TrayManager::on_action_open_recordings_folder_triggered);
	m_action_settings = m_tray_menu->addAction(tr_text("PlayTape.Tray.Settings", "Ustawienia"), this, &TrayManager::on_action_settings_triggered);

	m_tray_menu->addSeparator();

	m_action_exit = m_tray_menu->addAction(tr_text("PlayTape.Tray.Exit", "Zakończ PlayTape"), this, &TrayManager::on_action_exit_triggered);

	m_tray_icon->setContextMenu(m_tray_menu);
	connect(m_tray_menu, &QMenu::aboutToShow, this, &TrayManager::update_menu_state);
}

void TrayManager::update_menu_state()
{
	bool is_visible = m_main_window && m_main_window->isVisible() && !m_main_window->isMinimized();
	if (m_action_toggle_window) {
		m_action_toggle_window->setText(is_visible ? tr_text("PlayTape.Tray.Hide", "Ukryj PlayTape") : tr_text("PlayTape.Tray.Open", "Otwórz PlayTape"));
	}

	// Update Replay status
	auto replay_state = playtape::ReplayController::instance().state();
	bool is_buffering = (replay_state == playtape::ReplayState::Buffering);

	if (m_action_replay_status) {
		QString status_str;
		switch (replay_state) {
		case playtape::ReplayState::Buffering:
			status_str = tr_text("PlayTape.Tray.BufferActive", "Replay Buffer: Aktywny");
			break;
		case playtape::ReplayState::Saving:
			status_str = tr_text("PlayTape.Tray.BufferSaving", "Replay Buffer: Zapisywanie klipu...");
			break;
		case playtape::ReplayState::Stopping:
			status_str = tr_text("PlayTape.Tray.BufferStopping", "Replay Buffer: Zatrzymywanie...");
			break;
		case playtape::ReplayState::Error:
			status_str = tr_text("PlayTape.Tray.BufferError", "Replay Buffer: Błąd");
			break;
		case playtape::ReplayState::Idle:
		default:
			status_str = tr_text("PlayTape.Tray.BufferReady", "Replay Buffer: Gotowy");
			break;
		}
		m_action_replay_status->setText(status_str);
	}

	// Update Active Game
	if (m_action_active_game) {
		auto session = playtape::ServiceManager::instance().discovery_service().current_session();
		if (session.has_active_game()) {
			std::string name = session.identity.game_name.empty() ? session.identity.exe_name : session.identity.game_name;
			m_action_active_game->setText(tr_text("PlayTape.Tray.Game", "Gra: %1").arg(QString::fromStdString(name)));
		} else {
			m_action_active_game->setText(tr_text("PlayTape.Tray.NoGame", "Gra: Brak aktywnej gry"));
		}
	}

	if (m_action_save_replay) {
		m_action_save_replay->setEnabled(is_buffering);
		std::string hk = playtape::core::HotkeyManager::instance().get_hotkey_combo(playtape::core::PlayTapeHotkeyId::SaveReplay);
		if (!hk.empty()) {
			m_action_save_replay->setText(tr_text("PlayTape.Tray.SaveKey", "Zapisz powtórkę (%1)").arg(QString::fromStdString(hk)));
		} else {
			m_action_save_replay->setText(tr_text("PlayTape.Tray.Save", "Zapisz powtórkę"));
		}
	}

	if (m_action_toggle_replay) {
		m_action_toggle_replay->setText(is_buffering ? tr_text("PlayTape.Tray.StopBuffer", "Wyłącz Replay Buffer") : tr_text("PlayTape.Tray.StartBuffer", "Włącz Replay Buffer"));
	}

	// Check if any clip exists for "Open last clip"
	if (m_action_open_last_clip) {
		auto clips = playtape::core::ClipIndexManager::instance().get_all_clips();
		m_action_open_last_clip->setEnabled(!clips.empty());
	}
}

void TrayManager::on_tray_activated(QSystemTrayIcon::ActivationReason reason)
{
	if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
		toggle_visibility();
	}
}

void TrayManager::toggle_visibility()
{
	if (!m_main_window) {
		return;
	}

	if (m_main_window->isVisible() && !m_main_window->isMinimized()) {
		hide_to_tray();
	} else {
		restore_from_tray();
	}
}

void TrayManager::hide_to_tray()
{
	if (!m_main_window) {
		return;
	}

	m_main_window->hide();
	m_hidden_to_tray = true;
	emit window_hidden();

	Logger::info("PlayTape minimized to system tray.");

	// First time hint
	auto &cfg = Config::instance().data();
	if (!cfg.close_action_prompted && m_tray_icon && m_tray_icon->isVisible()) {
		m_tray_icon->showMessage(
			tr_text("PlayTape.Tray.MinimizedTitle", "PlayTape działa w tle"),
			tr_text("PlayTape.Tray.MinimizedText", "Aplikacja została zminimalizowana do zasobnika systemowego. Kliknij ikonę, aby przywrócić okno."),
			QSystemTrayIcon::Information,
			4000
		);
		cfg.close_action_prompted = true;
		Config::instance().save();
	}
}

void TrayManager::restore_from_tray()
{
	if (!m_main_window) {
		return;
	}

	m_main_window->showNormal();
	m_main_window->activateWindow();
	m_main_window->raise();

	HWND hwnd = reinterpret_cast<HWND>(m_main_window->winId());
	if (hwnd) {
		ShowWindow(hwnd, SW_RESTORE);
		SetForegroundWindow(hwnd);
	}

	m_hidden_to_tray = false;
	emit window_restored();

	Logger::info("PlayTape restored from system tray.");
}

void TrayManager::request_exit()
{
	m_is_quitting = true;
	if (m_main_window) {
		Logger::info("TrayManager: Clean application shutdown requested from tray.");
		m_main_window->close();
		// Watchdog fallback only: if closeEvent hangs for > 8 seconds, force quit
		QTimer::singleShot(8000, []() {
			if (qApp) {
				Logger::warning("TrayManager: Window close timed out after 8s, initiating fallback quit.");
				qApp->quit();
			}
		});
	} else if (qApp) {
		qApp->quit();
	}
}

bool TrayManager::eventFilter(QObject *watched, QEvent *event)
{
	if (watched == m_main_window) {
		if (event->type() == QEvent::WindowStateChange) {
			if (m_main_window->isMinimized()) {
				// Titlebar minimize button clicked: hide window completely so it disappears from taskbar
				if (Config::instance().data().minimize_to_tray_on_close && !m_is_quitting) {
					QTimer::singleShot(0, this, [this]() {
						if (m_main_window && m_main_window->isMinimized()) {
							hide_to_tray();
						}
					});
				}
			}
		} else if (event->type() == QEvent::Close) {
			// If user clicked 'X' and minimize to tray is enabled, hide to tray instead of quitting
			if (Config::instance().data().minimize_to_tray_on_close && !m_is_quitting) {
				auto *closeEvent = static_cast<QCloseEvent *>(event);
				closeEvent->ignore();
				hide_to_tray();
				return true; // handled!
			}
		}
	}
	return QObject::eventFilter(watched, event);
}

bool TrayManager::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *)
{
	if (eventType == "windows_generic_MSG" || eventType == "windows_dispatcher_MSG") {
		const auto *msg = static_cast<const MSG *>(message);
		if (msg && msg->message == m_taskbar_created_msg) {
			Logger::info("TrayManager: TaskbarCreated broadcast received (Explorer restarted). Re-registering tray icon.");
			if (m_tray_icon) {
				m_tray_icon->hide();
				m_tray_icon->show();
			}
		}
	}
	return false;
}

void TrayManager::on_action_open_triggered()
{
	toggle_visibility();
}

void TrayManager::on_action_save_replay_triggered()
{
	Logger::info("TrayManager: Save Replay action triggered from tray.");
	playtape::ReplayController::instance().save_replay("tray");
}

void TrayManager::on_action_toggle_replay_triggered()
{
	Logger::info("TrayManager: Toggle Replay action triggered from tray.");
	if (playtape::ReplayController::instance().state() == playtape::ReplayState::Buffering) {
		playtape::ReplayController::instance().stop_replay(true);
	} else {
		playtape::ReplayController::instance().start_replay(playtape::ReplayOwnership::PlayTapeManual);
	}
}

void TrayManager::on_action_open_last_clip_triggered()
{
	auto clips = playtape::core::ClipIndexManager::instance().get_all_clips();
	if (clips.empty()) {
		return;
	}

	restore_from_tray();

	if (PlayTapeWorkspace::instance()) {
		PlayTapeWorkspace::instance()->switch_to_tab(1); // Tab 1: Clips Library
		std::string path = clips[0].file_path;
		if (PlayTapeWorkspace::instance()->clip_editor()) {
			PlayTapeWorkspace::instance()->clip_editor()->load_clip(QString::fromStdString(path));
			PlayTapeWorkspace::instance()->switch_to_tab(1);
		}
	}
}

void TrayManager::on_action_open_recordings_folder_triggered()
{
	std::string path = Config::instance().data().recordings_path;
	if (path.empty()) {
		return;
	}
	QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(path)));
}

void TrayManager::on_action_settings_triggered()
{
	restore_from_tray();
	if (PlayTapeWorkspace::instance()) {
		PlayTapeWorkspace::instance()->switch_to_tab(3); // Tab 3: Settings
	}
}

void TrayManager::on_action_exit_triggered()
{
	request_exit();
}

} // namespace playtape::frontend
