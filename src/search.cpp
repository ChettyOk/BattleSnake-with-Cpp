#include "search.hpp"

#include "snake.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace battlesnake {
namespace {

constexpr int kInf = 1000000000;
constexpr int kWinScore = 1000000;
constexpr int kLossScore = -1000000;
constexpr int kTTSize = 1 << 16;
constexpr int kTTMask = kTTSize - 1;

struct TTEntry {
  uint64_t key = 0;
  int32_t score = 0;
  int8_t depth = -1;
  uint8_t flag = 0;  // 0 empty, 1 exact, 2 lower, 3 upper
};

inline uint64_t mix64(uint64_t x) {
  x ^= x >> 30;
  x *= 0xbf58476d1ce4e5b9ULL;
  x ^= x >> 27;
  x *= 0x94d049bb133111ebULL;
  x ^= x >> 31;
  return x;
}

uint64_t hash_state(const SimState& state) {
  uint64_t h = mix64(static_cast<uint64_t>(state.you) ^ (static_cast<uint64_t>(state.width) << 8) ^
                     (static_cast<uint64_t>(state.height) << 16));
  for (int w = 0; w < kBitWords; ++w) {
    if (state.food[w] != 0) h ^= mix64(state.food[w] ^ (static_cast<uint64_t>(w + 1) * 0x9e3779b97f4a7c15ULL));
  }
  for (int i = 0; i < state.snake_count; ++i) {
    const SimSnake& s = state.snakes[i];
    if (!s.alive || s.length <= 0) continue;
    uint64_t sh = static_cast<uint64_t>(i + 1) << 48;
    sh ^= static_cast<uint64_t>(s.length) << 32;
    sh ^= static_cast<uint64_t>(s.health / 10) << 16;
    h ^= mix64(sh);
    for (int p = 0; p < s.length; ++p) {
      const uint64_t pt = (static_cast<uint64_t>(i + 1) << 24) ^ (static_cast<uint64_t>(p) << 12) ^
                          (static_cast<uint64_t>(static_cast<uint8_t>(s.body[p].x)) << 6) ^
                          static_cast<uint64_t>(static_cast<uint8_t>(s.body[p].y));
      h ^= mix64(pt);
    }
  }
  return h;
}

// True if we can reach our own tail cell through open squares.
bool can_reach_own_tail(const SimState& state) {
  const SimSnake& me = state.snakes[state.you];
  if (me.length < 4) return true;
  const int width = state.width;
  const int cells = width * state.height;
  const int hx = me.body[0].x;
  const int hy = me.body[0].y;
  const int tx = me.body[me.length - 1].x;
  const int ty = me.body[me.length - 1].y;
  if (hx < 0 || hy < 0 || hx >= width || hy >= state.height) return false;
  if (tx < 0 || ty < 0 || tx >= width || ty >= state.height) return false;

  uint8_t blocked[kMaxCells];
  std::memset(blocked, 0, static_cast<std::size_t>(cells));
  for (int i = 0; i < state.snake_count; ++i) {
    const SimSnake& snake = state.snakes[i];
    if (!snake.alive) continue;
    if (i != state.you && state.squad_body_safe != 0 && me.squad != 0 && me.squad == snake.squad) continue;
    for (int part = 0; part < snake.length; ++part) {
      const int x = snake.body[part].x;
      const int y = snake.body[part].y;
      if (x < 0 || y < 0 || x >= width || y >= state.height) continue;
      blocked[y * width + x] = 1;
    }
  }
  const int target = ty * width + tx;
  blocked[target] = 0;

  uint8_t seen[kMaxCells];
  std::memset(seen, 0, static_cast<std::size_t>(cells));
  int qx[kMaxCells];
  int qy[kMaxCells];
  seen[hy * width + hx] = 1;
  qx[0] = hx;
  qy[0] = hy;
  int qn = 1;
  int read = 0;
  while (read < qn) {
    const int x = qx[read];
    const int y = qy[read];
    ++read;
    for (int direction = 0; direction < 4; ++direction) {
      int nx = 0;
      int ny = 0;
      if (!sim_step_point(state, x, y, direction, nx, ny)) continue;
      const int index = ny * width + nx;
      if (index == target) return true;
      if (blocked[index] != 0 || seen[index] != 0) continue;
      seen[index] = 1;
      qx[qn] = nx;
      qy[qn] = ny;
      ++qn;
    }
  }
  return false;
}

// Solo games keep going with one snake. A multi-snake game ends when the others are gone.
bool won_game(const SimState& state) {
  if (state.snake_count <= 1) return false;
  for (int i = 0; i < state.snake_count; ++i) {
    if (i != state.you && state.snakes[i].alive) return false;
  }
  return true;
}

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
      int nx = 0;
      int ny = 0;
      if (!sim_step_point(state, x, y, direction, nx, ny)) continue;
      const int index = ny * width + nx;
      if (blocked[index] != 0 || dist[index] != -1) continue;
      const int next = so_far + 1;
      if (sim_bit(state.food, index)) return next;
      // Avoid routing through lethal hazards when searching for food.
      if (state.hazard_damage > 0 && sim_bit(state.hazard, index) && me.health <= state.hazard_damage + next) continue;
      dist[index] = static_cast<int16_t>(next);
      qx[qn] = nx;
      qy[qn] = ny;
      ++qn;
    }
  }
  return -1;
}

