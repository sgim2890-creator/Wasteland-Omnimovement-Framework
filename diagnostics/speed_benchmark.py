"""Audit one WOF transition stream. Rates use measured XY and two independent clocks."""
import argparse
from collections import Counter, defaultdict
import csv
import json
import math
from pathlib import Path
import re
from statistics import median, fmean, pstdev

if __package__:
    from . import omni_pose as op, pose_jitter
else:
    import omni_pose as op, pose_jitter

base, da, diag = op.base, op.da, op.diag
num = da.numeric
TARGETS = dict(Walk=120., Crouch=160., ADS=205., Run=350., Sprint=525.)
PAIRS = (("L","R",3),("FL","FR",3),("BL","BR",3),("F","B",5))
EPS = 1.e-6
# A scaled game clock is useful for diagnosis but does not demonstrate
# normal-time movement. These tolerances affect reporting only.
CLOCK_TOLERANCE = .05
METRICS = ("speed_sim","speed_wall","step_error_deg","target_pct","effective_pct",
           "gain_input","gain_output","input","output","configured","effective","multiplier",
           "sim_wall_ratio","fps","ap_per_1000","wof_per_1000","distance_per_net_ap",
           "distance_per_wof_ap","path_xy","ap_net_loss","wof_debit","wall_ms","sim_ms",
           "engine_speed","speed_command","playback","forward_sim","right_sim","wall_target_pct","net_error_deg")
SCHEMA = {"movementState","movementDirection","simDeltaMs","unifiedActive","unifiedApplied",
          "effectiveTargetSpeed","configuredTargetSpeed","gameplayModifier","speedRejectReason",
          "filterInputSpeed","filterOutputSpeed","normalizedInputMagnitude","speedCommand",
          "gameplayReason","encumbered","injuredLegs","simulationSpeed","wallSpeed",
          "originalEngineSpeed","directionalMultiplier","correctionMultiplier","unifiedNative","unifiedTail"}


def stats(values):
    x = sorted(v for v in values if v is not None and math.isfinite(v))
    if not x:
        return None
    return dict(n=len(x),mean=fmean(x),median=median(x),p95=x[math.ceil(.95*len(x))-1],
                p99=x[math.ceil(.99*len(x))-1],min=x[0],max=x[-1],sd=pstdev(x))


def ratio(a,b):
    return a/b if a is not None and b is not None and b>0 else None


def prepare(rows):
    rows, bout, last = da.checked(rows), 0, None
    for r in rows:
        d = diag.direction(r)
        state = r.get("movementState")
        if not state:  # Historical captures are exploratory only.
            state = ("Idle" if d=="None" else "ADS" if r.get("isAiming")=="1" else
                     "Sprint" if r.get("sprintIntent")=="1" else
                     "Run" if r.get("run")=="1" else "Unknown")
        dt = num(r,"simDeltaMs") if "simDeltaMs" in r else (num(r,"apGameDt") or 0)*1000
        # A recording interruption or ownership handoff alone never proves a new trial.
        intent = (d,diag.held(r),r.get("run"),r.get("secondaryHeld"))
        if intent!=last:
            bout += 1
        last = intent
        r.update(_d=d,_state=state,_bout=bout,_sim=dt if dt and 0<dt<=120 else None)
    return rows


def external(r):
    return (r["external"]=="1" or r.get("externalMovementActive")=="1" or
            r.get("externalAnimationState")=="1" or r["reason"]=="external" or
            r.get("externalMovementOwner") in ("slideCandidate","traversalCandidate"))


def valid(r):
    accepted = r["reason"]=="none" or (r.get("unifiedActive")=="1" and
        ((r["_state"],r["reason"]) in (("ADS","combat"),("Crouch","stance")) or
         r["_state"] in ("ADS","Crouch") and r.get("guard")=="zoomAnimationADS"))
    return (r["camera"]=="3P" and r["ground"]=="1" and not external(r)
            and accepted and r["yaw"] is not None and num(r,"z") is not None
            and diag.own.point(r) is not None and r.get("isReloading")!="1"
            and r.get("isFiring")!="1")


def linked(a,b):
    return op.linked(a,b) and all(a.get(k)==b.get(k) for k in ("godMode","cameraId"))


