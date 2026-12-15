// APP-03: the editor's inspector (range, marked moment, export presets) and the export panel.

#include "clip_editor_widget.hpp"
#include "clip_timeline_widget.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "workspace_theme.hpp"

#include <QButtonGroup>
#include <QClipboard>
#include <QDesktopServices>
#include <QFileInfo>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QMimeData>
#include <QRadioButton>
#include <QScrollArea>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>
#include <vector>

namespace playtape::frontend {

namespace {

QPushButton *make_button(const QString &text, QWidget *parent, const char *css_class, const QIcon &icon = QIcon())
{
	auto *button = new QPushButton(icon, text, parent);
	button->setProperty("class", css_class);
	button->setCursor(Qt::PointingHandCursor);
	return button;
}

QLabel *make_heading(const QString &text, QWidget *parent)
{
	auto *label = new QLabel(text, parent);
	label->setProperty("class", "PlayTapeEditorSectionHeading");
	return label;
}

QLabel *make_label(const char *object_name, QWidget *parent)
{
	auto *label = new QLabel(parent);
	label->setObjectName(object_name);
	label->setTextFormat(Qt::PlainText);
	return label;
}

// The two range ends are tall buttons: name, time, and the key that sets it.
QPushButton *make_point_button(const char *object_name, const QString &key, const QString &tooltip, QWidget *parent)
{
	auto *button = make_button(QString(), parent, "PlayTapeEditorPoint");
	button->setObjectName(object_name);
	button->setToolTip(tooltip);
	button->setMinimumHeight(48);
	button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed); // both ends share a narrow inspector
	auto *layout = new QHBoxLayout(button);
	layout->setContentsMargins(8, 0, 8, 0);
	layout->addStretch(1);
	auto *keycap = new QLabel(key, button);
	keycap->setProperty("class", "PlayTapeKeycap");
	keycap->setAttribute(Qt::WA_TransparentForMouseEvents);
	layout->addWidget(keycap, 0, Qt::AlignVCenter);
	return button;
}

// One row under a section heading: the heading left, a short value right.
QLabel *add_heading_row(QVBoxLayout *layout, const QString &text, const char *value_name, QWidget *parent)
{
	auto *row = new QHBoxLayout();
	row->addWidget(make_heading(text, parent), 1);
	auto *value = make_label(value_name, parent);
	row->addWidget(value);
	layout->addLayout(row);
	return value;
}

void add_divider(QVBoxLayout *layout, QWidget *parent)
{
	auto *divider = new QFrame(parent);
	divider->setObjectName("PlayTapeEditorDivider");
	divider->setFixedHeight(1);
	layout->addWidget(divider);
}

// L-06: the last two presets are size-limited, for sharing.
std::vector<std::pair<QString, int>> export_presets()
{
	return {{tr_text("PlayTape.Editor.PresetCopy", "Szybki · Kopia strumienia"), 0},
		{tr_text("PlayTape.Editor.PresetH264Full", "Zgodny MP4 · H.264"), 1},
		{tr_text("PlayTape.Editor.PresetAV1Full", "Mniejszy plik · AV1"), 2},
		{tr_text("PlayTape.Editor.PresetDiscord", "Discord (do 10 MB)"), 3},
		{tr_text("PlayTape.Editor.PresetDiscordNitro", "Discord Nitro / WhatsApp (do 50 MB)"), 4}};
}

} // namespace

void ClipEditorWidget::build_inspector(QHBoxLayout *workbench)
{
	auto *frame = new QFrame(this);
	m_inspector = frame;
	frame->setObjectName("PlayTapeEditorInspector");
	frame->setFixedWidth(340);
	workbench->addWidget(frame);
	auto *container = new QVBoxLayout(frame);
	container->setContentsMargins(1, 1, 1, 1);
	container->setSpacing(0);

	auto *scroll = new QScrollArea(frame);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setFocusPolicy(Qt::NoFocus);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Ignored);
	container->addWidget(scroll, 1);

	auto *inspector = new QWidget(scroll);
	inspector->setObjectName("PlayTapeEditorInspectorContent");
	scroll->setWidget(inspector);
	auto *layout = new QVBoxLayout(inspector);
	layout->setContentsMargins(14, 12, 14, 8);
	layout->setSpacing(8);
	build_trim_section(layout, inspector);
	build_marker_section(layout, inspector);
	build_export_section(layout, inspector);
	layout->addStretch(1);

	// Keep the primary action and job state in view when the inspector must scroll.
	build_export_actions(container, frame);
}

