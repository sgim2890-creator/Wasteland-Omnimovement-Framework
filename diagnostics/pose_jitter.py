"""Inspect WOF high-resolution timing, pose, camera and movement around input edges."""
import argparse
from collections import Counter, defaultdict
import csv
import json
import math
from pathlib import Path
from statistics import fmean, pstdev
import sys
from tempfile import TemporaryDirectory

if __package__:
    from . import stride_jitter as sj
else:
    import stride_jitter as sj

align, diag, num = sj.alignment, sj.diag, sj.num
base = align.base
PARTS = ("root", "pelvis", "spine", "upperBody", "head")
RAW = ("frame", "ms", "weaponForm", "sprintSessionID", "physicalShift", "movementInput",
       "sprintIntent", "reason", "ap", "godMode", "apBlockedReason", "apDrainOwner", "wofAPDrained",
       "omniSessionID", "poseAllowed", "poseRestartReason", "graphTransition", "poseTargetDeg",
       "external", "zkMovementState", "isAiming", "isFiring",
       "movementOwner", "wofAccelerationApplied", "inertiaState", "accelerationResetReason",
       "poseOwner", "poseRoute", "poseLifecycleState", "poseGraphState", "poseRequest",
       "poseReason", "desiredPose", "activePose", "actorSprint", "graphSprint", "cameraGate",
       "camera", "ground", "externalMovementActive", "poseGeneration", "graphIdentity",
       "requestID","sprintOwner","startDispatched","stopDispatched","cameraPitchDeltaDeg",
       "cameraDistance","cameraRelativeZ","isReloading","gunState",
       "upperProbeStatus", "upperProbeAgeMs", "x", "y", "z")
DIRECT = ("worldFOV", "filterOutputSpeed", "originalSpeed", "actualHorizontalSpeed",
          "effectiveRetention", "poseCorrection", "poseCorrectionDelta", "graphLeftTurnDeg")
LIMITS = dict(probe_max_ms=100, yaw_jump_deg=12, correction_jump_deg=8,
              camera_jump_deg=5, speed_drop_pct=20, min_speed=100, long_interval_ms=30)


def load(source):
    """Preserve the original capture. Reject malformed complete rows even in a live snapshot."""
    path = base.locate(source)
    try:
        return base.load(path), 0
    except (ValueError, csv.Error):
        data = path.read_bytes()
        end = data.rfind(b"\n")+1
        if not end or end == len(data):
            raise
        with TemporaryDirectory() as folder:
            copy = Path(folder)/path.name
            copy.write_bytes(data[:end])
            return base.load(copy), len(data)-end


def stats(group, field):
    vals = sorted((r[field], r["frame"]) for r in group if r.get(field) is not None)
    if not vals:
        return None
    vs, frames = zip(*vals)
    n = len(vs)
    return dict(n=n, mean=fmean(vs), sd=pstdev(vs), min=vs[0], min_frame=frames[0],
                p95=vs[math.ceil(.95*n)-1], p99=vs[math.ceil(.99*n)-1],
                max=vs[-1], max_frame=frames[-1])


def linked(a,b):
    # Release/handoff can intentionally change the input ID. Never bridge a missing
    # frame, a stall, a camera change or an actor/graph/equipment replacement.
    return diag.linked(a,b) and all(a.get(k)==b.get(k) for k in
        ("actorIdentity","cellIdentity","graphIdentity","weapon"))


