"""E4.2a/E4.3 forward and diagonal evidence from a single high-resolution recording."""
import argparse
from collections import Counter, defaultdict
import csv
import json
import math
from pathlib import Path
from statistics import median
import sys

if __package__:
    from . import ownership_trials as own
else:
    import ownership_trials as own

base = own.base
TARGET = {"F":0., "FL":-45., "FR":45.}
DIAG = ("FL","FR")
KEYS = {0:"None", 1:"F", 2:"B", 4:"L", 5:"FL", 6:"BL", 8:"R", 9:"FR", 10:"BR"}
WARMUP, WINDOW = 500., 2000.
SHORT_WARMUP, SHORT_WINDOW = 250., 80.
SCENARIOS = ("F held 5s","FL held 5s","FR held 5s","F/FL/FR changes","FL/FR alternation",
             "Shift repress","movement repress","both released","diagonal to rear",
             "aim candidate","fire candidate","crouch candidate","exhaustion","weapon change or reload")


def value(r,key,legacy):
    return r.get(key,r.get(legacy))


def held(r):
    return value(r,"physicalShift","physicalSprintInput") == "1"


def actor(r):
    return value(r,"actorSprint","vanilla")


def graph(r):
    return value(r,"graphSprint","animationSprint")


def direction(r):
    # Keep the requested digital direction even if the actor is forced forward.
    mask = base.number(r,"movementInput")
    if mask is not None and mask.is_integer() and 0<=mask<=15:
        mask=int(mask)
        if mask&3==3:
            mask &= ~3
        if mask&12==12:
            mask &= ~12
        return KEYS[mask]
    return value(r,"requestedDirection","dir")


def linked(a,b):
    return (base.connected(a,b) and a.get("sprintGeneration")==b.get("sprintGeneration"))


def sid(r):
    v=r.get("sprintSessionID")
    return v if v not in base.MISSING and v!="0" else None


def signed(r,k):
    raw=r.get(k)
    if raw in (None,"Unknown",""):
        return None
    v=float(raw)
    return v if math.isfinite(v) else None


def state(r):
    if not held(r) or direction(r) not in TARGET or r["camera"]!="3P":
        return None
    if (r["reason"]!="none" or r["ground"]!="1" or r["external"]!="0"
            or base.number(r,"movementInput") not in (1,5,9)
            or r.get("externalMovementActive")=="1" or r.get("externalAnimationState")!="0"
            or any(r.get(k)=="1" for k in ("isAiming","isFiring","isReloading","stopPending"))
            or r.get("sprintIntent")!="1" or not (actor(r)=="1" or r["wofAccelerationApplied"]=="1")
            or r.get("collisionStatus") in ("collision","detected","1")
            or r.get("slopeStatus") in ("slope","steep","detected","1")):
        return None
    if own.point(r) is None or any(signed(r,k) is None for k in ("yaw","z")):
        return None
    return (direction(r), actor(r), graph(r), r["weaponForm"], r.get("weapon"),
            r.get("gunState"),r.get("movementOwner"),r.get("sprintOwner"),own.key(r),sid(r))


def angle_degrees(x):
    return math.degrees(math.remainder(x,2*math.pi))


def motion(run):
    """Path length and signed camera-relative components from actual successive XY points."""
    first,last = run[0],run[-1]
    direction_key = direction(first)
    duration = last["ms"]-first["ms"]
    distance = fwd = right = errors = moving = 0.
    for a,b in zip(run,run[1:]):
        x,y = own.point(a)
        xx,yy = own.point(b)
        dx,dy = xx-x,yy-y
        step = math.hypot(dx,dy)
        yaw = float(a["yaw"])
        df = dx*math.sin(yaw)+dy*math.cos(yaw)
        dr = dx*math.cos(yaw)-dy*math.sin(yaw)
        fwd += df
        right += dr
        distance += step
        if step > 1e-7:
            dt = b["ms"]-a["ms"]
            errors += dt*abs(math.remainder(math.degrees(math.atan2(dr,df))-TARGET[direction_key],360))
            moving += dt
    scale = 1000/duration if duration else None
    def speed(x):
        return x*scale if scale else None
    net = math.degrees(math.atan2(right,fwd)) if math.hypot(right,fwd)>1e-7 else None
    yaw = float(first["yaw"])
    return dict(direction=direction_key,target_deg=TARGET[direction_key], first=first["frame"],
                last=last["frame"], duration_ms=duration, session_id=sid(first), request_id=first.get("requestID"),
                weapon_form=first["weaponForm"], owner=first.get("movementOwner"),
                actor=actor(first),graph=graph(first), speed=speed(distance),
                forward=speed(fwd),right=speed(right),path_xy=distance,
                mean_error_deg=errors/moving if moving else None,
                stationary_ms=max(0.,duration-moving),actual_deg=net,
                net_error_deg=abs(math.remainder(net-TARGET[direction_key],360)) if net is not None else None,
                yaw_excursion_deg=max(abs(angle_degrees(float(r["yaw"])-yaw)) for r in run),
                z_excursion=max(abs(float(r["z"])-float(first["z"])) for r in run))


