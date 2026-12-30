"""Correlate WOF inputs with a single local ZK log. Clock matches are evidence only."""

import argparse
from bisect import bisect_left
from collections import Counter
import csv
from datetime import datetime, timedelta
import json
import math
from pathlib import Path
import re
import sys
from types import SimpleNamespace

if __package__:
    from .analyze import journal, locate, session_dir, show_journal, SESSION
    from .inertia import AXES, number, read_burst
else:
    from analyze import journal, locate, session_dir, show_journal, SESSION
    from inertia import AXES, number, read_burst


CLOCK = re.compile(r"^\[(\d{2}:\d{2}:\d{2}\.\d{3})\]\s+\[\w+\]\s+(.*)$")
ZK_NAME = re.compile(r"ZKFluidMovement(?:\.\d+)?\.log", re.I)
WINDOW = timedelta(milliseconds=250)
NEEDED = set("""
session timestamp ms frame prevFrame intervalMs camera yaw forward right dir x y zk
reason vanilla virtualSprint sneakEdge jumpEdge zkPass
""".split())


def samples(source, allow_empty=False, *, live=False):
    path = locate(Path(source), allow_log=allow_empty)
    m = SESSION.fullmatch(path.name)
    if not m:
        raise ValueError("원래 WOF 세션 파일명이 필요합니다.")
    launch = datetime.strptime(m[1].rsplit("-", 1)[0], "%Y%m%d-%H%M%S-%f")
    rows = []
    if allow_empty and not path.is_file():
        return m[1], launch, rows, False
    incomplete_tail = False

    def live_lines(stream):
        nonlocal incomplete_tail
        # Split on LF before decoding. A partial UTF-8 character or CRLF can
        # occur at EOF, but a stray CR inside a file must not hide later rows.
        for i, line in enumerate(stream):
            if not line.endswith(b"\n"):
                incomplete_tail = True
                break
            yield line.decode("utf-8" if i else "utf-8-sig")

    with (path.open("rb") if live else path.open(encoding="utf-8-sig", newline="")) as f:
        reader = csv.DictReader(live_lines(f) if live else f, strict=True)
        header = reader.fieldnames or []
        if NEEDED - set(header) or len(header) != len(set(header)):
            raise ValueError("입력 이벤트와 시각을 포함한 WOF CSV가 필요합니다.")
        for row in reader:
            if None in row or None in row.values() or row["session"] != m[1]:
                raise ValueError(f"세션 불일치 또는 불완전한 행 {reader.line_num}")
            row["t"] = datetime.strptime(row["timestamp"], "%Y-%m-%dT%H:%M:%S.%f")
            for key in ("frame", "prevFrame", "intervalMs", "zkPass", "sneakEdge", "jumpEdge"):
                row[key] = int(row[key])
            for key in ("ms", "x", "y", "yaw", "forward", "right"):
                row[key] = float(row[key])
            if (not math.isfinite(row["ms"]) or row["t"] < launch or row["intervalMs"] <= 0 or
                    row["sneakEdge"] not in (0, 1) or row["jumpEdge"] not in (0, 1)):
                raise ValueError(f"입력 또는 시각 오류 — 행 {reader.line_num}")
            if rows:
                prev = rows[-1]
                if (prev["frame"] >= row["frame"] or prev["t"] > row["t"] or
                        prev["ms"] >= row["ms"] or prev["zkPass"] > row["zkPass"]):
                    raise ValueError(f"프레임, 시각 또는 누적값 역행 — 행 {reader.line_num}")
            rows.append(row)
    if not rows and not allow_empty:
        raise ValueError("CSV 표본 없음")
    return m[1], launch, rows, incomplete_tail


def classify(message):
    # Exact player-side message families in ZK 1.4.0. Ignore NPCs, idle creation
    # and slide sound lines, which cannot establish whether a slide began.
    if message.startswith("Movement: slide from "):
        return "slide", "start"
    if message.startswith("Movement: no slide, "):
        return "slide", "decline"
    if message.startswith("Movement: slide over, moved "):
        return "slide", "end"
    if re.match(r"Fluid Movement: no (?:grab|move|vault|wall scramble|monkey bar hang),", message):
        return "jump", "decline"
    if re.match(r"Fluid Movement: .+ \([^)]+ person[^)]*\), -?\d+ up and -?\d+ along,", message):
        return "jump", "start"
    if re.match(r"Fluid Movement: .+ after [\d.]+ s, feet \d+ from where it was to end", message):
        return "jump", "end"
    return None


