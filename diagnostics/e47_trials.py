"""WOF E4.7 movement trials. Keep revisions, tactical activations and comparison runs distinct."""
import argparse
from collections import Counter, defaultdict
import csv
import io
from itertools import groupby
import json
import math
from pathlib import Path

if __package__:
    from . import speed_ownership as so
else:
    import speed_ownership as so

bench, anim = so.bench, so.animation_reentry
num, stats, ratio = bench.num, bench.stats, bench.ratio
EPS = bench.EPS
base = bench.base
PRESETS = ("Vanilla", "LightCOD", "FullCOD", "Custom")


def load(source):
    # activePreset/animationMode can change within the same E4.7 session.
    # Parse once, then run the original identity checks on each revision.
    path = base.locate(source)
    expected = base.LAUNCH.fullmatch(path.name)
    blob = path.read_bytes()
    end = blob.rfind(b"\n")+1
    if not end:
        raise ValueError("No complete CSV header")
    reader = csv.DictReader(io.StringIO(blob[:end].decode("utf-8-sig"), newline=""), strict=True)
    fields = reader.fieldnames or []
    if base.REQUIRED-set(fields) or len(set(fields)) != len(fields):
        raise ValueError("Missing or duplicate columns")
    rows = []
    for r in reader:
        if None in r or None in r.values() or not all(r[k] for k in base.IDENTITY):
            raise ValueError(f"Incomplete row {reader.line_num}")
        if expected and r["session"] != f"{expected[1]}-{expected[2]}":
            raise ValueError("Session differs from CSV filename")
        r["frame"], r["ms"] = int(r["frame"]), float(r["ms"])
        rows.append(r)
    return rows, len(blob)-end


def preset(r):
    return r.get("movementPreset", "Legacy")


def state(r):
    if r["_state"] == "Sprint" and r.get("tacticalSprintActive") == "1":
        return "TacticalSprint"
    return r["_state"]


def scaled_clock(block, metric):
    """Validate both sides of each measured interval, then each 250 ms clock window."""
    scales = [num(r,"engineTimeScale") for r in block]
    if not any(x is not None for x in scales):
        return "unscaledLegacy", []
    if None in scales:
        return None, ["missing_scale"]
    expected = .85 if abs(scales[0]-.85) < 1.e-5 else 1.
    if any(abs(s-expected) > 1.e-5 for s in scales):
        return None, ["scale_changed_or_unsupported"]
    if expected == 1.:
        return expected, []   # Original 1x checks are retained.
    for a,b in zip(block,block[1:]):
        observed = num(b,"timeRatio")
        if observed is None or abs(observed - b["_sim"]/(b["ms"]-a["ms"])) > .0001:
            return expected, ["clock_readback"]
        direct = num(b,"simulationDeltaTime")
        raw = num(b,"unscaledDeltaMs")
        if ((direct is not None and abs(1000*direct-b["_sim"]) > .01) or
                (raw is not None and abs(expected*raw-b["_sim"]) > .01)):
            return expected, ["engine_clock_readback"]
    chunks = metric["clock_chunks"]
    tolerance = expected*bench.CLOCK_TOLERANCE+EPS
    if (not chunks or abs(metric["sim_wall_ratio"]-expected)>tolerance or
            any(abs(chunks[k]-expected)>tolerance for k in ("min","max")) or
            chunks["max"]-chunks["min"]>tolerance):
        return expected, ["scaled_clock"]
    return expected, []


