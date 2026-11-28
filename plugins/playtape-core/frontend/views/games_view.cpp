#include "frontend/views/games_view.hpp"

#include "core/audio_manager.hpp"
#include "core/config.hpp"
#include "core/encoder_manager.hpp"
#include "core/game_profile_manager.hpp"
#include "core/hotkey_manager.hpp"
#include "core/replay_controller.hpp"
#include "core/service_manager.hpp"
#include "frontend/encoder_label.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/replay_status_text.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/views/recent_clip_card.hpp"
#include "playtape/logic/encoder_selection.hpp"

#include <obs-frontend-api.h>
#include <util/config-file.h>

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace playtape::frontend {

GamesView::GamesView(QWidget *parent) : QWidget(parent)
{
	// Scoped: an unscoped sheet here cascades to every child and overrides the theme button classes.
	setObjectName("PlayTapeGamesView");
	setAttribute(Qt::WA_StyledBackground, true);
	setStyleSheet("QWidget#PlayTapeGamesView { background-color: #0D1017; }");
	auto *outer_layout = new QVBoxLayout(this);
	outer_layout->setContentsMargins(20, 16, 20, 16);

	auto *scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setStyleSheet("QScrollArea, QWidget#qt_scrollarea_viewport { background: transparent; border: none; }");

	auto *content = new QWidget();
	auto *layout = new QVBoxLayout(content);
	layout->setContentsMargins(0, 0, 8, 0);
	layout->setSpacing(16);

	// Active Game Card (Hidden when no game)
	m_game_active_card = new QFrame(content);
	m_game_active_card->setProperty("class", "PlayTapeCard");
	m_game_active_card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	auto *active_layout = new QVBoxLayout(m_game_active_card);
	active_layout->setSpacing(12);

	auto *active_badge = new QLabel("● " + tr_text("PlayTape.GameCard.Title", "Aktywna Gra"), m_game_active_card);
	active_badge->setStyleSheet("color: #22c55e; font-weight: 700; font-size: 12px;");
	active_layout->addWidget(active_badge);

	m_game_title_label = new QLabel(m_game_active_card); // set by set_session()
	m_game_title_label->setStyleSheet("font-size: 26px; font-weight: 800; color: #ffffff; letter-spacing: 0.5px;");
	m_game_title_label->setWordWrap(true);
	active_layout->addWidget(m_game_title_label);

	m_game_details_label = new QLabel(m_game_active_card); // set by set_session()
	m_game_details_label->setStyleSheet("color: #94a3b8; font-size: 13px;");
	m_game_details_label->setWordWrap(true);
	active_layout->addWidget(m_game_details_label);

	auto *meta_row = new QHBoxLayout();
	m_game_duration_label = new QLabel(tr_text("PlayTape.Games.SessionTimeInit", "Czas sesji: 00:00:00"), m_game_active_card);
	m_game_duration_label->setStyleSheet("color: #38D6A2; font-size: 13px; font-weight: 600;");
	m_game_duration_label->setWordWrap(true);
	meta_row->addWidget(m_game_duration_label);

	meta_row->addSpacing(24);

	m_game_profile_label = new QLabel(tr_text("PlayTape.Games.ProfileInit", "Przypisany profil: --"), m_game_active_card);
	m_game_profile_label->setStyleSheet("color: #8178FF; font-size: 13px; font-weight: 600;");
	m_game_profile_label->setWordWrap(true);
	meta_row->addWidget(m_game_profile_label);
	meta_row->addStretch(1);
	active_layout->addLayout(meta_row);

	// Real-time Capture Diagnostic Banner
	m_game_capture_banner = new QFrame(m_game_active_card);
	m_game_capture_banner->setObjectName("PlayTapeCaptureBanner"); // UX-16b: scoped style
	m_game_capture_banner->setStyleSheet(
		"#PlayTapeCaptureBanner { background-color: #141720; border: 1px solid #282f3e; border-radius: 6px; padding: 10px; }");
	auto *banner_layout = new QHBoxLayout(m_game_capture_banner);
	banner_layout->setContentsMargins(12, 8, 12, 8);
	m_game_capture_banner_text = new QLabel(
		tr_text("PlayTape.CaptureState.Preparing", "Nawiązywanie połączenia z grą..."), m_game_capture_banner);
	m_game_capture_banner_text->setStyleSheet("font-size: 13px; font-weight: 600; color: #facc15;");
	m_game_capture_banner_text->setWordWrap(true);
	banner_layout->addWidget(m_game_capture_banner_text);
	banner_layout->addStretch(1);
	active_layout->addWidget(m_game_capture_banner);

	// Capture Method & Aspect Ratio Controls Row
	auto *controls_row = new QHBoxLayout();
	controls_row->setSpacing(12);

	auto *method_label = new QLabel(tr_text("PlayTape.GameCard.CaptureMethod", "Metoda:"), m_game_active_card);
	method_label->setStyleSheet("color: #cbd5e1; font-size: 12px; font-weight: 600;");
	controls_row->addWidget(method_label);

	m_game_method_combo = new QComboBox(m_game_active_card);
	m_game_method_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	m_game_method_combo->setMinimumContentsLength(8);
	m_game_method_combo->addItem(tr_text("PlayTape.CaptureMethod.GameCapture", "Game Capture (Hook)"));
	m_game_method_combo->addItem(
		tr_text("PlayTape.CaptureMethod.WindowCapture", "Window Capture (WGC / Antycheat)"));
	m_game_method_combo->addItem(tr_text("PlayTape.CaptureMethod.DisplayCapture", "Display Capture (Ekran)"));
	connect(m_game_method_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&GamesView::on_method_changed);
	controls_row->addWidget(m_game_method_combo, 1);

	controls_row->addSpacing(8);

	auto *aspect_label = new QLabel(tr_text("PlayTape.GameCard.AspectRatio", "Proporcje:"), m_game_active_card);
	aspect_label->setStyleSheet("color: #cbd5e1; font-size: 12px; font-weight: 600;");
	controls_row->addWidget(aspect_label);

	m_game_aspect_combo = new QComboBox(m_game_active_card);
	m_game_aspect_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	m_game_aspect_combo->setMinimumContentsLength(8);
	m_game_aspect_combo->addItem(tr_text("PlayTape.AspectRatio.Fit", "Dopasuj proporcje (Paski)"));
	m_game_aspect_combo->addItem(tr_text("PlayTape.AspectRatio.Fill", "Wypełnij (Kadrowanie)"));
	m_game_aspect_combo->addItem(tr_text("PlayTape.AspectRatio.Stretch", "Rozciągnij (Stretched 4:3)"));
	m_game_aspect_combo->addItem(tr_text("PlayTape.AspectRatio.Manual", "Ręczny (Custom / Studio)"));
	connect(m_game_aspect_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&GamesView::on_aspect_changed);
	controls_row->addWidget(m_game_aspect_combo, 1);

	controls_row->addSpacing(8);

	m_game_pin_btn = new QPushButton(tr_text("PlayTape.Profile.Pin", "Przypnij profil"), m_game_active_card);
	m_game_pin_btn->setIcon(IconHelper::pin_icon(false, 14, QColor("#cbd5e1")));
	m_game_pin_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_game_pin_btn->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
	m_game_pin_btn->setToolTip(
		tr_text("PlayTape.Profile.PinTooltip", "Zapobiegaj automatycznemu przełączaniu profilu"));
	connect(m_game_pin_btn, &QPushButton::clicked, this, &GamesView::on_pin_clicked);
	controls_row->addWidget(m_game_pin_btn);

	active_layout->addLayout(controls_row);

	auto *btn_row = new QHBoxLayout();
	btn_row->setSpacing(12);

	m_save_clip_card_btn = new QPushButton(
		tr_text("PlayTape.GameCard.SaveClip", "Zapisz klip teraz (F8)"), m_game_active_card);
	m_save_clip_card_btn->setIcon(IconHelper::scissors_icon(14, QColor("#FFFFFF")));
	m_save_clip_card_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_save_clip_card_btn, &QPushButton::clicked, this, &GamesView::save_replay_requested);
	btn_row->addWidget(m_save_clip_card_btn);

	m_game_toggle_replay_btn = new QPushButton(tr_text("PlayTape.Games.StartReplay", "▶ Uruchom Replay"), m_game_active_card);
	m_game_toggle_replay_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_game_toggle_replay_btn, &QPushButton::clicked, this, &GamesView::toggle_replay_requested);
	btn_row->addWidget(m_game_toggle_replay_btn);

	m_studio_btn = new QPushButton(
		tr_text("PlayTape.Profile.EditInStudio", "Edytuj kompozycję w Studio"), m_game_active_card);
	m_studio_btn->setIcon(IconHelper::studio_icon(14, QColor("#cbd5e1")));
	m_studio_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_studio_btn, &QPushButton::clicked, this, &GamesView::open_studio_requested);
	btn_row->addWidget(m_studio_btn);

	btn_row->addStretch(1);
	active_layout->addLayout(btn_row);

	layout->addWidget(m_game_active_card);

	// Hero Empty State Card (Visible when waiting for game)
	m_game_empty_card = new QFrame(content);
	m_game_empty_card->setProperty("class", "PlayTapeCard");
	auto *empty_layout = new QVBoxLayout(m_game_empty_card);
	empty_layout->setContentsMargins(32, 28, 32, 28);
	empty_layout->setSpacing(14);
	// No layout-wide alignment: aligned items lose height-for-width, which clipped the wrapped subtitle.
	empty_layout->addStretch(1);

	auto *badge_row = new QHBoxLayout();
	badge_row->setAlignment(Qt::AlignCenter);
	m_hero_badge = new QLabel(m_game_empty_card);
	auto *hero_badge = m_hero_badge;
	hero_badge->setStyleSheet(
		"background-color: rgba(129, 120, 255, 0.15); border: 1px solid #8178FF; border-radius: 12px; color: #A5B4FC; font-size: 11px; font-weight: 700; padding: 4px 14px;");
	badge_row->addWidget(hero_badge);
	empty_layout->addLayout(badge_row);

	auto *empty_title =
		new QLabel(tr_text("PlayTape.EmptyState.Title", "Oczekiwanie na uruchomienie gry"), m_game_empty_card);
	empty_title->setStyleSheet("font-size: 22px; font-weight: 800; color: #ffffff; letter-spacing: 0.5px;");
	empty_title->setAlignment(Qt::AlignCenter);
	empty_layout->addWidget(empty_title);

	m_game_empty_subtitle = new QLabel(
		tr_text("PlayTape.EmptyState.Subtitle",
			"PlayTape automatycznie wykryje rozgrywkę i rozpocznie buforowanie powtórek w tle.\n"
			"W dowolnym momencie naciśnij skrót klawiszowy, aby zapisać powtórkę z bufora."),
		m_game_empty_card);
	m_game_empty_subtitle->setStyleSheet("color: #94a3b8; font-size: 13px;");
	m_game_empty_subtitle->setWordWrap(true);
	m_game_empty_subtitle->setAlignment(Qt::AlignCenter);
	empty_layout->addWidget(m_game_empty_subtitle);

	auto *empty_btn_row = new QHBoxLayout();
	empty_btn_row->setAlignment(Qt::AlignCenter);
	empty_btn_row->setSpacing(12);

	auto *start_manual_btn =
		new QPushButton(tr_text("PlayTape.EmptyState.StartManual", "Uruchom bufor ręcznie"), m_game_empty_card);
	start_manual_btn->setIcon(IconHelper::play_icon(12, QColor("#FFFFFF")));
	start_manual_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(start_manual_btn, &QPushButton::clicked, this, &GamesView::toggle_replay_requested);
	empty_btn_row->addWidget(start_manual_btn);

	m_empty_studio_btn =
		new QPushButton(tr_text("PlayTape.EmptyState.OpenStudio", "Konfiguruj scenę w Studio"), m_game_empty_card);
	m_empty_studio_btn->setIcon(IconHelper::studio_icon(14, QColor("#B0BACC")));
	m_empty_studio_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_empty_studio_btn, &QPushButton::clicked, this, &GamesView::open_studio_requested);
	empty_btn_row->addWidget(m_empty_studio_btn);

	auto *open_clips_btn =
		new QPushButton(tr_text("PlayTape.EmptyState.OpenClips", "Biblioteka klipów"), m_game_empty_card);
	open_clips_btn->setIcon(IconHelper::film_icon(14, QColor("#B0BACC")));
	open_clips_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(open_clips_btn, &QPushButton::clicked, this, &GamesView::open_clips_requested);
	empty_btn_row->addWidget(open_clips_btn);

	empty_layout->addLayout(empty_btn_row);

	// D-01a: "is this a game?" for an unknown app in the foreground.
	m_candidate_row = new QFrame(m_game_empty_card);
	m_candidate_row->setObjectName("PlayTapeCandidateRow");
	m_candidate_row->setStyleSheet(
		"#PlayTapeCandidateRow { background-color: rgba(139, 123, 255, 0.10); border: 1px solid #8B7BFF; border-radius: 10px; }");
	auto *cand_layout = new QHBoxLayout(m_candidate_row);
	cand_layout->setContentsMargins(14, 10, 14, 10);
	cand_layout->setSpacing(10);
	m_candidate_label = new QLabel(m_candidate_row);
	m_candidate_label->setStyleSheet("color: #E2E8F0; font-size: 13px;");
	m_candidate_label->setWordWrap(true);
	cand_layout->addWidget(m_candidate_label, 1);
	auto *mark_btn = new QPushButton(tr_text("PlayTape.Discovery.MarkGame", "To gra — nagrywaj"), m_candidate_row);
	mark_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(mark_btn, &QPushButton::clicked, this, &GamesView::mark_game_requested);
	cand_layout->addWidget(mark_btn);
	auto *ignore_btn = new QPushButton(tr_text("PlayTape.Discovery.Ignore", "Nigdy nie nagrywaj"), m_candidate_row);
	ignore_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(ignore_btn, &QPushButton::clicked, this, &GamesView::ignore_game_requested);
	cand_layout->addWidget(ignore_btn);
	m_candidate_row->setVisible(false);
	empty_layout->addWidget(m_candidate_row);

	empty_layout->addStretch(1);
	layout->addWidget(m_game_empty_card);

	// Dashboard 2-Column Row (Balanced 50% / 50% Grid)
	auto *dash_row = new QHBoxLayout();
	dash_row->setSpacing(16);

	// Column 1: Hardware & Recording Status Card
	auto *dash_replay_card = new QFrame(content);
	dash_replay_card->setProperty("class", "PlayTapeCard");
	dash_replay_card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	dash_replay_card->setMinimumWidth(0);
	auto *dash_replay_layout = new QVBoxLayout(dash_replay_card);
	dash_replay_layout->setContentsMargins(18, 16, 18, 16);
	dash_replay_layout->setSpacing(12);

	auto *hw_header_row = new QHBoxLayout();
	auto *hw_icon = new QLabel(dash_replay_card);
	hw_icon->setPixmap(IconHelper::settings_icon(16, QColor("#8B7BFF")).pixmap(16, 16));
	hw_header_row->addWidget(hw_icon);

	auto *dash_replay_hdr = new QLabel(tr_text("PlayTape.Games.RecordingHeader", "Stan Nagrywania & Sprzęt"), dash_replay_card);
	dash_replay_hdr->setStyleSheet("font-weight: 800; color: #F5F6FC; font-size: 14px;");
	hw_header_row->addWidget(dash_replay_hdr);
	hw_header_row->addStretch(1);

	const QString gpu_short = QString::fromStdString(
		logic::short_gpu_name(EncoderManager::instance().get_primary_gpu_name()));
	auto *hw_badge = new QLabel(gpu_short, dash_replay_card);
	hw_badge->setVisible(!gpu_short.isEmpty());
	hw_badge->setStyleSheet(
		"background-color: rgba(139, 123, 255, 0.15); border: 1px solid #8B7BFF; border-radius: 6px; color: #8B7BFF; font-size: 10px; font-weight: 700; padding: 2px 8px;");
	hw_header_row->addWidget(hw_badge);
	dash_replay_layout->addLayout(hw_header_row);

	// Status Items inside elevated box
	auto *hw_box = new QFrame(dash_replay_card);
	hw_box->setStyleSheet(
		"background-color: #1D2431; border: 1px solid #303847; border-radius: 10px; padding: 10px;");
	auto *hw_box_layout = new QVBoxLayout(hw_box);
	hw_box_layout->setContentsMargins(8, 8, 8, 8);
	hw_box_layout->setSpacing(8);

	m_game_replay_status_lbl = new QLabel(hw_box); // text comes from replay_status_line() (UX-09)
	m_game_replay_status_lbl->setStyleSheet("color: #35D5A1; font-size: 12px; font-weight: 700;");
	m_game_replay_status_lbl->setWordWrap(true);
	hw_box_layout->addWidget(m_game_replay_status_lbl);

	m_game_encoder_lbl = new QLabel(QString(tr_text("PlayTape.Games.EncoderLine", "Enkoder wideo: %1")).arg(recording_encoder_label()), hw_box);
	m_game_encoder_lbl->setStyleSheet("color: #B9C2D1; font-size: 12px;");
	m_game_encoder_lbl->setWordWrap(true);
	hw_box_layout->addWidget(m_game_encoder_lbl);

	m_game_audio_status_lbl = new QLabel(tr_text("PlayTape.Games.AudioInit", "Dźwięk: Gra (WASAPI) • Mikrofon: Wyciszony (Prywatność)"), hw_box);
	m_game_audio_status_lbl->setStyleSheet("color: #8995A9; font-size: 11px;");
	m_game_audio_status_lbl->setWordWrap(true);
	hw_box_layout->addWidget(m_game_audio_status_lbl);

	m_game_hotkey_lbl = new QLabel(hw_box);
	m_game_hotkey_lbl->setStyleSheet("color: #8B7BFF; font-weight: 700; font-size: 12px;");
	m_game_hotkey_lbl->setWordWrap(true);
	hw_box_layout->addWidget(m_game_hotkey_lbl);

	m_game_smart_status_lbl = new QLabel(tr_text("PlayTape.Games.SmartInit", "⚡ Smart Clips: Wyłączone (Opt-in)"), hw_box);
	m_game_smart_status_lbl->setStyleSheet("color: #8995A9; font-size: 11px; font-weight: 600;");
	m_game_smart_status_lbl->setWordWrap(true);
	hw_box_layout->addWidget(m_game_smart_status_lbl);

	dash_replay_layout->addWidget(hw_box);

	auto *hw_btn_row = new QHBoxLayout();
	hw_btn_row->setSpacing(8);

	auto *goto_rec_btn = new QPushButton(tr_text("PlayTape.Games.RecordingSettings", "⚙ Ustawienia nagrywania"), dash_replay_card);
	goto_rec_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(goto_rec_btn, &QPushButton::clicked, this, &GamesView::open_settings_requested);
	hw_btn_row->addWidget(goto_rec_btn);

	auto *open_mixer_btn = new QPushButton(tr_text("PlayTape.GameCard.AudioSettings", "Ustawienia dźwięku"), dash_replay_card);
	open_mixer_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(open_mixer_btn, &QPushButton::clicked, this, &GamesView::open_audio_settings_requested);
	hw_btn_row->addWidget(open_mixer_btn);

	hw_btn_row->addStretch(1);
	dash_replay_layout->addLayout(hw_btn_row);
	dash_row->addWidget(dash_replay_card, 1);

	// Column 2: Recent Saved Clip (A-01c1 widget)
	m_recent_clip_widget = new RecentClipCard(content);
	connect(m_recent_clip_widget, &RecentClipCard::play_requested, this, &GamesView::recent_play_requested);
	connect(m_recent_clip_widget, &RecentClipCard::edit_requested, this, &GamesView::recent_edit_requested);
	dash_row->addWidget(m_recent_clip_widget, 1);
	layout->addLayout(dash_row);

	// Bottom Shelf Row (3 Modern Feature / Tip Cards)
	auto *shelf_row = new QFrame(content);
	shelf_row->setObjectName("PlayTapeShelfRow");
	shelf_row->setStyleSheet("QFrame#PlayTapeShelfRow { background: transparent; border: none; }");
	auto *shelf_layout = new QHBoxLayout(shelf_row);
	shelf_layout->setContentsMargins(0, 0, 0, 0);
	shelf_layout->setSpacing(14);

	auto make_tip_card = [](QWidget *parent, const QString &icon_text, const QString &title, const QString &desc) {
		auto *card = new QFrame(parent);
		card->setProperty("class", "PlayTapeCard");
		card->setObjectName("PlayTapeTipCard"); // UX-16b: scoped, so labels inside get no border/padding
		card->setStyleSheet(
			"#PlayTapeTipCard { background-color: #161B26; border: 1px solid #303847; border-radius: 12px; padding: 12px 14px; }");
		auto *cl = new QVBoxLayout(card);
		cl->setContentsMargins(4, 4, 4, 4);
		cl->setSpacing(4);

		auto *hrow = new QHBoxLayout();
		auto *ico = new QLabel(icon_text, card);
		ico->setStyleSheet("font-size: 14px;");
		hrow->addWidget(ico);
		auto *tl = new QLabel(title, card);
		tl->setStyleSheet("font-size: 12px; font-weight: 700; color: #F5F6FC;");
		hrow->addWidget(tl);
		hrow->addStretch(1);
		cl->addLayout(hrow);

		auto *dl = new QLabel(desc, card);
		dl->setStyleSheet("font-size: 11px; color: #8995A9; line-height: 1.3;");
		dl->setWordWrap(true);
		cl->addWidget(dl);
		return card;
	};

	shelf_layout->addWidget(make_tip_card(shelf_row, "⚡", tr_text("PlayTape.Games.TipSaveTitle", "Zapis Powtórki"),
					      tr_text("PlayTape.Games.TipSaveText", "Naciśnij skrót klawiszowy podczas gry, aby natychmiast zapisać bufor powtórki do pliku MP4.")),
				1);
	shelf_layout->addWidget(make_tip_card(shelf_row, "🚀", tr_text("PlayTape.Games.TipHwTitle", "Akceleracja Sprzętowa"),
					      tr_text("PlayTape.Games.TipHwText", "Sprzętowe kodowanie wideo minimalizuje obciążenie procesora podczas intensywnej rozgrywki.")),
				1);
	shelf_layout->addWidget(make_tip_card(shelf_row, "🔒", tr_text("PlayTape.Games.TipPrivacyTitle", "Prywatność i Audio"),
					      tr_text("PlayTape.Games.TipPrivacyText", "Domyślnie nagrywany jest dźwięk gry. Wyciszenie mikrofonu i wielościeżkowe audio można skonfigurować w Ustawieniach.")),
				1);

	layout->addWidget(shelf_row);
	layout->addStretch(1);
	scroll->setWidget(content);
	outer_layout->addWidget(scroll);
}

