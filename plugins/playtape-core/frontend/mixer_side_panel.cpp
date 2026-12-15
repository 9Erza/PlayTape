#include "mixer_side_panel.hpp"

#include "keycaps.hpp"
#include "pt_style.hpp"
#include "replay_status_text.hpp"
#include "toggle_switch.hpp"
#include "tr_text.hpp"
#include "../core/audio_manager.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

using core::AudioManager;
using core::AudioTrackMode;
using core::MicHotkeyMode;

QLabel *make_label(const QString &text, const char *css_class, QWidget *parent)
{
	auto *label = new QLabel(text, parent);
	label->setWordWrap(true);
	set_pt_class(label, css_class);
	return label;
}

QFrame *make_divider(QWidget *parent)
{
	auto *line = new QFrame(parent);
	line->setFixedHeight(1);
	set_pt_class(line, "ptDivider");
	return line;
}

} // namespace

MixerSidePanel::MixerSidePanel(QWidget *parent) : QFrame(parent)
{
	set_pt_class(this, "ptMixerChannel");
	auto *column = new QVBoxLayout(this);
	column->setContentsMargins(16, 14, 16, 14);
	column->setSpacing(10);
	build_tracks(column);
	column->addWidget(make_divider(this));
	build_clean_voice(column);
	column->addWidget(make_divider(this));
	build_hotkey(column);
	column->addStretch(1);
	column->addWidget(make_label(
		tr_text("PlayTape.Mixer.SystemWarning",
			"Dźwięk systemowy zawiera też dźwięk gry. Włącz oba tylko, gdy chcesz słyszeć np. Discorda w klipie."),
		"ptMixerWarning", this));
	refresh();
}

void MixerSidePanel::build_tracks(QVBoxLayout *column)
{
	column->addWidget(make_label(tr_text("PlayTape.Mixer.Tracks", "Ścieżki w nagraniu"), "ptMixerName", this));
	m_stereo = new QRadioButton(
		tr_text("PlayTape.Mixer.Stereo", "Stereo (jeden miks)\nNajlepsze do szybkiego udostępniania"), this);
	m_multi = new QRadioButton(tr_text("PlayTape.Mixer.Multi", "Wielościeżkowo\n1 miks · 2 gra · 3 mikrofon"), this);
	for (auto *choice : {m_stereo, m_multi}) {
		set_pt_class(choice, "ptMixerChoice");
		column->addWidget(choice);
	}
	connect(m_stereo, &QRadioButton::clicked, this,
		[]() { AudioManager::instance().set_audio_track_mode(AudioTrackMode::Standard); });
	connect(m_multi, &QRadioButton::clicked, this,
		[]() { AudioManager::instance().set_audio_track_mode(AudioTrackMode::MultiTrack); });
}

void MixerSidePanel::build_clean_voice(QVBoxLayout *column)
{
	auto *head = new QHBoxLayout();
	const QString title = tr_text("PlayTape.Mixer.CleanVoice", "Czysty głos");
	head->addWidget(make_label(title, "ptMixerName", this), 1);
	m_clean = new ToggleSwitch(this);
	m_clean->setObjectName("PlayTapeMixerCleanVoice");
	m_clean->setAccessibleName(title);
	connect(m_clean, &QAbstractButton::clicked, this, [this](bool on) {
		AudioManager::instance().apply_voice_preset(on);
		refresh();
	});
	head->addWidget(m_clean);
	column->addLayout(head);
	for (auto &line : m_filters) {
		line = make_label({}, "ptMixerFilter", this);
		column->addWidget(line);
	}
}

