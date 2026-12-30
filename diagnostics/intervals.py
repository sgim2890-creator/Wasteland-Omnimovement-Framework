"""Descriptive E2 XY diagnostics. These intervals never create Level 6 evidence."""

from collections import Counter
import math
from statistics import median


HORIZONS = (100, 250, 500)
AXES = ("F", "B", "L", "R", "FL", "FR", "BL", "BR")


def _number(x):
    if x is None or x == "":
        return None
    value = float(x)
    return value if math.isfinite(value) else None


def _break(a, b):
    if b.prev != a.frame or not 0 < b.ms - a.ms <= 2.5 * a.interval:
        return "gap"
    if a.row.get("epochId") != b.row.get("epochId"):
        return "epoch_change"
    if not all(map(math.isfinite, (a.x, a.y, b.x, b.y))):
        return "missing_xy"
    return None


def _speed(a, b):
    return math.hypot(b.x - a.x, b.y - a.y) * 1000 / (b.ms - a.ms)


def _angle(x, y):
    return math.degrees(math.atan2(x, y)) if math.hypot(x, y) > 1e-8 else None


def _error(a, b):
    return abs(math.remainder(a - b, 360)) if a is not None and b is not None else None


def _gear(s):
    return s.weapon, s.weapon_form, s.row.get("epochId")


def _state(s):
    return (s.segment, s.direction, s.row["owner"], s.row["sprint"], s.row["state"],
            s.row["reason"], s.row["camera"], s.row["ground"], s.row["external"],
            s.gun_state, s.row.get("inCombat"), s.row.get("guard"), s.row["source"],
            s.row.get("speedMultiplier"), _gear(s))


def _span(samples, i, horizon, *, accept=None):
    """Integrate XY path over an exact horizon from a recorded endpoint.

    A negative horizon looks backward. Only interpolate inside the last connected
    pair. Never extrapolate, or normalize a partial observation by a full horizon.
    Both bracketing states count for the mixed-state flag, even on a partial pair.
    """
    step = 1 if horizon > 0 else -1
    start = s = samples[i]
    wanted = abs(horizon)
    distance = elapsed = 0.
    mixed = False
    reason = None
    clipped = False
    while elapsed < wanted:
        i += step
        if not 0 <= i < len(samples):
            reason = "capture_boundary"
            break
        t = samples[i]
        reason = _break(s, t) if step > 0 else _break(t, s)
        if reason:
            break
        if accept and (reason := accept(t)):
            break
        mixed |= _state(t) != _state(start)
        dt = abs(t.ms - s.ms)
        take = min(dt, wanted - elapsed)
        distance += math.hypot(t.x - s.x, t.y - s.y) * take / dt
        elapsed += take
        clipped = take < dt
        s = t
    return dict(speed=distance * 1000 / wanted if not reason else None,
                covered_ms=elapsed, mixed=mixed, interpolated=clipped, reason=reason)


def _horizons(samples, i, sign, accept=None):
    return {str(t): _span(samples, i, sign * t, accept=accept) for t in HORIZONS}


def _motion(block):
    """Time-weighted absolute error is distinct from the error of net displacement."""
    if len(block) < 2:
        return None
    first, last = block[0], block[-1]
    elapsed = last.ms - first.ms
    dx, dy = last.x - first.x, last.y - first.y
    speeds, errors, yaw, actor = [], [], [], []
    tx = ty = distance = stationary = 0.
    for s in block:
        if math.isfinite(s.yaw):
            yaw.append(math.degrees(s.yaw))
        angle = _number(s.row.get("actorYaw"))
        if angle is not None:
            actor.append(math.degrees(angle))
    for a, b in zip(block, block[1:]):
        dt = b.ms - a.ms
        ux, uy = b.x - a.x, b.y - a.y
        distance += math.hypot(ux, uy)
        speeds.append(_speed(a, b))
        desired = a.yaw + math.atan2(a.r, a.f)
        tx += math.sin(desired) * dt
        ty += math.cos(desired) * dt
        err = _error(_angle(ux, uy), math.degrees(desired))
        if err is None:
            stationary += dt
        else:
            errors.append((err, dt))
    def drift(values):
        return max(_error(v, values[0]) for v in values) if len(values) == len(block) else None
    net, target = _angle(dx, dy), _angle(tx, ty)
    return dict(first_frame=first.frame, last_frame=last.frame, intervals=len(speeds),
                duration_ms=elapsed, speed=distance * 1000 / elapsed,
                minimum=min(speeds), median=median(speeds), peak=max(speeds),
                mean_error_deg=sum(e * dt for e, dt in errors) / elapsed if not stationary else None,
                max_error_deg=max((e for e, _ in errors), default=None),
                stationary_ms=stationary, net_error_deg=_error(net, target),
                net_deg=net, target_deg=target, dx=dx, dy=dy,
                z_excursion=max(abs(s.z - first.z) for s in block),
                camera_yaw_deg=drift(yaw), actor_yaw_deg=drift(actor))