def read_log(path):
    # ZK records time of day only. Anchor the final clock to original local
    # modification time, then roll back each midnight in the file.
    start = last = None
    events = []
    days = 0
    with path.open(encoding="utf-8-sig", errors="replace") as f:
        for line in f:
            m = CLOCK.match(line.rstrip())
            if not m:
                continue
            t = datetime.strptime(m[1], "%H:%M:%S.%f") + timedelta(days=days)
            if last and last - t > timedelta(hours=12):
                days += 1
                t += timedelta(days=1)
            if last and t < last:
                raise ValueError("ZK 시각 역행")
            last = t
            if m[2].startswith("ZK's Fluid Movement ") and " loading (" in m[2]:
                if start:
                    raise ValueError("한 파일에 여러 실행 기록")
                start = t
            kind = classify(m[2])
            if kind:
                events.append(dict(t=t, family=kind[0], kind=kind[1], message=m[2]))
    if not start or (events and events[0]["t"] < start):
        raise ValueError("ZK 시작 기록 없음")
    modified = datetime.fromtimestamp(path.stat().st_mtime)
    anchor = datetime.combine(modified.date(), last.time())
    if anchor > modified + timedelta(seconds=2):
        anchor -= timedelta(days=1)
    if modified - anchor > timedelta(hours=6):
        raise ValueError("ZK 원래 수정 시각 확인 불가")
    offset = anchor - last
    for event in events:
        event["t"] += offset
    return start + offset, events


def find_log(folder, launch):
    matches, skipped = [], []
    for path in folder.iterdir():
        if not path.is_file() or not ZK_NAME.fullmatch(path.name):
            continue
        try:
            start, events = read_log(path)
        except (OSError, ValueError) as exc:
            skipped.append([path.name, str(exc)])
            continue
        if abs(start - launch) <= timedelta(seconds=30):
            matches.append((path.name, start, events))
    if len(matches) != 1:
        return None, None, [], skipped, "ambiguous_session" if matches else "no_matching_session"
    return *matches[0], skipped, "clock_candidate"


def linked(a, b):
    # Transition rows have no configured sample interval, require adjacent
    # frame IDs (assigned by transition_rows) and a short physical tick.
    limit = min(250, 2.5 * a["intervalMs"]) if "intervalMs" in a else 100
    return (b["prevFrame"] == a["frame"] and 0 < b["ms"] - a["ms"] <= limit and
            a.get("epochId") == b.get("epochId") and
            timedelta(0) <= b["t"] - a["t"] <= timedelta(milliseconds=limit))


def usable(row):
    return (row["camera"] == "3P" and row["zk"] == "1" and
            row["reason"] in ("none", "stance", "external") and
            all(math.isfinite(row[k]) for k in ("x", "y")))


def pre_input(rows, i, when):
    if not i or not linked(rows[i-1], rows[i]):
        return None
    p = rows[i-1]
    if (not usable(p) or p["reason"] != "none" or not 0 <= (when-p["t"]).total_seconds() <= .25
            or not all(math.isfinite(p[k]) for k in ("yaw", "forward", "right"))
            or math.hypot(p["right"], p["forward"]) < .01):
        return None
    return dict(frame=p["frame"], dir=p["dir"], vanilla=p["vanilla"], virtual=p["virtualSprint"],
                yaw_deg=math.degrees(p["yaw"]),
                requested_relative_deg=math.degrees(math.atan2(p["right"], p["forward"])))


def slide_motion(rows, start, end, pre):
    pts = [p for p in rows if start <= p["t"] <= end]
    if len(pts) < 3 or pts[0]["t"] - start > WINDOW or end - pts[-1]["t"] > WINDOW:
        return None
    if (not all(usable(p) for p in pts) or
            not all(linked(a, b) for a, b in zip(pts, pts[1:]))):
        return None
    first, last = pts[0], pts[-1]
    dx, dy = last["x"] - first["x"], last["y"] - first["y"]
    if not math.isfinite(math.hypot(dx, dy)):
        return None
    world = math.degrees(math.atan2(dx, dy)) if dx or dy else None
    relative = error = None
    if world is not None and pre:
        relative = math.remainder(world - pre["yaw_deg"], 360)
        error = abs(math.remainder(relative - pre["requested_relative_deg"], 360))
    return dict(samples=len(pts), first_frame=first["frame"], last_frame=last["frame"],
                dx=dx, dy=dy, net_distance=math.hypot(dx, dy), world_deg=world,
                relative_deg=relative, error_deg=error)