void MixerSidePanel::build_hotkey(QVBoxLayout *column)
{
	column->addWidget(make_label(tr_text("PlayTape.Mixer.MicHotkey", "Skrót mikrofonu"), "ptMixerName", this));
	const std::array<std::pair<MicHotkeyMode, QString>, 4> modes = {{
		{MicHotkeyMode::ToggleMute, tr_text("PlayTape.Mixer.ModeToggle", "Przełącz")},
		{MicHotkeyMode::PushToTalk, QStringLiteral("PTT")},
		{MicHotkeyMode::PushToMute, QStringLiteral("PTM")},
		{MicHotkeyMode::None, tr_text("PlayTape.Mixer.ModeNone", "Brak")},
	}};
	auto *row = new QHBoxLayout();
	row->setSpacing(4);
	for (const auto &[mode, text] : modes) {
		auto *button = new QPushButton(text, this);
		button->setCheckable(true);
		set_pt_class(button, "ptMixerMode");
		connect(button, &QPushButton::clicked, this, [this, mode = mode]() {
			AudioManager::instance().set_mic_hotkey_mode(mode);
			refresh_hotkey();
		});
		m_modes[static_cast<size_t>(mode)] = button;
		row->addWidget(button, 1);
	}
	column->addLayout(row);

	auto *binding = new QHBoxLayout();
	m_hotkey_hint = make_label({}, "ptMixerFilter", this);
	binding->addWidget(m_hotkey_hint, 1);
	m_keys = new Keycaps(this);
	binding->addWidget(m_keys);
	column->addLayout(binding);
}

// The hint says what the key does in this mode; the caps show the key the user really set.
void MixerSidePanel::refresh_hotkey()
{
	const MicHotkeyMode mode = AudioManager::instance().get_mic_hotkey_mode();
	for (size_t i = 0; i < m_modes.size(); ++i) m_modes[i]->setChecked(i == static_cast<size_t>(mode));

	QString hint = tr_text("PlayTape.Mixer.NoneHint", "Mikrofon tylko z miksera");
	QString combo;
	if (mode == MicHotkeyMode::ToggleMute) {
		hint = tr_text("PlayTape.Mixer.ToggleHint", "Wycisz / włącz mikrofon");
		combo = hotkey_text(core::PlayTapeHotkeyId::ToggleMicMute);
	} else if (mode == MicHotkeyMode::PushToTalk) {
		hint = tr_text("PlayTape.Mixer.PttHint", "Trzymaj, aby mówić");
		combo = hotkey_text(core::PlayTapeHotkeyId::PushToTalk);
	} else if (mode == MicHotkeyMode::PushToMute) {
		hint = tr_text("PlayTape.Mixer.PtmHint", "Trzymaj, aby wyciszyć");
		combo = hotkey_text(core::PlayTapeHotkeyId::PushToMute);
	}
	if (mode != MicHotkeyMode::None && combo.isEmpty()) {
		hint += " · " + tr_text("PlayTape.Mixer.NoBinding", "brak klawisza");
	}
	m_hotkey_hint->setText(hint);
	m_keys->set_combo(combo);
	m_keys->setVisible(!combo.isEmpty());
}

void MixerSidePanel::refresh()
{
	auto &audio = AudioManager::instance();
	const bool multi = audio.get_audio_track_mode() == AudioTrackMode::MultiTrack;
	(multi ? m_multi : m_stereo)->setChecked(true);

	const QSignalBlocker blocker(m_clean);
	m_clean->setChecked(audio.is_voice_preset_enabled());
	const std::array<std::pair<const char *, QString>, 3> filters = {{
		{"noise_suppress_filter", tr_text("PlayTape.Mixer.NoiseShort", "Redukcja szumów · RNNoise")},
		{"compressor_filter", tr_text("PlayTape.Mixer.CompressorShort", "Kompresor · 4:1, -18 dB")},
		{"limiter_filter", tr_text("PlayTape.Mixer.LimiterShort", "Limiter · -2 dB")},
	}};
	for (size_t i = 0; i < filters.size(); ++i) {
		const bool on = audio.is_filter_enabled(filters[i].first);
		m_filters[i]->setText((on ? QStringLiteral("✓  ") : QStringLiteral("–  ")) + filters[i].second);
	}
	refresh_hotkey();
}

} // namespace playtape::frontend