def runs(rows):
    block, key = [],None
    for r in rows:
        k = (r["_bout"],r["_state"],r.get("movementOwner"),r.get("gunState"),r.get("activePose"),
             r.get("unifiedActive"),r.get("configuredTargetSpeed"),r.get("gameplayModifier"))
        good = valid(r) and r["_state"] in TARGETS and r["_d"] in base.AXES
        if block and (not good or k!=key or not linked(block[-1],r) or not r["_sim"]):
            yield block
            block=[]
        if good:
            block.append(r)
            key=k
    if block:
        yield block


def path(block):
    return sum(math.dist(diag.own.point(a),diag.own.point(b)) for a,b in zip(block,block[1:]))


def quality(block):
    """Compare n-1 -> n XY with the recorder. Never use its speed to replace player coordinates."""
    chunks, faults = [],set()
    start=block[0]
    elapsed=length=0.
    for a,b in zip(block,block[1:]):
        wall=b["ms"]-a["ms"]
        sim=b["_sim"]
        p,q=diag.own.point(a),diag.own.point(b)
        step=math.dist(p,q)
        if max(sim,wall)>100+EPS or step>min(wall,sim)*2+2+EPS:
            faults.add("discontinuity")
        # Allow text rounding of large world coordinates, in distance units.
        tolerance=max(.02,max(map(abs,p+q))*2.e-7)
        for key,dt in (("simulationSpeed",sim),("wallSpeed",wall)):
            v=num(b,key)
            if v is None or v<0 or abs(step-v*dt/1000)>tolerance:
                faults.add("coordinate_readback")
        elapsed+=sim
        length+=step
        dt=b["ms"]-start["ms"]
        if dt>=250 or b is block[-1] and dt>=150:
            chunks.append((elapsed/dt,1000*length/elapsed))
            start=b
            elapsed=length=0.
    scales=stats(x for x,_ in chunks)
    if not scales or max(abs(scales[k]-1) for k in ("min","max"))>CLOCK_TOLERANCE+EPS:
        faults.add("clock_rate")
    elif scales["max"]-scales["min"]>CLOCK_TOLERANCE+EPS:
        faults.add("clock_change")
    return sorted(faults),scales,stats(v for _,v in chunks)


def command_checks(r):
    if (r.get("gameplayReason")!="ok" or r.get("injuredLegs")!="0" or r.get("encumbered")!="0"):
        return "gameplay_restriction"
    if r.get("callback")!="1" or r.get("speedRejectReason")!="none":
        return "controller_rejected"
    values=[num(r,k) for k in ("configuredTargetSpeed","effectiveTargetSpeed","gameplayModifier",
             "directionalMultiplier","normalizedInputMagnitude","correctionMultiplier","speedCommand",
             "filterInputSpeed","filterOutputSpeed","originalEngineSpeed")]
    if any(x is None or x<=0 for x in values):
        return "missing_command"
    configured,effective,modifier,scale,magnitude,corr,command,before,after,engine=values
    if not .999<=magnitude<=1.001:
        return "partial_input"
    if abs(effective-configured*modifier*scale*magnitude)>.01 or abs(command-effective*corr)>.01:
        return "target_mismatch"
    if abs(after-command*min(1.,before/engine))>.01 or (r.get("unifiedApplied")=="0" and abs(after-before)>.01):
        return "filter_mismatch"
    return None


def direction_factor(row, scale):
    # E6.3 Run/Sprint targets are intentionally different on the rear arc.
    # Earlier sessions retain their original equal-speed benchmark.
    if (row.get("releaseTag") in ("E6.3","E6.4","E6.4a","E6.5","E6.6","E6.6a","E6.7","E6.7a","E6.7b","E6.8","E7.0","E7.1","E7.2","E7.3","E7.4","E7.5","E8.0") and row.get("movementState") in ("Run","Sprint") and
            scale is not None and .5-EPS <= scale <= 1.2+EPS):
        return scale
    return 1.