def transition_rows(path, rows, live):
    """Use the existing transition reader and the exact session's captured input clock."""
    if not rows or not rows[0].get("activePreset") or not rows[0].get("pluginVersion"):
        return [], "not_recorded"
    identity = ("pluginVersion", "activePreset", "forwardMode")
    if any(r.get(k) != rows[0].get(k) for k in identity for r in rows):
        raise ValueError("Mixed WOF versions, presets or modes")
    limits = [SimpleNamespace(row=rows[0]), SimpleNamespace(frame=rows[-1]["frame"])]
    points, status = read_burst(path, limits, live)
    result = []
    for p in points:
        if p.row.get("forwardMode") != rows[0].get("forwardMode"):
            raise ValueError("Mixed transition modes")
        if not p.t or (result and result[-1]["t"] > p.t):
            raise ValueError("Invalid ZK comparison clock in transitions")
        # One measured frame, never interpolate a hole between bursts.
        result.append(dict(p.row, frame=p.frame, prevFrame=p.frame-1, ms=p.ms,
                           x=p.x if p.x is not None else math.nan,
                           y=p.y if p.y is not None else math.nan, t=p.t,
                           zk=rows[0]["zk"]))
    return result, status


def heading(row, key):
    angle = number(row.get(key))
    return math.degrees(math.remainder(angle, math.tau)) if angle is not None else None


def sector(angle):
    return AXES[math.floor((angle+22.5)/45) % 8] if angle is not None else None


def reported_heading(end):
    """Preserve ZK's own reported vector separately when positional evidence is missing."""
    label = end["message"] if end else ""
    match = re.search(r"towards \((-?\d+(?:\.\d+)?)\s+(-?\d+(?:\.\d+)?)\)", label)
    if match:
        vx, vy = map(float, match.groups())
        if 0 < math.hypot(vx, vy) < math.inf:
            return math.degrees(math.atan2(vx,vy))


def velocity(a, b):
    if not (linked(a, b) and usable(a) and usable(b) and b["ms"]-a["ms"] >= 1):
        return None
    duration = b["ms"]-a["ms"]
    vx, vy = ((b[k]-a[k])*1000/duration for k in ("x","y"))
    speed = math.hypot(vx, vy)
    if not math.isfinite(speed):
        return None
    return dict(from_frame=a["frame"], to_frame=b["frame"], elapsed_ms=duration,
                vx=vx, vy=vy, speed=speed, world_deg=math.degrees(math.atan2(vx, vy)) if speed else None)


def state(row, *keys):
    # Missing fields on older DLLs can use their direct aliases. An explicit
    # unavailable sample must not be replaced with a previous known state.
    for key in keys:
        if key in row:
            return row[key] if row[key] in ("0","1") else None


def post_slide(stream, end):
    """Describe the first observed hand-back, not merely the ZK end message."""
    if not end:
        return None
    when = end["t"]
    prev = None
    last = None
    for p in stream:
        if p["t"] < when:
            prev = p
            continue
        elapsed = (p["t"] - when).total_seconds()*1000
        if elapsed > 2000 or not prev or not linked(prev, p) or p["camera"] != "3P":
            break
        if int(p.get("buttons",0)) & (64|128) or p.get("sneakEdge") or p.get("jumpEdge"):
            break
        active = state(p,"externalMovementActive","external")
        owner = p.get("movementOwner")
        last = dict(frame=p["frame"], elapsed_ms=elapsed, owner=owner, reason=p["reason"],
                    shift=state(p,"physicalShift","sprint"), external=active, result="unconfirmed")
        if active=="0" and state(p,"externalAnimationState")!="1" and p["reason"]=="none":
            if owner in ("WOFMovement","VanillaSprint","Engine"):
                last["result"]="control_observed"
                break
        prev = p
    return last


def slide_observations(stream, start, end):
    if not start:
        return {}
    pts = [r for r in stream if start <= r["t"] and (not end or r["t"] <= end["t"])]
    after = None
    if len(pts)>=2 and pts[0]["t"]-start<=WINDOW and pts[1]["t"]-start<=WINDOW:
        after=velocity(pts[0],pts[1])
    if not end:
        return dict(velocity_after_start=after)
    def positives(key):
        values = [number(p.get(key)) for p in pts]
        return sum(x>0 for x in values) if values and None not in values else None
    reported = re.search(r"slide over, moved ([0-9]+(?:[.][0-9]+)?) units",end["message"])
    return dict(velocity_after_start=after, post_slide=post_slide(stream,end),
                zk_reported_distance=number(reported[1]) if reported else None,
                slide_observed_samples=len(pts), slide_wof_writes=positives("wofAccelerationApplied"),
                slide_wof_debits=positives("wofAPDrained"))


