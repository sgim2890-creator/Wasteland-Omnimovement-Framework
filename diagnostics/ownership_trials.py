"""Audit one high-resolution WOF sprint lifecycle recording. No session merging."""
import argparse
from collections import Counter, defaultdict
import csv
import json
import math
from pathlib import Path
from statistics import median
import sys

if __package__:
    from . import e4_trials as base
else:
    import e4_trials as base


SUSPECT_MS = 500
PULSES = tuple(a+b for a in ("start", "stop")
               for b in ("Requested", "Dispatched", "Accepted", "Confirmed"))
HISTORICAL = {"startRequested": "animationEnterRequested", "stopRequested": "animationExitRequested",
              "startAccepted": "animationEnterAccepted", "stopAccepted": "animationExitAccepted",
              "startConfirmed": "animationTransitionObserved"}


def flag(row, name):
    value = row.get(name)
    return value == "1" if value in ("1", "0") else None


def pulse(row, name):
    if name in row:
        return flag(row, name)
    if name.endswith("Dispatched"):
        requested = flag(row, HISTORICAL[name.removesuffix("Dispatched")+"Requested"])
        return flag(row, "animationDispatchExecuted") if requested else requested
    return flag(row, HISTORICAL.get(name))


def total(values):
    known = [v for v in values if v is not None]
    return sum(known) if known else None


def stats(values):
    known = [v for v in values if v is not None]
    return dict(samples=len(known), median=median(known), maximum=max(known)) if known else None


def elapsed(start, end):
    return end-start if start is not None and end is not None and end >= start else None


def key(row):
    rid, generation = row.get("requestID"), row.get("sprintGeneration")
    if rid in base.MISSING or rid == "0" or generation in base.MISSING or generation == "0":
        return None
    # Recorder epochs can split a single engine request. They still break
    # continuity for every inferred duration and displacement measurement.
    return generation, rid


def first(rows, name):
    return next((r for r in rows if pulse(r, name)), None)


def first_number(rows, name):
    return next((v for r in rows if (v := base.number(r, name)) is not None and v >= 0), None)


def receipt_time(rows, name):
    # A receipt describes the task after the input sample on that row.
    # E4.1 only supplies frame times, never a fabricated dispatch time.
    receipt = first(rows, name+"Dispatched") or first(rows, name+"Accepted")
    if not receipt:
        return None
    stamp = first_number(rows, name+"Timestamp")
    return stamp if stamp is not None else receipt["ms"]


def lifecycle(rows, identity):
    """Rows belonging to one explicit ID, or a contiguous historical observation."""
    entry = first(rows, "startAccepted")
    start = receipt_time(rows, "start")
    stop = receipt_time(rows, "stop")
    end = first(rows, "stopAccepted")
    confirmed = first(rows, "stopConfirmed")
    result = next((r["ownershipResult"] for r in reversed(rows)
                   if r.get("ownershipResult") not in base.MISSING | {"none"}), None)
    gaps = sum(not base.connected(a,b) for a,b in zip(rows,rows[1:]))
    # Timing inferred from observations stops at any gap or identity change.
    def edge(name, target, origin):
        if origin is None or gaps:
            return None
        for a,b in zip(rows, rows[1:]):
            if b["ms"] >= origin and flag(a,name) is not None and flag(a,name) != target and flag(b,name) == target:
                return b["ms"]
        return None

    activation = edge("animationSprint", True, start)
    actor = edge("vanilla", True, start)
    release = first_number(rows,"inputReleasedAt")
    if release is None and not gaps:
        release = next((b["ms"] for a,b in zip(rows,rows[1:]) if base.connected(a,b)
                        and held(a) and held(b) is False), None)
    actor_off = first_number(rows, "actorStoppedAt")
    graph_off = first_number(rows, "graphStoppedAt")
    if actor_off is None:
        actor_off = edge("vanilla", False, stop if stop is not None else release)
    if graph_off is None:
        graph_off = edge("animationSprint", False, stop if stop is not None else release)
    counts = {k: total(pulse(r,k) for r in rows) for k in PULSES}
    ordered = bool(entry and end and end["frame"] >= entry["frame"] and
                   (start is None or stop is None or stop >= start))
    paired = ordered if identity else None
    clear = bool(confirmed and end and confirmed["frame"] >= end["frame"])
    if clear and any(flag(confirmed,k) for k in ("actorSprintAfter","graphSprintAfter")):
        clear = False
    def delay(begin, finish):
        return elapsed(begin, finish) if not gaps else None

    return dict(identity=identity, first=rows[0]["frame"], last=rows[-1]["frame"],
                observed_gaps=gaps, pulses=counts, outcome=result,
                accepted_pair=paired, observed_ordered_receipts=ordered,
                stop_confirmed_after_pair=clear if paired else None,
                release_ms=release, start_ms=start, stop_ms=stop,
                graph_activation_ms=delay(start,activation), actor_activation_ms=delay(start,actor),
                release_to_stop_ms=delay(release,stop), stop_to_actor_clear_ms=delay(stop,actor_off),
                stop_to_graph_clear_ms=delay(stop,graph_off),
                release_to_actor_clear_ms=delay(release,actor_off),
                release_to_graph_clear_ms=delay(release,graph_off))