def metric(block,kind):
    first,last = block[0],block[-1]
    w = da.measure(block)
    wall=w["duration_ms"]
    sim=sum(r["_sim"] for r in block[1:])
    velocity=1000*w["path_xy"]/sim
    state=first["_state"]
    def command(k,old=None):
        return da.known_med(num(r,k,old) for r in block[:-1])
    before,after=command("filterInputSpeed","originalSpeed"),command("filterOutputSpeed")
    configured,effective=command("configuredTargetSpeed"),command("effectiveTargetSpeed")
    modifier=command("gameplayModifier")
    ap0,ap1=num(first,"ap"),num(last,"ap")
    debit=[num(r,"wofAPDrained") for r in block[1:]]
    spent=sum(debit) if None not in debit else None
    net=ap0-ap1 if None not in (ap0,ap1) else None
    excluded=[]
    clock_chunks=speed_chunks=None
    def reject(test,why):
        if test:
            excluded.append(why)
    if kind=="strict":
        errors,clock_chunks,speed_chunks=quality(block)
        excluded.extend(errors)
        excluded.extend(sorted({v for r in block[:-1] if (v:=command_checks(r))}))
        reject(abs(sim/wall-1)>CLOCK_TOLERANCE+EPS,"clock_ratio")
        reject(min(sim,wall)<2000-EPS,"under_2s")
        reject(first.get("godMode")!="0","god_mode_or_unknown")
        reject(first.get("unifiedActive")!="1","unified_inactive")
        reject(modifier is None or abs(modifier-1)>EPS,"gameplay_modified_or_unknown")
        reject(configured is None or abs(configured-TARGETS[state])>EPS,"custom_or_unknown_target")
        reject(effective is None or effective<=0,"unknown_effective_target")
        reject(first["weaponForm"] in base.MISSING|{"00000000"},"unknown_weapon")
        reject(any(r["external"]!="0" or r.get("externalAnimationState")!="0" or
                   r.get("externalMovementOwner","none")!="none" for r in block),"unknown_control")
        reject(any(r.get("collisionStatus") in ("collision","1","detected") or
                   r.get("slopeStatus") in ("slope","steep","detected","1") for r in block),"terrain")
        reject(max(float(r["z"]) for r in block)-min(float(r["z"]) for r in block)>.25,"height_change")
        reject(w["yaw_excursion_deg"]>3,"camera_turn")
        reject(any(r.get("requestedDirection",r["_d"])!=r["_d"] or r.get("movementDirection")!=r["_d"]
                   for r in block),"input_mismatch")
        reject(any(r.get("inertiaState") in ("Turn","Entry","Release") for r in block),"transition")
        reject(any(r.get("unifiedApplied") not in ("1","0") for r in block),"unknown_application")
        reject(any(r.get("unifiedTail")=="1" for r in block),"release_tail")
        if state=="Sprint":
            reject(not all(diag.held(r) and r.get("sprintIntent")=="1" for r in block),"intent_lost")
        reject(any(diag.actor(r) not in ("0","1") or diag.actor(r)!=r.get("unifiedNative") or
                   diag.actor(r)=="1" and (state!="Sprint" or r["_d"]!="F" or r.get("sprintOwner")!="WOF" or
                       diag.graph(r)!="1" or r.get("stopPending")=="1" or r.get("poseGraphState")=="48")
                   for r in block),"unowned_native_sprint")
    else:
        reject(wall<100,"short")
    reject(w["net_xy"]<=1 or w["actual_deg"] is None,"little_travel")
    error=w["mean_abs_error_deg"]
    factor=direction_factor(first,command("directionalMultiplier"))
    goal=TARGETS[state]*factor
    pct=100*velocity/goal
    issues=[]
    if abs(pct-100)>5+EPS:
        issues.append("speed")
    if effective and abs(velocity/effective-1)>.05+EPS:
        issues.append("effective_speed")
    if error is not None and error>5+EPS:
        issues.append("heading")
    if w["signed_error_deg"] is not None and abs(w["signed_error_deg"])>5+EPS:
        issues.append("net_heading")
    if speed_chunks and (speed_chunks["min"]<.75*goal or speed_chunks["max"]>1.25*goal):
        issues.append("unstable_xy")
    return dict(kind=kind,first=first["frame"],last=last["frame"],bout=first["_bout"],
        direction=first["_d"],state=state,weapon=first["weaponForm"],weapon_type=first.get("weapon"),
        gun_state=first.get("gunState"),owner=first.get("movementOwner"),pose=first.get("activePose"),
        god_mode=first.get("godMode","Unknown"),modifier=modifier,samples=len(block)-1,
        wall_ms=wall,sim_ms=sim,sim_wall_ratio=sim/wall,speed_wall=w["speed"],speed_sim=velocity,
        path_xy=w["path_xy"],distance_xy=w["net_xy"],actual_deg=w["actual_deg"],target_deg=w["target_deg"],
        net_error_deg=w["signed_error_deg"],wall_target_pct=100*w["speed"]/goal,
        benchmark_factor=factor,benchmark_goal=goal,
        step_error_deg=error,height_excursion=w["height_excursion"],camera_excursion=w["yaw_excursion_deg"],
        configured=configured,effective=effective,target_pct=pct,effective_pct=ratio(100*velocity,effective),
        input=before,output=after,gain_input=ratio(velocity,before),gain_output=ratio(velocity,after),
        engine_speed=command("originalEngineSpeed","controllerSpeed"),speed_command=command("speedCommand"),
        playback=command("runPlaybackGraph"),forward_sim=w["forward"]*wall/sim,right_sim=w["right"]*wall/sim,
        clock_chunks=clock_chunks,speed_chunks=speed_chunks,
        multiplier=command("correctionMultiplier"),fps=1000*(len(block)-1)/wall,
        ap_net_loss=net,wof_debit=spent,ap_per_1000=ratio(net,w["path_xy"]/1000),
        distance_per_net_ap=ratio(w["path_xy"],net),distance_per_wof_ap=ratio(w["path_xy"],spent),
        wof_per_1000=ratio(spent,w["path_xy"]/1000),ap_owner=base.histogram(block[1:],"apOwner"),
        applied=base.count(block[:-1],"unifiedApplied"),excluded=excluded,
        suspected_collision_frames=base.count(block[1:],"collisionSuspected"),
        observations=issues,issues=issues if not excluded and kind=="strict" else [])


