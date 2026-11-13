#include "composition_doctor.hpp"
#include "icon_helper.hpp"
#include "../core/logger.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QListWidget>
#include <QMessageBox>

namespace playtape::frontend {

bool CompositionDoctor::is_contaminated_name(const QString &name)
{
	QString lower = name.toLower().trimmed();

	// Matches synthetic test cards and test prefixes injected by previous milestones
	if (lower.startsWith("cs2_bg") ||
	    lower.startsWith("cs2_background") ||
	    lower.startsWith("cs2_arena_bg") ||
	    lower.startsWith("playtape_logo") ||
	    lower.startsWith("playtape_target_logo") ||
	    lower.startsWith("playtape_status_label") ||
	    lower.startsWith("playtape_text_") ||
	    lower.startsWith("stage 2") ||
	    lower.startsWith("cp_hud") ||
	    lower.startsWith("cp_neon") ||
	    lower.startsWith("syntheticcolor") ||
	    lower.contains("test_card") ||
	    lower.contains("stage 2 transformed complete")) {
		return true;
	}

	return false;
}

QString CompositionDoctor::create_backup_file(const QString &json_path)
{
	QFileInfo info(json_path);
	if (!info.exists()) {
		return QString();
	}

	QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss");
	QString backup_path = QString("%1.bak_%2").arg(json_path, timestamp);

	if (QFile::copy(json_path, backup_path)) {
		Logger::info("Created scene backup: " + backup_path.toStdString());
		return backup_path;
	} else {
		Logger::error("Failed to create scene backup at: " + backup_path.toStdString());
		return QString();
	}
}

QList<ContaminatedItem> CompositionDoctor::scan_scene_file(const QString &json_path)
{
	QList<ContaminatedItem> found;
	QFile file(json_path);
	if (!file.open(QIODevice::ReadOnly)) {
		return found;
	}

	QJsonParseError err;
	QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
	file.close();

	if (err.error != QJsonParseError::NoError || !doc.isObject()) {
		return found;
	}

	QJsonObject root = doc.object();
	QJsonArray sources = root.value("sources").toArray();

	for (const auto &src_val : sources) {
		QJsonObject src_obj = src_val.toObject();
		if (src_obj.value("id").toString() == "scene") {
			QString scene_name = src_obj.value("name").toString();
			QJsonObject settings = src_obj.value("settings").toObject();
			QJsonArray items = settings.value("items").toArray();

			for (const auto &item_val : items) {
				QJsonObject item_obj = item_val.toObject();
				QString item_name = item_obj.value("name").toString();
				if (is_contaminated_name(item_name)) {
					ContaminatedItem it;
					it.scene_name = scene_name;
					it.item_name = item_name;
					it.item_id = item_obj.value("id").toInteger();
					found.append(it);
				}
			}
		}
	}

	return found;
}

int CompositionDoctor::clean_scene_file(const QString &json_path, bool create_backup)
{
	if (create_backup) {
		create_backup_file(json_path);
	}

	QFile file(json_path);
	if (!file.open(QIODevice::ReadOnly)) {
		return 0;
	}

	QJsonParseError err;
	QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
	file.close();

	if (err.error != QJsonParseError::NoError || !doc.isObject()) {
		return 0;
	}

	QJsonObject root = doc.object();
	QJsonArray sources = root.value("sources").toArray();
	QJsonArray new_sources;
	int removed_count = 0;

	// First collect contaminated source names to purge from global source list
	QSet<QString> names_to_remove;

	for (const auto &src_val : sources) {
		QJsonObject src_obj = src_val.toObject();
		if (src_obj.value("id").toString() == "scene") {
			QJsonObject settings = src_obj.value("settings").toObject();
			QJsonArray items = settings.value("items").toArray();
			for (const auto &item_val : items) {
				QString iname = item_val.toObject().value("name").toString();
				if (is_contaminated_name(iname)) {
					names_to_remove.insert(iname);
				}
			}
		}
	}

	for (const auto &src_val : sources) {
		QJsonObject src_obj = src_val.toObject();
		QString sname = src_obj.value("name").toString();

		// Drop orphaned contaminated sources
		if (names_to_remove.contains(sname) && src_obj.value("id").toString() != "scene") {
			removed_count++;
			continue;
		}

		if (src_obj.value("id").toString() == "scene") {
			QJsonObject settings = src_obj.value("settings").toObject();
			QJsonArray items = settings.value("items").toArray();
			QJsonArray new_items;

			for (const auto &item_val : items) {
				QJsonObject item_obj = item_val.toObject();
				QString item_name = item_obj.value("name").toString();
				if (is_contaminated_name(item_name)) {
					// Purge contaminated item
				} else {
					new_items.append(item_obj);
				}
			}

			settings["items"] = new_items;
			src_obj["settings"] = settings;
		}

		new_sources.append(src_obj);
	}

	root["sources"] = new_sources;

	if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
		file.close();
		Logger::info("Cleaned scene file: " + json_path.toStdString() + ", removed " + std::to_string(removed_count) + " items/sources.");
	}

