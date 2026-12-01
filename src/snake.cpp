#include "snake.hpp"

#include <cstddef>
#include <cstdlib>
#include <functional>
#include <limits>
#include <string>
#include <unordered_set>
#include <vector>

namespace battlesnake {
namespace {

struct Point {
  int x = 0;
  int y = 0;

  bool operator==(const Point& other) const { return x == other.x && y == other.y; }
};

struct PointHash {
  std::size_t operator()(const Point& point) const {
    const auto hx = std::hash<int>{}(point.x);
    const auto hy = std::hash<int>{}(point.y);
    return hx ^ (hy << 1);
  }
};

Point point_from(const nlohmann::json& value) {
  return Point{value.value("x", 0), value.value("y", 0)};
}

// Cells a snake still occupies after this turn. The tail frees up unless the
// snake just ate, which the engine shows as a duplicated tail segment.
void mark_snake(const nlohmann::json& snake, std::unordered_set<Point, PointHash>& blocked) {
  if (!snake.contains("body") || !snake["body"].is_array()) return;

  const auto& body = snake["body"];
  const auto count = body.size();
  if (count == 0) return;

  std::size_t occupied = count;
  if (count >= 2 && !(point_from(body[count - 1]) == point_from(body[count - 2]))) {
    occupied = count - 1;
  }

  for (std::size_t i = 0; i < occupied; ++i) {
    if (body[i].is_object()) blocked.insert(point_from(body[i]));
  }
}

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

std::string choose_move(const nlohmann::json& state) {
  if (!state.contains("board") || !state.contains("you") || !state["you"].contains("head")) {
    return "up";
  }

  const auto& board = state["board"];
  const int width = board.value("width", 0);
  const int height = board.value("height", 0);
  const Point head = point_from(state["you"]["head"]);

  std::unordered_set<Point, PointHash> blocked;
  if (board.contains("snakes") && board["snakes"].is_array()) {
    for (const auto& snake : board["snakes"]) mark_snake(snake, blocked);
  }

  std::unordered_set<Point, PointHash> hazards;
  if (board.contains("hazards") && board["hazards"].is_array()) {
    for (const auto& hazard : board["hazards"]) {
      if (hazard.is_object()) hazards.insert(point_from(hazard));
    }
  }

  std::vector<Point> food;
  if (board.contains("food") && board["food"].is_array()) {
    for (const auto& morsel : board["food"]) {
      if (morsel.is_object()) food.push_back(point_from(morsel));
    }
  }

  struct Candidate {
    const char* name;
    int dx;
    int dy;
  };

  // (0, 0) is the bottom-left corner, so up increases y.
  constexpr Candidate kCandidates[] = {
      {"up", 0, 1},
      {"down", 0, -1},
      {"left", -1, 0},
      {"right", 1, 0},
  };

  const char* best = "up";
  int best_score = std::numeric_limits<int>::max();
  bool found = false;

  for (const auto& candidate : kCandidates) {
    const Point next{head.x + candidate.dx, head.y + candidate.dy};
    if (next.x < 0 || next.y < 0 || next.x >= width || next.y >= height) continue;
    if (blocked.count(next) != 0) continue;

    // Prefer food, then a square that is not a hazard. Dying is worse than either.
    const int score = nearest_food(next, food) * 2 + (hazards.count(next) != 0 ? 1 : 0);
    if (!found || score < best_score) {
      found = true;
      best = candidate.name;
      best_score = score;
    }
  }

  return best;
}

}  // namespace battlesnake
