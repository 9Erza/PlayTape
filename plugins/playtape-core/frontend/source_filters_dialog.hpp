#pragma once

#include <QDialog>

struct obs_source;

class OBSPropertiesView;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QVBoxLayout;

namespace playtape::frontend {

// PlayTape-owned source Filters dialog. It uses the OBS filter/properties API
// (so plugin filters keep working) but does not open OBSBasicFilters.
class SourceFiltersDialog : public QDialog {
	Q_OBJECT

public:
	explicit SourceFiltersDialog(obs_source *source, QWidget *parent = nullptr);
	~SourceFiltersDialog() override;

private:
	void refresh_list(const QString &select_name = QString());
	void update_actions();
	void show_filter(obs_source *filter);
	void add_filter();
	void remove_filter();
	void rename_filter(QListWidgetItem *item);
	void set_filter_enabled(QListWidgetItem *item);
	void restore_defaults();
	obs_source *current_filter() const;

	obs_source *m_source = nullptr;
	QListWidget *m_list = nullptr;
	QPushButton *m_add = nullptr;
	QPushButton *m_remove = nullptr;
	QPushButton *m_defaults = nullptr;
	QVBoxLayout *m_properties_layout = nullptr;
	OBSPropertiesView *m_view = nullptr;
	bool m_refreshing = false;
	bool m_dirty = false;
};

} // namespace playtape::frontend