def held(row):
    return flag(row,"physicalSprintInput" if "physicalSprintInput" in row else "sprint")


def movement_off(row):
    mask = base.number(row, "movementInput")
    if mask is not None and mask.is_integer() and 0 <= mask <= 15:
        return mask == 0
    return None


def camera_offset(row):
    raw = [row.get("cameraRelative"+axis) for axis in "XYZ"]
    if not any(x in (None,"","Unknown") for x in raw):
        pos = tuple(map(float,raw))
        if all(math.isfinite(x) for x in pos):
            return pos


def point(row):
    # -1 is a valid world coordinate, even though it also denotes unknown flags.
    if any(row.get(axis) in (None,"","Unknown","nan") for axis in ("x","y")):
        return None
    xy = float(row["x"]),float(row["y"])
    return xy if all(math.isfinite(v) for v in xy) else None


def releases(rows):
    """Consecutive off-input actor runs. Include truncated runs, label unobserved edges."""
    spans = []
    i = 0
    while i < len(rows):
        a = rows[i]
        if held(a) is not False or a["vanilla"] != "1" or a["camera"] != "3P":
            i += 1
            continue
        j = i+1
        while (j < len(rows) and base.connected(rows[j-1],rows[j]) and
               held(rows[j]) is False and rows[j]["vanilla"] == "1"):
            j += 1
        run = rows[i:j]
        previous = rows[i-1] if i and base.connected(rows[i-1],a) else None
        duration = run[-1]["ms"]-a["ms"]
        points = [point(r) for r in run]
        measured = len(run)>1 and None not in points and all(
            r["reason"] not in ("loading","cell","menu","camera") for r in run)
        path = sum(math.dist(p,q) for p,q in zip(points,points[1:])) if measured else None
        increments = [base.number(r,"observedHorizontalDisplacement") for r in run[1:]]
        recorded = sum(increments) if increments and all(v is not None and v>=0 for v in increments) else None
        spans.append(dict(first=a["frame"],last=run[-1]["frame"],identity=key(a),
            release_observed=bool(previous and held(previous)), duration_ms=duration,
            suspect=duration>SUSPECT_MS, horizontal_path=path,
            reported_horizontal_path=recorded,
            displacement=math.dist(points[0],points[-1]) if measured else None,
            path_per_s=1000*path/duration if measured else None,
            shift_off_graph_on=base.count(run,"animationSprint"),
            movement_input_off=total(movement_off(r) for r in run),
            wof_writes=base.count(run,"wofAccelerationApplied"),
            ap_before=base.number(a,"ap"),ap_after=base.number(run[-1],"ap"),
            reasons=base.histogram(run,"reason")))
        i = j
    return spans


