#pragma once

#include <nlohmann/json.hpp>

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

}  // namespace battlesnake
