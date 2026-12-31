"""Summarize successful, paired Qt and Go samples without dropping failed batches."""
import json
import statistics
import sys
from math import ceil
from pathlib import Path

files = sorted(Path(sys.argv[1]).glob("[0-9]*.json"))
runs = [json.loads(p.read_bytes()) for p in files]
if not runs or not all(r.get("pass") and len(r["native_ms"]) == len(r["go_ms"]) == 5
                       and r["go_width"] == r["width"] and r["go_height"] == r["height"]
                       for r in runs):
    sys.exit("Invalid comparison")
for key in ("go_ms", "native_ms"):
    data = sorted(t for r in runs for t in r[key])
    print(key, "n", len(data), "median", statistics.median(data),
          "P95", data[ceil(.95*len(data))-1], "max", max(data))
