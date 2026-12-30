"""E3 transition estimates. Never feed these results into the Level 6 selector."""
from collections import Counter
import csv
from datetime import datetime, timedelta
import math
from statistics import median


AXES = ("F", "FR", "R", "BR", "B", "BL", "L", "FL")
BURST_FIELDS = set("""session pluginVersion timestamp frame ms epochId camera ground weapon weaponForm
dir sprint vanilla run buttons reason guard external owner wofAccelerationApplied writeCalls x y
activePreset inertiaState movementOwner inertiaCancelReason externalMovementDetected
entrySeconds releaseSeconds recoverySeconds directionMemoryTime""".split())


def number(value):
    if value in (None, "", "Unknown"):
        return None
    v = float(value)
    return v if math.isfinite(v) else None


class Point:
    """Position is observed before this input frame's write."""
    def __init__(self, r):
        self.ms = float(r["ms"])
        self.frame = int(r["frame"])
        self.t = (datetime.fromisoformat(r["timestamp"])
                  if r.get("timestamp") not in (None, "", "Unknown") else None)
        self.gear = (r.get("epochId"), r["weapon"], r["weaponForm"])
        self.x, self.y = number(r["x"]), number(r["y"])
        self.sprint = r["sprint"] == "1"
        self.dir = r["dir"]
        self.wrote = r.get("wofAccelerationApplied") == "1"
        stamp = r.get("writeTimestamp")
        self.write_time = datetime.fromisoformat(stamp) if self.wrote and stamp not in (
            "", None, "none", "Unknown", "nan") else None
        self.count = int(r["writeCalls"])
        self.phase = r["inertiaState"]
        self.cancel = r.get("inertiaCancelReason")
        self.owner = r["owner"]
        self.external = (r["external"] == "1" or r.get("externalMovementDetected") in ("1","candidate","graphDriven")
                         or r.get("movementOwner") == "ExternalMovement")
        self.combat = (r["reason"] == "combat" or r.get("guard") == "zoomAnimationADS"
                       or bool(int(r.get("buttons") or "0") & 256))
        self.safe = (self.x is not None and self.y is not None and r["camera"] == "3P"
                     and r["ground"] == "1" and not self.external and not self.combat
                     and r["reason"] in ("none", "opposed"))
        self.row = r


def read_burst(path, main, live):
    filename = path.with_suffix(".transitions.csv")
    if not filename.is_file():
        return [], "not_recorded"
    start = main[0].row
    points = []
    tail = False
    def lines(stream):
        nonlocal tail
        for i, line in enumerate(stream):
            if live and not line.endswith(b"\n"):
                tail = True
                break
            yield line.decode("utf-8" if i else "utf-8-sig")
    with filename.open("rb") as stream:
        reader = csv.DictReader(lines(stream), strict=True)
        fields = reader.fieldnames or []
        if not fields and live:
            return [], "empty"
        if BURST_FIELDS - set(fields) or len(set(fields)) != len(fields):
            raise ValueError("E3 전환 CSV 열 중복 또는 누락")
        for r in reader:
            if (None in r or None in r.values() or any(r[k] != start[k]
                    for k in ("session", "pluginVersion", "activePreset"))):
                raise ValueError(f"E3 전환 CSV 불완전 행 또는 세션 혼합 {reader.line_num}")
            p = Point(r)
            if (not math.isfinite(p.ms) or p.ms < 0 or p.frame < 0 or
                    (points and (p.frame <= points[-1].frame or p.ms <= points[-1].ms or
                                 p.count < points[-1].count))):
                raise ValueError(f"E3 전환 시각 또는 프레임 오류 {reader.line_num}")
            # The independently buffered stream can be slightly newer.
            if p.frame <= main[-1].frame:
                points.append(p)
    return points, "partial_tail_skipped" if tail else "recorded"


def connected(a, b):
    return (a.safe and b.safe and a.gear == b.gear and b.frame == a.frame+1
            and 1 <= b.ms-a.ms <= 50)