def windows(rows,modern):
    for block in runs(rows):
        elapsed=0.
        cut=None
        for i,r in enumerate(block):
            if i:
                elapsed+=r["_sim"]
            if min(elapsed,r["ms"]-block[0]["ms"])>=500-EPS:
                cut=i
                break
        tail=[r for r in block if r["ms"]-block[0]["ms"]>=250]
        if len(tail)>1:
            yield metric(tail,"exploratory")
        if not modern or cut is None:
            continue
        # Non-overlapping 2 s observations share one bout ID. A ten-second
        # hold can never satisfy the three independent repetitions by itself.
        elapsed=0.
        for i in range(cut+1,len(block)):
            elapsed+=block[i]["_sim"]
            if min(elapsed,block[i]["ms"]-block[cut]["ms"])>=2000-EPS:
                yield metric(block[cut:i+1],"strict")
                elapsed=0.
                cut=i


def profile(items):
    return {k:stats(w[k] for w in items) for k in METRICS}


def strict(items):
    axes={}
    for d in base.AXES:
        group=[w for w in items if w["direction"]==d and not w["excluded"]]
        repeats=len({w["bout"] for w in group})
        issues=Counter(i for w in group for i in w["issues"])
        status="FAIL" if issues else "PASS" if repeats>=3 else "INSUFFICIENT DATA" if group else "NOT TESTED"
        axes[d]=dict(status=status,repeats=repeats,issues=dict(issues),windows=len(group),**profile(group))
    pairs={}
    for a,b,limit in PAIRS:
        # Compare achievement of each direction's own target. The measured
        # XY rates remain available unchanged in speed_sim for each axis.
        u,v=(axes[d]["target_pct"] for d in (a,b))
        pct=200*abs(u["mean"]-v["mean"])/(u["mean"]+v["mean"]) if u and v else None
        pairs[a+"/"+b]=dict(pct=pct,limit=limit,
            status="NOT TESTED" if pct is None else "INSUFFICIENT DATA" if min(axes[d]["repeats"] for d in (a,b))<3
            else "PASS" if pct<=limit+EPS else "FAIL")
    statuses=[d["status"] for d in (*axes.values(),*pairs.values())]
    return dict(axes=axes,pairs=pairs,diagonal_overspeed_frames=[w["first"] for w in items if
                not w["excluded"] and len(w["direction"])==2 and w["target_pct"]>105+EPS],
                status="FAIL" if "FAIL" in statuses else "PASS" if set(statuses)=={"PASS"}
                else "NOT TESTED" if set(statuses)=={"NOT TESTED"} else "INSUFFICIENT DATA")


