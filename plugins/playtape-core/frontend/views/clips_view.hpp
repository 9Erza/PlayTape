#pragma once

// A-01b: clips view wrapper (ClipLibraryWidget + editor entry points).

#include <QWidget>

namespace playtape::frontend {

class ClipLibraryWidget;

class ClipsView : public QWidget {
	Q_OBJECT

public:
	explicit ClipsView(QWidget *parent = nullptr);

	ClipLibraryWidget *library() const { return m_library; }

signals:
	void edit_clip_requested(const QString &file_path);
	void play_clip_requested(const QString &file_path);

private:
	ClipLibraryWidget *m_library = nullptr;
};

} // namespace playtape::frontend
