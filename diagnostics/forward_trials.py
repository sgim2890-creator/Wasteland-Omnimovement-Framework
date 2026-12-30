"""Compare WOF captures without pooling sessions. All times are in milliseconds."""
import argparse
from collections import Counter, defaultdict
import csv
import json
import math
from pathlib import Path
from statistics import median
import sys

if __package__:
    from . import inertia
else:
    import inertia

AXES = inertia.AXES
BINS = ((0, 50), (50, 100), (100, 200), (200, 500), (500, 1000))
SCENARIOS = {("None", "F"): "A", ("F", "F"): "B", ("L", "F"): "C", ("B", "F"): "D",
             ("FL", "F"): "E", ("F", "L"): "F", ("F", "B"): "G"}


def _num(p, field):
    n = inertia.number(p.row.get(field))
    if field=="fovAdjustEnabled" and n not in (0, 1):
        return None
    return n


def _max(values):
    return max((v for v in values if v is not None), default=None)


def _median(values):
    data = [v for v in values if v is not None]
    return median(data) if data else None


def _vector(p, prefix):
    values = tuple(_num(p, prefix+k) for k in "XYZ")
    return None if None in values else values


def _relative(p):
    offset = _vector(p, "cameraRelative")
    if offset:
        return offset
    # Derive from positions only when all six coordinates were sampled together.
    pos, player = _vector(p, "camera"), (p.x, p.y, _num(p, "z"))
    if pos and None not in player:
        return tuple(c-u for c, u in zip(pos, player))


def _yaw_local(p):
    # Same horizontal axes as the movement analysis. A normal mouse turn can
    # change the relative world vector even with a stationary camera arm.
    offset, yaw = _relative(p), _num(p,"yaw")
    if offset and yaw is not None:
        x,y,z = offset
        return x*math.cos(yaw)-y*math.sin(yaw), x*math.sin(yaw)+y*math.cos(yaw), z


def _placement_gap(p):
    # This delta is observable. Collision as its cause is not established.
    a, b = _vector(p, "camera"), _vector(p, "preCollision")
    if a and b:
        return tuple(i-j for i,j in zip(a,b))


def _delta(a, b, key, angle=False):
    x, y = _num(a, key), _num(b, key)
    if x is None or y is None:
        return None
    return abs(math.degrees(math.remainder(y-x, math.tau))) if angle else abs(y-x)


def _track(points, i, horizon=1000):
    """Follow one command. Never cross a new direction or a lost input frame."""
    edge = prev = points[i]
    yield edge
    for j in range(i+1, len(points)):
        q = points[j]
        if (q.ms-edge.ms > horizon or not inertia.connected(prev, q)
                or edge.dir != q.dir or edge.sprint != q.sprint):
            break
        yield q
        prev = q


def _first(series, test):
    return next((p.ms-series[0].ms for p in series if test(p)), None)


def _camera(a, series):
    # Position and angles are relative to the last pre-edge frame. Numeric fields
    # that were never instrumented (e.g. FOV in 0.2.0) remain JSON null.
    start = series[0].ms
    vectors = {"relative_offset":_relative, "yaw_local_offset":_yaw_local, "placement_gap":_placement_gap}
    windows = []
    for lo, hi in BINS:
        rows = [p for p in series if lo <= p.ms-start < hi]
        window = dict(begin_ms=lo, end_ms=hi, samples=len(rows))
        for key, name in (("worldFOV", "world_fov"), ("candidateFOV", "candidate_fov"),
                          ("cameraFOV", "camera_fov"), ("fovAdjust", "adjust"),
                          ("fovAdjustEnabled", "adjust_enabled"), ("fovAnimator", "animator"), ("zoomOffset", "zoom"),
                          ("cameraDistance", "distance"), ("yaw", "yaw_deg"),
                          ("pitch", "pitch_deg"), ("actorYaw", "actor_yaw_deg"), ("z", "height")):
            window[name] = _max(_delta(a, p, key, name.endswith("_deg")) for p in rows)
        for name, get in vectors.items():
            ref = get(a)
            window[name] = _max(math.dist(ref, xyz) for xyz in map(get, rows) if xyz and ref)
        windows.append(window)
    return windows


