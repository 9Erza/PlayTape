#pragma once

#include <string>
#include <string_view>

namespace playtape::logic {

// Reads only the metadata of a recognized Battle.net uninstall entry.
std::string battle_net_product_id(std::string_view uninstall_command);

// A Windows package family combines the identity name and the 13-character publisher ID.
std::string_view package_identity_name(std::string_view family);

} // namespace playtape::logic
