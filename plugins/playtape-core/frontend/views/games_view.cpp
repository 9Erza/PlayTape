#include "frontend/views/games_view.hpp"

#include "core/config.hpp"
#include "core/encoder_manager.hpp"
#include "core/game_profile_manager.hpp"
#include "core/hotkey_manager.hpp"
#include "core/recording_diagnostics.hpp"
#include "core/replay_controller.hpp"
#include "core/service_manager.hpp"
#include "core/game_discovery_service.hpp"
#include "playtape/logic/user_games.hpp"
#include "frontend/encoder_label.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/pt_style.hpp"
#include "frontend/replay_status_text.hpp"
#include "core/clip_index_manager.hpp"
#include "frontend/clip_cover.hpp"
#include <QDate>
#include <QDateTime>
#include <QFile>
#include <algorithm>
#include <vector>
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

// Banner tones by capture state, applied as QSS classes (ptBanner* in playtape.qss).
struct BannerLook {
	const char *text_cls;
	const char *frame_cls;
};

BannerLook banner_look(core::CaptureState state)
{
	if (state == core::CaptureState::Capturing)
		return {"ptBannerOkText", "ptBannerOk"};
	if (state == core::CaptureState::CaptureFailed)
		return {"ptBannerErrText", "ptBannerErr"};
	return {"ptBannerBusyText", "ptBannerBusy"};
}

// Combo index of the capture method named in the status text: 1 window, 2 display, 0 automatic.
int method_index_for(const QString &details)
{
	if (details.contains("Window") || details.contains("WGC")) return 1;
	if (details.contains("Display") || details.contains("Ekran")) return 2;
	return 0;
}

// AP-03: up to `limit` existing clips for the strip, excluding the hero clip.
std::vector<core::ClipMetadata> strip_candidates(const std::vector<core::ClipMetadata> &clips, const QString &hero,
											 int limit)
{
	std::vector<core::ClipMetadata> out;
	for (const auto &clip : clips) {
		if (static_cast<int>(out.size()) >= limit) break;
		const QString path = QString::fromStdString(clip.file_path);
		if (!hero.isEmpty() && path == hero) continue;
		if (!QFile::exists(path)) continue;
		out.push_back(clip);
	}
	return out;
}

QString edit_tile_subtitle(const QString &hero)
{
	if (hero.isEmpty()) return tr_text("PlayTape.Recent.None", "Brak zapisanych powtórek");
	if (auto known = core::ClipIndexManager::instance().get_clip_by_path(hero.toStdString()))
		return QString::fromStdString(known->display_title.empty() ? known->file_name : known->display_title);
	return tr_text("PlayTape.Recent.None", "Brak zapisanych powtórek");
}

} // namespace

// AP-03: clickable quick-action tile (icon + two-line text, transparent hit button on top).
struct TileSpec {
	const char *object;
	QIcon icon;
	QString title;
	QString sub;
	QLabel **sub_out = nullptr;
};

QPushButton *make_tile(QWidget *parent, const TileSpec &spec)
{
	auto *tile = new QFrame(parent);
	tile->setProperty("class", "PlayTapeHomeTile");
	auto *grid = new QGridLayout(tile);
	grid->setContentsMargins(0, 0, 0, 0);
	grid->setSpacing(0);
	auto *inner = new QHBoxLayout();
	inner->setContentsMargins(14, 12, 14, 12);
	inner->setSpacing(12);
	auto *icon_lbl = new QLabel(tile);
	icon_lbl->setPixmap(spec.icon.pixmap(22, 22));
	icon_lbl->setAlignment(Qt::AlignVCenter);
	inner->addWidget(icon_lbl);
	auto *texts = new QVBoxLayout();
	texts->setSpacing(2);
	auto *ttl = new QLabel(spec.title, tile);
	ttl->setProperty("class", "PlayTapeTileTitle");
	texts->addWidget(ttl);
	auto *sub_lbl = new QLabel(spec.sub, tile);
	sub_lbl->setProperty("class", "PlayTapeRecentMeta");
	texts->addWidget(sub_lbl);
	if (spec.sub_out) *spec.sub_out = sub_lbl;
	inner->addLayout(texts, 1);
	grid->addLayout(inner, 0, 0);
	auto *hit = new QPushButton(tile);
	hit->setObjectName(spec.object);
	hit->setProperty("class", "PlayTapeTileHit");
	hit->setCursor(Qt::PointingHandCursor);
	hit->setAccessibleName(spec.title);
	hit->setToolTip(spec.title);
	grid->addWidget(hit, 0, 0);
	return hit;
}

