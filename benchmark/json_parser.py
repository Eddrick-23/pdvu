"""Parse footprint samples into phase-labelled CSV data and memory summaries."""

import csv
import json
from statistics import fmean


def summarize_samples(samples):
    """Summarize completed phases; retain the sampled peak for partial runs."""
    values = {phase: [] for phase in ("baseline", "workload", "post_idle")}
    for sample in samples:
        if sample["phase_complete"]:
            values[sample["phase"]].append(sample["physical_footprint_mib"])

    return {
        "baseline_mib": fmean(values["baseline"]) if values["baseline"] else None,
        "workload_mean_mib": fmean(values["workload"]) if values["workload"] else None,
        "sampled_peak_mib": max(
            (sample["physical_footprint_mib"] for sample in samples), default=None
        ),
        "post_idle_mib": values["post_idle"][-1] if values["post_idle"] else None,
    }


def print_memory_summary(samples, label="Physical footprint"):
    summary = summarize_samples(samples)
    print(f"{label} (MiB):")
    for name, key in (
        ("Baseline mean", "baseline_mib"),
        ("Workload mean", "workload_mean_mib"),
        ("Sampled peak (all measured phases)", "sampled_peak_mib"),
        ("Post-idle (final sample)", "post_idle_mib"),
    ):
        value = summary[key]
        formatted = f"{value:.2f}" if value is not None else "N/A (incomplete or no samples)"
        print(f"  {name}: {formatted}")


class JsonParser:
    def __init__(self, path_to_json: str, out_path: str):
        self.path_to_json = path_to_json
        self.out_path = out_path
        try:
            with open(path_to_json, "r") as f:
                self.data = json.load(f)
        except FileNotFoundError:
            raise RuntimeError("File not found")

    def parse_and_write(self):
        data = self.parse_data()
        self.write_to_csv(data)
        print_memory_summary(data)

    def parse_data(self) -> list[dict]:
        """Exclude countdown/cleanup samples and classify by measurement phase."""
        benchmark = self.data.get("benchmark")
        if benchmark is None:
            raise ValueError("Missing benchmark phase timestamps; rerun the benchmark.")

        phases = benchmark["phases"]
        if not phases:
            return []

        start_ns = phases["baseline"]["start_ns"]
        end_ns = benchmark["end_ns"]
        footprint_data = []
        for sample in self.data["samples"]:
            timestamp_ns = sample["start_time"]["mach_absolute_time_ns"]
            if not start_ns <= timestamp_ns < end_ns:
                continue

            for phase, window in phases.items():
                phase_end_ns = window["end_ns"]
                if window["start_ns"] <= timestamp_ns < (
                    phase_end_ns if phase_end_ns is not None else end_ns
                ):
                    footprint_data.append({
                        "time": (timestamp_ns - start_ns) / 1_000_000_000,
                        "physical_footprint_mib": sample["total footprint"] / (1024 * 1024),
                        "phase": phase,
                        "phase_complete": phase_end_ns is not None,
                    })
                    break

        return footprint_data

    def write_to_csv(self, data: list[dict]):
        with open(self.out_path, "w", newline="") as f:
            writer = csv.DictWriter(
                f, fieldnames=["time", "physical_footprint_mib", "phase", "phase_complete"]
            )
            writer.writeheader()
            writer.writerows(data)

        print(f"Parsed Json into CSV at output path: {self.out_path}")
