#pragma once

// UX-02: four-step first-run wizard (save hotkey, audio, clips folder + buffer, quality).
// The dialog only collects choices; PlayTapeWorkspace applies them through the existing
// services (HotkeyManager, AudioManager, RecordingSettingsPage) so there is one code path.

#include "playtape/logic/quality_preset.hpp"

#include <QDialog>
#include <QString>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QSlider;
class QStackedWidget;

namespace playtape::frontend {

class HotkeyRecorderButton;

struct FirstRunChoices {
	QString save_hotkey;
	bool mic_enabled = false;
	QString mic_device_id;
	bool system_audio = false;
	QString clips_folder;
	int buffer_seconds = 60;
	QString video_codec;
	logic::QualityPreset quality = logic::QualityPreset::Standard;
};

class FirstRunWizard : public QDialog {
	Q_OBJECT

public:
	explicit FirstRunWizard(QWidget *parent = nullptr);

	static constexpr int UseRecommended = 2;
	FirstRunChoices choices() const;
	const FirstRunChoices &recommended_choices() const { return m_recommended_choices; }
	void show_page(int index);
	// T-06: screenshot of every page (used by --ui-tour).
	int grab_pages(const QString &out_dir, const QString &prefix);

private:
	QWidget *build_hotkey_page();
	QFrame *build_rail(); // AP-07b: brand rail with the step list (mock APW)
	QWidget *build_audio_page();
	QWidget *build_clips_page();
	QWidget *build_quality_page();
	void update_buttons();
	void refresh_step_rows(int current, int count);
	void update_hotkey_conflict(const QString &combo);

	QStackedWidget *m_pages = nullptr;
	QLabel *m_step_label = nullptr;
	QLabel *m_step_circles[4] = {nullptr, nullptr, nullptr, nullptr};
	QLabel *m_step_names[4] = {nullptr, nullptr, nullptr, nullptr};
	QFrame *m_step_rows[4] = {nullptr, nullptr, nullptr, nullptr};
	QPushButton *m_back_btn = nullptr;
	QPushButton *m_next_btn = nullptr;
	QPushButton *m_skip_btn = nullptr;

	HotkeyRecorderButton *m_hotkey_btn = nullptr;
	QLabel *m_hotkey_conflict = nullptr;
	QCheckBox *m_mic_check = nullptr;
	QComboBox *m_mic_combo = nullptr;
	QCheckBox *m_system_check = nullptr;
	QLabel *m_folder_label = nullptr;
	QSlider *m_buffer_slider = nullptr;
	QLabel *m_buffer_value = nullptr;
	QButtonGroup *m_quality_group = nullptr;
	QComboBox *m_video_codec = nullptr;
	FirstRunChoices m_recommended_choices;
};

} // namespace playtape::frontend
