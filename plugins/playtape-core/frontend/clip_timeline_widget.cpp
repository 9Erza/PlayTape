#include "clip_timeline_widget.hpp"
#include "../core/clip_export_service.hpp"
#include "../core/logger.hpp"
#include "playtape/logic/filmstrip.hpp"

#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QFileInfo>
#include <QDir>
#include <QCryptographicHash>
#include <algorithm>
#include <tuple>

namespace playtape::frontend {
namespace {

constexpr int kFilmstripFrames = 8;

// Loads frame_1..N.jpg from temp_dir; missing/unreadable tiles are skipped.
QVector<FilmstripThumbnail> load_filmstrip_frames(const QString &temp_dir, qint64 step_ms, int frames)
{
	QVector<FilmstripThumbnail> out;
	for (int i = 1; i <= frames; ++i) {
		const QString frame_path = QString("%1/frame_%2.jpg").arg(temp_dir).arg(i);
		if (!QFileInfo::exists(frame_path)) {
			continue;
		}
		const QPixmap pm(frame_path);
		if (!pm.isNull()) {
			out.append({i * step_ms, pm});
		}
	}
	return out;
}

bool filmstrip_fully_cached(const QString &temp_dir, int frames)
{
	for (int i = 1; i <= frames; ++i) {
		if (!QFileInfo::exists(QString("%1/frame_%2.jpg").arg(temp_dir).arg(i))) {
			return false;
		}
	}
	return true;
}

// ED-03: one input seek per tile (see logic/filmstrip.hpp). Output names are concatenated, not
// built with QString::arg(): arg() treated "%01" in the old "frame_%%01d" as its own placeholder,
// so ffmpeg got "frame_%<dir>d.jpg" and the filmstrip never appeared.
QStringList filmstrip_ffmpeg_args(const QString &clip_path, const QString &temp_dir, qint64 duration_ms)
{
	const auto seeks = logic::filmstrip_seek_times(duration_ms / 1000.0, kFilmstripFrames);
	QStringList args;
	// Keep the filmstrip from grabbing every core while the user is already
	// playing or scrubbing the clip; it is generated once and then cached.
	args << "-v" << "error" << "-y" << "-filter_threads" << "1";
	for (double t : seeks) {
		args << "-threads" << "1" << "-ss" << QString::number(t, 'f', 3) << "-i"
		     << QDir::toNativeSeparators(clip_path);
	}
	for (int i = 0; i < static_cast<int>(seeks.size()); ++i) {
		args << "-map" << QString("%1:v:0").arg(i) << "-frames:v" << "1" << "-vf" << "scale=160:90"
		     << QDir::toNativeSeparators(temp_dir + "/frame_" + QString::number(i + 1) + ".jpg");
	}
	return args;
}

} // namespace

ClipTimelineWidget::ClipTimelineWidget(QWidget *parent)
	: QWidget(parent)
{
	setMinimumHeight(74);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	setMouseTracking(true);
}

ClipTimelineWidget::~ClipTimelineWidget()
{
	clear_filmstrip();
}

void ClipTimelineWidget::set_duration(qint64 ms)
{
	const qint64 new_duration = std::max<qint64>(1000, ms);
	if (new_duration != m_view.duration_ms) {
		m_view.reset(new_duration); // ED-01c: a new clip starts unzoomed
	}
	m_duration_ms = new_duration;
	m_in_ms = std::clamp<qint64>(m_in_ms, 0, m_duration_ms);
	m_out_ms = std::clamp<qint64>(m_out_ms, m_in_ms + 100, m_duration_ms);
	m_position_ms = std::clamp<qint64>(m_position_ms, 0, m_duration_ms);
	update();
}

void ClipTimelineWidget::set_position(qint64 ms)
{
	qint64 clamped = std::clamp<qint64>(ms, 0, m_duration_ms);
	if (clamped != m_position_ms) {
		m_position_ms = clamped;
		if (m_drag_mode == DragMode::None) {
			m_view.ensure_visible(m_position_ms); // ED-01c: playback pages a zoomed view
		}
		update();
	}
}

void ClipTimelineWidget::set_in_point(qint64 ms)
{
	qint64 clamped = std::clamp<qint64>(ms, 0, m_out_ms - 200);
	if (clamped != m_in_ms) {
		m_in_ms = clamped;
		emit range_changed(m_in_ms, m_out_ms);
		update();
	}
}

void ClipTimelineWidget::set_out_point(qint64 ms)
{
	qint64 clamped = std::clamp<qint64>(ms, m_in_ms + 200, m_duration_ms);
	if (clamped != m_out_ms) {
		m_out_ms = clamped;
		emit range_changed(m_in_ms, m_out_ms);
		update();
	}
}

void ClipTimelineWidget::set_highlight_marker(qint64 ms)
{
	m_highlight_marker_ms = ms;
	update();
}

void ClipTimelineWidget::reset_range()
{
	m_in_ms = 0;
	m_out_ms = m_duration_ms;
	emit range_changed(m_in_ms, m_out_ms);
	update();
}

void ClipTimelineWidget::clear_filmstrip()
{
	if (m_thumbnail_proc) {
		m_thumbnail_proc->disconnect(this);
		m_thumbnail_proc->kill();
	}
	release_thumbnail_proc();
	m_thumbnails.clear();
	update();
}

void ClipTimelineWidget::release_thumbnail_proc()
{
	if (m_thumbnail_proc) {
		m_thumbnail_proc->deleteLater();
		m_thumbnail_proc = nullptr;
	}
}

void ClipTimelineWidget::finish_filmstrip_load(int exit_code, const QString &temp_dir, qint64 step_ms,
					       int frames)
{
	if (exit_code == 0) {
		m_thumbnails = load_filmstrip_frames(temp_dir, step_ms, frames);
		Logger::info(QString("Loaded %1 filmstrip thumbnails for timeline").arg(m_thumbnails.size()).toStdString());
		update();
	} else {
		if (m_thumbnail_proc) {
			const QString err = QString::fromUtf8(m_thumbnail_proc->readAllStandardError());
			Logger::warning(QString("Filmstrip generation exited with code %1: %2").arg(exit_code).arg(err).toStdString());
		}
	}
	release_thumbnail_proc();
}

void ClipTimelineWidget::load_filmstrip(const QString &clip_path, qint64 duration_ms)
{
	clear_filmstrip();
	set_duration(duration_ms);

	QString ffmpeg_bin = core::ClipExportService::find_ffmpeg_executable();
	if (ffmpeg_bin.isEmpty()) {
		return;
	}
	if (!QFileInfo::exists(clip_path)) {
		return;
	}
	if (duration_ms <= 0) {
		return;
	}

	QString hash = QString::fromUtf8(QCryptographicHash::hash(clip_path.toUtf8(), QCryptographicHash::Md5).toHex());
	QString temp_dir = QDir::tempPath() + "/playtape_filmstrips/" + hash;
	QDir().mkpath(temp_dir);

	// Generate evenly spaced thumbnails (8 tiles, cached per clip path).
	const qint64 step_ms = duration_ms / (kFilmstripFrames + 1);

	if (filmstrip_fully_cached(temp_dir, kFilmstripFrames)) {
		m_thumbnails = load_filmstrip_frames(temp_dir, step_ms, kFilmstripFrames);
		update();
		return;
	}

	// Launch background process to extract frames
	m_thumbnail_proc = new QProcess(this);
	connect(m_thumbnail_proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
		[this, temp_dir, step_ms](int exit_code, QProcess::ExitStatus) {
			finish_filmstrip_load(exit_code, temp_dir, step_ms, kFilmstripFrames);
		});

	connect(m_thumbnail_proc, &QProcess::errorOccurred, this,
		[this](QProcess::ProcessError) { release_thumbnail_proc(); });

	m_thumbnail_proc->start(ffmpeg_bin, filmstrip_ffmpeg_args(clip_path, temp_dir, duration_ms));
}

int ClipTimelineWidget::x_from_ms(qint64 ms) const
{
	if (m_duration_ms <= 0) return MARGIN_X;
	int track_width = width() - (2 * MARGIN_X);
	if (track_width <= 0) return MARGIN_X;

	// ED-01c: off-screen times land outside the track (painting is clipped to it).
	const double x = m_view.x_of(ms, track_width);
	return MARGIN_X + static_cast<int>(std::clamp(x, -10000.0, 10000.0 + track_width));
}

qint64 ClipTimelineWidget::ms_from_x(int x) const
{
	int track_width = width() - (2 * MARGIN_X);
	if (track_width <= 0) return 0;
	return m_view.ms_at(x - MARGIN_X, track_width);
}

void ClipTimelineWidget::reset_zoom()
{
	m_view.reset(m_duration_ms);
	update();
}

void ClipTimelineWidget::wheelEvent(QWheelEvent *event)
{
	const int track_width = width() - (2 * MARGIN_X);
	const QPoint delta = event->angleDelta();
	const int notches_y = delta.y();
	if (m_duration_ms <= 0 || track_width <= 0) {
		event->ignore();
		return;
	}
	if (event->modifiers() & Qt::ControlModifier) {
		if (notches_y == 0) {
			event->ignore();
			return;
		}
		const qint64 anchor = ms_from_x(static_cast<int>(event->position().x()));
		m_view.zoom_at(anchor, std::pow(1.25, notches_y / 120.0));
		event->accept();
		update();
		return;
	}
	if (!m_view.zoomed()) {
		event->ignore(); // let the page scroll
		return;
	}
	// Vertical or horizontal wheel scrolls a zoomed timeline by a tenth of the view per notch.
	const int notches = delta.x() != 0 ? delta.x() : notches_y;
	m_view.scroll_by(-static_cast<qint64>(notches / 120.0 * m_view.span_ms / 10.0));
	event->accept();
	update();
}

QRect ClipTimelineWidget::in_handle_rect() const
{
	int in_x = x_from_ms(m_in_ms);
	return QRect(in_x - 2, track_top(), HANDLE_WIDTH, track_height());
}

QRect ClipTimelineWidget::out_handle_rect() const
{
	int out_x = x_from_ms(m_out_ms);
	return QRect(out_x - HANDLE_WIDTH + 2, track_top(), HANDLE_WIDTH, track_height());
}

QRect ClipTimelineWidget::playhead_head_rect() const
{
	int pos_x = x_from_ms(m_position_ms);
	return QRect(pos_x - 6, 4, 12, 14);
}

bool ClipTimelineWidget::near_in_handle(const QPoint &pos) const
{
	return in_handle_rect().adjusted(-4, -4, 4, 4).contains(pos) ||
	       std::abs(pos.x() - x_from_ms(m_in_ms)) <= 6;
}

bool ClipTimelineWidget::near_out_handle(const QPoint &pos) const
{
	return out_handle_rect().adjusted(-4, -4, 4, 4).contains(pos) ||
	       std::abs(pos.x() - x_from_ms(m_out_ms)) <= 6;
}

bool ClipTimelineWidget::near_playhead(const QPoint &pos) const
{
	return playhead_head_rect().adjusted(-3, -3, 3, 3).contains(pos) ||
	       std::abs(pos.x() - x_from_ms(m_position_ms)) <= 5;
}

void ClipTimelineWidget::paint_perforation(QPainter &p, int track_w)
{
	// AP-05b: filmstrip perforation motif above the track (mock C 10%).
	p.setPen(Qt::NoPen);
	p.setBrush(QColor("#05060A"));
	for (int x = MARGIN_X; x + 12 < MARGIN_X + track_w; x += 26) {
		p.drawRoundedRect(QRect(x, 22, 12, 6), 2, 2);
	}
}

void ClipTimelineWidget::paint_ruler(QPainter &p, int w, int track_w)
{
	// 1. Time Ruler (0 .. 18px)
	p.fillRect(QRect(0, 0, w, 18), QColor("#171233"));
	p.setPen(QPen(QColor("#332B63"), 1));
	p.drawLine(0, 18, w, 18);

	paint_perforation(p, track_w);

	// ED-01c: ticks over the visible window, spaced so labels never overlap.
	p.save();
	p.setClipRect(QRect(0, 0, w, height()));
	const qint64 step_ms = logic::ruler_step_ms(m_view.span_ms, track_w);
	p.setFont(QFont("Segoe UI", 8));
	const qint64 first_tick = ((m_view.start_ms + step_ms - 1) / step_ms) * step_ms;
	for (qint64 tick_ms = first_tick; tick_ms <= m_view.end_ms(); tick_ms += step_ms) {
		const int tx = x_from_ms(tick_ms);

		p.setPen(QPen(QColor("#4F4390"), 1));
		p.drawLine(tx, 12, tx, 18);

		const qint64 sec = (tick_ms / 1000) % 60;
		const qint64 min = (tick_ms / 1000) / 60;
		const QString label = QString("%1:%2").arg(min, 2, 10, QChar('0')).arg(sec, 2, 10, QChar('0'));
		p.setPen(QColor("#A8A4C9"));
		p.drawText(QRect(tx - 20, 1, 40, 12), Qt::AlignCenter, label);
	}
	p.restore();
}

void ClipTimelineWidget::paint_zoom_bar(QPainter &p, int track_w)
{
	// ED-01c: while zoomed, a thin bar on the ruler shows which part of the clip is visible.
	if (!m_view.zoomed()) {
		return;
	}
	const double frac_start = static_cast<double>(m_view.start_ms) / m_duration_ms;
	const double frac_span = static_cast<double>(m_view.span_ms) / m_duration_ms;
	const int bar_x = MARGIN_X + static_cast<int>(frac_start * track_w);
	const int bar_w = std::max(6, static_cast<int>(frac_span * track_w));
	p.fillRect(QRect(MARGIN_X, 16, track_w, 2), QColor("#332B63"));
	p.fillRect(QRect(bar_x, 16, bar_w, 2), QColor("#7A5CFF"));
}

void ClipTimelineWidget::paint_handles(QPainter &p)
{
	// 5. IN Handle (Left bracket grip)
	const QRect in_box = in_handle_rect();
	QPainterPath in_path;
	in_path.addRoundedRect(in_box, 3, 3);
	p.fillPath(in_path, m_hover_in ? QColor("#2A9D7F") : QColor("#1E7A5F"));
	p.setPen(QPen(QColor("#5FD4AE"), 1));
	p.drawPath(in_path);

	// Grip lines on IN handle
	p.setPen(QPen(QColor("#ffffff"), 1));
	p.drawLine(in_box.center().x(), in_box.top() + 8, in_box.center().x(), in_box.bottom() - 8);

	// 6. OUT Handle (Right bracket grip)
	const QRect out_box = out_handle_rect();
	QPainterPath out_path;
	out_path.addRoundedRect(out_box, 3, 3);
	p.fillPath(out_path, m_hover_out ? QColor("#D14F6B") : QColor("#B03A50"));
	p.setPen(QPen(QColor("#FF8FA3"), 1));
	p.drawPath(out_path);

	// Grip lines on OUT handle
	p.setPen(QPen(QColor("#ffffff"), 1));
	p.drawLine(out_box.center().x(), out_box.top() + 8, out_box.center().x(), out_box.bottom() - 8);
}

void ClipTimelineWidget::paint_highlight_marker(QPainter &p)
{
	// 6.5. Smart Highlight Marker (M4-B)
	if (m_highlight_marker_ms < 0 || m_highlight_marker_ms > m_duration_ms) {
		return;
	}
	const int mark_x = x_from_ms(m_highlight_marker_ms);
	p.setPen(QPen(QColor("#B79CFF"), 2, Qt::DashLine));
	p.drawLine(mark_x, track_top(), mark_x, track_bottom());

	QPolygon diamond;
	diamond << QPoint(mark_x, 4) << QPoint(mark_x + 5, 10) << QPoint(mark_x, 16) << QPoint(mark_x - 5, 10);
	p.setBrush(QColor("#7A5CFF"));
	p.setPen(QPen(QColor("#ffffff"), 1));
	p.drawPolygon(diamond);
}

void ClipTimelineWidget::paint_playhead(QPainter &p, int pos_x)
{
	// 7. Playhead
	p.setPen(QPen(QColor("#ffffff"), 2));
	p.drawLine(pos_x, track_top(), pos_x, track_bottom());

	// Playhead top head
	const QRect head = playhead_head_rect();
	QPainterPath head_path;
	head_path.moveTo(head.left(), head.top());
	head_path.lineTo(head.right(), head.top());
	head_path.lineTo(head.right(), head.top() + 7);
	head_path.lineTo(head.center().x(), head.bottom());
	head_path.lineTo(head.left(), head.top() + 7);
	head_path.closeSubpath();

	p.fillPath(head_path, m_hover_playhead ? QColor("#B79CFF") : QColor("#7A5CFF"));
	p.setPen(QPen(QColor("#ffffff"), 1));
	p.drawPath(head_path);
}

void ClipTimelineWidget::paint_filmstrip_tiles(QPainter &p, int track_w)
{
	if (m_thumbnails.isEmpty()) {
		paint_filmstrip_placeholder(p, track_w);
		return;
	}

	// Each frame covers an equal share of the clip (ED-03); placed by time so zooming stretches it.
	const int thumb_count = m_thumbnails.size();
	for (int i = 0; i < thumb_count; ++i) {
		const int x0 = x_from_ms(m_duration_ms * i / thumb_count);
		const int x1 = x_from_ms(m_duration_ms * (i + 1) / thumb_count);
		const bool off_screen = (x1 < MARGIN_X) || (x0 > MARGIN_X + track_w);
		if (off_screen) {
			continue;
		}
		QRect tile_rect(x0, track_top(), std::max(1, x1 - x0), track_height());
		p.drawPixmap(tile_rect, m_thumbnails[i].pixmap);
	}
}

void ClipTimelineWidget::paint_filmstrip_placeholder(QPainter &p, int track_w)
{
	// Placeholder filmstrip design
	p.setPen(QPen(QColor("#211A4D"), 1));
	for (int x = MARGIN_X; x < MARGIN_X + track_w; x += 32) {
		p.drawLine(x, track_top(), x, track_bottom());
	}
}

void ClipTimelineWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	int w = width();
	int track_w = w - (2 * MARGIN_X);
	if (track_w <= 0) return;