def _span(parts, begin, end):
    """Mean path speed on a complete interval. Never extrapolate."""
    if not parts or parts[0][0] > begin or parts[-1][1] < end:
        return None
    return sum(v * max(0., min(end, b)-max(begin, a))
               for a, b, v in parts if a < end and b > begin)/(end-begin)


def _series(points, i, step, limit):
    ref = p = points[i]
    spans = []
    while 0 <= i+step < len(points) and abs(p.ms-ref.ms) < limit:
        i += step
        q = points[i]
        a, b = (p, q) if step > 0 else (q, p)
        if (q.dir != ref.dir or q.sprint != ref.sprint or not connected(a, b)
                or q.row["run"] != ref.row["run"]):
            break
        velocity = math.hypot(q.x-p.x, q.y-p.y)*1000/(b.ms-a.ms)
        if not math.isfinite(velocity):
            break
        spans.append((a.ms-ref.ms, b.ms-ref.ms, velocity))
        p = q
    return spans if step > 0 else spans[::-1]


def _measure(points, i, j, kind, angle):
    a, b = points[j], points[i]
    before = _series(points, j, -1, 100)
    after = _series(points, i, 1, 760)
    pre = _span(before, -100, 0)
    key = {"turn":"recoverySeconds", "entry":"entrySeconds", "release":"releaseSeconds"}.get(kind)
    setting = number(b.row.get(key))
    planned = setting*1000 if setting is not None else None
    res = max((t1-t0 for t0, t1, _ in after), default=None)
    first = next(((t0, t1) for t0, t1, v in after if v*(t1-t0)/1000 > 1e-4), None)
    motion = first if kind == "move" and pre == 0 else None
    post = _span(after, 0, 100)
    drop = (1-post/pre)*100 if pre and post is not None else None
    # Some forward diagonals switch owners without a second input edge.
    # Do not credit vanilla or mixed observations to the WOF preset.
    owners = {p.owner for p in points[i:i+len(after)+1] if p.owner in ("E2", "Vanilla")}
    if kind == "release" and a.owner in ("E2","Vanilla"):
        owners.add(a.owner)
    scope = "mixed" if len(owners)>1 else next(iter(owners), "none")
    event = dict(kind=kind, frame=b.frame, ms=b.ms, start=a.dir, direction=b.dir, angle=angle,
                 owner=b.owner, previous_owner=a.owner, control=scope, neutral_frames=i-j-1, phase=b.phase,
                 setting_ms=planned, max_frame_ms=res, pre_100=pre, post_100=post, drop_pct=drop,
                 first_motion_ms=motion, elapsed_coverage_ms=after[-1][1] if after else 0,
                 plateau_speed=None, t95_xy_ms=None, status="short_or_interrupted")
    if angle == 180:
        # 50 ms path-speed windows, not the maximum of raw frame spikes.
        values = [_span(after, t, t+50) for t in range(0, 250, 50)]
        event["max_speed_change_250ms"] = (max(abs(v-pre) for v in values)
                if pre and all(v is not None for v in values) else None)
    if kind == "move":
        event["status"] = "bracketed" if motion else "rest_not_confirmed_or_no_motion"
        return event
    if not after or res > 40 or (planned and planned < res*2):
        event["status"] = "insufficient_resolution"
        return event
    # Fit a local post-event cruise reference. No use of the command,
    # the runtime baseline or the Level 6 forward-speed denominator.
    blocks = [_span(after, t, t+100) for t in (450, 550, 650)]
    if any(v is None for v in blocks):
        return event
    plateau = median(blocks)
    if not plateau or min(blocks) < .9*plateau or max(blocks) > 1.1*plateau:
        event["status"] = "unstable_plateau"
        return event
    event["plateau_speed"] = plateau
    if kind != "turn" and (pre is None or
            (kind == "entry" and pre >= .95*plateau) or
            (kind == "release" and pre <= 1.05*plateau)):
        event["status"] = "no_distinct_pre_speed"
        return event
    # First pair of adjacent 50 ms path-speed windows within 5% of plateau.
    # Report the support of the first window, never sub-frame precision.
    for start, _, _ in after:
        speeds = [_span(after, start+k, start+k+50) for k in (0, 50)]
        if all(v is not None and .95*plateau <= v <= 1.05*plateau for v in speeds):
            event.update(t95_xy_ms=[start, start+50], status="xy_window_estimate")
            if scope=="E2" and planned:
                event["minus_setting_ms"]=[start-planned, start+50-planned]
            break
    else:
        event["status"] = "not_observed"
    return event


