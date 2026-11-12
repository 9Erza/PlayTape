#pragma once

#include <QString>
#include <QStringList>
#include <QList>
#include <QDialog>
#include <QListWidget>
#include <QLabel>
#include <QPushButton>
#include <obs.h>

namespace playtape::frontend {

struct ContaminatedItem {
	QString scene_name;
	QString item_name;
	QString source_id;
	int64_t item_id = 0;
};

class CompositionDoctor {
public:
	// Identifies synthetic test cards, test rects, and leftover artifacts
	static bool is_contaminated_name(const QString &name);

	// Scans active scene collection (live OBS session)
	static QList<ContaminatedItem> scan_live_scenes();

	// Scans a scene JSON file directly (offline)
	static QList<ContaminatedItem> scan_scene_file(const QString &json_path);

	// Creates a timestamped backup of a scene file
	static QString create_backup_file(const QString &json_path);

	// Cleans live scenes in OBS
	static int clean_live_scenes(bool create_backup = true);

	// Cleans a scene file on disk
	static int clean_scene_file(const QString &json_path, bool create_backup = true);
};

class CompositionDoctorDialog : public QDialog {
	Q_OBJECT
public:
	explicit CompositionDoctorDialog(QWidget *parent = nullptr);

private slots:
	void on_scan_clicked();
	void on_clean_clicked();

private:
	void setup_ui();
	void refresh_list();

	QListWidget *m_list_widget = nullptr;
	QLabel *m_status_label = nullptr;
	QPushButton *m_clean_btn = nullptr;
	QPushButton *m_scan_btn = nullptr;
	QList<ContaminatedItem> m_items;
};

} // namespace playtape::frontend