def overlap(rows):
    def debit(r,field):
        value = base.number(r,field)
        return value > 0 if value is not None else None

    def both(a,b):
        return a and b if a is not None and b is not None else None

    def paired(test):
        return dict(writes=total(both(test(r), flag(r,"wofAccelerationApplied")) for r in rows),
                    debits=total(both(test(r),debit(r,"wofAPDrained")) for r in rows))

    return dict(actor_sprint=paired(lambda r: flag(r,"vanilla")),
        graph_sprint=paired(lambda r: flag(r,"graphSprintAfter" if "graphSprintAfter" in r else "animationSprint")),
        vanilla_owner=paired(lambda r: r["sprintOwner"]=="Vanilla" if "sprintOwner" in r else None),
        external=paired(lambda r: flag(r,"external")),
        first_person=paired(lambda r: r["camera"]=="1P"),
        zk_candidates=paired(lambda r: r["zkMovementState"].endswith("Candidate")
            if "zkMovementState" in r else None),
        zk_states=base.histogram(rows,"zkMovementState"),
        external_reasons=base.histogram(rows,"externalYieldReason",("none",)),
        ap_owners=base.histogram(rows,"apDrainOwner"),
        wof_debits=total(debit(r,"wofAPDrained") for r in rows),
        simultaneous_debits={k:total(both(debit(r,"wofAPDrained"),debit(r,k)) for r in rows)
                             for k in ("vanillaAPDrained","externalAPDrained")})


def cameras(rows):
    changes = []
    offsets = []
    for a,b in zip(rows,rows[1:]):
        if not base.connected(a,b):
            continue
        before,after = base.number(a,"worldFOV"),base.number(b,"worldFOV")
        if before is not None and after is not None and abs(after-before)>1e-4:
            changes.append(dict(frame=b["frame"], delta=after-before, reason=b["reason"],
                                identity=key(b), owner=b.get("sprintOwner")))
        left,right = camera_offset(a),camera_offset(b)
        if left and right:
            offsets.append(math.dist(left,right))
    gate = "cameraGate" if "cameraGate" in rows[0] else "graphSprintCamera"
    return dict(gate=base.histogram(rows,gate), camera_states=base.histogram(rows,"camera"),
                relative_offset_step=stats(offsets),
                animator_nonzero=total(abs(x)>1e-4 if (x:=base.number(r,"fovAnimator")) is not None
                                       else None for r in rows),
                world_fov_changes=changes if any(base.number(r,"worldFOV") is not None for r in rows) else None)


