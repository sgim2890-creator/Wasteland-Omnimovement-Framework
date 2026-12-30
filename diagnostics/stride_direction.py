"""Compare a centred two-foot swing axis with actor-relative player displacement, one WOF session."""
import argparse
from collections import Counter, defaultdict
import csv
import json
import math
from pathlib import Path
from statistics import mean, median
import sys

if __package__:
    from . import directional_alignment as da
else:
    import directional_alignment as da

diag,base=da.diag,da.base
FEET=("leftFootX","leftFootY","rightFootX","rightFootY")
BODY=("pelvisYaw","headYaw","upperBodyYaw")
LIMITS=dict(warmup_ms=250,minimum_ms=600,minimum_pairs=10,maximum_probe_gap_ms=130,
            yaw_range_deg=3,minimum_xy=10,minimum_swing_sd=1,minimum_variance_share=.7)


def axis(deg):
    return (deg+90.)%180.-90.


def local(dx,dy,yaw):
    c,s=math.cos(yaw),math.sin(yaw)
    return dx*c-dy*s,dx*s+dy*c  # right, forward


def pair(r):
    if r.get("legStatus") not in ("flatOK","ok"):
        return None
    lx,ly,rx,ry=(da.numeric(r,k) for k in FEET)
    yaw=da.numeric(r,"actorYaw")
    if None in (lx,ly,rx,ry,yaw):
        return None
    return local(rx-lx,ry-ly,yaw)


def pca(points):
    """Eigenvector of the largest centred covariance eigenvalue. No sign or foot-contact inference."""
    x,y=map(mean,zip(*points))
    centred=[(u-x,v-y) for u,v in points]
    rr=mean(u*u for u,v in centred)
    ff=mean(v*v for u,v in centred)
    rf=mean(u*v for u,v in centred)
    total=rr+ff
    spread=math.hypot(ff-rr,2*rf)
    major=(total+spread)/2
    result=dict(variance_share=major/total if total>0 else None,swing_sd=math.sqrt(major),
                axis_deg=None,reversals=None,reason=None)
    if result["swing_sd"]<LIMITS["minimum_swing_sd"]:
        return dict(result,reason="low_variance")
    if result["variance_share"]<LIMITS["minimum_variance_share"]:
        return dict(result,reason="ambiguous_axis")
    angle=.5*math.atan2(2*rf,ff-rr)
    # Require opposite excursions, then a return. A single side-step is not repetitive swing.
    samples=[u*math.sin(angle)+v*math.cos(angle) for u,v in centred]
    signs=[z>0 for z in samples if abs(z)>=.35*result["swing_sd"]]
    result["reversals"]=sum(a!=b for a,b in zip(signs,signs[1:]))
    if result["reversals"]<2:
        return dict(result,reason="no_return_swing")
    return dict(result,axis_deg=axis(math.degrees(angle)))


def blocks(rows):
    for run in da.runs(rows):
        d=diag.direction(run[0])
        if d not in diag.TARGET:
            continue
        block=[]
        previous=None
        for r in run:
            eligible=(r.get("weaponForm") not in base.MISSING|{"00000000"} and
                da.numeric(r,"actorYaw") is not None and r.get("requestedDirection",d)==d and
                (diag.actor(r)=="1" if d=="F" else diag.actor(r)==diag.graph(r)=="0" and
                 r.get("wofVirtualSprint")=="1" and r.get("poseGraphState")=="48" and r.get("poseStopPending")!="1"))
            identity=tuple(r.get(k) for k in ("poseGeneration","poseRequest","cameraId","worldFOV"))
            if block and (not eligible or identity!=previous):
                yield block
                block=[]
            if eligible:
                block.append(r)
            previous=identity
        if block:
            yield block


def yaw_range(rows,key):
    ref=float(rows[0][key])
    angles=[diag.angle_degrees(float(r[key])-ref) for r in rows]
    return max(angles)-min(angles)