GamesView::GamesView(QWidget *parent) : QWidget(parent)
{
	setObjectName("PlayTapeGamesView");
	setAttribute(Qt::WA_StyledBackground, true);
	auto *outer_layout = new QVBoxLayout(this);
	outer_layout->setContentsMargins(24, 24, 24, 20);

	auto *scroll = new QScrollArea(this);
	scroll->setObjectName("PlayTapeGamesScroll"); // AP-06c: the UI tour scrolls to the integrations section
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

	// AP-03: hero (latest clip, full width) first, then the capture session panel,
	// the recent-clips strip and quick-action tiles (mock AP1a order).
	m_recent_clip_widget = new RecentClipCard(content);
	connect(m_recent_clip_widget, &RecentClipCard::play_requested, this, &GamesView::recent_play_requested);
	connect(m_recent_clip_widget, &RecentClipCard::edit_requested, this, &GamesView::recent_edit_requested);
	connect(m_recent_clip_widget, &RecentClipCard::library_requested, this, &GamesView::open_clips_requested);
	layout->addWidget(m_recent_clip_widget);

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
	layout->addWidget(capture);

	layout->addWidget(build_recent_strip(content));
	layout->addLayout(build_tiles(content));

	layout->addWidget(build_details(content));
	layout->addWidget(build_integrations(content)); // AP-06c

	layout->addStretch(1);
	scroll->setWidget(content);
	outer_layout->addWidget(scroll);
	m_game_active_card->hide();
	set_smart_status(tr_text("PlayTape.Ws.SmartOff", "⚡ Smart Clips: Wyłączone"),
			 QStringLiteral("color: #A8A4C9; font-size: 11px; font-weight: 600;"));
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
	m_game_details_label->setProperty("class", "PlayTapeDashboardMeta");
	m_game_details_label->setWordWrap(true);
	active_layout->addWidget(m_game_details_label);

	auto *meta_row = new QHBoxLayout();
	m_game_duration_label = new QLabel(tr_text("PlayTape.Games.SessionTimeInit", "Czas sesji: 00:00:00"), m_game_active_card);
	m_game_duration_label->setProperty("class", "PlayTapeSessionTime");
	m_game_duration_label->setWordWrap(true);
	meta_row->addWidget(m_game_duration_label);

	meta_row->addSpacing(24);

	m_game_profile_label = new QLabel(tr_text("PlayTape.Games.ProfileInit", "Przypisany profil: --"), m_game_active_card);
	m_game_profile_label->setProperty("class", "PlayTapeSessionProfile");
	m_game_profile_label->setWordWrap(true);
	meta_row->addWidget(m_game_profile_label);
	meta_row->addStretch(1);
	active_layout->addLayout(meta_row);

	// Real-time Capture Diagnostic Banner
	m_game_capture_banner = new QFrame(m_game_active_card);
	m_game_capture_banner->setObjectName("PlayTapeCaptureBanner"); // UX-16b: scoped style
	set_pt_class(m_game_capture_banner, "ptBannerBusy");
	auto *banner_layout = new QHBoxLayout(m_game_capture_banner);
	banner_layout->setContentsMargins(12, 8, 12, 8);
	m_game_capture_banner_text = new QLabel(
		tr_text("PlayTape.CaptureState.Preparing", "Nawiązywanie połączenia z grą..."), m_game_capture_banner);
	set_pt_class(m_game_capture_banner_text, "ptBannerBusyText");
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
	method_label->setProperty("class", "PlayTapeControlLabel");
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
	aspect_label->setProperty("class", "PlayTapeControlLabel");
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
	// AP-03: save/buffer actions live in the header capture bar; the card keeps profile/studio actions.
	auto *profile_actions = new QHBoxLayout();
	profile_actions->setSpacing(8);
	profile_actions->addWidget(m_game_pin_btn);
	m_studio_btn = new QPushButton(
		tr_text("PlayTape.Profile.EditInStudio", "Edytuj kompozycję w Studio"), m_game_active_card);
	m_studio_btn->setIcon(IconHelper::studio_icon(14, QColor("#B9B0F7")));
	m_studio_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_studio_btn, &QPushButton::clicked, this, &GamesView::open_studio_requested);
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
	// AP-03: save/buffer actions live in the header capture bar; the Studio entry stays here.
	m_empty_studio_btn = new QPushButton(tr_text("PlayTape.Nav.Studio", "Studio"), m_game_empty_card);
	m_empty_studio_btn->setIcon(IconHelper::studio_icon(14, QColor("#A8A4C9")));
	m_empty_studio_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_empty_studio_btn->setObjectName("PlayTapeDashboardStudio");
	connect(m_empty_studio_btn, &QPushButton::clicked, this, &GamesView::open_studio_requested);
	auto *empty_studio_row = new QHBoxLayout();
	empty_studio_row->addWidget(m_empty_studio_btn);
	empty_studio_row->addStretch(1);
	empty_layout->addSpacing(8);
	empty_layout->addLayout(empty_studio_row);
}

