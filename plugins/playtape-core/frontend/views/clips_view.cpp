#include "frontend/views/clips_view.hpp"

#include "frontend/clip_library_widget.hpp"

#include <QVBoxLayout>

namespace playtape::frontend {

ClipsView::ClipsView(QWidget *parent) : QWidget(parent)
{
	setStyleSheet("background-color: #0D1017;");
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);

	m_library = new ClipLibraryWidget(this);
	connect(m_library, &ClipLibraryWidget::edit_clip_requested, this, &ClipsView::edit_clip_requested);
	connect(m_library, &ClipLibraryWidget::play_clip_requested, this, &ClipsView::play_clip_requested);

	layout->addWidget(m_library, 1);
}

} // namespace playtape::frontend
