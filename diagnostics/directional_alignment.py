"""Single-session WOF heading diagnostics. Signed right is positive. Graph state is not a bone measurement."""
import argparse
from collections import Counter, defaultdict
import csv
import json
import math
from pathlib import Path
from statistics import mean, median
import sys

if __package__:
    from . import diagonal_trials as diag
else:
    import diagonal_trials as diag

base = diag.base
TARGET = dict(zip(base.AXES, (0,45,90,135,180,-135,-90,-45)))
# Comparisons along the measured chain, not claims about the user's skeleton hierarchy.
PARENT = {"rootYaw":"actorYaw","comYaw":"rootYaw","pelvisYaw":"comYaw","spineYaw":"comYaw",
          "spine2Yaw":"spineYaw","chestYaw":"spine2Yaw","neckYaw":"chestYaw","headYaw":"neckYaw",
          "leftCollarYaw":"chestYaw","rightCollarYaw":"chestYaw","upperBodyYaw":"chestYaw","weaponYaw":"upperBodyYaw"}
YAWS = ("actorYaw",*PARENT)
LABELS = ("exploratory","stable")


def numeric(r, key, old=None):
    # -1 radian and a left stick axis of -1 are valid signed values.
    return diag.signed(r, key if key in r else old)


def wrap(deg):
    return math.remainder(deg,360.)


def circular(values):
    x = sum(math.sin(a)*dt for a,dt in values)
    y = sum(math.cos(a)*dt for a,dt in values)
    return math.degrees(math.atan2(x,y)) if math.hypot(x,y)>1.e-8 else None


def stats(values):
    valid = sorted(x for x in values if x is not None)
    return dict(n=len(valid),mean=mean(valid),median=median(valid),min=valid[0],max=valid[-1],
                p95=valid[math.ceil(.95*len(valid))-1]) if valid else None


def known_med(values):
    valid = [v for v in values if v is not None]
    return median(valid) if valid else None


def checked(rows):
    if not rows:
        raise ValueError("No observations")
    for r in rows:
        if any(r.get(k)!=rows[0].get(k) for k in (*base.IDENTITY,"releaseTag","animationMode")):
            raise ValueError("Mixed sessions or configurations")
    return [dict(r,yaw=numeric(r,"cameraYaw","yaw")) for r in rows]


def linked(a,b):
    return diag.linked(a,b) and all(a.get(k)==b.get(k) for k in
        ("actorIdentity","cellIdentity","graphIdentity","weapon","sprintSessionID"))


def observable(r):
    return (diag.held(r) and r["camera"]=="3P" and r["ground"]=="1" and r["reason"]=="none" and
            r.get("external")=="0" and r.get("externalMovementActive")!="1" and
            r.get("externalAnimationState")=="0" and
            not any(r.get(k)=="1" for k in ("isAiming","isFiring","isReloading")) and
            r.get("collisionStatus") not in ("collision","detected","1") and
            r.get("slopeStatus") not in ("slope","steep","detected","1") and
            diag.own.point(r) is not None and numeric(r,"z") is not None and r["yaw"] is not None)


def runs(rows):
    run,prior = [],None
    for r in rows:
        d=diag.direction(r)
        valid=(observable(r) and d in TARGET and r.get("sprintIntent")=="1" and
               r.get("stopPending")!="1" and
               (diag.actor(r)=="1" or r.get("wofAccelerationApplied")=="1"))
        key=(d,diag.actor(r),diag.graph(r),r.get("gunState"),r.get("movementOwner"),
             r.get("sprintOwner"),diag.own.key(r))
        if run and (not valid or key!=prior or not linked(run[-1],r)):
            yield run
            run=[]
        if valid:
            run.append(r)
        prior=key
    if run:
        yield run


