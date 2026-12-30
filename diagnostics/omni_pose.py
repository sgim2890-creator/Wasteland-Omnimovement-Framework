"""Audit one E4.5 transition log. Pose requests, graph exposure and XY are independent."""
from collections import Counter, defaultdict
from itertools import groupby
import math
import sys

if __package__:
    from . import directional_alignment as da, stride_direction as feet
else:
    import directional_alignment as da, stride_direction as feet

diag, base = da.diag, da.base
AXES = base.AXES
PAIRS = ("L-R", "F-B", "FL-BR", "FR-BL", "FL-FR", "BL-BR")
POSES = ("Native", "Omni")
PARTS = ("actorYaw", "pelvisYaw", "chestYaw", "upperBodyYaw", "headYaw", "weaponYaw")


def observed(r):
    if "activePose" in r:
        return r["activePose"] if r["activePose"] in (*POSES, "None") else "Unknown"
    if r.get("poseGraphState") == "48":
        return "Omni"
    if diag.actor(r) == diag.graph(r) == "1":
        return "Native"
    if diag.actor(r) == diag.graph(r) == "0" and base.number(r, "poseGraphState") is not None:
        return "None"
    return "Unknown"


def entered(previous, pose):
    # Actor can follow the graph by an update. A measured partial state excludes a
    # previous joint activation, unlike a missing probe.
    if pose == "Native":
        return ("0" in (diag.actor(previous),diag.graph(previous))
                or observed(previous) == "None")
    prior = base.number(previous, "poseGraphState")
    return prior != 48 if prior is not None else observed(previous) in ("Native", "None")


def session(r):
    sid = r.get("omniSessionID", diag.sid(r))
    return sid if sid not in base.MISSING | {"0"} else None


def linked(a, b):
    return base.connected(a, b) and all(a.get(k) == b.get(k) for k in
        ("actorIdentity", "cellIdentity", "graphIdentity", "sprintGeneration", "weapon"))


def eligible(r):
    return (r["camera"] == "3P" and r["ground"] == "1" and r["external"] == "0"
            and r.get("externalAnimationState") == "0" and r["reason"] == "none"
            and all(r.get(k) != "1" for k in ("externalMovementActive", "isAiming",
                                               "isFiring", "isReloading", "exhausted")))


def timing(values, threshold=None):
    known = [(frame, v) for frame, v in values if v is not None]
    summary = da.stats(v for _, v in known)
    if not summary:
        return None
    p99 = sorted(v for _, v in known)[math.ceil(.99*len(known))-1]
    limit = threshold if threshold is not None else p99
    return dict(summary, p99=p99, peak_frame=max(known, key=lambda item: item[1])[0],
                threshold=limit, frames_above=[f for f, v in known if v > limit])


def jitter(rows):
    # The incoming frame duration is a recording interval, not a GPU frame time.
    intervals, speed_changes, yaw_changes = [], [], []
    speed = prior = None
    for r in rows:
        frame = r["frame"]
        contiguous = linked(prior, r)
        dt = r["ms"]-prior["ms"] if prior else None
        logged = base.number(r, "frameTimeMs")
        elapsed = logged if "frameTimeMs" in r else dt if contiguous else None
        if elapsed is not None and elapsed > 0:
            intervals.append((frame, elapsed))
        current = None
        if contiguous and dt >= 1:
            a, b = diag.own.point(prior), diag.own.point(r)
            if a and b:
                current = 1000*math.dist(a, b)/dt
                if speed is not None:
                    speed_changes.append((frame, abs(current-speed)))
            if None not in (r["yaw"], prior["yaw"]):
                yaw_changes.append((frame, abs(diag.angle_degrees(r["yaw"]-prior["yaw"]))))
        speed, prior = current, r
    return dict(frame_ms=timing(intervals, 30), abs_xy_speed_change=timing(speed_changes),
                abs_camera_yaw_step_deg=timing(yaw_changes))


def windows(rows):
    # Retain the historical movement windows and cut at any change of omni session.
    for (sid,tgm), batch in groupby(rows, lambda r: (session(r),base.god_mode(r))):
        for w, block in da.windows(list(batch)):
            states = Counter(map(observed, block))
            w.update(omni_session=sid, confirmed_god_mode=tgm, gun_state=block[0].get("gunState"),
                     camera_id=block[0].get("cameraId"), fov=block[0].get("worldFOV"),
                     active_frames=dict(states), correction_deg=da.stats(
                         da.numeric(r, "poseCorrection", "graphLeftTurnDeg") for r in block),
                     timing=jitter(block))
            if "omniSessionID" in block[0] and sid is None:
                w["excluded"].append("no_omni_session")
            if tgm:
                w["excluded"].append("god_mode")
            # PCA needs its own 250 ms warmup. No lower-body verdict from state 48 alone.
            w["stride"] = (feet.measure(block) if all(da.numeric(r, "actorYaw") is not None
                                                     for r in block) else None)
            yield w