// Cells we reach strictly before any opponent, minus cells an opponent reaches strictly first.
int voronoi_territory(const SimState& state) {
  const SimSnake& me = state.snakes[state.you];
  if (me.length <= 0) return 0;
  const int width = state.width;
  const int cells = width * state.height;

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

  auto bfs_from = [&](int16_t* dist, bool own) {
    std::memset(dist, 0xFF, sizeof(int16_t) * static_cast<std::size_t>(cells));
    int qx[kMaxCells];
    int qy[kMaxCells];
    int qn = 0;
    for (int i = 0; i < state.snake_count; ++i) {
      if ((i == state.you) != own) continue;
      const SimSnake& snake = state.snakes[i];
      if (!snake.alive || snake.length <= 0) continue;
      const int hx = snake.body[0].x;
      const int hy = snake.body[0].y;
      if (hx < 0 || hy < 0 || hx >= width || hy >= state.height) continue;
      const int index = hy * width + hx;
      if (dist[index] == 0) continue;
      dist[index] = 0;
      qx[qn] = hx;
      qy[qn] = hy;
      ++qn;
    }
    int read = 0;
    while (read < qn) {
      const int x = qx[read];
      const int y = qy[read];
      const int next = dist[y * width + x] + 1;
      ++read;
      for (int direction = 0; direction < 4; ++direction) {
        int nx = 0;
        int ny = 0;
        if (!sim_step_point(state, x, y, direction, nx, ny)) continue;
        const int index = ny * width + nx;
        if (blocked[index] != 0 || dist[index] != -1) continue;
        dist[index] = static_cast<int16_t>(next);
        qx[qn] = nx;
        qy[qn] = ny;
        ++qn;
      }
    }
  };

  int16_t my_dist[kMaxCells];
  int16_t opp_dist[kMaxCells];
  bfs_from(my_dist, true);
  bfs_from(opp_dist, false);

  int mine = 0;
  int theirs = 0;
  for (int i = 0; i < cells; ++i) {
    if (blocked[i] != 0) continue;
    const int d_me = my_dist[i];
    const int d_opp = opp_dist[i];
    if (d_me >= 0 && (d_opp < 0 || d_me < d_opp)) {
      ++mine;
    } else if (d_opp >= 0 && (d_me < 0 || d_opp < d_me)) {
      ++theirs;
    }
  }
  return mine - theirs;
}

