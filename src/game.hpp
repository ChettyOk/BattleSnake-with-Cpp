#pragma once

#include <nlohmann/json.hpp>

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
};

// Build one GameState from a /start, /move, or /end request body.
GameState parse_state(const nlohmann::json& request);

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

}  // namespace battlesnake
