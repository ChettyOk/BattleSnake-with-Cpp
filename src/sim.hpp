#pragma once

#include "game.hpp"

#include <cstdint>
#include <cstring>

namespace battlesnake {

// 19 covers the standard Battlesnake board sizes. Larger boards are rejected.
inline constexpr int kMaxDim = 19;
inline constexpr int kMaxCells = kMaxDim * kMaxDim;
inline constexpr int kMaxSnakes = 8;
inline constexpr int kBitWords = (kMaxCells + 63) / 64;

struct SimPoint {
  int8_t x = 0;
  int8_t y = 0;

  bool operator==(SimPoint other) const { return x == other.x && y == other.y; }
};

// Same order as kDirections: up, down, left, right.
inline constexpr int kDx[4] = {0, 0, -1, 1};
inline constexpr int kDy[4] = {1, -1, 0, 0};

enum class Cause : int8_t {
  none = 0,
  out_of_bounds,
  starvation,
  body,
  head_to_head,
};

// Head is body[0]. Only the first `length` points are live.
struct SimSnake {
  int16_t health = 0;
  int16_t length = 0;
  int8_t alive = 0;
  int8_t squad = 0;
  Cause cause = Cause::none;
  SimPoint body[kMaxCells];
};

// Fixed arrays only. A copy does not allocate and skips unused body slots.
struct SimState {
  int8_t width = 0;
  int8_t height = 0;
  int8_t snake_count = 0;
  int8_t you = 0;
  int16_t turn = 0;
  int16_t hazard_damage = 0;
  uint8_t wrapped = 0;
  uint8_t constrictor = 0;
  uint8_t squad_body_safe = 0;
  uint64_t food[kBitWords]{};
  uint64_t hazard[kBitWords]{};
  SimSnake snakes[kMaxSnakes];

  SimState() = default;
  SimState(const SimState& other) { copy_from(other); }
  SimState& operator=(const SimState& other) {
    if (this != &other) copy_from(other);
    return *this;
  }

  void copy_from(const SimState& other) {
    width = other.width;
    height = other.height;
    snake_count = other.snake_count;
    you = other.you;
    turn = other.turn;
    hazard_damage = other.hazard_damage;
    wrapped = other.wrapped;
    constrictor = other.constrictor;
    squad_body_safe = other.squad_body_safe;
    std::memcpy(food, other.food, sizeof(food));
    std::memcpy(hazard, other.hazard, sizeof(hazard));
    for (int i = 0; i < other.snake_count; ++i) {
      const SimSnake& from = other.snakes[i];
      SimSnake& to = snakes[i];
      to.health = from.health;
      to.length = from.length;
      to.alive = from.alive;
      to.squad = from.squad;
      to.cause = from.cause;
      if (from.length > 0) {
        std::memcpy(to.body, from.body, sizeof(SimPoint) * static_cast<std::size_t>(from.length));
      }
    }
  }
};

inline bool sim_bit(const uint64_t* words, int index) {
  return ((words[index >> 6] >> (index & 63)) & 1ULL) != 0;
}

inline void sim_set_bit(uint64_t* words, int index, bool on) {
  const uint64_t mask = 1ULL << (index & 63);
  if (on) {
    words[index >> 6] |= mask;
  } else {
    words[index >> 6] &= ~mask;
  }
}

inline int sim_index(const SimState& state, int x, int y) { return y * state.width + x; }

// Step one square in `direction`. Wraps around edges when `state.wrapped` is set.
// Returns false if the destination is out of bounds.
inline bool sim_step_point(const SimState& state, int x, int y, int direction, int& nx, int& ny) {
  nx = x + kDx[direction];
  ny = y + kDy[direction];
  if (state.wrapped != 0) {
    if (nx < 0) nx += state.width;
    else if (nx >= state.width) nx -= state.width;
    if (ny < 0) ny += state.height;
    else if (ny >= state.height) ny -= state.height;
    return true;
  }
  return nx >= 0 && ny >= 0 && nx < state.width && ny < state.height;
}

inline bool sim_has_food(const SimState& state, int x, int y) {
  if (x < 0 || y < 0 || x >= state.width || y >= state.height) return false;
  return sim_bit(state.food, sim_index(state, x, y));
}

inline bool sim_has_hazard(const SimState& state, int x, int y) {
  if (x < 0 || y < 0 || x >= state.width || y >= state.height) return false;
  return sim_bit(state.hazard, sim_index(state, x, y));
}

// False when the board is larger than the fixed arrays or a snake does not fit.
bool load_sim(const GameState& game, SimState& out);

// One simultaneous turn. `moves` is one direction index per snake.
// Order matches standard rules: move, lose 1 health, hazard damage, feed, then eliminate.
void step(SimState& state, const int* moves);

}  // namespace battlesnake
