#pragma once

#include "game.hpp"

#include <string>

namespace battlesnake {

// Choose a move from a parsed request.
// Returns "up", "down", "left", or "right".
// A safe move wins. If every move loses, a body hit beats a wall.
std::string choose_move(const GameState& state);

}  // namespace battlesnake
