"""Summarize one Unreal CSV Profiler gameplay window for Roadmap Step 25."""

import argparse
import csv
import json
import math
from pathlib import Path


NATIVE_STAT_COLUMNS = ("GameThreadTime", "RenderThreadTime", "RHIThreadTime", "GPUTime")


def read_window(csv_path, start_frame, end_frame):
    if start_frame < 1 or (end_frame is not None and end_frame < start_frame):
        raise ValueError("frame range must start at 1 or later and end at or after its start")

    header = None
    selected_rows = []
    frame_count = 0
    with csv_path.open(encoding="utf-8-sig", newline="") as capture:
        for row in csv.reader(capture, strict=True):
            if not row or (row[0].startswith("[") and row[0].endswith("]")):
                continue
            if header is None:
                header = row
                continue
            if row[0] == "EVENTS" and row[:len(header)] == header:
                # The final Unreal header also names stats discovered after the first frame.
                header = row
                continue

            frame_count += 1
            if frame_count >= start_frame and (end_frame is None or frame_count <= end_frame):
                selected_rows.append(row)

    if header is None or "FrameTime" not in header:
        raise ValueError("CSV header must contain the Unreal FrameTime column (ms)")
    if not selected_rows or (end_frame is not None and end_frame > frame_count):
        raise ValueError(f"requested frame range is outside the {frame_count} data frames")
    return header, selected_rows


def read_timings_ms(header, rows, column, start_frame, *, allow_zero=False):
    if header.count(column) != 1:
        raise ValueError(f"CSV header contains multiple {column} columns")
    column_index = header.index(column)
    timings_ms = []
    for frame_index, row in enumerate(rows, start_frame):
        try:
            timing_ms = float(row[column_index])
        except (IndexError, ValueError):
            raise ValueError(f"data frame {frame_index}: invalid {column} value") from None
        if not math.isfinite(timing_ms) or timing_ms < 0 or (timing_ms == 0 and not allow_zero):
            raise ValueError(f"data frame {frame_index}: invalid {column} value {timing_ms}")
        timings_ms.append(timing_ms)
    return sorted(timings_ms)


def percentile_nearest_rank(sorted_timings, percentile):
    rank = (percentile * len(sorted_timings) + 99) // 100
    return sorted_timings[rank - 1]


def summarize(csv_path, start_frame, end_frame):
    header, rows = read_window(csv_path, start_frame, end_frame)
    frame_times_ms = read_timings_ms(header, rows, "FrameTime", start_frame)
    frame_count = len(frame_times_ms)
    duration_ms = math.fsum(frame_times_ms)
    mean_fps = 1000 * frame_count / duration_ms
    slowest_frame_count = (frame_count + 99) // 100
    one_percent_low_fps = 1000 * slowest_frame_count / math.fsum(
        frame_times_ms[-slowest_frame_count:]
    )
    p95_ms = percentile_nearest_rank(frame_times_ms, 95)
    p99_ms = percentile_nearest_rank(frame_times_ms, 99)
    frames_over_25_ms = sum(timing_ms > 25 for timing_ms in frame_times_ms)
    max_ms = frame_times_ms[-1]

    native_stat_ms = {}
    for column in NATIVE_STAT_COLUMNS:
        if column in header:
            timings_ms = read_timings_ms(header, rows, column, start_frame, allow_zero=True)
            native_stat_ms[column] = {
                "mean_ms": math.fsum(timings_ms) / frame_count,
                "p95_ms": percentile_nearest_rank(timings_ms, 95),
                "p99_ms": percentile_nearest_rank(timings_ms, 99),
                "max_ms": timings_ms[-1],
            }

    return {
        "start_frame": start_frame,
        "end_frame": start_frame + frame_count - 1,
        "frame_count": frame_count,
        "duration_seconds": duration_ms / 1000,
        "mean_fps": mean_fps,
        "one_percent_low_fps": one_percent_low_fps,
        "p95_ms": p95_ms,
        "p99_ms": p99_ms,
        "frames_over_25_ms": frames_over_25_ms,
        "max_ms": max_ms,
        "frame_threshold_pass": {
            "mean_fps_at_least_60": mean_fps >= 60,
            "one_percent_low_fps_at_least_50": one_percent_low_fps >= 50,
            "p95_ms_at_most_15": p95_ms <= 15,
            "p99_ms_at_most_16_67": p99_ms <= 16.67,
            "frames_over_25_ms_at_most_one_per_60_seconds": (
                frames_over_25_ms * 60000 <= duration_ms if duration_ms >= 60000 else None
            ),
            "max_ms_at_most_33_33": max_ms <= 33.33,
        },
        "native_stat_ms": native_stat_ms,
    }


def main():
    parser = argparse.ArgumentParser(
        description="Summarize one contiguous Unreal CSV Profiler gameplay window as JSON.",
        epilog=(
            "Use spatially matched gameplay frames for comparisons. Frame ranges are "
            "inclusive and 1-based, excluding headers and metadata. The 25 ms overrun "
            "rate flag is null for windows shorter than 60 seconds. Threshold flags "
            "cover frame metrics only."
        ),
    )
    parser.add_argument("csv_path", type=Path, help="uncompressed Unreal CSV Profiler capture")
    parser.add_argument("--start-frame", type=int, default=1, help="first data frame (default: 1)")
    parser.add_argument("--end-frame", type=int, help="last data frame (default: final data frame)")
    arguments = parser.parse_args()
    try:
        summary = summarize(arguments.csv_path, arguments.start_frame, arguments.end_frame)
        print(json.dumps(summary, indent=2, allow_nan=False))
    except (OSError, ValueError, OverflowError, csv.Error) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