def motion(group):
    if not group:
        return None
    total = sum(w["duration_ms"] for w in group)
    def heading(key):
        return da.circular([(math.radians(v), w["duration_ms"]) for w in group
                            if (v := w["facing_minus_camera_deg"][key]) is not None])
    error = sum(w["mean_abs_error_deg"]*w["duration_ms"] for w in group)/total
    return dict(count=len(group), duration_ms=total, xy_speed=1000*sum(w["path_xy"] for w in group)/total,
                xy_angle_deg=da.circular([(math.radians(w["actual_deg"]), w["duration_ms"]) for w in group]),
                mean_abs_error_deg=error, within_5_deg=error <= 5, heading_deg={k:heading(k) for k in PARTS},
                stride_error_deg=da.stats(w["stride"]["axis_xy_error_deg"] for w in group if w["stride"]))


def comparisons(records):
    groups = defaultdict(lambda: defaultdict(list))
    for w in records:
        if w["excluded"] or w["weapon"] in base.MISSING | {"00000000"}:
            continue
        key = tuple(w[k] for k in ("kind", "weapon", "gun_state", "camera_id", "fov"))
        groups[key][w["direction"]].append(w)
    for (kind, weapon, gun, cam, fov), directions in groups.items():
        profiles = {d:motion(parts) for d, parts in directions.items()}
        symmetric = {}
        for left, right in (("FL","FR"), ("L","R"), ("BL","BR")):
            if left in profiles and right in profiles:
                a, b = profiles[left], profiles[right]
                la, rb = a["heading_deg"], b["heading_deg"]
                symmetric[left+"-"+right] = dict(
                    speed_difference_pct=200*(b["xy_speed"]-a["xy_speed"])/(a["xy_speed"]+b["xy_speed"]),
                    heading_mirror_error_deg={k:abs(da.wrap(la[k]+rb[k]))
                                              if None not in (la[k],rb[k]) else None for k in PARTS})
        if "F" in profiles:
            for v in profiles.values():
                v["ratio_to_F"] = v["xy_speed"]/profiles["F"]["xy_speed"]
        yield dict(kind=kind, weapon=weapon, gun=gun, camera_id=cam, world_fov=fov,
                   profiles=profiles, symmetry=symmetric)


def sequences(rows):
    """A held opposing-key exchange may be neutral for <=80 ms but cannot bridge missing data."""
    block, last_active = [], None
    for r in rows:
        live = diag.held(r) and eligible(r) and session(r) is not None
        moving = diag.direction(r) in AXES and r.get("sprintIntent") == "1"
        if block and (not live or not linked(block[-1], r) or session(block[-1]) != session(r)
                      or (block[-1] is not last_active and r["ms"]-last_active["ms"] > 80)):
            yield block
            block = []
        if live and moving:
            last_active = r
            block.append(r)
        elif live and block and diag.direction(r) == "None" and r["ms"]-last_active["ms"] <= 80:
            block.append(r)
        elif block:
            yield block
            block = []
    if block:
        yield block


def transitions(block):
    # Count one lap per eight steps. Repeated rows and short neutral key exchanges are not steps.
    change, laps, prior, signed, anchor = [], [], None, 0, 0
    for i, r in enumerate(block):
        d = diag.direction(r)
        if d not in AXES or d == prior:
            continue
        if prior is not None:
            step = (AXES.index(d)-AXES.index(prior)) % 8
            step = 1 if step == 1 else -1 if step == 7 else 0
            if signed*step <= 0:
                signed, anchor = 0, prev
            signed += step
            change.append(dict(frame=r["frame"], edge=prior+"-"+d, pose=observed(r),
                               omni_session=session(r), from_pose=observed(block[i-1])))
            if abs(signed) == 8:
                path = block[anchor:i+1]
                laps.append(dict(turn="CW" if signed>0 else "CCW", first=path[0]["frame"],
                                 last=r["frame"], omni_session=session(r),
                                 none_frames=sum(observed(x)=="None" for x in path),
                                 unknown_frames=sum(observed(x)=="Unknown" for x in path)))
                signed = 0
        prior, prev = d, i
    return change, laps


