"""E4.6+ unified speed audit. Keeps refused writes in uninterrupted held-input measurements."""
from collections import Counter, defaultdict
import csv
import math

if __package__:
    from . import animation_reentry, time_scale, zk_trials
else:
    import animation_reentry, time_scale, zk_trials

bench = time_scale.bench
num, ratio, stats = bench.num, bench.ratio, bench.stats
AXES = bench.base.AXES


def written(row):
    return row.get("unifiedApplied") == "1"


def rejected(row):
    return row.get("speedRejectReason") == "externalSpeed"


def ownership(rows):
    rejected_rows = [r for r in rows if rejected(r)]
    known = any(r.get("externalSpeedDetected") in ("1", "0") for r in rows)
    candidates = [r for r in rows if r.get("externalSpeedDetected") == "1"]
    bypassed = [r for r in candidates if r.get("externalSpeedBypassed") == "1"]
    self_frames = [r for r in candidates if r.get("ownershipClass") == "SelfResidualConfirmed"]
    external = [r for r in rows if r.get("ownershipClass") == "ExternalMovementConfirmed"]
    unknown = [r for r in rejected_rows if r.get("ownershipClass") not in
               ("SelfResidualConfirmed", "ExternalMovementConfirmed")]
    invalid = [r["frame"] for r in bypassed if r.get("ownershipClass") != "SelfResidualConfirmed"
               or r.get("ownershipValid") != "1" or r.get("residualMatched") != "1"
               or bench.external(r)]
    return dict(samples=len(rows), writes=sum(map(written, rows)), blocked=len(rejected_rows),
                detected=len(candidates) if known else None,
                confirmed_self=len(self_frames) if known else None,
                confirmed_external=len(external) if known else None,
                external_movement_updates=sum(map(bench.external, rows)),
                bypassed=len(bypassed) if known else None,
                bypassed_and_written=sum(map(written, bypassed)) if known else None,
                blocked_unknown=len(unknown), suspect_bypass_frames=invalid,
                confirmed_self_blocked=[r["frame"] for r in self_frames if rejected(r)],
                blocked_reasons=dict(Counter(r.get("ownershipRejectReason", "Unknown") for r in rejected_rows)),
                bindings=dict(Counter(r.get("ownershipBinding", "Unknown") for r in rows)),
                classes=dict(Counter(r.get("ownershipClass", "Unknown") for r in candidates)),
                abs_error=stats(num(r, "residualAbsoluteError") for r in self_frames))


def alternating(rows):
    pairs = defaultdict(list)
    for a, b in zip(rows, rows[1:]):
        if (time_scale.connected(a, b) and a["_state"] == b["_state"] == "Sprint"
                and a["_d"] == b["_d"] and a["_d"] in AXES
                and a.get("inertiaState") == b.get("inertiaState") == "Cruise"
                and all(a.get(k) == b.get(k) for k in ("sprintSessionID", "weaponForm", "cellIdentity"))):
            pairs[a["_d"]].append((a, b))
    result = {}
    for d in AXES:
        values = pairs[d]
        switched = sum(written(a) != written(b) for a, b in values)
        rejected_switch = sum(written(a) and rejected(b) or rejected(a) and written(b)
                              for a, b in values)
        result[d] = dict(pairs=len(values), applied_flips=switched,
                         write_external_flips=rejected_switch,
                         flip_rate=ratio(switched, len(values)),
                         external_flip_rate=ratio(rejected_switch, len(values)))
    return result


def safe_sample(r):
    return (r["_state"] in bench.TARGETS and r["_d"] in AXES and r["dir"] == r["_d"]
            and r["ground"] == "1" and r["camera"] == "3P" and not bench.external(r)
            and r.get("gameplayReason") == "ok" and r.get("unifiedTail") != "1"
            and (num(r, "normalizedInputMagnitude") or 0) >= .99
            and (r["_state"] != "Sprint" or bench.diag.held(r))
            and r["yaw"] is not None and all(num(r, k) is not None for k in ("x", "y")))


def samples(rows):
    """Measure [A,B] using A's command and B's dt. Never gate on write receipt or owner."""
    elapsed, previous = 0., None
    for a, b in zip(rows, rows[1:]):
        if not (time_scale.connected(a, b) and safe_sample(a) and safe_sample(b)
                and b["_sim"] and b["_sim"] <= 100 and all(a.get(k) == b.get(k) for k in (
                    "_state", "_d", "weaponForm", "gunState", "cellIdentity", "actorIdentity",
                    "godMode", "gameplayModifier", "configuredTargetSpeed"))):
            elapsed, previous = 0., None
            continue
        dt = b["_sim"] / 1000.
        real = (b["ms"] - a["ms"]) / 1000.
        if elapsed >= 250. - bench.EPS:
            dx, dy = (num(b, k) - num(a, k) for k in ("x", "y"))
            xy = math.hypot(dx, dy)
            theta = math.degrees(math.atan2(dx, dy) - a["yaw"])
            err = abs(bench.da.wrap(theta - bench.da.TARGET[a["_d"]])) if xy > .001 else None
            speed = xy / dt
            change = abs(speed - previous) if previous is not None else None
            previous = speed
            yield a, dict(xy=xy, dt=dt, real=real, sim_speed=speed, wall_speed=xy/real,
                          error=err, delta=change, blocked=rejected(a), wrote=written(a))
        elapsed += b["_sim"]


