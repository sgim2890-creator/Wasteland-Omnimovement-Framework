"""Extract observed WOF transition rows within 500 ms of each sprint event."""
import argparse
from bisect import bisect_left, bisect_right
from collections import Counter
import csv
from decimal import Decimal
from pathlib import Path


REQUIRED = set("""session pluginVersion forwardMode activePreset timestamp frame ms epochId
dir sprint buttons vanilla wofAccelerationApplied reason guard inertiaState callback
inertiaCancelReason external forwardAdmission movementOwner""".split())
PREFIX = ("eventId", "eventFrame", "eventMs", "kind", "classification")


def load(path, live):
    partial = False

    def lines(stream):
        nonlocal partial
        for i, raw in enumerate(stream):
            if not raw.endswith(b"\n"):
                if not live:
                    raise ValueError("Unterminated row. Use --live to ignore the last row.")
                partial = True
                return
            yield raw.decode("utf-8-sig" if not i else "utf-8")

    with path.open("rb") as stream:
        reader = csv.DictReader(lines(stream), strict=True)
        fields = reader.fieldnames or []
        if (not REQUIRED.issubset(fields) or len(set(fields)) != len(fields)
                or set(fields).intersection((*PREFIX, "relativeMs", "gapBefore"))):
            raise ValueError("Wrong transition CSV columns")
        rows = list(reader)
    if not rows:
        raise ValueError("No complete rows")
    times, frames = [], []
    for row in rows:
        if (None in row or None in row.values()
                or row["pluginVersion"] not in ("0.2.6", "0.2.7","0.2.8","0.2.9","0.3.0","0.3.1","0.3.2","0.3.3","0.3.5","0.3.6","0.3.7","0.3.7.1","0.4.0","0.4.0.1","0.4.0.2","0.4.0.3","0.4.0.4","0.4.0.5","0.4.0.6","0.4.0.7","0.4.0.8","0.6.2.0","0.6.2.1","0.6.3.0","0.6.4.0","0.6.4.1","0.6.5.0","0.6.6.0","0.6.6.1","0.6.7.0","0.6.7.1","0.6.7.2","0.6.8.0","0.7.0.0","0.7.1.0","0.7.1.1","0.7.2.0","0.7.3.0","0.7.4.0","0.7.4.1","0.7.5.0","1.0.0.1")
                or any(row[k] != rows[0][k] for k in ("session", "pluginVersion", "forwardMode", "activePreset"))
                or any(row[k] not in ("0", "1") for k in ("sprint", "vanilla", "wofAccelerationApplied"))):
            raise ValueError("Invalid row, unsupported build or mixed captures")
        t, frame = Decimal(row["ms"]), int(row["frame"])
        if not t.is_finite() or (times and (t <= times[-1] or frame <= frames[-1])):
            raise ValueError("Invalid sample timeline")
        times.append(t)
        frames.append(frame)
    return rows, fields, times, frames, partial


def stop_reason(prev, row):
    if row["guard"] in ("aim", "zoomAnimationADS"):
        return "aim"
    if row["external"] == "1" or row["reason"] == "external":
        return "external"
    if row["reason"] != "none":
        return row["reason"]
    if row["vanilla"] == "1":
        return "vanilla"
    if row["dir"] == "None":
        return "neutral"
    if row["inertiaCancelReason"] in ("staleInput", "lowFilterOutput"):
        return row["inertiaCancelReason"]
    if row["callback"] == "0":
        return "noCallback"
    if row["inertiaCancelReason"] == "directionPending" or prev["dir"] != row["dir"]:
        return "transition"
    return "unknown"