def measure(block):
    """Pair filter values on frame i with displacement i -> i+1, rotating each step by yaw i."""
    a,b=block[0],block[-1]
    d=diag.direction(a)
    target=TARGET[d]
    duration=b["ms"]-a["ms"]
    fwd=right=path=error=moving=0.
    angles=defaultdict(list)
    for r,nxt in zip(block,block[1:]):
        dt=nxt["ms"]-r["ms"]
        x,y=diag.own.point(r)
        xx,yy=diag.own.point(nxt)
        dx,dy=xx-x,yy-y
        step=math.hypot(dx,dy)
        path+=step
        yaw=r["yaw"]
        heading=math.atan2(dx,dy)
        theta=heading-yaw
        fwd+=step*math.cos(theta)
        right+=step*math.sin(theta)
        if step>1.e-7:
            moving+=dt
            error+=abs(wrap(math.degrees(theta)-target))*dt
        for k in YAWS:
            part=numeric(r,k)
            if part is not None:
                angles[k].append((part-yaw,dt))
        actor=numeric(r,"actorYaw")
        local=numeric(r,"filterLocalRad")
        if r.get("callback")=="1" and actor is not None and local is not None:
            angles["filter"].append((actor+local-yaw,dt))
    actual=math.degrees(math.atan2(right,fwd)) if math.hypot(right,fwd)>1.e-7 else None
    rel={k:circular(angles[k]) if k in PARENT or len(angles[k])==len(block)-1 else None for k in (*YAWS,"filter")}
    delta={k:wrap(actual-v) if None not in (actual,v) else None for k,v in rel.items()}
    return dict(direction=d,first=a["frame"],last=b["frame"],duration_ms=duration,
                weapon=a["weaponForm"],owner=a.get("movementOwner"),actor_sprint=diag.actor(a),
                sprint_session=diag.sid(a),target_deg=target,actual_deg=actual,
                signed_error_deg=wrap(actual-target) if actual is not None else None,
                mean_abs_error_deg=error/moving if moving>0 else None,
                facing_minus_camera_deg=rel,xy_minus_facing_deg=delta,
                path_xy=path,speed=1000*path/duration,forward=1000*fwd/duration,right=1000*right/duration,
                yaw_excursion_deg=max(abs(diag.angle_degrees(r["yaw"]-a["yaw"])) for r in block),
                height_excursion=max(abs(float(r["z"])-float(a["z"])) for r in block),
                net_xy=math.dist(diag.own.point(a),diag.own.point(b)),
                graph_direction_raw=stats(numeric(r,"graphMovementDirection") for r in block),
                all_48=all(r.get("poseGraphState")=="48" for r in block) if
                       all(base.number(r,"poseGraphState") is not None for r in block) else None)


def windows(rows):
    """Exploratory tails and independent 2s tests are reported separately, never pooled."""
    for run in runs(rows):
        for kind,warmup,minimum in (("exploratory",diag.SHORT_WARMUP,diag.SHORT_WINDOW),
                                    ("stable",diag.WARMUP,diag.WINDOW)):
            tail=[r for r in run if r["ms"]-run[0]["ms"]>=warmup]
            while len(tail)>=2:
                j=next((j for j,r in enumerate(tail) if r["ms"]-tail[0]["ms"]>=minimum),len(tail)-1)
                if kind=="exploratory":
                    j=len(tail)-1
                block=tail[:j+1]
                w=measure(block)
                fail=[]
                if w["duration_ms"]<minimum:
                    fail.append("short")
                if w["yaw_excursion_deg"]>1:
                    fail.append("camera_turn")
                if kind=="stable" and w["height_excursion"]>.25:
                    fail.append("height_change")
                if w["net_xy"]<=1 or w["actual_deg"] is None:
                    fail.append("negligible_xy")
                if any(r.get("requestedDirection",w["direction"])!=w["direction"] for r in block):
                    fail.append("input_disagreement")
                yield dict(w,kind=kind,excluded=fail),block
                tail=tail[j:]


def groups(records):
    by=defaultdict(list)
    for w in records:
        if not w["excluded"]:
            by[w["weapon"],w["kind"],w["direction"],w["owner"]].append(w)
    return by


def prepare(rows):
    rows=checked(rows)
    return rows,dict(session=rows[0]["session"],release=rows[0].get("releaseTag"),rows=len(rows),
        exploratory_ms=[diag.SHORT_WARMUP,diag.SHORT_WINDOW],stable_ms=[diag.WARMUP,diag.WINDOW],
        limits="Each pair is warmup and minimum window. Missing values are unknown. Visual pose, gear and collision cannot be certified from XY.")


def probe_profiles(rows):
    """Pair only co-observed yaw readings. No forward filling across ~30 Hz probe updates."""
    buckets=defaultdict(list)
    for run in runs(rows):
        for r in run:
            d=diag.direction(r)
            if d not in diag.TARGET:
                continue
            phase="entry" if r["ms"]-run[0]["ms"]<diag.SHORT_WARMUP else "sustained"
            state="native" if diag.actor(r)=="1" else ("pose48" if r.get("poseGraphState")=="48" else "virtual")
            buckets[r["weaponForm"],phase,d,state].append(r)
    out=[]
    for (weapon,phase,d,state),block in buckets.items():
        parts={}
        for part,parent in PARENT.items():
            measurements=[r for r in block if numeric(r,part) is not None]
            p=dict(parent_reference=parent,samples=len(measurements),observed=bool(measurements))
            for name,key in (("actor","actorYaw"),("parent",parent),("camera","yaw")):
                angles=[(numeric(r,part)-numeric(r,key),1) for r in measurements if numeric(r,key) is not None]
                p[name+"_samples"]=len(angles)
                p[name+"_relative_deg"]=circular(angles)
            parts[part]=p
        out.append(dict(weapon=weapon,phase=phase,direction=d,condition=state,rows=len(block),parts=parts,
                        status=base.histogram(block,"upperProbeStatus"),
                        age_ms=stats(base.number(r,"upperProbeAgeMs") for r in block)))
    refs={(p["weapon"],p["phase"]):p for p in out if p["condition"]=="native" and p["direction"]=="F"
          and p["weapon"] not in base.MISSING|{"00000000"}}
    for p in out:
        baseline=refs.get((p["weapon"],p["phase"]))
        for part,m in p["parts"].items():
            for axis in ("actor","parent"):
                key=axis+"_relative_deg"
                ref=baseline["parts"][part] if baseline else {}
                a,b=m[key],ref.get(key)
                m[axis+"_delta_from_native_F_deg"]=wrap(a-b) if None not in (a,b) else None
                m[axis+"_native_F_samples"]=ref.get(axis+"_samples",0)
    return dict(status=base.histogram(rows,"upperProbeStatus"),profiles=out,
                available={k:any(numeric(r,k) is not None for r in rows) for k in PARENT},
                limits="Signed circular means in degrees. Samples are recorded observations. Parent references are measured links, not local transforms. Upper body is the clavicle line. F comparison matches weapon and phase.")