def directions(rows):
    profiles = defaultdict(list)
    for r, step in samples(rows):
        key = (r["weaponForm"], r.get("gunState"), r.get("godMode"), num(r, "gameplayModifier"),
               r["_state"], r["_d"], num(r, "configuredTargetSpeed"))
        profiles[key].append((r, step))
    result = []
    for key, entries in profiles.items():
        def total(k):
            return sum(step[k] for _, step in entries)

        def observed(k):
            return stats(step[k] for _, step in entries)

        def command(k):
            points = [(num(r, k), step["dt"]) for r, step in entries if num(r, k) is not None]
            return ratio(sum(v*t for v, t in points), sum(t for _, t in points))

        distance = total("xy")
        sim, real = total("dt"), total("real")
        target = key[-1]
        if target:
            target *= bench.direction_factor(entries[0][0], command("directionalMultiplier"))
        output = command("filterOutputSpeed")
        delta = observed("delta")
        result.append(dict(zip(("weapon", "gun", "tgm", "modifier", "state", "direction", "target"), key),
            n=len(entries), game_s=sim, real_s=real, distance=distance,
            writes=total("wrote"), blocked=total("blocked"),
            xy_game=distance/sim, xy_wall=distance/real, directional_target=target,
            target_pct=ratio(100*distance/sim, target),
            real_target_pct=ratio(100*distance/real, target), output_gain=ratio(distance/sim, output),
            raw=command("originalEngineSpeed"), command=command("speedCommand"),
            incoming=command("filterInputSpeed"), output=output,
            step_game_speed=observed("sim_speed"), step_wall_speed=observed("wall_speed"),
            absolute_heading_error=observed("error"), absolute_step_delta=delta,
            delta_p99_frames=[r["frame"] for r, s in entries if s["delta"] is not None
                              and s["delta"] > 0 and s["delta"] >= delta["p99"]]))
    return result


def costs(rows):
    free = [r for r in rows if r.get("apDrainResult") == "FreeCost"]
    ap = bench.base.analyze_ap(rows)
    return dict(free_updates=len(free), free_reason=dict(Counter(
                    r.get("freeCostReason", "Unknown") for r in free)),
                free_values={k:stats(num(r, k) for r in free) for k in (
                    "enduranceBase", "enduranceCurrent", "costWeight", "costBeforePerk",
                    "costAfterPerk", "costQuote", "costFinal", "costWeightMult", "costWeightBase",
                    "costEndBase", "costEndMult",
                    "costDrainMult", "actionPointsRate")},
                tgm_updates=ap["god_mode_rows"], confirmed=ap["confirmed_debits"],
                unconfirmed=ap["unconfirmed_debits"], spent=ap["gross_wof_debit"],
                measured_depletions=ap["measured_depletions"], violations=ap["violation_frames"],
                paid_test="OBSERVED" if ap["confirmed_debits"] else "NOT TESTED")


def zk_report(path, session):
    if not path:
        return None
    sibling = path.with_name(path.name.removesuffix(".transitions.csv") + ".csv")
    if not sibling.is_file():
        return dict(status="no primary CSV")
    try:
        result = zk_trials.correlate(sibling, live=True)
    except (ValueError, KeyError, OSError, csv.Error) as exc:
        return dict(status="unavailable", reason=str(exc))
    if result["session"] != session:
        return dict(status="session mismatch")
    return dict(status=result["match"], log=result["log"], directions=result["slide_directions"])


def analyze(rows, path=None):
    benchmark = bench.analyze(rows)
    animation = animation_reentry.analyze(rows)
    clocks = time_scale.analyze(rows)
    rows = bench.prepare(rows)
    session = rows[0]["session"]
    sprint = [r for r in rows if r["_state"] == "Sprint"]
    profiles = directions(rows)
    alternating_pairs = alternating(rows)
    summary = dict(all_states=ownership(rows), sprint=ownership(sprint),
                   blocked_by_state=dict(Counter(r["_state"] for r in rows if rejected(r))),
                   cruise_flips={d:f"{p['applied_flips']}/{p['pairs']}" for d, p in alternating_pairs.items()},
                   held_sprint=[{k:v for k, v in p.items() if k in (
                       "weapon","gun","tgm","modifier","direction","n","output","xy_game","xy_wall","target_pct")}
                       for p in profiles if p["state"] == "Sprint"],
                   animation=animation["summary"], clocks=clocks["summary"], ap=costs(rows),
                   strict=[{k:g[k] for k in ("weapon","gun_state","state","status")}
                           for g in benchmark["strict"]], safety=benchmark["safety"]["status"])
    return dict(session=session, release=rows[0].get("releaseTag"), rows=len(rows), summary=summary,
                cruise=alternating_pairs, held_input=profiles,
                strict=benchmark["strict"], exclusions=benchmark["exclusions"],
                safety=benchmark["safety"], animation=animation, clocks=clocks,
                zk=zk_report(path, session),
                limits="Exploratory held-input rates sum path XY after 250 ms game warmup, including refused writes "
                       "and slopes. Rate distributions and deltas use individual intervals and are sensitive to sampling. "
                       "Old captures lack live ownership and AP provenance. External state flags do not identify speed "
                       "authors. Strict speed checks are inherited from speed_benchmark. Neither test verifies animation.")


if __name__ == "__main__":
    time_scale.cli(analyze, __doc__, "speed_ownership", include_path=True)
