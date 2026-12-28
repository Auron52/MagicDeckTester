"""Compare complete named single-game Coin Fiery batches; reject missing/duplicate rows."""
import json
import re
import sys
from pathlib import Path


def read(paths):
    rows = {}
    for path in paths.split(","):
        for line in Path(path).read_text().splitlines():
            match = re.match(r"(\S+): played=1 (.*)", line)
            if not match:
                continue
            name, fields = match.groups()
            if name in rows:
                raise ValueError(f"duplicate row {name}")
            values = dict(re.findall(r"(\w+)=([^ ]+)", fields))
            required = {"avg", "digest", "ms", "units", "bottom_msec", "bottom_work"}
            if required - values.keys():
                raise ValueError(f"incomplete row {name}")
            rows[name] = {key: (value if key == "digest" else float(value))
                          for key, value in values.items() if key in required}
    return rows


def compare(a, b, names):
    slower, faster = [], []
    for name in sorted(names):
        delta = b[name]["avg"] - a[name]["avg"]
        if delta:
            (slower if delta > 0 else faster).append([name, a[name]["avg"], b[name]["avg"]])
    sums = {}
    for arm, rows in (("A", a), ("B", b)):
        sums[arm] = {key: sum(rows[n][key] for n in names)
                     for key in ("avg", "units", "ms", "bottom_msec", "bottom_work")}
    return {
        "games": len(names), "net_turns": sums["B"]["avg"] - sums["A"]["avg"],
        "slower": slower, "faster": faster,
        "identical_digests": sum(a[n]["digest"] == b[n]["digest"] for n in names),
        "A_avg_turn": sums["A"]["avg"] / len(names),
        "B_avg_turn": sums["B"]["avg"] / len(names),
        "A_units_per_game": sums["A"]["units"] / len(names),
        "B_units_per_game": sums["B"]["units"] / len(names),
        "unit_ratio": sums["B"]["units"] / sums["A"]["units"],
        "real_unit_ratio": ((sums["B"]["units"] - sums["B"]["bottom_work"])
                            / (sums["A"]["units"] - sums["A"]["bottom_work"])),
        "A_observed_ms_per_game": sums["A"]["ms"] / len(names),
        "B_observed_ms_per_game": sums["B"]["ms"] / len(names),
    }


if __name__ == "__main__":
    a, b = read(sys.argv[1]), read(sys.argv[2])
    expected = {j["name"] for j in json.loads(Path(sys.argv[3]).read_text())["jobs"]}
    if set(a) != expected or set(b) != expected:
        raise ValueError(f"expected={len(expected)} A={len(a)} B={len(b)}; missing A={expected-set(a)} B={expected-set(b)}")
    print(json.dumps({label: compare(a, b, {n for n in expected if not prefix or n.startswith(prefix)})
                      for label, prefix in (("all", ""), ("std", "std_"), ("2hg", "2hg_"))}, indent=2))