def events(points):
    result = []
    for i in range(1, len(points)):
        a, b = points[i-1], points[i]
        if b.dir not in AXES or not connected(a, b):
            continue
        if a.dir == "None":
            j = i-1
            while (j > 0 and points[j].dir == "None" and points[j].sprint
                   and connected(points[j-1], points[j])):
                j -= 1
            memory = number(b.row.get("directionMemoryTime"))
            if (b.sprint and points[j].sprint and points[j].dir in AXES and memory is not None
                    and b.ms-points[j+1].ms <= 1000*memory):
                a = points[j]
            else:
                result.append(_measure(points, i, i-1, "move", None))
                j = i-1
        else:
            j = i-1
        if b.sprint and not a.sprint:
            result.append(_measure(points, i, j, "entry", None))
        elif not b.sprint and a.sprint and a.dir == b.dir:
            result.append(_measure(points, i, j, "release", None))
        elif (a.sprint and b.sprint and a.dir in AXES and a.dir != b.dir):
            diff = abs(AXES.index(b.dir)-AXES.index(a.dir))
            result.append(_measure(points, i, j, "turn", 45*min(diff, 8-diff)))
    return result

def _summary(selected):
    def values(key):
        return [e[key] for e in selected if e.get(key) is not None]
    def middle(key):
        data = values(key)
        return median(data) if data else None
    def bracket(key):
        spans = values(key)
        return [median(x) for x in zip(*spans)] if spans else None
    return dict(events=len(selected), timed=len(values("t95_xy_ms")),
                control=Counter(e["control"] for e in selected),
                status=Counter(e["status"] for e in selected),
                median_setting_ms=middle("setting_ms"), median_t95_xy_ms=bracket("t95_xy_ms"),
                median_minus_setting_ms=bracket("minus_setting_ms"),
                median_first_motion_ms=bracket("first_motion_ms"),
                drop_samples=len(values("drop_pct")), median_drop_pct=middle("drop_pct"),
                max_speed_change_250ms=max(values("max_speed_change_250ms"), default=None))