// D-01a: "is this a game?" for an unknown app in the foreground.
void GamesView::build_candidate_row(QVBoxLayout *empty_layout)
{
	m_candidate_row = new QFrame(m_game_empty_card);
	m_candidate_row->setObjectName("PlayTapeCandidateRow");
	auto *cand_layout = new QHBoxLayout(m_candidate_row);
	cand_layout->setContentsMargins(14, 10, 14, 10);
	cand_layout->setSpacing(10);
	m_candidate_label = new QLabel(m_candidate_row);
	m_candidate_label->setProperty("class", "PlayTapeCandidateText");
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
	refresh_integrations();
}

// The lower strip exposes technical details and their settings at a glance.
QFrame *GamesView::build_recent_strip(QWidget *parent)
{
	m_recent_strip = new QFrame(parent);
	m_recent_strip->setObjectName("PlayTapeRecentStrip");
	auto *layout = new QVBoxLayout(m_recent_strip);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(8);
	auto *heading = new QLabel(tr_text("PlayTape.Home.RecentClips", "Ostatnie klipy"), m_recent_strip);
	heading->setObjectName("PlayTapeRecentHeading");
	layout->addWidget(heading);
	auto *row = new QHBoxLayout();
	row->setSpacing(12);
	for (int i = 0; i < 4; ++i) {
		auto *card = new QFrame(m_recent_strip);
		card->setObjectName("PlayTapeRecentStripCard");
		auto *grid = new QGridLayout(card);
		grid->setContentsMargins(0, 0, 0, 0);
		grid->setSpacing(0);
		auto *inner = new QVBoxLayout();
		inner->setContentsMargins(10, 10, 10, 10);
		inner->setSpacing(6);
		auto *thumb = new ClipCover(card);
		thumb->setMinimumHeight(96);
		thumb->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
		inner->addWidget(thumb);
		auto *title = new QLabel(card);
		title->setProperty("class", "PlayTapeStripTitle");
		title->setTextFormat(Qt::PlainText);
		inner->addWidget(title);
		auto *meta = new QLabel(card);
		meta->setProperty("class", "PlayTapeRecentMeta");
		meta->setTextFormat(Qt::PlainText);
		inner->addWidget(meta);
		grid->addLayout(inner, 0, 0);
		auto *hit = new QPushButton(card);
		hit->setObjectName("PlayTapeRecentStripHit");
		hit->setProperty("class", "PlayTapeStripHit");
		hit->setCursor(Qt::PointingHandCursor);
		grid->addWidget(hit, 0, 0);
		connect(hit, &QPushButton::clicked, this, [this, hit]() {
			const QString path = hit->property("clipPath").toString();
			if (!path.isEmpty()) emit recent_play_requested(path);
		});
		m_strip_cards[i] = {card, thumb, title, meta, hit};
		row->addWidget(card, 1);
	}
	layout->addLayout(row);
	return m_recent_strip;
}

