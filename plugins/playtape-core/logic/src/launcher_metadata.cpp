#include "playtape/logic/launcher_metadata.hpp"

#include <algorithm>
#include <cctype>

namespace playtape::logic {

namespace {

constexpr std::string_view whitespace = " \t\r\n";

bool alnum(char ch)
{
	return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
}

} // namespace

std::string battle_net_product_id(std::string_view uninstall_command)
{
	const auto start = uninstall_command.find_first_not_of(whitespace);
	if (start == std::string_view::npos) {
		return {};
	}
	std::string command(uninstall_command.substr(start));
	std::transform(command.begin(), command.end(), command.begin(),
		       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
	std::replace(command.begin(), command.end(), '\\', '/');

	const std::string_view line(command);
	const bool quoted = line.front() == '"';
	const auto end = quoted ? line.find('"', 1) : line.find(".exe");
	if (end == std::string_view::npos) {
		return {};
	}
	const auto executable = quoted ? line.substr(1, end - 1) : line.substr(0, end + 4);
	const auto basename = executable.substr(executable.find_last_of('/') + 1);
	if (basename != "battle.net.exe" &&
	    !(basename == "blizzard uninstaller.exe" && executable.find("/battle.net/") != std::string_view::npos)) {
		return {};
	}

	auto args = line.substr(end + (quoted ? 1 : 4));
	while (true) {
		const auto token_start = args.find_first_not_of(whitespace);
		if (token_start == std::string_view::npos) {
			return {};
		}
		args.remove_prefix(token_start);
		const bool token_quoted = args.front() == '"';
		const auto token_end = token_quoted ? args.find('"', 1) : args.find_first_of(whitespace);
		if (token_quoted && token_end == std::string_view::npos) {
			return {};
		}
		const auto token = token_quoted ? args.substr(1, token_end - 1) : args.substr(0, token_end);
		if (token.starts_with("--uid=")) {
			const auto id = token.substr(6);
			if (id.empty() || id == "bna" || id == "agent" || id == "battle.net" ||
			    !std::all_of(id.begin(), id.end(), [](char ch) { return alnum(ch) || ch == '_'; })) {
				return {};
			}
			return std::string(id);
		}
		if (token_end == std::string_view::npos) {
			return {};
		}
		args.remove_prefix(token_end + 1);
	}
}

std::string_view package_identity_name(std::string_view family)
{
	const auto separator = family.rfind('_');
	if (separator == std::string_view::npos || separator < 3 || separator > 50) {
		return {};
	}
	const auto identity = family.substr(0, separator);
	const auto publisher = family.substr(separator + 1);
	if (publisher.size() != 13 || !std::all_of(publisher.begin(), publisher.end(), alnum) ||
	    !std::all_of(identity.begin(), identity.end(), [](char ch) { return alnum(ch) || ch == '.' || ch == '-'; })) {
		return {};
	}
	return identity;
}

} // namespace playtape::logic