def strict_window(block):
    # Keep all original command, context, coordinate and stance guards. Only
    # replace the fixed E4.6 speed table and the verified clock reference.
    w = bench.metric(block, "strict")
    r = block[0]
    mode = state(r)
    goal = w["configured"]
    scale, faults = scaled_clock(block,w)
    exclusions = set(w["excluded"])
    issues = set(w["observations"]) - {"speed","unstable_xy"}
    if scale == .85 and not faults:
        exclusions -= {"clock_ratio","clock_rate"}
    exclusions.update(faults)
    if preset(r) not in PRESETS and not str(r.get("releaseTag","")).startswith("E4.6"):
        exclusions.add("missing_preset")
    if preset(r) != "Legacy" and (r.get("settingsRevision") in base.MISSING or
                                  any(x.get("tacticalSprintActive") not in ("0","1") for x in block)):
        exclusions.add("unknown_settings")
    if any(x.get("collisionSuspected")=="1" for x in block):
        exclusions.add("suspected_collision")
    if any(x.get(k)=="1" for x in block for k in ("paused","menu","loading","slowMotion")):
        exclusions.add("interrupted")
    if any(x.get("tacticalSprintActive")=="1" and x["_state"]!="Sprint" for x in block):
        exclusions.add("invalid_tactical_state")
    if goal and goal>0 and all(num(x,"configuredTargetSpeed")==goal for x in block):
        exclusions.discard("custom_or_unknown_target")
        goal*=w["benchmark_factor"]
        w["benchmark_goal"]=goal
        if abs(w["speed_sim"]/goal - 1)>.05+EPS:
            issues.add("speed")
        c=w["speed_chunks"]
        if c and (c["min"]<.75*goal or c["max"]>1.25*goal):
            issues.add("unstable_xy")
    else:
        exclusions.add("missing_target")
    z = [float(x["z"]) for x in block]
    path3 = sum(math.hypot(math.dist(bench.diag.own.point(a),bench.diag.own.point(b)),t-s)
                for a,b,s,t in zip(block,block[1:],z,z[1:]))
    w.update(state=mode, preset=preset(r), revision=r.get("settingsRevision"), engine_scale=scale,
             target_pct=ratio(100*w["speed_sim"],goal), wall_target_pct=ratio(100*w["speed_wall"],goal),
             speed_3d_sim=1000*path3/w["sim_ms"], speed_3d_wall=1000*path3/w["wall_ms"],
             observations=sorted(issues), issues=sorted(issues) if not exclusions else [],
             excluded=sorted(exclusions))
    return w


def windows(rows):
    for _,part in groupby(rows,key=state):
        for block in bench.runs(part):
            # 500 ms warmup, then non-overlapping 2 s intervals on BOTH clocks.
            # A pause or owner change does not increase the input bout counter.
            start=0
            warmup=True
            sim=0.
            for i,r in enumerate(block[1:],1):
                sim+=r["_sim"]
                if min(sim,r["ms"]-block[start]["ms"]) < (500 if warmup else 2000)-EPS:
                    continue
                if not warmup:
                    yield strict_window(block[start:i+1])
                warmup=False
                start=i
                sim=0.


def strict_groups(records):
    groups=defaultdict(list)
    key=("preset","revision","weapon","weapon_type","gun_state","state","configured","engine_scale")
    for w in records:
        groups[tuple(w[k] for k in key)].append(w)
    return [dict(zip(key,identity),**bench.strict(items)) for identity,items in groups.items()]


def held(rows):
    # Same 250 ms simulation warmup as E4.6a. Ownership changes and refused
    # writes must remain in this analysis. Never cross tactical or revision edges.
    groups=defaultdict(list)
    lookup={r["frame"]:r for r in rows}
    for _,part in groupby(rows,key=lambda r:r.get("tacticalSprintActive")):
        for r,s in so.samples(list(part)):
            b=lookup[r["frame"]+1]
            z0,z1=num(r,"z"),num(b,"z")
            key=(r["weaponForm"],r.get("gunState"),r.get("godMode"),num(r,"gameplayModifier"),
                 state(r),r["_d"],num(r,"configuredTargetSpeed"),num(r,"directionalMultiplier"))
            if None not in (z0,z1):
                dz=z1-z0
                s["dz"]=dz
                s["path3"]=math.hypot(s["xy"],dz)
                s["slope"]=math.degrees(math.atan2(dz,s["xy"])) if s["xy"]>.001 else None
                for k,ref in (("simulationSpeed3D",s["path3"]/s["dt"]),
                              ("wallSpeed3D",s["path3"]/s["real"]),("deltaZ",dz),
                              ("slopeAngleDeg",s["slope"])):
                    obs=num(b,k)
                    if obs is not None and ref is not None:
                        s[k]=abs(ref-obs)
            groups[key].append((r,s))
    result=[]
    for key,steps in groups.items():
        def total(k):
            return sum(v[k] for _,v in steps) if all(k in v for _,v in steps) else None

        def command(k):
            values=[(num(r,k),v["dt"]) for r,v in steps]
            return sum(x*t for x,t in values)/sim if all(x is not None for x,_ in values) else None

        r=steps[0][0]
        sim,wall,xy,path3=map(total,("dt","real","xy","path3"))
        target=key[-2]
        if target:
            target*=bench.direction_factor(r,key[-1])
        out=dict(zip("weapon gun godMode modifier state direction target multiplier".split(),key))
        out.update(preset=preset(r), revision=r.get("settingsRevision"), n=len(steps),
            game_s=sim,real_s=wall,xy_game=xy/sim,xy_wall=xy/wall,
            directional_target=target,target_pct=ratio(100*xy/sim,target),effective=command("effectiveTargetSpeed"),
            output=command("filterOutputSpeed"),xyz_game=ratio(path3,sim),xyz_wall=ratio(path3,wall),
            net_dz=total("dz"),slope_deg=stats(v.get("slope") for _,v in steps),
            error_deg=stats(v["error"] for _,v in steps),writes=total("wrote"),blocked=total("blocked"),
            rejected=dict(Counter(x.get("speedRejectReason") for x,v in steps if not v["wrote"])),
            readback_abs_error={k:stats(v.get(k) for _,v in steps)
                                for k in ("simulationSpeed3D","wallSpeed3D","slopeAngleDeg","deltaZ")})
        result.append(out)
    return result


