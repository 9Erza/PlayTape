#pragma once

// QA-09b: the unsaved values of the "Nagrywanie" page, compared with the last applied ones to tell
// whether there is anything to save. Plain data, no widgets.

#include <QPoint>
#include <QString>

namespace playtape::frontend {

struct RecordingDraft {
	QString display;
	QPoint resolution;
	unsigned fps = 0;
	QString codec;
	int rate_control = 0; // 0 = CQP, 1 = CBR
	int bitrate = 0;
	bool custom_video = false;
	QPoint custom_resolution;
	int custom_fps = 0;
	QString scale_filter;

	QPoint output_resolution() const { return custom_video ? custom_resolution : resolution; }
	unsigned output_fps() const { return custom_video ? static_cast<unsigned>(custom_fps) : fps; }
	bool operator==(const RecordingDraft &other) const
	{
		return display == other.display && output_resolution() == other.output_resolution() &&
		       output_fps() == other.output_fps() && codec == other.codec && rate_control == other.rate_control &&
		       (rate_control != 1 || bitrate == other.bitrate) && scale_filter == other.scale_filter;
	}
};

} // namespace playtape::frontend
