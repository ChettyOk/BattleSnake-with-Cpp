#include "sim.hpp"

#include <cstring>

namespace battlesnake {
namespace {

bool place_snake(SimSnake& dst, const Snake& src) {
  dst.health = 0;
  dst.length = 0;
  dst.alive = 0;
  if (src.body.empty()) return true;
  if (static_cast<int>(src.body.size()) > kMaxCells) return false;

  dst.health = static_cast<int16_t>(src.health);
  dst.length = static_cast<int16_t>(src.body.size());
  dst.alive = 1;
  for (int i = 0; i < dst.length; ++i) {
    const Point& part = src.body[static_cast<std::size_t>(i)];
    dst.body[i].x = static_cast<int8_t>(part.x);
    dst.body[i].y = static_cast<int8_t>(part.y);
  }
  return true;
}

void mark_points(uint64_t* words, int width, int height, const std::vector<Point>& points) {
  std::memset(words, 0, sizeof(uint64_t) * static_cast<std::size_t>(kBitWords));
  for (const Point& point : points) {
    if (point.x < 0 || point.y < 0 || point.x >= width || point.y >= height) continue;
    sim_set_bit(words, point.y * width + point.x, true);
  }
}

}  // namespace

bool load_sim(const GameState& game, SimState& out) {
  out = SimState{};
  if (game.width <= 0 || game.height <= 0 || game.width > kMaxDim || game.height > kMaxDim) return false;

  out.width = static_cast<int8_t>(game.width);
  out.height = static_cast<int8_t>(game.height);
  out.turn = static_cast<int16_t>(game.turn < 0 ? 0 : game.turn);

  mark_points(out.food, game.width, game.height, game.food);
  mark_points(out.hazard, game.width, game.height, game.hazards);

  int count = 0;
  for (const Snake& snake : game.snakes) {
    if (snake.body.empty()) continue;
    if (count >= kMaxSnakes) return false;
    if (!place_snake(out.snakes[count], snake)) return false;
    ++count;
  }

  int you_index = -1;
  int placed = 0;
  for (const Snake& snake : game.snakes) {
    if (snake.body.empty()) continue;
    if (!game.you.id.empty() && snake.id == game.you.id) {
      you_index = placed;
      break;
    }
    ++placed;
  }
  if (you_index < 0) {
    placed = 0;
    for (const Snake& snake : game.snakes) {
      if (snake.body.empty()) continue;
      if (!game.you.body.empty() && snake.body.front() == game.you.body.front()) {
        you_index = placed;
        break;
      }
      ++placed;
    }
  }
  if (you_index < 0) {
    if (game.you.body.empty() || count >= kMaxSnakes) return false;
    if (!place_snake(out.snakes[count], game.you)) return false;
    you_index = count;
    ++count;
  }

  out.snake_count = static_cast<int8_t>(count);
  out.you = static_cast<int8_t>(you_index);
  return true;
}

}  // namespace battlesnake
