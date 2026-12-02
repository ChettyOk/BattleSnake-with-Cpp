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

}  // namespace battlesnake