def windows(run):
    # Non-overlapping observed windows. Keep short/turning segments as exploratory data.
    i = next((i for i,r in enumerate(run) if r["ms"]-run[0]["ms"]>=WARMUP),len(run))
    while i<len(run)-1:
        j = i+1
        while j<len(run)-1 and run[j]["ms"]-run[i]["ms"]<WINDOW:
            j += 1
        w=motion(run[i:j+1])
        reasons=[]
        if w["duration_ms"]<WINDOW:
            reasons.append("short")
        if w["yaw_excursion_deg"]>1:
            reasons.append("camera_turn")
        if w["z_excursion"]>.25:
            reasons.append("height_change")
        if w["mean_error_deg"] is None:
            reasons.append("stationary")
        w["exclusions"]=" ".join(reasons)
        comparable=(not reasons and w["direction"] in DIAG and w["actor"]==w["graph"]=="1"
                    and w["actual_deg"] is not None)
        w["forward_lock_candidate"]=(abs(w["actual_deg"])<=5 and w["mean_error_deg"]>5 if comparable else None)
        yield w
        i = j


def segments(rows):
    block=[]
    identity=None
    for r in rows:
        key=state(r)
        if block and (key!=identity or not linked(block[-1],r)):
            yield block
            block=[]
        if key is not None:
            block.append(r)
        identity=key
    if block:
        yield block


def short_xy(runs):
    """Transient evidence only. Keep the entire tail, never select it by observed angle."""
    samples=[]
    excluded=Counter()
    groups=defaultdict(list)
    for run in runs:
        tail=[r for r in run if r["ms"]-run[0]["ms"] >= SHORT_WARMUP]
        if not tail or tail[-1]["ms"]-tail[0]["ms"] < SHORT_WINDOW:
            excluded["insufficient_elapsed"]+=1
            continue
        first,last=tail[0],tail[-1]
        d=direction(first)
        # The mapped input must agree for the warm-up and the measurement.
        # Do not require the filter or observed path to agree with that input.
        expected_x={"FL":-1, "F":0, "FR":1}[d]
        if any(signed(r,"rawMoveX")!=expected_x or signed(r,"rawMoveY")!=1
               or r.get("requestedDirection")!=d for r in run):
            excluded["mapped_input_missing_or_changed"]+=1
            continue
        w=motion(tail)
        if w["yaw_excursion_deg"]>1.:
            excluded["camera_turn"]+=1
            continue
        x0,y0=own.point(first)
        x1,y1=own.point(last)
        net=math.hypot(x1-x0,y1-y0)
        if net<=1. or w["actual_deg"] is None:
            excluded["negligible_displacement"]+=1
            continue
        # Filter values at i are requests for [i,i+1]. Convert actor-local to
        # camera space before comparison. Use circular averaging across +/-pi.
        angles=[]
        for r,nxt in zip(tail,tail[1:]):
            local,heading=signed(r,"filterLocalRad"),signed(r,"actorYaw")
            if r.get("callback")=="1" and local is not None and heading is not None:
                angles.append((local+heading-float(r["yaw"]),nxt["ms"]-r["ms"]))
        filter_deg=separation=None
        kind="unknown"
        if len(angles)==len(tail)-1:
            sx=sum(math.sin(theta)*dt for theta,dt in angles)
            sy=sum(math.cos(theta)*dt for theta,dt in angles)
            if math.hypot(sx,sy)>1e-7:
                filter_deg=angle_degrees(math.atan2(sx,sy))
                separation=abs(math.remainder(w["actual_deg"]-filter_deg,360))
                if all(abs(math.remainder(math.degrees(t)-TARGET[d],360))<=5 for t,_ in angles):
                    kind="requested"
                elif all(abs(angle_degrees(t))<=5 for t,_ in angles):
                    kind="forward"
                else:
                    kind="mixed_or_other"
        if d in DIAG and abs(w["actual_deg"])<=5:
            finding="xy_forward_filter_"+kind
        elif w["net_error_deg"]<=5:
            finding="xy_aligned"
        else:
            finding="xy_other"
        w.update(sprint_owner=first.get("sprintOwner"),warmup_ms=first["ms"]-run[0]["ms"],
                 net_xy=net,net_from_initial_yaw_deg=angle_degrees(math.atan2(x1-x0,y1-y0)-float(first["yaw"])),
                 filter_camera_deg=filter_deg,filter_xy_gap_deg=separation,filter_samples=len(angles),
                 intervals=len(tail)-1,finding=finding)
        samples.append(w)
        groups[w["owner"],w["sprint_owner"],w["actor"],w["graph"],d].append(w)
    summaries=[]
    for (owner,sprint_owner,active,graph_on,d),records in groups.items():
        filters=[w["filter_camera_deg"] for w in records if w["filter_camera_deg"] is not None]
        sep=[w["filter_xy_gap_deg"] for w in records if w["filter_xy_gap_deg"] is not None]
        summaries.append(dict(movement_owner=owner,sprint_owner=sprint_owner,actor=active,graph=graph_on,
            direction=d,bursts=len(records),findings=dict(Counter(w["finding"] for w in records)),
            median_xy_deg=median(w["actual_deg"] for w in records),
            median_filter_deg=median(filters) if filters else None,
            median_filter_xy_gap_deg=median(sep) if sep else None,
            max_abs_xy_deg=max(abs(w["actual_deg"]) for w in records),
            max_yaw_excursion_deg=max(w["yaw_excursion_deg"] for w in records),
            max_z_excursion=max(w["z_excursion"] for w in records)))
    return dict(warmup_ms=SHORT_WARMUP,min_tail_ms=SHORT_WINDOW,max_yaw_deg=1.,
                excluded=dict(excluded),groups=summaries,
                limits="Transient XY only. Terrain, collision and the cause of a filter/XY difference remain unverified."),samples