int evaluate(const SimState& state, const EvalWeights& weights) {
  const SimSnake& me = state.snakes[state.you];
  // Later losses hurt less, and earlier wins score higher. Neither can overlap a living game.
  if (!me.alive) return kLossScore + state.turn;
  if (won_game(state)) return kWinScore - state.turn;

  if (state.constrictor != 0) {
    // No food and snakes keep growing: Voronoi space is everything.
    int score = voronoi_territory(state) * weights.voronoi * 4;
    if (state.wrapped == 0 && me.length > 0) {
      const int hx = me.body[0].x;
      const int hy = me.body[0].y;
      const bool on_x_wall = hx <= 0 || hx >= state.width - 1;
      const bool on_y_wall = hy <= 0 || hy >= state.height - 1;
      if (on_x_wall && on_y_wall) score -= weights.corner_penalty;
      else if (on_x_wall || on_y_wall) score -= weights.wall_penalty;
    }
    return score;
  }

  int best_other = 0;
  for (int i = 0; i < state.snake_count; ++i) {
    if (i == state.you || !state.snakes[i].alive) continue;
    best_other = std::max(best_other, static_cast<int>(state.snakes[i].length));
  }

  const int length_diff = static_cast<int>(me.length) - best_other;
  const int health_term = weights.health_div > 0 ? static_cast<int>(me.health) / weights.health_div : 0;
  int score = length_diff * weights.length_diff + health_term;
  if (state.hazard_damage > 0 && me.length > 0 && sim_has_hazard(state, me.body[0].x, me.body[0].y)) {
    score -= weights.hazard_penalty;
  }
  score += voronoi_territory(state) * weights.voronoi;
  if (weights.trapped_tail_penalty > 0 && !can_reach_own_tail(state)) {
    score -= weights.trapped_tail_penalty;
  }
  if (state.turn < weights.early_game_turn && me.length > 0) {
    const int cx = state.width / 2;
    const int cy = state.height / 2;
    const int center_dist = std::abs(static_cast<int>(me.body[0].x) - cx) + std::abs(static_cast<int>(me.body[0].y) - cy);
    score += (cx + cy - center_dist) * weights.center_bonus;
  }
  if (state.wrapped == 0 && me.length > 0) {
    const int hx = me.body[0].x;
    const int hy = me.body[0].y;
    bool opponent_close = false;
    for (int i = 0; i < state.snake_count; ++i) {
      if (i == state.you || !state.snakes[i].alive || state.snakes[i].length <= 0) continue;
      const int dist =
          std::abs(hx - static_cast<int>(state.snakes[i].body[0].x)) + std::abs(hy - static_cast<int>(state.snakes[i].body[0].y));
      if (dist <= weights.close_opponent_dist) {
        opponent_close = true;
        break;
      }
    }
    if (opponent_close) {
      const bool on_x_wall = hx <= 0 || hx >= state.width - 1;
      const bool on_y_wall = hy <= 0 || hy >= state.height - 1;
      if (on_x_wall && on_y_wall) {
        score -= weights.corner_penalty;
      } else if (on_x_wall || on_y_wall) {
        score -= weights.wall_penalty;
      }
    }
  }
  const int hunger = std::max(0, 100 - static_cast<int>(me.health));
  if (hunger > 0) {
    const int food_dist = nearest_food(state);
    if (food_dist >= 0) {
      score -= (food_dist * hunger * weights.hunger_food_weight) / 100;
    }
    if (me.health < weights.hunger_health) {
      if (food_dist < 0 || food_dist >= me.health) {
        score -= weights.starve_penalty;
      } else if (food_dist > me.health / 2) {
        score -= (food_dist - me.health / 2) * weights.far_food_penalty;
      }
    }
  }
  return score;
}

struct SearchLimit {
  std::chrono::steady_clock::time_point deadline{};
  int nodes = 0;
  bool expired = false;

  bool out_of_time() {
    if (expired) return true;
    if ((++nodes & 63) != 0) return false;
    if (std::chrono::steady_clock::now() >= deadline) expired = true;
    return expired;
  }
};

struct Scored {
  int score = 0;
  bool ok = true;
};

