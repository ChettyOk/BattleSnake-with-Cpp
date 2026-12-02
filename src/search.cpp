#include "search.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace battlesnake {
namespace {

constexpr int kInf = 1000000000;
constexpr int kHungerHealth = 40;

int nearest_food(const SimState& state) {
  const SimSnake& me = state.snakes[state.you];
  if (me.length <= 0) return -1;
  const int width = state.width;
  const int cells = width * state.height;
  const int hx = me.body[0].x;
  const int hy = me.body[0].y;
  if (hx < 0 || hy < 0 || hx >= width || hy >= state.height) return -1;

  uint8_t blocked[kMaxCells];
  std::memset(blocked, 0, static_cast<std::size_t>(cells));
  for (int i = 0; i < state.snake_count; ++i) {
    const SimSnake& snake = state.snakes[i];
    if (!snake.alive) continue;
    for (int part = 0; part < snake.length; ++part) {
      const int x = snake.body[part].x;
      const int y = snake.body[part].y;
      if (x < 0 || y < 0 || x >= width || y >= state.height) continue;
      blocked[y * width + x] = 1;
    }
  }

  int16_t dist[kMaxCells];
  std::memset(dist, 0xFF, sizeof(int16_t) * static_cast<std::size_t>(cells));
  int qx[kMaxCells];
  int qy[kMaxCells];
  dist[hy * width + hx] = 0;
  qx[0] = hx;
  qy[0] = hy;
  int qn = 1;
  int read = 0;
  while (read < qn) {
    const int x = qx[read];
    const int y = qy[read];
    const int so_far = dist[y * width + x];
    ++read;
    for (int direction = 0; direction < 4; ++direction) {
      const int nx = x + kDx[direction];
      const int ny = y + kDy[direction];
      if (nx < 0 || ny < 0 || nx >= width || ny >= state.height) continue;
      const int index = ny * width + nx;
      if (blocked[index] != 0 || dist[index] != -1) continue;
      const int next = so_far + 1;
      if (sim_bit(state.food, index)) return next;
      dist[index] = static_cast<int16_t>(next);
      qx[qn] = nx;
      qy[qn] = ny;
      ++qn;
    }
  }
  return -1;
}

int evaluate(const SimState& state) {
  const SimSnake& me = state.snakes[state.you];
  if (!me.alive) return -1000000 + state.turn;

  int others = 0;
  int best_other = 0;
  for (int i = 0; i < state.snake_count; ++i) {
    if (i == state.you || !state.snakes[i].alive) continue;
    ++others;
    best_other = std::max(best_other, static_cast<int>(state.snakes[i].length));
  }

  int score = static_cast<int>(me.length) * 10 + static_cast<int>(me.health) / 5 - best_other * 8;
  if (me.health < kHungerHealth) {
    const int food_dist = nearest_food(state);
    score -= food_dist < 0 ? 300 : food_dist * 15;
  }
  if (others == 0) score += 1000000;
  return score;
}

int minimize(const SimState& state, int* chosen, int cursor, int depth);

int maximize(const SimState& state, int depth) {
  const SimSnake& me = state.snakes[state.you];
  if (!me.alive || depth <= 0) return evaluate(state);

  int best = -kInf;
  for (int direction = 0; direction < 4; ++direction) {
    int chosen[kMaxSnakes] = {};
    chosen[state.you] = direction;
    const int score = minimize(state, chosen, 0, depth);
    if (score > best) best = score;
  }
  return best;
}

int minimize(const SimState& state, int* chosen, int cursor, int depth) {
  while (cursor < state.snake_count && (cursor == state.you || !state.snakes[cursor].alive)) ++cursor;
  if (cursor == state.snake_count) {
    SimState next = state;
    step(next, chosen);
    return maximize(next, depth - 1);
  }

  int best = kInf;
  for (int direction = 0; direction < 4; ++direction) {
    chosen[cursor] = direction;
    const int score = minimize(state, chosen, cursor + 1, depth);
    if (score < best) best = score;
  }
  return best;
}

}  // namespace

int minimax_move(const SimState& state, int depth) {
  if (depth < 1 || state.you < 0 || state.you >= state.snake_count || !state.snakes[state.you].alive) return 0;

  int best = -kInf;
  int best_move = 0;
  for (int direction = 0; direction < 4; ++direction) {
    int chosen[kMaxSnakes] = {};
    chosen[state.you] = direction;
    const int score = minimize(state, chosen, 0, depth);
    if (score > best) {
      best = score;
      best_move = direction;
    }
  }
  return best_move;
}

}  // namespace battlesnake