def _turns(samples):
    """Keep direct turns distinct from a sampled neutral between opposing keys."""
    turns = []
    for i, b in enumerate(samples[1:], 1):
        if b.direction not in AXES or b.row["sprint"] != "1":
            continue
        j = i - 1
        while (j > 0 and samples[j].direction == "None" and samples[j].row["sprint"] == "1"
               and b.ms - samples[j].ms <= 250 and not _break(samples[j], samples[j+1])):
            j -= 1
        a = samples[j]
        if (a.direction not in AXES or a.row["sprint"] != "1" or a.direction == b.direction
                or _break(a, samples[j+1])):
            continue
        reversal = {a.direction, b.direction} in ({"R", "L"}, {"F", "B"}, {"FR", "BL"}, {"FL", "BR"})
        if j < i-1 and (not reversal or b.ms - a.ms > 250):
            continue
        kind = ("reversal" if reversal else
                "diagonal" if len(a.direction) == 2 or len(b.direction) == 2 else "other")
        pre = _span(samples, j, -100)
        post = _span(samples, i, 100)
        crossing = [_speed(x, y) for x, y in zip(samples[j:i], samples[j+1:i+1])]
        low = min(crossing)
        # Search the new direction only, stopping at the next switch or gap.
        tail = b
        for k in range(i+1, len(samples)):
            t = samples[k]
            if (t.direction != b.direction or t.row["sprint"] != "1" or t.ms - b.ms > 250
                    or _break(tail, t)):
                break
            low = min(low, _speed(tail, t))
            tail = t
        before, after = pre["speed"], post["speed"]
        delta = 100 * (1 - after / before) if before and after is not None else None
        turns.append(dict(turn=a.direction + ">" + b.direction, kind=kind,
                          source_frame=a.frame, frame=b.frame, neutral_samples=i-j-1,
                          owner=a.row["owner"] + ">" + b.row["owner"],
                          elapsed_ms=b.ms-a.ms, before_100=pre, after_100=post,
                          boundary_min=min(crossing), min_through_250=low, post_covered_ms=tail.ms-b.ms,
                          drop_pct=delta, min_drop_pct=100 * (1-low/before) if before else None,
                          exclusions=sorted({reason for s in samples[j:i+1] if (reason := s.invalid())})))
    return turns


def _aggregate(parts):
    parts = [m for m in parts if m]
    if not parts:
        return None
    ms = sum(m["duration_ms"] for m in parts)
    def weighted(field):
        if all(m[field] is not None for m in parts):
            return sum(m[field] * m["duration_ms"] for m in parts) / ms
        return None
    return dict(segments=len(parts), intervals=sum(m["intervals"] for m in parts),
                duration_ms=ms, longest_ms=max(m["duration_ms"] for m in parts),
                speed=weighted("speed"), mean_error_deg=weighted("mean_error_deg"),
                mean_of_net_errors_deg=weighted("net_error_deg"))


