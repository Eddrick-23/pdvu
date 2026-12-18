import csv
import io
import json
from contextlib import redirect_stdout
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from json_parser import JsonParser, print_memory_summary, summarize_samples


NS = 1_000_000_000
MIB = 1024 * 1024


def sample(seconds, mib):
    return {
        "start_time": {
            "mach_absolute_time_ns": int(seconds * NS),
            # Deliberately a different epoch: phase matching uses the monotonic clock.
            "wall_time_s": 819266200 + seconds,
        },
        "total footprint": int(mib * MIB),
    }


class JsonParserTests(unittest.TestCase):
    def setUp(self):
        self.directory = TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.json_path = Path(self.directory.name) / "footprint.json"
        self.csv_path = Path(self.directory.name) / "footprint.csv"
        self.capture = {
            "benchmark": {
                "phases": {
                    "baseline": {"start_ns": 5 * NS, "end_ns": 7 * NS},
                    "workload": {"start_ns": 7 * NS, "end_ns": 10 * NS},
                    "post_idle": {"start_ns": 10 * NS, "end_ns": 15 * NS},
                },
                "end_ns": 15 * NS,
            },
            "samples": [
                sample(4.9, 999),
                sample(5, 10),
                sample(6.5, 14),
                sample(7, 20),
                sample(9.5, 40),
                sample(10, 100),
                sample(14.5, 18),
                sample(15, 888),
            ],
        }

    def parser(self):
        self.json_path.write_text(json.dumps(self.capture))
        return JsonParser(self.json_path, self.csv_path)

    def test_summary_excludes_countdown_and_uses_distinct_phases(self):
        rows = self.parser().parse_data()
        self.assertEqual(len(rows), 6)
        self.assertEqual(rows[0]["time"], 0)
        self.assertEqual([row["phase"] for row in rows], [
            "baseline", "baseline", "workload", "workload", "post_idle", "post_idle"
        ])
        self.assertEqual(summarize_samples(rows), {
            "baseline_mib": 12,
            "workload_mean_mib": 30,
            "sampled_peak_mib": 100,
            "post_idle_mib": 18,
        })

    def test_interrupted_workload_does_not_report_a_completed_mean(self):
        phases = self.capture["benchmark"]["phases"]
        phases["workload"]["end_ns"] = None
        del phases["post_idle"]
        self.capture["benchmark"]["end_ns"] = 9 * NS
        rows = self.parser().parse_data()
        self.assertFalse(rows[-1]["phase_complete"])
        self.assertEqual(summarize_samples(rows), {
            "baseline_mib": 12,
            "workload_mean_mib": None,
            "sampled_peak_mib": 20,
            "post_idle_mib": None,
        })

    def test_interrupted_idle_does_not_report_a_post_idle_value(self):
        self.capture["benchmark"]["phases"]["post_idle"]["end_ns"] = None
        summary = summarize_samples(self.parser().parse_data())
        self.assertEqual(summary["workload_mean_mib"], 30)
        self.assertEqual(summary["sampled_peak_mib"], 100)
        self.assertIsNone(summary["post_idle_mib"])

    def test_interrupt_during_countdown_has_no_measured_values(self):
        self.capture["benchmark"]["phases"] = {}
        self.assertEqual(self.parser().parse_data(), [])
        self.assertTrue(all(value is None for value in summarize_samples([]).values()))

    def test_preserves_samples_and_precision_before_summary(self):
        self.capture["samples"] = [sample(5.0001, 1 / MIB), sample(5.0002, 2 / MIB)]
        rows = self.parser().parse_data()
        self.assertEqual(len(rows), 2)
        self.assertEqual(rows[0]["physical_footprint_mib"], 1 / MIB)
        self.assertEqual(summarize_samples(rows)["baseline_mib"], 1.5 / MIB)

    def test_csv_and_console_use_mib_and_retain_phase_information(self):
        output = io.StringIO()
        with redirect_stdout(output):
            self.parser().parse_and_write()
        with self.csv_path.open() as f:
            reader = csv.DictReader(f)
            self.assertEqual(reader.fieldnames, [
                "time", "physical_footprint_mib", "phase", "phase_complete"
            ])
            rows = list(reader)
        self.assertEqual(len(rows), 6)
        self.assertEqual(rows[0]["phase_complete"], "True")
        self.assertIn("Physical footprint (MiB)", output.getvalue())
        self.assertIn("Workload mean: 30.00", output.getvalue())
        self.assertIn("Post-idle (final sample): 18.00", output.getvalue())

    def test_missing_phase_metadata_requires_a_new_capture(self):
        del self.capture["benchmark"]
        with self.assertRaisesRegex(ValueError, "rerun the benchmark"):
            self.parser().parse_data()

    def test_empty_summary_reports_na(self):
        output = io.StringIO()
        with redirect_stdout(output):
            print_memory_summary([])
        self.assertEqual(output.getvalue().count("N/A"), 4)


if __name__ == "__main__":
    unittest.main()
