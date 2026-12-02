#!/usr/bin/env python3
"""Run N local Battlesnake CLI games and report win rate."""

import argparse
import re
import subprocess
import sys


def parse_winner(output: str) -> str:
    match = re.search(r"was the winner", output)
    if match:
        for line in output.splitlines():
            if "was the winner" in line:
                return line.strip()
    if "draw" in output.lower():
        return "draw"
    return "unknown"


def main() -> int:
    parser = argparse.ArgumentParser(description="Run N Battlesnake CLI games and report win rate.")
    parser.add_argument("--games", type=int, default=20, help="Number of games to run (default: 20)")
    parser.add_argument("--name", default="MySnake", help="Name of your snake")
    parser.add_argument("--url", default="http://localhost:8080", help="URL of your snake")
    parser.add_argument("--opponent-name", default="Opponent", help="Name of the opponent snake")
    parser.add_argument("--opponent-url", default="http://localhost:8080", help="URL of the opponent snake")
    parser.add_argument("--width", type=int, default=11, help="Board width")
    parser.add_argument("--height", type=int, default=11, help="Board height")
    args = parser.parse_args()

    wins = 0
    losses = 0
    draws = 0

    for i in range(1, args.games + 1):
        cmd = [
            "battlesnake",
            "play",
            "-W",
            str(args.width),
            "-H",
            str(args.height),
            "--name",
            args.name,
            "--url",
            args.url,
            "--name",
            args.opponent_name,
            "--url",
            args.opponent_url,
        ]
        try:
            proc = subprocess.run(cmd, capture_output=True, text=True, check=False)
        except FileNotFoundError:
            print("error: 'battlesnake' CLI not found on PATH", file=sys.stderr)
            return 1

        combined = proc.stdout + "\n" + proc.stderr
        winner = parse_winner(combined)
        if args.name in winner and "was the winner" in winner:
            wins += 1
        elif args.opponent_name in winner and "was the winner" in winner:
            losses += 1
        else:
            draws += 1

        print(f"game {i}/{args.games}: {winner}")

    total = wins + losses + draws
    win_rate = (100.0 * wins / total) if total > 0 else 0.0
    print(f"\nResult: {wins}W-{losses}L-{draws}D ({win_rate:.1f}% win rate over {total} games)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
