#pragma once

#include <QWidget>
#include <QLabel>
#include <QTimer>
#include <QFrame>

#include "obs_frontend_gateway.hpp"

namespace playtape::frontend {

class FoundationDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit FoundationDockWidget(QWidget *parent = nullptr);
	~FoundationDockWidget() override;

	void refresh_data();

protected:
	void showEvent(QShowEvent *event) override;
	void hideEvent(QHideEvent *event) override;
	bool event(QEvent *event) override;

private slots:
	void on_timer_tick();
	void on_status_snapshot_updated(const ObsStatusSnapshot &snapshot);

private:
	void setup_ui();
	void apply_theme();
	QFrame *create_section_card(const QString &title, QWidget *content_widget);

	static QString text(const char *key);
	static QString format_status_badge(bool active, const QString &active_text, const QString &inactive_text, const QString &active_color = "#22c55e");

	// UI elements
	QLabel *obs_version_val_ = nullptr;
	QLabel *frontend_api_val_ = nullptr;
	QLabel *module_status_val_ = nullptr;
	QLabel *os_info_val_ = nullptr;

	QLabel *recording_val_ = nullptr;
	QLabel *replay_buffer_val_ = nullptr;
	QLabel *streaming_val_ = nullptr;
	QLabel *virtualcam_val_ = nullptr;

	QLabel *uptime_val_ = nullptr;
	QLabel *last_event_val_ = nullptr;

	QTimer *timer_ = nullptr;
};

} // namespace playtape::frontend
