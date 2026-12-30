"""Follow missing current writes, renewed native graph activity and uninterrupted input gaps."""
from collections import Counter

if __package__:
    from . import time_scale
else:
    import time_scale

bench = time_scale.bench


def held(r):
    return (bench.diag.held(r) and r["_d"] in bench.base.AXES and r.get("sprintIntent") == "1"
            and r.get("sprintSessionID") not in (None, "", "0", "Unknown")
            and r["reason"] == "none" and r["ground"] == "1" and r["camera"] == "3P"
            and not bench.external(r) and not any(r.get(k) == "1" for k in (
                "exhausted", "isAiming", "isFiring", "isReloading", "primaryHeld", "secondaryHeld")))


def linked(a, b):
    # The gunState posture itself changes during a native/Omni handoff.
    return time_scale.connected(a, b) and all(a.get(k) == b.get(k) for k in (
        "sprintSessionID", "sprintGeneration", "actorIdentity", "cellIdentity", "graphIdentity",
        "weaponForm"))


def observed(r):
    if r.get("poseGraphState") == "48":
        return "Omni"
    if r.get("graphSprint") == "1":
        return "Native"
    if r.get("graphSprint") == "0" and r.get("poseGraphState") not in (None, "-1", "Unknown", ""):
        return "Off"
    return "Unknown"


def missing(r):
    return any(r.get(k) == "NoCurrentWrite" for k in (
        "animationFailureReason", "animationEntryRejectReason", "animationCancelReason"))


def gaps(rows):
    gap = previous = None
    for r in rows:
        if previous is None or not linked(previous, r) or not held(r) or not held(previous):
            gap = None
        elif observed(r) == "Off" and observed(previous) in ("Omni", "Native"):
            gap = dict(first=r["frame"], ms=r["ms"], source=observed(previous),
                       direction=r["_d"], no_current_write=False)
        if gap:
            gap["no_current_write"] |= missing(r)
            if observed(r) in ("Omni", "Native"):
                yield dict(gap, next_frame=r["frame"], returned=observed(r), return_direction=r["_d"],
                           gap_ms=r["ms"] - gap["ms"])
                gap = None
            elif observed(r) == "Unknown":
                gap = None
        previous = r


def track(rows, i):
    first = rows[i]
    event = dict(frame=first["frame"], direction=first["_d"], request=first.get("requestID"),
                 reason=first.get("noCurrentWriteReason", first.get("speedRejectReason")),
                 next_write=None, next_write_ms=None, await_new_intent=0, waiting_updates=0,
                 native_graph_recovery=False, retry_attempts=0, pose_return_ms=None,
                 outcome="incomplete", forward_end=None)
    forward = held(first) and first["_d"] == "F"
    retry_ticket = None
    for j in range(i + 1, len(rows)):
        r = rows[j]
        if not linked(rows[j-1], r):
            event["outcome"] = "gapOrNewContext"
            break
        if not held(r):
            event["outcome"] = "intentOrSafetyStop"
            break
        if forward and r["_d"] != "F":
            forward = False
            event["forward_end"] = r["frame"]
        if forward:
            if event["next_write"] is None and r.get("unifiedApplied") == "1":
                event.update(next_write=r["frame"], next_write_ms=r["ms"] - first["ms"])
            event["await_new_intent"] += r.get("animationFallbackReason") == "awaitNewIntent"
            event["waiting_updates"] += r.get("waitingForValidWrite") == "1"
            if r.get("startRequested") == "1":
                event["retry_attempts"] += 1
                retry_ticket = r.get("requestID")
        pose = observed(r)
        if pose == "Unknown":
            event["outcome"] = "lostGraphEvidence"
            break
        if pose != "Off":
            # A private pose after a turn is not recovery of a native forward request.
            recovered = (forward and pose == "Native" and r.get("startConfirmed") == "1"
                         and event["next_write"] is not None and retry_ticket not in (None, "", "0", "Unknown")
                         and retry_ticket == r.get("requestID"))
            event.update(native_graph_recovery=recovered, outcome=pose, returned=r["frame"],
                         pose_return_ms=r["ms"] - first["ms"])
            break
    return event


def analyze(rows):
    rows = bench.prepare(rows)
    failures = [track(rows, i) for i, r in enumerate(rows) if missing(r)]
    # A retry can itself lose a write. Never count one confirmed Graph edge
    # as two independent recoveries of the original request.
    retries = {r["frame"] for r in rows if (bench.num(r, "animationRetryCount") or 0) > 0}
    eligible = [e for e in failures if e["next_write"] is not None and e["frame"] not in retries]
    recovered = [e for e in eligible if e["native_graph_recovery"]]
    spans = list(gaps(rows))
    conflicts = [dict(frame=r["frame"], request=r.get("requestID"),
                      session=r.get("sprintSessionID"), direction=r["_d"],
                      reason=r.get("animationCancelReason"), speed_guard=r.get("speedRejectReason"))
                 for r in rows if r.get("ownershipResult") == "ownershipConflict"]
    summary = dict(no_current_write=len(failures), renewed_forward_write=len(eligible),
                   native_graph_recovered=len(recovered), recovery_rate=bench.ratio(len(recovered), len(eligible)),
                   await_new_intent_updates=sum(r.get("animationFallbackReason") == "awaitNewIntent" for r in rows),
                   awaiting_after_valid_write=[e["frame"] for e in eligible if e["await_new_intent"]],
                   waiting_updates=sum(r.get("waitingForValidWrite") == "1" for r in rows),
                   retry_results=dict(Counter(r["animationRetryResult"] for r in rows if
                       r.get("animationRetryResult") not in (None, "none", "", "Unknown"))),
                   native_events={k:sum(r.get(k) == "1" for r in rows)
                                  for k in ("startRequested", "startDispatched", "startAccepted", "startConfirmed")},
                   ownership_conflicts=len(conflicts),
                   held_graph_gaps_ms=bench.stats(g["gap_ms"] for g in spans))
    return dict(session=rows[0]["session"], release=rows[0].get("releaseTag"), rows=len(rows),
                summary=summary, failures=failures, gaps=spans, conflicts=conflicts,
                limits="Recovery denominator requires a subsequent valid forward write after an initial "
                       "failure while held. Missing writes count all attempts. Gaps require observed off and re-entry in "
                       "the same uninterrupted input span. Graph data cannot establish visual output.")


if __name__ == "__main__":
    time_scale.cli(analyze, __doc__, "animation_reentry")
