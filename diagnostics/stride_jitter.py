"""Compare stride, body headings and one-update timing offsets in one WOF transition log."""
from collections import Counter, defaultdict
import math
from statistics import correlation, pstdev
import sys

if __package__:
    from . import directional_alignment as alignment
else:
    import directional_alignment as alignment

diag = alignment.diag
num = alignment.numeric
stats = alignment.stats


def angle(a, b):
    return math.degrees(math.remainder(a-b, math.tau))


def distance(a, b, x, y):
    values = num(a,x), num(a,y), num(b,x), num(b,y)
    if None not in values:
        return math.dist(values[:2], values[2:])


def bursts(rows):
    # runs() already enforces camera, frame, epoch, equipment, player, cell,
    # sprint ID, ground, live direction, owner and combat/external guards.
    for run in alignment.runs(rows):
        block = []
        for row in run:
            d = diag.direction(row)
            good = (d in diag.TARGET and row.get("requestedDirection",d)==d and
                    row["weaponForm"] not in alignment.base.MISSING | {"00000000"} and
                    row["sprint"]=="1")
            if block and (not good or row["ms"]-block[-1]["ms"]>100 or any(
                    row.get(k)!=block[-1].get(k) for k in ("poseGraphState","inertiaState"))):
                yield block
                block = []
            if good:
                block.append(row)
        if block:
            yield block


def profile_pose(run, i, sample):
    row = run[i]
    # A net XY displacement over the preceding 100–150 ms, never a velocity
    # request. Do not impute a missing pose or bridge short recording gaps.
    j = i-1
    while j>0 and row["ms"]-run[j]["ms"]<100:
        j -= 1
    prior = run[j]
    if not 100<=row["ms"]-prior["ms"]<=150:
        return
    if max(abs(angle(x["yaw"],row["yaw"])) for x in run[j:i+1])>5:
        return
    dx,dy = (num(row,k)-num(prior,k) for k in ("x","y"))
    if math.hypot(dx,dy)<=1:
        return
    h = math.atan2(dx,dy)
    sample["travel_camera_deg"] = angle(h,row["yaw"])
    actor = num(row,"actorYaw")
    if actor is not None:
        sample["travel_actor_deg"] = angle(h,actor)
    for key in ("headYaw","neckYaw","chestYaw","upperBodyYaw","pelvisYaw","comYaw"):
        v = num(row,key)
        if v is not None:
            sample[key+"_travel_deg"] = angle(v,h)
            if actor is not None:
                sample[key+"_actor_deg"] = angle(v,actor)
    if row.get("legStatus") not in ("flatOK","ok"):
        return
    feet = [num(row,k) for k in ("leftFootX","leftFootY","rightFootX","rightFootY")]
    if None in feet:
        return
    x,y = feet[0]-feet[2], feet[1]-feet[3]
    sample["forward"] = x*math.sin(h)+y*math.cos(h)
    sample["right"] = x*math.cos(h)-y*math.sin(h)


def samples(run):
    for i in range(1,len(run)-1):
        p,a,b = run[i-1:i+2]
        if a["ms"]-run[0]["ms"]<diag.WARMUP:
            continue
        dt,previous = b["ms"]-a["ms"], a["ms"]-p["ms"]
        step = distance(a,b,"x","y")
        sample = dict(dt_ms=dt,probe=a.get("legStatus") in ("flatOK","ok"),
                      graphLeftTurnDeg=num(a,"graphLeftTurnDeg"),frame=a["frame"])
        # Exclude large turns from camera/timing comparisons only. Keep the
        # all-frame timing count so stalls are not silently removed.
        turn = abs(angle(a["yaw"],b["yaw"]))
        pitch = num(b,"cameraPitchDeltaDeg")
        if turn<=1 and pitch is not None and abs(pitch)<=1:
            prev_step = distance(p,a,"x","y")
            sample.update(previous_dt=previous,game_dt=num(a,"apGameDt"),
                          displacement=step,previous_displacement=prev_step,
                          current_speed=1000*step/dt,previous_dt_speed=1000*step/previous,
                          step_change=abs(step-prev_step),
                          camera=distance(a,b,"cameraX","cameraY"),
                          relative=distance(a,b,"cameraRelativeX","cameraRelativeY"))
        profile_pose(run,i,sample)
        yield sample


def paired(records, x, y):
    pairs = [(r[x],r[y]) for r in records if r.get(x) is not None and r.get(y) is not None]
    a,b = zip(*pairs) if pairs else ((),())
    valid = len(pairs)>=3 and max(a)-min(a)>1.e-8 and max(b)-min(b)>1.e-8
    return dict(n=len(pairs),r=correlation(a,b) if valid else None)