void GamesView::refresh_recent_strip()
{
	if (!m_recent_clip_widget) return;
	const QString hero = m_recent_clip_widget->current_clip_path();
	const auto clips = core::ClipIndexManager::instance().get_all_clips();
	const auto candidates = strip_candidates(clips, hero, 4);
	int shown = 0;
	for (const auto &clip : candidates) {
		fill_strip_card(m_strip_cards[shown], clip, QString::fromStdString(clip.file_path));
		++shown;
	}
	for (int i = shown; i < 4; ++i) m_strip_cards[i].card->setVisible(false);
	if (m_recent_strip) m_recent_strip->setVisible(shown > 0);
	if (m_edit_tile_sub) m_edit_tile_sub->setText(edit_tile_subtitle(hero));
}

void GamesView::fill_strip_card(StripCard &slot, const core::ClipMetadata &clip, const QString &path)
{
	slot.card->setVisible(true);
	slot.hit->setProperty("clipPath", path);
	const QString title = QString::fromStdString(clip.display_title.empty() ? clip.file_name : clip.display_title);
	slot.hit->setToolTip(title);
	slot.hit->setAccessibleName(title);
	slot.title->setText(title);
	QString meta = QString::fromStdString(clip.game_name);
	const QString dur = QString::fromStdString(clip.formatted_duration());
	if (!meta.isEmpty() && !dur.isEmpty()) meta += " \u2022 ";
	meta += dur;
	slot.meta->setText(meta);
	QPixmap pm;
	if (!clip.thumbnail_path.empty() && pm.load(QString::fromStdString(clip.thumbnail_path))) {
		slot.thumb->setPixmap(pm);
	} else {
		slot.thumb->setPixmap(QPixmap());
		core::ClipIndexManager::instance().request_thumbnail(clip.id, true);
	}
}

QHBoxLayout *GamesView::build_tiles(QWidget *parent)
{
	auto *row = new QHBoxLayout();
	row->setSpacing(12);
	const QColor accent2("#B79CFF");
	const QString short_key = hotkey_text(core::PlayTapeHotkeyId::SaveShortReplay);
	const QString mark_key = hotkey_text(core::PlayTapeHotkeyId::MarkMoment);
	auto *short_hit = make_tile(parent, {"PlayTapeTileShortClip", IconHelper::zap_icon(22, accent2),
		tr_text("PlayTape.Home.ShortClip", "Krótki klip"),
		tr_text("PlayTape.Home.ShortClipHint", "Ostatnie 30 s \u00b7 %1").arg(short_key), nullptr});
	connect(short_hit, &QPushButton::clicked, this, &GamesView::short_clip_requested);
	row->addWidget(short_hit->parentWidget(), 1);
	auto *mark_hit = make_tile(parent, {"PlayTapeTileMarkMoment", IconHelper::pin_icon(false, 22, accent2),
		tr_text("PlayTape.Hotkeys.MarkMoment", "Oznacz moment"),
		tr_text("PlayTape.Home.MarkHint", "Marker w osi czasu \u00b7 %1").arg(mark_key), nullptr});
	connect(mark_hit, &QPushButton::clicked, this, &GamesView::mark_moment_requested);
	row->addWidget(mark_hit->parentWidget(), 1);
	auto *edit_hit = make_tile(parent, {"PlayTapeTileEditLatest", IconHelper::scissors_icon(22, accent2),
		tr_text("PlayTape.Home.EditLatest", "Edytuj ostatni klip"),
		tr_text("PlayTape.Recent.None", "Brak zapisanych powtórek"), &m_edit_tile_sub});
	connect(edit_hit, &QPushButton::clicked, this, [this]() {
		const QString path = m_recent_clip_widget ? m_recent_clip_widget->current_clip_path() : QString();
		if (!path.isEmpty()) emit recent_edit_requested(path);
	});
	row->addWidget(edit_hit->parentWidget(), 1);
	return row;
}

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
		note_active_game(title, QString::fromStdString(session.identity.exe_name));

		m_game_active_card->setVisible(true);
		m_game_empty_card->setVisible(false);
	} else {
		show_game_audio_waiting();
		note_active_game(QString(), QString());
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
	set_pt_class(m_game_audio_status_lbl, "PlayTapeDashboardMeta PlayTapeSessionTime");
}