// Segments that are still occupied after this snake moves. A normal tail drops.
int segments_that_remain(const SimState& state, const SimSnake& snake) {
  if (state.constrictor != 0) return snake.length;
  if (snake.length <= 1) return 0;
  if (snake.body[snake.length - 1] == snake.body[snake.length - 2]) return snake.length;
  return snake.length - 1;
}

// Starvation and walls are removed before body collision, so they do not block anyone.
bool dies_before_collision(const SimState& state, const SimSnake& snake, int direction) {
  int x = 0;
  int y = 0;
  if (!sim_step_point(state, snake.body[0].x, snake.body[0].y, direction, x, y)) return true;
  if (state.constrictor != 0) return false;
  if (sim_has_food(state, x, y)) return false;
  int health = static_cast<int>(snake.health) - 1;
  if (sim_has_hazard(state, x, y)) health -= state.hazard_damage;
  return health <= 0;
}

bool can_die_before_collision(const SimState& state, int index) {
  const SimSnake& snake = state.snakes[index];
  for (int direction = 0; direction < 4; ++direction) {
    if (dies_before_collision(state, snake, direction)) return true;
  }
  return false;
}

// True when `index` still covers (x, y) after it moves `direction`, ignoring its new head.
bool covers_after_move(const SimState& state, int index, int direction, int x, int y) {
  if (dies_before_collision(state, state.snakes[index], direction)) return false;
  const SimSnake& snake = state.snakes[index];
  const int kept = segments_that_remain(state, snake);
  for (int part = 0; part < kept; ++part) {
    if (snake.body[part].x == x && snake.body[part].y == y) return true;
  }
  return false;
}

// Dies no matter what the snakes who have not moved yet decide to do.
bool obvious_suicide(const SimState& state, int index, int direction, const int* chosen, int cursor) {
  const SimSnake& snake = state.snakes[index];
  if (snake.length <= 0) return true;
  int x = 0;
  int y = 0;
  if (!sim_step_point(state, snake.body[0].x, snake.body[0].y, direction, x, y)) return true;
  if (dies_before_collision(state, snake, direction)) return true;

  const int own_kept = segments_that_remain(state, snake);
  for (int part = 0; part < own_kept; ++part) {
    if (snake.body[part].x == x && snake.body[part].y == y) return true;
  }

  for (int other = 0; other < state.snake_count; ++other) {
    if (other == index || !state.snakes[other].alive || state.snakes[other].length <= 0) continue;
    if (state.squad_body_safe != 0 && snake.squad != 0 && snake.squad == state.snakes[other].squad) continue;
    if (other == state.you || other < cursor) {
      if (covers_after_move(state, other, chosen[other], x, y)) return true;
      continue;
    }
    if (can_die_before_collision(state, other)) continue;
    const SimSnake& them = state.snakes[other];
    const int kept = segments_that_remain(state, them);
    for (int part = 0; part < kept; ++part) {
      if (them.body[part].x == x && them.body[part].y == y) return true;
    }
  }
  return false;
}

Scored minimize(const SimState& state, int* chosen, int cursor, int depth, SearchLimit* limit, int alpha, int beta,
                const EvalWeights& weights, TTEntry* tt);

// We raise the score. Opponents lower it. A line outside [alpha, beta] cannot change the result.
Scored maximize(const SimState& state, int depth, SearchLimit* limit, int alpha, int beta, const EvalWeights& weights,
                TTEntry* tt) {
  if (limit != nullptr && limit->out_of_time()) return {0, false};
  const SimSnake& me = state.snakes[state.you];
  if (!me.alive || won_game(state) || depth <= 0) return {evaluate(state, weights), true};

  const int orig_alpha = alpha;
  uint64_t key = 0;
  if (tt != nullptr) {
    key = hash_state(state);
    const TTEntry& entry = tt[key & kTTMask];
    if (entry.flag != 0 && entry.key == key && entry.depth >= depth) {
      if (entry.flag == 1) return {entry.score, true};
      if (entry.flag == 2 && entry.score >= beta) return {entry.score, true};
      if (entry.flag == 3 && entry.score <= alpha) return {entry.score, true};
    }
  }

  int best = -kInf;
  for (int direction = 0; direction < 4; ++direction) {
    int chosen[kMaxSnakes] = {};
    chosen[state.you] = direction;
    const Scored reply = minimize(state, chosen, 0, depth, limit, alpha, beta, weights, tt);
    if (!reply.ok) return reply;
    if (reply.score > best) best = reply.score;
    if (best >= beta) break;
    if (best > alpha) alpha = best;
  }

  if (tt != nullptr) {
    TTEntry& entry = tt[key & kTTMask];
    entry.key = key;
    entry.score = best;
    entry.depth = static_cast<int8_t>(depth);
    if (best <= orig_alpha) entry.flag = 3;
    else if (best >= beta) entry.flag = 2;
    else entry.flag = 1;
  }
  return {best, true};
}