void ClipEditorWidget::build_trim_section(QVBoxLayout *layout, QWidget *inspector)
{
	m_range_label = add_heading_row(layout, tr_text("PlayTape.Editor.RangeSection", "Zakres"), "PlayTapeEditorRange",
					inspector);

	auto *points = new QHBoxLayout();
	points->setSpacing(8);
	m_mark_in_btn = make_point_button("PlayTapeEditorMarkIn", QStringLiteral("I"),
					  tr_text("PlayTape.Editor.SetIn", "Ustaw początek (I)"), inspector);
	connect(m_mark_in_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_mark_in_clicked);
	m_mark_out_btn = make_point_button("PlayTapeEditorMarkOut", QStringLiteral("O"),
					   tr_text("PlayTape.Editor.SetOut", "Ustaw koniec (O)"), inspector);
	connect(m_mark_out_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_mark_out_clicked);
	points->addWidget(m_mark_in_btn, 1);
	points->addWidget(m_mark_out_btn, 1);
	layout->addLayout(points);

	auto *actions = new QHBoxLayout();
	actions->setSpacing(8);
	m_preview_range_btn = make_button(tr_text("PlayTape.Editor.PlayRange", "Odtwórz zakres"), inspector,
					  "PlayTapeSecondaryBtn", IconHelper::play_icon(12, theme_color("@text@")));
	m_preview_range_btn->setObjectName("PlayTapeEditorPlayRange");
	connect(m_preview_range_btn, &QPushButton::clicked, this, [this]() {
		if (m_duration_ms <= 0) return;
		m_native_player->pause();
		m_native_player->seek(m_in_ms);
		m_native_player->play();
	});
	m_reset_range_btn = make_button(tr_text("PlayTape.Editor.FullRange", "Pełny zakres"), inspector, "PlayTapeSecondaryBtn");
	m_reset_range_btn->setObjectName("PlayTapeEditorResetRange");
	connect(m_reset_range_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_reset_range_clicked);
	actions->addWidget(m_preview_range_btn, 1);
	actions->addWidget(m_reset_range_btn);
	layout->addLayout(actions);
}

// AP-05b: the Smart Clip's marked moment; the whole section is hidden when the clip has none.
void ClipEditorWidget::build_marker_section(QVBoxLayout *layout, QWidget *inspector)
{
	m_marker_section = new QWidget(inspector);
	auto *column = new QVBoxLayout(m_marker_section);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(6);
	add_divider(column, m_marker_section);
	column->addWidget(make_heading(tr_text("PlayTape.Editor.Markers", "Markery"), m_marker_section));
	m_marker_btn = make_button(QString(), m_marker_section, "PlayTapeEditorMarkerRow",
				   IconHelper::flag_icon(14, theme_color("@warning@")));
	m_marker_btn->setObjectName("PlayTapeEditorMarker");
	m_marker_btn->setVisible(false);
	connect(m_marker_btn, &QPushButton::clicked, this, [this]() {
		if (m_marker_ms < 0) return;
		m_timeline->set_position(m_marker_ms);
		on_timeline_seek_requested(m_marker_ms);
	});
	column->addWidget(m_marker_btn);
	m_marker_section->setVisible(false);
	layout->addWidget(m_marker_section);
}

