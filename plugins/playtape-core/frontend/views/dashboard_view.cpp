#include "frontend/views/dashboard_view.hpp"

#include "core/clip_export_service.hpp"
#include "core/clip_index_manager.hpp"
#include "core/path_utils.hpp"
#include "frontend/game_icon_cache.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/workspace_theme.hpp"
#include "frontend/views/clip_text.hpp"
#include "frontend/views/empty_library.hpp"
#include "playtape/logic/capture_deck.hpp"

#include <QFile>
#include <QHash>
#include <QHBoxLayout>
#include <QLabel>
#include <QProcess>
#include <QPushButton>
#include <QResizeEvent>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace playtape::frontend {

namespace {

constexpr int kTileGap = 16;
constexpr int kMaxTiles = 6;

// Newest first, only clips whose file is still there.
std::vector<core::ClipMetadata> library_clips()
{
	std::vector<core::ClipMetadata> clips = core::ClipIndexManager::instance().get_all_clips();
	clips.erase(std::remove_if(clips.begin(), clips.end(),
				   [](const core::ClipMetadata &clip) {
					   return !QFile::exists(QString::fromStdString(clip.file_path));
				   }),
		    clips.end());
	std::stable_sort(clips.begin(), clips.end(), [](const core::ClipMetadata &a, const core::ClipMetadata &b) {
		return a.created_at > b.created_at;
	});
	return clips;
}

// The cached thumbnail; a missing one is requested and arrives through the library listener.
QPixmap thumbnail(const core::ClipMetadata &clip)
{
	QPixmap image;
	if (clip.thumbnail_path.empty() || !image.load(QString::fromStdString(clip.thumbnail_path))) {
		core::ClipIndexManager::instance().request_thumbnail(clip.id, true);
	}
	return image;
}

TileData tile_for(const core::ClipMetadata &clip, const QString &meta)
{
	TileData data;
	data.path = QString::fromStdString(clip.file_path);
	data.title = clip_title(clip);
	data.meta = meta;
	data.badge = clip_length(clip);
	data.tag = clip.is_smart_clip ? QString::fromStdString(clip.smart_event_type) : QString();
	data.favorite = clip.is_favorite;
	data.image = thumbnail(clip);
	return data;
}

TileData game_row(const core::ClipMetadata &newest, const QString &name)
{
	TileData row;
	row.title = name;
	row.meta = clip_day(newest.created_at);
	const QPixmap icon(game_icon_path(name));
	row.image = icon.isNull() ? thumbnail(newest) : icon;
	return row;
}

// One row per game, the one with the newest clip first.
QList<TileData> game_rows(const std::vector<core::ClipMetadata> &clips)
{
	QHash<QString, int> counts;
	QList<TileData> rows;
	for (const auto &clip : clips) {
		if (clip.game_name.empty()) continue;
		const QString name = QString::fromStdString(clip.game_name);
		if (counts[name]++ == 0 && rows.size() < 4) rows << game_row(clip, name);
	}
	for (TileData &row : rows) {
		row.meta = dotted({tr_text("PlayTape.Home.GameClips", "Klipy: %1").arg(counts.value(row.title)), row.meta});
	}
	return rows;
}

} // namespace

DashboardView::DashboardView(QWidget *parent) : QWidget(parent)
{
	setObjectName("PlayTapeDashboard");
	setAttribute(Qt::WA_StyledBackground, true);
	auto *column = new QVBoxLayout(this);
	column->setContentsMargins(32, 4, 32, 20);
	column->setSpacing(12);
	build_candidate_bar();
	column->addWidget(m_candidate_bar);
	m_pages = new QStackedWidget(this);
	m_library_page = build_library_page();
	m_empty = new EmptyLibrary(m_pages);
	m_pages->addWidget(m_library_page);
	m_pages->addWidget(m_empty);
	column->addWidget(m_pages, 1);
	connect_parts();
}