def _edge(a, series, labels, previous):
    """Clocks refer to captured input, never inferred physical key timestamps."""
    b = series[0]
    rows = _camera(a, series)
    before = _num(a, "ap")
    last_ap = next((_num(p,"ap") for p in reversed(series) if _num(p,"ap") is not None), None)
    def first_change(key):
        diff = next((p for p in series if _delta(a, p, key)), None)
        return dict(ms=diff.ms-b.ms, frame=diff.frame, value=_num(diff,key)) if diff else None
    pre = dict(frame=a.frame, direction=a.dir, camera=a.row["camera"], vanilla=a.row["vanilla"],
               owner=a.row["movementOwner"], gun=a.row["gunState"], ap=before,
               yaw=_num(a, "yaw"), pitch=_num(a, "pitch"), world_fov=_num(a, "worldFOV"),
               distance=_num(a,"cameraDistance"), camera_fov=_num(a,"cameraFOV"),
               candidate_fov=_num(a,"candidateFOV"), adjust_enabled=_num(a,"fovAdjustEnabled"),
               relative_offset=_relative(a), controller=_num(a, "controllerSpeed"),
               original=_num(a, "originalSpeed"))
    first = dict(frame=b.frame, direction=b.dir, camera=b.row["camera"], vanilla=b.row["vanilla"],
                 owner=b.row["movementOwner"], gun=b.row["gunState"], ap=_num(b, "ap"),
                 controller=_num(b, "controllerSpeed"), original=_num(b, "originalSpeed"),
                 applied=_num(b, "appliedSpeed"))
    return dict(input_ms=b.ms, timestamp=b.row.get("timestamp"), frame=b.frame, labels=labels,
                scenario=SCENARIOS.get((previous, b.dir)) if "enter" in labels or "resume_side" in labels or
                         ("exit" in labels and b.sprint and previous == "F" and b.dir != "F") else None,
                previous_direction=previous, before=pre, first=first,
                coverage_ms=series[-1].ms-b.ms, pre_gap_ms=b.ms-a.ms,
                admission=b.row.get("forwardAdmission"), sprint_intent=b.row.get("sprintIntent"),
                suppression=b.row.get("sprintSuppressed"),
                first_write_ms=_clock_to_write(series),
                forward_reason=b.row.get("forwardEntryReason"), exit_reason=b.row.get("forwardExitReason"),
                request_ms=_first(series, lambda p: p.row.get("request") == "1"),
                first_active_vanilla_ms=_first(series, lambda p: p.row["vanilla"] == "1"),
                first_wof_output_frame_ms=_first(series, lambda p: p.wrote),
                first_gun_change_ms=_first(series, lambda p: p.row.get("gunState") != a.row.get("gunState")),
                first_changes={key:first_change(key) for key in ("gunState","controllerSpeed",
                               "originalSpeed","worldFOV","candidateFOV","cameraFOV","cameraDistance")},
                first_ap_decrease_ms=_first(series, lambda p: before is not None and
                    _num(p, "ap") is not None and _num(p, "ap") < before-1e-4),
                last_sampled_ap=last_ap, windows=rows)


def _forward_edges(points):
    edges = []
    for i in range(1, len(points)):
        a, b = points[i-1], points[i]
        if not inertia.connected(a, b):
            continue
        if "F" not in (a.dir,b.dir) and not (a.dir=="None" and b.dir in ("B","L")):
            continue
        prev = a.dir
        # Label an immediate reversal interrupted by a brief neutral. Camera
        # deltas still use the sample physically adjacent to the transition.
        if b.sprint and a.sprint and prev == "None":
            j = i-1
            while (j > 0 and points[j].dir == "None" and points[j].sprint
                   and inertia.connected(points[j-1], points[j])):
                j -= 1
            memory = _num(b, "directionMemoryTime")
            if (points[j].sprint and memory is not None and
                    b.ms-points[j+1].ms <= memory*1000):
                prev = points[j].dir
        av, bv = a.row["vanilla"] == "1", b.row["vanilla"] == "1"
        af, bf = a.dir == "F", b.dir == "F"
        if not af and not bf:
            # F -> neutral -> B/L already ended the F hold. Record the new
            # direction edge for scenarios F/G without counting a second exit.
            if prev == "F":
                edges.append(_edge(a, list(_track(points, i)), ["resume_side"], prev))
            continue
        labels = [key for key, flag in (
            ("enter", bf and b.sprint and not (af and a.sprint)),
            ("exit", af and a.sprint and not (bf and b.sprint)),
            ("vanilla_rise", bf and bv and not av),
            ("vanilla_fall", af and av and not bv),
            ("wof_start", bf and b.wrote and not (af and a.wrote)),
            ("owner_change", (a.sprint or b.sprint or av or bv or a.wrote or b.wrote)
             and a.row["movementOwner"] != b.row["movementOwner"])) if flag]
        if labels:
            event = _edge(a, list(_track(points, i)), labels, prev)
            if event["scenario"] == "A":
                pre_xy = inertia._span(inertia._series(points, i-1, -1, 100), -100, 0)
                event["rest_confirmed"] = None if pre_xy is None else pre_xy <= .001
                if not event["rest_confirmed"]:
                    event["scenario"] = None
            if event["scenario"] == "B" and (not af or av or a.wrote or a.row["run"]!="1"):
                event["scenario"] = None
            edges.append(event)
    return edges


