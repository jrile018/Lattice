from contextlib import redirect_stderr
import csv
from io import StringIO
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from tools.assemble_market_panel import main


CLI = Path(__file__).resolve().parents[1] / "tools" / "assemble_market_panel.py"


class MarketPanelTests(unittest.TestCase):
    def arguments(self, folder, rows):
        roster = folder / "roster.csv"
        roster.write_text("decision_ms\n1000\n2000\n", encoding="utf-8")
        spec = folder / "spec.json"
        spec.write_text(json.dumps({
            "values": "signed", "calendar": "frozen fixture decisions",
            "decision_rule": "two fixed receiver-clock cuts",
            "series": [
                dict(id="a", source="venue:snapshot", feature="midpoint less anchor", max_age_ms=200),
                dict(id="b", source="venue:snapshot", feature="midpoint less anchor", max_age_ms=200),
            ],
        }), encoding="utf-8")
        observations = folder / "receipts.csv"
        with observations.open("w", newline="", encoding="utf-8") as handle:
            writer = csv.writer(handle)
            writer.writerow(("decision_ms", "series_id", "source_ms", "received_ms", "source_ref", "value"))
            writer.writerows((*row[:4], "fixture:receipt", *row[4:]) if len(row) == 5 else row for row in rows)
        return [str(spec), str(roster), str(observations), str(folder / "output")]

    def assemble(self, folder, rows):
        return subprocess.run([sys.executable, str(CLI), *self.arguments(folder, rows)],
                              capture_output=True, text=True, check=False)

    def test_assembles_by_frozen_clock_and_series_order(self):
        with TemporaryDirectory() as temp:
            folder = Path(temp)
            process = self.assemble(folder, [(2000, "b", 1900, 1950, 2), (1000, "a", 900, 950, -1),
                                             (2000, "a", 1900, 1950, 3), (1000, "b", 900, 950, 0)])
            self.assertEqual(process.returncode, 0, process.stderr)
            self.assertEqual((folder / "output/panel.csv").read_text(), "decision_ms,a,b\n1000,-1,0\n2000,3,2\n")
            manifest = json.loads((folder / "output/manifest.json").read_text())
            self.assertEqual(manifest["decision_rows"], 2)
            self.assertEqual(manifest["values"], "signed")
            self.assertEqual(len(manifest["panel_sha256"]), 64)

    def test_refuses_missing_clock_late_receipt_and_duplicate_rows(self):
        clean = [(1000, "a", 900, 950, 1), (1000, "b", 900, 950, 2),
                 (2000, "a", 1900, 1950, 3), (2000, "b", 1900, 1950, 4)]
        cases = [
            (clean[:3], "missing 1"),
            (clean[:3] + [(2000, "b", 1900, 2001, 4)], "receipt clock"),
            (clean[:3] + [(2000, "b", 1951, 1950, 4)], "receipt clock"),
            (clean[:3] + [(2000, "b", 1799, 1950, 4)], "staleness"),
            (clean[:3] + [(2000, "b", 1900, 1950, "", 4)], "missing source reference"),
            (clean + clean[:1], "duplicate"),
        ]
        for rows, message in cases:
            with self.subTest(message=message), TemporaryDirectory() as temp:
                folder = Path(temp)
                process = self.assemble(folder, rows)
                self.assertEqual(process.returncode, 2)
                self.assertIn(message, process.stderr)
                self.assertFalse((folder / "output").exists())

    def test_failed_manifest_write_releases_output_for_retry(self):
        rows = [(1000, "a", 900, 950, 1), (1000, "b", 900, 950, 2),
                (2000, "a", 1900, 1950, 3), (2000, "b", 1900, 1950, 4)]
        with TemporaryDirectory() as temp:
            folder = Path(temp)
            argv = [str(CLI), *self.arguments(folder, rows)]
            with patch.object(sys, "argv", argv), redirect_stderr(StringIO()):
                with patch.object(Path, "write_text", side_effect=OSError("manifest write failed")):
                    with self.assertRaises(SystemExit) as failure:
                        main()
                self.assertEqual(failure.exception.code, 2)
                self.assertFalse((folder / "output").exists())
                main()
                success_manifest = (folder / "output/manifest.json").read_bytes()
                with self.assertRaises(SystemExit) as existing:
                    main()
                self.assertEqual(existing.exception.code, 2)
            self.assertEqual((folder / "output/manifest.json").read_bytes(), success_manifest)