	int in_x = x_from_ms(m_in_ms);
	int out_x = x_from_ms(m_out_ms);
	int pos_x = x_from_ms(m_position_ms);

	paint_ruler(p, w, track_w);
	paint_zoom_bar(p, track_w);

	// Track content is clipped so off-screen parts of a zoomed timeline never spill into the margins.
	p.save();
	p.setClipRect(QRect(MARGIN_X - 2, 0, track_w + 4, height()));

	// 2. Filmstrip / Track Area
	QRect track_rect(MARGIN_X, track_top(), track_w, track_height());
	p.fillRect(track_rect, QColor("#0A0914"));

	paint_filmstrip_tiles(p, track_w);

	// 3. Darken outside range
	p.fillRect(QRect(MARGIN_X, track_top(), std::max(0, in_x - MARGIN_X), track_height()), QColor(8, 10, 14, 190));
	p.fillRect(QRect(out_x, track_top(), std::max(0, (MARGIN_X + track_w) - out_x), track_height()), QColor(8, 10, 14, 190));

	// 4. Highlight Selection Range [in_x, out_x]
	QRect sel_rect(in_x, track_top(), std::max(1, out_x - in_x), track_height());
	p.fillRect(sel_rect, QColor(122, 92, 255, 35));

	// Selection Top/Bottom glowing bar
	p.setPen(QPen(QColor("#7A5CFF"), 2));
	p.drawLine(in_x, track_top() + 1, out_x, track_top() + 1);
	p.drawLine(in_x, track_bottom() - 1, out_x, track_bottom() - 1);