// Presets are radio buttons while there is room, a list in a narrow window; the list holds the choice.
void ClipEditorWidget::build_preset_choice(QVBoxLayout *layout, QWidget *inspector)
{
	m_preset_radios = new QWidget(inspector);
	auto *column = new QVBoxLayout(m_preset_radios);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(2);
	m_preset_group = new QButtonGroup(this);
	m_export_preset_combo = new QComboBox(inspector);
	m_export_preset_combo->setAccessibleName(tr_text("PlayTape.Editor.ExportSection", "Eksport"));
	m_export_preset_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	m_export_preset_combo->setMinimumContentsLength(12);
	for (const auto &preset : export_presets()) {
		m_export_preset_combo->addItem(preset.first, preset.second);
		auto *radio = new QRadioButton(preset.first, m_preset_radios);
		radio->setProperty("class", "PlayTapeEditorPreset");
		m_preset_group->addButton(radio, preset.second);
		column->addWidget(radio);
	}
	m_preset_group->button(0)->setChecked(true);
	connect(m_preset_group, &QButtonGroup::idClicked, m_export_preset_combo, &QComboBox::setCurrentIndex);
	m_export_preset_combo->hide();
	layout->addWidget(m_preset_radios);
	layout->addWidget(m_export_preset_combo);
}

void ClipEditorWidget::build_export_section(QVBoxLayout *layout, QWidget *inspector)
{
	add_divider(layout, inspector);
	layout->addWidget(make_heading(tr_text("PlayTape.Editor.ExportSection", "Eksport"), inspector));
	build_preset_choice(layout, inspector);

	auto *audio_row = new QHBoxLayout();
	auto *audio_label = make_label("PlayTapeEditorAudioLabel", inspector);
	audio_label->setText(tr_text("PlayTape.Editor.AudioLabel", "Dźwięk:"));
	audio_row->addWidget(audio_label);
	m_audio_track_combo = new QComboBox(inspector);
	m_audio_track_combo->setAccessibleName(audio_label->text());
	m_audio_track_combo->addItem(tr_text("PlayTape.Editor.AudioMasterMix", "Miks stereo"), 0);
	m_audio_track_combo->addItem(tr_text("PlayTape.Editor.AudioAllTracks", "Wszystkie ścieżki"), 1);
	audio_row->addWidget(m_audio_track_combo, 1);
	layout->addLayout(audio_row);

	m_estimate_label = make_label("PlayTapeEditorEstimate", inspector);
	m_estimate_label->setWordWrap(true);
	layout->addWidget(m_estimate_label);
}

// After an export: copy the file or show where it is.
void ClipEditorWidget::build_result_buttons(QVBoxLayout *layout, QWidget *card)
{
	auto *row = new QHBoxLayout();
	row->setSpacing(8);
	m_copy_export_btn = make_button(tr_text("PlayTape.Editor.CopyFile", "Kopiuj plik"), card, "PlayTapePrimaryBtn",
					IconHelper::copy_icon(14, Qt::white));
	m_copy_export_btn->setObjectName("PlayTapeEditorCopyExport");
	m_copy_export_btn->hide();
	connect(m_copy_export_btn, &QPushButton::clicked, this, [this]() {
		if (!QFileInfo::exists(m_exported_path)) return;
		auto *mime = new QMimeData();
		mime->setUrls({QUrl::fromLocalFile(m_exported_path)});
		QGuiApplication::clipboard()->setMimeData(mime);
		m_export_status_lbl->setText(tr_text("PlayTape.Editor.ExportCopied", "Skopiowano klip do schowka."));
	});
	m_folder_btn = make_button(tr_text("PlayTape.Editor.Folder", "Folder"), card, "PlayTapeSecondaryBtn",
				   IconHelper::folder_icon(14, theme_color("@text@")));
	m_folder_btn->hide();
	connect(m_folder_btn, &QPushButton::clicked, this, [this]() {
		QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(m_exported_path).absolutePath()));
	});
	row->addWidget(m_copy_export_btn, 1);
	row->addWidget(m_folder_btn);
	layout->addLayout(row);
}

