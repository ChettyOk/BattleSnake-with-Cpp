# Battlesnake

A C++ Battlesnake server. The game engine calls this process over HTTP. See the [Battlesnake API docs](https://docs.battlesnake.com/api) for the request and response shapes.

## Customization

Customization code is in `src/main.cpp`, in the constants at the top of the file and in `snake_info()`.

Customizations are returned by calling the root URL of your server (`GET /`). That response sets the author, color, head, and tail shown on the board.

```json
{
  "apiversion": "1",
  "author": "cheta",
  "color": "#3DDC97",
  "head": "monkey",
  "tail": "monkey",
  "version": "0.1.0"
}
```

Change `kAuthor` to your Battlesnake username. `kColor` is a `#` followed by six hex digits. Head and tail names are listed in the [customization guide](https://docs.battlesnake.com/guides/customizations). Rebuild and restart the server after editing them, then open the root URL again to confirm the new values.

Move selection lives in `src/search.cpp` (`select_move`). It searches, and uses `choose_move` in `src/snake.cpp` when that search cannot finish. `POST /move` returns `{"move": "up"}`, `"down"`, `"left"`, or `"right"`.

## Run

Requires CMake and a C++17 compiler. cpp-httplib and nlohmann/json are already in `third_party/`.

```sh
cmake -S . -B build
cmake --build build
./build/battlesnake
```

The server listens on port 8080. Pass another port as an argument, or set `PORT`.

Open [http://localhost:8080](http://localhost:8080). You should see the customization JSON above.

## Play

Deploy to [Fly.io](https://fly.io) for low-latency competition hosting (recommended over `ngrok`):

```sh
fly launch --no-deploy   # pick a unique app name in fly.toml if needed
fly deploy
```

Or run the Docker container anywhere:

```sh
docker build -t battlesnake .
docker run -p 8080:8080 battlesnake
```

Register your deployed root URL (e.g. `https://<your-app>.fly.dev`) on [play.battlesnake.com](https://play.battlesnake.com/account/battlesnakes).

To play on this machine without deploying, use the [Battlesnake CLI](https://github.com/BattlesnakeOfficial/rules/tree/main/cli):

```sh
battlesnake play -W 11 -H 11 --name 'My Snake' --url http://localhost:8080 -g solo --browser
```

## Testing and Tooling

Run all unit tests (rule simulation, flood fill, Voronoi, head-to-head):

```sh
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

Set `LOG_GAMES=1` when running the server to log every `POST /move` request to `logs/<game_id>.jsonl` (override directory with `LOG_DIR`; off by default in production to avoid disk I/O). Replay any saved turn locally and inspect per-move scores:

```sh
./build/replay logs/<game_id>.jsonl <turn>
```

Run N local CLI self-play games and print the win rate:

```sh
python3 scripts/self_play.py --games 20 --url http://localhost:8080 --opponent-url http://localhost:8080
```

### Death Review

After each loss on the leaderboard:
1. Open `logs/<game_id>.jsonl` and find the fatal turn.
2. Run `./build/replay logs/<game_id>.jsonl <turn>` to see the chosen move, depth, time, and per-move scores.
3. Add a regression test in `src/search_test.cpp` (or `src/sim_test.cpp`) and fix the root cause before the next match.