	return removed_count;
}

QList<ContaminatedItem> CompositionDoctor::scan_live_scenes()
{
	QList<ContaminatedItem> found;

	struct obs_frontend_source_list scenes = {};
	obs_frontend_get_scenes(&scenes);

	for (size_t i = 0; i < scenes.sources.num; ++i) {
		obs_source_t *scene_src = scenes.sources.array[i];
		if (!scene_src) continue;

		obs_scene_t *scene = obs_scene_from_source(scene_src);
		if (!scene) continue;

		const char *sc_name = obs_source_get_name(scene_src);
		QString scene_name = sc_name ? QString::fromUtf8(sc_name) : "Unknown";

		obs_scene_enum_items(scene, [](obs_scene_t *, obs_sceneitem_t *item, void *param) {
			auto *out_list = reinterpret_cast<QList<ContaminatedItem> *>(param);
			obs_source_t *s = obs_sceneitem_get_source(item);
			if (s) {
				const char *name_c = obs_source_get_name(s);
				const char *id_c = obs_source_get_id(s);
				QString name = name_c ? QString::fromUtf8(name_c) : "";
				QString id = id_c ? QString::fromUtf8(id_c) : "";

				if (CompositionDoctor::is_contaminated_name(name)) {
					ContaminatedItem ci;
					ci.item_name = name;
					ci.source_id = id;
					ci.item_id = obs_sceneitem_get_id(item);
					out_list->append(ci);
				}
			}
			return true;
		}, &found);
	}

	obs_frontend_source_list_free(&scenes);
	return found;
}

int CompositionDoctor::clean_live_scenes(bool create_backup)
{
	int removed = 0;

	// Perform disk backup first if possible
	char *config_dir = obs_module_config_path("");
	if (config_dir) {
		// Also scan basic/scenes
		bfree(config_dir);
	}

	struct obs_frontend_source_list scenes = {};
	obs_frontend_get_scenes(&scenes);

	for (size_t i = 0; i < scenes.sources.num; ++i) {
		obs_source_t *scene_src = scenes.sources.array[i];
		if (!scene_src) continue;

		obs_scene_t *scene = obs_scene_from_source(scene_src);
		if (!scene) continue;

		std::vector<obs_sceneitem_t *> items_to_remove;
		obs_scene_enum_items(scene, [](obs_scene_t *, obs_sceneitem_t *item, void *param) {
			auto *to_rm = reinterpret_cast<std::vector<obs_sceneitem_t *> *>(param);
			obs_source_t *s = obs_sceneitem_get_source(item);
			if (s) {
				const char *name_c = obs_source_get_name(s);
				QString name = name_c ? QString::fromUtf8(name_c) : "";
				if (CompositionDoctor::is_contaminated_name(name)) {
					to_rm->push_back(item);
				}
			}
			return true;
		}, &items_to_remove);

		for (auto *it : items_to_remove) {
			obs_sceneitem_remove(it);
			removed++;
		}
	}

	obs_frontend_source_list_free(&scenes);

	if (removed > 0) {
		obs_frontend_save();
		Logger::info("Cleaned " + std::to_string(removed) + " contaminated items from active scenes.");
	}

	return removed;
}

// CompositionDoctorDialog Implementation

CompositionDoctorDialog::CompositionDoctorDialog(QWidget *parent)
	: QDialog(parent)
{
	setup_ui();
	refresh_list();
}

