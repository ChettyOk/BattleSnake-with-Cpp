#include "search.hpp"

#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace {

using battlesnake::EvalWeights;
using battlesnake::SimPoint;
using battlesnake::SimSnake;
using battlesnake::SimState;

void spawn_food(SimState& state, std::mt19937& rng) {
  int empty_cells[battlesnake::kMaxCells];
  int count = 0;
  for (int y = 0; y < state.height; ++y) {
    for (int x = 0; x < state.width; ++x) {
      const int idx = y * state.width + x;
      if (battlesnake::sim_bit(state.food, idx)) continue;
      bool occupied = false;
      for (int s = 0; s < state.snake_count; ++s) {
        const SimSnake& snake = state.snakes[s];
        if (!snake.alive) continue;
        for (int p = 0; p < snake.length; ++p) {
          if (snake.body[p].x == x && snake.body[p].y == y) {
            occupied = true;
            break;
          }
        }
        if (occupied) break;
      }
      if (!occupied) empty_cells[count++] = idx;
    }
  }
  if (count == 0) return;
  const int pick = empty_cells[rng() % static_cast<unsigned>(count)];
  battlesnake::sim_set_bit(state.food, pick, true);
}

int count_food(const SimState& state) {
  int total = 0;
  for (int w = 0; w < battlesnake::kBitWords; ++w) {
    uint64_t bits = state.food[w];
    while (bits != 0) {
      bits &= bits - 1;
      ++total;
    }
  }
  return total;
}

SimState init_game(uint32_t seed) {
  std::mt19937 rng(seed);
  SimState state;
  state.width = 11;
  state.height = 11;
  state.snake_count = 2;

  static constexpr SimPoint kStarts[8] = {
      {1, 1}, {1, 5}, {1, 9}, {5, 1}, {5, 9}, {9, 1}, {9, 5}, {9, 9},
  };
  const int a = static_cast<int>(rng() % 8);
  int b = static_cast<int>(rng() % 7);
  if (b >= a) ++b;

  const SimPoint starts[2] = {kStarts[a], kStarts[b]};
  for (int i = 0; i < 2; ++i) {
    SimSnake& snake = state.snakes[i];
    snake.health = 100;
    snake.length = 3;
    snake.alive = 1;
    for (int p = 0; p < 3; ++p) snake.body[p] = starts[i];
  }

  // Center food plus two random foods, similar to standard starts.
  battlesnake::sim_set_bit(state.food, 5 * state.width + 5, true);
  spawn_food(state, rng);
  spawn_food(state, rng);
  return state;
}

// Returns +1 if snake 0 wins, -1 if snake 1 wins, 0 on draw.
int play_game(uint32_t seed, const EvalWeights& w0, const EvalWeights& w1, int depth) {
  SimState state = init_game(seed);
  std::mt19937 rng(seed ^ 0x9e3779b9U);
  constexpr int kMaxTurns = 400;

  for (int turn = 0; turn < kMaxTurns; ++turn) {
    if (!state.snakes[0].alive || !state.snakes[1].alive) break;
    int moves[battlesnake::kMaxSnakes] = {};

    state.you = 0;
    moves[0] = battlesnake::minimax_move(state, depth, w0);
    state.you = 1;
    moves[1] = battlesnake::minimax_move(state, depth, w1);

    battlesnake::step(state, moves);

    if (count_food(state) == 0 || (rng() % 100) < 15) {
      spawn_food(state, rng);
    }
  }

  const bool a0 = state.snakes[0].alive != 0;
  const bool a1 = state.snakes[1].alive != 0;
  if (a0 && !a1) return 1;
  if (a1 && !a0) return -1;
  return 0;
}

struct MatchResult {
  int wins = 0;
  int losses = 0;
  int draws = 0;
};

MatchResult run_match(const EvalWeights& candidate, const EvalWeights& baseline, int pairs, int depth) {
  MatchResult res;
  for (int i = 0; i < pairs; ++i) {
    const uint32_t seed = 1000U + static_cast<uint32_t>(i);
    const int r1 = play_game(seed, candidate, baseline, depth);
    if (r1 > 0) ++res.wins;
    else if (r1 < 0) ++res.losses;
    else ++res.draws;

    const int r2 = play_game(seed, baseline, candidate, depth);
    if (r2 < 0) ++res.wins;
    else if (r2 > 0) ++res.losses;
    else ++res.draws;
  }
  return res;
}

struct Variant {
  std::string name;
  EvalWeights weights;
};

}  // namespace

int main() {
  const EvalWeights baseline;

  std::vector<Variant> variants;

  {
    EvalWeights w = baseline;
    w.voronoi = 6;
    variants.push_back({"voronoi_6", w});
  }
  {
    EvalWeights w = baseline;
    w.length_diff = 24;
    variants.push_back({"length_24", w});
  }
  {
    EvalWeights w = baseline;
    w.wall_penalty = 25;
    w.corner_penalty = 50;
    variants.push_back({"wall_avoid", w});
  }
  {
    EvalWeights w = baseline;
    w.voronoi = 5;
    w.length_diff = 20;
    w.wall_penalty = 20;
    w.corner_penalty = 45;
    w.center_bonus = 4;
    variants.push_back({"territorial_mix", w});
  }
  {
    EvalWeights w = baseline;
    w.voronoi = 8;
    w.length_diff = 18;
    w.hunger_food_weight = 30;
    w.wall_penalty = 20;
    w.corner_penalty = 45;
    variants.push_back({"voronoi_food_mix", w});
  }

  constexpr int kPairs = 60;  // 120 games per variant
  constexpr int kDepth = 2;

  for (const auto& v : variants) {
    const MatchResult r = run_match(v.weights, baseline, kPairs, kDepth);
    const int total = r.wins + r.losses + r.draws;
    const double win_rate = total > 0 ? (100.0 * r.wins / total) : 0.0;
    std::cout << v.name << ": " << r.wins << "W-" << r.losses << "L-" << r.draws << "D ("
              << win_rate << "% wins over " << total << " games)" << std::endl;
  }
  return 0;
}
