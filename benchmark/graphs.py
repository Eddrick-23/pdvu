# /// script
# requires-python = ">=3.12"
# dependencies = [
#     "pandas",
#     "matplotlib"
# ]
# ///

import argparse
import csv
from pathlib import Path

import pandas as pd
from matplotlib import pyplot as plt

from json_parser import print_memory_summary, summarize_samples


BENCHMARK_DIR = Path(__file__).resolve().parent
DATASETS = {
    "text": ("text_heavy", "Text-heavy PDF"),
    "image": ("img_heavy", "Image-heavy PDF"),
}
TOOLS = ("pdvu", "tdf")


def plot_dataset(kind, output_dir, labels):
    suffix, title = DATASETS[kind]
    frames = {}
    summaries = []
    for tool in TOOLS:
        path = BENCHMARK_DIR / "output" / "csv" / f"{tool}_footprint_auto_bench_{suffix}.csv"
        frame = pd.read_csv(path)
        required = {"time", "physical_footprint_mib", "phase", "phase_complete"}
        if not required.issubset(frame.columns):
            raise ValueError(f"{path} lacks phase data; rerun the benchmark.")
        if frame.empty:
            raise ValueError(f"{path} contains no measured samples.")
        records = frame.to_dict("records")
        print_memory_summary(records, labels[tool])
        summaries.append({"viewer": tool, "configuration": labels[tool], **summarize_samples(records)})
        frames[tool] = frame

    summary_path = BENCHMARK_DIR / "output" / "csv" / f"{suffix}_summary.csv"
    with summary_path.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(summaries[0]))
        writer.writeheader()
        writer.writerows(summaries)
    print(f"Saved summary: {summary_path}")

    figure, axis = plt.subplots()
    for tool, frame in frames.items():
        axis.plot(frame["time"], frame["physical_footprint_mib"], label=labels[tool])
    axis.set_xlabel("Time since baseline start (s)")
    axis.set_ylabel("Physical footprint (MiB)")
    axis.set_title(title + " physical footprint")
    axis.legend()
    figure.tight_layout()
    graph_name = "text_heavy" if kind == "text" else "image_heavy"
    graph_path = output_dir / f"auto_{graph_name}.png"
    figure.savefig(graph_path)
    print(f"Saved graph: {graph_path}")


def main():
    parser = argparse.ArgumentParser(description="Plot physical footprint benchmark captures.")
    parser.add_argument("--dataset", choices=["text", "image", "all"], default="all")
    parser.add_argument("--no-show", action="store_true", help="Save graphs without opening windows")
    parser.add_argument("--output-dir", type=Path, default=BENCHMARK_DIR / "graphs")
    parser.add_argument("--pdvu-label", default="pdvu")
    parser.add_argument("--tdf-label", default="tdf")
    args = parser.parse_args()
    if args.no_show:
        plt.switch_backend("Agg")
    args.output_dir.mkdir(parents=True, exist_ok=True)

    plotted = 0
    for kind in DATASETS if args.dataset == "all" else [args.dataset]:
        suffix, _ = DATASETS[kind]
        paths = [BENCHMARK_DIR / "output" / "csv" /
                 f"{tool}_footprint_auto_bench_{suffix}.csv" for tool in TOOLS]
        if not all(path.exists() for path in paths):
            if args.dataset != "all":
                parser.error(f"Missing {kind} capture pair; expected: {', '.join(map(str, paths))}")
            print(f"Skipping {kind}: capture pair not available.")
            continue
        plot_dataset(kind, args.output_dir,
                     {"pdvu": args.pdvu_label, "tdf": args.tdf_label})
        plotted += 1
    if not plotted:
        parser.error("No benchmark capture pairs found.")
    if args.no_show:
        plt.close("all")
    else:
        plt.show()


if __name__ == "__main__":
    main()