	paint_handles(p);
	paint_highlight_marker(p);
	paint_playhead(p, pos_x);
	p.restore();
}

void ClipTimelineWidget::mousePressEvent(QMouseEvent *event)
{
	if (event->button() != Qt::LeftButton) {
		return;
	}

	const int mx = event->pos().x();

	m_drag_start_x = mx;
	m_drag_start_in_ms = m_in_ms;
	m_drag_start_out_ms = m_out_ms;

	if (near_in_handle(event->pos())) {
		m_drag_mode = DragMode::DraggingInHandle;
		setCursor(Qt::SizeHorCursor);
	} else if (near_out_handle(event->pos())) {
		m_drag_mode = DragMode::DraggingOutHandle;
		setCursor(Qt::SizeHorCursor);
	} else if (near_playhead(event->pos())) {
		m_drag_mode = DragMode::SeekingPlayhead;
		setCursor(Qt::PointingHandCursor);
	} else if (event->modifiers() & Qt::AltModifier) {
		m_drag_mode = DragMode::ShiftingRange;
		setCursor(Qt::ClosedHandCursor);
	} else {
		// Direct seek anywhere clicked
		m_drag_mode = DragMode::SeekingPlayhead;
		m_position_ms = ms_from_x(mx);
		emit position_changed(m_position_ms);
		emit seek_requested(m_position_ms);
		setCursor(Qt::PointingHandCursor);
		update();
	}
}