def _clock_to_write(series):
    """Pair a captured input's real wall stamp with its first output clock."""
    edge = series[0]
    first = next((p for p in series if p.wrote), None)
    if not first or not edge.t or not first.write_time:
        return None
    elapsed = (first.write_time-edge.t).total_seconds()*1000
    return elapsed if 0 <= elapsed <= first.ms-edge.ms+125 else None


def _xy(points, i, kind, before_index):
    """Estimate response from XY path speed, not controller or applied speed.

    For running-to-sprint use the change between local plateaus. T50 and T90
    require two consecutive 50ms windows over the threshold. These are window
    brackets, not exact times. Turns have a dip, not two distinct endpoints.
    """
    series = list(_track(points, i))
    b = series[0]
    pre = inertia._span(inertia._series(points, before_index, -1, 100), -100, 0)
    after = inertia._series(points, i, 1, 1000)
    post = inertia._span(after, 0, 100)
    observed = [p.row["movementOwner"] for p in series
                if p.wrote or p.row["vanilla"] == "1"]
    if kind == "release":
        observed.append(points[before_index].row["movementOwner"])
    owners = set(observed)
    result = dict(kind=kind, frame=b.frame, input_ms=b.ms, direction=b.dir,
                  gear=list(b.gear), prior_direction=points[before_index].dir,
                  owner=next(iter(owners)) if len(owners)==1 else "mixed" if owners else "none",
                  admission=b.row.get("forwardAdmission"), sprint_intent=b.row.get("sprintIntent"),
                  suppression=b.row.get("sprintSuppressed"),
                  first_write_ms=_clock_to_write(series), pre_xy=pre, post_xy=post,
                  retention_pct=post/pre*100 if pre and post is not None else None,
                  drop_pct=(1-post/pre)*100 if pre and post is not None else None,
                  xy_onset_ms=None, t50_ms=None, t90_ms=None, stable_ms=None,
                  plateau_xy=None, status="short_or_interrupted",
                  coverage_ms=after[-1][1] if after else 0,
                  max_yaw_deg=_max(_delta(b,p,"yaw",True) for p in series),
                  max_height_delta=_max(_delta(b,p,"z") for p in series))
    if kind == "entry" and points[before_index].dir not in ("None", b.dir):
        result["status"] = "simultaneous_turn"
        return result
    if kind == "release" and points[before_index].wrote:
        result["release_writes_cease_ms"] = _first(series, lambda p: not p.wrote)
    if not after:
        return result
    if max(t1-t0 for t0,t1,_ in after) > 40:
        result["status"] = "insufficient_resolution"
        return result
    blocks = [inertia._span(after, t, t+100) for t in (450, 550, 650)]
    if None in blocks:
        return result
    target = median(blocks)
    if target <= 0 or min(blocks) < .9*target or max(blocks) > 1.1*target:
        result["status"] = "unstable_plateau"
        return result
    result["plateau_xy"] = target
    if kind != "turn" and (pre is None or (target-pre)*(1 if kind=="entry" else -1) <= .05*target):
        result["status"] = "no_distinct_pre_speed"
        return result
    for t, _, _ in after:
        speeds = [inertia._span(after,t+k,t+k+50) for k in (0,50)]
        if None in speeds:
            break
        if kind != "turn":
            progress = min((v-pre)/(target-pre) for v in speeds)
            for key, level in (("xy_onset_ms",.10), ("t50_ms",.50), ("t90_ms",.90)):
                if progress >= level and result[key] is None:
                    result[key] = [t,t+50]
        if (result["stable_ms"] is None and (kind == "turn" or result["t90_ms"] is not None)
                and all(.95*target <= v <= 1.05*target for v in speeds)):
            result["stable_ms"] = [t,t+50]
    result["status"] = "xy_estimate" if result["stable_ms"] else "not_observed"
    return result


def _timing_table(trials):
    out = {}
    for axis in AXES:
        out[axis] = {}
        for kind in ("entry", "release", "turn"):
            events = [r for r in trials if r["direction"]==axis and r["kind"]==kind]
            def bracket(key):
                pairs = [r[key] for r in events if r[key] is not None]
                return [median(c) for c in zip(*pairs)] if pairs else None
            out[axis][kind] = dict(count=len(events), owners=Counter(r["owner"] for r in events),
                usable=sum(r["stable_ms"] is not None for r in events),
                time_status=Counter(r["status"] for r in events),
                first_write_ms=_median(r["first_write_ms"] for r in events),
                xy_onset_ms=bracket("xy_onset_ms"), t50_ms=bracket("t50_ms"),
                t90_ms=bracket("t90_ms"), stable_ms=bracket("stable_ms"),
                retention_pct=_median(r["retention_pct"] for r in events))
    return out