void GamesView::update_mic_status()
{
	if (!m_game_mic_status_lbl) {
		return;
	}
	bool mic_enabled = core::AudioManager::instance().is_mic_enabled();
	bool mic_muted = core::AudioManager::instance().is_mic_muted();
	if (!mic_enabled) {
		m_game_mic_status_lbl->setText(tr_text("PlayTape.Games.MicNoDevice", "Mikrofon: Wyłączony (brak urządzenia)"));
		m_game_mic_status_lbl->setStyleSheet("color: #64748b; font-size: 12px;");
	} else if (mic_muted) {
		m_game_mic_status_lbl->setText(tr_text("PlayTape.Games.MicMuted", "Mikrofon: Wyciszony (Prywatność)"));
		m_game_mic_status_lbl->setStyleSheet("color: #facc15; font-size: 12px;");
	} else {
		m_game_mic_status_lbl->setText(tr_text("PlayTape.Games.MicActive", "Mikrofon: Aktywny (Nagrywanie w toku)"));
		m_game_mic_status_lbl->setStyleSheet("color: #4ade80; font-size: 12px; font-weight: 600;");
	}
}

void GamesView::set_session(const GameSessionInfo &session, const core::GameProfile &active_profile)
{
	if (session.has_active_game()) {
		QString title = QString::fromStdString(
			session.identity.game_name.empty() ? session.identity.exe_name : session.identity.game_name);
		QString details = QString(tr_text("PlayTape.Games.ProcessDetected", "Wykryto proces %1 • Gotowy do zapisu powtórek"))
					  .arg(QString::fromStdString(session.identity.exe_name));
		QString duration = QString::fromStdString(session.duration_formatted());

		m_game_title_label->setText(title);
		m_game_details_label->setText(details);
		m_game_duration_label->setText(tr_text("PlayTape.GameCard.Duration", "Czas sesji:") + "  " + duration);
		m_game_profile_label->setText(
			tr_text("PlayTape.Profile.AssignedTo", "Przypisany profil: %1")
				.arg(QString::fromStdString(active_profile.game_name)));

		m_game_audio_status_lbl->setText(
			QString(tr_text("PlayTape.Games.GameAudioProcess", "Dźwięk gry: Przechwytywanie z procesu (%1)")).arg(QString::fromStdString(session.identity.exe_name)));
		m_game_audio_status_lbl->setStyleSheet("color: #4ade80; font-size: 12px; font-weight: 600;");

		m_game_active_card->setVisible(true);
		m_game_empty_card->setVisible(false);
	} else {
		m_game_audio_status_lbl->setText(tr_text("PlayTape.Games.GameAudioWaiting", "Dźwięk gry: Oczekiwanie na uruchomienie gry..."));
		m_game_audio_status_lbl->setStyleSheet("color: #94a3b8; font-size: 12px;");
		m_game_active_card->setVisible(false);
		m_game_empty_card->setVisible(true);
	}

	update_mic_status();

	uint32_t dur = Config::instance().data().replay_buffer_seconds;
	bool is_buffering = (ServiceManager::instance().replay_controller().state() == ReplayState::Buffering) ||
			    obs_frontend_replay_buffer_active();
	set_replay_state(is_buffering ? ReplayState::Buffering : ServiceManager::instance().replay_controller().state(),
			 dur);
	set_hotkey(dur, hotkey_text(core::PlayTapeHotkeyId::SaveReplay));
	const QString enc_name = recording_encoder_label();
	uint32_t out_w = 1920;
	uint32_t out_h = 1080;
	uint32_t out_fps = 60;
	config_t *pcfg = obs_frontend_get_profile_config();
	if (pcfg) {
		uint32_t cw = static_cast<uint32_t>(config_get_uint(pcfg, "Video", "OutputCX"));
		uint32_t ch = static_cast<uint32_t>(config_get_uint(pcfg, "Video", "OutputCY"));
		uint32_t cf = static_cast<uint32_t>(config_get_uint(pcfg, "Video", "FPSCommon"));
		if (cw > 0) out_w = cw;
		if (ch > 0) out_h = ch;
		if (cf > 0) out_fps = cf;
	}
	auto cap_status = ServiceManager::instance().capture_manager().status();
	QString scale_info = "";
	if (cap_status.width > 0 && cap_status.height > 0 &&
	    (cap_status.width != out_w || cap_status.height != out_h)) {
		float scale_factor = static_cast<float>(out_w) / static_cast<float>(cap_status.width);
		scale_info = QString(tr_text("PlayTape.Games.Scaling", " (Skalowanie ze źródła %1x%2: %3x)"))
				     .arg(cap_status.width)
				     .arg(cap_status.height)
				     .arg(QString::number(scale_factor, 'f', 2));
	}
	m_game_encoder_lbl->setText(QString(tr_text("PlayTape.Games.EncoderLineFull", "Enkoder wideo: %1 • %2x%3 @ %4 FPS%5"))
					    .arg(enc_name)
					    .arg(out_w)
					    .arg(out_h)
					    .arg(out_fps)
					    .arg(scale_info));
}

