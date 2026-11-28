#pragma once

// D-01a: games the user marked by hand ("this is a game") and apps never to record. Stored in the
// PlayTape config as one line per entry: "exe<TAB>Name" for games, "exe" for the never-list.

#include <algorithm>
#include <cctype>
#include <string>
#include <utility>
#include <vector>

namespace playtape::logic {

inline std::string lower_ascii(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return s;
}

inline std::vector<std::string> split_lines(const std::string &blob)
{
	std::vector<std::string> out;
	std::string line;
	for (char c : blob) {
		if (c == '\n' || c == '\r') {
			if (!line.empty()) out.push_back(line);
			line.clear();
		} else {
			line += c;
		}
	}
	if (!line.empty()) out.push_back(line);
	return out;
}

// Returns (lower-case exe, display name) pairs; malformed or duplicate lines are skipped.
inline std::vector<std::pair<std::string, std::string>> parse_user_games(const std::string &blob)
{
	std::vector<std::pair<std::string, std::string>> out;
	for (const auto &line : split_lines(blob)) {
		const auto tab = line.find('\t');
		std::string exe = lower_ascii(tab == std::string::npos ? line : line.substr(0, tab));
		std::string name = tab == std::string::npos ? std::string() : line.substr(tab + 1);
		if (exe.empty()) continue;
		if (name.empty()) name = exe;
		const bool dup = std::any_of(out.begin(), out.end(), [&](const auto &p) { return p.first == exe; });
		if (!dup) out.emplace_back(exe, name);
	}
	return out;
}

inline std::string add_user_game(const std::string &blob, const std::string &exe, const std::string &name)
{
	auto games = parse_user_games(blob);
	const std::string key = lower_ascii(exe);
	if (key.empty()) return blob;
	games.erase(std::remove_if(games.begin(), games.end(), [&](const auto &p) { return p.first == key; }), games.end());
	games.emplace_back(key, name.empty() ? key : name);
	std::string out;
	for (const auto &g : games) {
		out += g.first + "\t" + g.second + "\n";
	}
	return out;
}

inline std::vector<std::string> parse_exe_list(const std::string &blob)
{
	std::vector<std::string> out;
	for (const auto &line : split_lines(blob)) {
		const std::string exe = lower_ascii(line);
		if (!exe.empty() && std::find(out.begin(), out.end(), exe) == out.end()) out.push_back(exe);
	}
	return out;
}

inline std::string add_exe(const std::string &blob, const std::string &exe)
{
	auto list = parse_exe_list(blob);
	const std::string key = lower_ascii(exe);
	if (!key.empty() && std::find(list.begin(), list.end(), key) == list.end()) list.push_back(key);
	std::string out;
	for (const auto &e : list) out += e + "\n";
	return out;
}

} // namespace playtape::logic

namespace playtape::logic {

// D-01b: display name for a launcher entry that only knows its install folder (Ubisoft Connect):
// the last path component, e.g. "C:/Games/Assassin's Creed Valhalla/" -> "Assassin's Creed Valhalla".
inline std::string name_from_install_dir(const std::string &dir)
{
	std::string d = dir;
	while (!d.empty() && (d.back() == '/' || d.back() == '\\')) {
		d.pop_back();
	}
	const auto pos = d.find_last_of("/\\");
	return pos == std::string::npos ? d : d.substr(pos + 1);
}

struct Rect {
	long left = 0, top = 0, right = 0, bottom = 0;
};

// D-01a: a window that covers its whole monitor (borderless or exclusive fullscreen) is a good
// hint that an unknown app is a game. Allows a couple of pixels of slack for window borders.
inline bool covers_monitor(const Rect &window, const Rect &monitor)
{
	constexpr long kSlack = 2;
	const long mw = monitor.right - monitor.left;
	const long mh = monitor.bottom - monitor.top;
	if (mw <= 0 || mh <= 0) {
		return false;
	}
	return window.left <= monitor.left + kSlack && window.top <= monitor.top + kSlack &&
	       window.right >= monitor.right - kSlack && window.bottom >= monitor.bottom - kSlack;
}

} // namespace playtape::logic