// D-01a: "is this a game?" for an unknown app in the foreground.
void DashboardView::build_candidate_bar()
{
	m_candidate_bar = new QFrame(this);
	m_candidate_bar->setObjectName("PlayTapeCandidateRow");
	auto *row = new QHBoxLayout(m_candidate_bar);
	row->setContentsMargins(14, 10, 14, 10);
	row->setSpacing(10);
	m_candidate_label = new QLabel(m_candidate_bar);
	m_candidate_label->setProperty("class", "PlayTapeCandidateText");
	m_candidate_label->setWordWrap(true);
	row->addWidget(m_candidate_label, 1);
	auto *mark = new QPushButton(tr_text("PlayTape.Discovery.MarkGame", "To gra — nagrywaj"), m_candidate_bar);
	mark->setProperty("class", "PlayTapePrimaryBtn");
	connect(mark, &QPushButton::clicked, this, &DashboardView::mark_game_requested);
	row->addWidget(mark);
	auto *ignore = new QPushButton(tr_text("PlayTape.Discovery.Ignore", "Nigdy nie nagrywaj"), m_candidate_bar);
	ignore->setProperty("class", "PlayTapeSecondaryBtn");
	connect(ignore, &QPushButton::clicked, this, &DashboardView::ignore_game_requested);
	row->addWidget(ignore);
	m_candidate_bar->hide();
}

QHBoxLayout *DashboardView::build_recent_heading(QWidget *page)
{
	auto *row = new QHBoxLayout();
	auto *heading = new QLabel(tr_text("PlayTape.Home.RecentClips", "Ostatnie klipy"), page);
	heading->setObjectName("PlayTapeRecentHeading");
	row->addWidget(heading);
	row->addStretch(1);
	auto *library = new QPushButton(tr_text("PlayTape.Dashboard.Library", "Zobacz bibliotekę"), page);
	library->setObjectName("PlayTapeDashboardLibrary");
	library->setProperty("class", "PlayTapeDashboardLink");
	library->setIcon(IconHelper::arrow_right_icon(16, theme_color("@accent@")));
	library->setLayoutDirection(Qt::RightToLeft); // the arrow follows the text
	library->setCursor(Qt::PointingHandCursor);
	connect(library, &QPushButton::clicked, this, &DashboardView::library_requested);
	row->addWidget(library);
	return row;
}

QWidget *DashboardView::build_library_page()
{
	auto *page = new QWidget(m_pages);
	auto *column = new QVBoxLayout(page);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(17);
	auto *top = new QHBoxLayout();
	top->setSpacing(24);
	m_hero = new HeroCard(page);
	top->addWidget(m_hero, 1);
	m_panel = new SessionPanel(page);
	top->addWidget(m_panel);
	column->addLayout(top, 1);
	column->addLayout(build_recent_heading(page));
	auto *tiles = new QHBoxLayout();
	tiles->setSpacing(kTileGap);
	for (int i = 0; i < kMaxTiles; ++i) {
		auto *tile = new ClipTile(ClipTile::Look::Card, page);
		tile->setObjectName("PlayTapeRecentTile");
		connect(tile, &QAbstractButton::clicked, this, [this, tile]() { emit play_requested(tile->data().path); });
		tiles->addWidget(tile, 0, Qt::AlignTop);
		m_tiles << tile;
	}
	tiles->addStretch(1);
	column->addLayout(tiles);
	return page;
}

void DashboardView::connect_parts()
{
	connect(m_hero, &HeroCard::play_requested, this, &DashboardView::play_requested);
	connect(m_hero, &HeroCard::trim_requested, this, &DashboardView::trim_requested);
	connect(m_hero, &HeroCard::share_requested, this, &DashboardView::share_requested);
	connect(m_panel, &SessionPanel::play_requested, this, &DashboardView::play_requested);
	connect(m_panel, &SessionPanel::library_requested, this, &DashboardView::library_requested);
	connect(m_panel, &SessionPanel::games_requested, this, &DashboardView::games_requested);
	connect(m_panel, &SessionPanel::short_clip_requested, this, &DashboardView::short_clip_requested);
	connect(m_panel, &SessionPanel::mark_moment_requested, this, &DashboardView::mark_moment_requested);
	connect(m_empty, &EmptyLibrary::change_hotkey_requested, this, &DashboardView::hotkey_settings_requested);
	connect(m_empty, &EmptyLibrary::audio_settings_requested, this, &DashboardView::audio_settings_requested);
	connect(m_empty, &EmptyLibrary::open_folder_requested, this, &DashboardView::open_folder_requested);
}

