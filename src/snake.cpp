#include "snake.hpp"

#include <cstdlib>
#include <functional>
#include <limits>
#include <string>
#include <unordered_set>
#include <vector>

namespace battlesnake {
namespace {

struct PointHash {
  std::size_t operator()(const Point& point) const {
    const auto hx = std::hash<int>{}(point.x);
    const auto hy = std::hash<int>{}(point.y);
    return hx ^ (hy << 1);
  }
};

int nearest_food(const Point& next, const std::vector<Point>& food) {
  if (food.empty()) return 0;

  int best = std::numeric_limits<int>::max();
  for (const auto& morsel : food) {
    const int distance = std::abs(morsel.x - next.x) + std::abs(morsel.y - next.y);
    if (distance < best) best = distance;
  }
  return best;
}

}  // namespace

std::string choose_move(const GameState& state) {
  const Grid grid = build_grid(state);
  if (state.you.body.empty()) return "up";

  const Point head = state.you.body.front();

  std::unordered_set<Point, PointHash> hazards(state.hazards.begin(), state.hazards.end());
  const std::vector<Point>& food = state.food;

  const char* best = "up";
  int best_score = std::numeric_limits<int>::max();
  bool found = false;

  for (const Move& move : possible_moves(head)) {
    if (!is_in_bounds(grid, move.destination)) continue;
    if (is_occupied(grid, move.destination)) continue;

    // Prefer food, then a square that is not a hazard. Dying is worse than either.
    const int score = nearest_food(move.destination, food) * 2 + (hazards.count(move.destination) != 0 ? 1 : 0);
    if (!found || score < best_score) {
      found = true;
      best = move.name;
      best_score = score;
    }
  }

  return best;
}

}  // namespace battlesnake
