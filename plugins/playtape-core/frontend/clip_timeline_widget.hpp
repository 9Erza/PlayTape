#pragma once

#include <QWidget>
#include <QPixmap>
#include <QVector>
#include <QProcess>
#include <cstdint>

#include "playtape/logic/timeline_view.hpp"

namespace playtape::frontend {

struct FilmstripThumbnail {
	qint64 timestamp_ms = 0;
	QPixmap pixmap;
};

class ClipTimelineWidget : public QWidget {
	Q_OBJECT

public:
	explicit ClipTimelineWidget(QWidget *parent = nullptr);
	~ClipTimelineWidget() override;

	void set_duration(qint64 ms);
	void set_position(qint64 ms);
	void set_in_point(qint64 ms);
	void set_out_point(qint64 ms);
	void set_highlight_marker(qint64 ms);
	void reset_range();

	qint64 duration() const { return m_duration_ms; }
	qint64 position() const { return m_position_ms; }

	void load_filmstrip(const QString &clip_path, qint64 duration_ms);
	void clear_filmstrip();

	// ED-01c: Ctrl+wheel zooms around the cursor, the wheel scrolls a zoomed timeline.
	bool is_zoomed() const { return m_view.zoomed(); }
	void reset_zoom();
	// The zoom slider: 0 (whole clip) to 100, around the playhead.
	void set_zoom_level(int level);

signals:
	void position_changed(qint64 ms);
	void range_changed(qint64 in_ms, qint64 out_ms);
	void seek_requested(qint64 ms);
	void zoom_changed(int level);

protected:
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void mouseReleaseEvent(QMouseEvent *event) override;
	void leaveEvent(QEvent *event) override;
	void wheelEvent(QWheelEvent *event) override;

private:
	enum class DragMode {
		None,
		SeekingPlayhead,
		DraggingInHandle,
		DraggingOutHandle,
		ShiftingRange
	};

	int x_from_ms(qint64 ms) const;
	qint64 ms_from_x(int x) const;
	QRect in_handle_rect() const;
	QRect out_handle_rect() const;
	QRect playhead_head_rect() const;
	bool near_in_handle(const QPoint &pos) const;
	bool near_out_handle(const QPoint &pos) const;
	bool near_playhead(const QPoint &pos) const;
	void paint_filmstrip_tiles(QPainter &p, int track_w);
	void paint_filmstrip_placeholder(QPainter &p, int track_w);
	void update_hover(const QMouseEvent *event);
	void paint_ruler(QPainter &p, int track_w);
	void paint_time_tag(QPainter &p);
	void paint_range(QPainter &p, int track_w);
	void paint_zoom_bar(QPainter &p, int track_w);
	void paint_handles(QPainter &p);
	void paint_highlight_marker(QPainter &p);
	void paint_playhead(QPainter &p);
	void apply_drag(int mx);
	void finish_filmstrip_load(int exit_code, const QString &temp_dir, qint64 step_ms,
				   int frames);
	void release_thumbnail_proc();
	int track_top() const { return 24; } // the ruler and the time tag sit above
	void paint_perforation(QPainter &p, int track_w);
	int track_bottom() const { return height() - 4; }
	int track_height() const { return track_bottom() - track_top(); }

	static constexpr int MARGIN_X = 14;
	static constexpr int HANDLE_WIDTH = 12;
	static constexpr int PERFORATION = 10; // the sprocket rows above and below the frames

	qint64 m_duration_ms = 60000;
	qint64 m_position_ms = 0;
	qint64 m_in_ms = 0;
	qint64 m_out_ms = 60000;
	qint64 m_highlight_marker_ms = -1;

	logic::TimelineView m_view;

	QVector<FilmstripThumbnail> m_thumbnails;
	QProcess *m_thumbnail_proc = nullptr;

	DragMode m_drag_mode = DragMode::None;
	int m_drag_start_x = 0;
	qint64 m_drag_start_in_ms = 0;
	qint64 m_drag_start_out_ms = 0;
	bool m_hover_in = false;
	bool m_hover_out = false;
	bool m_hover_playhead = false;
};

} // namespace playtape::frontend
