"""AP evidence from one transition stream. Deltas are signed, later minus earlier.

The observed AP on frame n is sampled BEFORE the debit on frame n. Therefore
the net change n -> n+1 includes n's receipt, not the one on n+1. Positive
residuals cannot distinguish regeneration, perks or external AP changes.
"""
from collections import Counter
import math
from statistics import median


MISSING = (None, "", "Unknown", "nan")
EPS = 0.0005  # round-trip precision of CSV float readings
STATES = ("ordinary", "vanilla", "WOF", "release", "possible_external", "god_mode", "free_cost")
LIMITS = ("apUnconfirmed", "apUnconfirmedWindow", "apVerificationCooldown",
          "apCostUnknown", "apCallUnavailable", "invalidMultiplier")


def number(row, key):
    raw = row.get(key)
    if raw in MISSING:
        return None
    x = float(raw)
    return x if math.isfinite(x) else None


def histogram(rows, key):
    values = Counter(r[key] for r in rows if r.get(key) not in MISSING)
    return dict(values) if values else None


def god_mode(row):
    # Only the native observation authorizes zero AP. An owner label or a
    # positive balance with no debit cannot retroactively establish TGM.
    return row.get("godMode") == "1"


def free_cost(row):
    return (row.get("apDrainResult") == "FreeCost" or
            row.get("apOwner") == "freeCost" or row.get("apDrainOwner") == "freeCost")


def linked(a, b):
    return (a is not None and b is not None and int(b["frame"]) == int(a["frame"])+1
            and 0 < float(b["ms"])-float(a["ms"]) < 120 and god_mode(a)==god_mode(b)
            and all(a.get(k) not in MISSING and a[k] == b.get(k)
                    for k in ("epochId", "weaponForm", "camera")))


def state(r, release_end):
    if r.get("camera") != "3P":
        return None
    if god_mode(r):
        return "god_mode"
    if free_cost(r):
        return "free_cost"
    if (r.get("external") == "1" or r.get("externalMovementDetected") in ("candidate", "graphDriven")
            or r.get("externalAnimationState") == "1" or r.get("reason") == "external"):
        return "possible_external"
    if r.get("ground") != "1" or r.get("reason") != "none":
        return None
    if r.get("vanilla") == "1":
        return "vanilla"
    if r.get("vanilla") != "0":
        return None
    if r.get("sprint") == "1" and r.get("wofAccelerationApplied") == "1":
        return "WOF"
    if r.get("sprint") == "0":
        if float(r["ms"]) <= release_end:
            return "release"
        if (r.get("run") == "1" and r.get("wofAccelerationApplied") == "0"
                and r.get("dir") in ("F","FR","R","BR","B","BL","L","FL")):
            return "ordinary"
    return None


def balance(rows):
    """Within-state intervals only. Exclude transitions, gaps and invalid clocks."""
    totals = {name: Counter() for name in STATES}
    previous = owner = None
    release_end = -1
    for r in rows:
        contiguous = linked(previous, r)
        if not contiguous or r.get("sprint") != "0":
            release_end = -1
        elif previous.get("sprint") == "1" and owner in ("vanilla", "WOF"):
            release_end = float(r["ms"])+500
        kind = state(r, release_end)
        if kind not in ("ordinary", "release"):
            release_end = -1
        if contiguous and owner == kind and kind:
            dt = number(r, "apGameDt")
            a, b = number(previous, "ap"), number(r, "ap")
            if dt is not None and 0 < dt <= .15 and a is not None and b is not None:
                stats = totals[kind]
                stats["intervals"] += 1
                stats["game_seconds"] += dt
                stats["net_change"] += b-a
                debit = number(previous, "wofAPDrained")
                if debit is not None:
                    stats["known"] += 1
                    stats["gross"] += debit
                    stats["positive_residual_intervals"] += int(b-a+debit > EPS)
        previous, owner = r, kind
    output = {}
    for kind, stats in totals.items():
        n, seconds = stats["intervals"], stats["game_seconds"]
        complete = n > 0 and n == stats["known"]
        output[kind] = dict(intervals=n, game_seconds=seconds, net_change=stats["net_change"] if n else None,
                            net_per_game_second=stats["net_change"]/seconds if n else None,
                            wof_gross=stats["gross"] if complete else None,
                            wof_gross_per_game_second=stats["gross"]/seconds if complete else None,
                            positive_residual_intervals=stats["positive_residual_intervals"] if complete else None)
    return output