def _sides(samples, turns, windows):
    arrivals = {t["frame"]: t for t in turns}
    exits = {t["source_frame"]: t for t in turns}
    sides = {}
    for direction in ("R", "L"):
        runs = []
        i = 0
        while i < len(samples):
            a = samples[i]
            i += 1
            if a.direction != direction or not a.applied or a.invalid() or a.row["sprint"] != "1":
                continue
            start = i-1
            while (i < len(samples) and samples[i].key == a.key and samples[i].row["sprint"] == "1" and not samples[i].invalid()
                   and not _break(samples[i-1], samples[i])):
                i += 1
            block = samples[start:i]
            end = block[-1]
            tags = [t["kind"] for t in (arrivals.get(a.frame), exits.get(end.frame)) if t]
            # As in the strict analyzer, discard boundary-straddling intervals
            # from the settled phase. Exit is a separate, overlapping view.
            runs.append(dict(first_frame=a.frame, last_frame=end.frame,
                             weapon_form=a.weapon_form, epoch_id=a.row.get("epochId"),
                             transitions=sorted(set(tags)), full=_motion(block),
                             entry=_motion([s for s in block if s.ms - a.ms <= 500]),
                             settled=_motion([s for s in block if s.ms - a.ms >= 500]),
                             exit=_motion([s for s in block if end.ms - s.ms <= 250])))
        phases = {phase: _aggregate([r[phase] for r in runs])
                  for phase in ("full", "entry", "settled", "exit")}
        for kind in ("diagonal", "reversal"):
            phases[kind] = _aggregate([r["full"] for r in runs if kind in r["transitions"]])
        phases["runs"] = runs
        phases["qualified_windows"] = sum(
            w["direction"] == direction and w["e2"]["kind"] == "applied" for w in windows)
        sides[direction] = phases
    return sides


def _weighted(windows):
    seconds = sum(w["seconds"] for w in windows)
    return sum(w["speed"] * w["seconds"] for w in windows) / seconds if seconds else None


def _key(w):
    return w["weapon"], w["weapon_form"], w["e2"].get("epoch_id")


def _outliers(samples, windows):
    """Screen, never certify overspeed from a raw controller request."""
    refs, raw, peaks = {}, {}, {}
    for s in samples:
        if s.direction == "F" and s.vanilla and not s.invalid():
            value = _number(s.row.get("controllerSpeed"))
            if value and value > 0:
                raw.setdefault(_gear(s), []).append(value)
    for gear in dict.fromkeys(_gear(s) for s in samples):
        ref = _weighted([w for w in windows if _key(w) == gear and w["direction"] == "F"
                         and w["e2"]["kind"] in ("vanilla", "vanilla_toggle")
                         and w["error_deg"] is not None])
        if ref:
            refs[gear] = ("forward_xy", ref)
        elif gear in raw:
            refs[gear] = ("forward_request_proxy", median(raw[gear]))
        else:
            refs[gear] = ("unavailable", None)
    flagged = {}
    for i, (a, b) in enumerate(zip(samples, samples[1:]), 1):
        if _break(a, b):
            continue
        speed = _speed(a, b)
        logged = _number(b.row["speed"])
        key = (_gear(b), b.direction)
        # Keep maxima even for no-input / suspended samples. They may have
        # no matching weapon or reference and must not count as E2 evidence.
        if key not in peaks or speed > peaks[key][0]:
            peaks[key] = (speed, i)
        ref = refs[_gear(b)][1]
        if ref and max(speed, logged or 0.) > ref * 1.05:
            flagged[i] = ["above_screen"]
    for _, i in peaks.values():
        flagged.setdefault(i, []).append("direction_peak")
    results = []
    for i in sorted(flagged):
        a, b = samples[i-1:i+1]
        source, ref = refs[_gear(b)]
        prior = samples[i-2] if i >= 2 else None
        angle = b.yaw - a.yaw
        results.append(dict(frame=b.frame, prev_frame=a.frame, timestamp=b.row.get("timestamp"),
                            weapon_form=b.weapon_form, epoch_id=b.row.get("epochId"),
                            owner=a.row["owner"] + ">" + b.row["owner"],
                            direction=a.direction + ">" + b.direction,
                            guard=b.row.get("guard"), state=b.row["state"],
                            previous_interval_ms=a.ms-prior.ms if prior else None,
                            previous_break=_break(prior, a) if prior else "capture_boundary",
                            previous_logged_speed=_number(a.row["speed"]),
                            previous_applied=_number(a.row["appliedSpeed"]),
                            current_applied=_number(b.row["appliedSpeed"]),
                            previous_controller=_number(a.row.get("controllerSpeed")),
                            current_controller=_number(b.row.get("controllerSpeed")),
                            interval_ms=b.ms-a.ms, dx=b.x-a.x, dy=b.y-a.y,
                            dz=_number(b.z-a.z), yaw_change_deg=math.degrees(
                                math.remainder(angle, math.tau)) if math.isfinite(angle) else None,
                            logged_speed=_number(b.row["speed"]), xy_speed=_speed(a, b),
                            reference_kind=source, reference=ref, flags=flagged[i],
                            mixed=_state(a) != _state(b), previous_exclusion=a.invalid(),
                            exclusion=b.invalid(), trailing=_horizons(samples, i, -1),
                            following=_horizons(samples, i, 1)))
    return results


