#include "../core/clip_metadata.hpp"
#include "../core/clip_index_manager.hpp"
#include "../core/clip_export_service.hpp"
#include "../core/config.hpp"
#include "../core/logger.hpp"
#include "../core/replay_controller.hpp"
#include "../core/ui_tour_fixture.hpp"
#include "../frontend/clip_card_widget.hpp"
#include "../frontend/clip_library_widget.hpp"
#include "../frontend/clip_list_row.hpp"
#include "../frontend/clip_preview_cache.hpp"
#include "playtape/logic/library_selection.hpp"

#include "pt_check.hpp"
#include <iostream>
#include <chrono>
#include <vector>
#include <algorithm>
#include <string>
#include <set>
#include <QAction>
#include <QApplication>
#include <QButtonGroup>
#include <QKeyEvent>
#include <QMenu>
#include <memory>
#include <QCoreApplication>
#include <QProcess>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QTemporaryDir>

using namespace playtape;
using namespace playtape::core;

// QA-04: filters count calendar days, like the group headers, not 24 h windows.
static void check_date_filters_follow_calendar_days()
{
	auto &mgr = ClipIndexManager::instance();
	QTemporaryDir dir;
	const QDateTime midnight = QDate::currentDate().startOfDay();
	const auto add = [&](const char *id, const QDateTime &created) {
		ClipMetadata clip;
		clip.id = id;
		clip.file_name = std::string(id) + ".mp4";
		clip.file_path = (dir.path() + "/" + id + ".mp4").toStdString();
		clip.created_at = created.toSecsSinceEpoch();
		QFile file(QString::fromStdString(clip.file_path));
		PT_CHECK(file.open(QIODevice::WriteOnly) && file.write("1") == 1);
		PT_CHECK(mgr.add_or_update_clip(clip));
	};
	add("cal_today", midnight);
	add("cal_yesterday", midnight.addSecs(-1));
	add("cal_week", midnight.addDays(-6));
	add("cal_older", midnight.addDays(-7));

	const auto ids = [&](ClipDateFilter filter) {
		ClipFilterOptions options;
		options.date_filter = filter;
		std::set<std::string> found;
		for (const auto &clip : mgr.get_filtered_clips(options)) {
			if (clip.id.rfind("cal_", 0) == 0) found.insert(clip.id);
		}
		return found;
	};
	PT_CHECK(ids(ClipDateFilter::Today) == std::set<std::string>{"cal_today"});
	PT_CHECK(ids(ClipDateFilter::Yesterday) == std::set<std::string>{"cal_yesterday"});
	PT_CHECK((ids(ClipDateFilter::Last7Days) == std::set<std::string>{"cal_today", "cal_yesterday", "cal_week"}));
	PT_CHECK(ids(ClipDateFilter::Last30Days).size() == 4);

	for (const char *id : {"cal_today", "cal_yesterday", "cal_week", "cal_older"}) {
		mgr.remove_clip(id);
	}
}

// A missing file cannot be played or trimmed from its menu.
static void check_missing_file_menu(playtape::frontend::ClipItemWidget &item)
{
	const std::unique_ptr<QMenu> menu(item.build_menu(nullptr));
	for (const char *name : {"PlayTapeClipMenuPlay", "PlayTapeClipMenuEdit"}) {
		const auto *action = menu->findChild<QAction *>(name);
		PT_CHECK(action && !action->isEnabled());
	}
}

static void run_library_list_view_checks()
{
	// AP-04b: list view rows reuse the same fixtures/model and play signal.
	playtape::frontend::ClipLibraryWidget library;
	library.resize(1032, 620);
	library.show();
	library.populate_fixture_clips_for_demo(12);
	QCoreApplication::processEvents();
	PT_CHECK(!library.findChildren<playtape::frontend::ClipCardWidget *>().isEmpty());

	int list_played = 0;
	QObject::connect(&library, &playtape::frontend::ClipLibraryWidget::play_clip_requested, &library,
				 [&list_played](const QString &) { ++list_played; });
	library.set_view_mode_for_demo(true);
	library.populate_fixture_clips_for_demo(12); // fixture fills the active (list) view
	QCoreApplication::processEvents();
	PT_CHECK(library.list_row_count_for_demo() > 0);
	auto *row = library.findChild<playtape::frontend::ClipListRowWidget *>();
	PT_CHECK(row != nullptr);
	if (row) {
		QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
		QApplication::sendEvent(row, &enter);
	}
	PT_CHECK(list_played == 1);
	library.set_view_mode_for_demo(false);
	QCoreApplication::processEvents();
	PT_CHECK(library.list_row_count_for_demo() == 0);
	std::cout << "[PASS] AP-04b library list view" << std::endl;
}