def measure(block):
    first=block[0]
    probe=[(i,point) for i,r in enumerate(block) if r["ms"]-first["ms"]>=LIMITS["warmup_ms"]
           and (point:=pair(r)) is not None]
    out=dict(weapon=first["weaponForm"],direction=diag.direction(first),owner=first.get("movementOwner"),
             sprint_session=diag.sid(first),pose_request=first.get("poseRequest"),
             camera_id=first.get("cameraId"),gun_state=first.get("gunState"),world_fov=first.get("worldFOV"),
             run_first=first["frame"],run_last=block[-1]["frame"],pairs=len(probe),axis_deg=None,
             xy_actor_deg=None,axis_xy_error_deg=None,reason=None,body={})
    if not probe:
        return dict(out,reason="no_foot_pairs")
    active=block[probe[0][0]:probe[-1][0]+1]
    valid=[block[i] for i,_ in probe]
    duration=active[-1]["ms"]-active[0]["ms"]
    gap=max((b["ms"]-a["ms"] for a,b in zip(valid,valid[1:])),default=None)
    out.update(first=active[0]["frame"],last=active[-1]["frame"],duration_ms=duration,max_probe_gap_ms=gap,
               camera_range_deg=yaw_range(active,"yaw"),actor_range_deg=yaw_range(active,"actorYaw"))
    if duration<LIMITS["minimum_ms"] or len(probe)<LIMITS["minimum_pairs"]:
        return dict(out,reason="short")
    if gap>LIMITS["maximum_probe_gap_ms"]:
        return dict(out,reason="probe_gap")
    if len({r["legStatus"] for r in valid})!=1:
        return dict(out,reason="probe_source_changed")
    if max(out["camera_range_deg"],out["actor_range_deg"])>LIMITS["yaw_range_deg"]:
        return dict(out,reason="turn")
    u=v=path=0.
    for a,b in zip(active,active[1:]):
        x,y=diag.own.point(a)
        xx,yy=diag.own.point(b)
        right,forward=local(xx-x,yy-y,float(a["actorYaw"]))
        u+=right
        v+=forward
        path+=math.hypot(right,forward)
    net=math.hypot(u,v)
    if net<LIMITS["minimum_xy"] or net<.85*path:
        return dict(out,reason="little_or_inconsistent_motion")
    out.update(xy_actor_deg=math.degrees(math.atan2(u,v)),xy_speed=1000*path/duration,
               xy_camera_deg=da.measure(active)["actual_deg"])
    for k in BODY:
        measured=[(angle-float(r["actorYaw"]),1) for r in valid if (angle:=da.numeric(r,k)) is not None]
        out["body"][k]=dict(samples=len(measured),actor_relative_deg=da.circular(measured))
    out.update(pca([point for _,point in probe]))
    if out["axis_deg"] is not None:
        out["axis_xy_error_deg"]=abs(axis(out["axis_deg"]-out["xy_actor_deg"]))
    return out


def summarize(records):
    groups=defaultdict(lambda:defaultdict(list))
    for r in records:
        if r["reason"] is None:
            key=tuple(r[k] for k in ("weapon","gun_state","camera_id","world_fov"))
            groups[key][r["direction"]].append(r)
    for (weapon,gun,cam,fov),directions in groups.items():
        result={}
        for d,rs in directions.items():
            # Doubled-angle averaging for axes prevents +89 and -89 from cancelling to zero.
            doubled=da.circular([(math.radians(2*r["axis_deg"]),1) for r in rs])
            body={k:da.circular([(math.radians(v),1) for r in rs
                     if (v:=r["body"][k]["actor_relative_deg"]) is not None]) for k in BODY}
            result[d]=dict(segments=len(rs),pairs=sum(r["pairs"] for r in rs),
                mean_axis_deg=axis(doubled/2) if doubled is not None else None,
                mean_xy_actor_deg=da.circular([(math.radians(r["xy_actor_deg"]),1) for r in rs]),
                median_axis_xy_error_deg=median(r["axis_xy_error_deg"] for r in rs),
                median_speed=median(r["xy_speed"] for r in rs),body_actor_deg=body)
        native=result.get("F",{})
        for d,item in result.items():
            if d=="F":
                continue
            a,b=item["mean_axis_deg"],native.get("mean_axis_deg")
            item["axis_delta_from_f_deg"]=axis(a-b) if None not in (a,b) else None
            item["body_delta_from_f_deg"]={k:da.wrap(v-ref) if None not in (v,ref) else None
                for k,v in item["body_actor_deg"].items() for ref in [native.get("body_actor_deg",{}).get(k)]}
        yield dict(weapon=weapon,gun_state=gun,camera_id=cam,world_fov=fov,directions=result)