void ClipTimelineWidget::apply_drag(int mx)
{
	switch (m_drag_mode) {
	case DragMode::DraggingInHandle:
		m_in_ms = std::clamp<qint64>(ms_from_x(mx), 0, m_out_ms - 200);
		emit range_changed(m_in_ms, m_out_ms);
		update();
		break;
	case DragMode::DraggingOutHandle:
		m_out_ms = std::clamp<qint64>(ms_from_x(mx), m_in_ms + 200, m_duration_ms);
		emit range_changed(m_in_ms, m_out_ms);
		update();
		break;
	case DragMode::SeekingPlayhead:
		m_position_ms = ms_from_x(mx);
		emit position_changed(m_position_ms);
		emit seek_requested(m_position_ms);
		update();
		break;
	case DragMode::ShiftingRange: {
		const qint64 range_len = m_drag_start_out_ms - m_drag_start_in_ms;
		const qint64 delta_ms = ms_from_x(mx) - ms_from_x(m_drag_start_x);
		const qint64 new_in = std::clamp<qint64>(m_drag_start_in_ms + delta_ms, 0, m_duration_ms - range_len);
		m_in_ms = new_in;
		m_out_ms = new_in + range_len;
		emit range_changed(m_in_ms, m_out_ms);
		update();
		break;
	}
	case DragMode::None:
		break;
	}
}

