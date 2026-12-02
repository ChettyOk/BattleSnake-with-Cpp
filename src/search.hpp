#pragma once

#include "sim.hpp"

namespace battlesnake {

// Direction index in kDx/kDy order. Looks ahead `depth` full turns.
// We choose a move. Every other snake then picks the joint reply that leaves us worst off.
int minimax_move(const SimState& state, int depth);

}  // namespace battlesnake
