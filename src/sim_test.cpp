#include "sim.hpp"

#include <iostream>
#include <string>
#include <utility>

namespace {

int g_failures = 0;

void expect(bool condition, const std::string& message) {
  if (condition) return;
  std::cerr << "FAIL " << message << std::endl;
  ++g_failures;
}

bool same_snake(const battlesnake::SimSnake& copy, const battlesnake::SimSnake& original) {
  if (copy.health != original.health || copy.length != original.length || copy.alive != original.alive ||
      copy.cause != original.cause) {
    return false;
  }
  for (int i = 0; i < original.length; ++i) {
    if (!(copy.body[i] == original.body[i])) return false;
  }
  return true;
}

const char* cause_name(battlesnake::Cause cause) {
  switch (cause) {
    case battlesnake::Cause::out_of_bounds:
      return "out_of_bounds";
    case battlesnake::Cause::starvation:
      return "starvation";
    case battlesnake::Cause::body:
      return "body";
    case battlesnake::Cause::head_to_head:
      return "head_to_head";
    default:
      return "none";
  }
}

void expect_dead(const battlesnake::SimSnake& snake, battlesnake::Cause cause, const std::string& message) {
  if (!snake.alive && snake.cause == cause) return;
  std::cerr << "FAIL " << message << " alive=" << static_cast<int>(snake.alive) << " cause=" << cause_name(snake.cause)
            << std::endl;
  ++g_failures;
}

battlesnake::SimState board(int width, int height) {
  battlesnake::SimState state;
  state.width = static_cast<int8_t>(width);
  state.height = static_cast<int8_t>(height);
  return state;
}

void add_snake(battlesnake::SimState& state, std::initializer_list<std::pair<int, int>> parts, int health) {
  battlesnake::SimSnake& snake = state.snakes[state.snake_count++];
  snake.health = static_cast<int16_t>(health);
  snake.alive = 1;
  snake.cause = battlesnake::Cause::none;
  snake.length = 0;
  for (const auto& part : parts) {
    snake.body[snake.length++] =
        battlesnake::SimPoint{static_cast<int8_t>(part.first), static_cast<int8_t>(part.second)};
  }
}

void put_food(battlesnake::SimState& state, int x, int y) {
  battlesnake::sim_set_bit(state.food, y * state.width + x, true);
}

void put_hazard(battlesnake::SimState& state, int x, int y) {
  battlesnake::sim_set_bit(state.hazard, y * state.width + x, true);
}

void test_step() {
  using battlesnake::Cause;

  {
    auto state = board(11, 11);
    add_snake(state, {{0, 0}, {1, 0}, {2, 0}}, 50);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 2;
    battlesnake::step(state, moves);
    expect_dead(state.snakes[0], Cause::out_of_bounds, "moving off the board");
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 1);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 0;
    battlesnake::step(state, moves);
    expect_dead(state.snakes[0], Cause::starvation, "health 1 with no food starves");
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 1);
    put_food(state, 5, 6);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 0;
    battlesnake::step(state, moves);
    const auto& snake = state.snakes[0];
    expect(snake.alive && snake.health == 100 && snake.length == 4, "eating on 1 health restores 100 and grows");
    expect(snake.body[2] == snake.body[3] && snake.body[2] == battlesnake::SimPoint{5, 4},
           "growth duplicates the new tail");
    expect(!battlesnake::sim_has_food(state, 5, 6), "eaten food is removed");
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{1, 1}, {1, 0}, {2, 0}}, 80);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 1;
    battlesnake::step(state, moves);
    expect_dead(state.snakes[0], Cause::body, "reversing into the neck");
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{1, 1}, {0, 1}, {0, 0}}, 80);
    add_snake(state, {{2, 2}, {2, 1}, {2, 0}, {3, 0}}, 80);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 3;
    moves[1] = 0;
    battlesnake::step(state, moves);
    expect_dead(state.snakes[0], Cause::body, "running into another snake");
    expect(state.snakes[1].alive, "the snake that was hit stays alive");
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{5, 0}, {4, 0}, {3, 0}}, 80);
    add_snake(state, {{3, 1}, {4, 1}, {5, 1}}, 80);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 0;
    moves[1] = 0;
    battlesnake::step(state, moves);
    expect(state.snakes[0].alive, "a tail that leaves can be taken");
    expect(state.snakes[1].alive, "the snake whose tail left stays alive");
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{5, 0}, {4, 0}, {3, 0}}, 80);
    add_snake(state, {{3, 1}, {4, 1}, {5, 1}, {5, 1}}, 80);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 0;
    moves[1] = 0;
    battlesnake::step(state, moves);
    expect_dead(state.snakes[0], Cause::body, "a doubled tail does not leave");
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{5, 0}, {4, 0}, {3, 0}}, 80);
    add_snake(state, {{3, 1}, {4, 1}, {5, 1}}, 80);
    put_food(state, 3, 2);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 0;
    moves[1] = 0;
    battlesnake::step(state, moves);
    expect(state.snakes[0].alive, "eating does not keep the old tail cell");
    expect(state.snakes[1].alive && state.snakes[1].length == 4 && state.snakes[1].health == 100,
           "the eater grows and refills health");
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{2, 2}, {2, 1}, {2, 0}}, 90);
    add_snake(state, {{4, 2}, {4, 1}, {4, 0}}, 90);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 3;
    moves[1] = 2;
    battlesnake::step(state, moves);
    expect_dead(state.snakes[0], Cause::head_to_head, "equal head-to-head kills the first snake");
    expect_dead(state.snakes[1], Cause::head_to_head, "equal head-to-head kills the second snake");
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{2, 2}, {2, 1}, {2, 0}, {1, 0}}, 100);
    add_snake(state, {{4, 2}, {4, 1}, {4, 0}}, 100);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 3;
    moves[1] = 2;
    battlesnake::step(state, moves);
    expect(state.snakes[0].alive && state.snakes[0].length == 4 && state.snakes[0].health == 99,
           "longer snake survives head-to-head");
    expect_dead(state.snakes[1], Cause::head_to_head, "shorter snake loses head-to-head");
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{2, 2}, {2, 1}, {2, 0}}, 40);
    add_snake(state, {{4, 2}, {4, 1}, {4, 0}, {5, 0}, {6, 0}}, 40);
    put_food(state, 3, 2);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 3;
    moves[1] = 2;
    battlesnake::step(state, moves);
    expect_dead(state.snakes[0], Cause::head_to_head, "growing on the shared food still loses to a longer snake");
    expect(state.snakes[1].alive && state.snakes[1].length == 6 && state.snakes[1].health == 100,
           "longer snake eats and survives");
    expect(!battlesnake::sim_has_food(state, 3, 2), "shared food is removed");
  }

  {
    auto state = board(11, 11);
    state.hazard_damage = 14;
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 30);
    put_hazard(state, 5, 6);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 0;
    battlesnake::step(state, moves);
    expect(state.snakes[0].alive && state.snakes[0].health == 15, "hazard damage stacks on the usual health loss");
  }

  {
    auto state = board(11, 11);
    state.hazard_damage = 14;
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 10);
    put_hazard(state, 5, 6);
    put_food(state, 5, 6);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 0;
    battlesnake::step(state, moves);
    expect(state.snakes[0].alive && state.snakes[0].health == 100 && state.snakes[0].length == 4,
           "food on a hazard cancels the damage and feeds");
  }

  {
    auto state = board(11, 11);
    state.hazard_damage = 14;
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 10);
    put_hazard(state, 5, 6);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 0;
    battlesnake::step(state, moves);
    expect_dead(state.snakes[0], Cause::starvation, "lethal hazard damage is out of health");
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{2, 2}, {2, 1}, {2, 0}}, 70);
    add_snake(state, {{3, 2}, {3, 1}, {3, 0}}, 70);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 3;
    moves[1] = 2;
    battlesnake::step(state, moves);
    expect_dead(state.snakes[0], Cause::body, "swapping into the other neck");
    expect_dead(state.snakes[1], Cause::body, "the other neck swap dies too");
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{0, 5}, {1, 5}, {2, 5}}, 40);
    add_snake(state, {{0, 4}, {0, 3}, {0, 2}}, 40);
    int moves[battlesnake::kMaxSnakes] = {};
    moves[0] = 2;
    moves[1] = 0;
    battlesnake::step(state, moves);
    expect_dead(state.snakes[0], Cause::out_of_bounds, "the snake that left the board is removed first");
    expect(state.snakes[1].alive && state.snakes[1].body[0] == battlesnake::SimPoint{0, 5},
           "a snake eliminated for leaving does not leave a body behind");
  }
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

  test_step();

  // Edge case: turn-0 stacked body (all segments on the same square) moves cleanly without self-hit.
  {
    battlesnake::SimState stacked;
    stacked.width = 11;
    stacked.height = 11;
    stacked.snake_count = 1;
    stacked.snakes[0].health = 100;
    stacked.snakes[0].length = 3;
    stacked.snakes[0].alive = 1;
    stacked.snakes[0].body[0] = {5, 5};
    stacked.snakes[0].body[1] = {5, 5};
    stacked.snakes[0].body[2] = {5, 5};
    const int moves[1] = {0};  // up
    battlesnake::step(stacked, moves);
    expect(stacked.snakes[0].alive == 1, "turn-0 stacked snake stays alive after first move");
    expect(stacked.snakes[0].body[0] == battlesnake::SimPoint{5, 6}, "turn-0 head advances");
    expect(stacked.snakes[0].body[1] == battlesnake::SimPoint{5, 5} &&
               stacked.snakes[0].body[2] == battlesnake::SimPoint{5, 5},
           "turn-0 remaining segments stay stacked");
  }

  // Edge case: equal-length simultaneous food eating -> both grow, both die head-to-head, food removed.
  {
    battlesnake::SimState sim;
    sim.width = 11;
    sim.height = 11;
    sim.snake_count = 2;
    sim.snakes[0].health = 50;
    sim.snakes[0].length = 3;
    sim.snakes[0].alive = 1;
    sim.snakes[0].body[0] = {4, 5};
    sim.snakes[0].body[1] = {3, 5};
    sim.snakes[0].body[2] = {2, 5};
    sim.snakes[1].health = 50;
    sim.snakes[1].length = 3;
    sim.snakes[1].alive = 1;
    sim.snakes[1].body[0] = {6, 5};
    sim.snakes[1].body[1] = {7, 5};
    sim.snakes[1].body[2] = {8, 5};
    battlesnake::sim_set_bit(sim.food, 5 * sim.width + 5, true);
    const int moves[2] = {3, 2};  // right, left -> both land on (5,5)
    battlesnake::step(sim, moves);
    expect(!sim.snakes[0].alive && sim.snakes[0].cause == battlesnake::Cause::head_to_head,
           "equal-length simultaneous food eat kills snake 0 head-to-head");
    expect(!sim.snakes[1].alive && sim.snakes[1].cause == battlesnake::Cause::head_to_head,
           "equal-length simultaneous food eat kills snake 1 head-to-head");
    expect(!battlesnake::sim_has_food(sim, 5, 5), "simultaneously eaten food is removed");
  }

  // Edge case: empty/missing hazards list loads cleanly with no hazard bits set.
  {
    const auto no_hazards = nlohmann::json::parse(R"({
      "turn": 0,
      "board": {
        "width": 7,
        "height": 7,
        "food": [],
        "snakes": [{"id": "me", "health": 100, "body": [{"x": 3, "y": 3}, {"x": 3, "y": 3}, {"x": 3, "y": 3}]}]
      },
      "you": {"id": "me", "health": 100, "body": [{"x": 3, "y": 3}, {"x": 3, "y": 3}, {"x": 3, "y": 3}]}
    })");
    const battlesnake::GameState g = battlesnake::parse_state(no_hazards);
    expect(g.hazards.empty(), "missing hazards parses as empty");
    battlesnake::SimState s;
    expect(battlesnake::load_sim(g, s), "empty hazards board loads");
    expect(!battlesnake::sim_has_hazard(s, 3, 3), "no hazard bits set");
  }

  // Edge case: squad mode with allowBodyCollisions lets teammates pass through each other.
  {
    const auto squad_req = nlohmann::json::parse(R"({
      "game": {"ruleset": {"name": "squad", "settings": {"squad": {"allowBodyCollisions": true}}}},
      "turn": 5,
      "board": {
        "width": 11,
        "height": 11,
        "food": [],
        "hazards": [],
        "snakes": [
          {"id": "me", "squad": "1", "health": 90, "body": [{"x": 5, "y": 5}, {"x": 5, "y": 4}, {"x": 5, "y": 3}]},
          {"id": "ally", "squad": "1", "health": 90, "body": [{"x": 5, "y": 7}, {"x": 5, "y": 6}, {"x": 6, "y": 6}]}
        ]
      },
      "you": {"id": "me", "squad": "1", "health": 90, "body": [{"x": 5, "y": 5}, {"x": 5, "y": 4}, {"x": 5, "y": 3}]}
    })");
    const battlesnake::GameState g = battlesnake::parse_state(squad_req);
    battlesnake::SimState s;
    expect(battlesnake::load_sim(g, s) && s.squad_body_safe == 1, "squad body collision flag loads");
    const int moves[2] = {0, 0};  // me moves up into ally's body at (5,6)
    battlesnake::step(s, moves);
    expect(s.snakes[0].alive == 1 && s.snakes[1].alive == 1, "squad teammates survive body overlap");
  }

  if (g_failures != 0) {
    std::cerr << g_failures << " failure(s)" << std::endl;
    return 1;
  }
  std::cout << "simulation state and step tests passed" << std::endl;
  return 0;
}
