#pragma once

#include <QDialog>
#include <QString>

class QLabel;
class QPushButton;

namespace playtape::frontend {

class DeleteClipDialog : public QDialog {
	Q_OBJECT

public:
	explicit DeleteClipDialog(const QString &clip_title, const QString &file_path, QWidget *parent = nullptr);
	~DeleteClipDialog() override = default;

private:
	void setup_ui(const QString &clip_title, const QString &file_path);
};

} // namespace playtape::frontend
