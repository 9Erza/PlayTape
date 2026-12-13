#include "frontend/views/games_view.hpp"

#include "core/config.hpp"
#include "core/encoder_manager.hpp"
#include "core/game_profile_manager.hpp"
#include "core/hotkey_manager.hpp"
#include "core/recording_diagnostics.hpp"
#include "core/replay_controller.hpp"
#include "core/service_manager.hpp"
#include "frontend/encoder_label.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/pt_style.hpp"
#include "frontend/replay_status_text.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/views/recent_clip_card.hpp"
#include "playtape/logic/encoder_selection.hpp"

#include <obs-frontend-api.h>
#include <util/config-file.h>

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

class ReplayRuler final : public QWidget {
public:
	explicit ReplayRuler(QWidget *parent) : QWidget(parent)
	{
		setFixedHeight(24);
	}

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter painter(this);
		const int mid = height() / 2;
		const int right = width() - 2;
		painter.setPen(QColor("#675483"));
		painter.drawLine(1, mid, right, mid);
		constexpr int intervals = 24;
		for (int tick = 0; tick <= intervals; ++tick) {
			const int x = 1 + (right - 1) * tick / intervals;
			const bool quarter = tick % 6 == 0;
			painter.setPen(quarter ? QColor("#BEA8EE") : QColor("#66547C"));
			const int half_height = quarter ? 8 : 3;
			painter.drawLine(x, mid - half_height, x, mid + half_height);
		}
	}
};

struct OutputVideo {
	uint32_t width = 1920;
	uint32_t height = 1080;
	uint32_t fps = 60;
};

uint32_t profile_video_value(config_t *profile, const char *name, uint32_t fallback)
{
	const auto value = static_cast<uint32_t>(config_get_uint(profile, "Video", name));
	return value > 0 ? value : fallback;
}

OutputVideo output_video()
{
	OutputVideo video;
	if (config_t *profile = obs_frontend_get_profile_config()) {
		video.width = profile_video_value(profile, "OutputCX", video.width);
		video.height = profile_video_value(profile, "OutputCY", video.height);
		video.fps = profile_video_value(profile, "FPSCommon", video.fps);
	}
	return video;
}

// " (scaled from 2560x1440: 0.75x)", or nothing when the source matches the output.
QString scaling_note(const OutputVideo &video)
{
	const auto status = ServiceManager::instance().capture_manager().status();
	const bool known = status.width > 0 && status.height > 0;
	const bool same = status.width == video.width && status.height == video.height;
	if (!known || same) {
		return QString();
	}
	const float factor = static_cast<float>(video.width) / static_cast<float>(status.width);
	return tr_text("PlayTape.Games.Scaling", " (Skalowanie ze źródła %1x%2: %3x)")
		.arg(status.width)
		.arg(status.height)
		.arg(QString::number(factor, 'f', 2));
}

QString gpu_name()
{
	return QString::fromStdString(logic::short_gpu_name(EncoderManager::instance().get_primary_gpu_name()));
}

QPushButton *make_chip(QWidget *parent, const char *name)
{
	auto *chip = new QPushButton(parent);
	chip->setObjectName(name);
	chip->setProperty("class", "PlayTapeChip");
	chip->setCursor(Qt::PointingHandCursor);
	return chip;
}

// Banner colours by capture state: green while capturing, red on failure, amber otherwise.
struct BannerLook {
	const char *text;
	const char *frame;
};

BannerLook banner_look(core::CaptureState state)
{
	if (state == core::CaptureState::Capturing)
		return {"font-size: 13px; font-weight: 600; color: #35D5A1;",
			"#PlayTapeCaptureBanner { background-color: #142219; border: 1px solid #22c55e; border-radius: 6px; padding: 10px; }"};
	if (state == core::CaptureState::CaptureFailed)
		return {"font-size: 13px; font-weight: 600; color: #f87171;",
			"#PlayTapeCaptureBanner { background-color: #241416; border: 1px solid #ef4444; border-radius: 6px; padding: 10px; }"};
	return {"font-size: 13px; font-weight: 600; color: #facc15;",
		"#PlayTapeCaptureBanner { background-color: #141720; border: 1px solid #282f3e; border-radius: 6px; padding: 10px; }"};
}

// Combo index of the capture method named in the status text: 1 window, 2 display, 0 automatic.
int method_index_for(const QString &details)
{
	if (details.contains("Window") || details.contains("WGC")) return 1;
	if (details.contains("Display") || details.contains("Ekran")) return 2;
	return 0;
}

bool can_start_replay(ReplayState state)
{
	return state == ReplayState::Disabled || state == ReplayState::Idle || state == ReplayState::Error;
}

} // namespace

