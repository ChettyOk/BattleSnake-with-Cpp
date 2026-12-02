#include "game.hpp"

#include <string>
#include <vector>

namespace battlesnake {
namespace {

Point point_from(const nlohmann::json& value) {
  return Point{value.value("x", 0), value.value("y", 0)};
}

std::vector<Point> points_from(const nlohmann::json& object, const char* key) {
  std::vector<Point> points;
  if (!object.contains(key) || !object[key].is_array()) return points;
  for (const auto& item : object[key]) {
    if (item.is_object()) points.push_back(point_from(item));
  }
  return points;
}

Snake snake_from(const nlohmann::json& value) {
  Snake snake;
  if (!value.is_object()) return snake;

  snake.id = value.value("id", std::string{});
  snake.squad = value.value("squad", std::string{});
  snake.health = value.value("health", 0);
  if (value.contains("body") && value["body"].is_array()) {
    for (const auto& part : value["body"]) {
      if (part.is_object()) snake.body.push_back(point_from(part));
    }
  }
  if (snake.body.empty() && value.contains("head") && value["head"].is_object()) {
    snake.body.push_back(point_from(value["head"]));
  }
  snake.length = value.value("length", static_cast<int>(snake.body.size()));
  return snake;
}

}  // namespace

GameState parse_state(const nlohmann::json& request) {
  GameState state;
  if (!request.is_object()) return state;

  state.turn = request.value("turn", 0);
  if (request.contains("game") && request["game"].is_object()) {
    const auto& game = request["game"];
    state.timeout_ms = game.value("timeout", 0);
    if (game.contains("ruleset") && game["ruleset"].is_object()) {
      const auto& ruleset = game["ruleset"];
      state.ruleset = ruleset.value("name", std::string{});
      if (ruleset.contains("settings") && ruleset["settings"].is_object()) {
        const auto& settings = ruleset["settings"];
        state.hazard_damage = settings.value("hazardDamagePerTurn", 0);
        if (settings.contains("squad") && settings["squad"].is_object()) {
          state.allow_squad_body_collisions = settings["squad"].value("allowBodyCollisions", false);
        }
      }
    }
  }
  if (request.contains("you") && request["you"].is_object()) state.you = snake_from(request["you"]);
  if (!request.contains("board") || !request["board"].is_object()) return state;

  const auto& board = request["board"];
  state.width = board.value("width", 0);
  state.height = board.value("height", 0);
  state.food = points_from(board, "food");
  state.hazards = points_from(board, "hazards");
  if (board.contains("snakes") && board["snakes"].is_array()) {
    for (const auto& snake : board["snakes"]) state.snakes.push_back(snake_from(snake));
  }
  return state;
}

int search_budget_ms(int timeout_ms) {
  if (timeout_ms <= 0) timeout_ms = 500;
  int budget = timeout_ms - 200;
  const int half = timeout_ms / 2;
  if (budget < half) budget = half;
  if (budget > 300) budget = 300;
  if (budget < 1) budget = 1;
  return budget;
}

int search_budget_ms(int timeout_ms, int width, int height) {
  int budget = search_budget_ms(timeout_ms);
  const int cells = width * height;
  if (cells > 0 && cells <= 64) {
    // Small boards (e.g. 7x7) search fast; save extra headroom.
    budget = (budget * 75) / 100;
  } else if (cells > 144) {
    // Large boards (e.g. 19x19) have heavier JSON and BFS; leave extra margin.
    budget = (budget * 85) / 100;
  }
  if (budget < 1) budget = 1;
  return budget;
}

namespace {

void paint(Grid& grid, Point point, int cell) {
  if (point.x < 0 || point.y < 0 || point.x >= grid.width || point.y >= grid.height) return;
  const auto index =
      static_cast<std::size_t>(point.y) * static_cast<std::size_t>(grid.width) + static_cast<std::size_t>(point.x);
  grid.cells[index] = cell;
}

}  // namespace

Grid build_grid(const GameState& state) {
  Grid grid;
  if (state.width <= 0 || state.height <= 0) return grid;

  grid.width = state.width;
  grid.height = state.height;
  grid.cells.assign(static_cast<std::size_t>(state.width) * static_cast<std::size_t>(state.height), kEmpty);

  for (const auto& hazard : state.hazards) paint(grid, hazard, kHazard);
  for (const auto& morsel : state.food) paint(grid, morsel, kFood);
  for (const auto& snake : state.snakes) {
    for (const auto& part : snake.body) paint(grid, part, kBody);
  }
  return grid;
}

bool is_in_bounds(const Grid& grid, Point point) {
  return point.x >= 0 && point.y >= 0 && point.x < grid.width && point.y < grid.height;
}

bool is_occupied(const Grid& grid, Point point) {
  return is_in_bounds(grid, point) && grid.at(point.x, point.y) == kBody;
}

}  // namespace battlesnake