def stride(records):
    # Axial, not directed. Feet exchange sides every half-cycle. Centered
    # covariance removes stance offset, but cannot establish ground contact.
    x = [r["forward"] for r in records if "forward" in r]
    y = [r["right"] for r in records if "right" in r]
    data = dict(n=len(x),forward_sd=None,right_sd=None,axis_vs_travel_deg=None)
    if len(x)>=5:
        a,b = pstdev(x),pstdev(y)
        data.update(forward_sd=a,right_sd=b)
        cov = paired(records,"forward","right")["r"] or 0.
        if math.hypot(a*a-b*b,2*cov*a*b)>1.e-6:
            data["axis_vs_travel_deg"] = .5*math.degrees(math.atan2(2*cov*a*b,a*a-b*b))
    return data


def summarize(records):
    def timing(select):
        v = [r["dt_ms"] for r in records if r["probe"]==select]
        return dict(dt_ms=stats(v),over_30ms=sum(t>30 for t in v))
    metrics = ("current_speed","previous_dt_speed","graphLeftTurnDeg","travel_camera_deg","travel_actor_deg",
               "headYaw_actor_deg","headYaw_travel_deg","neckYaw_travel_deg","chestYaw_travel_deg",
               "upperBodyYaw_travel_deg","pelvisYaw_travel_deg","comYaw_travel_deg")
    return dict(intervals=len(records),probe=timing(True),other=timing(False),
                statistics={k:stats(r.get(k) for r in records) for k in metrics},
                displacement_dt=paired(records,"displacement","dt_ms"),
                displacement_previous_dt=paired(records,"displacement","previous_dt"),
                displacement_game_dt=paired(records,"displacement","game_dt"),
                camera_step=paired(records,"camera","displacement"),
                camera_previous_step=paired(records,"camera","previous_displacement"),
                relative_camera_step_change=paired(records,"relative","step_change"),
                feet=stride(records))


def analyze(rows):
    rows = alignment.checked(rows)
    windows, groups, sustained = [], defaultdict(list), defaultdict(list)
    for run in bursts(rows):
        records = list(samples(run))
        if not records:
            continue
        first = run[0]
        key = (first["weaponForm"],diag.direction(first),first.get("movementOwner"),first.get("poseGraphState"))
        groups[key].extend(records)
        duration = run[-1]["ms"]-first["ms"]-diag.WARMUP
        if duration>=diag.WINDOW:
            sustained[key].extend(records)
        windows.append(dict(weapon=key[0],direction=key[1],owner=key[2],pose=key[3],
                            first_frame=records[0]["frame"],last_frame=run[-1]["frame"],duration_ms=duration,
                            kind="stable" if duration>=diag.WINDOW else "short",excluded=[],
                            **summarize(records)))
    return dict(session=rows[0]["session"],release=rows[0].get("releaseTag"),rows=len(rows),
                upper_status=dict(Counter(r.get("upperProbeStatus","unknown") for r in rows)),
                leg_status=dict(Counter(r.get("legStatus","unknown") for r in rows)),
                profiles=[dict(weapon=w,direction=d,owner=o,pose=p,**summarize(items))
                          for (w,d,o,p),items in groups.items()],windows=windows,
                stable_profiles=[dict(weapon=w,direction=d,owner=o,pose=p,**summarize(items))
                                 for (w,d,o,p),items in sustained.items()],
                limits="Inclusive profiles after 500 ms, stable duration >=2 s. Not a flat-ground pass. "
                       "Angles positive right. Feet use L-R in travel axes. Previous-dt speed is a timing comparison only. "
                       "Correlations do not measure render latency, probe CPU cost or causality.")


def report(result):
    print("Probe states",result["upper_status"],result["leg_status"])
    for p in result["profiles"]:
        print(p["weapon"],p["direction"],p["owner"],p["pose"],p["intervals"],"intervals")
        print("  Pearson r", {k:round(v["r"],3) if v["r"] is not None else None
                              for k,v in p.items() if isinstance(v,dict) and "r" in v})
        print("  Median", {k:round(v["median"],3) if v else None for k,v in p["statistics"].items()})
        print("  Feet",p["feet"],"over 30ms after valid feet / other",p["probe"]["over_30ms"],p["other"]["over_30ms"])
    for p in result["stable_profiles"]:
        print("  2s+",p["weapon"],p["direction"],p["intervals"],"intervals",
              "head vs travel",p["statistics"]["headYaw_travel_deg"],"feet",p["feet"])


if __name__=="__main__":
    sys.exit(alignment.cli(analyze,report,"stride_jitter"))
