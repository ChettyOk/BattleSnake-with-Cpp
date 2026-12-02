#include "search.hpp"

#include "httplib.h"
#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {

// Edit these to customize the snake shown in the Battlesnake dashboard.
constexpr const char* kApiVersion = "1";
constexpr const char* kAuthor = "cheta";
constexpr const char* kColor = "#3DDC97";
constexpr const char* kHead = "monkey";
constexpr const char* kTail = "monkey";
constexpr const char* kVersion = "0.1.0";

nlohmann::json snake_info() {
  return {
      {"apiversion", kApiVersion},
      {"author", kAuthor},
      {"color", kColor},
      {"head", kHead},
      {"tail", kTail},
      {"version", kVersion},
  };
}

void log_event(const char* event, const std::string& body) {
  const auto state = nlohmann::json::parse(body, nullptr, false);
  if (state.is_discarded() || !state.contains("game") || !state["game"].is_object()) {
    std::cout << event << std::endl;
    return;
  }

  const std::string id = state["game"].value("id", "?");
  const int turn = state.value("turn", 0);
  std::cout << event << " game=" << id << " turn=" << turn << std::endl;
}

std::string safe_filename(const std::string& raw) {
  std::string out;
  out.reserve(raw.size());
  for (char c : raw) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_') {
      out.push_back(c);
    }
  }
  return out.empty() ? "unknown" : out;
}

void log_move_state(const nlohmann::json& request) {
  const char* enabled = std::getenv("LOG_GAMES");
  if (enabled == nullptr || enabled[0] != '1') return;
  std::string game_id = "unknown";
  if (request.contains("game") && request["game"].is_object()) {
    game_id = safe_filename(request["game"].value("id", std::string{"unknown"}));
  }
  const char* env_dir = std::getenv("LOG_DIR");
  const std::filesystem::path dir = (env_dir != nullptr && env_dir[0] != '\0') ? env_dir : "logs";
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  std::ofstream out(dir / (game_id + ".jsonl"), std::ios::app);
  if (out) out << request.dump() << '\n';
}

int port_from(int argc, char** argv) {
  int port = 8080;
  if (const char* env = std::getenv("PORT")) {
    if (env[0] != '\0') port = std::atoi(env);
  }
  if (argc > 1) port = std::atoi(argv[1]);
  return port;
}

}  // namespace

int main(int argc, char** argv) {
  const int port = port_from(argc, argv);

  httplib::Server server;

  // Snake customization. The engine calls this to paint the snake and check latency.
  server.Get("/", [](const httplib::Request&, httplib::Response& res) {
    res.set_content(snake_info().dump(), "application/json");
  });

  // Fired once when a game is about to start. The response is ignored.
  server.Post("/start", [](const httplib::Request& req, httplib::Response& res) {
    log_event("start", req.body);
    res.set_content("{}", "application/json");
  });

  // Fired every turn. Must answer within the game timeout (usually 500ms).
  server.Post("/move", [](const httplib::Request& req, httplib::Response& res) {
    const auto started = std::chrono::steady_clock::now();
    std::string move = "up";
    bool parsed = false;
    int turn = 0;
    int depth = 0;
    try {
      const auto request = nlohmann::json::parse(req.body);
      log_move_state(request);
      const battlesnake::GameState state = battlesnake::parse_state(request);
      parsed = true;
      turn = state.turn;
      const battlesnake::MoveChoice choice = battlesnake::select_move(state);
      move = choice.move;
      depth = choice.depth;
    } catch (const std::exception& ex) {
      std::cerr << "move error: " << ex.what() << std::endl;
    }

    const nlohmann::json body = {{"move", move}};
    res.set_content(body.dump(), "application/json");

    const auto elapsed = std::chrono::steady_clock::now() - started;
    const auto time_us = std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count();
    if (parsed) {
      std::cout << "turn=" << turn << " move=" << move << " time_us=" << time_us << " depth=" << depth << std::endl;
    } else {
      std::cout << "turn=? move=" << move << " time_us=" << time_us << std::endl;
    }
  });

  // Fired once when the game is over. The response is ignored.
  server.Post("/end", [](const httplib::Request& req, httplib::Response& res) {
    log_event("end", req.body);
    res.set_content("{}", "application/json");
  });

  std::cout << "Battlesnake listening on http://0.0.0.0:" << port << std::endl;
  if (!server.listen("0.0.0.0", port)) {
    std::cerr << "Failed to listen on port " << port << std::endl;
    return 1;
  }
  return 0;
}