def transitions(rows):
    # Rolling path speed. Include only motion up to the current frame, never infer
    # a threshold time inside an unobserved interval.
    def speed(end,minimum=100):
        start=end
        dt=0.
        while start>0 and dt<minimum:
            a,b=rows[start-1],rows[start]
            if not linked(a,b) or not b["_sim"] or not valid(a) or not valid(b):
                return None
            dt+=b["_sim"]
            start-=1
        return 1000*path(rows[start:end+1])/dt if dt>=minimum else None
    for i in range(1,len(rows)):
        a,b=rows[i-1],rows[i]
        if not linked(a,b) or not valid(a) or not valid(b):
            continue
        prev,cur=a["_state"],b["_state"]
        if prev==cur and a["_d"]==b["_d"] or "Suspended" in (prev,cur):
            continue
        turn=prev==cur and a["_d"] in base.AXES and b["_d"] in base.AXES
        goal=0 if cur=="Idle" else num(b,"effectiveTargetSpeed")
        initial=speed(i-1)
        if initial is None:
            continue
        if turn:
            if initial<10:
                continue
            if b.get("releaseTag") not in ("E6.3","E6.4","E6.4a","E6.5","E6.6","E6.6a","E6.7","E6.7a","E6.7b","E6.8","E7.0","E7.1","E7.2","E7.3","E7.4","E7.5","E8.0") or not goal or goal<=0:
                goal=initial
        elif goal is None or abs(goal-initial)<10:
            continue
        kind="turn" if turn else "acceleration" if goal>initial else "deceleration"
        event=dict(frame=b["frame"],direction=b["_d"],previous_direction=a["_d"],weapon=b["weaponForm"],
            kind=kind,previous_state=prev,state=cur,initial=initial,goal=goal,god_mode=b.get("godMode","Unknown"),
            turn_deg=abs(da.wrap(da.TARGET[b["_d"]]-da.TARGET[a["_d"]])) if turn else None,
            ms90=None,ms95=None,wall_ms90=None,wall_ms95=None,loss_pct=None,recovery_ms=None)
        readings=[]
        sim=0.
        for j in range(i+1,len(rows)):
            r=rows[j]
            if (not linked(rows[j-1],r) or not valid(r) or r["_bout"]!=b["_bout"] or
                    r["_state"]!=cur or not r["_sim"]):
                break
            sim+=r["_sim"]
            if sim>1500:
                break
            v=speed(j)
            if v is None:
                break
            readings.append((sim,v))
            if not turn:
                for threshold in (90,95):
                    key=f"ms{threshold}"
                    if event[key] is None and (v-initial)/(goal-initial)>=threshold/100:
                        event[key],event["wall_"+key]=sim,r["ms"]-b["ms"]
        if turn and readings:
            t,low=min((p for p in readings if p[0]<=500),key=lambda p:p[1])
            event.update(loss_pct=100*(initial-low)/initial,minimum=low,
                         recovery_ms=next((ms for ms,v in readings if ms>=t and v>=.95*goal),None))
        yield dict(event,observed_ms=readings[-1][0] if readings else 0)