GamesView::GamesView(QWidget *parent) : QWidget(parent)
{
	setObjectName("PlayTapeGamesView");
	setAttribute(Qt::WA_StyledBackground, true);
	auto *outer_layout = new QVBoxLayout(this);
	outer_layout->setContentsMargins(24, 24, 24, 20);

	auto *scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setStyleSheet("QScrollArea, QWidget#qt_scrollarea_viewport { background: transparent; border: none; }");

	auto *content = new QWidget();
	content->setMaximumWidth(1440);
	auto *layout = new QVBoxLayout(content);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(16);

	auto *overview = new QGridLayout();
	overview->setSpacing(16);
	overview->setColumnStretch(0, 1);
	overview->setColumnStretch(1, 1);
	auto *capture = new QFrame(content);
	capture->setObjectName("PlayTapeCaptureOverview");
	capture->setMinimumHeight(346);
	capture->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	auto *capture_layout = new QVBoxLayout(capture);
	capture_layout->setContentsMargins(24, 22, 24, 22);
	capture_layout->setSpacing(0);

	m_hero_badge = new QLabel(capture);
	m_hero_badge->setObjectName("PlayTapeCaptureMode");
	capture_layout->addWidget(m_hero_badge);
	capture_layout->addSpacing(16);


	build_active_card(capture);
	capture_layout->addWidget(m_game_active_card, 1);
	build_idle_card(capture);
	capture_layout->addWidget(m_game_empty_card, 1);
	overview->addWidget(capture, 0, 0);

	m_recent_clip_widget = new RecentClipCard(content);
	connect(m_recent_clip_widget, &RecentClipCard::play_requested, this, &GamesView::recent_play_requested);
	connect(m_recent_clip_widget, &RecentClipCard::edit_requested, this, &GamesView::recent_edit_requested);
	connect(m_recent_clip_widget, &RecentClipCard::library_requested, this, &GamesView::open_clips_requested);
	overview->addWidget(m_recent_clip_widget, 0, 1);
	layout->addLayout(overview);

	layout->addWidget(build_details(content));

	layout->addStretch(1);
	scroll->setWidget(content);
	outer_layout->addWidget(scroll);
	m_game_active_card->hide();
	set_smart_status(tr_text("PlayTape.Ws.SmartOff", "⚡ Smart Clips: Wyłączone"),
			 QStringLiteral("color: #8995A9; font-size: 11px; font-weight: 600;"));
	set_hotkey(Config::instance().data().replay_buffer_seconds, hotkey_text(core::PlayTapeHotkeyId::SaveReplay));
	set_replay_state(ServiceManager::instance().replay_controller().state(), Config::instance().data().replay_buffer_seconds);
}

// Active Game Card (hidden when no game)
void GamesView::build_active_card(QWidget *capture)
{
	m_game_active_card = new QFrame(capture);
	m_game_active_card->setObjectName("PlayTapeActiveGame");
	auto *active_layout = new QVBoxLayout(m_game_active_card);
	active_layout->setContentsMargins(0, 0, 0, 0);
	active_layout->setSpacing(8);

	m_game_title_label = new QLabel(m_game_active_card); // set by set_session()
	m_game_title_label->setObjectName("PlayTapeCaptureTitle");
	m_game_title_label->setWordWrap(true);
	m_game_title_label->setTextFormat(Qt::PlainText);
	active_layout->addWidget(m_game_title_label);

	m_game_details_label = new QLabel(m_game_active_card); // set by set_session()
	m_game_details_label->setStyleSheet("color: #94a3b8; font-size: 13px;");
	m_game_details_label->setWordWrap(true);
	active_layout->addWidget(m_game_details_label);

	auto *meta_row = new QHBoxLayout();
	m_game_duration_label = new QLabel(tr_text("PlayTape.Games.SessionTimeInit", "Czas sesji: 00:00:00"), m_game_active_card);
	m_game_duration_label->setStyleSheet("color: #38D6A2; font-size: 13px; font-weight: 600;");
	m_game_duration_label->setWordWrap(true);
	meta_row->addWidget(m_game_duration_label);

	meta_row->addSpacing(24);

	m_game_profile_label = new QLabel(tr_text("PlayTape.Games.ProfileInit", "Przypisany profil: --"), m_game_active_card);
	m_game_profile_label->setStyleSheet("color: #8178FF; font-size: 13px; font-weight: 600;");
	m_game_profile_label->setWordWrap(true);
	meta_row->addWidget(m_game_profile_label);
	meta_row->addStretch(1);
	active_layout->addLayout(meta_row);

	// Real-time Capture Diagnostic Banner
	m_game_capture_banner = new QFrame(m_game_active_card);
	m_game_capture_banner->setObjectName("PlayTapeCaptureBanner"); // UX-16b: scoped style
	m_game_capture_banner->setStyleSheet(
		"#PlayTapeCaptureBanner { background-color: #141720; border: 1px solid #282f3e; border-radius: 6px; padding: 10px; }");
	auto *banner_layout = new QHBoxLayout(m_game_capture_banner);
	banner_layout->setContentsMargins(12, 8, 12, 8);
	m_game_capture_banner_text = new QLabel(
		tr_text("PlayTape.CaptureState.Preparing", "Nawiązywanie połączenia z grą..."), m_game_capture_banner);
	m_game_capture_banner_text->setStyleSheet("font-size: 13px; font-weight: 600; color: #facc15;");
	m_game_capture_banner_text->setWordWrap(true);
	banner_layout->addWidget(m_game_capture_banner_text);
	banner_layout->addStretch(1);
	active_layout->addWidget(m_game_capture_banner);

	build_capture_controls(active_layout);
	build_capture_actions(active_layout);
}