def slide_detail(rows, i, trial, burst, index, clocks):
    """Keep actual crouch input, last control owner, comparator and motion independent."""
    edge = rows[i]
    idx = index.get(edge["frame"])
    if idx is not None and abs(burst[idx]["ms"]-edge["ms"]) > .01:
        raise ValueError("Frame time differs between main and transition CSV")
    recorded = idx is not None and int(burst[idx]["buttons"]) & 64
    stream, j = (burst, idx) if recorded else (rows, i)
    r = stream[j]
    prior = stream[j-1] if j and linked(stream[j-1], r) else {}
    # E2 reports virtualSprint=0 even when its final filter applied a verified
    # speed increase. Exclude the release tail and all vanilla samples.
    observed = prior.get("wofAccelerationApplied")
    wof = (observed == "1" and prior.get("vanilla") == "0" and prior.get("sprint") == "1"
           and prior["reason"] == "none" and prior["camera"] == "3P") if observed in ("0","1") else None
    event, end = trial["event"], trial["end"]
    start = event["t"] if trial["result"] == "start" else None
    at = bisect_left(clocks, start) if recorded and start else None
    # Record the actual vector before the edge and separately just before ZK
    # starts. The gap between those two instants may include the crouch blend.
    before = velocity(stream[j-1], r) if prior else None
    before_start = motion = None
    if (at is not None and at >= 2 and start-clocks[at-1] <= timedelta(milliseconds=100)
            and burst[at-1]["epochId"] == r["epochId"]):
        before_start = velocity(burst[at-2], burst[at-1])
    if start and end and recorded:
        part = burst[at:bisect_left(clocks, end["t"]+timedelta(microseconds=1))]
        motion = slide_motion(part, start, end["t"], None)
    source = "transitions" if motion else "main"
    motion = motion or trial["motion"]
    camera, actor = heading(r, "yaw"), heading(r, "actorYaw")
    angle = motion["world_deg"] if motion else None
    relative = math.remainder(angle-camera, 360) if angle is not None and camera is not None else None
    relative_actor = math.remainder(angle-actor, 360) if angle is not None and actor is not None else None
    requested = r.get("requestedDirection")
    direction = requested if requested in AXES else r["dir"] if r["dir"] in AXES else "Unknown"
    f, s = number(r.get("forward")), number(r.get("right"))
    raw_angle = (math.degrees(math.atan2(s,f)) if f is not None and s is not None
                 and math.hypot(f,s) > .01 else None)
    request = (math.remainder(AXES.index(requested)*45,360) if requested in AXES else raw_angle)
    error = (abs(math.remainder(relative-request, 360))
             if relative is not None and request is not None else None)
    outcome = trial["result"]
    if outcome == "start":
        outcome = ("started_unmeasured" if relative is None or direction == "Unknown" else
                   "started_in_requested_sector" if sector(relative) == direction else
                   "started_in_forward_sector" if sector(relative) == "F" else "started_in_other_sector")
    shift=state(r,"physicalShift","physicalSprintInput","sprint")
    observations=slide_observations(stream,start,end)
    after=observations.get("velocity_after_start")
    initial_sector=sector(math.remainder(after["world_deg"]-camera,360)) if (
        after and after["world_deg"] is not None and camera is not None) else None
    # A successful gate comparison, a ZK start message, and the actual travel
    # direction are independent. Never award diagonal travel for forward XY.
    evidence=None
    if shift=="1" and direction in ("F","FL","FR"):
        evidence=outcome
        if outcome=="started_in_requested_sector" and initial_sector and initial_sector!=direction:
            evidence="initial_and_net_sectors_differ"
    return dict(input_direction=direction, raw_direction=r["dir"], requested_direction=requested,
                raw_relative_deg=raw_angle, input_frame=r["frame"], sneak_edge=True,
                input_source="transitions" if recorded else "main", input_time=r["t"],
                sprint_held=shift, ap_at_edge=number(r.get("ap")),
                sprint_session_id=r.get("sprintSessionID"), sprint_owner=r.get("sprintOwner"),
                actor_sprint=state(r,"actorSprint","actorSprintAfter","vanilla"),
                graph_sprint=state(r,"graphSprint","graphSprintAfter","animationSprint"),
                wof_virtual_sprint=state(r,"wofVirtualSprint"), zk_eligibility=r.get("zkEligibility"),
                previous_eligibility=prior.get("zkEligibility"),
                previous_graph=state(prior,"graphSprint","graphSprintAfter","animationSprint"),
                previous_virtual=state(prior,"wofVirtualSprint"),
                gate_observation={0:"no_ticket_observed",1:"one_pass"}.get(trial["gate_delta"],"ambiguous"),
                initial_sector=initial_sector, shift_sector_evidence=evidence,
                observed_net_distance=motion["net_distance"] if motion else None,
                sampled_xy=motion, **observations,
                previous_frame=prior.get("frame"), previous_direction=prior.get("dir"),
                previous_owner=prior.get("movementOwner"), previous_wof_sprint=wof,
                previous_vanilla=prior.get("vanilla"), previous_effective=prior.get("effectiveSprint"),
                previous_reason=prior.get("reason"), camera_deg=camera, actor_deg=actor,
                input_relative_deg=request, velocity_to_edge=before, velocity_before_start=before_start,
                gate_passes=trial["gate_delta"], outcome=outcome,
                decline_reason=event["message"].partition("Movement: no slide, ")[2]
                if trial["result"] == "decline" else None,
                ended=end is not None if start else None, motion_source=source if motion else None,
                net_world_deg=angle, zk_reported_world_deg=reported_heading(end),
                relative_to_camera_deg=relative, relative_to_actor_deg=relative_actor,
                measured_sector=sector(relative), input_error_deg=error)


