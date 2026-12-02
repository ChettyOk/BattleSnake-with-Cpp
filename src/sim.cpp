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
  dst.squad = 0;
  dst.cause = Cause::none;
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
  out.hazard_damage = static_cast<int16_t>(game.hazard_damage < 0 ? 0 : game.hazard_damage);
  out.wrapped = (game.ruleset == "wrapped") ? 1 : 0;
  out.constrictor = (game.ruleset == "constrictor") ? 1 : 0;
  out.squad_body_safe = (game.ruleset == "squad" && game.allow_squad_body_collisions) ? 1 : 0;

  mark_points(out.food, game.width, game.height, game.food);
  mark_points(out.hazard, game.width, game.height, game.hazards);

  std::string squad_names[kMaxSnakes];
  int squad_count = 0;
  auto squad_id = [&](const std::string& name) -> int8_t {
    if (name.empty()) return 0;
    for (int i = 0; i < squad_count; ++i) {
      if (squad_names[i] == name) return static_cast<int8_t>(i + 1);
    }
    if (squad_count < kMaxSnakes) {
      squad_names[squad_count] = name;
      return static_cast<int8_t>(++squad_count);
    }
    return 0;
  };

  int count = 0;
  for (const Snake& snake : game.snakes) {
    if (snake.body.empty()) continue;
    if (count >= kMaxSnakes) return false;
    if (!place_snake(out.snakes[count], snake)) return false;
    out.snakes[count].squad = squad_id(snake.squad);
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

namespace {

void grow(SimSnake& snake) {
  if (snake.length <= 0 || snake.length >= kMaxCells) return;
  snake.body[snake.length] = snake.body[snake.length - 1];
  ++snake.length;
}

bool out_of_bounds(const SimState& state, const SimSnake& snake) {
  for (int i = 0; i < snake.length; ++i) {
    const int x = snake.body[i].x;
    const int y = snake.body[i].y;
    if (x < 0 || y < 0 || x >= state.width || y >= state.height) return true;
  }
  return false;
}

// True when `head` overlaps any segment except the other snake's own head.
bool body_hit(const SimSnake& snake, SimPoint head) {
  for (int i = 1; i < snake.length; ++i) {
    if (snake.body[i] == head) return true;
  }
  return false;
}

}  // namespace

void step(SimState& state, const int* moves) {
  ++state.turn;

  for (int i = 0; i < state.snake_count; ++i) {
    SimSnake& snake = state.snakes[i];
    if (!snake.alive || snake.length <= 0) continue;

    int direction = moves[i];
    if (direction < 0 || direction > 3) direction = 0;
    int nx = static_cast<int>(snake.body[0].x) + kDx[direction];
    int ny = static_cast<int>(snake.body[0].y) + kDy[direction];
    if (state.wrapped != 0) {
      if (nx < 0) nx += state.width;
      else if (nx >= state.width) nx -= state.width;
      if (ny < 0) ny += state.height;
      else if (ny >= state.height) ny -= state.height;
    }

    // In constrictor, snakes grow every turn and do not lose health.
    // Otherwise the tail always drops; eating adds growth later on the new tail.
    if (state.constrictor != 0) {
      const int shift = snake.length < kMaxCells ? snake.length : (kMaxCells - 1);
      if (shift > 0) {
        std::memmove(snake.body + 1, snake.body, sizeof(SimPoint) * static_cast<std::size_t>(shift));
      }
      if (snake.length < kMaxCells) ++snake.length;
      snake.body[0] = SimPoint{static_cast<int8_t>(nx), static_cast<int8_t>(ny)};
    } else {
      if (snake.length > 1) {
        std::memmove(snake.body + 1, snake.body, sizeof(SimPoint) * static_cast<std::size_t>(snake.length - 1));
      }
      snake.body[0] = SimPoint{static_cast<int8_t>(nx), static_cast<int8_t>(ny)};
      snake.health = static_cast<int16_t>(snake.health - 1);
    }

    // Food on a hazard square cancels the hazard damage.
    if (nx >= 0 && ny >= 0 && nx < state.width && ny < state.height && sim_has_hazard(state, nx, ny) &&
        !sim_has_food(state, nx, ny)) {
      int health = static_cast<int>(snake.health) - state.hazard_damage;
      if (health < 0) health = 0;
      if (health > 100) health = 100;
      snake.health = static_cast<int16_t>(health);
    }
  }

  for (int word = 0; word < kBitWords; ++word) {
    uint64_t bits = state.food[word];
    while (bits != 0) {
      int bit = 0;
      uint64_t cursor = bits;
      while ((cursor & 1ULL) == 0) {
        cursor >>= 1;
        ++bit;
      }
      bits &= bits - 1;
      const int index = word * 64 + bit;
      bool eaten = false;
      for (int i = 0; i < state.snake_count; ++i) {
        SimSnake& snake = state.snakes[i];
        if (!snake.alive || snake.length <= 0) continue;
        const int x = snake.body[0].x;
        const int y = snake.body[0].y;
        if (x < 0 || y < 0 || x >= state.width || y >= state.height) continue;
        if (sim_index(state, x, y) != index) continue;
        grow(snake);
        snake.health = 100;
        eaten = true;
      }
      if (eaten) sim_set_bit(state.food, index, false);
    }
  }

  // Health and walls first, so a snake that starves or leaves the board does not body-block anyone.
  for (int i = 0; i < state.snake_count; ++i) {
    SimSnake& snake = state.snakes[i];
    if (!snake.alive) continue;
    if (snake.health <= 0) {
      snake.alive = 0;
      snake.cause = Cause::starvation;
      continue;
    }
    if (out_of_bounds(state, snake)) {
      snake.alive = 0;
      snake.cause = Cause::out_of_bounds;
    }
  }

  Cause pending[kMaxSnakes] = {};
  for (int i = 0; i < state.snake_count; ++i) {
    const SimSnake& snake = state.snakes[i];
    if (!snake.alive || snake.length <= 0) continue;
    const SimPoint head = snake.body[0];

    if (body_hit(snake, head)) {
      pending[i] = Cause::body;
      continue;
    }
    for (int other_index = 0; other_index < state.snake_count; ++other_index) {
      if (other_index == i || !state.snakes[other_index].alive) continue;
      if (state.squad_body_safe != 0 && snake.squad != 0 && snake.squad == state.snakes[other_index].squad) continue;
      if (body_hit(state.snakes[other_index], head)) {
        pending[i] = Cause::body;
        break;
      }
    }
    if (pending[i] != Cause::none) continue;

    for (int other_index = 0; other_index < state.snake_count; ++other_index) {
      if (other_index == i || !state.snakes[other_index].alive || state.snakes[other_index].length <= 0) continue;
      if (state.squad_body_safe != 0 && snake.squad != 0 && snake.squad == state.snakes[other_index].squad) continue;
      if (state.snakes[other_index].body[0] == head && snake.length <= state.snakes[other_index].length) {
        pending[i] = Cause::head_to_head;
        break;
      }
    }
  }

  for (int i = 0; i < state.snake_count; ++i) {
    if (pending[i] == Cause::none) continue;
    state.snakes[i].alive = 0;
    state.snakes[i].cause = pending[i];
  }
}

}  // namespace battlesnake