void GamesView::build_capture_controls(QVBoxLayout *active_layout)
{
	// Keep capture controls readable at the compact dashboard width.
	auto *controls_row = new QGridLayout();
	controls_row->setSpacing(6);
	controls_row->setColumnStretch(0, 1);
	controls_row->setColumnStretch(1, 1);

	auto *method_label = new QLabel(tr_text("PlayTape.GameCard.CaptureMethod", "Metoda:"), m_game_active_card);
	method_label->setStyleSheet("color: #cbd5e1; font-size: 12px; font-weight: 600;");
	controls_row->addWidget(method_label, 0, 0);

	m_game_method_combo = new QComboBox(m_game_active_card);
	m_game_method_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	m_game_method_combo->setMinimumContentsLength(8);
	m_game_method_combo->addItem(tr_text("PlayTape.CaptureMethod.GameCapture", "Game Capture (Hook)"));
	m_game_method_combo->addItem(
		tr_text("PlayTape.CaptureMethod.WindowCapture", "Window Capture (WGC / Antycheat)"));
	m_game_method_combo->addItem(tr_text("PlayTape.CaptureMethod.DisplayCapture", "Display Capture (Ekran)"));
	connect(m_game_method_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&GamesView::on_method_changed);
	controls_row->addWidget(m_game_method_combo, 1, 0);

	auto *aspect_label = new QLabel(tr_text("PlayTape.GameCard.AspectRatio", "Proporcje:"), m_game_active_card);
	aspect_label->setStyleSheet("color: #cbd5e1; font-size: 12px; font-weight: 600;");
	controls_row->addWidget(aspect_label, 0, 1);

	m_game_aspect_combo = new QComboBox(m_game_active_card);
	m_game_aspect_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	m_game_aspect_combo->setMinimumContentsLength(8);
	m_game_aspect_combo->addItem(tr_text("PlayTape.AspectRatio.Fit", "Dopasuj proporcje (Paski)"));
	m_game_aspect_combo->addItem(tr_text("PlayTape.AspectRatio.Fill", "Wypełnij (Kadrowanie)"));
	m_game_aspect_combo->addItem(tr_text("PlayTape.AspectRatio.Stretch", "Rozciągnij (Stretched 4:3)"));
	m_game_aspect_combo->addItem(tr_text("PlayTape.AspectRatio.Manual", "Ręczny (Custom / Studio)"));
	connect(m_game_aspect_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&GamesView::on_aspect_changed);
	controls_row->addWidget(m_game_aspect_combo, 1, 1);

	m_game_pin_btn = new QPushButton(tr_text("PlayTape.Profile.Pin", "Przypnij profil"), m_game_active_card);
	m_game_pin_btn->setIcon(IconHelper::pin_icon(false, 14, QColor("#cbd5e1")));
	m_game_pin_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_game_pin_btn->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
	m_game_pin_btn->setToolTip(
		tr_text("PlayTape.Profile.PinTooltip", "Zapobiegaj automatycznemu przełączaniu profilu"));
	connect(m_game_pin_btn, &QPushButton::clicked, this, &GamesView::on_pin_clicked);

	active_layout->addLayout(controls_row);
}

void GamesView::build_capture_actions(QVBoxLayout *active_layout)
{
	auto *btn_row = new QHBoxLayout();
	btn_row->setSpacing(8);

	m_save_clip_card_btn = new QPushButton(
		tr_text("PlayTape.GameCard.SaveClip", "Zapisz klip teraz (F8)"), m_game_active_card);
	m_save_clip_card_btn->setIcon(IconHelper::scissors_icon(14, QColor("#FFFFFF")));
	m_save_clip_card_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_save_clip_card_btn, &QPushButton::clicked, this, &GamesView::save_replay_requested);
	m_save_clip_card_btn->setVisible(false); // AP-02: header capture bar owns the save action
	btn_row->addWidget(m_save_clip_card_btn);

	m_game_toggle_replay_btn = new QPushButton(tr_text("PlayTape.Games.StartReplay", "▶ Uruchom Replay"), m_game_active_card);
	m_game_toggle_replay_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_game_toggle_replay_btn, &QPushButton::clicked, this, &GamesView::toggle_replay_requested);
	m_game_toggle_replay_btn->setVisible(false); // AP-02: header capture bar owns the buffer toggle
	btn_row->addWidget(m_game_toggle_replay_btn);

	m_studio_btn = new QPushButton(
		tr_text("PlayTape.Profile.EditInStudio", "Edytuj kompozycję w Studio"), m_game_active_card);
	m_studio_btn->setIcon(IconHelper::studio_icon(14, QColor("#cbd5e1")));
	m_studio_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_studio_btn, &QPushButton::clicked, this, &GamesView::open_studio_requested);
	btn_row->addStretch(1);
	active_layout->addLayout(btn_row);
	auto *profile_actions = new QHBoxLayout();
	profile_actions->setSpacing(8);
	profile_actions->addWidget(m_game_pin_btn);
	profile_actions->addWidget(m_studio_btn);
	profile_actions->addStretch(1);
	active_layout->addLayout(profile_actions);
}