def _recoveries(samples, windows, releases):
    by_frame = {s.frame: i for i, s in enumerate(samples)}
    details = []
    for r in releases:
        i = by_frame[r["frame"]]
        a, b = samples[i-1:i+1]
        reason = _break(a, b)
        if not reason and a.direction != b.direction:
            reason = "direction_lost"
        detail = dict(frame=b.frame, direction=a.direction, next_direction=b.direction,
                      held_direction=not reason, stopped=r["stopped"], reason=reason,
                      before=None, after=None, prior_ordinary=None, recovery_speed=None, recovery_ratio=None)
        details.append(detail)
        if reason:
            continue

        def comparable(t):
            if t.direction != a.direction:
                return "direction_lost"
            if (_gear(t), t.gun_state, t.row["run"]) != (_gear(a), a.gun_state, a.row["run"]):
                return "equipment_or_run_change"
            return t.invalid()

        if r.get("taper_samples"):
            detail["taper_samples"] = r["taper_samples"]
        first_idle = r.get("first_idle_frame", b.frame)
        idle = samples[by_frame[first_idle]] if first_idle is not None else None

        def ordinary(t):
            if t.row["sprint"] != "0":
                return "pressed_again"
            if getattr(t, "release", False) and r.get("taper_samples") and (not idle or t.frame < idle.frame):
                return comparable(t)
            if idle is None or t.row["writeCalls"] != idle.row["writeCalls"] or t.applied:
                return "write_after_release"
            if t.request or t.row["state"] != "Running":
                return "not_ordinary"
            return comparable(t)

        def held(t):
            if not t.applied or t.row["sprint"] != "1":
                return "not_held"
            return comparable(t)

        reason = ordinary(b) or held(a)
        if reason:
            detail["reason"] = reason
            continue
        # Do not count the crossing pair as purely held or purely released.
        detail.update(before=_horizons(samples, i-1, -1, held), crossing_speed=_speed(a, b),
                      crossing_ms=b.ms-a.ms, after=_horizons(samples, i, 1, ordinary))
        base = _weighted([w for w in windows if w["e2"]["kind"] == "ordinary"
                          and w["direction"] == a.direction and _key(w) == _gear(a)
                          and w["gun_states"] == [a.gun_state] and w["run"] == a.row["run"]
                          and w["end_ms"] < a.ms and w["error_deg"] is not None and w["error_deg"] <= 5])
        detail["prior_ordinary"] = base
        for obs in detail["after"].values():
            obs["ordinary_ratio"] = obs["speed"] / base if base and obs["speed"] is not None else None
        detail["recovery_speed"] = r["recovery_speed"]
        if r["stopped"] is not True:
            detail["reason"] = "writes_not_verified"
        elif not base:
            detail["reason"] = "no_prior_ordinary"
        elif r["recovery_ratio"] is None:
            detail["reason"] = "no_stable_return"
        else:
            detail["recovery_ratio"] = r["recovery_ratio"]
    return details


