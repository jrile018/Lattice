#!/usr/bin/env python3
"""Assemble a market relationship panel from frozen decisions and selected receipts."""

import argparse
import csv
import hashlib
import io
import json
import math
from pathlib import Path
import re


def csv_records(content, fields, name):
    reader = csv.DictReader(io.StringIO(content.decode("utf-8-sig"), newline=""))
    headers = reader.fieldnames or []
    if set(headers) != fields or len(headers) != len(fields):
        raise ValueError(f"invalid {name} CSV header")
    for row in reader:
        if None in row or None in row.values():
            raise ValueError(f"{name} CSV line {reader.line_num} has the wrong number of fields")
        yield row


def read_spec(content):
    spec = json.loads(content)
    if not isinstance(spec, dict) or spec.get("values") not in ("price", "signed"):
        raise ValueError("spec must select price or signed values")
    for key in ("calendar", "decision_rule"):
        if not isinstance(spec.get(key), str) or not spec[key].strip():
            raise ValueError(f"spec must describe the {key}")
    series = spec.get("series")
    if not isinstance(series, list) or len(series) < 2:
        raise ValueError("spec must name at least two series")
    ages = {}
    for item in series:
        if not isinstance(item, dict):
            raise ValueError("each series must define its ID, source, feature and maximum age")
        series_id = item.get("id")
        age = item.get("max_age_ms")
        if (not isinstance(series_id, str) or not re.fullmatch(r"[A-Za-z0-9_-]+", series_id)
                or series_id == "decision_ms" or series_id in ages or type(age) is not int or age < 0):
            raise ValueError("series needs a unique ID and nonnegative integer max_age_ms")
        for key in ("source", "feature"):
            if not isinstance(item.get(key), str) or not item[key].strip():
                raise ValueError(f"series {series_id} needs a {key}")
        ages[series_id] = age
    return spec, ages


def utc_milliseconds(value):
    if not value.isascii() or not value.isdigit() or int(value) > 2**63 - 1:
        raise ValueError("clock must be a nonnegative integer UTC millisecond timestamp")
    return int(value)


def assemble(spec_bytes, roster_bytes, receipts_bytes):
    spec, ages = read_spec(spec_bytes)
    decisions = [utc_milliseconds(row["decision_ms"]) for row in csv_records(roster_bytes, {"decision_ms"}, "roster")]
    if not decisions or any(new <= old for old, new in zip(decisions, decisions[1:])):
        raise ValueError("roster decisions must be strictly increasing and nonempty")
    roster = set(decisions)
    cells = {}
    fields = {"decision_ms", "series_id", "source_ms", "received_ms", "source_ref", "value"}
    for row in csv_records(receipts_bytes, fields, "receipts"):
        decision, source, received = (utc_milliseconds(row[key]) for key in ("decision_ms", "source_ms", "received_ms"))
        series_id = row["series_id"]
        key = (decision, series_id)
        if decision not in roster or series_id not in ages:
            raise ValueError(f"observation has an undeclared decision or series: {key}")
        if key in cells:
            raise ValueError(f"duplicate observation for {key}")
        if not row["source_ref"].strip():
            raise ValueError(f"missing source reference for {key}")
        if not source <= received <= decision:
            raise ValueError(f"invalid source or receipt clock for {key}")
        if decision - source > ages[series_id]:
            raise ValueError(f"observation exceeds staleness limit for {key}")
        value = float(row["value"])
        if not math.isfinite(value) or (spec["values"] == "price" and value <= 0):
            raise ValueError(f"invalid {spec['values']} value for {key}")
        cells[key] = format(value, ".17g")

    expected = len(decisions) * len(ages)
    if len(cells) != expected:
        first_gap = next((day, name) for day in decisions for name in ages if (day, name) not in cells)
        raise ValueError(f"missing {expected - len(cells)} scheduled observation(s), first gap {first_gap}")

    buffer = io.StringIO(newline="")
    writer = csv.writer(buffer, lineterminator="\n")
    writer.writerow(("decision_ms", *ages))
    writer.writerows((day, *(cells[day, series_id] for series_id in ages)) for day in decisions)
    panel = buffer.getvalue().encode("utf-8")
    manifest = dict(
        schema_version=1, values=spec["values"], series=spec["series"], calendar=spec["calendar"],
        decision_rule=spec["decision_rule"], decision_rows=len(decisions), first_decision_ms=decisions[0],
        last_decision_ms=decisions[-1],
        spec_sha256=hashlib.sha256(spec_bytes).hexdigest(), roster_sha256=hashlib.sha256(roster_bytes).hexdigest(),
        receipts_sha256=hashlib.sha256(receipts_bytes).hexdigest(), panel_sha256=hashlib.sha256(panel).hexdigest(),
    )
    return panel, manifest


def publish_panel(output, panel, manifest):
    panel_path = output / "panel.csv"
    manifest_path = output / "manifest.json"
    manifest_text = json.dumps(manifest, indent=2) + "\n"
    output.mkdir()
    try:
        panel_path.write_bytes(panel)
        manifest_path.write_text(manifest_text, encoding="utf-8")
    except (OSError, KeyboardInterrupt):
        manifest_path.unlink(missing_ok=True)
        panel_path.unlink(missing_ok=True)
        output.rmdir()
        raise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("spec", type=Path)
    parser.add_argument("roster", type=Path)
    parser.add_argument("receipts", type=Path)
    parser.add_argument("output", type=Path, help="new output directory")
    args = parser.parse_args()
    try:
        panel, manifest = assemble(args.spec.read_bytes(), args.roster.read_bytes(), args.receipts.read_bytes())
        publish_panel(args.output, panel, manifest)
    except (OSError, ValueError, csv.Error) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