def safety(rows):
    flags=defaultdict(list)
    neutral=None
    residuals=[]
    for i,r in enumerate(rows):
        new=r.get("unifiedApplied")=="1"
        old=r.get("wofAccelerationApplied")=="1"
        actor=diag.actor(r)=="1"
        paid=(num(r,"wofAPDrained") or 0)>0
        idle=r.get("movementInput")=="0"
        ads=r.get("isAiming")=="1" or r["_state"]=="ADS"
        sprint=r["_state"]=="Sprint" or r.get("wofVirtualSprint")=="1"
        native_f=(actor and r["_d"]=="F" and r.get("sprintOwner")=="WOF" and
                  r.get("stopPending")!="1" and r.get("graphSprint")=="1" and r.get("poseGraphState")!="48")
        # applyUnified sets both receipt bits for one virtual write or
        # its release tail. Do not infer two operations from those flags.
        virtual_receipt=not actor and (r.get("wofVirtualSprint")=="1" or r.get("inertiaState")=="Release" or r.get("unifiedTail")=="1")
        checks=dict(conflicting_receipts=new and old and not virtual_receipt,
                    native_overlap=actor and (old or new and not native_f),
                    protected_write=(new or old) and (external(r) or r["camera"]!="3P"),
                    neutral_write=idle and (new or old),ads_sprint=ads and (sprint or actor),
                    paid_ineligible=paid and (actor or external(r) or r["camera"]!="3P" or idle or ads
                        or base.god_mode(r) or base.free_cost(r)))
        if i and linked(rows[i-1],r):
            a,b=num(rows[i-1],"writeCalls"),num(r,"writeCalls")
            if a is not None and b is not None and b-a>1:
                checks["multiple_writes_in_interval"]=True
        if idle and valid(r):
            if neutral is None or not linked(rows[i-1],r):
                neutral=i
                residuals.append(dict(first=r["frame"],last=r["frame"],duration_ms=0.,distance=0.,after_500ms=0.))
            else:
                residual=residuals[-1]
                elapsed=r["ms"]-rows[neutral]["ms"]
                residual.update(last=r["frame"],duration_ms=elapsed)
                step=math.dist(diag.own.point(rows[i-1]),diag.own.point(r))
                residual["distance"]+=step
                if rows[i-1]["ms"]-rows[neutral]["ms"]>=500:
                    if residual["after_500ms"]<=10<residual["after_500ms"]+step:
                        checks["residual_xy_after_500ms"]=True
                    residual["after_500ms"]+=step
            if (actor or sprint) and r["ms"]-rows[neutral]["ms"]>=500:
                checks["neutral_sprint_500ms"]=True
        else:
            neutral=None
        for key,on in checks.items():
            if on:
                flags[key].append(r["frame"])
    ap=base.analyze_ap(rows)
    return dict(review_frames=dict(flags),ap=ap["violation_frames"],ap_by_state=ap["by_state"],
                neutral_intervals=residuals,coverage=dict(neutral=len(residuals),
                ADS=sum(r["_state"]=="ADS" for r in rows),external=sum(map(external,rows)),
                first_person=sum(r["camera"]=="1P" for r in rows)),
                status="REVIEW" if flags or any(ap["violation_frames"].values()) else "NO FLAG IN SAMPLES")