def handoff(rows):
    observed=list(anim.gaps(rows))
    for a,b in zip(rows,rows[1:]):
        if not (anim.held(a) and anim.held(b) and anim.linked(a,b)):
            continue
        src,dst=anim.observed(a),anim.observed(b)
        if {src,dst}=={"Native","Omni"}:
            # No sampled off frame. Sub-frame timing is unknown.
            observed.append(dict(first=b["frame"],next_frame=b["frame"],source=src,
                                 returned=dst,gap_ms=0.,direct=True))
    groups={}
    for src,dst in (("Native","Omni"),("Omni","Native"),("Omni","Omni"),("Native","Native")):
        spans=[x for x in observed if x["source"]==src and x["returned"]==dst]
        timed=stats(g["gap_ms"] for g in spans)
        groups[src+"To"+dst]=dict(ms=timed,direct=sum(bool(g.get("direct")) for g in spans),
            mean_50ms="NOT TESTED" if not timed or src==dst else "PASS" if timed["mean"]<=50 else "FAIL",
            first_frames=[g["first"] for g in spans])
    return dict(groups=groups,observed=sorted(observed,key=lambda g:g["first"]),
                measured_handoff_ms=stats(num(r,"handoffDurationMs") for r in rows),
                handoff_reasons=base.histogram(rows,"handoffReason",("none",)),
                weapon_busy=base.histogram(rows,"weaponBusyReason",("none",)),
                early_accepted=[r["frame"] for r in rows if r.get("poseStartAccepted")=="1"
                                and r.get("stopWatchdogActive")=="1" and r.get("handoffAuthorized")=="1"],
                watched_private=[r["frame"] for r in rows if r.get("stopWatchdogActive")=="1"
                                 and r.get("poseGraphState")=="48"],
                conflicts=[r["frame"] for r in rows if r.get("ownershipResult")=="ownershipConflict"],
                overlap=[r["frame"] for r in rows if r.get("poseGraphState")=="48" and
                         (r.get("actorSprint")=="1" or r.get("graphSprint")=="1")])


