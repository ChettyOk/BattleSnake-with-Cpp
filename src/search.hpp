#pragma once

#include "sim.hpp"

#include <string>

namespace battlesnake {

// Direction index in kDx/kDy order. Looks ahead `depth` full turns.
// We choose a move. Every other snake then picks the joint reply that leaves us worst off.
// Alpha-beta drops lines that cannot change that result.
// Opponent moves that are a sure wall or body hit are skipped.
int minimax_move(const SimState& state, int depth);

struct Deepening {
  int move = 0;
  int depth = 0;
};

// Search depth 1, then 2, and so on. Stop by 300ms and keep the deepest finished depth.
// Each deeper pass tries the previous pass's move first. Ties still keep the earlier direction.
// A budget below 300ms stops sooner. A larger budget still stops at 300ms.
Deepening iterative_deepening(const SimState& state, int budget_ms);

struct MoveChoice {
  std::string move = "up";
  int depth = 0;
};

// Search for this game's timeout. If the board will not load, or no depth finishes, use choose_move.
MoveChoice select_move(const GameState& game);

}  // namespace battlesnake