def _zk(folder, session, points):
    # Match an actual ZK launch. Input edges alone cannot prove a slide/vault.
    if __package__:
        from .zk_trials import find_log
    else:
        from zk_trials import find_log
    try:
        launch = datetime.strptime(session.rsplit("-", 1)[0], "%Y%m%d-%H%M%S-%f")
    except ValueError:
        return dict(match="unknown_session", trials=[])
    name, start, entries, _, status = find_log(folder, launch)
    result = dict(log=name, match=status, trials=[])
    if not entries:
        return result
    if any(p.t is None for p in points) or any(
            (a.t-b.t).total_seconds() > .125 for a, b in zip(points, points[1:])):
        result["match"] = "unusable_clock"
        return result
    # Main timestamps can be emitted later than a neighboring burst input.
    # Do not attribute a write to the earlier input time when its actual
    # filter timestamp is present, especially at ZK start/end boundaries.
    points = sorted(points, key=lambda p:p.t)
    timed = sorted((p.write_time or p.t, p.frame, p.write_time is not None)
                   for p in points if p.wrote)
    for i, entry in enumerate(entries):
        if entry["kind"] != "start" or entry["t"] > points[-1].t:
            continue
        end = next((x for x in entries[i+1:] if entry["family"] == x["family"]), None)
        trial = dict(family=entry["family"], start=entry["t"].isoformat(), status="unknown_end",
                     label=entry["message"], applied_samples=None, count_delta=None)
        result["trials"].append(trial)
        if not end or end["kind"] != "end" or end["t"]-entry["t"] > timedelta(seconds=10):
            continue
        trial["end"] = end["t"].isoformat()
        inside = [p for p in points if entry["t"] <= p.t <= end["t"]]
        writes = [x for x in timed if entry["t"] <= x[0] <= end["t"]]
        if not inside and not writes:
            trial["status"] = "no_samples"
            continue
        yielded = next((p for p in inside if p.external and not p.wrote), None)
        before = [x for x in timed if 0 < (entry["t"]-x[0]).total_seconds() <= .25]
        trial.update(status="clock_overlap_only", rows=len(inside), applied_samples=len(writes),
                     write_timestamp_hits=sum(x[2] for x in writes),
                     approximate_hits=sum(not x[2] for x in writes),
                     write_frames=[x[1] for x in writes],
                     last_write_before_ms=(entry["t"]-before[-1][0]).total_seconds()*1000 if before else None,
                     last_write_inside_ms=(writes[-1][0]-entry["t"]).total_seconds()*1000 if writes else None,
                     first_guard_ms=(yielded.t-entry["t"]).total_seconds()*1000 if yielded else None,
                     count_delta=(inside[-1].count-inside[0].count if len(inside)>1 and
                                  all(a.frame < b.frame for a,b in zip(inside,inside[1:])) else None),
                     max_gap_ms=max(((b-a).total_seconds()*1000 for a,b in zip(
                         [entry["t"]]+[p.t for p in inside], [p.t for p in inside]+[end["t"]]))))
    return result


def analyze_e3(path, samples, live, burst_data=None):
    burst, status = read_burst(path, samples, live) if burst_data is None else burst_data
    main = [Point(s.row) for s in samples]
    # Prefer burst timestamps for shared frames. Never splice sparse samples
    # into timing spans, which require consecutive input frames in one burst.
    merged = {p.frame:p for p in main}
    merged.update((p.frame,p) for p in burst)
    points = [merged[k] for k in sorted(merged)]
    measured = events(burst)
    combat = [p for p in points if p.combat]
    runtime = [s for s in samples if s.row.get("runtimeBaselineValid") == "1"]
    validation = [s for s in samples if s.row.get("validationBaselineValid") == "1"]
    def estimate(group, field):
        return dict(valid_samples=len(group), last_speed=number(group[-1].row.get(field)) if group else None,
                    last_frame=group[-1].frame if group else None)
    # Keep XY event statistics separate from strict stationary tests and
    # from the one-off post-settle estimate retained for ordinary gameplay.
    return dict(preset=main[0].row["activePreset"], burst=status, burst_rows=len(burst),
                phases=Counter(p.phase for p in main), samples=len(main),
                phases_applied=Counter(p.phase for p in main if p.wrote),
                runtime_baseline=dict(**estimate(runtime,"runtimeBaselineSpeed"),
                                      confidence=runtime[-1].row.get("runtimeConfidence") if runtime else None),
                validation_baseline=estimate(validation,"validationBaselineSpeed"),
                combat=dict(samples=len(combat), applied=sum(p.wrote for p in combat),
                            active_phase=sum(p.phase in ("Entry","Cruise","Release","Turn") for p in combat),
                            cancelled=Counter(p.cancel for p in combat if p.phase=="Cancelled")),
                external_guard=dict(samples=sum(p.external for p in points),
                                    applied=sum(p.external and p.wrote for p in points)),
                neutral_writes=sum(p.dir=="None" and p.wrote for p in points),
                intentional_release_samples=sum(s.release for s in samples),
                unexplained_unheld_writes=sum(p.wrote and not p.sprint and not
                    (p.phase=="Release" and p.row.get("inertiaEnabled")=="1" and
                     number(p.row.get("releaseStartMs")) is not None and
                     0 <= p.ms-float(p.row["releaseStartMs"]) < float(p.row["releaseSeconds"])*1000)
                    for p in points),
                zk=_zk(path.parent.parent, samples[0].row["session"], points),
                actions={k:_summary([e for e in measured if e["kind"]==k]) for k in ("entry","release","move")},
                wof_actions={k:_summary([e for e in measured if e["kind"]==k and e["control"]=="E2"])
                             for k in ("entry","release","turn")},
                turns={str(d):_summary([e for e in measured if e["angle"]==d]) for d in (45,90,135,180)},
                recovery_by_direction={d:_summary([e for e in measured if e["kind"]=="turn"
                                                 and e["direction"]==d]) for d in AXES},
                events=measured, limits=dict(plateau_ms=[450,750], tolerance_pct=5,
                    window_ms=50, max_frame_ms=40, drop_before_after_ms=100,
                    xy_only=True, diagnostic_only=True, excludes_noncontiguous_frames=True))


