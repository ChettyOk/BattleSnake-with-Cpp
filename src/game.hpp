#pragma once

#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <deque>
#include <string>
#include <vector>

namespace battlesnake {

struct Point {
  int x = 0;
  int y = 0;

  bool operator==(const Point& other) const { return x == other.x && y == other.y; }
};

// body.front() is the head. body.back() is the tail.
struct Snake {
  std::string id;
  std::string squad;
  int health = 0;
  std::deque<Point> body;
  int length = 0;
};

struct GameState {
  int width = 0;
  int height = 0;
  std::vector<Point> food;
  std::vector<Point> hazards;
  std::vector<Snake> snakes;
  Snake you;
  int turn = 0;
  int timeout_ms = 0;
  int hazard_damage = 0;
  std::string ruleset;
  bool allow_squad_body_collisions = false;
};

// Build one GameState from a /start, /move, or /end request body.
GameState parse_state(const nlohmann::json& request);

// How long a search may run. A missing or zero timeout counts as 500ms.
// Leave 200ms to answer, keep at least half the timeout, and never search past 300ms.
int search_budget_ms(int timeout_ms);
int search_budget_ms(int timeout_ms, int width, int height);

// Flat board. A square holds one value, and a body covers food or a hazard.
inline constexpr int kEmpty = 0;
inline constexpr int kFood = 1;
inline constexpr int kHazard = 2;
inline constexpr int kBody = 3;

struct Grid {
  int width = 0;
  int height = 0;
  std::vector<int> cells;

  int at(int x, int y) const {
    if (x < 0 || y < 0 || x >= width || y >= height) return kEmpty;
    const auto index = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x);
    return cells[index];
  }
};

// Mark every square from a parsed GameState. Tails are included.
Grid build_grid(const GameState& state);

struct Direction {
  const char* name;
  int dx;
  int dy;
};

// (0, 0) is the bottom-left corner, so up increases y.
inline constexpr std::array<Direction, 4> kDirections{{
    Direction{"up", 0, 1},
    Direction{"down", 0, -1},
    Direction{"left", -1, 0},
    Direction{"right", 1, 0},
}};

struct Move {
  const char* name;
  Point destination;
};

// All four directions from a head, including squares that leave the board.
inline std::array<Move, 4> possible_moves(Point head) {
  return {{
      Move{kDirections[0].name, Point{head.x + kDirections[0].dx, head.y + kDirections[0].dy}},
      Move{kDirections[1].name, Point{head.x + kDirections[1].dx, head.y + kDirections[1].dy}},
      Move{kDirections[2].name, Point{head.x + kDirections[2].dx, head.y + kDirections[2].dy}},
      Move{kDirections[3].name, Point{head.x + kDirections[3].dx, head.y + kDirections[3].dy}},
  }};
}

bool is_in_bounds(const Grid& grid, Point point);
bool is_occupied(const Grid& grid, Point point);

}  // namespace battlesnake
