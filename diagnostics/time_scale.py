"""Compare independent WOF clocks over uninterrupted gameplay. Ratios do not identify a mod."""
import argparse
from collections import Counter
import csv
import json
from pathlib import Path

if __package__:
    from . import speed_benchmark as bench
else:
    import speed_benchmark as bench

num, stats, base = bench.num, bench.stats, bench.base


def cli(analyzer, doc, script, *, include_path=False):
    """Use one immutable high-resolution capture per result, including in comparisons."""
    parser = argparse.ArgumentParser(description=doc)
    parser.add_argument("source", type=Path, nargs="?", default=base.location())
    parser.add_argument("--compare", type=Path, help="independent baseline capture")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()

    def run(source):
        path = base.locate(source)
        rows, ignored = bench.pose_jitter.load(path)
        result = analyzer(rows, path) if include_path else analyzer(rows)
        return dict(result, ignored_tail_bytes=ignored)

    try:
        result = run(args.source)
        if args.compare:
            result = dict(baseline=run(args.compare), current=result)
        data = json.dumps(result, allow_nan=False, indent=2)
        if args.out:
            args.out.mkdir(parents=True, exist_ok=True)
            (args.out / (script + ".json")).write_text(data, encoding="utf-8")
    except (ValueError, KeyError, OSError, csv.Error) as error:
        parser.error(str(error))
    if args.json:
        print(data)
    else:
        for key, item in (result.items() if args.compare else [("session", result)]):
            print(key, item["session"], item["release"], item["rows"], "samples")
            print(json.dumps(item["summary"], allow_nan=False, indent=2))


def connected(a, b):
    return (b["frame"] == a["frame"] + 1 and b["epochId"] == a["epochId"]
            and 0 < b["ms"] - a["ms"] <= 100)


def excluded(row):
    if row["camera"] != "3P":
        return "camera"
    if row.get("guard", "none") != "none":
        return row["guard"]
    if row["reason"] != "none":
        return row["reason"]
    if bench.external(row) or row["ground"] != "1":
        return "externalOrAir"
    if any(row.get(k) == "1" for k in ("paused", "slowMotion", "loading", "menu")):
        return "nonGameplayClock"
    if not row.get("_sim") or row["_sim"] > 100:
        return "invalidSimulationDelta"
    return None


def elapsed(rows, field):
    values = [num(r, field) for r in rows]
    return sum(values) / 1000 if values and all(v and v > 0 for v in values) else None


def continuous_calls(group, calls, key):
    if not all(c == 1 for c in calls):
        return False
    if key not in group[0]:
        return True
    ids = [num(r, key) for r in group]
    return all(a and b and b == a + 1 for a, b in zip(ids, ids[1:]))


def window(group):
    first, last = group[0], group[-1]
    # Delta times are for the intervals ending at each sample. Do not charge
    # the first sample's delta for time before this continuous recording.
    steps = group[1:]
    real = (last["ms"] - first["ms"]) / 1000
    sim = sum(r["_sim"] for r in steps) / 1000
    qpc = elapsed(steps, "qpcDeltaMs")
    early = [num(r, "earlyCallsThisUpdate") for r in group]
    movement = (elapsed(steps, "movementDeltaMs")
                if continuous_calls(group, early, "movementUpdateID") else None)
    unscaled = elapsed(steps, "unscaledDeltaMs")
    calls = [num(r, "filterCallsThisUpdate") for r in group]
    single = continuous_calls(group, calls, "filterCallIndex")
    filt = elapsed(steps, "filterIntervalMs") if single else None
    scale = stats(num(r, "engineTimeScale") for r in group)
    flagged = scale and (scale["min"] < .95 or scale["max"] > 1.05)
    ratio = sim / real
    # A normalized rate is necessary but cannot prove absence of a time effect.
    nominal = (not flagged and abs(ratio - 1) <= .05 and sim >= 5
               and (qpc is None or abs(qpc / real - 1) <= .01))
    return dict(first=first["frame"], last=last["frame"], intervals=len(steps),
                sample_coverage=len(group) / (last["frame"] - first["frame"] + 1),
                callbacks=sum(r.get("callback") == "1" for r in steps),
                callback_coverage=sum(r.get("callback") == "1" for r in steps) / len(steps),
                observed_update_hz=len(steps) / real, filter_calls=stats(calls), early_calls=stats(early),
                real_elapsed=real, simulation_elapsed=sim, physics_elapsed=None,
                qpc_elapsed=qpc, movement_elapsed=movement, filter_elapsed=filt,
                engine_unscaled_elapsed=unscaled, unscaled_ratio=bench.ratio(sim, unscaled),
                sim_movement_ratio=bench.ratio(sim, movement),
                time_ratio=ratio, engine_scale=scale,
                nominal_clock_candidate=nominal)


def aggregate(windows):
    real = sum(w["real_elapsed"] for w in windows)
    sim = sum(w["simulation_elapsed"] for w in windows)
    def complete(key):
        return sum(w[key] for w in windows) if windows and all(w[key] is not None for w in windows) else None
    return dict(windows=len(windows), real_s=real, simulation_s=sim,
                qpc_s=complete("qpc_elapsed"), movement_s=complete("movement_elapsed"),
                physics_s=complete("physics_elapsed"), filter_s=complete("filter_elapsed"),
                unscaled_s=complete("engine_unscaled_elapsed"),
                time_ratio=sim / real if real else None,
                observed_update_hz=sum(w["intervals"] for w in windows) / real if real else None)


def analyze(rows):
    rows = bench.prepare(rows)
    direct = any(num(r, "simulationDeltaTime") is not None for r in rows)
    if direct:
        for r in rows:
            dt = num(r, "simulationDeltaTime")
            r["_sim"] = 1000 * dt if dt is not None and dt > 0 else None
    reasons, group, windows = Counter(), [], []
    longest = 0.
    for r in [*rows, None]:
        skip = excluded(r) if r else "end"
        if group and (skip or not connected(group[-1], r)):
            duration = group[-1]["ms"] - group[0]["ms"]
            longest = max(duration, longest)
            if duration >= 5000:
                windows.append(window(group))
            if not skip:
                reasons["recordingGapOrEpoch"] += 1
            group = []
        if not skip:
            group.append(r)
        elif r:
            reasons[skip] += 1
    summary = dict(sim_clock="simulationDeltaTime" if direct else "simDeltaMs",
                   continuous_5s=aggregate(windows),
                   nominal_5s=aggregate([w for w in windows if w["nominal_clock_candidate"]]),
                   longest_s=longest / 1000, exclusions=dict(reasons),
                   captured_frame_fraction=len(rows) / (rows[-1]["frame"] - rows[0]["frame"] + 1))
    return dict(session=rows[0]["session"], release=rows[0].get("releaseTag"),
                rows=len(rows), summary=summary, windows=windows,
                limits="5 s wall minimum. Nominal candidates additionally require 5 s game time, "
                       "sim/wall within 5%, no known scale override, and agreeing QPC when available. "
                       "Movement elapsed sums early-hook engine movement deltas. Filter elapsed sums "
                       "real filter intervals only with one verified call per update. "
                       "WOF updates do not measure render FPS, physics time, or calendar time. "
                       "A missing clock is null. Clock data cannot attribute a time effect.")


if __name__ == "__main__":
    cli(analyze, __doc__, "time_scale")
