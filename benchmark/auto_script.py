# /// script
# requires-python = ">=3.12"
# dependencies = [
#   'psutil',
#   'pyautogui'
# ]
# ///

import psutil
from pathlib import Path
import signal
import time
import argparse
import json
import subprocess
from actions import (
    SCROLL_LEFT,
    SCROLL_RIGHT,
    FAST_SCROLL_LEFT,
    FAST_SCROLL_RIGHT,
    ZOOM_IN,
    ZOOM_OUT,
    GO_TO_PAGE,
    SET_TOOL,
    SET_WINDOW_AND_MODE,
    ENTER_SEARCH,
    SUBMIT_SEARCH,
    EXIT_SEARCH,
)
from json_parser import JsonParser

BASELINE_SECONDS = 2.0
POST_IDLE_SECONDS = 5.0
SAMPLE_INTERVAL_SECONDS = 0.5

parser = argparse.ArgumentParser(
    description="Automated script to benchmark tdf file by simulating keypresses"
)

parser.add_argument(
    "tool",
    type=str,
    choices=["pdvu", "tdf"],
    help="which pdf tool you are benchmarking",
)

parser.add_argument("--trackmem", action="store_true", help="Enable memory tracking")
args = parser.parse_args()
SET_TOOL(args.tool)

result = subprocess.run(["pgrep", args.tool], capture_output=True, text=True)

pids = [int(p) for p in result.stdout.split()]
if not pids:
    raise RuntimeError(f"{args.tool} is not running")

# Note tools may have multiple processes under the same name
# Usually taking the last one is the correct one
pid = pids[-1]
print(f"pid found: {pid}")
proc = None
json_output_path = (
    Path(__file__).resolve().parent / "output" / "json" / f"{args.tool}_footprint.json"
)
csv_output_path = (
    Path(__file__).resolve().parent / "output" / "csv" / f"{args.tool}_footprint.csv"
)
json_output_path.parent.mkdir(parents=True, exist_ok=True)
csv_output_path.parent.mkdir(parents=True, exist_ok=True)


if args.trackmem:
    print("Tracking memory using native footprint tool...")
    proc = subprocess.Popen(
        [
            "footprint",
            "-p",
            str(pid),
            "--sample",
            str(SAMPLE_INTERVAL_SECONDS),
            "--json",
            str(json_output_path),
            "--noCategories",
        ],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )


def stop_tracker():
    if (
        args.trackmem and proc and proc.poll() is None
    ):  # check if process is still running
        print("Stopping footprint tracker...")
        try:
            proc.send_signal(signal.SIGINT)
            proc.wait(timeout=5)
        except (psutil.NoSuchProcess, subprocess.TimeoutExpired):
            proc.kill()
            proc.wait()


interrupted = False
phases = {}


def start_phase(name):
    # Python's monotonic clock and footprint's mach_absolute_time_ns use
    # the same macOS clock, independently of wall-clock epoch or adjustments.
    phases[name] = {"start_ns": time.monotonic_ns(), "end_ns": None}


def end_phase(name):
    phases[name]["end_ns"] = time.monotonic_ns()


def write_results(measurement_end_ns):
    # Keep the phase boundaries with the raw samples for reproducible parsing.
    with open(json_output_path) as f:
        data = json.load(f)
    data["benchmark"] = {
        "phases": phases,
        "end_ns": measurement_end_ns,
        "sample_interval_s": SAMPLE_INTERVAL_SECONDS,
        "baseline_s": BASELINE_SECONDS,
        "post_idle_s": POST_IDLE_SECONDS,
    }
    with open(json_output_path, "w") as f:
        json.dump(data, f)

    print("Parsing data to csv")
    JsonParser(json_output_path, csv_output_path).parse_and_write()


try:
    print("Starting in:")
    for i in range(5, 0, -1):
        print(i)
        time.sleep(1)

    if args.trackmem:
        print(f"Measuring baseline for {BASELINE_SECONDS:g}s...")
        start_phase("baseline")
        time.sleep(BASELINE_SECONDS)
        end_phase("baseline")
        start_phase("workload")

    SET_WINDOW_AND_MODE(args.tool)

    SCROLL_RIGHT(10)

    ZOOM_IN(3, 0.5)
    ZOOM_OUT(3, 0.5)

    FAST_SCROLL_RIGHT(30)

    GO_TO_PAGE(223, 1)

    FAST_SCROLL_LEFT(50)

    GO_TO_PAGE(700, 0.5)

    ZOOM_IN(3, 0.5)
    SCROLL_LEFT(5)
    ZOOM_OUT(3, 0.5)

    ENTER_SEARCH("tree")
    SUBMIT_SEARCH(3)
    EXIT_SEARCH()

    FAST_SCROLL_RIGHT(40)

    ZOOM_IN(3, 0.5)
    GO_TO_PAGE(320, 1)
    ZOOM_OUT(3, 0.5)

    SCROLL_LEFT(10)

    FAST_SCROLL_LEFT(30)

    GO_TO_PAGE(500, 0.5)

    ENTER_SEARCH("the")
    SUBMIT_SEARCH(3)
    EXIT_SEARCH()

    GO_TO_PAGE(540, 0.5)
    GO_TO_PAGE(73, 0.5)
    FAST_SCROLL_LEFT(10)
    GO_TO_PAGE(1)

    if args.trackmem:
        end_phase("workload")
        print(f"Measuring post-idle memory for {POST_IDLE_SECONDS:g}s...")
        start_phase("post_idle")
        time.sleep(POST_IDLE_SECONDS)
        end_phase("post_idle")
except KeyboardInterrupt:
    print("Benchmark interrupted")
    interrupted = True
finally:
    measurement_end_ns = time.monotonic_ns()
    stop_tracker()

    if args.trackmem:
        write_results(measurement_end_ns)

    if not interrupted:
        print("Ending in")
        for i in range(5, 0, -1):
            print(i)
            time.sleep(1)
    print("TEST END")
