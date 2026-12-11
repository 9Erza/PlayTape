// QA-09a: output folder and library size limit of the "Nagrywanie" settings page.

#include "frontend/views/settings/recording_page.hpp"

#include "core/clip_index_manager.hpp"
#include "core/config.hpp"
#include "frontend/tr_text.hpp"
#include "playtape/logic/library_cleanup.hpp"

#include <obs-frontend-api.h>
#include <util/bmem.h>
#include <util/config-file.h>

#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QUuid>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

constexpr double kBytesPerGb = 1024.0 * 1024.0 * 1024.0;

QString default_output_folder()
{
	return QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + "/PlayTape";
}

// The folder OBS records into now, or the default when OBS has none.
QString current_output_folder()
{
	char *rec_path = obs_frontend_get_current_record_output_path();
	QString path = rec_path ? QString::fromUtf8(rec_path) : QString();
	bfree(rec_path);
	return path.isEmpty() ? default_output_folder() : path;
}

// Developer builds record into their own output folders; the page warns when one is still selected.
bool is_dev_build_folder(const QString &path)
{
	return path.contains("test-output", Qt::CaseInsensitive) || path.contains("RelWithDebInfo", Qt::CaseInsensitive);
}

QString not_a_folder_error(const QString &path)
{
	return tr_text("PlayTape.Settings.OutputFolderNotDir", "Wybrana ścieżka nie jest katalogiem: %1")
		.arg(QDir::toNativeSeparators(path));
}

QString not_writable_error(const QString &path)
{
	return tr_text("PlayTape.Settings.OutputFolderNotWritable", "Katalog nie pozwala na zapis plików: %1")
		.arg(QDir::toNativeSeparators(path));
}

// A write probe catches ACL-protected folders that QFileInfo::isWritable misses.
bool can_write_file_in(const QString &path)
{
	const QString probe_path =
		QDir(path).filePath(QStringLiteral(".playtape_write_%1").arg(QUuid::createUuid().toString(QUuid::Id128)));
	QFile probe(probe_path);
	if (!probe.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
	const bool wrote = probe.write("x", 1) == 1;
	probe.close();
	probe.remove();
	return wrote;
}

// Empty when the folder exists (or could be created) and accepts files; otherwise the message for the user.
QString folder_error(const QString &path)
{
	if (path.isEmpty()) return tr_text("PlayTape.Settings.OutputFolderEmpty", "Wybierz katalog na nagrania.");

	const QFileInfo info(path);
	if (info.exists() && !info.isDir()) return not_a_folder_error(path);
	if (!info.exists() && !QDir().mkpath(path)) {
		return tr_text("PlayTape.Settings.OutputFolderCreateFailed", "Nie udało się utworzyć katalogu: %1")
			.arg(QDir::toNativeSeparators(path));
	}
	if (!QFileInfo(path).isDir()) return not_a_folder_error(path);
	if (!can_write_file_in(path)) return not_writable_error(path);
	return QString();
}

const char *kRecordingFilePathKeys[][2] = {{"SimpleOutput", "FilePath"}, {"AdvOut", "RecFilePath"}};

QString read_config_string(config_t *cfg, const char *section, const char *name)
{
	const char *value = config_get_string(cfg, section, name);
	return value ? QString::fromUtf8(value) : QString();
}

// Writes the folder into both output modes and saves the profile; the previous values are restored
// when the save fails, so the running profile stays on the last working folder.
bool save_folder_to_profile(config_t *cfg, const QString &folder)
{
	QString previous[2];
	for (int i = 0; i < 2; ++i) {
		previous[i] = read_config_string(cfg, kRecordingFilePathKeys[i][0], kRecordingFilePathKeys[i][1]);
		config_set_string(cfg, kRecordingFilePathKeys[i][0], kRecordingFilePathKeys[i][1], folder.toUtf8().constData());
	}
	if (config_save_safe(cfg, "tmp", "bak") == CONFIG_SUCCESS) return true;

	for (int i = 0; i < 2; ++i) {
		config_set_string(cfg, kRecordingFilePathKeys[i][0], kRecordingFilePathKeys[i][1],
				  previous[i].toUtf8().constData());
	}
	return false;
}

QString save_failed_message()
{
	return tr_text("PlayTape.Settings.OutputFolderSaveFailed",
		       "Nie udało się zapisać ustawień nagrywania. Poprzedni katalog pozostaje aktywny.");
}

QString limit_preview_text(int gb, const logic::CleanupPlan &plan)
{
	const double total_gb = static_cast<double>(plan.total_bytes) / kBytesPerGb;
	if (gb <= 0) {
		return tr_text("PlayTape.Settings.LibraryLimitNone",
			       "Biblioteka zajmuje %1 GB. Bez limitu PlayTape nigdy sam nie usuwa klipów.")
			.arg(total_gb, 0, 'f', 1);
	}
	if (plan.ids.empty()) {
		return tr_text("PlayTape.Settings.LibraryLimitOk",
			       "Biblioteka zajmuje %1 GB, mieści się w limicie. Po przekroczeniu najstarsze klipy (poza ulubionymi) trafią do Kosza.")
			.arg(total_gb, 0, 'f', 1);
	}
	return tr_text("PlayTape.Settings.LibraryLimitPreview",
		       "Biblioteka zajmuje %1 GB. Przy następnym zapisie do Kosza trafi %2 najstarszych klipów (%3 GB). Ulubione zostają.")
		.arg(total_gb, 0, 'f', 1)
		.arg(plan.ids.size())
		.arg(static_cast<double>(plan.freed_bytes) / kBytesPerGb, 0, 'f', 1);
}

} // namespace

