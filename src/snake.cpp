#include "snake.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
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

// The engine duplicates the tail segment on the turn after a snake eats.
bool tail_will_leave(const Snake& snake) {
  if (snake.body.size() < 2) return false;
  return !(snake.body.back() == snake.body[snake.body.size() - 2]);
}

// A body square blocks the move unless every segment on it is a tail that leaves.
bool body_blocks(const GameState& state, const Grid& grid, Point point) {
  if (!is_occupied(grid, point)) return false;

  for (const auto& snake : state.snakes) {
    const bool leaves = tail_will_leave(snake);
    for (std::size_t i = 0; i < snake.body.size(); ++i) {
      if (!(snake.body[i] == point)) continue;
      const bool vacating_tail = leaves && i + 1 == snake.body.size();
      if (!vacating_tail) return true;
    }
  }
  return false;
}

struct Reach {
  int cells = 0;
  bool tail = false;
};

// Cells this move can reach, including the destination. A tail that leaves is open.
// tail is set when the path reaches this snake's own tail.
Reach reachable_area(const GameState& state, const Grid& grid, Point start) {
  Reach reach;
  if (!is_in_bounds(grid, start) || body_blocks(state, grid, start)) return reach;

  const bool tail_leaves = tail_will_leave(state.you);
  const Point tail = state.you.body.empty() ? Point{-1, -1} : state.you.body.back();
  const auto width = static_cast<std::size_t>(grid.width);
  std::vector<char> seen(width * static_cast<std::size_t>(grid.height), 0);
  std::vector<Point> stack;
  stack.push_back(start);
  seen[static_cast<std::size_t>(start.y) * width + static_cast<std::size_t>(start.x)] = 1;

  while (!stack.empty()) {
    const Point current = stack.back();
    stack.pop_back();
    ++reach.cells;
    if (tail_leaves && current == tail) reach.tail = true;
    for (const Direction& direction : kDirections) {
      const Point next{current.x + direction.dx, current.y + direction.dy};
      if (!is_in_bounds(grid, next) || body_blocks(state, grid, next)) continue;
      const auto index = static_cast<std::size_t>(next.y) * width + static_cast<std::size_t>(next.x);
      if (seen[index] != 0) continue;
      seen[index] = 1;
      stack.push_back(next);
    }
  }
  return reach;
}

constexpr int kSafe = 0;
constexpr int kBodyHit = 1;
constexpr int kWall = 2;
constexpr int kHungerHealth = 40;

// Lower is better. The gaps keep a safe square ahead of a body, and a body ahead of a wall,
// no matter how the smaller terms add up.
constexpr int kWeightHazard = 1;
constexpr int kWeightFoodStep = 2;
constexpr int kWeightShorterHead = -2;
constexpr int kWeightMissedFood = 100;
constexpr int kWeightTail = 200;
constexpr int kWeightPocket = 500;
constexpr int kWeightLongerHead = 1000;
constexpr int kWeightBody = 10000;
constexpr int kWeightWall = 20000;

int move_penalty(const GameState& state, const Grid& grid, Point point) {
  if (!is_in_bounds(grid, point)) return kWall;
  if (body_blocks(state, grid, point)) return kBodyHit;
  return kSafe;
}

int snake_length(const Snake& snake) {
  if (snake.length > 0) return snake.length;
  return static_cast<int>(snake.body.size());
}

// Lower is better. An equal or longer neighbor can kill us, so that square is costly.
// A shorter neighbor loses the collision, so that square is a small bonus.
int head_to_head_adjustment(const GameState& state, Point destination) {
  if (state.you.body.empty()) return 0;
  const int mine = snake_length(state.you);
  const Point mine_head = state.you.body.front();
  bool can_win = false;

  for (const auto& snake : state.snakes) {
    if (snake.body.empty() || snake.body.front() == mine_head) continue;
    const Point enemy = snake.body.front();
    const int distance = std::abs(enemy.x - destination.x) + std::abs(enemy.y - destination.y);
    if (distance != 1) continue;
    if (snake_length(snake) >= mine) return kWeightLongerHead;
    can_win = true;
  }
  return can_win ? kWeightShorterHead : 0;
}

int cell_index(const Grid& grid, Point point) { return point.y * grid.width + point.x; }

bool is_food(const GameState& state, Point point) {
  for (const auto& morsel : state.food) {
    if (morsel == point) return true;
  }
  return false;
}

