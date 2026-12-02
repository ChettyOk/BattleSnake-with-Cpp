#include "search.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
  if (argc < 2) {
    std::cerr << "usage: replay <game.jsonl> [turn] [depth]" << std::endl;
    return 1;
  }

  const std::string path = argv[1];
  const int target_turn = argc >= 3 ? std::atoi(argv[2]) : -1;
  const int override_depth = argc >= 4 ? std::atoi(argv[3]) : -1;

  std::ifstream in(path);
  if (!in) {
    std::cerr << "could not open " << path << std::endl;
    return 1;
  }

  nlohmann::json selected;
  bool found = false;
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty()) continue;
    const auto parsed = nlohmann::json::parse(line, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) continue;
    const int turn = parsed.value("turn", 0);
    if (target_turn < 0 || turn == target_turn) {
      selected = parsed;
      found = true;
      if (target_turn >= 0) break;
    }
  }

  if (!found) {
    std::cerr << "turn not found in " << path << std::endl;
    return 1;
  }

  const battlesnake::GameState game = battlesnake::parse_state(selected);
  const auto started = std::chrono::steady_clock::now();
  const battlesnake::MoveChoice choice = battlesnake::select_move(game);
  const auto elapsed_us =
      std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count();

  std::cout << "turn=" << game.turn << " health=" << game.you.health << " length=" << game.you.length
            << " move=" << choice.move << " depth=" << choice.depth << " time_us=" << elapsed_us << std::endl;

  battlesnake::SimState sim;
  if (!battlesnake::load_sim(game, sim)) {
    std::cout << "sim_load=failed (fell back to heuristic)" << std::endl;
    return 0;
  }

  const int score_depth = override_depth > 0 ? override_depth : (choice.depth > 0 ? choice.depth : 1);
  const auto scores = battlesnake::score_moves(sim, score_depth);
  std::cout << "scores (depth=" << score_depth << "):" << std::endl;
  for (int i = 0; i < 4; ++i) {
    std::cout << "  " << battlesnake::kDirections[static_cast<std::size_t>(i)].name << ": "
              << scores[static_cast<std::size_t>(i)] << std::endl;
  }
  return 0;
}