def analyze(path):
    rows = base.load(base.locate(path))
    tracked = "requestID" in rows[0] and "sprintGeneration" in rows[0]
    totals = {event: total(pulse(r,event) for r in rows) for event in PULSES}
    records = []
    if tracked:
        groups = defaultdict(list)
        for r in rows:
            if (identity:=key(r)) is not None:
                groups[identity].append(r)
        records = [lifecycle(group,k) for k,group in groups.items()]
    else:
        # No invented IDs. Stop at a gap, another start or an actual graph/actor clear.
        for i,r in enumerate(rows):
            if not pulse(r,"startAccepted"):
                continue
            span = [r]
            active = False
            for j in range(i+1,len(rows)):
                nxt = rows[j]
                if not base.connected(span[-1],nxt) or pulse(nxt,"startAccepted"):
                    break
                span.append(nxt)
                if nxt.get("animationSprint")=="1" or nxt["vanilla"]=="1":
                    active = True
                if active and nxt.get("animationSprint")==nxt["vanilla"]=="0":
                    break
            records.append(lifecycle(span,None))

    def duplicate(k):
        return sum(max(0,(r["pulses"][k] or 0)-1) for r in records) if tracked else None

    samples = [x for x in records if x["pulses"]["startAccepted"]]
    missing = [x for x in samples if not x["observed_ordered_receipts"] and x["outcome"]!="nativeEnded"]
    durations = {field: stats(e[field] for e in samples) for field in (
        "graph_activation_ms","actor_activation_ms","release_to_stop_ms","stop_to_actor_clear_ms",
        "stop_to_graph_clear_ms","release_to_actor_clear_ms","release_to_graph_clear_ms")}
    intervals = releases(rows)
    changes = [r for r in rows if r.get("sprintOwner") != r.get("previousSprintOwner")]
    delayed = {key(r) for r in rows if key(r) and flag(r,"delayedActivation")}
    return dict(session=rows[0]["session"], release=rows[0].get("releaseTag"),
        mode=rows[0].get("animationMode"), rows=len(rows), through=rows[-1]["timestamp"],
        gaps=sum(not base.connected(a,b) for a,b in zip(rows,rows[1:])),
        matching="session+sprintGeneration+requestID" if tracked else "historical temporal observations only",
        pulses=totals, owners=base.histogram(rows,"sprintOwner"),
        owner_changes=base.histogram(changes,"ownershipChangeReason",("none",)),
        duplicate_pulses={k:duplicate(k) for k in PULSES} if tracked else None,
        accepted_pairs=sum(x["accepted_pair"] for x in records) if tracked else None,
        confirmed_pairs=sum(bool(x["stop_confirmed_after_pair"]) for x in records) if tracked else None,
        orphan_event_rows=sum(key(r) is None and any(pulse(r,k) for k in PULSES)
                              for r in rows) if tracked else None,
        stop_without_start=sum(bool(x["pulses"]["stopAccepted"] and not x["accepted_pair"])
                               for x in records) if tracked else None,
        outcomes=dict(Counter(x["outcome"] for x in records if x["outcome"])) if tracked else None,
        starts_without_observed_stop=len(missing) if totals["startAccepted"] is not None else None,
        starts_without_stop_dispatch=sum(x["pulses"]["stopDispatched"]==0 for x in samples
            if x["outcome"]!="nativeEnded") if totals["stopDispatched"] is not None else None,
        pending_or_truncated=sum(x["outcome"] in (None,"pending") for x in missing) if tracked else None,
        missing_terminal_stop=sum(x["outcome"] not in (None,"pending") for x in missing) if tracked else None,
        stop_pending_samples=base.count(rows,"stopPending"),
        delayed_activation=len(delayed) if tracked and "delayedActivation" in rows[0] else None,
        recoveries=base.count(rows,"recoveryRequested"),
        recovery_results=base.histogram(rows,"recoveryResult",("none",)),
        timing=durations, lifecycles=records, releases=intervals,
        suspect_threshold_ms=SUSPECT_MS, suspect_frames=[r["first"] for r in intervals if r["suspect"]],
        shift_off_actor_ms=stats(r["duration_ms"] for r in intervals),
        shift_off_displacement=stats(r["displacement"] for r in intervals),
        neutral_intervals=base.release_intervals(rows,True),
        overlap=overlap(rows), camera=cameras(rows))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source",nargs="?",type=Path,default=base.location())
    parser.add_argument("--json",action="store_true")
    args = parser.parse_args()
    try:
        result = analyze(args.source)
        if args.json:
            print(json.dumps(result,indent=2,allow_nan=False))
        else:
            for name,value in result.items():
                if name in ("lifecycles","releases","neutral_intervals"):
                    if value is not None:
                        print(name,len(value),"intervals. Use --json for evidence.")
                else:
                    print(name,json.dumps(value,allow_nan=False))
            print("Recorded bursts only. Null means unknown. Historical times use sample timestamps.")
            print("Actor activity >500 ms after key-up is a suspect, not proof of ownership.")
            print("ZK candidates are unconfirmed. Actor overlap alone cannot establish AP double drain.")
        return 0
    except (ValueError, OSError, csv.Error, OverflowError) as exc:
        print("Ownership analysis failed",exc,file=sys.stderr)
        return 2


if __name__=="__main__":
    sys.exit(main())
