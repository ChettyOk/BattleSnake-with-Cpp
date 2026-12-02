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
  expect(state.timeout_ms == 0, "missing timeout");
  expect(battlesnake::search_budget_ms(0) == 300, "a missing timeout counts as 500ms");
  expect(battlesnake::search_budget_ms(500) == 300, "a 500ms game searches for 300ms");
  expect(battlesnake::search_budget_ms(1000) == 300, "a long timeout still stops at 300ms");
  expect(battlesnake::search_budget_ms(200) == 100, "a short timeout keeps half");
  expect(battlesnake::search_budget_ms(500, 7, 7) == 225, "7x7 scales budget to 75%");
  expect(battlesnake::search_budget_ms(500, 11, 11) == 300, "11x11 uses full budget");
  expect(battlesnake::search_budget_ms(500, 19, 19) == 255, "19x19 scales budget to 85% for margin");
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
        "health": 30,
        "body": [{"x": 5, "y": 5}, {"x": 5, "y": 4}, {"x": 5, "y": 3}],
        "head": {"x": 5, "y": 5},
        "length": 3
      }]
    },
    "you": {
      "id": "me",
      "health": 30,
      "body": [{"x": 5, "y": 5}, {"x": 5, "y": 4}, {"x": 5, "y": 3}],
      "head": {"x": 5, "y": 5},
      "length": 3
    }
  })");
  expect(battlesnake::choose_move(battlesnake::parse_state(hungry)) == "right", "a hungry snake follows the food path");

  battlesnake::GameState fed = battlesnake::parse_state(hungry);
  fed.you.health = 40;
  for (auto& snake : fed.snakes) {
    if (snake.id == fed.you.id) snake.health = 40;
  }
  expect(battlesnake::choose_move(fed) == "up", "at 40 health the snake does not chase food");

  const auto timed = nlohmann::json::parse(
      R"({"game":{"timeout":200,"ruleset":{"name":"royale","settings":{"hazardDamagePerTurn":14}}},"turn":4,"board":{"width":7,"height":7}})");
  const battlesnake::GameState timed_state = battlesnake::parse_state(timed);
  expect(timed_state.timeout_ms == 200, "game timeout");
  expect(timed_state.hazard_damage == 14, "royale hazard damage");

  const battlesnake::GameState empty = battlesnake::parse_state(nlohmann::json::object());
  expect(empty.turn == 0 && empty.you.body.empty() && empty.snakes.empty(), "missing body");
  expect(battlesnake::choose_move(empty) == "up", "missing you falls back to up");

  const battlesnake::Grid grid = battlesnake::build_grid(state);
  expect(grid.width == 11 && grid.height == 11 && grid.cells.size() == 121, "grid size");
  expect(grid.at(4, 4) == battlesnake::kEmpty, "empty square");
  expect(grid.at(5, 5) == battlesnake::kFood, "food square");
  expect(grid.at(3, 2) == battlesnake::kHazard, "hazard square");
  expect(grid.at(0, 0) == battlesnake::kBody && grid.at(2, 0) == battlesnake::kBody, "your body, including the tail");
  expect(grid.at(5, 4) == battlesnake::kBody && grid.at(6, 2) == battlesnake::kBody, "other snake body");

  battlesnake::GameState overlap;
  overlap.width = 3;
  overlap.height = 3;
  overlap.food = {battlesnake::Point{0, 0}, battlesnake::Point{2, 2}, battlesnake::Point{-1, 0}};
  overlap.hazards = {battlesnake::Point{0, 0}, battlesnake::Point{1, 1}};
  overlap.snakes.push_back(battlesnake::Snake{});
  overlap.snakes.back().body.push_back(battlesnake::Point{0, 0});
  const battlesnake::Grid stacked = battlesnake::build_grid(overlap);
  expect(stacked.at(0, 0) == battlesnake::kBody, "body covers food and a hazard");
  expect(stacked.at(1, 1) == battlesnake::kHazard, "open hazard");
  expect(stacked.at(2, 2) == battlesnake::kFood, "open food");
  expect(stacked.at(0, 1) == battlesnake::kEmpty, "untouched square");

  const auto moves = battlesnake::possible_moves(battlesnake::Point{0, 0});
  expect(moves.size() == 4, "four directions");
  expect(std::string(moves[0].name) == "up" && moves[0].destination == battlesnake::Point{0, 1}, "up");
  expect(std::string(moves[1].name) == "down" && moves[1].destination == battlesnake::Point{0, -1}, "down");
  expect(std::string(moves[2].name) == "left" && moves[2].destination == battlesnake::Point{-1, 0}, "left");
  expect(std::string(moves[3].name) == "right" && moves[3].destination == battlesnake::Point{1, 0}, "right");
  expect(battlesnake::is_in_bounds(grid, moves[0].destination), "up from the corner stays on the board");
  expect(!battlesnake::is_in_bounds(grid, moves[1].destination), "down from the corner is a wall");
  expect(!battlesnake::is_in_bounds(grid, moves[2].destination), "left from the corner is a wall");
  expect(battlesnake::is_in_bounds(grid, moves[3].destination), "right from the corner stays on the board");
  expect(battlesnake::is_occupied(grid, battlesnake::Point{0, 0}), "head is occupied");
  expect(battlesnake::is_occupied(grid, battlesnake::Point{2, 0}), "tail is occupied");
  expect(!battlesnake::is_occupied(grid, battlesnake::Point{5, 5}), "food is not occupied");
  expect(!battlesnake::is_occupied(grid, battlesnake::Point{3, 2}), "hazard is not occupied");
  expect(!battlesnake::is_occupied(grid, battlesnake::Point{4, 4}), "empty is not occupied");
  expect(!battlesnake::is_occupied(grid, battlesnake::Point{-1, 0}), "a wall is not occupied");

  // Left is a one-cell tail in the corner. Right opens onto the rest of the board.
  battlesnake::GameState tail;
  tail.width = 11;
  tail.height = 11;
  tail.you.body = {{1, 0}, {1, 1}, {0, 1}, {0, 0}};
  tail.snakes.push_back(tail.you);
  expect(battlesnake::choose_move(tail) == "right", "prefers open space over a one-cell tail square");

  // Up is that tail, and it is the only square that is not a wall or the neck.
  battlesnake::GameState tail_only;
  tail_only.width = 11;
  tail_only.height = 11;
  tail_only.you.body = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
  tail_only.snakes.push_back(tail_only.you);
  tail_only.snakes.push_back(battlesnake::Snake{});
  tail_only.snakes.back().body = {{0, 2}};
  expect(battlesnake::choose_move(tail_only) == "up", "follows a tail when every other move dies");

  // The same shape, but the duplicated tail means this snake just ate.
  battlesnake::GameState ate;
  ate.width = 11;
  ate.height = 11;
  ate.you.health = 100;
  ate.you.body = {{1, 0}, {1, 1}, {0, 1}, {0, 0}, {0, 0}};
  ate.snakes.push_back(ate.you);
  expect(battlesnake::choose_move(ate) == "right", "a tail stays put on the turn after eating");

  // Our tail would leave, but another snake is still on that square.
  battlesnake::GameState covered;
  covered.width = 11;
  covered.height = 11;
  covered.you.body = {{1, 0}, {1, 1}, {0, 1}, {0, 0}};
  covered.snakes.push_back(covered.you);
  covered.snakes.push_back(battlesnake::Snake{});
  covered.snakes.back().id = "them";
  covered.snakes.back().body = {{0, 0}, {0, 1}};
  expect(battlesnake::choose_move(covered) == "right", "another snake keeps the tail square occupied");

  // Food is straight up, but another snake occupies that square.
  battlesnake::GameState neighbor;
  neighbor.width = 11;
  neighbor.height = 11;
  neighbor.food = {battlesnake::Point{5, 9}};
  neighbor.you.body = {{5, 5}, {5, 4}, {5, 3}};
  neighbor.snakes.push_back(neighbor.you);
  neighbor.snakes.push_back(battlesnake::Snake{});
  neighbor.snakes.back().id = "them";
  neighbor.snakes.back().body = {{5, 6}, {6, 6}, {7, 6}};
  expect(battlesnake::choose_move(neighbor) == "left", "filters the other snake's body");

  // Up leaves the board. Down, left, and right are bodies. Hitting a body is less bad.
  battlesnake::GameState trapped;
  trapped.width = 11;
  trapped.height = 11;
  trapped.you.body = {{5, 10}, {5, 9}, {5, 8}};
  trapped.snakes.push_back(trapped.you);
  trapped.snakes.push_back(battlesnake::Snake{});
  trapped.snakes.back().body = {{4, 10}, {4, 9}};
  trapped.snakes.push_back(battlesnake::Snake{});
  trapped.snakes.back().body = {{6, 10}, {6, 9}};
  expect(battlesnake::choose_move(trapped) == "down", "least-bad move hits a body instead of the wall above");

  // Food is up, and an equal-length head sits one square past that. Left is safe.
  battlesnake::GameState duel;
  duel.width = 11;
  duel.height = 11;
  duel.food = {battlesnake::Point{5, 9}};
  duel.you.length = 3;
  duel.you.body = {{5, 5}, {5, 4}, {5, 3}};
  duel.snakes.push_back(duel.you);
  duel.snakes.push_back(battlesnake::Snake{});
  duel.snakes.back().id = "equal";
  duel.snakes.back().length = 3;
  duel.snakes.back().body = {{5, 7}, {6, 7}, {7, 7}};
  expect(battlesnake::choose_move(duel) == "left", "avoids a square beside an equal or longer head");

  // The same shape, but the other snake is shorter, so the food square stays available.
  duel.snakes.back().length = 2;
  duel.snakes.back().body = {{5, 7}, {6, 7}};
  expect(battlesnake::choose_move(duel) == "up", "still takes food beside a shorter head");

  // No food nearby. Up would win a tie, but right is beside a shorter head.
  battlesnake::GameState hunt;
  hunt.width = 11;
  hunt.height = 11;
  hunt.you.length = 4;
  hunt.you.body = {{5, 5}, {5, 4}, {5, 3}, {5, 2}};
  hunt.snakes.push_back(hunt.you);
  hunt.snakes.push_back(battlesnake::Snake{});
  hunt.snakes.back().id = "short";
  hunt.snakes.back().length = 2;
  hunt.snakes.back().body = {{7, 5}, {8, 5}};
  expect(battlesnake::choose_move(hunt) == "right", "prefers a square where a shorter snake loses");

  // Up is the only safe square, even though a longer head can reach it.
  battlesnake::GameState forced;
  forced.width = 11;
  forced.height = 11;
  forced.you.length = 3;
  forced.you.body = {{0, 0}, {1, 0}, {2, 0}};
  forced.snakes.push_back(forced.you);
  forced.snakes.push_back(battlesnake::Snake{});
  forced.snakes.back().id = "longer";
  forced.snakes.back().length = 4;
  forced.snakes.back().body = {{0, 2}, {1, 2}, {2, 2}, {3, 2}};
  expect(battlesnake::choose_move(forced) == "up", "takes the head-to-head when every other move dies");

  // Food is one cell up, but that cell is sealed. The rest of the board is open.
  battlesnake::GameState pocket;
  pocket.width = 11;
  pocket.height = 11;
  pocket.food = {battlesnake::Point{5, 6}};
  pocket.you.length = 4;
  pocket.you.body = {{5, 5}, {5, 4}, {5, 3}, {5, 2}};
  pocket.snakes.push_back(pocket.you);
  for (const battlesnake::Point block : {battlesnake::Point{5, 7}, battlesnake::Point{4, 6}, battlesnake::Point{6, 6}}) {
    pocket.snakes.push_back(battlesnake::Snake{});
    pocket.snakes.back().length = 1;
    pocket.snakes.back().body = {block};
  }
  expect(battlesnake::choose_move(pocket) == "left", "rejects a pocket smaller than the body");

  // The sealed cell is the only square that is not a wall or a neck.
  battlesnake::GameState only_pocket;
  only_pocket.width = 11;
  only_pocket.height = 11;
  only_pocket.you.length = 4;
  only_pocket.you.body = {{0, 0}, {1, 0}, {2, 0}, {3, 0}};
  only_pocket.snakes.push_back(only_pocket.you);
  for (const battlesnake::Point block : {battlesnake::Point{0, 2}, battlesnake::Point{1, 1}}) {
    only_pocket.snakes.push_back(battlesnake::Snake{});
    only_pocket.snakes.back().length = 1;
    only_pocket.snakes.back().body = {block};
  }
  expect(battlesnake::choose_move(only_pocket) == "up", "enters a small pocket when every other move dies");

  // Our own body blocks the cell above the head. Right is a shorter path to the food than down.
  battlesnake::GameState around;
  around.width = 11;
  around.height = 11;
  around.food = {battlesnake::Point{5, 9}};
  around.you.length = 5;
  around.you.body = {{5, 5}, {4, 5}, {4, 6}, {5, 6}, {5, 7}};
  around.snakes.push_back(around.you);
  expect(battlesnake::choose_move(around) == "right", "follows the shortest path around its body");

  // The opponent is one step from the food, so stepping toward it does not help.
  battlesnake::GameState late;
  late.width = 11;
  late.height = 11;
  late.food = {battlesnake::Point{8, 5}};
  late.you.length = 3;
  late.you.body = {{5, 5}, {5, 4}, {5, 3}};
  late.snakes.push_back(late.you);
  late.snakes.push_back(battlesnake::Snake{});
  late.snakes.back().id = "closer";
  late.snakes.back().length = 1;
  late.snakes.back().body = {{8, 6}};
  expect(battlesnake::choose_move(late) == "up", "leaves food an opponent reaches first");

  // Left is our tail and opens nowhere. Right is a bigger dead end, still shorter than the body.
  battlesnake::GameState chase;
  chase.width = 11;
  chase.height = 11;
  chase.you.health = 100;
  chase.you.length = 6;
  chase.you.body = {{2, 0}, {2, 1}, {2, 2}, {1, 2}, {1, 1}, {1, 0}};
  chase.snakes.push_back(chase.you);
  for (const battlesnake::Point block :
       {battlesnake::Point{0, 0}, battlesnake::Point{3, 1}, battlesnake::Point{4, 1}, battlesnake::Point{5, 1},
        battlesnake::Point{6, 0}}) {
    chase.snakes.push_back(battlesnake::Snake{});
    chase.snakes.back().length = 1;
    chase.snakes.back().body = {block};
  }
  expect(battlesnake::choose_move(chase) == "left", "follows its own tail when every other path is a dead end");

  if (g_failures != 0) {
    std::cerr << g_failures << " failed" << std::endl;
    return 1;
  }
  std::cout << "scored move picker tests passed" << std::endl;
  return 0;
}
