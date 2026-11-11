#include "foundation_dock.hpp"
#include "../core/service_manager.hpp"
#include "../core/logger.hpp"
#include "../core/game_discovery_service.hpp"
#include "../core/replay_controller.hpp"
#include "../platform/windows/platform_win.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QScrollArea>
#include <QShowEvent>
#include <QHideEvent>
#include <QCoreApplication>
#include <QFileInfo>
#include <obs-module.h>

namespace playtape::frontend {

QString FoundationDockWidget::text(const char *key)
{
	const char *str = obs_module_text(key);
	return (str && *str) ? QString::fromUtf8(str) : QString::fromUtf8(key);
}

QString FoundationDockWidget::format_status_badge(bool active, const QString &active_text, const QString &inactive_text, const QString &active_color)
{
	if (active) {
		return QString(R"(<span style="color:%1; font-weight:bold;">● %2</span>)")
			.arg(active_color, active_text);
	}
	return QString(R"(<span style="color:#71717a;">○ %1</span>)").arg(inactive_text);
}

FoundationDockWidget::FoundationDockWidget(QWidget *parent)
	: QWidget(parent)
{
	setup_ui();
	apply_theme();

	timer_ = new QTimer(this);
	timer_->setInterval(1000);
	connect(timer_, &QTimer::timeout, this, &FoundationDockWidget::on_timer_tick);

	ObsFrontendGateway::instance().add_listener([this](enum obs_frontend_event /*event*/, const ObsStatusSnapshot &s) {
		QMetaObject::invokeMethod(this, [this, s]() {
			on_status_snapshot_updated(s);
		}, Qt::QueuedConnection);
	});

	GameDiscoveryService::instance().add_session_listener(this, [this](const GameSessionInfo &) {
		QMetaObject::invokeMethod(this, &FoundationDockWidget::on_game_session_updated, Qt::QueuedConnection);
	});

	ReplayController::instance().add_state_listener(this, [this](ReplayState, ReplayOwnership, const ReplayDiagnostics &) {
		QMetaObject::invokeMethod(this, &FoundationDockWidget::on_replay_state_updated, Qt::QueuedConnection);
	});

	refresh_data();
}

FoundationDockWidget::~FoundationDockWidget()
{
	ReplayController::instance().remove_state_listener(this);
	GameDiscoveryService::instance().remove_session_listener(this);
	if (timer_ && timer_->isActive()) {
		timer_->stop();
	}
}

void FoundationDockWidget::showEvent(QShowEvent *event)
{
	QWidget::showEvent(event);
	if (timer_ && !timer_->isActive()) {
		timer_->start();
	}
	refresh_data();
}

void FoundationDockWidget::hideEvent(QHideEvent *event)
{
	QWidget::hideEvent(event);
	if (timer_ && timer_->isActive()) {
		timer_->stop();
	}
}

bool FoundationDockWidget::event(QEvent *e)
{
	if (e->type() == (QEvent::User + QEvent::Close)) {
		if (timer_ && timer_->isActive()) {
			timer_->stop();
		}
	}
	return QWidget::event(e);
}

void FoundationDockWidget::setup_ui()
{
	auto *root_layout = new QVBoxLayout(this);
	root_layout->setContentsMargins(0, 0, 0, 0);
	root_layout->setSpacing(0);

	auto *scroll_area = new QScrollArea(this);
	scroll_area->setWidgetResizable(true);
	scroll_area->setFrameShape(QFrame::NoFrame);
	scroll_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

	auto *content_widget = new QWidget(scroll_area);
	auto *content_layout = new QVBoxLayout(content_widget);
	content_layout->setContentsMargins(14, 14, 14, 14);
	content_layout->setSpacing(12);

	// --- HEADER ---
	auto *header_frame = new QFrame(content_widget);
	header_frame->setObjectName("playtape_header");
	auto *header_layout = new QVBoxLayout(header_frame);
	header_layout->setContentsMargins(14, 12, 14, 12);
	header_layout->setSpacing(4);

	auto *title_row = new QHBoxLayout();
	title_row->setSpacing(8);

	auto *title_label = new QLabel("PLAYTAPE", header_frame);
	title_label->setObjectName("playtape_title");

	auto *badge_label = new QLabel(text("PlayTape.Foundation.Badge"), header_frame);
	badge_label->setObjectName("playtape_badge");

	title_row->addWidget(title_label);
	title_row->addWidget(badge_label);
	title_row->addStretch();

	auto *subtitle_label = new QLabel(text("PlayTape.Foundation.Subtitle"), header_frame);
	subtitle_label->setObjectName("playtape_subtitle");

	header_layout->addLayout(title_row);
	header_layout->addWidget(subtitle_label);
	content_layout->addWidget(header_frame);

	// --- SECTION 1: SYSTEM & RUNTIME ---
	auto *sys_widget = new QWidget();
	auto *sys_grid = new QGridLayout(sys_widget);
	sys_grid->setContentsMargins(10, 8, 10, 8);
	sys_grid->setHorizontalSpacing(16);
	sys_grid->setVerticalSpacing(8);

	auto *lbl_obs = new QLabel(text("PlayTape.Label.ObsVersion") + ":", sys_widget);
	lbl_obs->setObjectName("label_desc");
	obs_version_val_ = new QLabel("OBS Studio 33.0.1", sys_widget);
	obs_version_val_->setObjectName("label_val");

	auto *lbl_api = new QLabel(text("PlayTape.Label.FrontendApi") + ":", sys_widget);
	lbl_api->setObjectName("label_desc");
	frontend_api_val_ = new QLabel(sys_widget);
	frontend_api_val_->setObjectName("label_val");

	auto *lbl_mod = new QLabel(text("PlayTape.Label.ModuleStatus") + ":", sys_widget);
	lbl_mod->setObjectName("label_desc");
	module_status_val_ = new QLabel(sys_widget);
	module_status_val_->setObjectName("label_val");

	auto *lbl_os = new QLabel(text("PlayTape.Label.OsInfo") + ":", sys_widget);
	lbl_os->setObjectName("label_desc");
	os_info_val_ = new QLabel(sys_widget);
	os_info_val_->setObjectName("label_val");

	sys_grid->addWidget(lbl_obs, 0, 0);
	sys_grid->addWidget(obs_version_val_, 0, 1);
	sys_grid->addWidget(lbl_api, 1, 0);
	sys_grid->addWidget(frontend_api_val_, 1, 1);
	sys_grid->addWidget(lbl_mod, 2, 0);
	sys_grid->addWidget(module_status_val_, 2, 1);
	sys_grid->addWidget(lbl_os, 3, 0);
	sys_grid->addWidget(os_info_val_, 3, 1);

	content_layout->addWidget(create_section_card(text("PlayTape.Section.System"), sys_widget));

	// --- SECTION 2: GAME DISCOVERY (M1-B) ---
	auto *disc_widget = new QWidget();
	auto *disc_grid = new QGridLayout(disc_widget);
	disc_grid->setContentsMargins(10, 8, 10, 8);
	disc_grid->setHorizontalSpacing(16);
	disc_grid->setVerticalSpacing(8);

	auto *lbl_det = new QLabel(text("PlayTape.Label.DetectorStatus") + ":", disc_widget);
	lbl_det->setObjectName("label_desc");
	detector_status_val_ = new QLabel(disc_widget);
	detector_status_val_->setObjectName("label_val");

	auto *lbl_game = new QLabel(text("PlayTape.Label.DetectedGame") + ":", disc_widget);
	lbl_game->setObjectName("label_desc");
	game_title_val_ = new QLabel(disc_widget);
	game_title_val_->setObjectName("label_val");

	auto *lbl_src = new QLabel(text("PlayTape.Label.GameSource") + ":", disc_widget);
	lbl_src->setObjectName("label_desc");
	game_source_val_ = new QLabel(disc_widget);
	game_source_val_->setObjectName("label_val");

	auto *lbl_state = new QLabel(text("PlayTape.Label.SessionState") + ":", disc_widget);
	lbl_state->setObjectName("label_desc");
	game_state_val_ = new QLabel(disc_widget);
	game_state_val_->setObjectName("label_val");

	auto *lbl_dur = new QLabel(text("PlayTape.Label.SessionDuration") + ":", disc_widget);
	lbl_dur->setObjectName("label_desc");
	session_duration_val_ = new QLabel("00:00:00", disc_widget);
	session_duration_val_->setObjectName("label_val");

	auto *lbl_cand = new QLabel(text("PlayTape.Label.Candidate") + ":", disc_widget);
	lbl_cand->setObjectName("label_desc");
	candidate_val_ = new QLabel(disc_widget);
	candidate_val_->setObjectName("label_val");

	disc_grid->addWidget(lbl_det, 0, 0);
	disc_grid->addWidget(detector_status_val_, 0, 1);
	disc_grid->addWidget(lbl_game, 1, 0);
	disc_grid->addWidget(game_title_val_, 1, 1);
	disc_grid->addWidget(lbl_src, 2, 0);
	disc_grid->addWidget(game_source_val_, 2, 1);
	disc_grid->addWidget(lbl_state, 3, 0);
	disc_grid->addWidget(game_state_val_, 3, 1);
	disc_grid->addWidget(lbl_dur, 4, 0);
	disc_grid->addWidget(session_duration_val_, 4, 1);
	disc_grid->addWidget(lbl_cand, 5, 0);
	disc_grid->addWidget(candidate_val_, 5, 1);

	content_layout->addWidget(create_section_card(text("PlayTape.Section.GameDiscovery"), disc_widget));

	// --- SECTION 3: SMART REPLAY BUFFER (M1-C) ---
	auto *replay_widget = new QWidget();
	auto *replay_layout = new QVBoxLayout(replay_widget);
	replay_layout->setContentsMargins(10, 8, 10, 8);
	replay_layout->setSpacing(10);

	auto *replay_grid = new QGridLayout();
	replay_grid->setHorizontalSpacing(16);
	replay_grid->setVerticalSpacing(8);

	auto *lbl_auto = new QLabel(text("PlayTape.Label.AutoReplay") + ":", replay_widget);
	lbl_auto->setObjectName("label_desc");
	auto_replay_status_val_ = new QLabel(replay_widget);
	auto_replay_status_val_->setObjectName("label_val");

	auto *lbl_rstatus = new QLabel(text("PlayTape.Label.ReplayStatus") + ":", replay_widget);
	lbl_rstatus->setObjectName("label_desc");
	replay_status_val_ = new QLabel(replay_widget);
	replay_status_val_->setObjectName("label_val");

	auto *lbl_owner = new QLabel(text("PlayTape.Label.ReplayOwnership") + ":", replay_widget);
	lbl_owner->setObjectName("label_desc");
	replay_owner_val_ = new QLabel(replay_widget);
	replay_owner_val_->setObjectName("label_val");

	auto *lbl_len = new QLabel(text("PlayTape.Label.ReplayDuration") + ":", replay_widget);
	lbl_len->setObjectName("label_desc");
	replay_duration_val_ = new QLabel(replay_widget);
	replay_duration_val_->setObjectName("label_val");

	auto *lbl_cap = new QLabel(text("PlayTape.Label.CaptureSource") + ":", replay_widget);
	lbl_cap->setObjectName("label_desc");
	capture_source_val_ = new QLabel(replay_widget);
	capture_source_val_->setObjectName("label_val");

	auto *lbl_clip = new QLabel(text("PlayTape.Label.LastClip") + ":", replay_widget);
	lbl_clip->setObjectName("label_desc");
	last_clip_val_ = new QLabel(replay_widget);
	last_clip_val_->setObjectName("label_val");

	auto *lbl_diag = new QLabel(text("PlayTape.Label.ReplayDiagnostics") + ":", replay_widget);
	lbl_diag->setObjectName("label_desc");
	replay_diag_val_ = new QLabel(replay_widget);
	replay_diag_val_->setObjectName("label_val");

	replay_grid->addWidget(lbl_auto, 0, 0);
	replay_grid->addWidget(auto_replay_status_val_, 0, 1);
	replay_grid->addWidget(lbl_rstatus, 1, 0);
	replay_grid->addWidget(replay_status_val_, 1, 1);
	replay_grid->addWidget(lbl_owner, 2, 0);
	replay_grid->addWidget(replay_owner_val_, 2, 1);
	replay_grid->addWidget(lbl_len, 3, 0);
	replay_grid->addWidget(replay_duration_val_, 3, 1);
	replay_grid->addWidget(lbl_cap, 4, 0);
	replay_grid->addWidget(capture_source_val_, 4, 1);
	replay_grid->addWidget(lbl_clip, 5, 0);
	replay_grid->addWidget(last_clip_val_, 5, 1);
	replay_grid->addWidget(lbl_diag, 6, 0);
	replay_grid->addWidget(replay_diag_val_, 6, 1);

	replay_layout->addLayout(replay_grid);

	// Action buttons row
	auto *btn_layout = new QHBoxLayout();
	btn_layout->setSpacing(6);

	btn_toggle_auto_ = new QPushButton(text("PlayTape.Button.ToggleAuto"), replay_widget);
	btn_start_replay_ = new QPushButton(text("PlayTape.Button.StartReplay"), replay_widget);
	btn_stop_replay_ = new QPushButton(text("PlayTape.Button.StopReplay"), replay_widget);
	btn_save_clip_ = new QPushButton(text("PlayTape.Button.SaveClip"), replay_widget);
	btn_save_clip_->setObjectName("btn_save");

	connect(btn_toggle_auto_, &QPushButton::clicked, this, &FoundationDockWidget::on_toggle_auto_clicked);
	connect(btn_start_replay_, &QPushButton::clicked, this, &FoundationDockWidget::on_start_replay_clicked);
	connect(btn_stop_replay_, &QPushButton::clicked, this, &FoundationDockWidget::on_stop_replay_clicked);
	connect(btn_save_clip_, &QPushButton::clicked, this, &FoundationDockWidget::on_save_clip_clicked);

	btn_layout->addWidget(btn_toggle_auto_);
	btn_layout->addWidget(btn_start_replay_);
	btn_layout->addWidget(btn_stop_replay_);
	btn_layout->addWidget(btn_save_clip_);

	replay_layout->addLayout(btn_layout);

	content_layout->addWidget(create_section_card(text("PlayTape.Section.SmartReplay"), replay_widget));

	// --- SECTION 4: OUTPUT PIPELINES ---
	auto *out_widget = new QWidget();
	auto *out_grid = new QGridLayout(out_widget);
	out_grid->setContentsMargins(10, 8, 10, 8);
	out_grid->setHorizontalSpacing(16);
	out_grid->setVerticalSpacing(8);

	auto *lbl_rec = new QLabel(text("PlayTape.Label.Recording") + ":", out_widget);
	lbl_rec->setObjectName("label_desc");
	recording_val_ = new QLabel(out_widget);
	recording_val_->setObjectName("label_val");

	auto *lbl_rb = new QLabel(text("PlayTape.Label.ReplayBuffer") + ":", out_widget);
	lbl_rb->setObjectName("label_desc");
	replay_buffer_val_ = new QLabel(out_widget);
	replay_buffer_val_->setObjectName("label_val");

	auto *lbl_stream = new QLabel(text("PlayTape.Label.Streaming") + ":", out_widget);
	lbl_stream->setObjectName("label_desc");
	streaming_val_ = new QLabel(out_widget);
	streaming_val_->setObjectName("label_val");

	auto *lbl_vcam = new QLabel(text("PlayTape.Label.VirtualCam") + ":", out_widget);
	lbl_vcam->setObjectName("label_desc");
	virtualcam_val_ = new QLabel(out_widget);
	virtualcam_val_->setObjectName("label_val");

	out_grid->addWidget(lbl_rec, 0, 0);
	out_grid->addWidget(recording_val_, 0, 1);
	out_grid->addWidget(lbl_rb, 1, 0);
	out_grid->addWidget(replay_buffer_val_, 1, 1);
	out_grid->addWidget(lbl_stream, 2, 0);
	out_grid->addWidget(streaming_val_, 2, 1);
	out_grid->addWidget(lbl_vcam, 3, 0);
	out_grid->addWidget(virtualcam_val_, 3, 1);

	content_layout->addWidget(create_section_card(text("PlayTape.Section.Outputs"), out_widget));

	// --- SECTION 5: DIAGNOSTICS ---
	auto *diag_widget = new QWidget();
	auto *diag_grid = new QGridLayout(diag_widget);
	diag_grid->setContentsMargins(10, 8, 10, 8);
	diag_grid->setHorizontalSpacing(16);
	diag_grid->setVerticalSpacing(8);

	auto *lbl_up = new QLabel(text("PlayTape.Label.Uptime") + ":", diag_widget);
	lbl_up->setObjectName("label_desc");
	uptime_val_ = new QLabel("00:00:00", diag_widget);
	uptime_val_->setObjectName("label_val");

	auto *lbl_evt = new QLabel(text("PlayTape.Label.LastEvent") + ":", diag_widget);
	lbl_evt->setObjectName("label_desc");
	last_event_val_ = new QLabel(diag_widget);
	last_event_val_->setObjectName("label_val");

	diag_grid->addWidget(lbl_up, 0, 0);
	diag_grid->addWidget(uptime_val_, 0, 1);
	diag_grid->addWidget(lbl_evt, 1, 0);
	diag_grid->addWidget(last_event_val_, 1, 1);

	content_layout->addWidget(create_section_card(text("PlayTape.Section.Diagnostics"), diag_widget));

	content_layout->addStretch();
	scroll_area->setWidget(content_widget);
	root_layout->addWidget(scroll_area);
}

QFrame *FoundationDockWidget::create_section_card(const QString &title, QWidget *content_widget)
{
	auto *frame = new QFrame(this);
	frame->setObjectName("playtape_card");

	auto *layout = new QVBoxLayout(frame);
	layout->setContentsMargins(12, 10, 12, 10);
	layout->setSpacing(6);

	auto *title_label = new QLabel(title, frame);
	title_label->setObjectName("section_title");

	layout->addWidget(title_label);
	layout->addWidget(content_widget);

	return frame;
}

void FoundationDockWidget::apply_theme()
{
	setStyleSheet(R"(
		QWidget {
			background-color: #16171a;
			color: #e2e4e9;
			font-family: "Segoe UI", -apple-system, BlinkMacSystemFont, Roboto, sans-serif;
			font-size: 12px;
		}
		QScrollArea {
			background-color: transparent;
			border: none;
		}
		QFrame#playtape_header {
			background-color: #1e2025;
			border: 1px solid #2d3139;
			border-left: 3px solid #00d2c4;
			border-radius: 6px;
		}
		QLabel#playtape_title {
			font-size: 15px;
			font-weight: 800;
			letter-spacing: 1px;
			color: #ffffff;
		}
		QLabel#playtape_badge {
			background-color: #0d3835;
			color: #00d2c4;
			font-size: 10px;
			font-weight: bold;
			padding: 2px 7px;
			border-radius: 4px;
			border: 1px solid #008f85;
		}
		QLabel#playtape_subtitle {
			font-size: 11px;
			color: #8b92a0;
		}
		QFrame#playtape_card {
			background-color: #1e2025;
			border: 1px solid #2b2f38;
			border-radius: 6px;
		}
		QLabel#section_title {
			font-size: 10px;
			font-weight: 700;
			letter-spacing: 0.8px;
			color: #00d2c4;
			text-transform: uppercase;
			padding-bottom: 2px;
			border-bottom: 1px solid #282c35;
		}
		QLabel#label_desc {
			color: #9299a8;
			font-weight: 500;
		}
		QLabel#label_val {
			color: #f3f4f6;
			font-family: "Consolas", "Segoe UI", monospace;
			font-size: 11px;
		}
		QPushButton {
			background-color: #272a30;
			color: #e2e4e9;
			border: 1px solid #3d424e;
			border-radius: 4px;
			padding: 5px 8px;
			font-weight: 600;
			font-size: 11px;
		}
		QPushButton:hover {
			background-color: #32373f;
			border-color: #00d2c4;
		}
		QPushButton:pressed {
			background-color: #1a1c20;
		}
		QPushButton:disabled {
			background-color: #1a1c20;
			color: #555b66;
			border-color: #25282f;
		}
		QPushButton#btn_save {
			background-color: #0d3835;
			color: #00d2c4;
			border: 1px solid #008f85;
		}
		QPushButton#btn_save:hover {
			background-color: #124d49;
			border-color: #00f2e2;
		}
	)");
}