// Replay controls also work without a detected game.
void GamesView::build_idle_card(QWidget *capture)
{
	m_game_empty_card = new QFrame(capture);
	auto *empty_layout = new QVBoxLayout(m_game_empty_card);
	empty_layout->setContentsMargins(0, 0, 0, 0);
	empty_layout->setSpacing(8);

	m_idle_title = new QLabel(m_game_empty_card);
	m_idle_title->setObjectName("PlayTapeCaptureTitle");
	m_idle_title->setWordWrap(true);
	empty_layout->addWidget(m_idle_title);

	m_game_empty_subtitle = new QLabel(m_game_empty_card);
	m_game_empty_subtitle->setObjectName("PlayTapeCaptureHint");
	m_game_empty_subtitle->setWordWrap(true);
	empty_layout->addWidget(m_game_empty_subtitle);

	empty_layout->addStretch(1);

	empty_layout->addWidget(build_buffer_readout());
	empty_layout->addStretch(1);
	build_idle_actions(empty_layout);
	build_candidate_row(empty_layout);
}

QFrame *GamesView::build_buffer_readout()
{
	auto *buffer_readout = new QFrame(m_game_empty_card);
	buffer_readout->setObjectName("PlayTapeBufferReadout");
	auto *readout_layout = new QVBoxLayout(buffer_readout);
	readout_layout->setContentsMargins(14, 8, 14, 10);
	readout_layout->setSpacing(2);
	auto *readout_header = new QHBoxLayout();
	readout_header->setSpacing(12);
	readout_layout->addLayout(readout_header);
	auto *buffer_label = new QLabel(tr_text("PlayTape.Dashboard.BufferLength", "Długość powtórki"), buffer_readout);
	buffer_label->setObjectName("PlayTapeReadoutLabel");
	readout_header->addWidget(buffer_label, 1);
	m_buffer_duration = new QLabel(buffer_readout);
	m_buffer_duration->setObjectName("PlayTapeBufferDuration");
	readout_header->addWidget(m_buffer_duration, 0, Qt::AlignVCenter);
	readout_layout->addWidget(new ReplayRuler(buffer_readout));
	auto *legend = new QHBoxLayout();
	m_buffer_start = new QLabel(buffer_readout);
	m_buffer_start->setProperty("class", "PlayTapeBufferTick");
	legend->addWidget(m_buffer_start);
	legend->addStretch(1);
	auto *now = new QLabel(tr_text("PlayTape.Dashboard.BufferNow", "Teraz"), buffer_readout);
	now->setProperty("class", "PlayTapeBufferTick");
	legend->addWidget(now);
	readout_layout->addLayout(legend);
	return buffer_readout;
}

void GamesView::build_idle_actions(QVBoxLayout *empty_layout)
{
	auto *empty_btn_row = new QHBoxLayout();
	empty_btn_row->setSpacing(8);
	m_idle_save_btn = new QPushButton(tr_text("PlayTape.GameCard.SaveClipNoKey", "Zapisz klip"), m_game_empty_card);
	m_idle_save_btn->setObjectName("PlayTapeDashboardSave");
	m_idle_save_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_idle_save_btn->setIcon(IconHelper::scissors_icon(14, QColor("#FFFFFF")));
	connect(m_idle_save_btn, &QPushButton::clicked, this, &GamesView::save_replay_requested);
	empty_btn_row->addWidget(m_idle_save_btn);

	m_empty_replay_btn = new QPushButton(m_game_empty_card);
	m_empty_replay_btn->setVisible(false); // AP-02: header capture bar owns the buffer toggle
	m_empty_replay_btn->setObjectName("PlayTapeManualReplay");
	m_empty_replay_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_empty_replay_btn, &QPushButton::clicked, this, &GamesView::toggle_replay_requested);
	empty_btn_row->addWidget(m_empty_replay_btn);

	m_empty_studio_btn = new QPushButton(tr_text("PlayTape.Nav.Studio", "Studio"), m_game_empty_card);
	m_empty_studio_btn->setIcon(IconHelper::studio_icon(14, QColor("#B0BACC")));
	m_empty_studio_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_empty_studio_btn->setObjectName("PlayTapeDashboardStudio");
	connect(m_empty_studio_btn, &QPushButton::clicked, this, &GamesView::open_studio_requested);
	empty_btn_row->addStretch(1);

	empty_layout->addSpacing(8);
	empty_layout->addLayout(empty_btn_row);
	// UX-29: Studio has its own row; three buttons do not fit the card at 1280x720.
	auto *empty_studio_row = new QHBoxLayout();
	empty_studio_row->addWidget(m_empty_studio_btn);
	empty_studio_row->addStretch(1);
	empty_layout->addLayout(empty_studio_row);
}