QFrame *RecordingSettingsPage::build_folder_card()
{
	auto *card = new QFrame(this);
	card->setProperty("class", "PlayTapeCard");
	auto *layout = new QVBoxLayout(card);
	layout->setSpacing(10);

	auto *header = new QLabel(tr_text("PlayTape.Settings.FolderGroup", "Katalog Zapisu Nagrań i Klipów"), card);
	header->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	layout->addWidget(header);

	auto *description = new QLabel(
		tr_text("PlayTape.Settings.FolderDesc",
			"Miejsce na dysku, w którym zapisywane są powtórki (Replay Buffer) oraz pełne nagrania."),
		card);
	description->setStyleSheet("color: #94a3b8; font-size: 11px;");
	layout->addWidget(description);

	const QString current_path = current_output_folder();
	layout->addLayout(build_folder_row(card, current_path));

	m_folder_warning_badge = new QLabel(
		tr_text("PlayTape.Settings.FolderWarning",
			"Uwaga: katalog wskazuje na folder deweloperski kompilacji! Kliknij 'Ustaw domyślny'."),
		card);
	m_folder_warning_badge->setStyleSheet("color: #f87171; font-size: 11px; font-weight: 600; padding: 4px;");
	m_folder_warning_badge->setVisible(is_dev_build_folder(current_path));
	layout->addWidget(m_folder_warning_badge);

	auto *hint = new QLabel(
		tr_text("PlayTape.Rec.FolderHint",
			"Nowe nagrania trafią tutaj od razu. Istniejące pliki nie są przenoszone ani usuwane."),
		card);
	hint->setWordWrap(true);
	hint->setStyleSheet("color: #64748b; font-size: 11px;");
	layout->addWidget(hint);

	build_library_limit_row(layout, card);
	return card;
}

// Path label with the Browse and "Ustaw domyślny" buttons.
QHBoxLayout *RecordingSettingsPage::build_folder_row(QWidget *card, const QString &current_path)
{
	auto *row = new QHBoxLayout();
	m_output_folder_label = new QLabel(current_path, card);
	m_output_folder_label->setObjectName("PlayTapeRecordingFolder");
	m_output_folder_label->setStyleSheet(
		"background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 6px 10px; color: #cbd5e1;");
	row->addWidget(m_output_folder_label, 1);

	auto *browse_btn = new QPushButton(tr_text("PlayTape.Settings.Browse", "Przeglądaj..."), card);
	browse_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(browse_btn, &QPushButton::clicked, this, &RecordingSettingsPage::on_browse_folder_clicked);
	row->addWidget(browse_btn);

	auto *reset_btn = new QPushButton(tr_text("PlayTape.Settings.ResetFolder", "Ustaw domyślny"), card);
	reset_btn->setProperty("class", "PlayTapeSecondaryBtn");
	reset_btn->setToolTip(tr_text("PlayTape.Rec.ResetFolderTip", "Przywróć domyślny folder (%USERPROFILE%\\Videos\\PlayTape)"));
	connect(reset_btn, &QPushButton::clicked, this, &RecordingSettingsPage::on_reset_folder_clicked);
	row->addWidget(reset_btn);
	return row;
}