def analyze(rows):
    rows=prepare(rows)
    first=rows[0]
    modern=bool(re.fullmatch(r"E4\.[67][a-z]?|E5[abcdefgh]?|E6\.(?:2a?|3|4a?|5|6a?|7[ab]?|8)|E7\.[012345]|E8\.0",str(first.get("releaseTag",""))) and SCHEMA<=first.keys())
    records=list(windows(rows,modern))
    segments,tests,events,fps=defaultdict(list),defaultdict(list),defaultdict(list),defaultdict(list)
    for w in records:
        if w["kind"]=="strict":
            tests[w["weapon"],w["weapon_type"],w["gun_state"],w["state"]].append(w)
        elif not w["excluded"]:
            segments[w["weapon"],w["state"],w["direction"],w["god_mode"],w["modifier"]].append(w)
            hz=min((30,60,90,120,144,165),key=lambda hz:abs(hz-w["fps"]))
            fps[w["weapon"],w["state"],w["direction"],w["god_mode"],w["modifier"],
                hz if abs(w["fps"]/hz-1)<=.1 else "other"].append(w)
    changes=list(transitions(rows))
    for e in changes:
        events[e["weapon"],e["previous_state"],e["state"],e["kind"],e["turn_deg"],e["god_mode"]].append(e)
    def by_group(groups,keys,func):
        return [dict(zip(keys.split(),key),**func(items)) for key,items in groups.items()]
    keys="weapon state direction god_mode modifier"
    results=by_group(tests,"weapon weapon_type gun_state state",strict)
    for g in results:
        g["status_by_axis"]={d:a["status"] for d,a in g["axes"].items()}
    return dict(session=first["session"],release=first.get("releaseTag"),rows=len(rows),targets=TARGETS,
        strict_available=modern,missing_schema=sorted(SCHEMA-first.keys()),
        simulation_clock="simDeltaMs" if "simDeltaMs" in first else "apGameDt (legacy)",
        strict=results,not_tested_states=[k for k in TARGETS if not any(g["state"]==k and g["status"]!="NOT TESTED"
            for g in results)],exploratory=by_group(segments,keys,profile),
        exclusions=dict(Counter(reason for w in records for reason in w["excluded"])),
        fps_groups=by_group(fps,keys+" nominal_fps",profile),timing=op.jitter(rows)["frame_ms"],
        transitions=changes,transition_stats=by_group(events,"weapon previous_state state kind turn_deg god_mode",
            lambda values:{k:stats(x[k] for x in values) for k in ("ms90","ms95","wall_ms90","wall_ms95","loss_pct","recovery_ms")}),
        safety=safety(rows),telemetry={k:base.histogram(rows,k) for k in ("godMode","movementState","unifiedApplied",
            "unifiedActive","speedRejectReason","calibrationEligible","calibrationRejectReason","apOwner")},
        windows=records,limits="Strict numeric movement only. Three independent holds, >=500 ms warmup and >=2 s per "
            "window on both clocks. Simulation/wall time must be within 1 +/- 0.05, subwindow range <=0.05. "
            "Simulation time does not establish physics cadence. Grounded, Z range <=0.25, camera excursion <=3 deg. Unknown collisions and equipment "
            "changes need manual review. Exploratory windows start after 250 ms wall time and can include slopes. "
            "Timing estimates use trailing 100 ms simulation speed. AP net includes regen and other effects. "
            "Callback FPS is not render FPS. Safety flags and heading/velocity tests are separate.")


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",nargs="?",type=Path,default=base.location())
    p.add_argument("--json",action="store_true")
    p.add_argument("--out",type=Path)
    args=p.parse_args()
    try:
        rows,ignored=pose_jitter.load(args.source)
        result=analyze(rows)
        result["ignored_tail_bytes"]=ignored
        data=json.dumps(result,allow_nan=False,indent=2)
        if args.out:
            args.out.mkdir(parents=True,exist_ok=True)
            (args.out/"speed_benchmark.json").write_text(data,encoding="utf-8")
            for key,name in (("windows","speed_benchmark"),("transitions","speed_transitions")):
                with (args.out/(name+".csv")).open("w",newline="",encoding="utf-8-sig") as f:
                    writer=csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for r in result[key] for k in r)) or ["frame"])
                    writer.writeheader()
                    for r in result[key]:
                        writer.writerow({k:json.dumps(v) if isinstance(v,(list,dict)) else v for k,v in r.items()})
    except (ValueError,KeyError,OSError,csv.Error) as exc:
        p.error(str(exc))
    if args.json:
        print(data)
        return
    print(result["session"],result["release"],result["rows"],"samples",result["simulation_clock"])
    for group in result["strict"]:
        print("Strict",group["weapon"],group["state"],group["status"],{d:v["repeats"] for d,v in group["axes"].items()})
    if not result["strict"]:
        print("E4.6 strict NOT TESTED")
    print("NOT TESTED states",result["not_tested_states"])
    print("Exploratory weapon state dir TGM modifier intervals simulation/wall median gain_in gain_out")
    for g in result["exploratory"]:
        print(g["weapon"],g["state"],g["direction"],g["god_mode"],g["modifier"],g["speed_sim"]["n"],
              *(round(g[k]["median"],3) if g[k] else "?" for k in ("speed_sim","speed_wall","gain_input","gain_output")))
    print("Safety",result["safety"]["status"],{k:len(v) for k,v in result["safety"]["review_frames"].items()})
    print(result["limits"])


if __name__=="__main__":
    main()