void DashboardView::set_state(const SessionInfo &session, const CaptureView &capture)
{
	const bool session_changed = session.active != m_session.active || session.game != m_session.game;
	const bool saving_changed = (capture.kind == logic::DeckKind::Saving) != (m_capture.kind == logic::DeckKind::Saving);
	m_session = session;
	m_capture = capture;
	m_panel->set_state(session, capture);
	m_empty->set_capture(capture.save_hotkey, capture.buffer_seconds);
	m_candidate_bar->setVisible(!session.candidate_exe.isEmpty());
	if (m_candidate_bar->isVisibleTo(this)) {
		m_candidate_label->setText(
			tr_text("PlayTape.Discovery.Question", "<b>%1</b> (%2) działał na pełnym ekranie. Czy to gra?")
				.arg(session.candidate.toHtmlEscaped(), session.candidate_exe.toHtmlEscaped()));
	}
	if (session_changed || saving_changed) refresh_clips();
}

void DashboardView::show_hero(const core::ClipMetadata &clip)
{
	m_hero_title = clip_title(clip);
	const QString size = clip.width > 0 ? QString::number(clip.width) + QString::fromUtf8("×") +
						      QString::number(clip.height)
					    : QString();
	m_hero_meta = dotted({clip_game(clip), clip_length(clip), size, clip_size(clip), clip_day(clip.created_at)});
	const QString path = QString::fromStdString(clip.file_path);
	const QPixmap poster = path == m_poster_for ? QPixmap(m_poster_path) : QPixmap();
	m_hero->set_clip(path, m_hero_title, m_hero_meta, poster.isNull() ? thumbnail(clip) : poster);
	if (poster.isNull()) request_poster(clip);
}

// The library thumbnails are 480 px wide, too soft for the cover: one frame of the newest clip is
// extracted at a larger size, only while the page is on screen.
void DashboardView::request_poster(const core::ClipMetadata &clip)
{
	const QString path = QString::fromStdString(clip.file_path);
	const QString ffmpeg = core::ClipExportService::find_ffmpeg_executable();
	const bool can_extract = !ffmpeg.isEmpty() && clip.duration_seconds > 0.0;
	if (!isVisible() || m_poster_job) return;
	if (!can_extract) return;
	const QString out = QString::fromStdString(core::ClipIndexManager::instance().get_thumbnail_cache_dir()) +
			    QStringLiteral("/hero_poster.jpg"); // PT_NO_LOC
	m_poster_job = new QProcess(this);
	connect(m_poster_job, &QProcess::finished, this, [this, path, out](int exit_code) {
		m_poster_job->deleteLater();
		m_poster_job = nullptr;
		if (exit_code != 0) return;
		m_poster_for = path;
		m_poster_path = out;
		if (m_hero->clip_path() == path) m_hero->set_clip(path, m_hero_title, m_hero_meta, QPixmap(out));
	});
	connect(m_poster_job, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
		if (error != QProcess::FailedToStart) return;
		m_poster_job->deleteLater();
		m_poster_job = nullptr;
	});
	m_poster_job->start(ffmpeg, {QStringLiteral("-y"), QStringLiteral("-ss"),
				     QString::number(clip.duration_seconds * 0.4, 'f', 2), QStringLiteral("-i"), path,
				     QStringLiteral("-vf"), QStringLiteral("thumbnail=30,scale=1600:-2,format=yuvj420p"),
				     QStringLiteral("-frames:v"), QStringLiteral("1"), QStringLiteral("-update"),
				     QStringLiteral("1"), out});
}

// The clips after the cover one; while a save runs the first place holds its placeholder.
void DashboardView::show_recent(const std::vector<core::ClipMetadata> &clips)
{
	m_tile_count = 0;
	// With the session list on screen the placeholder is its first row (show_session_clips).
	if (m_capture.kind == logic::DeckKind::Saving && !saving_in_session_panel()) {
		TileData pending;
		pending.title = tr_text("PlayTape.ReplayStatus.Saving", "Zapisywanie klipu…");
		m_tiles[0]->set_look(ClipTile::Look::Pending);
		m_tiles[0]->set_data(pending);
		m_tile_count = 1;
	}
	const int placeholders = m_tile_count;
	add_recent_tiles(clips, !m_session.active ? 0 : session_start());
	// Nothing older than this session: show the session's clips rather than an empty row.
	if (m_tile_count == placeholders && m_session.active) add_recent_tiles(clips, 0);
}