void FoundationDockWidget::refresh_data()
{
	ObsStatusSnapshot snapshot = ObsFrontendGateway::instance().get_status_snapshot();
	on_status_snapshot_updated(snapshot);
	update_discovery_ui();
	update_replay_ui();
	on_timer_tick();
}

void FoundationDockWidget::on_timer_tick()
{
	if (uptime_val_) {
		std::string formatted = ServiceManager::instance().uptime_formatted();
		uptime_val_->setText(QString::fromStdString(formatted));
	}

	if (session_duration_val_) {
		auto session = GameDiscoveryService::instance().current_session();
		if (session.has_active_game() || session.state == GameSessionState::GameExited) {
			session_duration_val_->setText(QString::fromStdString(session.duration_formatted()));
		} else {
			session_duration_val_->setText("00:00:00");
		}
	}
}

void FoundationDockWidget::on_game_session_updated()
{
	update_discovery_ui();
	update_replay_ui();
}

void FoundationDockWidget::on_replay_state_updated()
{
	update_replay_ui();
}

void FoundationDockWidget::on_toggle_auto_clicked()
{
	ReplayController::instance().toggle_auto_replay();
}

void FoundationDockWidget::on_start_replay_clicked()
{
	ReplayController::instance().start_replay(ReplayOwnership::PlayTapeManual);
}