def compare(windows):
    forms=defaultdict(lambda:defaultdict(list))
    for w in windows:
        if not w["exclusions"]:
            forms[w["weapon_form"]][w["direction"]].append(w)
    result={}
    for form,groups in forms.items():
        med={d:median(w["speed"] for w in ws) for d,ws in groups.items()}
        ref=med.get("F")
        symmetry=None
        if all(med.get(k) for k in DIAG):
            symmetry=200*abs(med["FL"]-med["FR"])/(med["FL"]+med["FR"])
        for ws in groups.values():
            for w in ws:
                ratio=w["speed"]/ref if ref else None
                w.update(ratio_to_f=ratio,within_speed_5pct=.95-1e-9<=ratio<=1.05+1e-9 if ratio else None,
                         at_least_sqrt2=ratio>=math.sqrt(2)-1e-9 if ratio else None,
                         within_error_5deg=w["mean_error_deg"]<=5+1e-9)
        result[form]=dict(median_speed=med,reference_f=ref,symmetry_pct=symmetry,
                          within_3pct=symmetry<=3+1e-9 if symmetry is not None else None,
                          window_counts={k:len(v) for k,v in groups.items()})
    return result


def transition(a,b):
    old,new=own.key(a),own.key(b)
    old_sid,new_sid=sid(a),sid(b)
    return dict(frame=b["frame"],before=direction(a),after=direction(b),ms=b["ms"],
            raw_move_x=signed(b,"rawMoveX"),raw_move_y=signed(b,"rawMoveY"),
            requested=b.get("requestedDirection"),engine_input=b["dir"],
            old_request=old[1] if old else None,new_request=new[1] if new else None,
            same_request=old==new if old and new else None,
            old_session=old_sid,new_session=new_sid,
            same_session=old_sid==new_sid if old_sid and new_sid else None,
            actor_before=actor(a),actor_after=actor(b),graph_after=graph(b),
            start=b.get("startRequested"),stop=b.get("stopRequested"),
            transition_reason=b.get("transitionReason"),admission=b.get("diagonalAdmission"),
            suppression=b.get("diagonalSuppressionReason"))


