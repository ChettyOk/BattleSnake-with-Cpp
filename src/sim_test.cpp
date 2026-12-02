#include "sim.hpp"

#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void expect(bool condition, const std::string& message) {
  if (condition) return;
  std::cerr << "FAIL " << message << std::endl;
  ++g_failures;
}

bool same_snake(const battlesnake::SimSnake& copy, const battlesnake::SimSnake& original) {
  if (copy.health != original.health || copy.length != original.length || copy.alive != original.alive) return false;
  for (int i = 0; i < original.length; ++i) {
    if (!(copy.body[i] == original.body[i])) return false;
  }
  return true;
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
          "length": 4,
          "body": [{"x": 0, "y": 0}, {"x": 1, "y": 0}, {"x": 2, "y": 0}, {"x": 2, "y": 0}]
        },
        {
          "id": "them",
          "health": 16,
          "length": 3,
          "body": [{"x": 5, "y": 4}, {"x": 5, "y": 3}, {"x": 6, "y": 3}]
        }
      ]
    },
    "you": {
      "id": "me",
      "health": 54,
      "length": 4,
      "body": [{"x": 0, "y": 0}, {"x": 1, "y": 0}, {"x": 2, "y": 0}, {"x": 2, "y": 0}]
    }
  })");

  const battlesnake::GameState game = battlesnake::parse_state(request);
  battlesnake::SimState state;
  expect(battlesnake::load_sim(game, state), "an 11x11 board fits");
  expect(state.width == 11 && state.height == 11 && state.turn == 14, "board size and turn");
  expect(state.snake_count == 2 && state.you == 0, "you is the first snake");
  expect(state.snakes[0].alive && state.snakes[0].health == 54 && state.snakes[0].length == 4, "your health and length");
  expect(state.snakes[0].body[0] == battlesnake::SimPoint{0, 0}, "your head stays at the front");
  expect(state.snakes[0].body[2] == state.snakes[0].body[3], "a doubled tail is kept");
  expect(state.snakes[1].health == 16 && state.snakes[1].body[0] == battlesnake::SimPoint{5, 4}, "the other snake");
  expect(battlesnake::sim_has_food(state, 5, 5) && battlesnake::sim_has_food(state, 9, 0), "food bits");
  expect(!battlesnake::sim_has_food(state, 1, 1), "an empty square is not food");
  expect(battlesnake::sim_has_hazard(state, 3, 2), "hazard bit");

  const battlesnake::SimState copy = state;
  expect(copy.snake_count == state.snake_count && copy.you == state.you, "a copy keeps the snake list");
  expect(same_snake(copy.snakes[0], state.snakes[0]) && same_snake(copy.snakes[1], state.snakes[1]), "a copy keeps bodies");
  expect(battlesnake::sim_has_food(copy, 5, 5) && battlesnake::sim_has_hazard(copy, 3, 2), "a copy keeps food and hazards");

  battlesnake::GameState huge = game;
  huge.width = 25;
  battlesnake::SimState rejected;
  expect(!battlesnake::load_sim(huge, rejected), "a board above 19 is rejected");

  if (g_failures != 0) {
    std::cerr << g_failures << " failure(s)" << std::endl;
    return 1;
  }
  std::cout << "simulation state tests passed" << std::endl;
  return 0;
}