// D-01a: "is this a game?" for an unknown app in the foreground.
void GamesView::build_candidate_row(QVBoxLayout *empty_layout)
{
	m_candidate_row = new QFrame(m_game_empty_card);
	m_candidate_row->setObjectName("PlayTapeCandidateRow");
	m_candidate_row->setStyleSheet(
		"#PlayTapeCandidateRow { background-color: rgba(139, 123, 255, 0.10); border: 1px solid #8B7BFF; border-radius: 10px; }");
	auto *cand_layout = new QHBoxLayout(m_candidate_row);
	cand_layout->setContentsMargins(14, 10, 14, 10);
	cand_layout->setSpacing(10);
	m_candidate_label = new QLabel(m_candidate_row);
	m_candidate_label->setStyleSheet("color: #E2E8F0; font-size: 13px;");
	m_candidate_label->setWordWrap(true);
	cand_layout->addWidget(m_candidate_label, 1);
	auto *mark_btn = new QPushButton(tr_text("PlayTape.Discovery.MarkGame", "To gra — nagrywaj"), m_candidate_row);
	mark_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(mark_btn, &QPushButton::clicked, this, &GamesView::mark_game_requested);
	cand_layout->addWidget(mark_btn);
	auto *ignore_btn = new QPushButton(tr_text("PlayTape.Discovery.Ignore", "Nigdy nie nagrywaj"), m_candidate_row);
	ignore_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(ignore_btn, &QPushButton::clicked, this, &GamesView::ignore_game_requested);
	cand_layout->addWidget(ignore_btn);
	m_candidate_row->setVisible(false);
	empty_layout->addWidget(m_candidate_row);
}

// Recording settings at a glance; every chip opens them.
QHBoxLayout *GamesView::build_chips(QWidget *details)
{
	auto *row = new QHBoxLayout();
	row->setSpacing(6);
	m_encoder_chip = make_chip(details, "PlayTapeChipEncoder");
	m_video_chip = make_chip(details, "PlayTapeChipVideo");
	m_buffer_chip = make_chip(details, "PlayTapeChipBuffer");
	m_disk_chip = make_chip(details, "PlayTapeChipDisk");
	for (QPushButton *chip : {m_encoder_chip, m_video_chip, m_buffer_chip, m_disk_chip}) {
		connect(chip, &QPushButton::clicked, this, &GamesView::open_settings_requested);
		row->addWidget(chip);
	}
	row->addStretch(1);
	return row;
}

void GamesView::update_video_chips()
{
	const OutputVideo video = output_video();
	m_encoder_chip->setText(recording_encoder_label());
	m_encoder_chip->setToolTip(gpu_name());
	m_video_chip->setText(QString("%1p%2").arg(video.height).arg(video.fps));
	m_video_chip->setToolTip(QString("%1x%2 %3").arg(video.width).arg(video.height).arg(scaling_note(video)).trimmed());
}

// Disk queries are not free: only when the page is built or shown and after a new clip.
void GamesView::update_disk_chip()
{
	const double free_gb = core::RecordingDiagnosticsService::get_free_disk_space_gb(
		core::RecordingDiagnosticsService::recordings_folder());
	m_disk_chip->setVisible(free_gb > 0.0);
	m_disk_chip->setText(tr_text("PlayTape.Games.ChipFree", "%1 GB wolne").arg(static_cast<qulonglong>(free_gb)));
}

void GamesView::showEvent(QShowEvent *event)
{
	QWidget::showEvent(event);
	update_video_chips();
	update_disk_chip();
}