def summarize(samples, windows, releases):
    turns = _turns(samples)
    recoveries = _recoveries(samples, windows, releases)
    outliers = _outliers(samples, windows)
    comparable = [t for t in turns if not t["exclusions"] and t["drop_pct"] is not None
                  and not t["before_100"]["mixed"] and not t["after_100"]["mixed"]]
    drops = [t["drop_pct"] for t in comparable if t["drop_pct"] > 0]
    counts = dict(direct_turns=sum(t["neutral_samples"] == 0 for t in turns),
                  neutral_reversals=sum(t["neutral_samples"] > 0 for t in turns),
                  unmixed_turns=len(comparable), decreases=len(drops),
                  above_screen=sum("above_screen" in o["flags"] for o in outliers),
                  held_releases=sum(r["held_direction"] for r in recoveries),
                  unverified_recoveries=sum(r["recovery_ratio"] is None for r in recoveries))
    return dict(counts=counts, median_decrease_pct=median(drops) if drops else None,
                side_phases=_sides(samples, turns, windows), transitions=turns, outliers=outliers,
                recoveries=recoveries,
                limits=dict(entry_ms=500, exit_ms=250, minimum_settled_ms=2000,
                            diagnostic_only=True, overlapping_phases=True, screen_ratio=1.05,
                            includes_turns_and_slopes=True, observations="XY_path_over_elapsed_time"))


def show(summary):
    def fmt(x, digits=2):
        return "-" if x is None else f"{x:.{digits}f}"

    def speeds(horizons):
        return "/".join(fmt(v["speed"]) + ("*" if v["mixed"] else "") for v in horizons.values())

    print("XY 참고값입니다. 회전·경사가 포함되며 진입 500ms와 끝 250ms는 겹칠 수 있습니다.")
    print("방향 구간  표본쌍 수 / 최장 ms / 평균 속도 / 시간평균 오차° / 구간별 순변위 오차의 가중평균°")
    labels = dict(entry="진입", settled="500ms 이후", exit="종료 직전", diagonal="대각 전환", reversal="반전")
    for d, side in summary["side_phases"].items():
        for key, label in labels.items():
            v = side[key]
            if v:
                print(d, label, v["intervals"], round(v["longest_ms"]), fmt(v["speed"]),
                      fmt(v["mean_error_deg"]), fmt(v["mean_of_net_errors_deg"]))
        print(d, "초기 500ms 제외 후 2초 이상 엄격 측정 구간", side["qualified_windows"])
    counts = summary["counts"]
    print("방향 전환 전후 100ms 비혼합 구간", counts["unmixed_turns"], "감속", counts["decreases"],
          "감속률 중앙값(%)", fmt(summary["median_decrease_pct"]), "중립을 거친 반전", counts["neutral_reversals"])
    print("105% 초과 조사 대상", counts["above_screen"], "기준별 건수",
          dict(Counter(o["reference_kind"] for o in summary["outliers"] if "above_screen" in o["flags"])),
          "전방 요청 대용치는 과속 판정에 쓸 수 없습니다.")
    print("100/250/500ms 속도. *는 상태 혼합, -는 관측 부족입니다.")
    for o in summary["outliers"]:
        if o["owner"] == "Vanilla>E2" and "above_screen" in o["flags"]:
            print(o["frame"], o["direction"], o["owner"], "기록", fmt(o["logged_speed"], 3),
                  "XY", fmt(o["xy_speed"], 3), "직전", speeds(o["trailing"]), "이후", speeds(o["following"]),
                  "이전 표본 간격 초과" if o["previous_break"] == "gap" else "")
    explanations = {"no_prior_ordinary": "이전 일반 기준 없음", "no_stable_return": "안정 복귀 구간 부족",
                    "writes_not_verified": "쓰기 중단 미확인"}
    for r in summary["recoveries"]:
        if r["after"]:
            print(r["frame"], r["direction"], "해제 전", speeds(r["before"]), "해제 후",
                  speeds(r["after"]), "안정 복귀비", fmt(r["recovery_ratio"]), explanations.get(r["reason"], ""))