def continuity(rows):
    changes, laps, gaps, restarts, splits = [], [], [], [], []
    for a, b in zip(rows, rows[1:]):
        if linked(a,b) and all(diag.held(r) and eligible(r) and diag.direction(r) in AXES and
                               r.get("sprintIntent")=="1" for r in (a,b)) and session(a)!=session(b):
            splits.append(b["frame"])
    for block in sequences(rows):
        edges, turns = transitions(block)
        changes.extend(edges)
        laps.extend(turns)
        # Route handoffs are not restarts. Count fresh requests on an uninterrupted same route.
        route = None
        seen = False
        for r in block:
            desired = r.get("desiredPose")
            if desired not in POSES:
                route, seen = None, False
                continue
            if desired != route:
                route, seen = desired, False
            requested = r.get("startRequested" if route=="Native" else "poseStartRequested")=="1"
            if requested and seen:
                restarts.append(r["frame"])
            seen |= requested or observed(r)==route
        i = 0
        for state, group in groupby(block, observed):
            part = list(group)
            j = i+len(part)
            if state not in POSES:
                gaps.append(dict(first=part[0]["frame"], last=part[-1]["frame"], state=state,
                                 ms=part[-1]["ms"]-part[0]["ms"], session=session(part[0]),
                                 between_poses=i>0 and j<len(block) and observed(block[i-1]) in POSES
                                               and observed(block[j]) in POSES))
            i = j
    count = Counter(e["edge"] for e in changes)
    return dict(edges=changes, laps=laps, cw=sum(t["turn"]=="CW" for t in laps),
                ccw=sum(t["turn"]=="CCW" for t in laps),
                exchanges={k:count[k]+count["-".join(reversed(k.split("-")))] for k in PAIRS},
                gaps=gaps, restart_request_frames=restarts if "desiredPose" in rows[0] else None,
                session_break_frames=splits if "omniSessionID" in rows[0] else None)


def safety(rows):
    stuck, block = [], []
    risks = defaultdict(list)
    def flush():
        if block and block[-1]["ms"]-block[0]["ms"]>=500:
            stuck.append(dict(first=block[0]["frame"], last=block[-1]["frame"],
                              ms=block[-1]["ms"]-block[0]["ms"], pose=observed(block[0])))
        block.clear()
    for r in rows:
        actor, omni = diag.actor(r)=="1", observed(r)=="Omni"
        external = r["external"]=="1" or r.get("externalMovementActive")=="1"
        wrote = r.get("wofAccelerationApplied")=="1"
        drain = (base.number(r,"wofAPDrained") or 0)>0
        for reason, flag in (("actor_omni",actor and omni), ("actor_wof_write",actor and wrote),
                             ("god_mode_wof_debit",base.god_mode(r) and drain),
                             ("free_cost_wof_debit",base.free_cost(r) and drain),
                             ("actor_wof_debit",actor and drain), ("external_wof_debit",external and drain),
                             ("external_wof_write",external and wrote), ("external_omni",external and omni),
                             ("camera_gate",r.get("cameraGate")=="1")):
            if flag:
                risks[reason].append(r["frame"])
        released = (diag.value(r,"physicalShift","physicalSprintInput")=="0" or diag.direction(r)=="None")
        candidate = released and observed(r) in POSES and eligible(r)
        if block and (not candidate or not linked(block[-1],r) or observed(block[-1])!=observed(r)):
            flush()
        if candidate:
            block.append(r)
    flush()
    return dict(overlap_or_gate_frames=dict(risks), stuck_candidates=stuck,
                camera_gate=base.histogram(rows,"cameraGate"), zk=base.histogram(rows,"zkEligibility"),
                ap_verification=base.histogram(rows,"apVerificationState"),
                god_mode=base.histogram(rows,"godMode"),
                external_frames=sum(r.get("externalMovementActive")=="1" for r in rows))