def direction_summary(trials):
    groups = {axis: Counter(edges=0, wof_edges=0, vanilla_edges=0, gate_passes=0,
                            starts=0, declines=0, ends=0, unknown=0, ambiguous=0,
                            wof_gate_starts=0, wof_gate_declines=0,
                            wof_no_pass_no_result=0, nonforward_started_in_forward_sector=0)
              for axis in (*AXES, "Unknown")}
    reasons = Counter()
    shifted = {axis:Counter() for axis in ("F","FL","FR")}
    for trial in trials:
        if trial["family"] != "slide":
            continue
        d = trial["direction"]
        if d["shift_sector_evidence"]:
            shifted[d["input_direction"]][d["shift_sector_evidence"]] += 1
        summary = groups[d["input_direction"]]
        summary["edges"] += 1
        summary["wof_edges"] += d["previous_wof_sprint"] is True
        summary["vanilla_edges"] += d["previous_vanilla"] == "1"
        summary["gate_passes"] += d["gate_passes"]
        summary["ends"] += d["ended"] is True
        summary["nonforward_started_in_forward_sector"] += d["outcome"] == "started_in_forward_sector"
        result = trial["result"]
        summary[{"start":"starts", "decline":"declines"}.get(result,result)] += 1
        if d["previous_wof_sprint"] and d["gate_passes"] == 1:
            summary["wof_gate_starts"] += result == "start"
            summary["wof_gate_declines"] += result == "decline"
        if d["previous_wof_sprint"] and not d["gate_passes"] and result == "unknown":
            summary["wof_no_pass_no_result"] += 1
        if d["decline_reason"]:
            reasons[d["decline_reason"]] += 1
    return dict(by_input=groups, decline_reasons=reasons, shift_sector_evidence=shifted)


