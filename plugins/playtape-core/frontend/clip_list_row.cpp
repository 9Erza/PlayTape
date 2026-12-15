#include "clip_list_row.hpp"

#include "clip_cover.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "views/clip_text.hpp"
#include "workspace_theme.hpp"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>

namespace playtape::frontend {

namespace {

// Fixed columns after the stretching name (design: Game 170 … Date 120). Audio and resolution go
// first when the window is narrow.
struct ColumnSpec {
	int width;
	int min_table; // the column shows from this table width on
};
constexpr ColumnSpec kColumns[] = {{170, 0}, {80, 0}, {120, 1000}, {90, 1100}, {90, 0}, {120, 0}};
constexpr int kThumbWidth = 60;
constexpr int kCellSpacing = 12;

void add_row_margins(QHBoxLayout *layout)
{
	layout->setContentsMargins(12, 4, 12, 4);
	layout->setSpacing(kCellSpacing);
}

void fit_columns(const QVector<QWidget *> &cells, int table_width)
{
	for (int i = 0; i < cells.size(); ++i) cells[i]->setVisible(table_width >= kColumns[i].min_table);
}

QString row_date(int64_t created_at)
{
	const QString day = clip_day(created_at);
	const QDateTime when = QDateTime::fromSecsSinceEpoch(created_at);
	// Today already carries the time.
	if (created_at <= 0 || when.date() == QDate::currentDate()) return day;
	return day + QLatin1Char(' ') + when.toString(QStringLiteral("HH:mm"));
}

QString or_dash(const QString &text)
{
	return text.isEmpty() ? QStringLiteral("—") : text;
}

class ListHeader final : public QWidget {
public:
	ListHeader(QWidget *parent, const std::function<void(ClipListColumn)> &sort_by) : QWidget(parent)
	{
		setObjectName("PlayTapeLibraryColumns");
		setAttribute(Qt::WA_StyledBackground);
		auto *layout = new QHBoxLayout(this);
		add_row_margins(layout);
		layout->addWidget(heading(tr_text("PlayTape.Clips.ColName", "Nazwa"), ColumnName, sort_by), 1);
		const QString names[] = {
			tr_text("PlayTape.Clips.ColGame", "Gra"),          tr_text("PlayTape.Clips.ColLength", "Długość"),
			tr_text("PlayTape.Clips.ColResolution", "Rozdzielczość"), tr_text("PlayTape.Clips.ColAudio", "Audio"),
			tr_text("PlayTape.Clips.ColSize", "Rozmiar"),      tr_text("PlayTape.Clips.ColDate", "Data"),
		};
		for (int i = 0; i < 6; ++i) {
			QPushButton *cell = heading(names[i], static_cast<ClipListColumn>(i), sort_by);
			cell->setFixedWidth(kColumns[i].width);
			layout->addWidget(cell);
			m_cells.push_back(cell);
		}
	}

protected:
	void resizeEvent(QResizeEvent *event) override
	{
		QWidget::resizeEvent(event);
		fit_columns(m_cells, width());
	}

private:
	QPushButton *heading(const QString &text, ClipListColumn column, const std::function<void(ClipListColumn)> &sort_by)
	{
		auto *button = new QPushButton(text, this);
		button->setProperty("class", "PlayTapeColumnHeading");
		button->setProperty("column", column);
		button->setLayoutDirection(Qt::RightToLeft); // the arrow follows the name
		const bool sortable = column == ColumnName || column == ColumnLength || column == ColumnSize ||
				      column == ColumnDate;
		if (!sortable) {
			button->setFocusPolicy(Qt::NoFocus);
			button->setAttribute(Qt::WA_TransparentForMouseEvents);
			return button;
		}
		button->setCursor(Qt::PointingHandCursor);
		connect(button, &QPushButton::clicked, this, [sort_by, column] { sort_by(column); });
		return button;
	}