void ClipEditorWidget::build_export_card(QVBoxLayout *layout, QWidget *actions)
{
	m_export_card = new QFrame(actions);
	m_export_card->setObjectName("PlayTapeEditorExportCard");
	auto *column = new QVBoxLayout(m_export_card);
	column->setContentsMargins(12, 10, 12, 10);
	column->setSpacing(8);

	m_export_status_lbl = make_label("PlayTapeEditorExportStatus", m_export_card);
	m_export_status_lbl->setWordWrap(true);
	m_export_status_lbl->hide();
	column->addWidget(m_export_status_lbl);

	m_export_progress = new QProgressBar(m_export_card);
	m_export_progress->setRange(0, 100);
	m_export_progress->setTextVisible(false);
	m_export_progress->setFixedHeight(6);
	m_export_progress->setObjectName("PlayTapeEditorExportProgress");
	m_export_progress->hide();
	column->addWidget(m_export_progress);

	m_export_cancel_btn = make_button(tr_text("PlayTape.Editor.CancelBtn", "Anuluj"), m_export_card, "PlayTapeSecondaryBtn",
					  IconHelper::close_icon(12, theme_color("@text@")));
	m_export_cancel_btn->hide();
	connect(m_export_cancel_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_cancel_export_clicked);
	column->addWidget(m_export_cancel_btn);

	m_export_retry_btn = make_button(tr_text("PlayTape.Editor.RetryBtn", "Spróbuj ponownie"), m_export_card,
					 "PlayTapePrimaryBtn", IconHelper::refresh_icon(14, Qt::white));
	m_export_retry_btn->setObjectName("PlayTapeEditorExportRetry");
	m_export_retry_btn->hide();
	connect(m_export_retry_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_retry_export_clicked);
	column->addWidget(m_export_retry_btn);

	build_result_buttons(column, m_export_card);
	m_export_card->hide();
	layout->addWidget(m_export_card);
}

void ClipEditorWidget::build_export_actions(QVBoxLayout *container, QWidget *frame)
{
	auto *actions = new QFrame(frame);
	actions->setObjectName("PlayTapeEditorExportActions");
	auto *layout = new QVBoxLayout(actions);
	layout->setContentsMargins(14, 8, 14, 12);
	layout->setSpacing(8);
	container->addWidget(actions);
	build_export_card(layout, actions);

	m_export_btn = make_button(tr_text("PlayTape.Editor.ExportBtn", "Eksportuj klip"), actions, "PlayTapePrimaryBtn",
				   IconHelper::download_icon(14, Qt::white));
	m_export_btn->setObjectName("PlayTapeEditorExport");
	m_export_btn->setToolTip(QStringLiteral("Ctrl+E"));
	connect(m_export_btn, &QPushButton::clicked, this, &ClipEditorWidget::on_export_clicked);
	layout->addWidget(m_export_btn);
}

// While a job runs or after it succeeded only the chosen preset stays; the card replaces the button.
void ClipEditorWidget::set_export_state(ExportState state)
{
	static const char *const names[] = {"idle", "busy", "ok", "error", "note"}; // PT_NO_LOC
	m_export_card->setProperty("state", QString::fromLatin1(names[static_cast<int>(state)]));
	m_export_card->style()->unpolish(m_export_card);
	m_export_card->style()->polish(m_export_card);
	m_export_card->setVisible(state != ExportState::Idle);

	const bool one_preset = state == ExportState::Busy || state == ExportState::Done;
	for (auto *radio : m_preset_group->buttons()) {
		radio->setVisible(!one_preset || radio->isChecked());
	}
	const bool retry_offered = state == ExportState::Failed && !m_export_retry_btn->isHidden();
	m_export_btn->setVisible(!one_preset && !retry_offered);
}

void ClipEditorWidget::on_preset_changed(int index)
{
	if (auto *radio = m_preset_group->button(index)) radio->setChecked(true);
	update_range_display();
}

// Below 1100 px the inspector narrows, the presets become a list and the extras step aside.
void ClipEditorWidget::fit_width(int width)
{
	const bool wide = width >= 1100;
	m_inspector->setFixedWidth(wide ? 340 : 280);
	m_preset_radios->setVisible(wide);
	m_export_preset_combo->setVisible(!wide);
	m_original_note->setVisible(wide);
	m_title_label->setMaximumWidth(std::max(200, width / 3));
	for (QWidget *extra : {static_cast<QWidget *>(m_keys_hint), static_cast<QWidget *>(m_zoom_icon),
			       static_cast<QWidget *>(m_zoom_slider)}) {
		extra->setVisible(wide);
	}
}

} // namespace playtape::frontend
