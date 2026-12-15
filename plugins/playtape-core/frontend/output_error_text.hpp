#pragma once

#include <QString>

namespace playtape::frontend {

QString output_error_text(bool replay, bool starting, int code);

// The first sentence says what failed: it becomes the banner title ("title\ndetail").
QString titled_error(const QString &message);
// "title\ndetail" as rich text, a bold title over a quieter line; a single line stays as it is.
QString banner_markup(const QString &text);

} // namespace playtape::frontend