void GamesView::set_hotkey(uint32_t duration_sec, const QString &hotkey)
{
	if (m_game_hotkey_lbl) {
		m_game_hotkey_lbl->setText(save_hotkey_line(duration_sec));
	}
	if (m_game_empty_subtitle) {
		QString text = tr_text("PlayTape.EmptyState.SubtitleAuto",
				       "PlayTape sam wykryje grę i zacznie nagrywać powtórki w tle.");
		if (!hotkey.isEmpty()) {
			text += "\n" + tr_text("PlayTape.EmptyState.SubtitleHotkey",
					      "Naciśnij %1, aby zapisać ostatnie %2 s.")
						.arg(hotkey)
						.arg(duration_sec);
		}
		m_game_empty_subtitle->setText(text);
	}
	if (m_save_clip_card_btn) {
		m_save_clip_card_btn->setText(
			hotkey.isEmpty() ? tr_text("PlayTape.GameCard.SaveClipNoKey", "Zapisz klip teraz")
					 : tr_text("PlayTape.GameCard.SaveClipKey", "Zapisz klip teraz (%1)").arg(hotkey));
	}
}

void GamesView::set_capture_status(const core::CaptureStatus &cap_status, const core::GameProfile &active_profile)
{
	if (m_game_capture_banner_text) {
		QString banner_msg = QString::fromStdString(cap_status.diagnostic_message);
		if (banner_msg.isEmpty()) {
			banner_msg = cap_status.diagnostic_message.empty() ? "Oczekiwanie na obraz z gry" : banner_msg;
		}
		m_game_capture_banner_text->setText(banner_msg);
		m_game_capture_banner_text->setStyleSheet(
			(cap_status.state == core::CaptureState::Capturing)
				? "font-size: 13px; font-weight: 600; color: #35D5A1;"
				: (cap_status.state == core::CaptureState::CaptureFailed)
					? "font-size: 13px; font-weight: 600; color: #f87171;"
					: "font-size: 13px; font-weight: 600; color: #facc15;");
	}
	if (m_game_capture_banner) {
		m_game_capture_banner->setStyleSheet(
			(cap_status.state == core::CaptureState::Capturing)
				? "#PlayTapeCaptureBanner { background-color: #142219; border: 1px solid #22c55e; border-radius: 6px; padding: 10px; }"
				: (cap_status.state == core::CaptureState::CaptureFailed)
					? "#PlayTapeCaptureBanner { background-color: #241416; border: 1px solid #ef4444; border-radius: 6px; padding: 10px; }"
					: "#PlayTapeCaptureBanner { background-color: #141720; border: 1px solid #282f3e; border-radius: 6px; padding: 10px; }");
	}

	m_updating_combos = true;
	m_game_method_combo->setCurrentIndex(static_cast<int>(active_profile.capture_method));
	m_game_aspect_combo->setCurrentIndex(static_cast<int>(active_profile.aspect_ratio_mode));
	m_updating_combos = false;

	bool pinned = active_profile.is_pinned;
	QString pin_text = pinned ? tr_text("PlayTape.Profile.Pinned", "Przypięty")
				  : tr_text("PlayTape.Profile.Pin", "Przypnij profil");
	QString pin_style = pinned
		? "background-color: rgba(234, 179, 8, 0.2); border: 1px solid #eab308; color: #facc15; font-weight: 700;"
		: "background-color: #1a1e28; border: 1px solid #282f3e; color: #94a3b8;";
	m_game_pin_btn->setText(pin_text);
	m_game_pin_btn->setIcon(
		IconHelper::pin_icon(pinned, 13, pinned ? QColor("#facc15") : QColor("#94a3b8")));
	m_game_pin_btn->setStyleSheet(pin_style);
}