def revision(raw):
    rows=bench.prepare(raw)
    first=rows[0]
    complete=bench.SCHEMA<=first.keys()
    records=list(windows(rows)) if complete else []
    groups=strict_groups(records)
    measurements=held(rows)
    transitions=handoff(rows)
    active=[r for r in rows if r.get("tacticalSprintActive")=="1"]
    tactical=dict(active_samples=len(active),remaining=stats(num(r,"tacticalSprintRemaining") for r in active),
                  cooldown=stats(num(r,"tacticalSprintCooldown") for r in rows),
                  multiplier=stats(num(r,"tacticalSprintAPMultiplier") for r in active),
                  free_updates=sum(base.free_cost(r) for r in active),
                  ap_owner=base.histogram(active,"apOwner"))
    safety=bench.safety(rows)
    ads=[r for r in rows if r["_state"]=="ADS" or r.get("isAiming")=="1"]
    dual=[r["frame"] for r in rows if r.get("sprintSpeedApplied")=="1" and r.get("adsSpeedApplied")=="1"]
    safety["ads_writes"]=sum(r.get("adsSpeedApplied")=="1" for r in ads) if "adsSpeedApplied" in first else None
    safety["sprint_write_in_ads"]=[r["frame"] for r in ads if r.get("sprintSpeedApplied")=="1"]
    safety["dual_receipts"]=dual
    safety["invalid_tactical"]=[r["frame"] for r in active if r["_state"]!="Sprint" or
        not bench.diag.held(r) or bench.external(r) or r.get("camera")!="3P" or
        any(r.get(k)=="1" for k in ("isAiming","isFiring","isReloading","exhausted"))]
    if transitions["overlap"] or dual or safety["sprint_write_in_ads"] or safety["invalid_tactical"]:
        safety["status"]="REVIEW"
    summary=dict(preset=preset(first),revision=first.get("settingsRevision"),frames=[first["frame"],rows[-1]["frame"]],
        not_tested_states=[mode for mode in (*bench.TARGETS,"TacticalSprint")
                           if not any(g["state"]==mode and g["status"]!="NOT TESTED" for g in groups)],
        strict=[{k:q[k] for k in ("state","weapon","gun_state","configured","engine_scale","status")}
                for q in groups],held=[{k:p[k] for k in ("weapon","gun","state","direction","n","target",
                    "xy_game","xyz_game","xy_wall","xyz_wall","output","target_pct")} for p in measurements],
        handoffs=transitions["groups"],tactical_active=len(active),safety=safety["status"])
    return dict(summary=summary,held_input=measurements,windows=records,strict=groups,
        missing_schema=sorted(bench.SCHEMA-first.keys()),handoff=transitions,safety=safety,tactical=tactical,
        exclusions=dict(Counter(fault for w in records for fault in w["excluded"])),
        ownership={state_key:so.ownership([r for r in rows if state(r)==state_key])
                   for state_key in ("Sprint","TacticalSprint","ADS")})


def analyze(rows):
    if not rows:
        raise ValueError("No samples")
    first=rows[0]
    last=None
    for r in rows:
        if any(r.get(k)!=first.get(k) for k in ("session","pluginVersion","releaseTag")):
            raise ValueError("Mixed sessions or releases")
        if (not math.isfinite(r["ms"]) or r["ms"]<0 or r["frame"]<1 or
                last and (r["frame"]<=last["frame"] or r["ms"]<=last["ms"])):
            raise ValueError("Invalid sample order")
        last=r
    revisions=[]
    for _,part in groupby(rows,key=lambda r:r.get("settingsRevision")):
        group=list(part)
        if len({preset(r) for r in group})>1:
            raise ValueError("Preset changed without a settings revision")
        revisions.append(revision(group))
    return dict(session=first["session"], release=first.get("releaseTag"), rows=len(rows),
        revisions=revisions, summary=[item["summary"] for item in revisions],
        limits="Held rates use XY and XYZ path per game/wall second after 250 ms game warmup, including refusals. "
               "Strict speed only: 500 ms warmup and 2 s windows on both clocks, three independent inputs "
               "per axis within one revision and weapon. Dynamic configured and effective targets, XY +/-5%, "
               "250 ms clock chunks, 1x or verified stable 0.85x. Graph gaps use wall ms within held input. "
               "Direct switches have no observed off frame. Partial gaps and uncertain graph samples are excluded. "
               "Visual pose, physical collision and full Level 6 approval require separate verification.")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source",type=Path,nargs="?",default=base.location())
    parser.add_argument("--compare",type=Path)
    parser.add_argument("--out",type=Path)
    parser.add_argument("--json",action="store_true")
    args=parser.parse_args()

    def report(path):
        rows,tail=load(path)
        return dict(analyze(rows),ignored_tail_bytes=tail)

    try:
        result=report(args.source)
        if args.compare:
            result=dict(baseline=report(args.compare),current=result)
        text=json.dumps(result,allow_nan=False,indent=2)
        if args.out:
            args.out.mkdir(parents=True,exist_ok=True)
            (args.out/"e47_trials.json").write_text(text,encoding="utf-8")
    except (csv.Error,ValueError,KeyError,OSError) as exc:
        parser.error(str(exc))
    if args.json:
        print(text)
        return
    for label,item in (result.items() if args.compare else [("current",result)]):
        print(label,item["session"],item["release"],item["rows"],"samples")
        print(json.dumps(item["summary"],indent=2))
        print(item["limits"])


if __name__=="__main__":
    main()
