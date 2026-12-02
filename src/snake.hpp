#pragma once

#include "game.hpp"

#include <string>

namespace battlesnake {

// Choose a move from a parsed request.
// Returns "up", "down", "left", or "right".
// A safe move wins. Among those, avoid a square next to an equal or longer head
// when another safe square exists, and prefer a square next to a shorter head.
// Reject a pocket smaller than this snake when a larger area is open.
// Below 40 health, food is the shortest path this snake reaches before any opponent.
// At 40 or above, a larger open area wins instead.
// Following this snake's own tail is a safe fallback when every other path is a dead end.
// If every move loses, a body hit beats a wall.
std::string choose_move(const GameState& state);

}  // namespace battlesnake
