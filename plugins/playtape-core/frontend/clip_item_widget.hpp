#pragma once

// AP-04b: common selection API shared by the clip card and the clip list row.
#include <QFrame>
#include <string>

namespace playtape::frontend {

class ClipItemWidget : public QFrame {
public:
	using QFrame::QFrame;
	~ClipItemWidget() override = default;

	virtual void set_selection_mode(bool enabled) = 0;
	virtual void set_selected(bool selected) = 0;
	virtual std::string clip_id() const = 0;
};

} // namespace playtape::frontend