def _timings_by_weapon(trials):
    groups = defaultdict(list)
    for event in trials:
        groups[(*event["gear"][1:], event["owner"])].append(event)
    result = []
    for (weapon, form, owner), group in groups.items():
        table = _timing_table(group)
        selected = {axis:{k:v for k,v in events.items() if v["count"]}
                    for axis,events in table.items() if any(v["count"] for v in events.values())}
        result.append(dict(weapon=weapon, form=form, owner=owner, directions=selected))
    return result


def _ap(main):
    """Compare real AP changes over like-for-like main intervals only."""
    groups = defaultdict(list)
    for a,b in zip(main, main[1:]):
        x,y = _num(a, "ap"), _num(b, "ap")
        if (not a.safe or not b.safe or a.gear != b.gear or a.dir != b.dir or a.dir not in AXES
                or (a.row.get("godMode")=="1") != (b.row.get("godMode")=="1")
                or a.sprint != b.sprint or a.row["movementOwner"] != b.row["movementOwner"]
                or a.row["gunState"] != b.row["gunState"] or x is None or y is None
                or int(b.row["prevFrame"]) != a.frame or not 0 < b.ms-a.ms <= 125):
            continue
        groups[(a.row["movementOwner"], a.dir, a.sprint, a.row.get("godMode")=="1")].append((b.ms-a.ms, x-y))
    data = []
    for (owner, axis, held, tgm), pairs in sorted(groups.items()):
        seconds = sum(dt for dt,_ in pairs)/1000
        loss = sum(max(0,x) for _,x in pairs)
        gain = sum(max(0,-x) for _,x in pairs)
        data.append(dict(owner=owner, direction=axis, held=held, intervals=len(pairs), confirmed_god_mode=tgm,
                         seconds=seconds, decrease=loss, increase=gain,
                         net_loss_per_s=(loss-gain)/seconds))
    return data


def _speeds(windows):
    """Use only existing 2s+ window candidates. No new Level 6 verdict."""
    buckets = defaultdict(lambda: defaultdict(list))
    for w in windows:
        e = w.get("e2", {})
        if (w["failures"] or w["error_deg"] is None
                or e.get("kind") not in ("applied", "vanilla", "ordinary")):
            continue
        key = (w["weapon"],w["weapon_form"],e["epoch_id"])
        buckets[key][w["direction"],e["kind"]].append(w)
    data = []
    for (weapon, form, epoch), groups in buckets.items():
        def stats(items):
            seconds = sum(w["seconds"] for w in items)
            if not seconds:
                return None
            def mean(key):
                return sum(w["seconds"]*w[key] for w in items)/seconds
            return dict(count=len(items), seconds=seconds, mean=mean("speed"),
                        median=_median(v for w in items for v in w["e2"]["_speeds"]),
                        peak=max(w["peak"] for w in items), error_deg=mean("error_deg"),
                        owners=Counter(w["e2"]["owner"] for w in items))
        ordinary = {axis:stats(groups[axis,"ordinary"]) for axis in AXES}
        sources = [owner for owner in ("vanilla", "applied") if groups["F",owner]]
        for source in sources or [None]:
            ref = stats([w for w in groups["F",source] if w["error_deg"]<=5 and
                         not w["e2"].get("reference_exclusion")])
            denominator = ref["mean"] if ref and ref["mean"]>0 else None
            directions = {}
            for axis in AXES:
                items = groups[axis,source] if axis=="F" else groups[axis,"applied"]+groups[axis,"vanilla"]
                hold = stats(items)
                directions[axis] = dict(shift=hold, ordinary=ordinary[axis],
                    ratio=hold["mean"]/denominator if hold and denominator else None,
                    diagonal_peak_excess=(hold["peak"]>1.05*denominator if hold
                                          and denominator and len(axis)==2 else None))
            def asymmetry(a,b):
                one,two = directions[a]["shift"], directions[b]["shift"]
                x,y = one and one["mean"], two and two["mean"]
                return 200*abs(x-y)/(x+y) if x and y else None
            data.append(dict(weapon=weapon, form=form, epoch=epoch, reference_source=source,
                             reference_xy=denominator, directions=directions,
                             left_right_pct=asymmetry("L","R"), forward_backward_pct=asymmetry("F","B")))
    return data


