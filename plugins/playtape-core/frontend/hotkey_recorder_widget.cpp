#include "hotkey_recorder_widget.hpp"
#include "tr_text.hpp"
#include "icon_helper.hpp"
#include "keycaps.hpp"
#include "pt_style.hpp"
#include "workspace_theme.hpp"
#include "../core/logger.hpp"

#include <QKeySequence>

namespace playtape::frontend {

namespace {

QString combo_from_key_event(QKeyEvent *e)
{
	QString result;
	if (e->modifiers() & Qt::ControlModifier) result += "Ctrl+";
	if (e->modifiers() & Qt::AltModifier) result += "Alt+";
	if (e->modifiers() & Qt::ShiftModifier) result += "Shift+";
	if (e->modifiers() & Qt::MetaModifier) result += "Win+";

	int key = e->key();
	if (key >= Qt::Key_F1 && key <= Qt::Key_F24) {
		result += QString("F%1").arg(key - Qt::Key_F1 + 1);
	} else if (key >= Qt::Key_A && key <= Qt::Key_Z) {
		result += QChar(key);
	} else if (key >= Qt::Key_0 && key <= Qt::Key_9) {
		result += QChar(key);
	} else {
		switch (key) {
		case Qt::Key_Space: result += "Space"; break;
		case Qt::Key_Return:
		case Qt::Key_Enter: result += "Return"; break;
		case Qt::Key_Tab: result += "Tab"; break;
		case Qt::Key_Backspace: result += "Backspace"; break;
		case Qt::Key_Insert: result += "Insert"; break;
		case Qt::Key_Delete: result += "Delete"; break;
		case Qt::Key_Home: result += "Home"; break;
		case Qt::Key_End: result += "End"; break;
		case Qt::Key_PageUp: result += "PageUp"; break;
		case Qt::Key_PageDown: result += "PageDown"; break;
		case Qt::Key_Up: result += "Up"; break;
		case Qt::Key_Down: result += "Down"; break;
		case Qt::Key_Left: result += "Left"; break;
		case Qt::Key_Right: result += "Right"; break;
		default: {
			QString seq = QKeySequence(key).toString();
			if (!seq.isEmpty()) {
				result += seq.toUpper();
			}
			break;
		}
		}
	}
	return result;
}

} // namespace

HotkeyRecorderButton::HotkeyRecorderButton(QWidget *parent)
	: QPushButton(parent)
{
	setFocusPolicy(Qt::StrongFocus);
	setMinimumHeight(40);
	setMinimumWidth(150);
	setCursor(Qt::PointingHandCursor);
	auto *layout = new QHBoxLayout(this);
	layout->setContentsMargins(8, 0, 8, 0);
	m_caps = new Keycaps(this);
	m_caps->setAttribute(Qt::WA_TransparentForMouseEvents);
	layout->addStretch(1);
	layout->addWidget(m_caps);
	layout->addStretch(1);
	update_display();
}

void HotkeyRecorderButton::set_current_combo(const QString &combo)
{
	m_combo = combo;
	m_recording = false;
	update_display();
}

// The look comes from the stylesheet: the three states are classes, the key caps replace the text.
void HotkeyRecorderButton::update_display()
{
	const bool has_combo = !m_recording && !m_combo.isEmpty();
	set_pt_class(this, m_recording ? "ptHotkeyBtn ptHotkeyRec" : has_combo ? "ptHotkeyBtn" : "ptHotkeyBtn ptHotkeyEmpty");
	m_caps->set_combo(has_combo ? m_combo : QString());
	if (m_recording) setText(tr_text("PlayTape.HotkeyRec.PressShort", "Naciśnij klawisze… (Esc anuluje)"));
	else if (!has_combo) setText(tr_text("PlayTape.HotkeyRec.None", "Nie przypisano"));
	else setText(QString());
	setAccessibleName(m_combo);
}

void HotkeyRecorderButton::start_recording()
{
	if (m_recording) return;
	m_recording = true;
	update_display();
	grabKeyboard();
}

void HotkeyRecorderButton::stop_recording()
{
	if (!m_recording) return;
	m_recording = false;
	releaseKeyboard();
	update_display();
}

void HotkeyRecorderButton::mousePressEvent(QMouseEvent *event)
{
	if (!m_recording) {
		start_recording();
	} else {
		stop_recording();
	}
	QPushButton::mousePressEvent(event);
}

void HotkeyRecorderButton::keyPressEvent(QKeyEvent *event)
{
	if (!m_recording) {
		QPushButton::keyPressEvent(event);
		return;
	}

	int key = event->key();

	// Cancel recording on Escape
	if (key == Qt::Key_Escape) {
		stop_recording();
		event->accept();
		return;
	}

	// If only modifier is pressed, update temporary hint
	if (key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_Shift || key == Qt::Key_Meta) {
		QString mod_hint;
		if (event->modifiers() & Qt::ControlModifier) mod_hint += "Ctrl + ";
		if (event->modifiers() & Qt::AltModifier) mod_hint += "Alt + ";
		if (event->modifiers() & Qt::ShiftModifier) mod_hint += "Shift + ";
		if (event->modifiers() & Qt::MetaModifier) mod_hint += "Win + ";
		mod_hint += "...";
		setText(mod_hint);
		event->accept();
		return;
	}

	// Complete combination
	QString combo = combo_from_key_event(event);
	if (!combo.isEmpty()) {
		m_combo = combo;
		stop_recording();
		emit combo_recorded(m_combo);
	}
	event->accept();
}

void HotkeyRecorderButton::focusOutEvent(QFocusEvent *event)
{
	if (m_recording) {
		stop_recording();
	}
	QPushButton::focusOutEvent(event);
}

// HotkeyRowWidget Implementation

HotkeyRowWidget::HotkeyRowWidget(core::PlayTapeHotkeyId id,
                                 const QString &title,
                                 const QString &description,
                                 QWidget *parent)
	: QWidget(parent),
	  m_id(id)
{
	auto *main_vlayout = new QVBoxLayout(this);
	setAttribute(Qt::WA_StyledBackground, true);
	set_pt_class(this, "ptHotkeyRow");
	main_vlayout->setContentsMargins(0, 10, 0, 10);
	main_vlayout->setSpacing(6);

	auto *hlayout = new QHBoxLayout();
	hlayout->setSpacing(12);

	// Action info
	auto *info_vbox = new QVBoxLayout();
	info_vbox->setSpacing(2);

	m_title_label = new QLabel(title, this);
	set_pt_class(m_title_label, "ptHotkeyTitle");
	m_title_label->setWordWrap(true);
	info_vbox->addWidget(m_title_label);

	m_desc_label = new QLabel(description, this);
	set_pt_class(m_desc_label, "ptHotkeyDesc");
	m_desc_label->setWordWrap(true);
	info_vbox->addWidget(m_desc_label);

	hlayout->addLayout(info_vbox, 1);

	// Key Recorder Button
	m_record_btn = new HotkeyRecorderButton(this);
	m_record_btn->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
	connect(m_record_btn, &HotkeyRecorderButton::combo_recorded, this, &HotkeyRowWidget::on_combo_recorded);
	hlayout->addWidget(m_record_btn);

	// Clear Button
	m_clear_btn = new QPushButton(this);
	m_clear_btn->setIcon(IconHelper::close_icon(14, theme_color("@textSecondary@")));
	m_clear_btn->setToolTip(tr_text("PlayTape.HotkeyRec.ClearTip", "Wyczyść skrót klawiszowy"));
	m_clear_btn->setAccessibleName(m_clear_btn->toolTip());
	m_clear_btn->setFixedSize(32, 32);
	set_pt_class(m_clear_btn, "ptHotkeyIcon");
	connect(m_clear_btn, &QPushButton::clicked, this, &HotkeyRowWidget::on_clear_clicked);
	hlayout->addWidget(m_clear_btn);

	// Reset to Default Button
	m_reset_btn = new QPushButton(this);
	m_reset_btn->setIcon(IconHelper::refresh_icon(14, theme_color("@textSecondary@")));
	m_reset_btn->setToolTip(tr_text("PlayTape.HotkeyRec.DefaultTip", "Przywróć domyślny skrót klawiszowy"));
	m_reset_btn->setAccessibleName(m_reset_btn->toolTip());
	m_reset_btn->setFixedSize(32, 32);
	set_pt_class(m_reset_btn, "ptHotkeyIcon");
	connect(m_reset_btn, &QPushButton::clicked, this, &HotkeyRowWidget::on_reset_default_clicked);
	hlayout->addWidget(m_reset_btn);

	main_vlayout->addLayout(hlayout);

	// Conflict Label (hidden by default)
	m_conflict_label = new QLabel(this);
	set_pt_class(m_conflict_label, "ptWarnText");
	m_conflict_label->setWordWrap(true);
	m_conflict_label->setVisible(false);
	main_vlayout->addWidget(m_conflict_label);

	refresh_display();
}

void HotkeyRowWidget::set_description(const QString &description)
{
	if (m_desc_label) {
		m_desc_label->setText(description);
	}
}

void HotkeyRowWidget::refresh_display()
{
	std::string cur = core::HotkeyManager::instance().get_hotkey_combo(m_id);
	m_record_btn->set_current_combo(QString::fromStdString(cur));

	// Conflict detection
	core::PlayTapeHotkeyId conflict_id;
	if (!cur.empty() && core::HotkeyManager::instance().check_conflict(m_id, cur, conflict_id)) {
		m_conflict_label->setText(QString(tr_text("PlayTape.HotkeyRec.ConflictOther", "⚠️ Konflikt: skrót [%1] jest już przypisany do innej akcji!")).arg(QString::fromStdString(cur)));
		m_conflict_label->setVisible(true);
	} else {
		m_conflict_label->setVisible(false);
	}
}

void HotkeyRowWidget::on_combo_recorded(const QString &combo)
{
	std::string combo_str = combo.toStdString();
	core::PlayTapeHotkeyId conflict_id;
	if (!combo_str.empty() && core::HotkeyManager::instance().check_conflict(m_id, combo_str, conflict_id)) {
		m_conflict_label->setText(QString(tr_text("PlayTape.HotkeyRec.ConflictTaken", "⚠️ Konflikt: skrót [%1] jest już zajęty! Wybierz inną kombinację.")).arg(combo));
		m_conflict_label->setVisible(true);
		m_record_btn->set_current_combo(QString::fromStdString(core::HotkeyManager::instance().get_hotkey_combo(m_id)));
		return;
	}

	m_conflict_label->setVisible(false);
	core::HotkeyManager::instance().set_hotkey_combo(m_id, combo_str);
	emit hotkey_changed(m_id, combo);
}

void HotkeyRowWidget::on_clear_clicked()
{
	m_conflict_label->setVisible(false);
	core::HotkeyManager::instance().clear_hotkey(m_id);
	refresh_display();
	emit hotkey_changed(m_id, "");
}

void HotkeyRowWidget::on_reset_default_clicked()
{
	m_conflict_label->setVisible(false);
	core::HotkeyManager::instance().reset_to_default(m_id);
	refresh_display();
	emit hotkey_changed(m_id, QString::fromStdString(core::HotkeyManager::instance().get_hotkey_combo(m_id)));
}

} // namespace playtape::frontend