// The lower strip exposes technical details and their settings at a glance.
QFrame *GamesView::build_details(QWidget *content)
{
	auto *details = new QFrame(content);
	details->setObjectName("PlayTapeDashboardDetails");
	auto *details_layout = new QGridLayout(details);
	details_layout->setContentsMargins(24, 14, 24, 14);
	details_layout->setHorizontalSpacing(64);
	details_layout->setVerticalSpacing(5);
	details_layout->setColumnStretch(0, 1);
	details_layout->setColumnStretch(1, 1);

	auto *video_button = new QPushButton(tr_text("PlayTape.Games.RecordingSettings", "Ustawienia nagrywania"), details);
	video_button->setProperty("class", "PlayTapeDashboardLink");
	video_button->setIcon(IconHelper::settings_icon(14, QColor("#B9B0F7")));
	connect(video_button, &QPushButton::clicked, this, &GamesView::open_settings_requested);
	details_layout->addWidget(video_button, 0, 0, Qt::AlignLeft);

	auto *audio_button = new QPushButton(tr_text("PlayTape.GameCard.AudioSettings", "Ustawienia dźwięku"), details);
	audio_button->setProperty("class", "PlayTapeDashboardLink");
	audio_button->setIcon(IconHelper::settings_icon(14, QColor("#B9B0F7")));
	connect(audio_button, &QPushButton::clicked, this, &GamesView::open_audio_settings_requested);
	details_layout->addWidget(audio_button, 0, 1, Qt::AlignLeft);

	details_layout->addLayout(build_chips(details), 1, 0);
	m_game_audio_status_lbl = new QLabel(details);
	m_game_audio_status_lbl->setProperty("class", "PlayTapeDashboardMeta");
	m_game_audio_status_lbl->setWordWrap(true);
	details_layout->addWidget(m_game_audio_status_lbl, 1, 1);

	m_game_smart_status_lbl = new QLabel(details);
	m_game_smart_status_lbl->setWordWrap(true);
	details_layout->addWidget(m_game_smart_status_lbl, 2, 1);
	return details;
}

void GamesView::set_session(const GameSessionInfo &session, const core::GameProfile &active_profile)
{
	if (session.has_active_game()) {
		QString title = QString::fromStdString(
			session.identity.game_name.empty() ? session.identity.exe_name : session.identity.game_name);
		QString details = QString(tr_text("PlayTape.Games.ProcessDetected", "Wykryto proces %1 • Gotowy do zapisu powtórek"))
					  .arg(QString::fromStdString(session.identity.exe_name));
		QString duration = QString::fromStdString(session.duration_formatted());

		m_game_title_label->setText(title);
		m_game_details_label->setText(details);
		m_game_duration_label->setText(tr_text("PlayTape.GameCard.Duration", "Czas sesji:") + "  " + duration);
		m_game_profile_label->setText(
			tr_text("PlayTape.Profile.AssignedTo", "Przypisany profil: %1")
				.arg(QString::fromStdString(active_profile.game_name)));

		show_game_audio(QString::fromStdString(session.identity.exe_name));

		m_game_active_card->setVisible(true);
		m_game_empty_card->setVisible(false);
	} else {
		show_game_audio_waiting();
		m_game_active_card->setVisible(false);
		m_game_empty_card->setVisible(true);
	}


	uint32_t dur = Config::instance().data().replay_buffer_seconds;
	set_replay_state(ServiceManager::instance().replay_controller().state(), dur);
	set_hotkey(dur, hotkey_text(core::PlayTapeHotkeyId::SaveReplay));
	update_video_chips();
}

void GamesView::show_game_audio(const QString &exe)
{
	m_game_audio_status_lbl->setText(
		tr_text("PlayTape.Games.GameAudioProcess", "Dźwięk gry: Przechwytywanie z procesu (%1)").arg(exe));
	m_game_audio_status_lbl->setStyleSheet("color: #4ade80; font-size: 12px; font-weight: 600;");
}

void GamesView::show_game_audio_waiting()
{
	m_game_audio_status_lbl->setText(
		tr_text("PlayTape.Games.GameAudioWaiting", "Dźwięk gry: Oczekiwanie na uruchomienie gry..."));
	m_game_audio_status_lbl->setStyleSheet("color: #94a3b8; font-size: 12px;");
}

void GamesView::set_hotkey(uint32_t duration_sec, const QString &hotkey)
{
	m_buffer_duration->setText(tr_text("PlayTape.Dashboard.Seconds", "%1 s").arg(duration_sec));
	m_buffer_start->setText(tr_text("PlayTape.Dashboard.BufferStart", "−%1 s").arg(duration_sec));
	m_game_empty_subtitle->setText(hotkey.isEmpty()
		? tr_text("PlayTape.Dashboard.OnScreenHint", "Zapisz ostatnie sekundy przyciskiem, gdy bufor działa.")
		: tr_text("PlayTape.Dashboard.SaveHint", "Gdy bufor działa, zapisz powtórkę skrótem %1.").arg(hotkey));
	const QString save = hotkey.isEmpty() ? tr_text("PlayTape.GameCard.SaveClipNoKey", "Zapisz klip")
		: tr_text("PlayTape.GameCard.SaveClipKey", "Zapisz klip (%1)").arg(hotkey);
	m_save_clip_card_btn->setText(save);
	m_idle_save_btn->setText(save);
}