def _zoom_presses(points):
    """Observe mapped forward+Sprint edges hidden by ADS (often dir=None).

    Zoom masks the weapon form. Bridge one epoch on exit only when the
    continuous pre-zoom weapon is observed again. Never reuse these edges for
    timing, speed validation or the clean-entry metric.
    """
    def adjacent(a, b):
        return a.frame+1 == b.frame and 0 < b.ms-a.ms <= 120

    def zoom(q):
        return q.row.get("guard") == "zoomAnimationADS"

    events = []
    for i, p in enumerate(points):
        if (not zoom(p) or p.row["camera"] != "3P" or not p.sprint
                or int(p.row["buttons"]) & 63 != 49):
            continue
        j = i
        while j and points[j-1].gear == p.gear and zoom(points[j-1]) and adjacent(points[j-1], points[j]):
            j -= 1
        prior = points[j-1] if j and adjacent(points[j-1], points[j]) else None
        form = None
        if (prior and prior.row["camera"] == "3P" and prior.gear[1] == p.gear[1]
                and prior.gear[2] not in ("", "0", "00000000", "Unknown")
                and int(prior.gear[0])+1 == int(p.gear[0])):
            form = prior.gear[2]
        case = dict(frame=p.frame, timestamp=p.row["timestamp"], buttons=p.row["buttons"],
                    first="unknown", vanilla_ms=None, wof_ms=None, vanilla_ground=None,
                    ground_ms=None, air_writes=0, zoom_writes=0, stop="end",
                    **{key:p.row.get(key, "Unknown") for key in (
                        "secondaryHeld", "otherCombatHeld", "pressCheck", "beforeRequest",
                        "afterRequest", "toggled", "forwardAdmission", "sprintSuppressed")})
        gear = p.gear
        series = []
        for k in range(i, len(points)):
            q = points[k]
            dt = round(q.ms-p.ms, 3)
            if dt > 750:
                case["stop"] = "limit"
                break
            if k > i and not adjacent(points[k-1], q):
                case["stop"] = "gap"
                break
            if k > i and (not q.sprint or int(q.row["buttons"]) & 63 != 17):
                case["stop"] = "input"
                break
            if q.row["camera"] != "3P" or q.external or (not zoom(q) and q.dir != "F"):
                case["stop"] = "context"
                break
            if q.gear != gear:
                if (gear == p.gear and zoom(points[k-1]) and not zoom(q) and form
                        and gear[2] in ("0", "00000000") and q.gear[1:] == (gear[1], form)
                        and int(q.gear[0]) == int(gear[0])+1):
                    gear = q.gear
                else:
                    case["stop"] = "gear"
                    break
            series.append(q)
            if q.row["ground"] == "1" and case["ground_ms"] is None:
                case["ground_ms"] = dt
            if q.wrote:
                case["air_writes"] += q.row["ground"] == "0"
                case["zoom_writes"] += zoom(q)
                if case["wof_ms"] is None:
                    case["wof_ms"] = dt
            vanilla = q.row["vanilla"] == "1"
            if vanilla and case["vanilla_ms"] is None:
                case["vanilla_ms"] = dt
                case["vanilla_ground"] = q.row["ground"] if q.row["ground"] in ("0","1") else None
            if (vanilla or q.wrote) and case["first"] == "unknown":
                case["first"] = "overlap" if vanilla and q.wrote else "vanilla" if vanilla else "WOF"
        case["coverage_ms"] = round(series[-1].ms-p.ms, 3) if series else None
        case["max_fov_animator"] = _max(_num(q,"fovAnimator") for q in series)
        events.append(case)
    return dict(counts=dict(Counter(e["first"] for e in events)), events=events)


def _reentries(points):
    """Classify observed edges separately from the 120 ms clean-entry metric."""
    events = []
    for i, p in enumerate(points):
        if not i or not p.sprint or p.dir!="F" or not int(p.row.get("buttons") or 0)&32:
            continue
        prev = points[i-1]
        if prev.frame+1!=p.frame or not 0<p.ms-prev.ms<=120:
            continue
        prior = points[i-2] if i>=2 else None
        if prior and (prior.frame+1!=prev.frame or not 0<prev.ms-prior.ms<=120):
            prior = None
        guard = prev.row.get("guard")
        if guard=="actorStance" and p.row["reason"]=="none":
            kind = "stanceExit"
        elif guard=="zoomAnimationADS" and p.row["reason"]=="cell":
            kind = "zoomExit"
        elif prior and prior.row.get("guard")=="zoomAnimationADS" and prev.row["reason"]=="cell":
            kind = "afterZoom"
        elif p.row["reason"]=="air":
            z = [_num(q,"z") for q in (prior,prev,p)] if prior else []
            kind = "air"
            if z and None not in z and prior.row["ground"]==prev.row["ground"]=="0":
                if z[1]<z[0] and z[2]<z[0]:
                    kind = "descent"
                elif z[0]<z[1]<z[2]:
                    kind = "ascent"
        elif prev.row["ground"]=="0" and p.row["ground"]=="1":
            kind = "groundContact"
        elif p.ms-prev.ms>50 and p.row["reason"]=="none":
            kind = "longFrame"
        else:
            continue
        case=dict(frame=p.frame,kind=kind,interval_ms=round(p.ms-prev.ms,3),
                  admission=p.row.get("forwardAdmission"),first="unknown",first_ms=None,
                  ground_ms=None,vanilla_ms=None,wof_ms=None,air_writes=0,stop="end")
        for j in range(i,len(points)):
            q=points[j]
            dt=round(q.ms-p.ms,3)
            if dt>750:
                case["stop"]="limit"
                break
            if j>i and (q.frame!=points[j-1].frame+1 or q.ms-points[j-1].ms>120 or q.gear!=p.gear):
                case["stop"]="gapOrContext"
                break
            if not q.sprint or q.dir!="F" or (j>i and int(q.row.get("buttons") or 0)&32):
                case["stop"]="input"
                break
            if q.row["ground"]=="1" and case["ground_ms"] is None:
                case["ground_ms"]=dt
            if q.wrote and q.row["ground"]=="0":
                case["air_writes"]+=1
            if q.wrote and case["wof_ms"] is None:
                case["wof_ms"]=dt
            vanilla=q.row["vanilla"]=="1"
            if vanilla and case["vanilla_ms"] is None:
                case["vanilla_ms"]=dt
            if (q.wrote or vanilla) and case["first"]=="unknown":
                case["first"]="overlap" if vanilla and q.wrote else "vanilla" if vanilla else "WOF"
                case["first_ms"]=dt
        events.append(case)
    return dict(counts=dict(Counter(x["kind"]+"/"+x["first"] for x in events)),events=events)