def analyze(rows):
    rows, result = da.prepare(rows)
    modern = "omniSessionID" in rows[0]
    records = list(windows(rows))
    entries, carry, starts = defaultdict(Counter), Counter(), defaultdict(list)
    inputs = defaultdict(list)
    prev = None
    for r in rows:
        d = diag.direction(r)
        if d in AXES and diag.held(r) and r["camera"]=="3P":
            inputs[d].append(r)
            pose = observed(r)
            if pose in POSES and linked(prev,r):
                if observed(prev)!=pose and entered(prev,pose):
                    entries[d][pose] += 1
                elif (observed(prev)==pose and diag.direction(prev)!=d and diag.held(prev)
                      and session(r) and session(r)==session(prev)):
                    carry[d] += 1
            if r.get("poseStartRequested")=="1" or r.get("startRequested")=="1":
                starts[d].append(r["frame"])
        prev = r
    directions = {}
    for d in AXES:
        sample = inputs[d]
        active = Counter(map(observed,sample))
        supported = modern or d in diag.TARGET
        wanted = "Native" if d=="F" else "Omni"
        status = ("UNSUPPORTED (pre-E4.5)" if not supported else "NOT TESTED" if not sample
                  else "OBSERVED" if active[wanted] else "INSUFFICIENT DATA" if active["Unknown"]==len(sample)
                  else "NOT OBSERVED")
        drained = [v for r in sample if (v:=base.number(r,"wofAPDrained")) is not None]
        usable = [w for w in records if w["direction"]==d and not w["excluded"]]
        directions[d] = dict(status=status, supported=supported, input_frames=len(sample),
            desired=base.histogram(sample,"desiredPose"), active=dict(active),
            requested_frames=starts[d], actual_entries=dict(entries[d]), carried_entries=carry[d],
            native_requests=base.count(sample,"startRequested"), native_accepted=base.count(sample,"startAccepted"),
            omni_requests=base.count(sample,"poseStartRequested"), omni_accepted=base.count(sample,"poseStartAccepted"),
            session_count=len({session(r) for r in sample if session(r)}),
            wof_written=base.count(sample,"wofAccelerationApplied"),
            ap_owner=base.histogram(sample,"apDrainOwner"), wof_ap_sum=sum(drained) if drained else None,
            correction_deg=da.stats(da.numeric(r,"poseCorrection","graphLeftTurnDeg") for r in sample),
            exploratory=motion([w for w in usable if w["kind"]=="exploratory"]),
            stable=motion([w for w in usable if w["kind"]=="stable"]), jitter=jitter(sample))
    result.update(omni_schema=modern, directions=directions, continuity=continuity(rows), safety=safety(rows),
                  comparisons=list(comparisons(records)), windows=records,
                  recording_gaps=[b["frame"] for a,b in zip(rows,rows[1:]) if b["frame"]!=a["frame"]+1
                                  or b["ms"]-a["ms"]>120],
                  limits=result["limits"]+" OBSERVED indicates expected graph exposure, not a visible pose. "
                  "Entries require an observed edge, carried exposure requires a shared session. Laps track input. "
                  "Pose gaps are sampled lower bounds. Timing uses incoming intervals >30 ms and step changes >P99. "
                  "Overlap and 500 ms release flags require review. AP ownership is not inferred from net loss. "
                  "Direction summaries include all weapons. Compare matched strata for speed and symmetry.")
    return result


def report(result):
    print("dir status | input | native/omni requests | observed entries | exposure | carried | "
          "exploratory/stable (n, speed, angle, MAE, <=5deg, head, shoulders)")
    def show(v):
        return round(v,2) if v is not None else "?"
    for d, p in result["directions"].items():
        def measure(w):
            return ([w["count"],show(w["xy_speed"]),show(w["xy_angle_deg"]),show(w["mean_abs_error_deg"]),
                     w["within_5_deg"],show(w["heading_deg"]["headYaw"]),show(w["heading_deg"]["upperBodyYaw"])]
                    if w else "-")
        print(d,p["status"],p["input_frames"],[p["native_requests"],p["omni_requests"]],
              p["actual_entries"],p["active"],p["carried_entries"],measure(p["exploratory"]),measure(p["stable"]))
        if p["input_frames"]:
            print("  WOF AP",show(p["wof_ap_sum"]),"frame ms mean/max/p95/p99, >30 ms frames",
                  ([show(t[k]) for k in ("mean","max","p95","p99")],t["frames_above"])
                  if (t:=p["jitter"]["frame_ms"]) else "unknown")
    c=result["continuity"]
    print("Laps CW/CCW",c["cw"],c["ccw"],"exchanges",c["exchanges"])
    print("Restarts",c["restart_request_frames"],"session breaks",c["session_break_frames"],
          "pose gaps",sum(g["between_poses"] and g["state"]=="None" for g in c["gaps"]),
          "recording gaps",len(result["recording_gaps"]))
    for match in result["comparisons"]:
        if match["symmetry"]:
            print(match["weapon"],match["kind"],"symmetry",match["symmetry"])
    print("Safety",result["safety"])


if __name__=="__main__":
    sys.exit(da.cli(analyze,report,"omni_pose"))