void GamesView::set_replay_state(ReplayState state, uint32_t duration_sec)
{
	const auto kind = current_replay_status_kind(state);
	m_game_replay_status_lbl->setText(replay_status_line(kind, duration_sec));
	if (m_hero_badge) {
		const bool auto_on = ServiceManager::instance().replay_controller().is_auto_replay_enabled();
		m_hero_badge->setText("●  " + (auto_on ? tr_text("PlayTape.ReplayStatus.AutoOn", "Auto-replay włączony")
						     : tr_text("PlayTape.ReplayStatus.AutoOff", "Auto-replay wyłączony")));
	}
	switch (state) {
	case ReplayState::Buffering:
		m_save_clip_card_btn->setEnabled(true);
		m_game_toggle_replay_btn->setEnabled(true);
		m_game_toggle_replay_btn->setText(tr_text("PlayTape.Games.StopReplay", "Zatrzymaj Replay"));
		m_game_toggle_replay_btn->setIcon(IconHelper::stop_icon(12, QColor("#fca5a5")));
		m_game_toggle_replay_btn->setStyleSheet(
			"background-color: #3b181c; border: 1px solid #7f1d1d; color: #fca5a5; font-weight: 600; padding: 6px 14px; font-size: 12px;");
		m_game_replay_status_lbl->setStyleSheet("color: #4ade80; font-size: 12px; font-weight: 600;");
		break;
	case ReplayState::Saving:
		m_save_clip_card_btn->setEnabled(false);
		m_game_toggle_replay_btn->setEnabled(false);
		m_game_replay_status_lbl->setStyleSheet("color: #facc15; font-size: 12px; font-weight: 600;");
		break;
	default:
		m_save_clip_card_btn->setEnabled(false);
		m_game_toggle_replay_btn->setEnabled(true);
		m_game_toggle_replay_btn->setText(tr_text("PlayTape.Games.StartReplay", "Uruchom Replay"));
		m_game_toggle_replay_btn->setIcon(IconHelper::play_icon(12, QColor("#cbd5e1")));
		m_game_toggle_replay_btn->setStyleSheet("");
		m_game_replay_status_lbl->setStyleSheet("color: #94a3b8; font-size: 12px;");
		break;
	}
}