// Clips older than `before` (0 = all), skipping the one on the cover.
void DashboardView::add_recent_tiles(const std::vector<core::ClipMetadata> &clips, qint64 before)
{
	for (size_t i = 1; i < clips.size() && m_tile_count < kMaxTiles; ++i) {
		const core::ClipMetadata &clip = clips[i];
		if (before > 0 && clip.created_at >= before) continue;
		m_tiles[m_tile_count]->set_look(ClipTile::Look::Card);
		m_tiles[m_tile_count]->set_data(
			tile_for(clip, dotted({clip_game(clip), clip_day(clip.created_at), clip_size(clip)})));
		++m_tile_count;
	}
}

bool DashboardView::saving_in_session_panel() const
{
	return m_capture.kind == logic::DeckKind::Saving && m_session.active &&
	       logic::session_panel_width(window()->width()) > 0;
}

qint64 DashboardView::session_start() const
{
	return QDateTime::currentSecsSinceEpoch() - m_session.seconds - 5;
}

void DashboardView::show_session_clips(const std::vector<core::ClipMetadata> &clips)
{
	QList<TileData> rows;
	if (saving_in_session_panel()) {
		TileData pending;
		pending.title = tr_text("PlayTape.ReplayStatus.Saving", "Zapisywanie klipu…");
		pending.meta = dotted({QString::number(m_capture.buffer_seconds) + QStringLiteral(" s"),
				       tr_text("PlayTape.Deck.Now", "teraz")});
		pending.pending = true;
		rows << pending;
	}
	int total = 0;
	for (const auto &clip : clips) {
		if (!m_session.active || clip.created_at < session_start()) break;
		++total;
		if (rows.size() == 3) continue;
		const QString time = QDateTime::fromSecsSinceEpoch(clip.created_at).toString(QStringLiteral("HH:mm"));
		const QString marked = clip.highlight_marker_sec >= 0.0
					       ? tr_text("PlayTape.Home.Marked", "oznaczony moment")
					       : QString();
		rows << tile_for(clip, dotted({time, marked}));
	}
	m_panel->set_clips(rows, total, game_rows(clips));
}

void DashboardView::refresh_clips()
{
	m_stale = !isVisible();
	const std::vector<core::ClipMetadata> clips = library_clips();
	m_pages->setCurrentWidget(clips.empty() ? static_cast<QWidget *>(m_empty) : m_library_page);
	if (clips.empty()) return;
	show_hero(clips.front());
	show_recent(clips);
	show_session_clips(clips);
	fit_layout();
}

void DashboardView::show_empty_for_tour()
{
	m_pages->setCurrentWidget(m_empty);
}

bool DashboardView::has_clips() const
{
	return m_pages->currentWidget() == m_library_page;
}

void DashboardView::fit_layout()
{
	const int panel = logic::session_panel_width(window()->width());
	m_panel->setVisible(panel > 0);
	if (panel > 0) {
		m_panel->setFixedWidth(panel);
		m_panel->set_quick_actions_visible(panel >= 424);
	}
	// The mockup's air under the tiles, given up first when the window is short.
	const int side = window()->width() < 1180 ? 24 : 32;
	layout()->setContentsMargins(side, 4, side, height() >= 760 ? 40 : 16);
	const int content = width() - layout()->contentsMargins().left() - layout()->contentsMargins().right();
	const int columns = logic::recent_clip_columns(content);
	const int tile = (content - kTileGap * (columns - 1)) / columns;
	for (int i = 0; i < m_tiles.size(); ++i) {
		m_tiles[i]->setFixedSize(tile, ClipTile::card_height(tile));
		m_tiles[i]->setVisible(i < columns && i < m_tile_count);
	}
}

void DashboardView::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	fit_layout();
}

void DashboardView::showEvent(QShowEvent *event)
{
	QWidget::showEvent(event);
	// The first fill happens before the page is visible; fill again to get the large cover.
	if (m_stale || m_poster_for.isEmpty()) refresh_clips();
}

} // namespace playtape::frontend