def events(prev, row, epoch_change=False):
    if int(row["buttons"]) & 32:
        yield "press", row["forwardAdmission"]
    if prev is None:
        return
    if epoch_change:
        # The input frames touch but the contexts differ. Keep evidence for
        # the interruption without claiming a continuous movement command.
        if (prev["sprint"] == row["sprint"] == "1"
                and prev["wofAccelerationApplied"] == "1" and row["wofAccelerationApplied"] == "0"):
            yield "context_boundary", row["reason"]
        return
    if prev["vanilla"] == "0" and row["vanilla"] == "1":
        yield "vanilla_rise", row["reason"]
    wrote = row["wofAccelerationApplied"] == "1"
    if prev["sprint"] == "1" and row["sprint"] == "0":
        yield "shift_release", ("releaseTail" if row["inertiaState"] == "Release"
                                else "unexpectedWrite" if wrote else "noWrite")
    if prev["inertiaState"] == "Release" and row["inertiaState"] != "Release":
        yield "release_tail_end", ("repress" if row["sprint"] == "1"
                                   else "unexpectedWrite" if wrote else row["inertiaCancelReason"])
    if (prev["sprint"] == row["sprint"] == "1"
            and prev["wofAccelerationApplied"] == "1" and not wrote):
        yield "hold_stop", stop_reason(prev, row)


def extract(path, out, live=False):
    rows, fields, times, frames, partial = load(path, live)
    if out.resolve() == path.parent.resolve() or (out.exists() and any(out.iterdir())):
        raise ValueError("Select an empty separate output directory")
    out.mkdir(parents=True, exist_ok=True)
    counts = Counter()
    cuts = [""]
    with ((out / "index.csv").open("x", newline="", encoding="utf-8-sig") as idx,
          (out / "windows.csv").open("x", newline="", encoding="utf-8-sig") as detail,
          (out / "gaps.csv").open("x", newline="", encoding="utf-8-sig") as gapfile):
        index, windows, gaps = map(csv.writer, (idx, detail, gapfile))
        index.writerow((*PREFIX, "session", "pluginVersion", "timestamp", "dir", "reason", "guard",
                        "movementOwner", "inertiaCancelReason", "rows", "firstRelativeMs",
                        "lastRelativeMs", "beforeCoverage", "afterCoverage", "partialTailSkipped"))
        windows.writerow((*PREFIX, "relativeMs", "gapBefore", *fields))
        gaps.writerow(("beforeFrame", "afterFrame", "deltaMs", "problem"))
        for i in range(1, len(rows)):
            tags = []
            if frames[i] != frames[i-1] + 1:
                tags.append("missingFrames")
            if rows[i]["epochId"] != rows[i-1]["epochId"]:
                tags.append("epochChange")
            if times[i] - times[i-1] > 50:
                tags.append("longInterval")
            cuts.append("+".join(tags))
            if tags:
                gaps.writerow((frames[i-1], frames[i], times[i]-times[i-1], cuts[i]))
        number = 0
        for i, row in enumerate(rows):
            # A mapped press is explicit. Other edges require consecutive frames.
            prev = rows[i-1] if i and "missingFrames" not in cuts[i] else None
            for kind, reason in events(prev, row, "epochChange" in cuts[i]):
                number += 1
                counts[(kind, reason)] += 1
                t = times[i]
                begin, end = bisect_left(times, t-500), bisect_right(times, t+500)
                # Coverage requires a sample on or beyond each boundary. Never
                # interpolate into a missing burst, epoch break or long interval.
                left, right = bisect_right(times, t-500)-1, bisect_left(times, t+500)
                before = "truncated" if left < 0 else "gap" if any(cuts[left+1:i+1]) else "complete"
                after = "truncated" if right == len(rows) else "gap" if any(cuts[i+1:right+1]) else "complete"
                key = (number, frames[i], row["ms"], kind, reason)
                index.writerow((*key, row["session"], row["pluginVersion"], row["timestamp"],
                                row["dir"], row["reason"], row["guard"], row["movementOwner"],
                                row["inertiaCancelReason"], end-begin, times[begin]-t,
                                times[end-1]-t, before, after, int(partial)))
                for j in range(begin, end):
                    windows.writerow((*key, times[j]-t, cuts[j], *(rows[j][k] for k in fields)))
    return counts, partial


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("transitions", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--live", action="store_true")
    args = parser.parse_args()
    counts, partial = extract(args.transitions, args.output, args.live)
    print("Events", sum(counts.values()), dict(counts))
    if partial:
        print("Skipped an unterminated final row.")


if __name__ == "__main__":
    main()