void run_clip_library_tests()
{
	std::cout << "\n=== Running M3-C Clip Library 2.0 & Recording Experience Tests ===" << std::endl;

	// L-09: scrubbing uses only the cached sprite and restores the still when done.
	{
		using namespace playtape::frontend;
		const QTemporaryDir temp;
		PT_CHECK(temp.isValid());
		QImage sprite(clip_preview_frame_width * clip_preview_frames, clip_preview_frame_height, QImage::Format_RGB32);
		sprite.fill(Qt::black);
		{
			QPainter painter(&sprite);
			painter.fillRect(0, 0, clip_preview_frame_width, clip_preview_frame_height, Qt::red);
			painter.fillRect(sprite.width() - clip_preview_frame_width, 0,
					 clip_preview_frame_width, clip_preview_frame_height, Qt::blue);
		}
		const QString path = temp.filePath("fixture.png");
		PT_CHECK(sprite.save(path));
		ClipCardWidget card(ClipMetadata{});
		auto *cover = card.findChild<QLabel *>("PlayTapeClipArt");
		PT_CHECK(cover != nullptr);
		if (cover) {
			const auto still = cover->pixmap().cacheKey();
			card.set_preview_path(temp.filePath("missing.jpg"));
			PT_CHECK(!card.show_preview_at(0.5));
			PT_CHECK(cover->pixmap().cacheKey() == still);
			card.set_preview_path(path);
			PT_CHECK(card.show_preview_at(0.0));
			PT_CHECK(cover->pixmap().toImage().pixelColor(5, 5) == QColor(Qt::red));
			PT_CHECK(card.show_preview_at(1.0));
			PT_CHECK(cover->pixmap().toImage().pixelColor(5, 5) == QColor(Qt::blue));
			card.clear_preview();
			PT_CHECK(cover->pixmap().cacheKey() == still);
		}
		const auto original_cache_key = clip_preview_path(path);
		PT_CHECK(!original_cache_key.isEmpty());
		QFile file(path);
		const bool opened = file.open(QIODevice::Append);
		PT_CHECK(opened);
		if (opened) {
			PT_CHECK(file.write("x", 1) == 1);
			file.close();
			PT_CHECK(clip_preview_path(path) != original_cache_key);
		}
	}

	// UX-21: equal responsive columns and explicit missing-file cards.
	{
		using namespace playtape::frontend;
		ClipMetadata missing;
		missing.is_missing = true;
		missing.display_title = "A long title that requires elision at the smallest column width";
		ClipCardWidget card(missing);
		card.set_card_width(312);
		PT_CHECK(card.width() == 312);
		const auto *badge = card.findChild<QLabel *>("PlayTapeClipMissing");
		PT_CHECK(badge && !badge->isHidden());
		check_missing_file_menu(card);

		ClipLibraryWidget library;
		library.resize(1032, 620);
		library.show();
		library.populate_fixture_clips_for_demo(12);
		QCoreApplication::processEvents();
		const auto narrow = library.findChildren<ClipCardWidget *>();
		PT_CHECK(narrow.size() == 12 && library.verify_grid_geometries());
		if (!narrow.isEmpty()) {
			PT_CHECK(narrow.front()->width() >= 215);
		}
		library.resize(1672, 880);
		QCoreApplication::processEvents();
		PT_CHECK(library.verify_grid_geometries());

	}

	// Test 1: Clip metadata formatting helpers
	{
		ClipMetadata meta;
		meta.duration_seconds = 65.4;
		// Shipped UI format is zero-padded MM:SS / HH:MM:SS.
		PT_CHECK(meta.formatted_duration() == "01:05");

		meta.duration_seconds = 9.0;
		PT_CHECK(meta.formatted_duration() == "00:09");

		meta.duration_seconds = 3661.0;
		PT_CHECK(meta.formatted_duration() == "01:01:01");

		// Sizes below 1 GB are always shown in MB with one decimal.
		meta.file_size_bytes = 512;
		PT_CHECK(meta.formatted_size() == "0.0 MB");

		meta.file_size_bytes = 1024 * 1024 * 45; // 45 MB
		PT_CHECK(meta.formatted_size().find("45") != std::string::npos);

		meta.file_size_bytes = 1024ULL * 1024ULL * 1024ULL * 2ULL + 1024ULL * 1024ULL * 512ULL; // 2.5 GiB
		PT_CHECK(meta.formatted_size() == "2.50 GB");

		meta.width = 1920;
		meta.height = 1080;
		meta.fps = 60;
		PT_CHECK(meta.resolution_fps_string() == "1080p60");

		meta.width = 2560;
		meta.height = 1440;
		meta.fps = 144;
		PT_CHECK(meta.resolution_fps_string() == "1440p144");

		meta.width = 3840;
		meta.height = 2160;
		meta.fps = 60;
		PT_CHECK(meta.resolution_fps_string() == "4K60");

		meta.video_codec = "av1";
		PT_CHECK(meta.codec_badge() == "AV1");

		meta.video_codec = "h264";
		PT_CHECK(meta.codec_badge() == "H.264");

		meta.video_codec = "hevc";
		PT_CHECK(meta.codec_badge() == "HEVC");

		meta.audio_track_count = 1;
		PT_CHECK(meta.audio_tracks_badge() == "Stereo");

		meta.audio_track_count = 2;
		PT_CHECK(meta.audio_tracks_badge().find("2") != std::string::npos);

		// L-07: unknown metadata stays unknown (no invented 1080p60 AV1).
		core::ClipMetadata unknown;
		PT_CHECK(unknown.width == 0 && unknown.fps == 0 && unknown.video_codec.empty());
		PT_CHECK(unknown.resolution_fps_string().empty());
		PT_CHECK(unknown.codec_badge().empty());
		PT_CHECK(unknown.quality_badge().empty());
		PT_CHECK(unknown.audio_tracks_badge().empty());
		unknown.width = 2560;
		unknown.height = 1440;
		PT_CHECK(unknown.resolution_fps_string() == "1440p");
		PT_CHECK(unknown.quality_badge() == "1440p");
		unknown.fps = 60;
		unknown.video_codec = "av1";
		PT_CHECK(unknown.quality_badge() == "1440p60 \xE2\x80\xA2 AV1");
		unknown.width = 1600;
		unknown.height = 900;
		PT_CHECK(unknown.resolution_fps_string() == "1600x900 @ 60fps");
		core::ClipMetadata parsed_old = core::ClipMetadata::from_json(QJsonObject{});
		PT_CHECK(parsed_old.width == 0 && parsed_old.video_codec.empty());

		std::cout << "[PASS] Test 1: Metadata formatting helpers (duration, size, resolution, badges)" << std::endl;
	}

	// Test 2: JSON Serialization & Atomic Save/Load Roundtrip
	{
		QString temp_dir = QDir::tempPath() + "/playtape_test_index_" + QString::number(QDateTime::currentMSecsSinceEpoch());
		QDir().mkpath(temp_dir);

		ClipMetadata orig;
		orig.id = "clip_test_123";
		orig.file_path = (temp_dir + "/test_clip.mp4").toStdString();
		orig.file_name = "test_clip.mp4";
		orig.display_title = "Incredible Pentakill";
		orig.game_id = "league_of_legends";
		orig.game_name = "League of Legends";
		orig.created_at = 1700000000;
		orig.file_size_bytes = 104857600;
		orig.duration_seconds = 59.8;
		orig.width = 1920;
		orig.height = 1080;
		orig.fps = 60;
		orig.video_codec = "av1";
		orig.audio_track_count = 2;
		orig.audio_track_names = {"Dźwięk gry", "Mikrofon"};
		orig.is_favorite = true;
		orig.is_exported = true;
		orig.source_clip_id = "src_origin_001";
		orig.thumbnail_path = (temp_dir + "/thumb.jpg").toStdString();
		orig.is_missing = false;

		QJsonObject obj = orig.to_json();
		ClipMetadata parsed = ClipMetadata::from_json(obj);

		PT_CHECK(parsed.id == orig.id);
		PT_CHECK(parsed.file_path == orig.file_path);
		PT_CHECK(parsed.file_name == orig.file_name);
		PT_CHECK(parsed.display_title == orig.display_title);
		PT_CHECK(parsed.game_id == orig.game_id);
		PT_CHECK(parsed.game_name == orig.game_name);
		PT_CHECK(parsed.created_at == orig.created_at);
		PT_CHECK(parsed.file_size_bytes == orig.file_size_bytes);
		PT_CHECK(std::abs(parsed.duration_seconds - orig.duration_seconds) < 0.01);
		PT_CHECK(parsed.width == orig.width);
		PT_CHECK(parsed.height == orig.height);
		PT_CHECK(parsed.fps == orig.fps);
		PT_CHECK(parsed.video_codec == orig.video_codec);
		PT_CHECK(parsed.audio_track_count == orig.audio_track_count);
		PT_CHECK(parsed.audio_track_names.size() == orig.audio_track_names.size());
		PT_CHECK(parsed.is_favorite == orig.is_favorite);
		PT_CHECK(parsed.is_exported == orig.is_exported);
		PT_CHECK(parsed.source_clip_id == orig.source_clip_id);
		PT_CHECK(parsed.thumbnail_path == orig.thumbnail_path);

		// Cleanup
		QDir(temp_dir).removeRecursively();
		std::cout << "[PASS] Test 2: JSON serialization and deserialization roundtrip verified" << std::endl;
	}

	// Test 3: Clip Registration (Replay and Exported Clips)
	{
		auto &mgr = ClipIndexManager::instance();
		// Isolated index per run: a shared temp index leaks clips between runs and breaks
		// the exact-count search/filter assertions below.
		const std::string index_dir = (QDir::tempPath() + "/playtape_clip_index_test_" +
					       QString::number(QDateTime::currentMSecsSinceEpoch()))
						      .toStdString();
		mgr.initialize(index_dir);

		// Create a physical temporary dummy video file
		QString temp_dir = QDir::tempPath() + "/playtape_clips_test_" + QString::number(QDateTime::currentMSecsSinceEpoch());
		QDir().mkpath(temp_dir);
		QString clip1_path = temp_dir + "/Replay_2026-11-12_20-00-00.mp4";
		QFile file1(clip1_path);
		PT_CHECK(file1.open(QIODevice::WriteOnly));
		file1.write("dummy_video_content_bytes_for_testing");
		file1.close();

		GameIdentity game_id;
		game_id.exe_name = "League of Legends.exe";
		game_id.game_name = "League of Legends";
		game_id.source = GameSource::KnownList;

		std::string reg_id = mgr.register_new_replay(clip1_path.toStdString(), game_id).id;
		PT_CHECK(!reg_id.empty());

		auto found = mgr.get_clip_by_id(reg_id);
		PT_CHECK(found.has_value());
		PT_CHECK(found->game_name == "League of Legends");
		PT_CHECK(found->file_name == "Replay_2026-11-12_20-00-00.mp4");
		PT_CHECK(!found->is_exported);

		// Register an exported sub-clip
		QString clip_exp_path = temp_dir + "/Replay_2026-11-12_20-00-00_clip_001.mp4";
		QFile file_exp(clip_exp_path);
		PT_CHECK(file_exp.open(QIODevice::WriteOnly));
		file_exp.write("exported_video_bytes");
		file_exp.close();

		std::string exp_id = mgr.register_exported_clip(clip_exp_path.toStdString(), reg_id, "League of Legends").id;
		PT_CHECK(!exp_id.empty());

		auto found_exp = mgr.get_clip_by_id(exp_id);
		PT_CHECK(found_exp.has_value());
		PT_CHECK(found_exp->is_exported == true);
		PT_CHECK(found_exp->source_clip_id == reg_id);
		PT_CHECK(found_exp->game_name == "League of Legends");

		// UX-21: the two source buttons select their own categories.
		const QString smart_path = temp_dir + "/smart.mp4";
		PT_CHECK(QFile::copy(clip1_path, smart_path));
		ClipMetadata smart;
		smart.id = "test-smart-source";
		smart.file_name = "smart.mp4";
		smart.file_path = smart_path.toStdString();
		smart.is_smart_clip = true;
		PT_CHECK(mgr.add_or_update_clip(smart));
		const bool saved_ack = playtape::Config::instance().data().smart_clips_experimental_ack;
		{
			// DEC-9: locked until the acknowledgement.
			playtape::Config::instance().data().smart_clips_experimental_ack = false;
			frontend::ClipLibraryWidget library;
			auto *locked_group = library.findChild<QButtonGroup *>("PlayTapeLibrarySourceGroup");
			auto *smart_button = locked_group ? locked_group->button(static_cast<int>(ClipSourceFilter::SmartOnly))
							  : nullptr;
			PT_CHECK(smart_button && !smart_button->isEnabled() && !smart_button->toolTip().isEmpty());
		}
		playtape::Config::instance().data().smart_clips_experimental_ack = true;
		{
			frontend::ClipLibraryWidget library;
			auto *group = library.findChild<QButtonGroup *>("PlayTapeLibrarySourceGroup");
			PT_CHECK(group);
			if (group) {
				for (const auto filter : {ClipSourceFilter::SmartOnly, ClipSourceFilter::ManualOnly}) {
					auto *button = group->button(static_cast<int>(filter));
					PT_CHECK(button);
					if (button) {
						button->click();
						const auto cards = library.findChildren<frontend::ClipCardWidget *>();
						PT_CHECK(!cards.isEmpty());
						for (const auto *card : cards) {
							PT_CHECK(card->metadata().is_smart_clip == (filter == ClipSourceFilter::SmartOnly));
						}
					}
				}
			}
		}
		playtape::Config::instance().data().smart_clips_experimental_ack = saved_ack;
		mgr.remove_clip(smart.id);

		// Clean up
		mgr.remove_clip(reg_id);
		mgr.remove_clip(exp_id);
		QDir(temp_dir).removeRecursively();

		std::cout << "[PASS] Test 3: Registering replay clip and exported sub-clip verified" << std::endl;
	}

	// UX-27: multi-select handles 300+ clips, reports missing files, keeps mode on clear.
	{
		frontend::ClipLibraryWidget library;
		library.resize(1032, 620);
		library.populate_fixture_clips_for_demo(320);
		library.set_selection_mode_for_demo(true);
		library.select_all_matching_for_demo();
		PT_CHECK(library.selected_count_for_demo() == 320);

		auto *bar = library.findChild<QFrame *>("PlayTapeLibraryBulk");
		auto *count_label = library.findChild<QLabel *>("PlayTapeLibraryBulkCount");
		auto *status_label = library.findChild<QLabel *>("PlayTapeLibraryBulkStatus");
		auto *copy_btn = library.findChild<QPushButton *>("PlayTapeLibraryBulkCopy");
		auto *clear_btn = library.findChild<QPushButton *>("PlayTapeLibraryBulkClear");
		PT_CHECK(bar && count_label && status_label && copy_btn && clear_btn);
		if (bar && count_label && status_label && copy_btn && clear_btn) {
			PT_CHECK(!bar->isHidden());
			PT_CHECK(count_label->text().contains("320"));
			copy_btn->click();
			PT_CHECK(status_label->text().contains("0") && status_label->text().contains("320"));
			PT_CHECK(library.selected_count_for_demo() == 320);
			clear_btn->click();
			PT_CHECK(library.selected_count_for_demo() == 0);
			PT_CHECK(!bar->isHidden());
			library.set_selection_mode_for_demo(false);
			PT_CHECK(bar->isHidden());
		}
		std::cout << "[PASS] UX-27: 320-clip selection, missing-file copy report and clear verified" << std::endl;
	}

	// UX-27: bulk favorites update the index once and keep the active game filter.
	{
		auto &mgr = ClipIndexManager::instance();
		const QString temp_dir = QDir::tempPath() + "/playtape_bulk_test_" +
					 QString::number(QDateTime::currentMSecsSinceEpoch());
		QDir().mkpath(temp_dir);
		std::vector<std::string> ids;
		for (int i = 0; i < 3; ++i) {
			const QString path = temp_dir + QString("/bulk_%1.mp4").arg(i);
			QFile file(path);
			PT_CHECK(file.open(QIODevice::WriteOnly));
			file.write("bulk");
			file.close();
			ClipMetadata clip;
			clip.id = "ux27_bulk_" + std::to_string(i);
			clip.file_name = QFileInfo(path).fileName().toStdString();
			clip.file_path = path.toStdString();
			clip.game_name = "UX27 Game";
			clip.file_size_bytes = 4;
			PT_CHECK(mgr.add_or_update_clip(clip));
			ids.push_back(clip.id);
		}

		frontend::ClipLibraryWidget library;
		library.refresh_library(false);
		auto *game_filter = library.findChild<QComboBox *>("PlayTapeLibraryGameFilter");
		PT_CHECK(game_filter != nullptr);
		if (game_filter) {
			const int game_index = game_filter->findData(QStringLiteral("UX27 Game"));
			PT_CHECK(game_index >= 0);
			game_filter->setCurrentIndex(game_index);
			QCoreApplication::processEvents();

			library.set_selection_mode_for_demo(true);
			library.select_all_matching_for_demo();
			PT_CHECK(library.selected_count_for_demo() == 3);
			PT_CHECK(library.set_favorite_selected_for_demo(true) == 3);
			for (const auto &id : ids) {
				auto clip = mgr.get_clip_by_id(id);
				PT_CHECK(clip && clip->is_favorite);
			}
			PT_CHECK(game_filter->currentData().toString() == QStringLiteral("UX27 Game"));

			auto *fav_btn = library.findChild<QPushButton *>("PlayTapeLibraryBulkFavorite");
			PT_CHECK(fav_btn != nullptr);
			if (fav_btn) {
				fav_btn->click();
				for (const auto &id : ids) {
					auto clip = mgr.get_clip_by_id(id);
					PT_CHECK(clip && !clip->is_favorite);
				}
			}
			PT_CHECK(library.selected_count_for_demo() == 3);
			PT_CHECK(game_filter->currentData().toString() == QStringLiteral("UX27 Game"));
		}

		// A missing file is filtered out by the planner before the manager is called.
		ClipMetadata missing;
		missing.id = "ux27_missing_file";
		missing.file_name = "missing.mp4";
		missing.file_path = (temp_dir + "/missing.mp4").toStdString();
		missing.file_size_bytes = 1;
		PT_CHECK(mgr.add_or_update_clip(missing));
		const auto missing_plan =
			logic::plan_library_bulk_delete({{missing.id, 1, false, false}});
		PT_CHECK(missing_plan.missing_ids.size() == 1 && missing_plan.deletable_ids.empty());
		mgr.remove_clip(missing.id);

		for (const auto &id : ids) {
			mgr.remove_clip(id);
		}
		QDir(temp_dir).removeRecursively();
		std::cout << "[PASS] UX-27: bulk favorites keep the active filter verified" << std::endl;
	}

	// Test 4: Favorites Toggle & Renaming Persistence
	{
		auto &mgr = ClipIndexManager::instance();
		QString temp_dir = QDir::tempPath() + "/playtape_fav_test_" + QString::number(QDateTime::currentMSecsSinceEpoch());
		QDir().mkpath(temp_dir);
		QString file_path = temp_dir + "/favorite_test.mp4";
		QFile f(file_path);
		PT_CHECK(f.open(QIODevice::WriteOnly));
		f.write("content");
		f.close();

		GameIdentity id;
		id.game_name = "Cyberpunk 2077";
		std::string clip_id = mgr.register_new_replay(file_path.toStdString(), id).id;
		PT_CHECK(!clip_id.empty());

		// Toggle favorite
		mgr.set_favorite(clip_id, true);
		auto c = mgr.get_clip_by_id(clip_id);
		PT_CHECK(c.has_value());
		PT_CHECK(c->is_favorite == true);

		// Set custom display title
		mgr.set_display_title(clip_id, "Night City Drive 1080p");
		c = mgr.get_clip_by_id(clip_id);
		PT_CHECK(c.has_value());
		PT_CHECK(c->display_title == "Night City Drive 1080p");

		// Untoggle favorite
		mgr.set_favorite(clip_id, false);
		c = mgr.get_clip_by_id(clip_id);
		PT_CHECK(c.has_value());
		PT_CHECK(c->is_favorite == false);

		// Clean up
		mgr.remove_clip(clip_id);
		QDir(temp_dir).removeRecursively();

		std::cout << "[PASS] Test 4: Favorites toggle and custom display title verified" << std::endl;
	}

	// Test 5: Search Query Filtering
	{
		auto &mgr = ClipIndexManager::instance();
		QString temp_dir = QDir::tempPath() + "/playtape_search_test_" + QString::number(QDateTime::currentMSecsSinceEpoch());
		QDir().mkpath(temp_dir);

		auto make_clip = [&](const std::string &name, const std::string &game, const std::string &title) -> std::string {
			QString path = temp_dir + "/" + QString::fromStdString(name);
			QFile f(path);
			if (f.open(QIODevice::WriteOnly)) { f.write("1"); f.close(); }
			GameIdentity gi;
			gi.game_name = game;
			std::string cid = mgr.register_new_replay(path.toStdString(), gi).id;
			if (!title.empty()) mgr.set_display_title(cid, title);
			return cid;
		};

		std::string c1 = make_clip("Replay_CS2_Ace.mp4", "Counter-Strike 2", "Incredible 1v5 Ace");
		std::string c2 = make_clip("Replay_LoL_Baron.mp4", "League of Legends", "Baron Steal Smite");
		std::string c3 = make_clip("Replay_Cyberpunk_Chase.mp4", "Cyberpunk 2077", "Police Chase");

		// Search by title "1v5" ("Ace" would also match "Chase")
		ClipFilterOptions opt;
		opt.search_query = "1V5";
		auto results = mgr.get_filtered_clips(opt);
		PT_CHECK(results.size() == 1 && results[0].id == c1);

		// Search by game "League"
		opt.search_query = "league";
		results = mgr.get_filtered_clips(opt);
		PT_CHECK(results.size() == 1 && results[0].id == c2);

		// Search by filename part "Chase"
		opt.search_query = "chase";
		results = mgr.get_filtered_clips(opt);
		PT_CHECK(results.size() == 1 && results[0].id == c3);

		// Empty search returns all 3
		opt.search_query = "";
		results = mgr.get_filtered_clips(opt);
		PT_CHECK(results.size() >= 3);

		// Clean up
		mgr.remove_clip(c1);
		mgr.remove_clip(c2);
		mgr.remove_clip(c3);
		QDir(temp_dir).removeRecursively();

		std::cout << "[PASS] Test 5: Case-insensitive multi-attribute search filtering verified" << std::endl;
	}

	// Test 6: Game & Favorites Filtering
	{
		auto &mgr = ClipIndexManager::instance();
		QString temp_dir = QDir::tempPath() + "/playtape_filter_test_" + QString::number(QDateTime::currentMSecsSinceEpoch());
		QDir().mkpath(temp_dir);

		auto make_clip = [&](const std::string &name, const std::string &game, bool fav) -> std::string {
			QString path = temp_dir + "/" + QString::fromStdString(name);
			QFile f(path);
			if (f.open(QIODevice::WriteOnly)) { f.write("1"); f.close(); }
			GameIdentity gi;
			gi.game_name = game;
			std::string cid = mgr.register_new_replay(path.toStdString(), gi).id;
			if (fav) mgr.set_favorite(cid, true);
			return cid;
		};

		std::string c1 = make_clip("c1.mp4", "GameAlpha", true);
		std::string c2 = make_clip("c2.mp4", "GameAlpha", false);
		std::string c3 = make_clip("c3.mp4", "GameBeta", true);

		// Filter by GameAlpha
		ClipFilterOptions opt;
		opt.game_name = "GameAlpha";
		auto r = mgr.get_filtered_clips(opt);
		PT_CHECK(r.size() == 2);

		// Filter by GameBeta
		opt.game_name = "GameBeta";
		r = mgr.get_filtered_clips(opt);
		PT_CHECK(r.size() == 1 && r[0].id == c3);

		// Filter by Favorites Only
		opt.game_name = "";
		opt.favorites_only = true;
		r = mgr.get_filtered_clips(opt);
		bool found_c1 = false, found_c3 = false, found_c2 = false;
		for (const auto &item : r) {
			if (item.id == c1) found_c1 = true;
			if (item.id == c3) found_c3 = true;
			if (item.id == c2) found_c2 = true;
		}
		PT_CHECK(found_c1 && found_c3 && !found_c2);

		// Clean up
		mgr.remove_clip(c1);
		mgr.remove_clip(c2);
		mgr.remove_clip(c3);
		QDir(temp_dir).removeRecursively();

		std::cout << "[PASS] Test 6: Specific game and favorites filtering verified" << std::endl;
	}

	// Test 7: Date Filtering (Today, Yesterday, Last 7 Days, Last 30 Days)
	{
		auto &mgr = ClipIndexManager::instance();
		QString temp_dir = QDir::tempPath() + "/playtape_date_test_" + QString::number(QDateTime::currentMSecsSinceEpoch());
		QDir().mkpath(temp_dir);

		int64_t now_sec = QDateTime::currentSecsSinceEpoch();

		ClipMetadata c_today;
		c_today.id = "c_today";
		c_today.file_name = "today.mp4";
		c_today.file_path = (temp_dir + "/today.mp4").toStdString();
		c_today.created_at = now_sec;
		{ QFile f(QString::fromStdString(c_today.file_path)); if (f.open(QIODevice::WriteOnly)) { f.write("1"); f.close(); } }

		ClipMetadata c_yesterday;
		c_yesterday.id = "c_yesterday";
		c_yesterday.file_name = "yesterday.mp4";
		c_yesterday.file_path = (temp_dir + "/yesterday.mp4").toStdString();
		c_yesterday.created_at = QDateTime::currentDateTime().addDays(-1).toSecsSinceEpoch();
		{ QFile f(QString::fromStdString(c_yesterday.file_path)); if (f.open(QIODevice::WriteOnly)) { f.write("1"); f.close(); } }

		ClipMetadata c_old;
		c_old.id = "c_old";
		c_old.file_name = "old.mp4";
		c_old.file_path = (temp_dir + "/old.mp4").toStdString();
		c_old.created_at = now_sec - (86400 * 45); // 45 days ago
		{ QFile f(QString::fromStdString(c_old.file_path)); if (f.open(QIODevice::WriteOnly)) { f.write("1"); f.close(); } }

		// register_new_replay() stamps created_at = now, so insert the back-dated metadata directly.
		PT_CHECK(mgr.add_or_update_clip(c_today));
		PT_CHECK(mgr.add_or_update_clip(c_yesterday));
		PT_CHECK(mgr.add_or_update_clip(c_old));
		const std::string id_today = c_today.id;
		const std::string id_yest = c_yesterday.id;
		const std::string id_old = c_old.id;

		// Date filter Today
		ClipFilterOptions opt;
		opt.date_filter = ClipDateFilter::Today;
		auto r = mgr.get_filtered_clips(opt);
		bool has_today = false;
		for (const auto &item : r) {
			if (item.id == id_today) has_today = true;
			PT_CHECK(item.id != id_old);
		}
		PT_CHECK(has_today);

		// Clean up
		mgr.remove_clip(id_today);
		mgr.remove_clip(id_yest);
		mgr.remove_clip(id_old);
		QDir(temp_dir).removeRecursively();

		check_date_filters_follow_calendar_days();

		std::cout << "[PASS] Test 7: Date filtering (Today, Yesterday, Ranges) verified" << std::endl;
	}

	// Test 8: All 8 Sorting Modes
	{
		std::vector<ClipMetadata> list;

		ClipMetadata m1; m1.id = "1"; m1.file_name = "clipA.mp4"; m1.display_title = "Alpha"; m1.created_at = 1000; m1.duration_seconds = 10; m1.file_size_bytes = 100;
		ClipMetadata m2; m2.id = "2"; m2.file_name = "clipB.mp4"; m2.display_title = "Beta"; m2.created_at = 3000; m2.duration_seconds = 60; m2.file_size_bytes = 500;
		ClipMetadata m3; m3.id = "3"; m3.file_name = "clipC.mp4"; m3.display_title = "Gamma"; m3.created_at = 2000; m3.duration_seconds = 30; m3.file_size_bytes = 300;

		list = {m1, m2, m3};

		// 1. NewestFirst
		auto s = list;
		ClipIndexManager::sort_clips(s, ClipSortMode::NewestFirst);
		PT_CHECK(s[0].id == "2" && s[1].id == "3" && s[2].id == "1");

		// 2. OldestFirst
		s = list;
		ClipIndexManager::sort_clips(s, ClipSortMode::OldestFirst);
		PT_CHECK(s[0].id == "1" && s[1].id == "3" && s[2].id == "2");

		// 3. DurationDesc
		s = list;
		ClipIndexManager::sort_clips(s, ClipSortMode::DurationDesc);
		PT_CHECK(s[0].id == "2" && s[1].id == "3" && s[2].id == "1");

		// 4. DurationAsc
		s = list;
		ClipIndexManager::sort_clips(s, ClipSortMode::DurationAsc);
		PT_CHECK(s[0].id == "1" && s[1].id == "3" && s[2].id == "2");

		// 5. SizeDesc
		s = list;
		ClipIndexManager::sort_clips(s, ClipSortMode::SizeDesc);
		PT_CHECK(s[0].id == "2" && s[1].id == "3" && s[2].id == "1");

		// 6. SizeAsc
		s = list;
		ClipIndexManager::sort_clips(s, ClipSortMode::SizeAsc);
		PT_CHECK(s[0].id == "1" && s[1].id == "3" && s[2].id == "2");

		// 7. TitleAsc
		s = list;
		ClipIndexManager::sort_clips(s, ClipSortMode::TitleAsc);
		PT_CHECK(s[0].id == "1" && s[1].id == "2" && s[2].id == "3");

		// 8. TitleDesc
		s = list;
		ClipIndexManager::sort_clips(s, ClipSortMode::TitleDesc);
		PT_CHECK(s[0].id == "3" && s[1].id == "2" && s[2].id == "1");

		std::cout << "[PASS] Test 8: All 8 sorting modes verified" << std::endl;
	}

	// Test 9: Safe Deletion & Recycle Bin Logic
	{
		auto &mgr = ClipIndexManager::instance();
		QString temp_dir = QDir::tempPath() + "/playtape_del_test_" + QString::number(QDateTime::currentMSecsSinceEpoch());
		QDir().mkpath(temp_dir);

		QString file_path = temp_dir + "/delete_me.mp4";
		QFile f(file_path);
		PT_CHECK(f.open(QIODevice::WriteOnly));
		f.write("content to delete");
		f.close();
		PT_CHECK(QFileInfo::exists(file_path));

		GameIdentity gi;
		std::string cid = mgr.register_new_replay(file_path.toStdString(), gi).id;
		PT_CHECK(!cid.empty());
		PT_CHECK(mgr.get_clip_by_id(cid).has_value());

		// Move to recycle bin
		bool deleted = mgr.delete_clip(cid);
		PT_CHECK(deleted);
		PT_CHECK(!QFileInfo::exists(file_path)); // Removed from original folder!
		PT_CHECK(!mgr.get_clip_by_id(cid).has_value()); // Removed from index!

		QDir(temp_dir).removeRecursively();
		std::cout << "[PASS] Test 9: Safe deletion (move to trash / recycle bin) verified" << std::endl;
	}

	// Test 10: External deletion hides a clip, and restoring it preserves its metadata.
	{
		auto &mgr = ClipIndexManager::instance();
		QTemporaryDir temp;
		PT_CHECK(temp.isValid());
		const QString path = temp.filePath("External deletion fixture.mp4");
		QFile file(path);
		PT_CHECK(file.open(QIODevice::WriteOnly));
		file.write("fixture");
		file.close();
		const auto id = mgr.register_new_replay(path.toStdString(), GameIdentity{}).id;
		PT_CHECK(mgr.set_favorite(id, true));
		ClipFilterOptions filter;
		filter.search_query = "External deletion fixture";
		PT_CHECK(mgr.get_filtered_clips(filter).size() == 1);

		const QString moved = temp.filePath("temporarily moved");
		PT_CHECK(QFile::rename(path, moved));
		mgr.scan_directory(temp.filePath("unavailable output folder").toStdString());
		const auto missing = mgr.get_clip_by_id(id);
		PT_CHECK(missing && missing->is_missing);
		PT_CHECK(mgr.get_filtered_clips(filter).empty());
		const auto clips = mgr.get_all_clips();
		PT_CHECK(std::none_of(clips.begin(), clips.end(), [&](const auto &clip) { return clip.id == id; }));

		PT_CHECK(QFile::rename(moved, path));
		mgr.scan_directory(temp.path().toStdString());
		const auto restored = mgr.get_filtered_clips(filter);
		PT_CHECK(restored.size() == 1 && restored.front().id == id && restored.front().is_favorite);
		mgr.remove_clip(id);
		std::cout << "[PASS] Test 10: Missing clips disappear and restored clips retain metadata" << std::endl;
	}

	// Test 11: Scalability & Latency Benchmarks (100, 500, 1000 items)
	{
		std::cout << "\n--- Running Scalability & Latency Benchmarks ---" << std::endl;
		std::vector<int> counts = {100, 500, 1000};

		for (int count : counts) {
			std::vector<ClipMetadata> synthetic_clips;
			synthetic_clips.reserve(count);

			for (int i = 0; i < count; ++i) {
				ClipMetadata m;
				m.id = "bench_" + std::to_string(i);
				m.file_name = "Clip_" + std::to_string(i) + ".mp4";
				m.file_path = "C:/Recordings/" + m.file_name;
				m.display_title = (i % 2 == 0) ? ("Pentakill Highlight " + std::to_string(i)) : ("Clutch Play " + std::to_string(i));
				m.game_id = (i % 3 == 0) ? "lol" : ((i % 3 == 1) ? "cs2" : "cyberpunk");
				m.game_name = (i % 3 == 0) ? "League of Legends" : ((i % 3 == 1) ? "Counter-Strike 2" : "Cyberpunk 2077");
				m.created_at = 1700000000 + i * 60;
				m.duration_seconds = 10.0 + (i % 300);
				m.file_size_bytes = 1024ULL * 1024ULL * (20 + (i % 200));
				m.width = 1920;
				m.height = 1080;
				m.fps = 60;
				m.video_codec = "av1";
				m.is_favorite = (i % 5 == 0);
				synthetic_clips.push_back(m);
			}

			// Benchmark 1: Sort Latency
			auto start_sort = std::chrono::high_resolution_clock::now();
			ClipIndexManager::sort_clips(synthetic_clips, ClipSortMode::NewestFirst);
			auto end_sort = std::chrono::high_resolution_clock::now();
			double sort_ms = std::chrono::duration<double, std::milli>(end_sort - start_sort).count();

			// Benchmark 2: Search / Filter Latency
			auto start_filter = std::chrono::high_resolution_clock::now();
			std::vector<ClipMetadata> filtered;
			for (const auto &item : synthetic_clips) {
				if (item.display_title.find("Pentakill") != std::string::npos && item.game_name == "League of Legends") {
					filtered.push_back(item);
				}
			}
			auto end_filter = std::chrono::high_resolution_clock::now();
			double filter_ms = std::chrono::duration<double, std::milli>(end_filter - start_filter).count();

			// Benchmark 3: JSON Serialization Latency
			auto start_json = std::chrono::high_resolution_clock::now();
			QJsonArray arr;
			for (const auto &item : synthetic_clips) {
				arr.append(item.to_json());
			}
			QJsonDocument doc(arr);
			QByteArray json_data = doc.toJson(QJsonDocument::Compact);
			auto end_json = std::chrono::high_resolution_clock::now();
			double json_ms = std::chrono::duration<double, std::milli>(end_json - start_json).count();

			std::cout << "[BENCHMARK " << count << " CLIPS] Sort: " << sort_ms << " ms | Filter: " << filter_ms
			          << " ms | JSON (" << (json_data.size() / 1024) << " KB): " << json_ms << " ms" << std::endl;

			PT_CHECK(sort_ms < 50.0);   // Sort must be well under 50ms (typically <2ms)
			PT_CHECK(filter_ms < 20.0); // Filter must be well under 20ms (typically <1ms)
			PT_CHECK(json_ms < 100.0);  // JSON serialization under 100ms
		}

		std::cout << "[PASS] Test 11: Scalability & latency benchmarks (100, 500, 1000 items) verified" << std::endl;
	}

	// Test 12: ReplayController Non-Blocking Save Concurrency Safety
	{
		auto &rc = ReplayController::instance();
		// The controller is a singleton shared with earlier suites: start from a stopped buffer.
		// (In test mode the controller treats the OBS buffer as active, so the "inactive"
		// rejection path cannot be exercised here; see replay controller cases instead.)
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.state() == ReplayState::Buffering || rc.state() == ReplayState::ExternallyControlled);

		// A save is accepted, a concurrent one is rejected without blocking
		PT_CHECK(rc.RequestSaveReplay("unit_test"));
		PT_CHECK(!rc.RequestSaveReplay("unit_test_second"));
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED);
		PT_CHECK(rc.state() == ReplayState::Buffering || rc.state() == ReplayState::ExternallyControlled);

		// Leave the shared controller stopped for later suites
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		std::cout << "[PASS] Test 12: ReplayController concurrency safety verified" << std::endl;
	}

	// Test 13 (L-01): scanning a big folder returns quickly; ffprobe is queued, not run inline.
	{
		auto &mgr = ClipIndexManager::instance();
		mgr.set_test_mode(true); // queue probes, start no ffprobe process
		const QString dir = QDir::tempPath() + "/playtape_scan_test_" + QString::number(QDateTime::currentMSecsSinceEpoch());
		QDir().mkpath(dir);
		for (int i = 0; i < 200; ++i) {
			QFile f(dir + QString("/Clip %1 \u0105\u0107.mp4").arg(i));
			PT_CHECK(f.open(QIODevice::WriteOnly));
			f.write("x");
			f.close();
		}
		const size_t before = mgr.total_clip_count();
		const size_t probes_before = mgr.pending_probe_count();
		const auto t0 = std::chrono::steady_clock::now();
		mgr.scan_directory(dir.toStdString());
		const double scan_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
		std::cout << "  scan_directory(200 files): " << scan_ms << " ms" << std::endl;
		PT_CHECK(mgr.total_clip_count() == before + 200);
		PT_CHECK(mgr.pending_probe_count() == probes_before + 200);
		PT_CHECK(scan_ms < 200.0);

		// A second scan does not queue the same files again.
		mgr.scan_directory(dir.toStdString());
		PT_CHECK(mgr.pending_probe_count() == probes_before + 200);

		// The probe result is applied from ffprobe's JSON.
		ClipMetadata m;
		const QByteArray json = R"({"format":{"duration":"12.5","size":"1000"},"streams":[
			{"codec_type":"video","width":2560,"height":1440,"codec_name":"av1","r_frame_rate":"120/1"},
			{"codec_type":"audio"},{"codec_type":"audio"}]})";
		PT_CHECK(ClipIndexManager::apply_probe_json(m, json));
		PT_CHECK(m.duration_seconds > 12.4 && m.duration_seconds < 12.6);
		PT_CHECK(m.width == 2560 && m.height == 1440 && m.fps == 120 && m.video_codec == "av1");
		PT_CHECK(m.audio_track_count == 2);
		PT_CHECK(!ClipIndexManager::apply_probe_json(m, QByteArray("not json")));

		for (const auto &c : mgr.get_all_clips()) {
			if (QString::fromStdString(c.file_path).startsWith(dir)) {
				mgr.remove_from_index(c.id);
			}
		}
		PT_CHECK(mgr.pending_probe_count() == probes_before);
		PT_CHECK(mgr.total_clip_count() == before);
		mgr.set_test_mode(false);
		QDir(dir).removeRecursively();
		std::cout << "[PASS] Test 13: background library scan (L-01)" << std::endl;
	}

	// Test 14 (L-01): the background ffprobe really fills in the duration (needs bundled ffmpeg/ffprobe).
	{
		const QString ffmpeg = ClipExportService::find_ffmpeg_executable();
		const QString ffprobe = ClipExportService::find_ffprobe_executable();
		if (ffmpeg.isEmpty() || ffprobe.isEmpty()) {
			std::cout << "[SKIP] Test 14: ffmpeg/ffprobe not found" << std::endl;
		} else {
			auto &mgr = ClipIndexManager::instance();
			const QString dir = QDir::tempPath() + "/playtape_probe_test_" + QString::number(QDateTime::currentMSecsSinceEpoch());
			QDir().mkpath(dir);
			const QString clip = dir + "/probe.mp4";
			QProcess gen;
			gen.start(ffmpeg, {"-y", "-f", "lavfi", "-i", "testsrc=size=320x240:rate=30", "-t", "2", "-pix_fmt", "yuv420p", clip});
			PT_CHECK(gen.waitForFinished(20000));
			PT_CHECK(QFile::exists(clip));

			mgr.scan_directory(dir.toStdString());
			auto c = mgr.get_clip_by_path(QFileInfo(clip).absoluteFilePath().toStdString());
			PT_CHECK(c.has_value());
			const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
			double duration = 0.0;
			while (std::chrono::steady_clock::now() < deadline) {
				QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
				auto now = mgr.get_clip_by_path(QFileInfo(clip).absoluteFilePath().toStdString());
				if (now && now->duration_seconds > 0.0) {
					duration = now->duration_seconds;
					PT_CHECK(now->width == 320 && now->height == 240);
					break;
				}
			}
			PT_CHECK(duration > 1.5 && duration < 2.5);
			if (c) mgr.remove_from_index(c->id);
			QDir(dir).removeRecursively();
			std::cout << "[PASS] Test 14: background ffprobe fills duration (" << duration << " s)" << std::endl;
		}
	}

	// Test 14b (PERF-03): registering a clip does not wait for ffprobe; metadata and the Smart Clip
	// marker arrive from the background probe. The fake ffprobe answers after about 2 seconds.
	{
		auto &mgr = ClipIndexManager::instance();
		const QString dir = QDir::tempPath() + "/playtape_perf03_" + QString::number(QDateTime::currentMSecsSinceEpoch());
		QDir().mkpath(dir);
		const auto write = [](const QString &path, const QByteArray &data) {
			QFile f(path);
			PT_CHECK(f.open(QIODevice::WriteOnly));
			f.write(data);
		};
		write(dir + "/probe.json", R"({"format":{"duration":"30.0","size":"1"},"streams":[
			{"codec_type":"video","width":1920,"height":1080,"codec_name":"h264","r_frame_rate":"60/1"}]})");
		write(dir + "/ffprobe.cmd", "@echo off\r\nping -n 3 127.0.0.1 >nul\r\ntype \"%~dp0probe.json\"\r\n");
		const QString clip = QDir::toNativeSeparators(dir + "/saved.mp4");
		write(clip, "x");

		mgr.set_ffprobe_path_for_test(QDir::toNativeSeparators(dir + "/ffprobe.cmd"));
		const auto t0 = std::chrono::steady_clock::now();
		const auto meta = mgr.register_smart_clip(clip.toStdString(), GameIdentity{}, SmartClipEvent{"Ace", "Ace"});
		const double register_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
		std::cout << "  register with a 2 s ffprobe: " << register_ms << " ms" << std::endl;
		PT_CHECK(register_ms < 50.0);
		PT_CHECK(meta.duration_seconds <= 0.0);

		double seen_duration = 0.0;
		mgr.when_probed(clip.toStdString(), [&](const ClipMetadata &probed) {
			seen_duration = probed.duration_seconds;
			ClipMetadata marked = probed;
			marked.highlight_marker_sec = probed.duration_seconds - 5.0;
			mgr.add_or_update_clip(marked);
		});
		PT_CHECK(seen_duration == 0.0); // still running
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
		while (seen_duration <= 0.0 && std::chrono::steady_clock::now() < deadline) {
			QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
		}
		PT_CHECK(seen_duration > 29.0 && seen_duration < 31.0);
		const auto stored = mgr.get_clip_by_id(meta.id);
		PT_CHECK(stored && stored->width == 1920 && stored->is_smart_clip);
		PT_CHECK(stored && stored->highlight_marker_sec > 24.0);

		mgr.set_ffprobe_path_for_test(QString());
		mgr.remove_from_index(meta.id);
		QDir(dir).removeRecursively();
		std::cout << "[PASS] Test 14b: saving a clip does not wait for ffprobe (PERF-03)" << std::endl;
	}

	// Test 15 (L-02b): full metadata survives a restart, legacy "Inne nagrania" migrates to an empty game,
	// per-game sub-folders are scanned, the index is written atomically.
	{
		auto &mgr = ClipIndexManager::instance();
		const QString old_dir = QFileInfo(QString::fromStdString(mgr.index_file_path())).absolutePath();
		const QString dir = QDir::tempPath() + "/playtape_l02b_" + QString::number(QDateTime::currentMSecsSinceEpoch());
		QDir().mkpath(dir + "/index");
		QDir().mkpath(dir + "/rec/Counter-Strike 2");
		auto touch = [](const QString &path) {
			QFile f(path);
			PT_CHECK(f.open(QIODevice::WriteOnly));
			f.write("x");
		};
		touch(dir + "/rec/Counter-Strike 2/Counter-Strike 2 2026-11-28 10-00-00.mp4");
		touch(dir + "/rec/Replay 2026-11-28 10-05-00.mp4");
		touch(dir + "/rec/smart.mp4");

		// A legacy index entry with the Polish category text.
		{
			QJsonObject legacy;
			legacy["id"] = "legacy1";
			legacy["file_path"] = dir + "/rec/old.mp4";
			legacy["game_id"] = "other";
			legacy["game_name"] = QString::fromUtf8("Inne nagrania");
			QJsonObject root;
			root["version"] = 1;
			root["clips"] = QJsonArray{legacy};
			QFile f(dir + "/index/clips_index.json");
			PT_CHECK(f.open(QIODevice::WriteOnly));
			f.write(QJsonDocument(root).toJson());
		}

		mgr.set_test_mode(true);
		mgr.shutdown();
		PT_CHECK(mgr.initialize((dir + "/index").toStdString()));
		auto legacy = mgr.get_clip_by_id("legacy1");
		PT_CHECK(legacy.has_value() && legacy->game_name.empty());

		mgr.scan_directory((dir + "/rec").toStdString());
		auto in_folder = mgr.get_clip_by_path(
			QFileInfo(dir + "/rec/Counter-Strike 2/Counter-Strike 2 2026-11-28 10-00-00.mp4").absoluteFilePath().toStdString());
		PT_CHECK(in_folder.has_value() && in_folder->game_name == "Counter-Strike 2");
		auto loose = mgr.get_clip_by_path(QFileInfo(dir + "/rec/Replay 2026-11-28 10-05-00.mp4").absoluteFilePath().toStdString());
		PT_CHECK(loose.has_value() && loose->game_name.empty());
		PT_CHECK(mgr.has_clips_without_game());

		ClipFilterOptions other;
		other.game_filter = ClipIndexManager::kOtherGamesFilter;
		const auto others = mgr.get_filtered_clips(other);
		for (const auto &c : others) {
			PT_CHECK(c.game_name.empty());
		}
		PT_CHECK(others.size() >= 2);

		GameIdentity cs;
		cs.game_name = "Counter-Strike 2";
		const auto smart = mgr.register_smart_clip(QFileInfo(dir + "/rec/smart.mp4").absoluteFilePath().toStdString(), cs,
							   SmartClipEvent{"MultiKill", "3 kills", "cs2_gsi", "rule1", 0, 12.5});
		PT_CHECK(mgr.save_index());
		PT_CHECK(!QFile::exists(dir + "/index/clips_index.json.tmp"));

		mgr.shutdown();
		PT_CHECK(mgr.initialize((dir + "/index").toStdString()));
		auto reloaded = mgr.get_clip_by_id(smart.id);
		PT_CHECK(reloaded.has_value());
		PT_CHECK(reloaded && reloaded->is_smart_clip && reloaded->smart_event_type == "MultiKill");
		PT_CHECK(reloaded && reloaded->highlight_marker_sec > 12.4 && reloaded->highlight_marker_sec < 12.6);
		PT_CHECK(reloaded && reloaded->game_name == "Counter-Strike 2");

		mgr.shutdown();
		mgr.initialize(old_dir.toStdString());
		mgr.set_test_mode(false);
		QDir(dir).removeRecursively();
		std::cout << "[PASS] Test 15: index persistence, legacy category migration, per-game folders (L-02b)" << std::endl;
	}

	// Test 16 (UX-07b): the size limit plans from the index and never touches files in test mode.
	{
		auto &mgr = ClipIndexManager::instance();
		mgr.set_test_mode(true);
		const uint64_t GB = 1024ULL * 1024ULL * 1024ULL;
		const auto baseline = mgr.plan_size_limit(0).total_bytes;
		std::vector<std::string> ids;
		for (int i = 0; i < 3; ++i) {
			ClipMetadata m;
			m.id = "ux07b_" + std::to_string(i);
			m.file_path = "C:/PlayTapeLimitTest/clip" + std::to_string(i) + ".mp4";
			m.file_size_bytes = 2 * GB;
			m.created_at = 1000 + i;
			m.is_favorite = (i == 0);
			PT_CHECK(mgr.add_or_update_clip(m));
			ids.push_back(m.id);
		}
		const auto plan = mgr.plan_size_limit(baseline + 3 * GB, "ux07b_2");
		PT_CHECK(plan.total_bytes == baseline + 6 * GB);
		// The favorite (oldest) and the protected newest stay; the middle one goes.
		PT_CHECK(std::find(plan.ids.begin(), plan.ids.end(), "ux07b_1") != plan.ids.end());
		PT_CHECK(std::find(plan.ids.begin(), plan.ids.end(), "ux07b_0") == plan.ids.end());
		PT_CHECK(std::find(plan.ids.begin(), plan.ids.end(), "ux07b_2") == plan.ids.end());
		PT_CHECK(mgr.enforce_size_limit(baseline + 3 * GB, "ux07b_2") == 0); // test mode: nothing moved
		PT_CHECK(mgr.get_clip_by_id("ux07b_1").has_value());
		PT_CHECK(!ClipIndexManager::recycle_bin_accepts("Z:/does/not/exist.mp4", 1));
		for (const auto &id : ids) mgr.remove_from_index(id);
		mgr.set_test_mode(false);
		std::cout << "[PASS] Test 16: library size limit plan (UX-07b)" << std::endl;
	}

	// Test 17: UI-02 tour sample data folder: guarded removal, ffmpeg samples, Polish names.
	{
		const QString root = QDir(QDir::tempPath())
					     .filePath(QString::fromLatin1(UiTourFixture::kFolderPrefix) + "test-" +
						       QString::number(QCoreApplication::applicationPid()));
		QDir(root).removeRecursively();
		PT_CHECK(!UiTourFixture::is_fixture_folder(root)); // missing
		PT_CHECK(QDir().mkpath(root));
		PT_CHECK(!UiTourFixture::is_fixture_folder(root)); // no marker
		PT_CHECK(!UiTourFixture::remove_folder(root));
		PT_CHECK(QDir(root).exists());
		PT_CHECK(!UiTourFixture::remove_folder(QDir::tempPath())); // never the temp folder itself

		PT_CHECK(UiTourFixture::active_root().isEmpty());
		PT_CHECK(UiTourFixture::activate(root));
		PT_CHECK(UiTourFixture::active_root() == QFileInfo(root).absoluteFilePath());
		PT_CHECK(UiTourFixture::is_fixture_folder(root));
		PT_CHECK(UiTourFixture::active_clips_folder() == UiTourFixture::clips_folder(UiTourFixture::active_root()));

		// A marked folder that is not a direct child of %TEMP% is refused.
		const QString nested = QDir(root).filePath(QString::fromLatin1(UiTourFixture::kFolderPrefix) + "nested");
		PT_CHECK(QDir().mkpath(nested));
		QFile nested_marker(QDir(nested).filePath(QString::fromLatin1(UiTourFixture::kMarkerFile)));
		PT_CHECK(nested_marker.open(QIODevice::WriteOnly));
		nested_marker.close();
		PT_CHECK(!UiTourFixture::is_fixture_folder(nested));

		logic::TourSampleClip sample;
		sample.game_name = "Gra \u0105\u0107\u0119\u0142\u0144\u00f3\u015b\u017a\u017c"; // PT_DEV_ONLY
		sample.game_exe = "gra.exe";
		sample.duration_sec = 1;
		PT_CHECK(UiTourFixture::create_sample_clips(root, QString(), {sample}, 1765400000, false) == 0);
		const QString ffmpeg = ClipExportService::find_ffmpeg_executable();
		if (!ffmpeg.isEmpty()) {
			PT_CHECK(UiTourFixture::create_sample_clips(root, ffmpeg, {sample}, 1765400000, false) == 1);
			const auto files = QDir(UiTourFixture::clips_folder(root)).entryInfoList({"*.mp4"}, QDir::Files);
			PT_CHECK(files.size() == 1);
			if (!files.isEmpty()) {
				PT_CHECK(files.first().fileName().startsWith(QString::fromStdString(sample.game_name)));
				PT_CHECK(files.first().size() > 0);
			}
		} else {
			std::cout << "  [SKIP] ffmpeg not found: no sample clip encoded" << std::endl;
		}

		UiTourFixture::deactivate_and_remove();
		PT_CHECK(UiTourFixture::active_root().isEmpty());
		PT_CHECK(!QDir(root).exists());
		std::cout << "[PASS] Test 17: UI tour sample data folder (UI-02)" << std::endl;
	}

	run_library_list_view_checks();

	std::cout << "All M3-C Clip Library tests PASSED successfully!\n" << std::endl;
}