// UX-07b: optional library size limit; over it the oldest non-favorite clips go to the Recycle Bin.
void RecordingSettingsPage::build_library_limit_row(QVBoxLayout *layout, QWidget *card)
{
	auto *row = new QHBoxLayout();
	auto *label = new QLabel(tr_text("PlayTape.Settings.LibraryLimit", "Maksymalny rozmiar biblioteki:"), card);
	label->setStyleSheet("font-weight: 600;");
	auto *spin = new QSpinBox(card);
	spin->setRange(0, 10000);
	spin->setSingleStep(10);
	spin->setSuffix(" GB");
	spin->setSpecialValueText(tr_text("PlayTape.Settings.LibraryLimitOff", "bez limitu"));
	spin->setValue(Config::instance().data().library_limit_gb);
	spin->setMinimumWidth(130);
	row->addWidget(label);
	row->addWidget(spin);
	row->addStretch(1);
	layout->addLayout(row);

	m_limit_preview = new QLabel(card);
	m_limit_preview->setWordWrap(true);
	m_limit_preview->setStyleSheet("color: #94a3b8; font-size: 11px;");
	layout->addWidget(m_limit_preview);
	connect(spin, &QSpinBox::valueChanged, this, [this](int gb) {
		Config::instance().update([gb](ConfigData &d) { d.library_limit_gb = gb; });
		update_limit_preview(gb);
	});
	update_limit_preview(spin->value());
}

void RecordingSettingsPage::update_limit_preview(int gb)
{
	if (!m_limit_preview) return;
	const auto plan = core::ClipIndexManager::instance().plan_size_limit(logic::gigabytes_to_bytes(gb));
	m_limit_preview->setText(limit_preview_text(gb, plan));
}

void RecordingSettingsPage::on_browse_folder_clicked()
{
	const QString dir = QFileDialog::getExistingDirectory(this, tr_text("PlayTape.Settings.FolderGroup", "Katalog Nagrań"));
	if (dir.isEmpty()) return;

	QString error;
	if (!set_output_folder(dir, &error) && !error.isEmpty()) {
		QMessageBox::warning(this, tr_text("PlayTape.Settings.FolderErrorTitle", "Katalog nagrań"), error);
	}
}

bool RecordingSettingsPage::prepare_output_folder(const QString &dir, QString *error_message)
{
	const QString error = folder_error(dir.trimmed());
	if (error_message && !error.isEmpty()) *error_message = error;
	return error.isEmpty();
}

bool RecordingSettingsPage::set_output_folder(const QString &dir, QString *error_message)
{
	const auto fail = [error_message](const QString &message) {
		if (error_message) *error_message = message;
		return false;
	};
	QString error;
	if (!prepare_output_folder(dir, &error)) return fail(error);

	const QString folder = QDir(dir).absolutePath();
	config_t *profile_cfg = obs_frontend_get_profile_config();
	if (profile_cfg && !save_folder_to_profile(profile_cfg, folder)) return fail(save_failed_message());

	m_output_folder_label->setText(QDir::toNativeSeparators(folder));
	Config::instance().update([&](ConfigData &d) { d.recordings_path = folder.toStdString(); });
	if (m_folder_warning_badge) m_folder_warning_badge->setVisible(is_dev_build_folder(folder));
	return true;
}

void RecordingSettingsPage::on_reset_folder_clicked()
{
	const QString default_path = default_output_folder();
	QString error;
	if (!set_output_folder(default_path, &error)) {
		QMessageBox::warning(this, tr_text("PlayTape.Settings.FolderErrorTitle", "Katalog nagrań"),
				     error.isEmpty() ? save_failed_message() : error);
		return;
	}
	emit notification_requested(tr_text("PlayTape.Rec.FolderReset", "Przywrócono domyślny folder nagrań: ") +
				    QDir::toNativeSeparators(default_path));
}

} // namespace playtape::frontend
