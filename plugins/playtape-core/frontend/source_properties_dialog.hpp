#pragma once

#include <QDialog>

struct obs_source;
struct obs_data;

class OBSPropertiesView;
class QDialogButtonBox;

namespace playtape::frontend {

// PlayTape-owned source Properties dialog. It hosts OBSPropertiesView (the
// plugin-facing property controls) but does not use OBSBasicProperties.
class SourcePropertiesDialog : public QDialog {
	Q_OBJECT

public:
	explicit SourcePropertiesDialog(obs_source *source, QWidget *parent = nullptr);
	~SourcePropertiesDialog() override;

private:
	void restore_defaults();
	void apply_or_revert(bool accept);

	obs_source *m_source = nullptr;
	OBSPropertiesView *m_view = nullptr;
	QDialogButtonBox *m_buttons = nullptr;
	obs_data *m_old_settings = nullptr;
	bool m_dirty = false;
};

} // namespace playtape::frontend