def blocks(rows):
    """Measure recovery only on uninterrupted Sprint holds, never across a re-press."""
    trials = []
    current = None
    prev = None
    for r in rows:
        contiguous = linked(prev, r)
        if current and (not contiguous or r.get("sprint") != "1" or r.get("vanilla") != "0"
                        or r.get("reason") not in ("limited", "none", "exhausted")
                        or state(r, -1) == "possible_external"):
            current["end"] = "interrupted" if contiguous else "coverageGap"
            current = None
        guard = r.get("guard")
        limited = r.get("reason") == "limited" and guard in LIMITS
        if limited and current is None:
            current = dict(frame=int(r["frame"]), start_ms=float(r["ms"]), guard=guard,
                           positive_ap_lockout=None, resumed_output_ms=None,
                           recovery_ms=None, end="unobserved",
                           onset_known=contiguous and not (prev.get("reason") == "limited"
                                                           and prev.get("guard") in LIMITS))
            trials.append(current)
        if current:
            elapsed = float(r["ms"])-current["start_ms"]
            # A legacy false lockout requires a flat invocation with AP left
            # AND an immediate next positive AP sample marked release-required.
            if int(r["frame"]) == current["frame"]+1 and current["guard"] == "apUnconfirmed":
                before, after = number(prev, "wofAPBefore"), number(prev, "wofAPAfter")
                now = number(r, "ap")
                if None not in (before, after, now):
                    current["positive_ap_lockout"] = (
                        before > 0 and after >= before and now > 0 and guard == "apReleaseRequired")
            if guard == "apReleaseRequired":
                current["end"] = "releaseRequired"
                current = None
            elif guard in ("apEmpty","apHoldBudget"):
                current["end"] = guard
                current = None
            elif current["onset_known"] and not limited and elapsed>0:
                if r.get("wofAccelerationApplied") == "1" and current["resumed_output_ms"] is None:
                    current["resumed_output_ms"] = elapsed
                if (number(r, "wofAPDrained") or 0) > 0:
                    current["recovery_ms"] = elapsed
                    current["end"] = "confirmedDebit"
                    current = None
        prev = r
    return trials