def show_e3(data):
    def interval(bounds):
        return "미확인" if not bounds else f"{bounds[0]:.0f}~{bounds[1]:.0f} ms"
    def fmt(value):
        return "미확인" if value is None else f"{value:.2f}"
    print("E3", data["preset"], "전환 CSV", data["burst"], data["burst_rows"], "행")
    print("일반 CSV 단계별 적용", dict(data["phases_applied"]), "의도된 해제 감속",
          data["intentional_release_samples"], "두 기록 중 설명되지 않는 해제 쓰기", data["unexplained_unheld_writes"])
    print("실행 중 참고값", data["runtime_baseline"], "정식 전방 수집", data["validation_baseline"])
    print("전투·조작 차단", data["combat"], "외부 동작 감지 시 양보", data["external_guard"])
    print("중립 입력 쓰기",data["neutral_writes"])
    print("고해상도 XY 참고값. 전환 후 450~750ms의 100ms 구간 중앙값 대비 ±5%를 연속 2회 만족한 첫 50ms 구간입니다.")
    print("측정 간격이 길거나 전환이 겹친 경우 시간은 미확인입니다. 설정 시간과 실제 좌표 변화는 구분합니다.")
    for k, label in (("entry","질주 진입"), ("release","질주 해제"), ("move","정지 후 이동")):
        r = data["actions"][k]
        print(label, r["events"], "회", dict(r["control"]),
              "XY 구간 중앙값", interval(r["median_first_motion_ms" if k=="move" else "median_t95_xy_ms"]),
              dict(r["status"]))
        if k in data["wof_actions"]:
            w = data["wof_actions"][k]
            print("  WOF 단독 적용",w["timed"],"/",w["events"],"설정 중앙값(ms)",w["median_setting_ms"],
                  "XY",interval(w["median_t95_xy_ms"]),"설정 대비",interval(w["median_minus_setting_ms"]))
    for angle, r in data["turns"].items():
        print(angle+"°", r["events"], "회", "전후 100ms 감소율 중앙값(%)", fmt(r["median_drop_pct"]),
              "회복", interval(r["median_t95_xy_ms"]))
        if angle=="180":
            print("반전 후 250ms 안의 50ms 창 기준 최대 속도차",fmt(r["max_speed_change_250ms"]))
    for d, r in data["recovery_by_direction"].items():
        if r["events"]:
            print(d, "재가속 추정", interval(r["median_t95_xy_ms"]), "측정", r["timed"], "/", r["events"])
    print("ZK 시각 대조", data["zk"]["match"], "시계 기준 관측으로 이벤트 경계와 원인을 확정할 수 없습니다.")
    for item in data["zk"]["trials"]:
        print(item["start"], item["family"], item["status"], "적용 표본", item["applied_samples"],
              "실제 쓰기 시각/근사", item.get("write_timestamp_hits"), item.get("approximate_hits"),
              "구간 내부 쓰기 증분", item["count_delta"], "첫 양보 관측(ms)", item.get("first_guard_ms"))