void GamesView::show_capture_banner(const QString &message, core::CaptureState state)
{
	const BannerLook look = banner_look(state);
	m_game_capture_banner_text->setText(message.isEmpty() ? tr_text("PlayTape.Ws.CapWaiting", "Obraz: oczekiwanie")
							      : message);
	m_game_capture_banner_text->setStyleSheet(look.text);
	m_game_capture_banner->setStyleSheet(look.frame);
}

void GamesView::set_capture_status(const core::CaptureStatus &cap_status, const core::GameProfile &active_profile)
{
	show_capture_banner(QString::fromStdString(cap_status.diagnostic_message), cap_status.state);

	m_updating_combos = true;
	m_game_method_combo->setCurrentIndex(static_cast<int>(active_profile.capture_method));
	m_game_aspect_combo->setCurrentIndex(static_cast<int>(active_profile.aspect_ratio_mode));
	m_updating_combos = false;

	bool pinned = active_profile.is_pinned;
	QString pin_text = pinned ? tr_text("PlayTape.Profile.Pinned", "Przypięty")
				  : tr_text("PlayTape.Profile.Pin", "Przypnij profil");
	QString pin_style = pinned
		? "background-color: rgba(234, 179, 8, 0.2); border: 1px solid #eab308; color: #facc15; font-weight: 700;"
		: "background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8;";
	m_game_pin_btn->setText(pin_text);
	m_game_pin_btn->setIcon(
		IconHelper::pin_icon(pinned, 13, pinned ? QColor("#facc15") : QColor("#94a3b8")));
	m_game_pin_btn->setStyleSheet(pin_style);
}

void GamesView::set_replay_state(ReplayState state, uint32_t duration_sec)
{
	const auto kind = current_replay_status_kind(state);
	const bool auto_on = ServiceManager::instance().replay_controller().is_auto_replay_enabled();

	const bool recording = state == ReplayState::Buffering || state == ReplayState::ExternallyControlled;
	m_idle_title->setText(recording ? tr_text("PlayTape.Games.RecordingLast", "Nagrywam ostatnie %1 s").arg(duration_sec)
					: replay_activity_title(state));
	m_buffer_chip->setText(tr_text("PlayTape.Dashboard.Seconds", "%1 s").arg(duration_sec));
	m_idle_title->setToolTip(replay_status_line(kind, duration_sec));
	m_buffer_duration->setText(tr_text("PlayTape.Dashboard.Seconds", "%1 s").arg(duration_sec));
	m_buffer_start->setText(tr_text("PlayTape.Dashboard.BufferStart", "−%1 s").arg(duration_sec));
	m_hero_badge->setText("●  " + (auto_on ? tr_text("PlayTape.ReplayStatus.AutoOn", "Auto-replay włączony")
					 : tr_text("PlayTape.ReplayStatus.AutoOff", "Auto-replay wyłączony")));
	update_idle_buttons(state);
	update_game_buttons(state);
}

void GamesView::update_idle_buttons(ReplayState state)
{
	const bool buffering = state == ReplayState::Buffering || state == ReplayState::ExternallyControlled;
	const bool running = buffering || state == ReplayState::Saving;
	const bool can_start = can_start_replay(state);
	m_idle_save_btn->setVisible(false); // AP-02: header capture bar owns the save action
	m_idle_save_btn->setEnabled(buffering);
	m_empty_replay_btn->setEnabled(state == ReplayState::Buffering || can_start);
	set_pt_class(m_empty_replay_btn, running ? "PlayTapeSecondaryBtn" : "PlayTapePrimaryBtn");
	const QString action = running ? tr_text("PlayTape.Games.StopReplay", "Zatrzymaj bufor powtórek")
				       : tr_text("PlayTape.EmptyState.StartManual", "Uruchom bufor ręcznie");
	if (m_empty_replay_btn->text() != action) {
		m_empty_replay_btn->setText(action);
		m_empty_replay_btn->setIcon(running ? IconHelper::stop_icon(12, QColor("#FFFFFF"))
						    : IconHelper::play_icon(12, QColor("#FFFFFF")));
	}
}

void GamesView::update_game_buttons(ReplayState state)
{
	const bool buffering = state == ReplayState::Buffering || state == ReplayState::ExternallyControlled;
	const bool can_start = can_start_replay(state);
	m_save_clip_card_btn->setEnabled(buffering);
	if (state == ReplayState::Saving) {
		m_game_toggle_replay_btn->setEnabled(false);
	} else if (buffering) {
		m_game_toggle_replay_btn->setEnabled(state == ReplayState::Buffering);
		m_game_toggle_replay_btn->setText(tr_text("PlayTape.Games.StopReplay", "Zatrzymaj Replay"));
		m_game_toggle_replay_btn->setIcon(IconHelper::stop_icon(12, QColor("#fca5a5")));
		m_game_toggle_replay_btn->setStyleSheet(
			"background-color: #3b181c; border: 1px solid #7f1d1d; color: #fca5a5; font-weight: 600; padding: 6px 14px; font-size: 12px;");
	} else {
		m_game_toggle_replay_btn->setEnabled(can_start);
		m_game_toggle_replay_btn->setText(tr_text("PlayTape.Games.StartReplay", "Uruchom Replay"));
		m_game_toggle_replay_btn->setIcon(IconHelper::play_icon(12, QColor("#cbd5e1")));
		m_game_toggle_replay_btn->setStyleSheet("");
	}
}