void FoundationDockWidget::on_stop_replay_clicked()
{
	ReplayController::instance().stop_replay(true);
}

void FoundationDockWidget::on_save_clip_clicked()
{
	ReplayController::instance().save_replay("ui_button");
}

void FoundationDockWidget::update_discovery_ui()
{
	auto &discovery = GameDiscoveryService::instance();
	bool is_active = discovery.is_initialized();

	if (detector_status_val_) {
		if (is_active) {
			size_t total = discovery.catalog().total_game_count();
			detector_status_val_->setText(
				QString(R"(<span style="color:#00d2c4; font-weight:bold;">● %1</span> <span style="color:#8b92a0;">(%2 catalog)</span>)")
					.arg(text("PlayTape.Status.Active"), QString::number(total))
			);
		} else {
			detector_status_val_->setText(
				format_status_badge(false, text("PlayTape.Status.Active"), text("PlayTape.Status.Inactive"))
			);
		}
	}

	auto session = discovery.current_session();
	auto candidate = discovery.current_candidate();

	if (game_title_val_) {
		if (session.has_active_game() || session.state == GameSessionState::GameExited) {
			game_title_val_->setText(QString::fromStdString(session.identity.game_name));
		} else {
			game_title_val_->setText(text("PlayTape.Status.None"));
		}
	}

	if (game_source_val_) {
		if (session.has_active_game() || session.state == GameSessionState::GameExited) {
			game_source_val_->setText(text(game_source_to_locale_key(session.identity.source)));
		} else {
			game_source_val_->setText(text("PlayTape.GameSource.None"));
		}
	}

	if (game_state_val_) {
		switch (session.state) {
		case GameSessionState::GameRunningForeground:
			game_state_val_->setText(QString(R"(<span style="color:#22c55e; font-weight:bold;">● PID %1 (%2)</span>)")
				.arg(QString::number(session.identity.pid), text("PlayTape.SessionState.Foreground")));
			break;
		case GameSessionState::GameRunningBackground:
			game_state_val_->setText(QString(R"(<span style="color:#f59e0b; font-weight:bold;">● PID %1 (%2)</span>)")
				.arg(QString::number(session.identity.pid), text("PlayTape.SessionState.Background")));
			break;
		case GameSessionState::GameExited:
			game_state_val_->setText(QString(R"(<span style="color:#ef4444; font-weight:bold;">○ PID %1 (%2)</span>)")
				.arg(QString::number(session.identity.pid), text("PlayTape.SessionState.Exited")));
			break;
		case GameSessionState::Candidate:
			game_state_val_->setText(QString(R"(<span style="color:#38bdf8; font-weight:bold;">? PID %1 (%2)</span>)")
				.arg(QString::number(session.identity.pid), text("PlayTape.SessionState.Candidate")));
			break;
		case GameSessionState::DetectionUnavailable:
			game_state_val_->setText(QString(R"(<span style="color:#dc2626;">✕ %1</span>)")
				.arg(text("PlayTape.SessionState.Unavailable")));
			break;
		case GameSessionState::NotRunning:
		default:
			game_state_val_->setText(QString(R"(<span style="color:#71717a;">○ %1</span>)")
				.arg(text("PlayTape.SessionState.NotRunning")));
			break;
		}
	}

	if (session_duration_val_) {
		if (session.has_active_game() || session.state == GameSessionState::GameExited) {
			session_duration_val_->setText(QString::fromStdString(session.duration_formatted()));
		} else {
			session_duration_val_->setText("00:00:00");
		}
	}

	if (candidate_val_) {
		if (candidate.is_valid()) {
			candidate_val_->setText(QString("%1 (PID %2)")
				.arg(QString::fromStdString(candidate.game_name), QString::number(candidate.pid)));
		} else {
			candidate_val_->setText(text("PlayTape.Status.None"));
		}
	}
}

void FoundationDockWidget::update_replay_ui()
{
	auto &rc = ReplayController::instance();
	ReplayState state = rc.state();
	ReplayOwnership owner = rc.ownership();
	ReplayDiagnostics diag = rc.diagnostics();
	SavedClipInfo clip = rc.last_saved_clip();
	bool auto_enabled = rc.is_auto_replay_enabled();

	if (auto_replay_status_val_) {
		auto_replay_status_val_->setText(
			format_status_badge(auto_enabled, text("PlayTape.Status.Active"), text("PlayTape.Status.Inactive"), "#00d2c4")
		);
	}

	if (replay_status_val_) {
		switch (state) {
		case ReplayState::Buffering:
			replay_status_val_->setText(QString(R"(<span style="color:#22c55e; font-weight:bold;">● %1</span>)")
				.arg(text("PlayTape.ReplayState.Buffering")));
			break;
		case ReplayState::Starting:
			replay_status_val_->setText(QString(R"(<span style="color:#00d2c4; font-weight:bold;">⏳ %1</span>)")
				.arg(text("PlayTape.ReplayState.Starting")));
			break;
		case ReplayState::Saving:
			replay_status_val_->setText(QString(R"(<span style="color:#38bdf8; font-weight:bold;">💾 %1</span>)")
				.arg(text("PlayTape.ReplayState.Saving")));
			break;
		case ReplayState::Stopping:
			replay_status_val_->setText(QString(R"(<span style="color:#f59e0b; font-weight:bold;">⏳ %1</span>)")
				.arg(text("PlayTape.ReplayState.Stopping")));
			break;
		case ReplayState::ExternallyControlled:
			replay_status_val_->setText(QString(R"(<span style="color:#a855f7; font-weight:bold;">● %1</span>)")
				.arg(text("PlayTape.ReplayState.ExternallyControlled")));
			break;
		case ReplayState::Error:
			replay_status_val_->setText(QString(R"(<span style="color:#ef4444; font-weight:bold;">✕ %1</span>)")
				.arg(text("PlayTape.ReplayState.Error")));
			break;
		case ReplayState::Idle:
			replay_status_val_->setText(QString(R"(<span style="color:#9299a8;">○ %1</span>)")
				.arg(text("PlayTape.ReplayState.Idle")));
			break;
		case ReplayState::Disabled:
		default:
			replay_status_val_->setText(QString(R"(<span style="color:#71717a;">○ %1</span>)")
				.arg(text("PlayTape.ReplayState.Disabled")));
			break;
		}
	}

	if (replay_owner_val_) {
		replay_owner_val_->setText(text(replay_ownership_to_locale_key(owner)));
	}

	if (replay_duration_val_) {
		if (diag.obs_replay_buffer_configured && diag.obs_configured_duration_sec > 0) {
			replay_duration_val_->setText(QString("%1 s").arg(diag.obs_configured_duration_sec));
		} else {
			replay_duration_val_->setText(QString(R"(<span style="color:#f59e0b;">%1</span>)").arg(text("PlayTape.Status.Warning")));
		}
	}

	if (capture_source_val_) {
		capture_source_val_->setText(text(capture_source_status_to_locale_key(diag.capture_status)));
	}

	if (last_clip_val_) {
		if (clip.exists && !clip.path.empty()) {
			QFileInfo fi(QString::fromStdString(clip.path));
			uint64_t kb = clip.file_size_bytes / 1024;
			last_clip_val_->setText(QString("%1 (%2 KB)").arg(fi.fileName(), QString::number(kb)));
		} else {
			last_clip_val_->setText(text("PlayTape.Status.None"));
		}
	}

	if (replay_diag_val_) {
		if (!diag.last_error.empty()) {
			replay_diag_val_->setText(QString(R"(<span style="color:#ef4444; font-weight:bold;">✕ %1</span>)")
				.arg(QString::fromStdString(diag.last_error)));
		} else if (!diag.last_warning.empty()) {
			replay_diag_val_->setText(QString(R"(<span style="color:#f59e0b;">⚠ %1</span>)")
				.arg(QString::fromStdString(diag.last_warning)));
		} else {
			replay_diag_val_->setText(QString(R"(<span style="color:#22c55e;">✓ %1</span>)")
				.arg(text("PlayTape.Status.Ready")));
		}
	}

	// Dynamic button state update
	if (btn_toggle_auto_) {
		btn_toggle_auto_->setText(auto_enabled ? "Auto: ON" : "Auto: OFF");
	}

	if (btn_start_replay_) {
		btn_start_replay_->setEnabled(state == ReplayState::Idle || state == ReplayState::Disabled || state == ReplayState::Error);
	}

	if (btn_stop_replay_) {
		btn_stop_replay_->setEnabled(state == ReplayState::Buffering || state == ReplayState::ExternallyControlled || state == ReplayState::Starting);
	}

	if (btn_save_clip_) {
		btn_save_clip_->setEnabled(state == ReplayState::Buffering || state == ReplayState::ExternallyControlled);
	}
}

void FoundationDockWidget::on_status_snapshot_updated(const ObsStatusSnapshot &s)
{
	if (obs_version_val_) {
		obs_version_val_->setText(QString::fromStdString(s.obs_version));
	}

	if (frontend_api_val_) {
		frontend_api_val_->setText(format_status_badge(s.frontend_connected, text("PlayTape.Status.Connected"), text("PlayTape.Status.None"), "#22c55e"));
	}

	if (module_status_val_) {
		bool mod_ok = ServiceManager::instance().is_initialized();
		module_status_val_->setText(format_status_badge(mod_ok, text("PlayTape.Status.Running"), text("PlayTape.Status.Inactive"), "#00d2c4"));
	}

	if (os_info_val_) {
		auto sys = platform::PlatformWin::get_system_info();
		os_info_val_->setText(QString("%1 (Build %2)")
			.arg(QString::fromStdString(sys.os_name), QString::fromStdString(sys.build_number)));
	}

	if (recording_val_) {
		if (s.recording_active) {
			if (s.recording_paused) {
				recording_val_->setText(QString(R"(<span style="color:#f59e0b; font-weight:bold;">⏸ %1</span>)")
					.arg(text("PlayTape.Status.Paused")));
			} else {
				recording_val_->setText(QString(R"(<span style="color:#ef4444; font-weight:bold;">● %1</span>)")
					.arg(text("PlayTape.Status.Active")));
			}
		} else {
			recording_val_->setText(format_status_badge(false, text("PlayTape.Status.Active"), text("PlayTape.Status.Inactive")));
		}
	}

	if (replay_buffer_val_) {
		replay_buffer_val_->setText(format_status_badge(s.replay_buffer_active, text("PlayTape.Status.Active"), text("PlayTape.Status.Inactive"), "#00d2c4"));
	}

	if (streaming_val_) {
		streaming_val_->setText(format_status_badge(s.streaming_active, text("PlayTape.Status.Active"), text("PlayTape.Status.Inactive"), "#a855f7"));
	}

	if (virtualcam_val_) {
		virtualcam_val_->setText(format_status_badge(s.virtualcam_active, text("PlayTape.Status.Active"), text("PlayTape.Status.Inactive"), "#3b82f6"));
	}

	if (last_event_val_) {
		if (s.last_event_name.empty() || s.last_event_name == "None") {
			last_event_val_->setText(text("PlayTape.Status.None"));
		} else {
			last_event_val_->setText(QString("%1 (%2)")
				.arg(QString::fromStdString(s.last_event_name), QString::fromStdString(s.last_event_time)));
		}
	}
}

} // namespace playtape::frontend