void ClipTimelineWidget::update_hover(const QMouseEvent *event)
{
	const bool h_in = near_in_handle(event->pos());
	const bool h_out = near_out_handle(event->pos());
	const bool h_play = near_playhead(event->pos());

	const bool hover_changed = std::tie(h_in, h_out, h_play) != std::tie(m_hover_in, m_hover_out, m_hover_playhead);
	if (hover_changed) {
		m_hover_in = h_in;
		m_hover_out = h_out;
		m_hover_playhead = h_play;
		update();
	}

	const int mx = event->pos().x();
	const bool over_range = (mx >= x_from_ms(m_in_ms)) && (mx <= x_from_ms(m_out_ms));
	if (h_in || h_out) {
		setCursor(Qt::SizeHorCursor);
	} else if (h_play) {
		setCursor(Qt::PointingHandCursor);
	} else if (over_range && (event->pos().y() >= track_top())) {
		setCursor(Qt::PointingHandCursor);
	} else {
		setCursor(Qt::ArrowCursor);
	}
}

void ClipTimelineWidget::mouseMoveEvent(QMouseEvent *event)
{
	if (m_drag_mode == DragMode::None) {
		update_hover(event);
		return;
	}

	apply_drag(event->pos().x());
}

void ClipTimelineWidget::mouseReleaseEvent(QMouseEvent *)
{
	m_drag_mode = DragMode::None;
	setCursor(Qt::ArrowCursor);
	update();
}

void ClipTimelineWidget::leaveEvent(QEvent *)
{
	if (m_drag_mode == DragMode::None) {
		m_hover_in = false;
		m_hover_out = false;
		m_hover_playhead = false;
		update();
	}
}

} // namespace playtape::frontend