def measure(rows):
    points, probe, start, held_since = [], {}, 0, 0
    for i, r in enumerate(rows):
        a = rows[i-1] if i else None
        if not i or not linked(a,r):
            start = i
        if i==start or not diag.held(r) or not diag.held(a) or r.get("sprintSessionID")!=a.get("sprintSessionID"):
            held_since = i
        if i==start or any(r.get(k)!=a.get(k) for k in
                           ("sprintSessionID","omniSessionID","poseGeneration","poseRequest")):
            probe.clear()
        p = {k:r.get(k) for k in RAW}
        p.update({k:num(r,k) for k in DIRECT})
        p.update(block=start, direction=diag.direction(r), held=diag.held(r),
                 frameTimeMs=num(r,"frameTimeMs"), cameraDeg=None, actorDeg=None)
        actor = num(r,"actorYaw")
        for key, value in (("cameraDeg",r["yaw"]),("actorDeg",actor)):
            if value is not None:
                p[key] = math.degrees(value)
        if actor is not None and r["yaw"] is not None:
            p["actorCameraDeg"] = sj.angle(actor,r["yaw"])
        for part in PARTS:
            yaw = num(r,part+"Yaw")
            if yaw is not None and actor is not None:
                p[part+"ActorDeg"] = sj.angle(yaw,actor)
        if i>start:
            prev = points[-1]
            p["intervalMs"] = r["ms"]-a["ms"]
            for key in ("actorDeg","cameraDeg","actorCameraDeg","worldFOV"):
                if p.get(key) is not None and prev.get(key) is not None:
                    p[key+"Step"] = abs(align.wrap(p[key]-prev[key]))
            p["cameraXYStep"] = sj.distance(a,r,"cameraRelativeX","cameraRelativeY")
            p["xyStep"] = sj.distance(a,r,"x","y")
            # Path speed across ~100 ms is less sensitive to the one-tick offset in
            # coordinate timestamps than a single displacement divided by current dt.
            j = i
            path = 0.
            while j>start and p["ms"]-points[j-1]["ms"]<=150:
                d = (p if j==i else points[j]).get("xyStep")
                if d is None:
                    break
                path += d
                j -= 1
                old = points[j]
                dt = p["ms"]-old["ms"]
                if dt >= 100:
                    p["xySpeed100"] = path*1000/dt
                    p["xyFromFrame"] = old["frame"]
                    if (old.get("xySpeed100",0)>=LIMITS["min_speed"] and p["held"] and
                            old["xyFromFrame"]>=rows[held_since]["frame"]):
                        p["speedDropPct"] = 100*(old["xySpeed100"]-p["xySpeed100"])/old["xySpeed100"]
                    break
        for key in (*[x+"ActorDeg" for x in PARTS],"graphLeftTurnDeg","poseCorrection"):
            if p.get(key) is None:
                continue
            prior = probe.get(key)
            if prior and p["ms"]-prior["ms"]<=LIMITS["probe_max_ms"]:
                p[key+"Step"] = abs(align.wrap(p[key]-prior[key]))
                p[key+"FromFrame"] = prior["frame"]
                p[key+"ElapsedMs"] = p["ms"]-prior["ms"]
            probe[key] = p
        if p["poseCorrectionDelta"] is not None:
            p["absCorrectionDelta"] = abs(p["poseCorrectionDelta"])
        points.append(p)
    return points


def detect(points):
    seen48 = False
    last_held = -math.inf
    for i, p in enumerate(points):
        if i==p["block"]:
            seen48 = p["poseGraphState"]=="48"
            last_held = -math.inf
            continue
        a = points[i-1]
        tags = []
        if not (a["held"] and p["held"] and a["sprintSessionID"]==p["sprintSessionID"]
                and a["omniSessionID"]==p["omniSessionID"]):
            seen48 = False
        if a["held"] and p["physicalShift"]=="0":
            tags.append("shiftRelease")
        if a["held"] and a["direction"] in base.AXES:
            last_held = a["ms"]
        if a["direction"] in base.AXES and p["movementInput"]=="0" and p["ms"]-last_held<=250:
            tags.append("movementRelease")
            last_held = -math.inf
        if p["held"] and p["direction"] in base.AXES:
            for key in PARTS:
                if p.get(key+"ActorDegStep",0)>=LIMITS["yaw_jump_deg"]:
                    tags.append(key+"Jump")
            if max(p.get("absCorrectionDelta",0),p.get("poseCorrectionStep",0),
                   p.get("graphLeftTurnDegStep",0))>=LIMITS["correction_jump_deg"]:
                tags.append("correctionStep")
            if p.get("cameraDegStep",0)>=LIMITS["camera_jump_deg"]:
                tags.append("cameraTurn")
            if p["intervalMs"]>=LIMITS["long_interval_ms"]:
                tags.append("longInterval")
            if p["frameTimeMs"] is not None and p["frameTimeMs"]>=LIMITS["long_interval_ms"]:
                tags.append("longFrame")
            if p.get("speedDropPct",0)>=LIMITS["speed_drop_pct"]>a.get("speedDropPct",0):
                tags.append("xySpeedDrop")
            if a["held"] and a["direction"] in base.AXES:
                if a["movementOwner"] in ("WOFMovement","VanillaSprint") and p["movementOwner"] in ("Engine","Suspended","ExternalMovement"):
                    tags.append("movementYield")
                if a["movementOwner"]=="WOFMovement" and p["movementOwner"]=="VanillaSprint":
                    tags.append("nativeHandoff")
                if a["poseOwner"]=="WOF" and p["poseOwner"] not in base.MISSING|{"WOF"}:
                    tags.append("poseYield")
                if a["poseGraphState"]=="48" and p["poseGraphState"] not in base.MISSING|{"48"}:
                    tags.append("graphExit")
                if p["poseGraphState"]=="48" and a["poseGraphState"] not in base.MISSING|{"48"} and seen48:
                    tags.append("graphReentry")
                if a["activePose"] in ("Omni","Native") and p["activePose"]=="None":
                    tags.append("activePoseExit")
                if p["poseRestartReason"] in ("retry","directionChange","sameIntent") or (
                        p["poseRoute"]=="sentStart" and seen48):
                    tags.append("poseRestartRequest")
            seen48 |= p["poseGraphState"]=="48"
        if tags:
            yield i,tags