void GamesView::show_game_audio_waiting()
{
	m_game_audio_status_lbl->setText(
		tr_text("PlayTape.Games.GameAudioWaiting", "Dźwięk gry: Oczekiwanie na uruchomienie gry..."));
	set_pt_class(m_game_audio_status_lbl, "PlayTapeDashboardMeta");
}

void GamesView::set_hotkey(uint32_t duration_sec, const QString &hotkey)
{
	m_buffer_duration->setText(tr_text("PlayTape.Dashboard.Seconds", "%1 s").arg(duration_sec));
	m_buffer_start->setText(tr_text("PlayTape.Dashboard.BufferStart", "−%1 s").arg(duration_sec));
	m_game_empty_subtitle->setText(hotkey.isEmpty()
		? tr_text("PlayTape.Dashboard.OnScreenHint", "Zapisz ostatnie sekundy przyciskiem, gdy bufor działa.")
		: tr_text("PlayTape.Dashboard.SaveHint", "Gdy bufor działa, zapisz powtórkę skrótem %1.").arg(hotkey));
	}

void GamesView::show_capture_banner(const QString &message, core::CaptureState state)
{
	const BannerLook look = banner_look(state);
	m_game_capture_banner_text->setText(message.isEmpty() ? tr_text("PlayTape.Ws.CapWaiting", "Obraz: oczekiwanie")
							      : message);
	set_pt_class(m_game_capture_banner_text, look.text_cls);
	set_pt_class(m_game_capture_banner, look.frame_cls);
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
	m_game_pin_btn->setText(pin_text);
	m_game_pin_btn->setIcon(
		IconHelper::pin_icon(pinned, 13, pinned ? QColor("#F5B544") : QColor("#A8A4C9")));
	set_pt_class(m_game_pin_btn, pinned ? "ptPinOn" : "ptPinOff");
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
}

void GamesView::set_aspect_index(int index)
{
	m_updating_combos = true;
	m_game_aspect_combo->setCurrentIndex(index);
	m_updating_combos = false;
}

void GamesView::set_smart_status(const QString &text, const QString & /*style*/)
{
	if (!m_game_smart_status_lbl) {
		return;
	}
	// DEC-9: before the acknowledgement the line is greyed out, whatever the caller says.
	if (!Config::instance().data().smart_clips_experimental_ack) {
		m_game_smart_status_lbl->setText(
			tr_text("PlayTape.Smart.HomeLocked", "⚡ Smart Clips: Eksperymentalne (wyłączone)"));
		set_pt_class(m_game_smart_status_lbl, "PlayTapeDimNote");
		m_game_smart_status_lbl->setToolTip(tr_text(
			"PlayTape.Smart.LockedTip", "Funkcja eksperymentalna — włącz w Ustawienia → Smart Clips"));
		refresh_smart_rows();
		return;
	}
	m_game_smart_status_lbl->setToolTip(QString());
	m_game_smart_status_lbl->setText(text);
	set_pt_class(m_game_smart_status_lbl, "PlayTapeDashboardMeta");
	refresh_smart_rows();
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
	refresh_recent_strip();
	update_disk_chip();
	refresh_integrations();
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
		note_active_game(QString(), QString());
		return;
	}
	const QString &exe = snapshot.game_exe;
	m_game_title_label->setText(snapshot.game_title);
	m_game_details_label->setText(tr_text("PlayTape.Games.ProcessLine", "Proces: %1 (PID %2)").arg(exe).arg(snapshot.pid));
	m_game_details_label->setToolTip(tr_text("PlayTape.Games.ExeTooltip", "Plik wykonywalny: %1 (PID: %2)").arg(exe).arg(snapshot.pid));
	m_game_duration_label->setText(tr_text("PlayTape.Games.SessionTime", "Czas sesji: ") + snapshot.duration);
	m_game_profile_label->setText(tr_text("PlayTape.Games.Profile", "Przypisany profil: ") + snapshot.profile_name);
	show_game_audio(exe);
	note_active_game(snapshot.game_title, exe);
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