void GamesView::set_aspect_index(int index)
{
	m_updating_combos = true;
	m_game_aspect_combo->setCurrentIndex(index);
	m_updating_combos = false;
}

void GamesView::set_smart_status(const QString &text, const QString &style)
{
	if (m_game_smart_status_lbl) {
		m_game_smart_status_lbl->setText(text);
		m_game_smart_status_lbl->setStyleSheet(style);
	}
}

void GamesView::set_candidate(const QString &title, const QString &exe)
{
	if (!m_candidate_row) {
		return;
	}
	if (exe.isEmpty()) {
		m_candidate_row->setVisible(false);
		return;
	}
	m_candidate_label->setText(tr_text("PlayTape.Discovery.Question", "<b>%1</b> (%2) działał na pełnym ekranie. Czy to gra?")
					   .arg(title.toHtmlEscaped(), exe.toHtmlEscaped()));
	m_candidate_row->setVisible(true);
}

void GamesView::set_studio_available(bool available)
{
	if (m_studio_btn) {
		m_studio_btn->setVisible(available);
	}
	if (m_empty_studio_btn) {
		m_empty_studio_btn->setVisible(available);
	}
}

void GamesView::refresh_recent_clip()
{
	if (m_recent_clip_widget) {
		m_recent_clip_widget->refresh();
	}
}