Scored minimize(const SimState& state, int* chosen, int cursor, int depth, SearchLimit* limit, int alpha, int beta,
                const EvalWeights& weights, TTEntry* tt) {
  if (limit != nullptr && limit->out_of_time()) return {0, false};
  while (cursor < state.snake_count && (cursor == state.you || !state.snakes[cursor].alive)) ++cursor;
  if (cursor == state.snake_count) {
    SimState next = state;
    step(next, chosen);
    return maximize(next, depth - 1, limit, alpha, beta, weights, tt);
  }

  int options[4];
  int option_count = 0;
  for (int direction = 0; direction < 4; ++direction) {
    if (!obvious_suicide(state, cursor, direction, chosen, cursor)) options[option_count++] = direction;
  }
  // A trapped snake still has to move. Try every fatal move so the death is real.
  if (option_count == 0) {
    for (int direction = 0; direction < 4; ++direction) options[option_count++] = direction;
  }

  // In 4+ snake games, cap distant opponents to 2 replies so search reaches deeper plies.
  if (option_count > 2 && state.snake_count >= 4) {
    int alive_opponents = 0;
    for (int i = 0; i < state.snake_count; ++i) {
      if (i != state.you && state.snakes[i].alive) ++alive_opponents;
    }
    if (alive_opponents >= 3 && state.snakes[state.you].length > 0 && state.snakes[cursor].length > 0) {
      const int dist = std::abs(static_cast<int>(state.snakes[state.you].body[0].x) -
                                static_cast<int>(state.snakes[cursor].body[0].x)) +
                       std::abs(static_cast<int>(state.snakes[state.you].body[0].y) -
                                static_cast<int>(state.snakes[cursor].body[0].y));
      if (dist > 4) option_count = 2;
    }
  }

  int best = kInf;
  for (int i = 0; i < option_count; ++i) {
    chosen[cursor] = options[i];
    const Scored reply = minimize(state, chosen, cursor + 1, depth, limit, alpha, beta, weights, tt);
    if (!reply.ok) return reply;
    if (reply.score < best) best = reply.score;
    if (best <= alpha) return {best, true};
    if (best < beta) beta = best;
  }
  return {best, true};
}

// One depth. False when the clock runs out before every reply is scored.
// `preferred` is tried first. An equal score still keeps the earlier direction.
bool search_depth(const SimState& state, int depth, SearchLimit* limit, int preferred, const EvalWeights& weights,
                  TTEntry* tt, int& move) {
  int order[4];
  int count = 0;
  if (preferred >= 0 && preferred < 4) order[count++] = preferred;
  for (int direction = 0; direction < 4; ++direction) {
    if (direction == preferred) continue;
    order[count++] = direction;
  }

  int best = -kInf;
  int best_move = 4;
  // Keep an equal score exact so the earlier direction still wins a tie.
  int alpha = -kInf;
  for (int i = 0; i < count; ++i) {
    const int direction = order[i];
    int chosen[kMaxSnakes] = {};
    chosen[state.you] = direction;
    const Scored reply = minimize(state, chosen, 0, depth, limit, alpha, kInf, weights, tt);
    if (!reply.ok) return false;
    if (reply.score > best || (reply.score == best && direction < best_move)) {
      best = reply.score;
      best_move = direction;
      alpha = best - 1;
    }
  }
  move = best_move;
  return true;
}

}  // namespace

