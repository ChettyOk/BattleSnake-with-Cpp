#include "search.hpp"
#include "snake.hpp"

#include <chrono>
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
  snake.length = 0;
  for (const auto& part : parts) {
    snake.body[snake.length++] =
        battlesnake::SimPoint{static_cast<int8_t>(part.first), static_cast<int8_t>(part.second)};
  }
}

void put_food(battlesnake::SimState& state, int x, int y) {
  battlesnake::sim_set_bit(state.food, y * state.width + x, true);
}

std::string move_name(int direction) {
  return battlesnake::kDirections[static_cast<std::size_t>(direction)].name;
}

}  // namespace

int main() {
  {
    auto state = board(11, 11);
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 20);
    put_food(state, 8, 5);
    const int move = battlesnake::minimax_move(state, 1);
    expect(move_name(move) == "right", "hungry snake steps toward food, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{0, 0}, {1, 0}, {2, 0}}, 90);
    const int move = battlesnake::minimax_move(state, 1);
    expect(move_name(move) == "up", "corner snake takes the only surviving move, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    state.you = 0;
    add_snake(state, {{1, 1}, {2, 1}, {3, 1}, {4, 1}}, 10);
    add_snake(state, {{0, 0}, {1, 0}, {2, 0}}, 100);
    put_food(state, 1, 4);
    const int move = battlesnake::minimax_move(state, 2);
    expect(move_name(move) == "left", "eliminating the last snake beats chasing food, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    state.you = 0;
    add_snake(state, {{1, 5}, {1, 4}, {1, 3}}, 100);
    add_snake(state, {{9, 5}, {9, 4}, {9, 3}}, 100);
    const int move = battlesnake::minimax_move(state, 1);
    expect(move_name(move) == "right", "steps toward open territory instead of the wall, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    state.you = 0;
    add_snake(state, {{5, 5}, {5, 6}, {5, 7}}, 90);
    add_snake(state, {{5, 9}, {5, 10}, {4, 10}}, 90);
    put_food(state, 6, 5);
    const int move = battlesnake::minimax_move(state, 1);
    expect(move_name(move) == "right", "eats adjacent food to gain a length advantage, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    state.you = 0;
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 5);
    add_snake(state, {{9, 9}, {9, 8}, {9, 7}}, 100);
    put_food(state, 1, 5);
    const int move = battlesnake::minimax_move(state, 1);
    expect(move_name(move) == "left", "low health moves toward food that is just in reach, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 55);
    put_food(state, 8, 5);
    const int move = battlesnake::minimax_move(state, 1);
    expect(move_name(move) == "right", "hunger-weighted food pulls toward food before critical health, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    state.turn = 0;
    add_snake(state, {{2, 5}, {2, 4}, {2, 3}}, 100);
    const int move = battlesnake::minimax_move(state, 1);
    expect(move_name(move) == "right", "early game prefers moving toward the center, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    state.turn = 40;
    state.you = 0;
    add_snake(state, {{0, 1}, {0, 2}, {0, 3}}, 100);
    add_snake(state, {{3, 1}, {4, 1}, {5, 1}}, 100);
    const int move = battlesnake::minimax_move(state, 1);
    expect(move_name(move) == "right", "avoids the corner when an opponent is close, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    state.turn = 0;
    add_snake(state, {{2, 5}, {2, 4}, {2, 3}}, 100);
    battlesnake::EvalWeights no_center;
    no_center.center_bonus = 0;
    const int move = battlesnake::minimax_move(state, 1, no_center);
    expect(move_name(move) == "up", "custom weights can disable center bonus, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    state.hazard_damage = 14;
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 100);
    battlesnake::sim_set_bit(state.hazard, 6 * state.width + 5, true);  // up (5,6) is hazard
    const int move = battlesnake::minimax_move(state, 1);
    expect(move_name(move) != "up", "royale avoids stepping into a hazard cell, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    state.wrapped = 1;
    add_snake(state, {{0, 5}, {1, 5}, {2, 5}}, 20);
    put_food(state, 10, 5);
    const int move = battlesnake::minimax_move(state, 1);
    expect(move_name(move) == "left", "wrapped snake crosses the left edge to eat food, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    state.constrictor = 1;
    // Tail at (4,5) does NOT vacate in constrictor, so stepping left into (4,5) is fatal.
    add_snake(state, {{5, 5}, {5, 4}, {4, 4}, {4, 5}}, 100);
    const int move = battlesnake::minimax_move(state, 1);
    expect(move_name(move) != "left", "constrictor does not step into its own tail, got " + move_name(move));
  }

  {
    const auto solo = battlesnake::solo_weights();
    const auto duel = battlesnake::duel_weights();
    expect(solo.wall_penalty == 0, "solo weights disable wall penalty");
    expect(duel.voronoi > battlesnake::EvalWeights{}.voronoi, "duel weights emphasize territory");
    expect(duel.length_diff > battlesnake::EvalWeights{}.length_diff, "duel weights emphasize length advantage");
  }

  for (const int dim : {7, 11, 19}) {
    battlesnake::Snake me;
    me.id = "me";
    me.health = 90;
    me.length = 3;
    me.body.push_back({dim / 2, dim / 2});
    me.body.push_back({dim / 2, dim / 2 - 1});
    me.body.push_back({dim / 2, dim / 2 - 2});
    battlesnake::GameState game;
    game.width = dim;
    game.height = dim;
    game.timeout_ms = 5;
    game.you = me;
    game.snakes.push_back(me);
    const battlesnake::MoveChoice choice = battlesnake::select_move(game);
    expect(choice.depth >= 1, "board size " + std::to_string(dim) + " finishes a search");
  }

  // Edge case: turn-0 stacked body with empty hazards finishes search and picks a valid move.
  {
    battlesnake::Snake me;
    me.id = "me";
    me.health = 100;
    me.length = 3;
    me.body.push_back({5, 5});
    me.body.push_back({5, 5});
    me.body.push_back({5, 5});
    battlesnake::GameState game;
    game.width = 11;
    game.height = 11;
    game.turn = 0;
    game.timeout_ms = 5;
    game.you = me;
    game.snakes.push_back(me);
    const battlesnake::MoveChoice choice = battlesnake::select_move(game);
    expect(choice.depth >= 1, "turn-0 stacked body finishes a search");
    expect(choice.move == "up" || choice.move == "down" || choice.move == "left" || choice.move == "right",
           "turn-0 stacked body returns a valid direction, got " + choice.move);
  }

  // 4-snake midgame search with transposition table and distant-opponent cap.
  {
    auto state = board(11, 11);
    state.you = 0;
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 90);
    add_snake(state, {{1, 9}, {1, 8}, {1, 7}}, 90);
    add_snake(state, {{9, 9}, {9, 8}, {9, 7}}, 90);
    add_snake(state, {{9, 1}, {8, 1}, {7, 1}}, 90);
    const battlesnake::Deepening deepened = battlesnake::iterative_deepening(state, 50);
    expect(deepened.depth >= 2, "4-snake search reaches depth 2+ quickly");
  }

  {
    auto state = board(11, 11);
    state.you = 0;
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 100);
    add_snake(state, {{5, 7}, {6, 7}, {7, 7}, {8, 7}}, 100);
    const int move = battlesnake::minimax_move(state, 1);
    expect(move_name(move) == "left", "avoids the square a longer snake can enter, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    state.you = 0;
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 100);
    add_snake(state, {{5, 7}, {6, 7}, {7, 7}, {8, 7}}, 100);
    const int move = battlesnake::minimax_move(state, 3);
    expect(move_name(move) == "left", "deeper search still avoids the longer snake, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    state.you = 0;
    add_snake(state, {{9, 9}, {9, 8}, {9, 7}}, 100);
    add_snake(state, {{10, 10}, {9, 10}, {8, 10}, {7, 10}}, 100);
    const int move = battlesnake::minimax_move(state, 1);
    expect(move_name(move) == "left", "dodges the only square a longer snake can reach, got " + move_name(move));
  }

  {
    auto state = board(11, 11);
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 20);
    add_snake(state, {{8, 8}, {8, 7}, {8, 6}}, 90);
    put_food(state, 8, 5);
    const auto started = std::chrono::steady_clock::now();
    const battlesnake::Deepening deepened = battlesnake::iterative_deepening(state, 5000);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
    expect(deepened.depth >= 1, "at least one depth finishes");
    expect(ms <= 350, "a longer budget still stops by 300ms");
    expect(deepened.move == battlesnake::minimax_move(state, deepened.depth),
           "the kept move matches that finished depth");
  }

  {
    auto state = board(11, 11);
    state.you = 0;
    add_snake(state, {{5, 5}, {5, 4}, {5, 3}}, 100);
    add_snake(state, {{5, 7}, {6, 7}, {7, 7}, {8, 7}}, 100);
    const battlesnake::Deepening deepened = battlesnake::iterative_deepening(state, 40);
    expect(deepened.depth >= 1, "ordered search finishes a depth");
    expect(deepened.move == battlesnake::minimax_move(state, deepened.depth),
           "trying the previous move first still keeps the earlier tied direction");
  }

  {
    battlesnake::Snake me;
    me.id = "me";
    me.health = 20;
    me.length = 3;
    me.body.push_back({5, 5});
    me.body.push_back({5, 4});
    me.body.push_back({5, 3});
    battlesnake::GameState game;
    game.width = 11;
    game.height = 11;
    game.timeout_ms = 1;
    game.you = me;
    game.snakes.push_back(me);
    game.food.push_back({8, 5});
    const battlesnake::MoveChoice choice = battlesnake::select_move(game);
    expect(choice.depth >= 1, "a loaded board finishes a search");
    expect(choice.move == "right", "search steps toward food, got " + choice.move);
  }

  {
    battlesnake::Snake me;
    me.id = "me";
    me.health = 90;
    me.length = 3;
    me.body.push_back({0, 0});
    me.body.push_back({1, 0});
    me.body.push_back({2, 0});
    battlesnake::GameState game;
    game.width = 25;
    game.height = 25;
    game.timeout_ms = 500;
    game.you = me;
    game.snakes.push_back(me);
    const battlesnake::MoveChoice choice = battlesnake::select_move(game);
    expect(choice.depth == 0, "a board the search cannot load does not report a depth");
    expect(choice.move == battlesnake::choose_move(game), "that board uses the heuristic, got " + choice.move);
  }

  if (g_failures != 0) {
    std::cerr << g_failures << " failure(s)" << std::endl;
    return 1;
  }
  std::cout << "minimax tests passed" << std::endl;
  return 0;
}