def correlate(source, logs=None, *, live=False):
    path = locate(Path(source), allow_log=True)
    info = journal(path)
    session, launch, rows, incomplete_tail = samples(path, allow_empty=bool(info), live=live)
    name, start, events, skipped, status = find_log(Path(logs) if logs else path.parent.parent, launch)
    edges = []
    gates = []
    for i, row in enumerate(rows):
        for flag, family in (("sneakEdge", "slide"), ("jumpEdge", "jump")):
            if row[flag]:
                edges.append((i, family))
        if i and row["zkPass"] > rows[i-1]["zkPass"]:
            gates.append(dict(t=row["t"], frame=row["frame"], delta=row["zkPass"]-rows[i-1]["zkPass"],
                              continuous=linked(rows[i-1], row)))
    # If a local match competes with another edge or result, leave it unassigned.
    candidates, used = [], {}
    for i, family in edges:
        possible = [j for j, e in enumerate(events) if e["family"] == family and
                    e["kind"] != "end" and abs(e["t"] - rows[i]["t"]) <= WINDOW]
        candidates.append(possible)
        for j in possible:
            used[j] = used.get(j, 0) + 1
    for gate in gates:
        near = [i for i, kind in edges if kind == "slide" and abs(rows[i]["t"] - gate["t"]) <= WINDOW]
        gate["edge_frame"] = rows[near[0]]["frame"] if len(near) == 1 and gate["continuous"] else None
        local = [e for e in events if e["family"] == "slide" and e["kind"] != "end"
                 and abs(e["t"] - gate["t"]) <= WINDOW]
        gate["clock_candidate"] = (local[0] if len(local) == 1 and gate["continuous"] and
                                   sum(abs(g["t"] - local[0]["t"]) <= WINDOW for g in gates) == 1
                                   else None)
    trials = []
    for (i, family), possible in zip(edges, candidates):
        row = rows[i]
        trial = dict(frame=row["frame"], family=family, edge=row["t"], result="unknown",
                     gate_delta=sum(g["delta"] for g in gates if g["edge_frame"] == row["frame"])
                     if family == "slide" else None,
                     pre=pre_input(rows, i, row["t"]), event=None, end=None, motion=None)
        trials.append(trial)
        if row["zk"] != "1" or not possible:
            continue
        if len(possible) != 1 or used[possible[0]] != 1:
            trial["result"] = "ambiguous"
            continue
        j = possible[0]
        e = events[j]
        trial.update(event=e, result=e["kind"], offset_ms=round((e["t"]-row["t"]).total_seconds()*1000))
        if e["kind"] == "decline":
            continue
        following = next((a for a in events[j+1:] if a["family"] == family), None)
        if not following or following["kind"] != "end" or following["t"] - e["t"] > timedelta(seconds=10):
            continue
        trial["end"] = following
        if family == "slide":
            trial["pre"] = pre_input(rows, i, min(e["t"], row["t"]))
            trial["motion"] = slide_motion(rows, e["t"], following["t"], trial["pre"])
    burst, burst_status = transition_rows(path, rows, live)
    index = {b["frame"]:idx for idx,b in enumerate(burst)}
    clocks = [b["t"] for b in burst]
    for (i, family), trial in zip(edges, trials):
        if family == "slide":
            trial["direction"] = slide_detail(rows, i, trial, burst, index, clocks)
    return dict(session=session, log=name, log_start=start, match=status, skipped=skipped,
                slide_directions=direction_summary(trials), transition_status=burst_status,
                journal=info, has_samples=bool(rows),
                incomplete_tail=incomplete_tail, sample_count=len(rows),
                through=rows[-1]["timestamp"] if rows else None,
                trials=trials, gate_changes=gates, unmatched=[e for j,e in enumerate(events)
                if e["kind"] != "end" and j not in used])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", nargs="?", type=Path, default=session_dir())
    parser.add_argument("--logs", type=Path, help="ZKFluidMovement 로그 폴더")
    parser.add_argument("--live", action="store_true", help="끝에 LF가 없는 마지막 CSV 행만 제외")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()
    try:
        result = correlate(args.source, args.logs, live=args.live)
        if args.json:
            print(json.dumps(result, ensure_ascii=False, default=str, allow_nan=False, indent=2))
        else:
            show_journal(result["journal"], result["has_samples"])
            if result["incomplete_tail"]:
                print("LF가 없는 마지막 CSV 행을 제외했습니다. 완전한 표본 수", result["sample_count"],
                      "마지막 시각", result["through"] or "없음")
            print(result["session"], result["match"], result["log"], result["log_start"])
            print("웅크리기 입력별 집계", result["transition_status"])
            for axis, values in result["slide_directions"]["by_input"].items():
                print(axis, dict(values))
            print("명시적으로 기록된 거절 사유", dict(result["slide_directions"]["decline_reasons"]))
            for axis, evidence in result["slide_directions"]["shift_sector_evidence"].items():
                print("Shift +", axis, "웅크리기 실측", dict(evidence) or "NOT TESTED")
            print("unknown은 대응 기록이 없는 경우입니다. 전방 구간의 실측 방향만으로 방향 고정을 확정할 수 없습니다.")
            for trial in result["trials"]:
                print(trial["edge"], trial["family"], trial["result"], "gate_delta", trial["gate_delta"])
                for k in ("event", "end", "pre", "motion", "direction"):
                    if k not in trial:
                        continue
                    print(" ", k, trial[k] or "unknown")
            for k in ("gate_changes", "skipped", "unmatched"):
                print(k, result[k])
            print("시각 기반 후보입니다. 자동 호환성 판정은 제공하지 않습니다.")
        return 0
    except (OSError, ValueError, csv.Error, OverflowError) as exc:
        print(f"ZK 분석 오류 — {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