def window(points,i,tags,span):
    p = points[i]
    j,k = i,i
    while j>p["block"] and p["ms"]-points[j-1]["ms"]<=span:
        j -= 1
    while k+1<len(points) and points[k+1]["block"]==p["block"] and points[k+1]["ms"]-p["ms"]<=span:
        k += 1
    event = dict(frame=p["frame"],ms=p["ms"],tags=tags,direction=p["direction"],
                 before=points[j]["frame"],after=points[k]["frame"],
                 before_ms=p["ms"]-points[j]["ms"],after_ms=points[k]["ms"]-p["ms"],
                 prior=points[i-1],at=p,following=points[i+1] if k>i else None)
    if "movementRelease" in tags:
        # Neither the last moving step into the release frame nor a new input
        # belongs to the no-input residual. Report only contiguous captured steps.
        dist = 0.
        last = p
        for r in points[i+1:k+1]:
            if (r["movementInput"]!="0" or r.get("xyStep") is None or r["external"]!="0"
                    or r["externalMovementActive"]=="1" or r["ground"]!="1" or r["reason"]!="none"):
                break
            dist += r["xyStep"]
            last = r
        event.update(residualXY=dist if last!=p else None,residualMs=last["ms"]-p["ms"])
    return event, range(j,k+1)


def analyze(rows,span=250.):
    rows = align.checked(rows)
    data = measure(rows)
    metrics = ("intervalMs","frameTimeMs","actorCameraDeg","actorDegStep","cameraDegStep","cameraXYStep",
               "worldFOVStep","xySpeed100","speedDropPct","absCorrectionDelta","poseCorrectionStep",
               "graphLeftTurnDegStep",*DIRECT,
               *(x+"ActorDeg"+s for x in PARTS for s in ("","Step")))
    groups = defaultdict(list)
    for p in data:
        if p["held"] and p["direction"] in base.AXES:
            groups["held"].append(p)
            groups[p["direction"]].append(p)
    profiles = {d:{k:stats(group,k) for k in metrics} for d,group in groups.items()}
    events, selected = [],defaultdict(list)
    for i,tags in detect(data):
        event, indices = window(data,i,tags,span)
        events.append(event)
        for n in indices:
            selected[n].append(str(event["frame"]))
    reasons = {k:dict(Counter(e["at"]["apBlockedReason"] or "Unknown"
                               for e in events if k in e["tags"] and e["at"]["reason"]=="limited"))
               for k in ("movementYield","graphExit")}
    return dict(session=rows[0]["session"],release=rows[0].get("releaseTag"),rows=len(rows),
                thresholds=LIMITS,span_ms=span,profiles=profiles,
                limited_reasons=reasons,
                counts=dict(Counter(t for event in events for t in event["tags"])),
                breaks=sum(p["block"]==i for i,p in enumerate(data))-1,
                events=events,windows=[dict(data[n],eventFrames="|".join(selected[n])) for n in sorted(selected)],
                limits="Held includes transitions, turns and engine yields. Steps use absolute degrees relative to actor, "
                       "except actor/camera world steps. Frame interval is callback time. Speed uses path XY over 100-150 ms. "
                       "Graph 48, probe and correction changes do not establish a rendered pose or jitter cause. "
                       "No-input residual is a bounded observation, not evidence of forced motion.")


def save(result,folder):
    folder.mkdir(parents=True,exist_ok=True)
    (folder/"pose_jitter.json").write_text(json.dumps(result,allow_nan=False,indent=2),encoding="utf-8")
    windows = result["windows"]
    with (folder/"pose_jitter.csv").open("w",newline="",encoding="utf-8-sig") as f:
        writer = csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for r in windows for k in r)) or ["frame"])
        writer.writeheader()
        writer.writerows(windows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source",type=Path,nargs="*",help="WOF folders or transitions CSVs, analyzed separately")
    parser.add_argument("--json",action="store_true")
    parser.add_argument("--out",type=Path)
    parser.add_argument("--window-ms",type=float,default=250.)
    args = parser.parse_args()
    if not 1<=args.window_ms<=2000:
        parser.error("Specify 1 to 2000 ms per side")
    results = []
    for source in args.source or [base.location()]:
        try:
            rows,ignored = load(source)
            result = analyze(rows,args.window_ms)
            result["ignored_tail_bytes"] = ignored
            if args.out:
                folder = args.out
                if len(args.source)>1:
                    folder = folder/base.locate(source).stem
                save(result,folder)
        except (OSError,ValueError,KeyError,csv.Error) as exc:
            parser.error(str(exc))
        if args.json:
            results.append(result)
            continue
        print(result["session"],result["release"],len(rows),"frames",ignored,"ignored tail bytes",result["counts"])
        print("Limited at edge",result["limited_reasons"])
        for key,v in result["profiles"].get("held",{}).items():
            if v:
                print(key,"n",v["n"],"mean/p95/p99/max",*(round(v[x],3) for x in ("mean","p95","p99","max")),"at",v["max_frame"])
        for ev in result["events"]:
            print(ev["frame"],ev["direction"],",".join(ev["tags"]),ev["before"],"..",ev["after"])
        print(result["limits"])
    if args.json:
        print(json.dumps(results[0] if len(results)==1 else results,allow_nan=False))


if __name__=="__main__":
    sys.exit(main())