def analyze(rows):
    rows,report=prepare(rows)
    records=[w for w,_ in windows(rows)]
    output=[]
    for (weapon,kind,d,owner),ws in groups(records).items():
        errors=stats(w["mean_abs_error_deg"] for w in ws)
        output.append(dict(weapon=weapon,kind=kind,direction=d,owner=owner,windows=len(ws),
            actual_deg=wrap(TARGET[d]+median(w["signed_error_deg"] for w in ws)),
            speed=median(w["speed"] for w in ws),target_deg=TARGET[d],angular_error_deg=errors,
            within_5deg=(errors["max"]<=5+1.e-8 if kind=="stable" else None),
            forward_lock_candidates=sum(abs(w["actual_deg"])<=5 for w in ws) if d in diag.DIAG else None,
            facing_minus_camera_deg={k:known_med(w["facing_minus_camera_deg"][k] for w in ws) for k in (*YAWS,"filter")},
            xy_minus_facing_deg={k:known_med(w["xy_minus_facing_deg"][k] for w in ws) for k in (*YAWS,"filter")}))
    return dict(report,profiles=output,upper_probe=probe_profiles(rows),windows=records,
                excluded=dict(Counter(k for w in records for k in w["excluded"])))


def report(result):
    for p in result["profiles"]:
        v=p["facing_minus_camera_deg"]
        print(f'{p["weapon"]} {p["kind"]} {p["direction"]} {p["owner"]} n={p["windows"]} '
              f'XY {p["actual_deg"]:.2f} deg, step MAE {p["angular_error_deg"]["mean"]:.2f}, '
              f'within 5 deg {p["within_5deg"]}, actor/camera {v["actorYaw"]}, filter/camera {v["filter"]}')
        print("  Body and weapon relative to camera (deg)",{k:v[k] for k in YAWS[1:]})
    probe=result["upper_probe"]
    print("Yaw observed",probe["available"],"probe status",probe["status"])
    for p in probe["profiles"]:
        values={k:[v["samples"],v["actor_relative_deg"],v["parent_relative_deg"],v["actor_delta_from_native_F_deg"]]
                for k,v in p["parts"].items() if v["observed"]}
        if values:
            print(p["weapon"],p["phase"],p["direction"],p["condition"],"[n, actor, parent, delta vs F]",values)


def cli(analyzer,printer,name):
    parser=argparse.ArgumentParser(description=name)
    parser.add_argument("source",nargs="?",type=Path,default=base.location())
    parser.add_argument("--json",action="store_true")
    parser.add_argument("--out",type=Path,help="Directory for per-session JSON and window CSV")
    args=parser.parse_args()
    try:
        result=analyzer(base.load(args.source))
        data=json.dumps(result,allow_nan=False,indent=2)
        if args.out:
            args.out.mkdir(parents=True,exist_ok=True)
            (args.out/f"{name}.json").write_text(data,encoding="utf-8")
            if result["windows"]:
                with (args.out/f"{name}.csv").open("w",newline="",encoding="utf-8-sig") as f:
                    writer=csv.DictWriter(f,fieldnames=list(result["windows"][0]))
                    writer.writeheader()
                    for row in result["windows"]:
                        writer.writerow({k:json.dumps(v) if isinstance(v,(list,dict)) else v for k,v in row.items()})
        if args.json:
            print(data)
        else:
            print(result["session"],result["release"],result["rows"],"frames")
            printer(result)
            print("Eligible stable windows",sum(w["kind"]=="stable" and not w["excluded"] for w in result["windows"]))
            print(result["limits"])
        return 0
    except (OSError,ValueError,KeyError,csv.Error) as exc:
        print(name,exc,file=sys.stderr)
        return 2


if __name__=="__main__":
    sys.exit(cli(analyze,report,"directional_alignment"))