def scan(rows):
    """Observed candidate inputs only. Combat, playback and ZK result need independent evidence."""
    events={k:[] for k in "ABCDEFGHIJKLMN"}
    turns=[]
    held_since=None
    peak=Counter()
    previous=None
    release={}
    turn_group=[]
    for r in rows:
        a=previous
        previous=r
        if r["camera"]!="3P" or not a or not linked(a,r):
            held_since=None
            release.clear()
            turn_group.clear()
            a=None
        if r["camera"]!="3P":
            continue
        d=direction(r)
        if held(r) and d in TARGET:
            if not a or not held(a) or direction(a)!=d:
                held_since=r["ms"]
            duration=r["ms"]-held_since
            peak[d]=max(peak[d],duration)
            if duration>=5000 and a["ms"]-held_since<5000:
                events[dict(F="A",FL="B",FR="C")[d]].append(r["frame"])
        else:
            held_since=None
        if not a:
            continue
        old=direction(a)
        if held(a) and held(r) and old!=d and old in TARGET and d in TARGET:
            turns.append(transition(a,r))
            if not turn_group or turn_group[-1][0]!=old:
                turn_group=[(old,a["ms"])]
            turn_group.append((d,r["ms"]))
            if len(turn_group)>=3:
                last=[k for k,t in turn_group[-3:]]
                both=dict(frame=r["frame"],between_changes_ms=turn_group[-1][1]-turn_group[-2][1],
                          route=last)
                if set(last)==set(TARGET):
                    events["D"].append(both)
                if set(last)==set(DIAG):
                    events["E"].append(both)
        elif not held(r) or d not in TARGET:
            turn_group.clear()
        for case,before,after in (("F",held(a),held(r)),("G",old in base.AXES,d in base.AXES)):
            if before and not after:
                release[case]=a,r
            elif not before and after and case in release:
                prev,off=release.pop(case)
                if case=="F" or (held(prev) and held(off) and held(r)):
                    events[case].append(dict(frame=r["frame"],off_ms=r["ms"]-off["ms"]))
        if held(a) and old in base.AXES and not held(r) and d=="None":
            events["H"].append(r["frame"])
        if held(a) and held(r) and old in DIAG and d in ("B","BR","BL"):
            events["I"].append(r["frame"])
        if held(a) and old in DIAG:
            for case,signals in (("J",("secondaryHeld","isAiming")),("K",("primaryHeld","isFiring"))):
                if any(a.get(k)=="0" and r.get(k)=="1" for k in signals):
                    events[case].append(r["frame"])
            if int(r.get("buttons",0))&64 and not int(a.get("buttons",0))&64:
                events["L"].append(r["frame"])
        if held(r) and r["reason"]=="exhausted" and a["reason"]!="exhausted":
            events["M"].append(dict(frame=r["frame"],ap=base.number(r,"ap"),reason=r.get("apBlockedReason"),
                              was_sprinting=a.get("effectiveSprint"),wof_write=r["wofAccelerationApplied"]))
        if held(a) and a.get("isReloading")=="0" and r.get("isReloading")=="1":
            events["N"].append(dict(frame=r["frame"],event="reload"))
    # Weapon changes split the direction clock and cannot contribute XY steps.
    for a,b in zip(rows,rows[1:]):
        if (held(a) and a["camera"]==b["camera"]=="3P" and b["frame"]==a["frame"]+1 and
            b["ms"]-a["ms"]<=120 and a["weaponForm"]!=b["weaponForm"] and
            "00000000" not in (a["weaponForm"],b["weaponForm"])):
            events["N"].append(dict(frame=b["frame"],event="weaponFormChanged"))
    return events,turns,peak


