#pragma once

#include <QList>
#include <QObject>
#include <QProcess>
#include <QSet>
#include <QString>
#include <QTimer>

namespace playtape::frontend {

inline constexpr int clip_preview_frames = 8;
inline constexpr int clip_preview_frame_width = 160;
inline constexpr int clip_preview_frame_height = 90;

struct ClipPreviewJob {
	QString source;
	QString sprite;
	double duration = 0.0;
};

QString clip_preview_path(const QString &source);

class ClipPreviewCache final : public QObject {
public:
	explicit ClipPreviewCache(QObject *parent = nullptr);
	~ClipPreviewCache() override;

	void prepare(QList<ClipPreviewJob> jobs);
	void cancel();

private:
	void start_next();
	void finish(bool success);

	QProcess process_;
	QTimer delay_;
	QTimer timeout_;
	QList<ClipPreviewJob> pending_;
	QSet<QString> attempted_;
	QString current_sprite_;
};

} // namespace playtape::frontend