void GamesView::apply_snapshot(bool active_game, const QString &game_title, const QString &game_exe, uint32_t pid,
			       const QString &duration_str, const QString &profile_name,
			       core::CaptureState capture_state, const QString &capture_details,
			       ReplayState replay_state)
{
	if (active_game) {
		m_game_active_card->setVisible(true);
		m_game_empty_card->setVisible(false);
		m_game_title_label->setText(game_title);
		m_game_details_label->setText(
			tr_text("PlayTape.Games.ProcessLine", "Proces: %1 (PID %2)").arg(game_exe).arg(pid));
		m_game_details_label->setToolTip(tr_text("PlayTape.Games.ExeTooltip", "Plik wykonywalny: %1 (PID: %2)").arg(game_exe).arg(pid));
		m_game_duration_label->setText(tr_text("PlayTape.Games.SessionTime", "Czas sesji: ") + duration_str);
		m_game_profile_label->setText(tr_text("PlayTape.Games.Profile", "Przypisany profil: ") + profile_name);
		m_game_audio_status_lbl->setText(
			QString(tr_text("PlayTape.Games.GameAudioProcess", "Dźwięk gry: Przechwytywanie z procesu (%1)")).arg(game_exe));
		m_game_audio_status_lbl->setStyleSheet("color: #4ade80; font-size: 12px; font-weight: 600;");
	} else {
		m_game_active_card->setVisible(false);
		m_game_empty_card->setVisible(true);
		m_game_audio_status_lbl->setText(tr_text("PlayTape.Games.GameAudioWaiting", "Dźwięk gry: Oczekiwanie na uruchomienie gry..."));
		m_game_audio_status_lbl->setStyleSheet("color: #94a3b8; font-size: 12px;");
	}

	QString banner_text = capture_details.isEmpty() ? "Oczekiwanie na obraz z gry" : capture_details;
	m_game_capture_banner_text->setText(banner_text);
	m_game_capture_banner_text->setStyleSheet(
		(capture_state == core::CaptureState::Capturing)
			? "font-size: 13px; font-weight: 600; color: #35D5A1;"
			: (capture_state == core::CaptureState::CaptureFailed)
				? "font-size: 13px; font-weight: 600; color: #f87171;"
				: "font-size: 13px; font-weight: 600; color: #facc15;");
	m_game_capture_banner->setStyleSheet(
		(capture_state == core::CaptureState::Capturing)
			? "#PlayTapeCaptureBanner { background-color: #142219; border: 1px solid #22c55e; border-radius: 6px; padding: 10px; }"
			: (capture_state == core::CaptureState::CaptureFailed)
				? "#PlayTapeCaptureBanner { background-color: #241416; border: 1px solid #ef4444; border-radius: 6px; padding: 10px; }"
				: "#PlayTapeCaptureBanner { background-color: #141720; border: 1px solid #282f3e; border-radius: 6px; padding: 10px; }");

	m_updating_combos = true;
	if (capture_details.contains("Window") || capture_details.contains("WGC")) {
		m_game_method_combo->setCurrentIndex(1);
	} else if (capture_details.contains("Display") || capture_details.contains("Ekran")) {
		m_game_method_combo->setCurrentIndex(2);
	} else {
		m_game_method_combo->setCurrentIndex(0);
	}
	m_updating_combos = false;

	set_replay_state(replay_state, Config::instance().data().replay_buffer_seconds);
}

void GamesView::on_method_changed(int index)
{
	if (m_updating_combos || index < 0) {
		return;
	}
	ServiceManager::instance().capture_manager().set_preferred_method(static_cast<core::CaptureMethod>(index));
}

void GamesView::on_aspect_changed(int index)
{
	if (m_updating_combos || index < 0) {
		return;
	}
	ServiceManager::instance().capture_manager().set_aspect_ratio_mode(static_cast<core::AspectRatioMode>(index));
}

void GamesView::on_pin_clicked()
{
	auto &pm = ServiceManager::instance().profile_manager();
	auto active = pm.active_profile();
	if (active.profile_id.empty()) {
		return;
	}
	pm.set_profile_pinned(active.profile_id, !active.is_pinned);
}

} // namespace playtape::frontend