def analyze(rows):
    runs=list(segments(rows))
    probes=[motion(run) for run in runs]
    transient,short_samples=short_xy(runs)
    steady=[w for run in runs for w in windows(run)]
    comparison=compare(steady)
    cases,turns,peak=scan(rows)
    by_session=defaultdict(list)
    for r in rows:
        if sid(r):
            by_session[(r.get("sprintGeneration"),sid(r))].append(r)
    sessions=[]
    for (gen,key),group in by_session.items():
        sessions.append(dict(generation=gen,sprint_session=key,
            directions=list(dict.fromkeys(direction(r) for r in group)),
            requests=list(dict.fromkeys(r["requestID"] for r in group if own.key(r))),
            starts=base.count(group,"startDispatched"),stops=base.count(group,"stopDispatched"),
            max_retry=max((v for r in group if (v:=base.number(r,"stopRetryCount")) is not None),default=None)))
    summary={}
    for d in TARGET:
        selected=[r for r in rows if held(r) and direction(r)==d and r["camera"]=="3P"]
        valid=[w for w in steady if w["direction"]==d and not w["exclusions"]]
        native=[w for w in valid if w["actor"]=="1" and w["graph"]=="1"]
        payments=[base.number(r,"wofAPDrained") for r in selected]
        summary[d]=dict(shift_samples=len(selected),longest_input_ms=peak[d],
            actor_samples=sum(actor(r)=="1" for r in selected),graph_samples=sum(graph(r)=="1" for r in selected),
            virtual_writes=base.count(selected,"wofAccelerationApplied"),
            virtual_samples=base.count(selected,"wofVirtualSprint"),
            requested_dir_disagreements=sum(r["dir"]!=d for r in selected),
            stable_windows=len(valid),native_windows=len(native),
            forward_lock_candidates=own.total(w["forward_lock_candidate"] for w in native),
            stable_speed=median(w["speed"] for w in valid) if valid else None,
            mean_error_deg=(sum(w["mean_error_deg"]*(w["duration_ms"]-w["stationary_ms"]) for w in valid)
                            /sum(w["duration_ms"]-w["stationary_ms"] for w in valid)) if valid else None,
            ap_owners=dict(Counter(value(r,"apOwner","apDrainOwner") for r in selected)),
            wof_ap_total=sum(payments) if payments and None not in payments else None,
            native_ap_overlaps=sum(actor(r)=="1" and v>0 for r,v in zip(selected,payments))
                               if payments and None not in payments else None,
            native_write_overlaps=sum(actor(r)=="1" and r["wofAccelerationApplied"]=="1" for r in selected),
            zk_eligibility=base.histogram(selected,"zkEligibility"),
            admissions=base.histogram(selected,"diagonalAdmission"),suppression=base.histogram(selected,"diagonalSuppressionReason"))
    # The game's shorter detection windows can trigger a handoff before a
    # 2-second native segment exists. Expose them without certifying a lock.
    runtime_windows=[]
    for r in rows:
        angle=signed(r,"diagonalWindowDeg")
        if angle is not None or r.get("transitionReason")=="diagonalMismatch":
            runtime_windows.append(dict(frame=r["frame"],direction=direction(r),angle_deg=angle,
                    session_id=sid(r),request_id=r.get("requestID"),actor=actor(r),graph=graph(r),
                    handoff=r.get("transitionReason")=="diagonalMismatch",
                    admission=r.get("diagonalAdmission"),suppression=r.get("diagonalSuppressionReason")))
    overview=dict(session=rows[0]["session"],release=rows[0].get("releaseTag"),through=rows[-1]["timestamp"],
        rows=len(rows),directions=summary,same_weapon_comparison=comparison,short_xy=transient,
        runtime_mismatch_handoffs=sum(r["handoff"] for r in runtime_windows)
                                     if "diagonalWindowDeg" in rows[0] else None,
        scenario_candidates={k:len(v) for k,v in cases.items()},turns=len(turns),
        same_request_turns=sum(t["same_request"] is True for t in turns),
        same_session_turns=sum(t["same_session"] is True for t in turns) if by_session else None,
        repeats_in_session=sum((s["starts"] or 0)>1 for s in sessions) if sessions else None,
        limits="Input candidates only. Actual clips, terrain, collisions, gear effects and ZK success require independent evidence.")
    return dict(summary=overview,scenarios=cases,scenario_labels=dict(zip(cases,SCENARIOS)),turns=turns,sessions=sessions,
                windows=steady,exploratory=probes,runtime_windows=runtime_windows,short_xy=short_samples)


def export(folder,data):
    folder.mkdir(parents=True,exist_ok=True)
    for key in ("turns","sessions","windows","exploratory","runtime_windows","short_xy"):
        rows=data[key]
        if rows:
            with (folder/(key+".csv")).open("w",encoding="utf-8-sig",newline="") as f:
                writer=csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for r in rows for k in r)))
                writer.writeheader()
                writer.writerows(rows)
    (folder/"diagonal.json").write_text(json.dumps(data,indent=2,allow_nan=False),encoding="utf8")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source",nargs="?",type=Path,default=base.location())
    parser.add_argument("--out",type=Path)
    parser.add_argument("--json",action="store_true")
    args=parser.parse_args()
    try:
        data=analyze(base.load(args.source))
        if args.out:
            export(args.out,data)
        print(json.dumps(data if args.json else data["summary"],indent=2,allow_nan=False))
    except (OSError,ValueError,KeyError,csv.Error) as exc:
        print("Diagonal trials failed",exc,file=sys.stderr)
        return 2
    return 0


if __name__=="__main__":
    sys.exit(main())