def analyze(rows):
    rows=da.checked(rows)
    available=all(k in rows[0] for k in (*FEET,"legStatus"))
    records=[measure(block) for block in blocks(rows)] if available else []
    grouped=list(summarize(records))
    return dict(session=rows[0]["session"],release=rows[0].get("releaseTag"),rows=len(rows),
        leg_status=base.histogram(rows,"legStatus"),has_foot_columns=available,
        usable_segments=sum(not r["reason"] for r in records),status="Measured" if grouped else "Unknown",
        exclusions=dict(Counter(r["reason"] for r in records if r["reason"])),
        criteria=LIMITS,profiles=grouped,segments=records,foot_contact="Unknown",gaze="Unknown",
        limits="양발 상대 좌표의 평균을 제거한 PCA 주축입니다. 오른쪽이 양수이며 180° 차이는 같은 축입니다. "
               "머리·쇄골은 Actor 대비 축입니다. 시선, 접지, 발 미끄러짐, 실제 클립은 판정할 수 없습니다.")


def text_table(data):
    def fmt(v):
        return f"{v:+.2f}" if v is not None else "Unknown"
    lines=[f'{data["session"]} {data["release"]} · {data["rows"]}행 · 유효 구간 {data["usable_segments"]}',
           data["limits"],f'측정 상태 {data["status"]} · 제외 {data["exclusions"]}']
    for p in data["profiles"]:
        lines+=["",f'무기 {p["weapon"]} · gunState {p["gun_state"]} · 카메라 {p["camera_id"]} · FOV {p["world_fov"]}',
            "", "입력 | 구간 | 양발 표본 | 주축 ° | 이동각 ° | 축 오차 중앙값 ° | 골반 ° | 머리 ° | 쇄골선 °",
            "--- | --- | --- | --- | --- | --- | --- | --- | ---"]
        for d in ("F","FL","FR"):
            r=p["directions"].get(d,{})
            angles=[r.get(k) for k in ("mean_axis_deg","mean_xy_actor_deg","median_axis_xy_error_deg")]
            angles.extend(r.get("body_actor_deg",{}).get(k) for k in BODY)
            lines.append(" | ".join([d,str(r.get("segments",0)),str(r.get("pairs",0)),*map(fmt,angles)]))
    return "\n".join(lines)


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source",nargs="?",type=Path,default=base.location())
    cli.add_argument("--json",action="store_true")
    cli.add_argument("--out",type=Path)
    args=cli.parse_args()
    try:
        result=analyze(base.load(args.source))
        encoded=json.dumps(result,indent=2,allow_nan=False)
        table=text_table(result)
        if args.out:
            args.out.mkdir(parents=True,exist_ok=True)
            (args.out/"stride_direction.json").write_text(encoded,encoding="utf-8")
            (args.out/"stride_direction.md").write_text(table,encoding="utf-8")
        print(encoded if args.json else table)
        return 0
    except (ValueError,OSError,KeyError,csv.Error) as exc:
        print("Stride analysis failed",exc,file=sys.stderr)
        return 2


if __name__=="__main__":
    sys.exit(main())