def _starts(points):
    """First observed owner after a fresh Sprint edge versus a held-key return."""
    events = []
    for i, cur in enumerate(points):
        if not cur.sprint or cur.dir != "F":
            continue
        prev = points[i-1] if i else None
        adjacent = (prev and cur.frame == prev.frame + 1 and cur.gear == prev.gear
                    and 0 < cur.ms - prev.ms <= 50)
        if int(cur.row.get("buttons") or 0) & 32:
            kind = "press"
        elif adjacent and prev.sprint and prev.dir not in ("None","F"):
            kind = "return"
        else:
            continue
        if not cur.safe or cur.row["reason"]!="none" or cur.row.get("sprintIntent")=="0":
            kind += "_protected"
        elif (kind == "press" and adjacent and not prev.sprint and prev.dir=="F"
              and prev.row.get("guard")=="actorStance" and prev.row["reason"]=="stance"
              and prev.row["vanilla"]==cur.row["vanilla"]=="0"):
            # Old CSV files have the guard but not the exact submask. Report
            # the observed transition separately even if withdrawal failed.
            kind = "press_stance_exit"
        elif kind == "press" and not (adjacent and prev.safe and not prev.sprint and
                    prev.dir=="F" and prev.row["vanilla"]=="0" and prev.row.get("toggled")=="0"
                    and cur.row["vanilla"]=="0"):
            kind = "press_other"
        first = "unknown"
        delay = None
        for j in range(i,len(points)):
            p = points[j]
            if (p.ms-cur.ms > 120 or not p.sprint or p.dir!="F" or p.gear!=cur.gear or
                    (j > i and (p.frame!=points[j-1].frame+1 or not 0 < p.ms-points[j-1].ms <= 50
                               or int(p.row.get("buttons") or 0) & 32))):
                break
            if not p.safe or p.row["reason"]!="none":
                break
            if p.wrote or p.row["vanilla"]=="1":
                first = ("overlap" if p.wrote and p.row["vanilla"]=="1"
                         else "WOF" if p.wrote else "vanilla")
                delay = round(p.ms-cur.ms,3)
                break
        events.append(dict(frame=cur.frame,kind=kind,first=first,delay_ms=delay,
                           previousStanceBits=prev.row.get("stanceBits") if adjacent else None,
                           stanceBits=cur.row.get("stanceBits"),
                           **{k:cur.row.get(k) for k in ("pressCheck","previousRequest",
                              "beforeRequest","afterRequest","forwardAdmission","sprintSuppressed")}))
    return {"counts":dict(Counter(e["kind"]+"/"+e["first"] for e in events)), "events":events}