def analyze_ap(rows):
    """Return JSON-safe AP statistics for validated transition CSV rows."""
    for key in ("session", "pluginVersion", "forwardMode", "activePreset", "animationMode"):
        if len({r.get(key) for r in rows}) > 1:
            raise ValueError("Mixed sessions or settings")
    counts = Counter()
    violations = {"god_mode_debit": [], "free_cost_debit": [], "invalid_ap_write": []}
    prev = None
    for r in rows:
        if (number(r,"ms") is None or number(r,"frame") is None or
                prev and (int(r["frame"]) <= int(prev["frame"]) or float(r["ms"]) <= float(prev["ms"]))):
            raise ValueError("Invalid AP observation order")
        ap, paid = number(r, "ap"), number(r, "wofAPDrained")
        tgm = god_mode(r)
        if tgm:
            counts["god_mode"] += 1
            counts["god_mode_zero"] += int(ap == 0)
            counts["god_mode_known"] += int(paid is not None)
        if r.get("wofAccelerationApplied")=="1" and (
                (ap is not None and (ap<0 or (ap==0 and not tgm))) or (ap is None and tgm)):
            violations["invalid_ap_write"].append(int(r["frame"]))
        before, after = number(r, "wofAPBefore"), number(r, "wofAPAfter")
        requested = number(r, "apRequestedDrain")
        if paid is not None:
            if paid < 0:
                raise ValueError("Negative WOF debit")
            counts["known"] += 1
            counts["gross"] += paid
            counts["confirmed"] += int(paid > 0)
            if paid>0 and (tgm or free_cost(r)):
                violations["god_mode_debit" if tgm else "free_cost_debit"].append(int(r["frame"]))
        if requested is not None and requested > 0:
            counts["requests"] += 1
            counts["requested"] += requested
        if r.get("apDrainOwner") == "debitUnconfirmed" or r.get("apDrainResult") == "Pending":
            counts["unconfirmed"] += 1
        if before is not None and after is not None:
            counts["receipts"] += 1
            counts["receipt_depletion"] += int(before > 0 >= after and not tgm)
            counts["flat"] += int(abs(after-before) <= EPS)
            counts["rising"] += int(after-before > EPS)
            if paid is not None:
                counts["compared"] += 1
                counts["mismatches"] += int(abs(max(0., before-after)-paid) > EPS)
        zero = before is not None and after is not None and before > 0 >= after
        if linked(prev, r) and not tgm:
            previous = number(prev,"ap")
            prior_before, prior_after = number(prev,"wofAPBefore"), number(prev,"wofAPAfter")
            if previous is not None and ap is not None:
                counts["observations"] += 1
                if previous > 0 >= ap and (prior_after is None or prior_after > 0):
                    zero = True
            if None not in (prior_before, prior_after, ap):
                counts["followed"] += 1
                counts["next_up"] += int(ap-prior_after > EPS)
                counts["next_down"] += int(prior_after-ap > EPS)
                if (number(prev,"wofAPDrained") or 0) > 0:
                    counts["paid_followed"] += 1
                    counts["paid_next_up"] += int(ap-prior_after > EPS)
                fields = ("apVerifiedFrame","apAfterNextUpdate","apObservedDelta","apRecoveryObserved")
                logged = [number(r,k) for k in fields]
                if None not in logged and logged[0] != 0:
                    counts["compared_next"] += 1
                    observed = (int(prev["frame"]), ap, ap-prior_before, ap-prior_after)
                    counts["bad_next"] += int(any(abs(x-y)>EPS for x,y in zip(logged, observed)))
        counts["zero_crossings"] += int(zero and not tgm)
        prev = r

    trials = blocks(rows)
    delays = [b["recovery_ms"] for b in trials if b["recovery_ms"] is not None]
    evidence = counts["known"] or counts["receipts"]
    automatic = histogram(rows,"apAutomaticRecovery")
    suspect = [t["positive_ap_lockout"] for t in trials if t["guard"] == "apUnconfirmed"]
    has_guards = histogram(rows,"guard") and evidence
    return dict(
        god_mode_rows=counts["god_mode"] if any("godMode" in r for r in rows) else None,
        god_mode_zero_rows=counts["god_mode_zero"] if counts["god_mode"] else None,
        god_mode_debit_unknown_rows=counts["god_mode"]-counts["god_mode_known"] if counts["god_mode"] else None,
        violation_frames=violations,
        confirmed_debits=counts["confirmed"] if counts["known"] else None,
        unconfirmed_debits=counts["unconfirmed"] if histogram(rows,"apDrainOwner") or
                           histogram(rows,"apDrainResult") else None,
        gross_wof_debit=counts["gross"] if counts["known"] else None,
        requested_total=counts["requested"] if counts["requests"] else None,
        measured_depletions=counts["zero_crossings"] if counts["observations"] or counts["receipts"] else None,
        receipt_depletions=counts["receipt_depletion"] if counts["receipts"] else None,
        positive_ap_lockouts=sum(v is True for v in suspect)
                             if has_guards and counts["receipts"] and (not suspect or
                                 any(v is not None for v in suspect)) else None,
        unresolved_legacy_blocks=suspect.count(None) if has_guards else None,
        temporary_blocks=sum(t["onset_known"] and t["guard"] != "apUnconfirmed" for t in trials)
                         if has_guards else None,
        median_recovery_ms=median(delays) if delays else None,
        automatic_recoveries=automatic.get("1",0) if automatic else None,
        statuses={key:histogram(rows,key) for key in ("godMode","apOwner","apDrainResult","apVerificationState","apFailureReason",
                  "apBlockedReason","apDrainOwner","apDuplicateDrainPrevented")},
        receipts=dict(count=counts["receipts"], flat=counts["flat"], increased=counts["rising"],
                      compared=counts["compared"], mismatches=counts["mismatches"] if counts["compared"] else None,
                      next_observed=counts["followed"], next_increases=counts["next_up"], next_decreases=counts["next_down"],
                      confirmed_followed=counts["paid_followed"], confirmed_next_increases=counts["paid_next_up"],
                      logged_next_compared=counts["compared_next"],
                      logged_next_mismatches=counts["bad_next"] if counts["compared_next"] else None),
        by_state=balance(rows), block_trials=trials)
