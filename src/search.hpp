#pragma once

#include "sim.hpp"

#include <array>
#include <string>

namespace battlesnake {

struct EvalWeights {
  int length_diff = 24;
  int health_div = 5;
  int voronoi = 3;
  int hunger_food_weight = 20;
  int hunger_health = 40;
  int starve_penalty = 400;
  int far_food_penalty = 20;
  int early_game_turn = 30;
  int center_bonus = 2;
  int close_opponent_dist = 4;
  int wall_penalty = 12;
  int corner_penalty = 30;
  int hazard_penalty = 20;
  int trapped_tail_penalty = 60;
};

// Mode-specific weight presets for solo (1 snake) and duel (1v1).
EvalWeights solo_weights();
EvalWeights duel_weights();

// Direction index in kDx/kDy order. Looks ahead `depth` full turns.
// We choose a move. Every other snake then picks the joint reply that leaves us worst off.
// Alpha-beta drops lines that cannot change that result.
// Opponent moves that are a sure wall or body hit are skipped.
int minimax_move(const SimState& state, int depth, const EvalWeights& weights = EvalWeights{});

struct Deepening {
  int move = 0;
  int depth = 0;
};

// Search depth 1, then 2, and so on. Stop by 300ms and keep the deepest finished depth.
// Each deeper pass tries the previous pass's move first. Ties still keep the earlier direction.
// A budget below 300ms stops sooner. A larger budget still stops at 300ms.
Deepening iterative_deepening(const SimState& state, int budget_ms, const EvalWeights& weights = EvalWeights{});

struct MoveChoice {
  std::string move = "up";
  int depth = 0;
};

// Search for this game's timeout. If the board will not load, or no depth finishes, use choose_move.
MoveChoice select_move(const GameState& game);
MoveChoice select_move(const GameState& game, const EvalWeights& weights);

// Score each of the four directions (up, down, left, right) at `depth`.
std::array<int, 4> score_moves(const SimState& state, int depth, const EvalWeights& weights = EvalWeights{});

}  // namespace battlesnake