namespace {

void clear_rows(QLayout *layout)
{
	if (!layout) return;
	while (auto *item = layout->takeAt(0)) {
		if (auto *child = item->layout()) clear_rows(child);
		if (auto *widget = item->widget()) widget->deleteLater();
		delete item;
	}
}

QLabel *make_row_label(QWidget *parent, const QString &text, const char *css_class)
{
	auto *label = new QLabel(text, parent);
	label->setProperty("class", css_class);
	label->setWordWrap(true);
	return label;
}

QFrame *make_integration_card(QWidget *parent, const QString &heading, QVBoxLayout **layout_out)
{
	auto *card = new QFrame(parent);
	card->setProperty("class", "PlayTapeCard");
	auto *layout = new QVBoxLayout(card);
	layout->setContentsMargins(16, 14, 16, 14);
	layout->setSpacing(8);
	auto *title = new QLabel(heading, card);
	title->setProperty("class", "ptHeaderCaps");
	layout->addWidget(title);
	*layout_out = layout;
	return card;
}

} // namespace

void add_provider_row(QVBoxLayout *layout, QWidget *host, const QString &name, bool on)
{
	auto *row = new QHBoxLayout();
	row->addWidget(make_row_label(host, name, "PlayTapeTileTitle"), 1);
	row->addWidget(make_row_label(host,
				 on ? tr_text("PlayTape.Smart.ProviderOn", "włączony") : tr_text("PlayTape.Smart.ProviderOff", "wyłączony"),
				 on ? "ptPill ptPillOk" : "PlayTapeDashboardMeta"));
	layout->addLayout(row);
}

std::vector<core::ClipMetadata> collect_today_smart_events()
{
	std::vector<core::ClipMetadata> today;
	const QDate today_date = QDate::currentDate();
	for (const auto &clip : core::ClipIndexManager::instance().get_all_clips()) {
		const bool is_today = clip.created_at > 0 && QDateTime::fromSecsSinceEpoch(clip.created_at).date() == today_date;
		if (clip.is_smart_clip && is_today) today.push_back(clip);
	}
	std::sort(today.begin(), today.end(), [](const core::ClipMetadata &a, const core::ClipMetadata &b) { return a.created_at > b.created_at; });
	return today;
}

void add_event_row(QVBoxLayout *layout, QWidget *host, const core::ClipMetadata &clip)
{
	auto *row = new QHBoxLayout();
	const QString time = QDateTime::fromSecsSinceEpoch(clip.created_at).toString(QStringLiteral("HH:mm"));
	row->addWidget(make_row_label(host, time, "ptValue"));
	QString desc = QString::fromStdString(clip.smart_event_description);
	if (desc.isEmpty()) desc = QString::fromStdString(clip.smart_event_type);
	if (desc.isEmpty()) desc = QString::fromStdString(clip.game_name);
	row->addWidget(make_row_label(host, desc, "PlayTapeDashboardMeta"), 1);
	layout->addLayout(row);
}

