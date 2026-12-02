#include "snake.hpp"

#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void expect(bool condition, const std::string& message) {
  if (condition) return;
  std::cerr << "FAIL " << message << std::endl;
  ++g_failures;
}

}  // namespace

int main() {
  const auto request = nlohmann::json::parse(R"({
    "turn": 14,
    "board": {
      "width": 11,
      "height": 11,
      "food": [{"x": 5, "y": 5}, {"x": 9, "y": 0}],
      "hazards": [{"x": 3, "y": 2}],
      "snakes": [
        {
          "id": "me",
          "health": 54,
          "length": 3,
          "head": {"x": 0, "y": 0},
          "body": [{"x": 0, "y": 0}, {"x": 1, "y": 0}, {"x": 2, "y": 0}]
        },
        {
          "id": "them",
          "health": 16,
          "length": 4,
          "head": {"x": 5, "y": 4},
          "body": [{"x": 5, "y": 4}, {"x": 5, "y": 3}, {"x": 6, "y": 3}, {"x": 6, "y": 2}]
        }
      ]
    },
    "you": {
      "id": "me",
      "health": 54,
      "length": 3,
      "head": {"x": 0, "y": 0},
      "body": [{"x": 0, "y": 0}, {"x": 1, "y": 0}, {"x": 2, "y": 0}]
    }
  })");

  const battlesnake::GameState state = battlesnake::parse_state(request);
  expect(state.turn == 14, "turn");
  expect(state.width == 11 && state.height == 11, "board size");
  expect(state.food.size() == 2 && state.food[0] == battlesnake::Point{5, 5}, "food");
  expect(state.hazards.size() == 1 && state.hazards[0] == battlesnake::Point{3, 2}, "hazards");
  expect(state.snakes.size() == 2, "snakes");
  expect(state.snakes[1].id == "them" && state.snakes[1].health == 16 && state.snakes[1].length == 4, "other snake");
  expect(state.snakes[1].body.front() == battlesnake::Point{5, 4} && state.snakes[1].body.back() == battlesnake::Point{6, 2},
         "other snake body order");
  expect(state.you.id == "me" && state.you.health == 54 && state.you.length == 3, "you");
  expect(state.you.body.front() == battlesnake::Point{0, 0} && state.you.body.back() == battlesnake::Point{2, 0},
         "your body runs head to tail");
  expect(battlesnake::choose_move(state) == "up", "corner snake still moves up");

  const auto hungry = nlohmann::json::parse(R"({
    "turn": 3,
    "board": {
      "width": 11,
      "height": 11,
      "food": [{"x": 8, "y": 5}],
      "hazards": [],
      "snakes": [{
        "id": "me",
        "health": 40,
        "body": [{"x": 5, "y": 5}, {"x": 5, "y": 4}, {"x": 5, "y": 3}],
        "head": {"x": 5, "y": 5},
        "length": 3
      }]
    },
    "you": {
      "id": "me",
      "health": 40,
      "body": [{"x": 5, "y": 5}, {"x": 5, "y": 4}, {"x": 5, "y": 3}],
      "head": {"x": 5, "y": 5},
      "length": 3
    }
  })");
  expect(battlesnake::choose_move(battlesnake::parse_state(hungry)) == "right", "food choice still uses the parsed state");

  const battlesnake::GameState empty = battlesnake::parse_state(nlohmann::json::object());
  expect(empty.turn == 0 && empty.you.body.empty() && empty.snakes.empty(), "missing body");
  expect(battlesnake::choose_move(empty) == "up", "missing you falls back to up");

  if (g_failures != 0) {
    std::cerr << g_failures << " failed" << std::endl;
    return 1;
  }
  std::cout << "parse tests passed" << std::endl;
  return 0;
}