def analyze_forward(path, samples, live, e3, windows=(), burst_data=None):
    main = [inertia.Point(s.row) for s in samples]
    burst, status = (inertia.read_burst(path, samples, live) if burst_data is None else burst_data)
    version = main[0].row["pluginVersion"]
    mode = "Legacy" if version=="0.2.0" else main[0].row.get("forwardMode")
    if mode not in ("Observation","Legacy","UnifiedHybrid","FullWOFForward"):
        raise ValueError("전방 제어 모드를 확인할 수 없습니다.")
    for stream in (main, burst):
        if version!="0.2.0" and any(p.row.get("forwardMode") != mode for p in stream):
            raise ValueError("한 세션에 서로 다른 전방 제어 모드가 있습니다.")
    # E3 omitted AP, pitch and request from its sidecar. Match recorded frames
    # only. Do not splice any extra rows or interpolate missing state fields.
    by_frame = {p.frame:p for p in main}
    for p in burst:
        ref = by_frame.get(p.frame)
        if not ref:
            continue
        if (abs(ref.ms-p.ms)>.001 or p.gear!=ref.gear or p.dir!=ref.dir or p.sprint!=ref.sprint
                or p.wrote!=ref.wrote or p.row["vanilla"]!=ref.row["vanilla"]):
            raise ValueError(f"전환 표본과 기본 기록이 일치하지 않습니다. 프레임 {p.frame}")
        for key in ("pitch", "ap", "request","resumeAttempt"):
            if key in ref.row and key not in p.row:
                p.row[key] = ref.row[key]
    edges = _forward_edges(burst)
    labels = Counter(label for e in edges for label in e["labels"])
    phases = Counter(e["scenario"] for e in edges if e["scenario"])
    indices = {p.frame:i for i,p in enumerate(burst)}
    trials = []
    for e in e3["events"]:
        if e["kind"] not in ("entry","release","turn"):
            continue
        i = indices.get(e["frame"])
        if i is None:
            continue
        trials.append(_xy(burst,i,e["kind"],i-1-e["neutral_frames"]))
    spans = [w for e in edges for w in e["windows"]]
    selected = [p for p in main if p.dir=="F"]
    # Count short admission changes on burst frames too, once per input.
    by_frame.update((p.frame,p) for p in burst)
    def flag(field):
        if field in main[0].row:
            return sum(p.row[field]=="1" for p in by_frame.values() if field in p.row)
    admissions = Counter(p.row["forwardAdmission"] for p in by_frame.values()
                         if p.row.get("forwardAdmission") not in (None, "", "none", "Unknown"))
    return dict(session=main[0].row["session"], version=version, mode=mode,
                preset=main[0].row["activePreset"], through=main[-1].row.get("timestamp"),
                sidecar=status, burst_rows=len(burst), main_samples=len(main),
                forward=dict(held_samples=sum(p.sprint for p in selected),
                    vanilla_samples=sum(p.row["vanilla"]=="1" for p in selected),
                    wof_samples=sum(p.wrote for p in selected),
                    wof_held_samples=sum(p.wrote and p.sprint for p in selected),
                    duplicate_samples=sum(p.wrote and p.row["vanilla"]=="1" for p in selected),
                    unique_frames=len(by_frame), admissions=admissions,
                    reentries=_reentries(burst) if burst else None,
                    zoom_presses=_zoom_presses(burst) if burst else None,
                    first_control=_starts(burst) if burst and version!="0.2.0" else None,
                    suppressed_frames=flag("sprintSuppressed"), blocked_frames=flag("duplicateWriteBlocked"),
                    observed_dual_writes=sum(p.wrote and p.row["vanilla"]=="1" for p in by_frame.values()),
                    events={name:labels[name] if burst else None for name in
                           ("enter","exit","vanilla_rise","vanilla_fall","wof_start","owner_change")}),
                scenarios={k:phases[k] if burst else None for k in "ABCDEFG"},
                camera_max_delta={key:_max(w[key] for w in spans) for key in
                    ("world_fov","candidate_fov","camera_fov","adjust","adjust_enabled","animator","zoom",
                     "distance","relative_offset","yaw_local_offset","placement_gap",
                     "yaw_deg","pitch_deg","actor_yaw_deg")},
                camera_events=edges, timings=_timing_table(trials), trials=trials,
                timings_by_weapon=_timings_by_weapon(trials),
                speeds=_speeds(windows), ap=_ap(main), zk=e3["zk"],
                limits=dict(diagnostic_only=True, continuous_frame_max_ms=50, timing_max_frame_ms=40,
                    reaction_fraction=.1, speed_windows_ms=50, consecutive_windows=2,
                    reference_ms=[450,750], stable_tolerance_pct=5,
                    ap_source="main_adjacent_net_change_only",
                    camera_source="absolute_delta_from_previous_frame",
                    not_measured="null"))


