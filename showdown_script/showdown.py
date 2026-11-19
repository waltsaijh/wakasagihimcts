# !/usr/bin/env python
import subprocess
import multiprocessing
import argparse
import sys
import re
import os
import select
import time
import math
import resource
import traceback
from pathlib import Path

def play_one_game(args):
    (
        referee_path,
        agent1_path,
        agent2_path,
        show_detail,
        game_id,
        time_per_move,
        fen,
    ) = args

    referee_path = Path(referee_path)
    agent1_path = Path(agent1_path)
    agent2_path = Path(agent2_path)

    if not agent1_path.is_absolute():
        agent1_path = Path.cwd() / agent1_path
    if not agent2_path.is_absolute():
        agent2_path = Path.cwd() / agent2_path
    if not referee_path.is_absolute():
        referee_path = Path.cwd() / referee_path

    stdout_buffers = {}

    def readline(proc, timeout=5):
        fd = proc.stdout.fileno()
        buf = stdout_buffers.get(fd, b"")
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if b"\n" in buf:
                line, stdout_buffers[fd] = buf.split(b"\n", 1)
                return line.decode().rstrip("\r"), max(0, end - time.monotonic())
            ready, _, _ = select.select([fd], [], [], max(0, end - time.monotonic()))
            if not ready:
                break
            chunk = os.read(fd, 4096)
            if not chunk:
                break
            buf += chunk

        stdout_buffers[fd] = buf
        return None, 0

    def set_limit():
        limit = 400 * 1024 * 1024
        resource.setrlimit(resource.RLIMIT_AS, (limit, limit))

    ref = a1 = a2 = None
    try:
        ref = subprocess.Popen(
            [str(referee_path)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            text=True,
        )
        a1 = subprocess.Popen(
            [str(agent1_path)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            text=True,
            preexec_fn=set_limit,
            bufsize=0,
        )
        a2 = subprocess.Popen(
            [str(agent2_path)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            text=True,
            preexec_fn=set_limit,
            bufsize=0,
        )

        move_time_ms = round(time_per_move * 1000)

        if game_id % 2 == 1:
            red, black = a1, a2
            red_str, black_str = "Agent 1", "Agent 2"
        else:
            red, black = a2, a1
            red_str, black_str = "Agent 2", "Agent 1"

        ref.stdin.write(f"START 2 {fen}\n")
        ref.stdin.flush()

        last_color = "b"

        while True:
            msg, _ = readline(ref, timeout=1)
            if msg is None or msg.startswith("ERR"):
                break

            ref.stdin.write("STATE\n")
            ref.stdin.flush()
            status, _ = readline(ref, timeout=1)

            if status == "IN-PLAY":
                _ = readline(ref, timeout=1)  # remove IN-PLAY\n\n 
                board, _ = readline(ref, timeout=1)  # pos->toFEN()
                bag, _ = readline(ref, timeout=1)  # bag
                draw_count, _ = readline(ref, timeout=1)  # drawCounter
                ok, _ = readline(ref, timeout=1)  # OK

                tokens = board.split() if board else []
                if (len(tokens) != 2 or tokens[1] not in ("r", "b")
                        or draw_count is None or not draw_count.isdecimal() or ok != "OK"):
                    if show_detail:
                        print(f"Game #{game_id}: Invalid referee state: {board!r}, draw count={draw_count!r}, {ok!r}")
                    return "referee_error", "e"

                current_color = tokens[1]

            elif status in ("RED WINS", "BLACK WINS", "DRAW"):
                reason, _ = readline(ref, timeout=1)  # wc.to_string()
                board, _ = readline(ref, timeout=1)  # pos->toFEN()
                bag, _ = readline(ref, timeout=1)  # bag
                draw_count, _ = readline(ref, timeout=1)  # drawCounter
                ok, _ = readline(ref, timeout=1)  # OK

                if show_detail:
                    if status == "RED WINS":
                        print(
                            f"Game #{game_id}: \033[1;31m{red_str}\033[0m won by {reason}"
                        )
                    elif status == "BLACK WINS":
                        print(
                            f"Game #{game_id}: \033[1;30m{black_str}\033[0m won by {reason}"
                        )
                    else:
                        print(
                            f"Game #{game_id}: \033[1;32mdrawn\033[0m by {reason}"
                        )

                if status == "RED WINS":
                    return red_str, "r"
                elif status == "BLACK WINS":
                    return black_str, "b"
                else:
                    return "draw", "d"
            else:
                break

            if current_color == last_color:
                if game_id % 2 == 0:
                    red, black = a1, a2
                    red_str, black_str = "Agent 1", "Agent 2"
                else:
                    red, black = a2, a1
                    red_str, black_str = "Agent 2", "Agent 1"

            last_color = current_color

            to_play = red if current_color == "r" else black
            not_to_play = black if current_color == "r" else red

            if to_play.poll() is not None:
                if show_detail:
                    print(
                        f"Game #{game_id}: {red_str if current_color == 'r' else black_str} terminated unexpectedly."
                    )
                return (
                    (black_str, "b")
                    if current_color == "r"
                    else (red_str, "r")
                )

            # send to not-to-play agent
            not_to_play.stdin.write(f"{board} -9999 -9999 {draw_count}\n")
            not_to_play.stdin.flush()

            # send to to-play agemt
            black_time_ms = move_time_ms if current_color == "b" else 0
            red_time_ms = move_time_ms if current_color == "r" else 0
            move_deadline = time.monotonic() + time_per_move
            to_play.stdin.write(f"{board} {red_time_ms} {black_time_ms} {draw_count}\n")
            to_play.stdin.flush()

            do_move, _ = readline(to_play, timeout=max(0, move_deadline - time.monotonic()))

            if do_move is None:
                if show_detail:
                    print(
                        f"Game #{game_id}: {red_str if current_color == 'r' else black_str} did not respond in time."
                    )
                return (
                    (black_str, "b")
                    if current_color == "r"
                    else (red_str, "r")
                )

            ref.stdin.write(do_move + "\n")
            ref.stdin.flush()

        if show_detail:
            print(f"Game #{game_id}: Referee stopped or returned an invalid response: {msg!r}")
        return "referee_error", "e"

    except Exception as e:
        print(traceback.format_exc())
        return f"except - {e}", ""

    finally:
        for proc in (ref, a1, a2):
            if proc is not None:
                try:
                    if proc.stdin:
                        proc.stdin.close()
                    if proc.stdout:
                        proc.stdout.close()

                    if proc.poll() is None:
                        proc.terminate()

                    proc.wait(timeout=1.0)

                except subprocess.TimeoutExpired:
                    try:
                        proc.kill()
                        proc.wait()
                    except Exception:
                        pass

                except Exception:
                    pass    

def main():
    parser = argparse.ArgumentParser(description="Run multiple games between two agents using a referee.")
    parser.add_argument("-r", "--referee", type=Path, default=Path("referee_program/referee"),
                        help="Path to referee executable (default: referee_program/referee)")
    parser.add_argument("-a1", "--agent1", type=Path, required=True, help="Path to first agent")
    parser.add_argument("-a2", "--agent2", type=Path, required=True, help="Path to second agent")
    parser.add_argument("-c", "--testcases", type=Path, default="../wakasagihime/board_generator/testcases", help="Path to the FEN file")
    parser.add_argument("-n", "--games-per-board", type=int, default=1,
                        help="Number of games per starting board (default: 1)")
    parser.add_argument("-j", "--jobs", type=int, default=multiprocessing.cpu_count())
    parser.add_argument("-s", "--show-detail", type=int, default=1, help="Show results of each match.")
    parser.add_argument("-t", "--time", type=float, default=5.0,
                        help="Time limit in seconds per move (default: 5); reset every turn")
    args = parser.parse_args()

    if not math.isfinite(args.time) or args.time < 0.001:
        parser.error("--time must be finite and at least 0.001 seconds")
    if args.jobs < 1:
        parser.error("--jobs must be at least 1")
    if args.games_per_board < 1:
        parser.error("--games-per-board must be at least 1")
    for name in ("referee", "agent1", "agent2"):
        path = getattr(args, name).resolve()
        if not path.is_file():
            parser.error(f"{name} executable not found: {path}")
        if not os.access(path, os.X_OK):
            parser.error(f"{name} is not executable: {path}; run chmod u+x '{path}'")
        setattr(args, name, path)

    # 讀取盤面檔案
    fens = []
    if args.testcases.exists():
        with open(args.testcases, 'r') as f:
            fens = [line.strip() for line in f if line.strip() and not line.startswith('#')]
    else:
        print(f"Error: {args.testcases} not found!")
        sys.exit(1)

    total_games = len(fens) * args.games_per_board
    print(f"Loaded {len(fens)} boards, {args.games_per_board} games per board "
          f"({total_games} games total). Starting Arena with {args.jobs} workers...\n")

    # 傳入 fens 內容並根據盤面數量決定對戰場次
    repeated_fens = (fen for fen in fens for _ in range(args.games_per_board))
    jobs = [(str(args.referee), str(args.agent1), str(args.agent2), args.show_detail,
             i + 1, args.time, fen) for i, fen in enumerate(repeated_fens)]

    with multiprocessing.Pool(args.jobs) as pool:
        results = pool.map(play_one_game, jobs)

    counts = {}
    rsplit = {'Agent 1': 0, 'Agent 2': 0}
    for r, s in results:
        counts[r] = counts.get(r, 0) + 1
        if r == 'Agent 1' or r == 'Agent 2':
            if s == 'r':
                rsplit[r] += 1

    print(f"=== Results over {total_games} games ===")
    for k, v in counts.items():
        # 兼容不同 Python 版本的字串格式化寫法
        extra_info = f" ({rsplit[k]} Red)" if k in rsplit else ""
        print(f"  {k}: {v}{extra_info}")

    print("==============================")
    a2_score = counts.get('Agent 2', 0) + 0.5 * counts.get('draw', 0)
    a1_score = counts.get('Agent 1', 0) + 0.5 * counts.get('draw', 0)
    print(f"{'Agent 1':<10}{a1_score} - {a2_score}{'Agent 2':>10}")

if __name__ == "__main__":
    main()