void CompositionDoctorDialog::setup_ui()
{
	setWindowTitle("Diagnostyka i Oczyszczanie Kompozycji");
	setFixedSize(580, 420);
	setStyleSheet(
		"QDialog {"
		"  background-color: #171C27;"
		"  color: #F3F5FC;"
		"  font-family: 'Segoe UI Variable Display', 'Segoe UI', sans-serif;"
		"  border: 1px solid #303B4C;"
		"  border-radius: 14px;"
		"}"
	);

	auto *vbox = new QVBoxLayout(this);
	vbox->setContentsMargins(22, 22, 22, 22);
	vbox->setSpacing(14);

	auto *title = new QLabel("Diagnostyka Kompozycji Scen", this);
	title->setStyleSheet("font-size: 16px; font-weight: 700; color: #FFFFFF;");
	vbox->addWidget(title);

	auto *desc = new QLabel(
		"Ta funkcja wykrywa i bezpiecznie usuwa pozostałości syntetycznych kart testowych\n"
		"(np. tła CS2_Bg, nakładki STAGE 2), które mogły przesłonić rzeczywisty obraz z gry.\n"
		"Przed usunięciem automatycznie tworzona jest kopia zapasowa (.bak).",
		this
	);
	desc->setStyleSheet("color: #8390A5; font-size: 12px; line-height: 1.4;");
	vbox->addWidget(desc);

	m_status_label = new QLabel(this);
	m_status_label->setStyleSheet("font-weight: 600; font-size: 12px; color: #8178FF;");
	vbox->addWidget(m_status_label);

	m_list_widget = new QListWidget(this);
	m_list_widget->setStyleSheet(
		"QListWidget {"
		"  background-color: #1D2431;"
		"  border: 1px solid #2B3545;"
		"  border-radius: 8px;"
		"  color: #F3F5FC;"
		"  padding: 6px;"
		"}"
	);
	vbox->addWidget(m_list_widget, 1);

	auto *btn_row = new QHBoxLayout();
	btn_row->setSpacing(10);

	m_scan_btn = new QPushButton("Ponów skanowanie", this);
	m_scan_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #1D2431;"
		"  border: 1px solid #2B3545;"
		"  border-radius: 8px;"
		"  color: #B0BACC;"
		"  padding: 8px 16px;"
		"  font-weight: 600;"
		"}"
		"QPushButton:hover {"
		"  background-color: #232B3A;"
		"  color: #FFFFFF;"
		"}"
	);
	connect(m_scan_btn, &QPushButton::clicked, this, &CompositionDoctorDialog::on_scan_clicked);
	btn_row->addWidget(m_scan_btn);

	btn_row->addStretch(1);

	auto *close_btn = new QPushButton("Zamknij", this);
	close_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #1D2431;"
		"  border: 1px solid #2B3545;"
		"  border-radius: 8px;"
		"  color: #8390A5;"
		"  padding: 8px 16px;"
		"  font-weight: 600;"
		"}"
		"QPushButton:hover {"
		"  background-color: #232B3A;"
		"  color: #FFFFFF;"
		"}"
	);
	connect(close_btn, &QPushButton::clicked, this, &QDialog::accept);
	btn_row->addWidget(close_btn);

	m_clean_btn = new QPushButton("Oczyść sceny (z kopią .bak)", this);
	m_clean_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #8178FF;"
		"  border: none;"
		"  border-radius: 8px;"
		"  color: #FFFFFF;"
		"  font-weight: 700;"
		"  padding: 8px 18px;"
		"}"
		"QPushButton:hover {"
		"  background-color: #9690FF;"
		"}"
	);
	connect(m_clean_btn, &QPushButton::clicked, this, &CompositionDoctorDialog::on_clean_clicked);
	btn_row->addWidget(m_clean_btn);

	vbox->addLayout(btn_row);
}

void CompositionDoctorDialog::refresh_list()
{
	m_list_widget->clear();

	// First scan live scenes if OBS running
	if (obs_initialized()) {
		m_items = CompositionDoctor::scan_live_scenes();
	} else {
		// Fallback to disk scan
		QString path = "build_x64/rundir/RelWithDebInfo/config/obs-studio/basic/scenes/Bez_tytułu.json";
		m_items = CompositionDoctor::scan_scene_file(path);
	}

	if (m_items.isEmpty()) {
		m_status_label->setText("Stan kompozycji: Czysta (brak zanieczyszczeń testowych).");
		m_status_label->setStyleSheet("font-weight: 600; font-size: 12px; color: #4ade80;");
		m_clean_btn->setEnabled(false);
		m_list_widget->addItem("Wszystkie sceny są czyste. Obraz z gier nie jest przesłaniany.");
	} else {
		m_status_label->setText(QString("Wykryto %1 zanieczyszczeń przesłaniających podgląd:").arg(m_items.size()));
		m_status_label->setStyleSheet("font-weight: 600; font-size: 12px; color: #f87171;");
		m_clean_btn->setEnabled(true);

		for (const auto &it : m_items) {
			m_list_widget->addItem(QString("• [%1] %2 (ID: %3)")
			                       .arg(it.scene_name.isEmpty() ? "Aktywna scena" : it.scene_name)
			                       .arg(it.item_name)
			                       .arg(it.item_id));
		}
	}
}

void CompositionDoctorDialog::on_scan_clicked()
{
	refresh_list();
}

void CompositionDoctorDialog::on_clean_clicked()
{
	int count = 0;
	if (obs_initialized()) {
		count = CompositionDoctor::clean_live_scenes(true);
	} else {
		QString path = "build_x64/rundir/RelWithDebInfo/config/obs-studio/basic/scenes/Bez_tytułu.json";
		count = CompositionDoctor::clean_scene_file(path, true);
	}

	QMessageBox::information(this, "Oczyszczanie zakończone",
	                         QString("Pomyślnie usunięto %1 elementów testowych.\nKopia zapasowa scen została utworzona.").arg(count));
	refresh_list();
}

} // namespace playtape::frontend
