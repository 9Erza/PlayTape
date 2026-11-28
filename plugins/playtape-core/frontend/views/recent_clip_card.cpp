#include "frontend/views/recent_clip_card.hpp"

#include "core/clip_index_manager.hpp"
#include "core/config.hpp"
#include "core/path_utils.hpp"
#include "core/replay_controller.hpp"
#include "core/service_manager.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/replay_status_text.hpp"
#include "frontend/tr_text.hpp"

#include <QDesktopServices>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>
#include <QCryptographicHash>

namespace playtape::frontend {

namespace {

class ClipCover final : public QLabel {
public:
	using QLabel::QLabel;

protected:
	void paintEvent(QPaintEvent *) override
	{
		const QPixmap image = pixmap();
		if (image.isNull()) {
			return;
		}
		QPainter painter(this);
		painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
		QPainterPath clip;
		clip.addRoundedRect(rect(), 7, 7);
		painter.setClipPath(clip);
		QRect target(QPoint(), image.size().scaled(size(), Qt::KeepAspectRatioByExpanding));
		target.moveCenter(rect().center());
		painter.drawPixmap(target, image);
	}
};

} // namespace

RecentClipCard::RecentClipCard(QWidget *parent) : QFrame(parent)
{
	setProperty("class", "PlayTapeCard");
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	setMinimumWidth(0);
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(18, 16, 18, 16);
	layout->setSpacing(10);

	auto *header_row = new QHBoxLayout();
	auto *icon = new QLabel(this);
	icon->setPixmap(IconHelper::film_icon(16, QColor("#8B7BFF")).pixmap(16, 16));
	header_row->addWidget(icon);

	auto *hdr = new QLabel(tr_text("PlayTape.Recent.Header", "Ostatni klip"), this);
	hdr->setStyleSheet("font-weight: 800; color: #F5F6FC; font-size: 14px;");
	header_row->addWidget(hdr);
	header_row->addStretch(1);
	layout->addLayout(header_row);

	// Real 16:9 Thumbnail Frame
	m_thumb_box = new QFrame(this);
	m_thumb_box->setFixedHeight(145);
	// UX-16: scoped, so the rule does not cascade onto child labels/buttons
	m_thumb_box->setObjectName("PlayTapeScoped_thumb_box");
	m_thumb_box->setStyleSheet("#PlayTapeScoped_thumb_box { background-color: #10141D; border: 1px solid #303847; border-radius: 8px; }");
	auto *thumb_box_layout = new QVBoxLayout(m_thumb_box);
	thumb_box_layout->setContentsMargins(1, 1, 1, 1);

	m_thumb = new ClipCover(m_thumb_box);
	m_thumb->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
	thumb_box_layout->addWidget(m_thumb);

	// Overlay badges layout on top of thumbnail
	auto *thumb_top_row = new QHBoxLayout();
	thumb_top_row->setContentsMargins(8, 8, 8, 0);
	m_game_badge = new QLabel("CS2", m_thumb_box);
	m_game_badge->setStyleSheet(
		"background-color: rgba(16, 20, 29, 0.85); border: 1px solid #303847; border-radius: 4px; color: #F5F6FC; font-size: 10px; font-weight: 700; padding: 2px 6px;");
	thumb_top_row->addWidget(m_game_badge);
	thumb_top_row->addStretch(1);

	auto *thumb_bot_row = new QHBoxLayout();
	thumb_bot_row->setContentsMargins(8, 0, 8, 8);
	m_quality_badge = new QLabel(m_thumb_box);
	m_quality_badge->setStyleSheet(
		"background-color: rgba(16, 20, 29, 0.85); border: 1px solid #303847; border-radius: 4px; color: #35D5A1; font-size: 10px; font-weight: 700; padding: 2px 6px;");
	thumb_bot_row->addWidget(m_quality_badge);
	thumb_bot_row->addStretch(1);
	m_duration_badge = new QLabel("0:30", m_thumb_box);
	m_duration_badge->setStyleSheet(
		"background-color: rgba(0, 0, 0, 0.85); border-radius: 4px; color: #F5F6FC; font-size: 10px; font-weight: 700; padding: 2px 6px;");
	thumb_bot_row->addWidget(m_duration_badge);

	auto *thumb_overlay = new QVBoxLayout(m_thumb);
	thumb_overlay->setContentsMargins(0, 0, 0, 0);
	thumb_overlay->addLayout(thumb_top_row);
	thumb_overlay->addStretch(1);
	thumb_overlay->addLayout(thumb_bot_row);

	layout->addWidget(m_thumb_box);

	// Empty box fallback
	m_empty_box = new QFrame(this);
	m_empty_box->setFixedHeight(145);
	// UX-16: scoped, so the rule does not cascade onto child labels/buttons
	m_empty_box->setObjectName("PlayTapeScoped_empty_box");
	m_empty_box->setStyleSheet("#PlayTapeScoped_empty_box { background-color: #10141D; border: 1px dashed #303847; border-radius: 8px; }");
	auto *empty_box_layout = new QVBoxLayout(m_empty_box);
	empty_box_layout->setAlignment(Qt::AlignCenter);
	empty_box_layout->setSpacing(6);
	auto *empty_ico = new QLabel(m_empty_box);
	empty_ico->setPixmap(IconHelper::film_icon(24, QColor("#8995A9")).pixmap(24, 24));
	empty_ico->setAlignment(Qt::AlignCenter);
	empty_box_layout->addWidget(empty_ico);
	auto *empty_txt = new QLabel(tr_text("PlayTape.Recent.NoneSession", "Brak zapisanych powtórek w tej sesji"), m_empty_box);
	empty_txt->setStyleSheet("color: #8995A9; font-size: 12px; font-weight: 600;");
	empty_txt->setAlignment(Qt::AlignCenter);
	empty_box_layout->addWidget(empty_txt);
	layout->addWidget(m_empty_box);

	// Title & Meta
	m_title = new QLabel(tr_text("PlayTape.Recent.None", "Brak zapisanych powtórek"), this);
	m_title->setStyleSheet("color: #F5F6FC; font-size: 13px; font-weight: 700;");
	m_title->setWordWrap(true);
	layout->addWidget(m_title);

	m_meta = new QLabel(this);
	m_meta->setStyleSheet("color: #8995A9; font-size: 11px;");
	m_meta->setWordWrap(true);
	layout->addWidget(m_meta);

	// Action buttons row
	auto *btns_row = new QHBoxLayout();
	btns_row->setSpacing(8);

	m_play_btn = new QPushButton(tr_text("PlayTape.Recent.Play", "Odtwórz"), this);
	m_play_btn->setIcon(IconHelper::play_icon(13, QColor("#B9C2D1")));
	m_play_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_play_btn->setVisible(false);
	connect(m_play_btn, &QPushButton::clicked, this, [this]() {
		const QString path = resolve_clip_path();
		if (!path.isEmpty()) {
			emit play_requested(path);
		}
	});
	btns_row->addWidget(m_play_btn);

	m_edit_btn = new QPushButton(tr_text("PlayTape.Recent.Edit", "Edytuj"), this);
	m_edit_btn->setIcon(IconHelper::scissors_icon(13, QColor("#B9C2D1")));
	m_edit_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_edit_btn->setVisible(false);
	connect(m_edit_btn, &QPushButton::clicked, this, [this]() {
		const QString path = resolve_clip_path();
		if (!path.isEmpty()) {
			emit edit_requested(path);
		}
	});
	btns_row->addWidget(m_edit_btn);

	m_folder_btn = new QPushButton(tr_text("PlayTape.Recent.Folder", "Otwórz folder"), this);
	m_folder_btn->setIcon(IconHelper::folder_icon(13, QColor("#B9C2D1")));
	m_folder_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_folder_btn->setVisible(false);
	connect(m_folder_btn, &QPushButton::clicked, this, [this]() {
		const QString path = resolve_clip_path();
		if (!path.isEmpty()) {
			QFileInfo fi(path);
			QDesktopServices::openUrl(QUrl::fromLocalFile(fi.absolutePath()));
		}
	});
	btns_row->addWidget(m_folder_btn);

	btns_row->addStretch(1);
	layout->addLayout(btns_row);
}

void RecentClipCard::resizeEvent(QResizeEvent *event)
{
	QFrame::resizeEvent(event);
	const int media_height = qBound(145, (event->size().width() - 72) * 9 / 20, 225);
	m_thumb_box->setFixedHeight(media_height);
	m_empty_box->setFixedHeight(media_height);
}

QString RecentClipCard::resolve_clip_path() const
{
	auto clip = ServiceManager::instance().replay_controller().last_saved_clip();
	std::string path = clip.path;
	if (path.empty()) {
		auto all = core::ClipIndexManager::instance().get_all_clips();
		if (!all.empty()) {
			path = all.front().file_path;
		}
	}
	return QString::fromStdString(path);
}

void RecentClipCard::refresh()
{
	auto clip = ServiceManager::instance().replay_controller().last_saved_clip();
	std::string clip_path = clip.path;
	std::string title_str;
	std::string meta_str;
	// L-07: show only what the index knows about the clip (no invented 0:30 / 1080p60 AV1 / CS2).
	std::string duration_str;
	std::string quality_str;
	std::string game_str;

	if (clip_path.empty()) {
		auto all_clips = core::ClipIndexManager::instance().get_all_clips();
		if (!all_clips.empty()) {
			const auto &top = all_clips.front();
			clip_path = top.file_path;
			title_str = top.display_title.empty() ? top.file_name : top.display_title;
			meta_str = QString(tr_text("PlayTape.Recent.Meta", "Rozmiar: %1 • Utworzono: %2"))
					   .arg(QString::fromStdString(top.formatted_size()),
						QString::fromStdString(top.formatted_date()))
					   .toStdString();
			duration_str = top.formatted_duration();
			if (!top.game_name.empty()) game_str = top.game_name;
		}
	} else {
		QFileInfo fi(QString::fromStdString(clip_path));
		title_str = fi.fileName().toStdString();
		double mb = static_cast<double>(clip.file_size_bytes > 0 ? clip.file_size_bytes : fi.size()) /
			    (1024.0 * 1024.0);
		meta_str = QString(tr_text("PlayTape.Recent.MetaSession", "Rozmiar: %1 MB • Zapisano w tej sesji")).arg(mb, 0, 'f', 1).toStdString();
	}
	if (auto known = core::ClipIndexManager::instance().get_clip_by_path(clip_path)) {
		if (known->duration_seconds > 0.0) duration_str = known->formatted_duration();
		quality_str = known->quality_badge();
		if (!known->game_name.empty()) game_str = known->game_name;
	}

	if (!clip_path.empty() && QFile::exists(QString::fromStdString(clip_path))) {
		m_thumb_box->setVisible(true);
		m_empty_box->setVisible(false);
		m_title->setText(QString::fromStdString(title_str));
		m_meta->setText(QString::fromStdString(meta_str));
		m_duration_badge->setText(QString::fromStdString(duration_str));
		m_duration_badge->setVisible(!duration_str.empty());
		m_quality_badge->setText(QString::fromStdString(quality_str));
		m_quality_badge->setVisible(!quality_str.empty());
		m_game_badge->setText(QString::fromStdString(game_str));
		m_game_badge->setVisible(!game_str.empty());
		m_edit_btn->setVisible(true);
		m_play_btn->setVisible(true);
		m_folder_btn->setVisible(true);

		QPixmap pm;
		QString thumb_cand;
		auto existing_meta = core::ClipIndexManager::instance().get_clip_by_path(clip_path);
		if (existing_meta && !existing_meta->thumbnail_path.empty() &&
		    QFile::exists(QString::fromStdString(existing_meta->thumbnail_path))) {
			thumb_cand = QString::fromStdString(existing_meta->thumbnail_path);
		} else {
			std::string hash = QCryptographicHash::hash(
						   QByteArray::fromRawData(clip_path.data(), static_cast<int>(clip_path.size())),
						   QCryptographicHash::Md5)
						   .toHex()
						   .toStdString();
			std::string cache_thumb = core::to_utf8(
				core::to_path(core::ClipIndexManager::instance().get_thumbnail_cache_dir()) /
				("thumb_" + hash + ".jpg"));
			if (QFile::exists(QString::fromStdString(cache_thumb))) {
				thumb_cand = QString::fromStdString(cache_thumb);
			} else {
				QString direct_jpg = QString::fromStdString(clip_path) + ".jpg";
				if (QFile::exists(direct_jpg)) {
					thumb_cand = direct_jpg;
				} else {
					QFileInfo cfi(QString::fromStdString(clip_path));
					thumb_cand = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
						     "/plugin_config/playtape-core/thumbnails/" + cfi.completeBaseName() +
						     ".jpg";
				}
			}
			if (existing_meta && !QFile::exists(thumb_cand)) {
				core::ClipIndexManager::instance().request_thumbnail(existing_meta->id, true);
			}
		}
		m_title->show();
		if (!thumb_cand.isEmpty() && QFile::exists(thumb_cand) && pm.load(thumb_cand)) {
			m_thumb->setPixmap(pm);
		} else {
			QPixmap placeholder(280, 145);
			placeholder.fill(QColor("#161B26"));
			QPainter p(&placeholder);
			p.setRenderHint(QPainter::Antialiasing);
			QLinearGradient grad(0, 0, 280, 145);
			grad.setColorAt(0.0, QColor("#1D2431"));
			grad.setColorAt(1.0, QColor("#10141D"));
			p.fillRect(0, 0, 280, 145, grad);
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(139, 123, 255, 60));
			p.drawEllipse(QPoint(140, 72), 24, 24);
			p.setBrush(QColor("#8B7BFF"));
			QPolygon triangle;
			triangle << QPoint(135, 62) << QPoint(148, 72) << QPoint(135, 82);
			p.drawPolygon(triangle);
			p.end();
			m_thumb->setPixmap(placeholder);
		}
	} else {
		m_thumb_box->setVisible(false);
		m_empty_box->setVisible(true);
		m_title->hide();
		// I-01c: real save hotkey instead of a hardcoded "Alt+0".
		const QString key = hotkey_text(core::PlayTapeHotkeyId::SaveReplay);
		m_meta->setText(key.isEmpty() ? tr_text("PlayTape.Recent.HintNoKey", "Kliknij „Zapisz powtórkę” w nagłówku, aby utworzyć klip.")
					      : tr_text("PlayTape.Recent.HintKey", "Naciśnij %1 w grze, aby utworzyć klip.").arg(key));
		m_edit_btn->setVisible(false);
		m_play_btn->setVisible(false);
		m_folder_btn->setVisible(false);
	}
}

} // namespace playtape::frontend