// Moves for the closest opponent to reach each cell. -1 means no opponent can.
std::vector<int> enemy_distances(const GameState& state, const Grid& grid) {
  const int cells = grid.width * grid.height;
  std::vector<int> distance(static_cast<std::size_t>(std::max(cells, 0)), -1);
  if (grid.width <= 0 || grid.height <= 0 || state.you.body.empty()) return distance;

  std::vector<Point> queue;
  const Point mine = state.you.body.front();
  for (const auto& snake : state.snakes) {
    if (snake.body.empty() || snake.body.front() == mine) continue;
    const Point head = snake.body.front();
    if (!is_in_bounds(grid, head)) continue;
    const int index = cell_index(grid, head);
    if (distance[static_cast<std::size_t>(index)] != -1) continue;
    distance[static_cast<std::size_t>(index)] = 0;
    queue.push_back(head);
  }

  std::size_t cursor = 0;
  while (cursor < queue.size()) {
    const Point current = queue[cursor++];
    const int base = distance[static_cast<std::size_t>(cell_index(grid, current))];
    for (const Direction& direction : kDirections) {
      const Point next{current.x + direction.dx, current.y + direction.dy};
      if (!is_in_bounds(grid, next) || body_blocks(state, grid, next)) continue;
      const int index = cell_index(grid, next);
      if (distance[static_cast<std::size_t>(index)] != -1) continue;
      distance[static_cast<std::size_t>(index)] = base + 1;
      queue.push_back(next);
    }
  }
  return distance;
}

// Shortest path, in moves, from a candidate square to a food this snake reaches first.
// -1 when no such food exists.
int food_race_distance(const GameState& state, const Grid& grid, Point start, const std::vector<int>& rivals) {
  if (state.food.empty() || !is_in_bounds(grid, start) || rivals.empty()) return -1;

  const int cells = grid.width * grid.height;
  std::vector<int> distance(static_cast<std::size_t>(cells), -1);
  std::vector<Point> queue;
  distance[static_cast<std::size_t>(cell_index(grid, start))] = 1;
  queue.push_back(start);

  std::size_t cursor = 0;
  while (cursor < queue.size()) {
    const Point current = queue[cursor++];
    const int so_far = distance[static_cast<std::size_t>(cell_index(grid, current))];
    if (is_food(state, current)) {
      const int rival = rivals[static_cast<std::size_t>(cell_index(grid, current))];
      if (rival < 0 || so_far < rival) return so_far;
    }
    for (const Direction& direction : kDirections) {
      const Point next{current.x + direction.dx, current.y + direction.dy};
      if (!is_in_bounds(grid, next) || body_blocks(state, grid, next)) continue;
      const int index = cell_index(grid, next);
      if (distance[static_cast<std::size_t>(index)] != -1) continue;
      distance[static_cast<std::size_t>(index)] = so_far + 1;
      queue.push_back(next);
    }
  }
  return -1;
}

// One weighted sum for a direction. Death is part of the sum, so a body hit
// still beats a wall when every move loses.
int score_move(const GameState& state, const Grid& grid, Point destination,
               const std::unordered_set<Point, PointHash>& hazards, bool hungry, bool any_food, int race_distance) {
  if (!is_in_bounds(grid, destination)) return kWeightWall;
  if (body_blocks(state, grid, destination)) return kWeightBody;

  int score = head_to_head_adjustment(state, destination);
  if (hazards.count(destination) != 0) score += kWeightHazard;

  const Reach reach = reachable_area(state, grid, destination);
  const int need = snake_length(state.you);
  if (reach.cells < need) score += reach.tail ? kWeightTail : kWeightPocket + (need - reach.cells);
  if (!hungry) score += grid.width * grid.height - reach.cells;
  if (hungry && any_food) score += race_distance < 0 ? kWeightMissedFood : race_distance * kWeightFoodStep;
  return score;
}

}  // namespace

std::string choose_move(const GameState& state) {
  const Grid grid = build_grid(state);
  if (state.you.body.empty()) return "up";

  const Point head = state.you.body.front();

  std::unordered_set<Point, PointHash> hazards(state.hazards.begin(), state.hazards.end());
  const std::vector<int> rivals = enemy_distances(state, grid);
  const auto moves = possible_moves(head);

  const bool hungry = state.you.health < kHungerHealth;
  std::array<int, 4> race{{-1, -1, -1, -1}};
  bool any_food = false;
  if (hungry) {
    for (std::size_t i = 0; i < moves.size(); ++i) {
      if (move_penalty(state, grid, moves[i].destination) != kSafe) continue;
      race[i] = food_race_distance(state, grid, moves[i].destination, rivals);
      if (race[i] >= 0) any_food = true;
    }
  }

  const char* best = nullptr;
  int best_score = std::numeric_limits<int>::max();

  for (std::size_t i = 0; i < moves.size(); ++i) {
    const int score = score_move(state, grid, moves[i].destination, hazards, hungry, any_food, race[i]);
    if (best == nullptr || score < best_score) {
      best = moves[i].name;
      best_score = score;
    }
  }

  return best == nullptr ? "up" : best;
}

}  // namespace battlesnake
