import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from tools.check_benchmarks import load


CHECKER = Path(__file__).resolve().parents[1] / "tools" / "check_benchmarks.py"


class CheckBenchmarksTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.directory = Path(directory.name)

    def write_results(self, name, rows):
        path = self.directory / name
        path.write_text(json.dumps({"benchmarks": rows}), encoding="utf-8")
        return path

    def test_uses_median_of_iterations_and_ignores_reported_aggregates(self):
        path = self.write_results("repeated.json", [
            {"name": "BM_Frame", "run_type": "iteration", "real_time": 19},
            {"name": "BM_Frame", "run_type": "iteration", "real_time": 20},
            {"name": "BM_Frame", "run_type": "iteration", "real_time": 100},
            {"name": "BM_Frame_median", "run_type": "aggregate", "real_time": 20},
            {"name": "BM_Historical", "real_time": 35},
        ])

        self.assertEqual(load(path), {"BM_Frame": 20, "BM_Historical": 35})

    def test_regression_and_missing_benchmark_still_fail(self):
        baseline = self.write_results("base.json", [
            {"name": "BM_Frame", "real_time": 100},
            {"name": "BM_Control", "real_time": 100},
        ])
        for rows, message in (
            ([{"name": "BM_Frame", "real_time": 180},
              {"name": "BM_Control", "real_time": 100}], "REGRESSION"),
            ([{"name": "BM_Control", "real_time": 100}], "absent from this run"),
        ):
            with self.subTest(message=message):
                current = self.write_results("current.json", rows)
                result = subprocess.run(
                    [sys.executable, CHECKER, current, baseline],
                    capture_output=True, text=True, check=False,
                )
                self.assertEqual(result.returncode, 1)
                self.assertIn(message, result.stdout)