QFrame *GamesView::build_integrations(QWidget *parent)
{
	auto *section = new QFrame(parent);
	section->setObjectName("PlayTapeGamesIntegrations");
	section->setAttribute(Qt::WA_StyledBackground, true);
	auto *grid = new QGridLayout(section);
	grid->setContentsMargins(0, 0, 0, 0);
	grid->setHorizontalSpacing(16);
	grid->setVerticalSpacing(16);
	grid->setColumnStretch(0, 3);
	grid->setColumnStretch(1, 2);

	QVBoxLayout *detected_layout = nullptr;
	auto *detected_card = make_integration_card(section, tr_text("PlayTape.Games.IntegrationsDetected", "Wykryte gry"), &detected_layout);
	m_detected_rows = new QVBoxLayout();
	m_detected_rows->setSpacing(8);
	detected_layout->addLayout(m_detected_rows);
	m_detected_count_lbl = make_row_label(detected_card, QString(), "PlayTapeDashboardMeta");
	detected_layout->addWidget(m_detected_count_lbl);
	grid->addWidget(detected_card, 0, 0, Qt::AlignTop);

	auto *right_column = new QVBoxLayout();
	right_column->setSpacing(16);
	QVBoxLayout *smart_layout = nullptr;
	auto *smart_card = make_integration_card(section, tr_text("PlayTape.Smart.CardTitle", "Smart Clips"), &smart_layout);
	m_smart_rows = new QVBoxLayout();
	m_smart_rows->setSpacing(6);
	smart_layout->addLayout(m_smart_rows);
	auto *smart_btn = new QPushButton(tr_text("PlayTape.Smart.OpenSettings", "Otwórz ustawienia Smart Clips"), smart_card);
	smart_btn->setProperty("class", "PlayTapeSecondaryBtn");
	smart_btn->setCursor(Qt::PointingHandCursor);
	connect(smart_btn, &QPushButton::clicked, this, &GamesView::open_smart_settings_requested);
	smart_layout->addWidget(smart_btn, 0, Qt::AlignLeft);
	right_column->addWidget(smart_card);

	QVBoxLayout *never_layout = nullptr;
	auto *never_card = make_integration_card(section, tr_text("PlayTape.Games.NeverTitle", "Nigdy nie nagrywaj"), &never_layout);
	m_never_rows = new QVBoxLayout();
	m_never_rows->setSpacing(6);
	never_layout->addLayout(m_never_rows);
	right_column->addWidget(never_card);
	grid->addLayout(right_column, 0, 1);

	QVBoxLayout *events_layout = nullptr;
	auto *events_card = make_integration_card(section, tr_text("PlayTape.Games.EventsTitle", "Dzisiejsze zdarzenia (Smart)"), &events_layout);
	m_events_rows = new QVBoxLayout();
	m_events_rows->setSpacing(6);
	events_layout->addLayout(m_events_rows);
	grid->addWidget(events_card, 1, 0, 1, 2, Qt::AlignTop);
	return section;
}

void GamesView::note_active_game(const QString &title, const QString &exe)
{
	if (m_active_game_title == title && m_active_game_exe == exe) return;
	m_active_game_title = title;
	m_active_game_exe = exe;
	refresh_detected_rows();
}

void GamesView::refresh_integrations()
{
	refresh_detected_rows();
	refresh_smart_rows();
	refresh_never_rows();
	refresh_events_rows();
}

void GamesView::refresh_detected_rows()
{
	if (!m_detected_rows) return;
	clear_rows(m_detected_rows);
	QWidget *host = m_detected_rows->parentWidget();
	bool any = false;
	if (!m_active_game_title.isEmpty()) {
		auto *row = new QHBoxLayout();
		auto *texts = new QVBoxLayout();
		texts->addWidget(make_row_label(host, m_active_game_title, "PlayTapeTileTitle"));
		texts->addWidget(make_row_label(host, tr_text("PlayTape.Games.ActiveSession", "aktywna sesja") + " · " + m_active_game_exe,
						"PlayTapeDashboardMeta"));
		row->addLayout(texts, 1);
		m_detected_rows->addLayout(row);
		any = true;
	}
	for (const auto &[exe, name] : logic::parse_user_games(Config::instance().data().user_games)) {
		auto *row = new QHBoxLayout();
		auto *texts = new QVBoxLayout();
		texts->addWidget(make_row_label(host, QString::fromStdString(name), "PlayTapeTileTitle"));
		texts->addWidget(make_row_label(host, QString::fromStdString(exe) + " · " +
						tr_text("PlayTape.Games.MarkedByUser", "oznaczona ręcznie"), "PlayTapeDashboardMeta"));
		row->addLayout(texts, 1);
		m_detected_rows->addLayout(row);
		any = true;
	}
	if (!any) {
		m_detected_rows->addWidget(make_row_label(
			host, tr_text("PlayTape.Games.DetectedNone", "Brak wykrytej gry — bufor czeka na uruchomienie tytułu."), "PlayTapeDashboardMeta"));
	}
	const std::size_t total = ServiceManager::instance().discovery_service().catalog().total_game_count();
	if (m_detected_count_lbl) {
		m_detected_count_lbl->setText(tr_text("PlayTape.Games.CatalogCount", "Katalog wykrywania: %1 gier").arg(static_cast<qulonglong>(total)));
	}
}