EvalWeights solo_weights() {
  EvalWeights w;
  w.voronoi = 4;
  w.hunger_food_weight = 25;
  w.center_bonus = 1;
  w.wall_penalty = 0;
  w.corner_penalty = 0;
  return w;
}

EvalWeights duel_weights() {
  EvalWeights w;
  w.length_diff = 28;
  w.voronoi = 5;
  w.wall_penalty = 18;
  w.corner_penalty = 40;
  return w;
}

int minimax_move(const SimState& state, int depth, const EvalWeights& weights) {
  if (depth < 1 || state.you < 0 || state.you >= state.snake_count || !state.snakes[state.you].alive) return 0;

  int best_move = 0;
  if (!search_depth(state, depth, nullptr, -1, weights, nullptr, best_move)) return 0;
  return best_move;
}

Deepening iterative_deepening(const SimState& state, int budget_ms, const EvalWeights& weights) {
  Deepening result;
  if (state.you < 0 || state.you >= state.snake_count || !state.snakes[state.you].alive) return result;

  if (budget_ms < 1) budget_ms = 1;
  if (budget_ms > 300) budget_ms = 300;

  int alive_snakes = 0;
  for (int i = 0; i < state.snake_count; ++i) {
    if (state.snakes[i].alive) ++alive_snakes;
  }
  const int max_depth = (alive_snakes <= 2) ? 20 : 16;

  thread_local TTEntry tt[kTTSize];
  std::memset(tt, 0, sizeof(tt));

  SearchLimit limit;
  limit.deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(budget_ms);
  int preferred = -1;
  for (int depth = 1; depth <= max_depth; ++depth) {
    if (depth > 1 && std::chrono::steady_clock::now() >= limit.deadline) break;
    int move = 0;
    if (!search_depth(state, depth, &limit, preferred, weights, tt, move)) break;
    result.move = move;
    result.depth = depth;
    preferred = move;
  }
  return result;
}

MoveChoice select_move(const GameState& game) {
  SimState sim;
  if (!load_sim(game, sim)) {
    MoveChoice choice;
    choice.move = choose_move(game);
    return choice;
  }
  int alive_snakes = 0;
  for (int i = 0; i < sim.snake_count; ++i) {
    if (sim.snakes[i].alive) ++alive_snakes;
  }
  const EvalWeights weights =
      (alive_snakes <= 1) ? solo_weights() : (alive_snakes == 2 ? duel_weights() : EvalWeights{});
  return select_move(game, weights);
}

MoveChoice select_move(const GameState& game, const EvalWeights& weights) {
  MoveChoice choice;
  choice.move = choose_move(game);

  SimState sim;
  if (!load_sim(game, sim)) return choice;

  const Deepening searched =
      iterative_deepening(sim, search_budget_ms(game.timeout_ms, game.width, game.height), weights);
  if (searched.depth < 1 || searched.move < 0 || searched.move > 3) return choice;

  choice.move = kDirections[static_cast<std::size_t>(searched.move)].name;
  choice.depth = searched.depth;
  return choice;
}

std::array<int, 4> score_moves(const SimState& state, int depth, const EvalWeights& weights) {
  std::array<int, 4> scores = {-kInf, -kInf, -kInf, -kInf};
  if (depth < 1 || state.you < 0 || state.you >= state.snake_count || !state.snakes[state.you].alive) return scores;
  for (int direction = 0; direction < 4; ++direction) {
    int chosen[kMaxSnakes] = {};
    chosen[state.you] = direction;
    const Scored reply = minimize(state, chosen, 0, depth, nullptr, -kInf, kInf, weights, nullptr);
    scores[static_cast<std::size_t>(direction)] = reply.score;
  }
  return scores;
}

}  // namespace battlesnake
