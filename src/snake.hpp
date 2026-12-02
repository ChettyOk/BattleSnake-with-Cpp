#pragma once

#include "game.hpp"

#include <string>

namespace battlesnake {

// Choose a move from a parsed request.
// Returns "up", "down", "left", or "right". Falls back to "up".
std::string choose_move(const GameState& state);

}  // namespace battlesnake