void GamesView::refresh_smart_rows()
{
	if (!m_smart_rows) return;
	clear_rows(m_smart_rows);
	QWidget *host = m_smart_rows->parentWidget();
	const auto &cfg = Config::instance().data();
	const bool unlocked = cfg.smart_clips_experimental_ack && cfg.smart_clips_enabled;
	m_smart_rows->addWidget(make_row_label(host,
		unlocked ? tr_text("PlayTape.Smart.CardOn", "Włączone — zdarzenia meczu trafiają do klipów jako markery.")
			 : tr_text("PlayTape.Smart.CardOff", "Wyłączone — włącz eksperymentalny Smart Clips w ustawieniach."),
		"PlayTapeDashboardMeta"));
	add_provider_row(m_smart_rows, host, QStringLiteral("Counter-Strike 2 (GSI)"), unlocked && cfg.smart_cs2_enabled);
	add_provider_row(m_smart_rows, host, QStringLiteral("League of Legends"), unlocked && cfg.smart_lol_enabled);
	add_provider_row(m_smart_rows, host, QStringLiteral("Dota 2 (GSI)"), unlocked && cfg.smart_dota2_enabled);
}

void GamesView::remove_never_recorded(const QString &exe)
{
	const QString key = exe.toLower();
	Config::instance().update([&key](ConfigData &d) {
		std::string out;
		for (const auto &kept : logic::parse_exe_list(d.never_record_exes)) {
			if (kept != key.toStdString()) out += kept + "\n";
		}
		d.never_record_exes = out;
	});
	auto &catalog = ServiceManager::instance().discovery_service().catalog();
	catalog.clear_custom_exclusions();
	for (const auto &kept : logic::parse_exe_list(Config::instance().data().never_record_exes)) {
		catalog.add_custom_exclusion(kept);
	}
	refresh_never_rows();
}

void GamesView::refresh_never_rows()
{
	if (!m_never_rows) return;
	clear_rows(m_never_rows);
	QWidget *host = m_never_rows->parentWidget();
	const auto exes = logic::parse_exe_list(Config::instance().data().never_record_exes);
	if (exes.empty()) {
		m_never_rows->addWidget(make_row_label(host, tr_text("PlayTape.Games.NeverEmpty", "Brak aplikacji na liście."), "PlayTapeDashboardMeta"));
		return;
	}
	for (const auto &exe : exes) {
		auto *row = new QHBoxLayout();
		auto *texts = new QVBoxLayout();
		texts->addWidget(make_row_label(host, QString::fromStdString(exe), "PlayTapeTileTitle"));
		texts->addWidget(make_row_label(host, tr_text("PlayTape.Games.NeverExeHint", "nigdy nie nagrywaj"), "PlayTapeDashboardMeta"));
		row->addLayout(texts, 1);
		auto *remove_btn = new QPushButton(QStringLiteral("×"), host);
		remove_btn->setObjectName("PlayTapeNeverRemove");
		remove_btn->setProperty("class", "PlayTapeSecondaryBtn");
		remove_btn->setFixedSize(30, 30);
		remove_btn->setCursor(Qt::PointingHandCursor);
		remove_btn->setToolTip(tr_text("PlayTape.Games.RemoveFromList", "Usuń z listy"));
		remove_btn->setAccessibleName(tr_text("PlayTape.Games.RemoveFromList", "Usuń z listy"));
		const QString exe_q = QString::fromStdString(exe);
		connect(remove_btn, &QPushButton::clicked, this, [this, exe_q]() { remove_never_recorded(exe_q); });
		row->addWidget(remove_btn);
		m_never_rows->addLayout(row);
	}
}

void GamesView::refresh_events_rows()
{
	if (!m_events_rows) return;
	clear_rows(m_events_rows);
	QWidget *host = m_events_rows->parentWidget();
	const auto today = collect_today_smart_events();
	if (today.empty()) {
		m_events_rows->addWidget(make_row_label(host, tr_text("PlayTape.Games.EventsEmpty", "Brak zdarzeń Smart Clips z dziś."), "PlayTapeDashboardMeta"));
		return;
	}
	const std::size_t shown = std::min<std::size_t>(today.size(), 6);
	for (std::size_t i = 0; i < shown; ++i) add_event_row(m_events_rows, host, today[i]);
}

} // namespace playtape::frontend