	QVector<QWidget *> m_cells;
};

} // namespace

ClipListRowWidget::ClipListRowWidget(const core::ClipMetadata &metadata, QWidget *parent)
	: ClipItemWidget(metadata, parent)
{
	setObjectName("PlayTapeClipListRow");
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	setFixedHeight(44);

	auto *layout = new QHBoxLayout(this);
	add_row_margins(layout);
	layout->addWidget(make_select_check(this), 0, Qt::AlignVCenter);
	m_thumb = new ClipCover(this);
	m_thumb->setObjectName("PlayTapeClipListThumb");
	m_thumb->setFixedSize(kThumbWidth, 34);
	layout->addWidget(m_thumb, 0, Qt::AlignVCenter);

	auto *name = new QHBoxLayout();
	name->setSpacing(8);
	m_title = new QLabel(this);
	m_title->setProperty("class", "PlayTapeListTitle");
	m_title->setTextFormat(Qt::PlainText);
	m_title->setMinimumWidth(80);
	name->addWidget(m_title);
	m_mark = new QLabel(this);
	name->addWidget(m_mark);
	name->addStretch(1);
	layout->addLayout(name, 1);

	for (int i = 0; i < 6; ++i) {
		auto *cell = new QLabel(this);
		cell->setProperty("class", i == ColumnGame ? "PlayTapeListCell" : "PlayTapeListMono");
		cell->setTextFormat(Qt::PlainText);
		cell->setFixedWidth(kColumns[i].width);
		layout->addWidget(cell);
		m_cells.push_back(cell);
	}
	refresh_display();
}

void ClipListRowWidget::refresh_display()
{
	m_title->setText(title());
	m_title->setToolTip(title());

	setProperty("missing", m_meta.is_missing);
	if (m_meta.is_missing) {
		m_mark->setObjectName("PlayTapeClipMissing");
		m_mark->setText(tr_text("PlayTape.Clips.BadgeMissing", "Plik niedostępny"));
	} else if (m_meta.is_favorite) {
		m_mark->setPixmap(IconHelper::star_icon(true, 14, theme_color("@warning@")).pixmap(14, 14));
		m_mark->setAccessibleName(tr_text("PlayTape.Clips.BulkFavorite", "Ulubione"));
	}
	m_mark->setVisible(m_meta.is_missing || m_meta.is_favorite);

	const QString resolution =
		m_meta.width > 0 && m_meta.height > 0 ? QStringLiteral("%1×%2").arg(m_meta.width).arg(m_meta.height) : QString();
	const QString values[] = {
		clip_game(m_meta),
		or_dash(clip_length(m_meta)),
		or_dash(resolution),
		or_dash(QString::fromStdString(m_meta.audio_tracks_badge())),
		m_meta.is_missing ? or_dash(QString()) : clip_size(m_meta),
		or_dash(row_date(m_meta.created_at)),
	};
	for (int i = 0; i < m_cells.size(); ++i) m_cells[i]->setText(values[i]);
	setAccessibleName(dotted({title(), values[0], values[1], values[5]}));

	QPixmap picture(QString::fromStdString(m_meta.thumbnail_path));
	m_thumb->setPixmap(picture);
}

void ClipListRowWidget::resizeEvent(QResizeEvent *event)
{
	ClipItemWidget::resizeEvent(event);
	QVector<QWidget *> cells(m_cells.begin(), m_cells.end());
	fit_columns(cells, width());
}

void ClipListRowWidget::update_thumbnail(const QString &thumb_path)
{
	m_meta.thumbnail_path = thumb_path.toStdString();
	const QPixmap picture(thumb_path);
	if (!picture.isNull()) m_thumb->setPixmap(picture);
}

QPixmap ClipListRowWidget::drag_pixmap() const
{
	return m_thumb->pixmap();
}

void mark_clip_list_sort(QWidget *header, ClipListColumn column, bool descending)
{
	const QColor ink = theme_color("@text@");
	for (QPushButton *button : header->findChildren<QPushButton *>()) {
		const bool sorted = button->property("column").toInt() == column;
		button->setIcon(sorted ? (descending ? IconHelper::arrow_down_icon(12, ink) : IconHelper::arrow_up_icon(12, ink))
				       : QIcon());
	}
}

QWidget *make_clip_list_header(QWidget *parent, const std::function<void(ClipListColumn column)> &sort_by)
{
	return new ListHeader(parent, sort_by);
}

} // namespace playtape::frontend
