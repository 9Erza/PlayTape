#pragma once

// Painted pieces of the Start page: the large cover of the newest clip and the clip tiles
// (grid card, session row, game row). Tiles are buttons, so keyboard and screen readers work.

#include <QAbstractButton>
#include <QFrame>
#include <QPixmap>
#include <QString>

class QPushButton;

namespace playtape::frontend {

struct TileData {
	QString path;  // clip file; empty for a game row or a placeholder
	QString title;
	QString meta;
	QString badge; // duration
	QString tag;   // Smart Clip label
	QPixmap image;
	bool favorite = false;
	bool pending = false; // Row look: a clip still being written
};

class ClipTile final : public QAbstractButton {
public:
	enum class Look { Card, Row, Game, Pending };

	ClipTile(Look look, QWidget *parent);

	void set_data(const TileData &data);
	void set_look(Look look);
	const TileData &data() const { return m_data; }
	// Height of a grid card of the given width: 16:9 cover plus two text lines.
	static int card_height(int width) { return width * 9 / 16 + 46; }

protected:
	void paintEvent(QPaintEvent *event) override;
	void enterEvent(QEnterEvent *event) override;
	void leaveEvent(QEvent *event) override;

private:
	QRectF cover_rect() const;
	void paint_cover(QPainter &painter, const QRectF &cover) const;
	void paint_badges(QPainter &painter, const QRectF &cover) const;
	void paint_texts(QPainter &painter, const QRectF &area) const;
	void paint_pending(QPainter &painter, const QRectF &cover) const;
	void paint_pending_row(QPainter &painter, const QRectF &cover) const;

	Look m_look;
	TileData m_data;
};

class HeroCard final : public QFrame {
	Q_OBJECT

public:
	explicit HeroCard(QWidget *parent = nullptr);

	// An empty path hides the clip actions.
	void set_clip(const QString &path, const QString &title, const QString &meta, const QPixmap &image);
	QString clip_path() const { return m_path; }

signals:
	void play_requested(const QString &path);
	void trim_requested(const QString &path);
	void share_requested(const QString &path);

protected:
	void paintEvent(QPaintEvent *event) override;
	void mouseReleaseEvent(QMouseEvent *event) override;

private:
	QString m_path;
	QString m_title;
	QString m_meta;
	QPixmap m_image;
	QPushButton *m_play = nullptr;
	QPushButton *m_trim = nullptr;
	QPushButton *m_share = nullptr;
};

} // namespace playtape::frontend
