#pragma once

// QA-11a: small types and helpers shared by the clip library widget's translation units
// (clip_library_widget / _build / _grid / _selection / _demo).

#include <QString>

#include <string>

namespace playtape::frontend {

// Where the grid was scrolled to before a rebuild: the first card still (partly) visible and the
// offset inside it, so the same clip stays in view after the cards were recreated.
struct LibraryScrollAnchor {
	std::string clip_id;
	int offset = 0;
	int previous_scroll = 0;
};

struct LibraryGridMetrics {
	int cols = 1;
	int card_w = 0;
	int card_h = 0;
};

struct LibraryGridRows {
	int card_rows = 0;
	int header_rows = 0;
};

struct LibraryGridCursor {
	int row = 0;
	int col = 0;
};

inline constexpr int kLibraryGridSpacing = 16;
inline constexpr int kLibraryGroupHeaderHeight = 34;
inline constexpr int kLibraryMinCardWidth = 215;
inline constexpr int kLibraryMaxColumns = 8;
// Widget widths (window minus the 76px rail): below them the margins shrink, then the filters wrap.
inline constexpr int kLibraryWideWidth = 1284;
inline constexpr int kLibraryNarrowWidth = 1104;
inline constexpr int kLibraryDateGroups = 5;
inline constexpr int kLibraryPageSize = 60;

// I-01a: empty library hint with the real save hotkey.
QString clip_library_empty_hint();

} // namespace playtape::frontend
