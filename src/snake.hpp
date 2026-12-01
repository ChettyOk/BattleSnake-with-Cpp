#pragma once

#include <nlohmann/json.hpp>

#include <string>

namespace battlesnake {

// Choose a move from a POST /move body.
// Returns "up", "down", "left", or "right". Falls back to "up".
std::string choose_move(const nlohmann::json& state);

}  // namespace battlesnake