void GamesView::set_aspect_index(int index)
{
	m_updating_combos = true;
	m_game_aspect_combo->setCurrentIndex(index);
	m_updating_combos = false;
}

void GamesView::set_smart_status(const QString &text, const QString &style)
{
	if (!m_game_smart_status_lbl) {
		return;
	}
	// DEC-9: before the acknowledgement the line is greyed out, whatever the caller says.
	if (!Config::instance().data().smart_clips_experimental_ack) {
		m_game_smart_status_lbl->setText(
			tr_text("PlayTape.Smart.HomeLocked", "⚡ Smart Clips: Eksperymentalne (wyłączone)"));
		m_game_smart_status_lbl->setStyleSheet("color: #64748b; font-size: 12px;");
		m_game_smart_status_lbl->setToolTip(tr_text(
			"PlayTape.Smart.LockedTip", "Funkcja eksperymentalna — włącz w Ustawienia → Smart Clips"));
		return;
	}
	m_game_smart_status_lbl->setToolTip(QString());
	m_game_smart_status_lbl->setText(text);
	m_game_smart_status_lbl->setStyleSheet(style);
}

void GamesView::set_candidate(const QString &title, const QString &exe)
{
	if (!m_candidate_row) {
		return;
	}
	if (exe.isEmpty()) {
		m_candidate_row->setVisible(false);
		return;
	}
	m_candidate_label->setText(tr_text("PlayTape.Discovery.Question", "<b>%1</b> (%2) działał na pełnym ekranie. Czy to gra?")
					   .arg(title.toHtmlEscaped(), exe.toHtmlEscaped()));
	m_candidate_row->setVisible(true);
}

void GamesView::set_studio_available(bool available)
{
	if (m_studio_btn) {
		m_studio_btn->setVisible(available);
	}
	if (m_empty_studio_btn) {
		m_empty_studio_btn->setVisible(available);
	}
}

void GamesView::refresh_recent_clip()
{
	if (m_recent_clip_widget) {
		m_recent_clip_widget->refresh();
	}
	update_disk_chip();
}

void GamesView::apply_snapshot(const UiStateSnapshot &snapshot)
{
	apply_snapshot_game(snapshot);
	apply_snapshot_capture(snapshot);
	set_replay_state(snapshot.replay_state, Config::instance().data().replay_buffer_seconds);
}

void GamesView::apply_snapshot_game(const UiStateSnapshot &snapshot)
{
	m_game_active_card->setVisible(snapshot.active_game);
	m_game_empty_card->setVisible(!snapshot.active_game);
	if (!snapshot.active_game) {
		show_game_audio_waiting();
		return;
	}
	const QString &exe = snapshot.game_exe;
	m_game_title_label->setText(snapshot.game_title);
	m_game_details_label->setText(tr_text("PlayTape.Games.ProcessLine", "Proces: %1 (PID %2)").arg(exe).arg(snapshot.pid));
	m_game_details_label->setToolTip(tr_text("PlayTape.Games.ExeTooltip", "Plik wykonywalny: %1 (PID: %2)").arg(exe).arg(snapshot.pid));
	m_game_duration_label->setText(tr_text("PlayTape.Games.SessionTime", "Czas sesji: ") + snapshot.duration);
	m_game_profile_label->setText(tr_text("PlayTape.Games.Profile", "Przypisany profil: ") + snapshot.profile_name);
	show_game_audio(exe);
}

void GamesView::apply_snapshot_capture(const UiStateSnapshot &snapshot)
{
	const QString &details = snapshot.capture_details;
	show_capture_banner(details, snapshot.capture_state);

	m_updating_combos = true;
	m_game_method_combo->setCurrentIndex(method_index_for(details));
	m_updating_combos = false;
}

void GamesView::on_method_changed(int index)
{
	if (m_updating_combos || index < 0) {
		return;
	}
	ServiceManager::instance().capture_manager().set_preferred_method(static_cast<core::CaptureMethod>(index));
}

void GamesView::on_aspect_changed(int index)
{
	if (m_updating_combos || index < 0) {
		return;
	}
	ServiceManager::instance().capture_manager().set_aspect_ratio_mode(static_cast<core::AspectRatioMode>(index));
}

void GamesView::on_pin_clicked()
{
	auto &pm = ServiceManager::instance().profile_manager();
	auto active = pm.active_profile();
	if (active.profile_id.empty()) {
		return;
	}
	pm.set_profile_pinned(active.profile_id, !active.is_pinned);
}

} // namespace playtape::frontend