def show_forward(data):
    def fmt(x):
        return "—" if x is None else f"{x:.2f}"
    def period(x):
        return "—" if x is None else f"{x[0]:.0f}~{x[1]:.0f}"
    print("전방 비교",data["session"],data["version"],data["mode"],data["preset"],data["through"])
    print("고해상도 기록",data["sidecar"],data["burst_rows"],"행")
    if data.get("incomplete_tail"):
        print("완성되지 않은 마지막 행은 제외했습니다.")
    f = data["forward"]
    print("전방 입력·상태 전환", f["events"], "A~G 시나리오", data["scenarios"])
    print("기본 CSV 전방 표본 중 Shift",f["held_samples"],"바닐라",f["vanilla_samples"],
          "WOF 쓰기",f["wof_samples"],"중복",f["duplicate_samples"])
    if f.get("first_control") is not None:
        print("전방 첫 제어 관측 (120ms 이내) · press는 W 유지 중 새 질주 입력, return은 방향 복귀",
              f["first_control"]["counts"])
    if f.get("reentries"):
        print("전방 재진입 상황별 최초 제어 관측 · 입력 유지 중 최대 750ms",f["reentries"]["counts"])
    if f.get("zoom_presses"):
        print("조준 줌 중 전방 질주 입력 · 최대 750ms 내 최초 제어 관측", f["zoom_presses"]["counts"])
        for q in f["zoom_presses"]["events"]:
            print(q["timestamp"], q["frame"], q["forwardAdmission"],
                  "조준·기타 전투 입력", q["secondaryHeld"], q["otherCombatHeld"],
                  "요청 전·후·최종", q["beforeRequest"], q["afterRequest"], q["toggled"],
                  "바닐라·WOF(ms)", fmt(q["vanilla_ms"]), fmt(q["wof_ms"]),
                  "바닐라 첫 관측 지면", q["vanilla_ground"] or "Unknown",
                  "최대 FOV Animator", fmt(q["max_fov_animator"]), q["stop"])
    if f["suppressed_frames"] is not None:
        print("전체 방향 중 고유 표본",f["unique_frames"],"전방 진입 판정",dict(f["admissions"]),
              "새 요청 철회 확인",f["suppressed_frames"],"중복 방지",f["blocked_frames"],
              "동시 WOF 쓰기·바닐라 상태",f["observed_dual_writes"])
    print("카메라의 전환 직전 대비 최대 변화량", " ".join(
        f"{k}={fmt(v)}" for k,v in data["camera_max_delta"].items()))
    print("전환당 XY 변화폭의 10%, 50%, 90%와 안정 구간 도달 추정 중앙값입니다. 단위는 ms입니다.")
    print("방향 / 종류 / 안정 측정·전체 수 / 첫 쓰기 / 10% / 50% / 90% / 안정 / 전후 100ms 속도비(%)")
    for axis, events in data["timings"].items():
        for kind,v in events.items():
            if v["count"]:
                print(axis,kind,f"{v['usable']}/{v['count']}",fmt(v["first_write_ms"]),
                      *(period(v[k]) for k in ("xy_onset_ms","t50_ms","t90_ms","stable_ms")),
                      fmt(v["retention_pct"]))
    for group in data["speeds"]:
        print("2초 이상 구간 후보",group["form"],group["epoch"],group["reference_source"],
              "전방",fmt(group["reference_xy"]),"좌우 편차(%)",fmt(group["left_right_pct"]),
              "전후 편차(%)",fmt(group["forward_backward_pct"]))
        for axis,v in group["directions"].items():
            hold = v["shift"]
            if hold:
                print(axis,"평균",fmt(hold["mean"]),"중앙",fmt(hold["median"]),
                      "전방 대비",fmt(v["ratio"]),"오차(°)",fmt(hold["error_deg"]),
                      "대각 최고 속도 초과",v["diagonal_peak_excess"])
    if not any(g["reference_xy"] for g in data["speeds"]):
        print("동일 장비·시점의 2초 이상 전방 비교 기준이 부족합니다.")
    print("AP 순감소는 회복과 외부 효과를 포함하며, 질주 비용만 분리하지 못합니다.")
    for r in data["ap"]:
        if r["held"]:
            print(r["direction"],r["owner"],fmt(r["seconds"]),"초","순감소/초",fmt(r["net_loss_per_s"]))
    for t in data["zk"]["trials"]:
        print("ZK",t["family"],t["start"],t.get("end"),"내부 적용 표본",t.get("applied_samples"))
    print("—는 미측정입니다. 카메라 연출과 마찰·경사·장비 조건은 화면을 함께 확인하세요.")


def main():
    if __package__:
        from . import analyze
    else:
        import analyze
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sources", nargs="*", type=Path, help="WOF 세션별 CSV 또는 폴더")
    parser.add_argument("--live", action="store_true")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()
    try:
        reports = []
        for source in args.sources or [analyze.session_dir()]:
            report = analyze.analyze(source, live=args.live)
            if "forward" not in report:
                raise ValueError(f"E3 또는 E3.5 전방 비교 자료가 없습니다. {source}")
            reports.append(dict(report["forward"], incomplete_tail=report["incomplete_tail"]))
        if args.json:
            print(json.dumps(reports, allow_nan=False, indent=2))
        else:
            for data in reports:
                show_forward(data)
    except (OSError, ValueError, csv.Error, OverflowError) as exc:
        print("전방 비교 오류",exc,file=sys.stderr)
        return 2
    return 0


if __name__=="__main__":
    sys.exit(main())
