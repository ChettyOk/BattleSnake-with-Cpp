#pragma once

#include "game.hpp"

#include <string>

namespace battlesnake {

// Choose a move from a parsed request.
// Returns "up", "down", "left", or "right".
// Each direction gets one weighted score. The lowest score wins.
// Dying outweighs a longer snake, which outweighs a dead end, which outweighs food.
// Below 40 health, food is the shortest path this snake reaches before any opponent.
// At 40 or above, a larger open area wins instead.
// Following this snake's own tail is a safe fallback when every other path is a dead end.
std::string choose_move(const GameState& state);

}  // namespace battlesnake
