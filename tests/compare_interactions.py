"""Compare two series from the same perf.h workload. No external dependencies."""
import csv
import statistics as stats
import sys
from pathlib import Path


def load(path):
    with Path(path).open(encoding='utf8') as f:
        rows = list(csv.DictReader(f))
    assert rows and all(r['signature'] and float(r['ms']) >= 0 for r in rows)
    data = {(r['task'], int(r['trial'])): r for r in rows}
    assert len(data) == len(rows)
    return data


def compare(paths):
    assert len(paths) > 1 and len(paths) % 2 == 0
    data = [load(p) for p in paths]
    reference = {k: r['signature'] for k, r in data[0].items()}
    for run in data[1:]:
        assert run.keys() == reference.keys(), "workload mismatch"
        for k, row in run.items():
            assert reference[k] == row['signature'], f"render mismatch {k}"
    print(f"{len(reference)} signatures matched across {len(paths)} runs")
    for task in sorted({k[0] for k in reference}):
        for label, group in [('baseline', data[::2]), ('candidate', data[1::2])]:
            warm = [r for run in group for (name, i), r in run.items() if name == task and i >= 0]
            first = [float(run[task, -1]['ms']) for run in group]
            times = [float(r['ms']) for r in warm]
            reads = [int(r['readB']) for r in warm]
            print(f'{task:10} {label:10} n={len(warm):2} median_ms={stats.median(times):8.2f}'
                  f' max_ms={max(times):8.2f} first_ms={stats.median(first):8.2f}'
                  f' median_read_bytes={stats.median(reads):.0f}')


if __name__ == '__main__':
    compare(sys.argv[1:])
