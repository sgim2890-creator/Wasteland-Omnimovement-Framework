"""Inspect ONE WOF transition CSV. Coverage is limited to recorded bursts."""
import argparse
from collections import Counter, defaultdict
import csv
import json
import math
import os
from pathlib import Path
import re
from statistics import median
import sys
if __package__:
    from .ap_verification import analyze_ap, free_cost, god_mode
else:
    from ap_verification import analyze_ap, free_cost, god_mode

LAUNCH = re.compile(r"WOF-(\d{8}-\d{6}-\d{3})-(\d+)(?:\.transitions\.csv|\.csv|\.log)")
IDENTITY = ("session", "pluginVersion", "forwardMode", "activePreset")
REQUIRED = set(IDENTITY + ("frame", "ms", "timestamp", "camera", "ground", "dir",
                           "sprint", "vanilla", "wofAccelerationApplied", "epochId",
                           "weaponForm", "external", "reason"))
AXES = ("F", "FR", "R", "BR", "B", "BL", "L", "FL")
MISSING = {None, "", "Unknown", "nan", "-1"}


def location():
    docs = Path.home() / "Documents"
    if os.name == "nt":
        import ctypes
        path = ctypes.create_unicode_buffer(260)
        if ctypes.windll.shell32.SHGetFolderPathW(None, 5, None, 0, path) == 0:
            docs = Path(path.value)
    return docs / "My Games" / "Fallout4" / "F4SE" / "WOF"


def locate(path):
    if path.is_dir():
        launches = {(m[1], m[2]) for p in path.iterdir()
                    if p.is_file() and (m := LAUNCH.fullmatch(p.name))}
        if not launches:
            raise ValueError("No WOF session")
        stamp, pid = max(launches)
        if sum(t == stamp for t, _ in launches) > 1:
            raise ValueError("Ambiguous latest session. Specify one transitions CSV")
        path = path / f"WOF-{stamp}-{pid}.transitions.csv"
    if not path.name.endswith(".transitions.csv") or not path.is_file():
        raise ValueError(f"Missing transition CSV {path}")
    return path


def number(row, key):
    raw = row.get(key)
    if raw in MISSING:
        return None
    value = float(raw)
    return value if math.isfinite(value) else None


def load(path):
    path = locate(path)
    match = LAUNCH.fullmatch(path.name)
    rows = []
    with path.open("r", encoding="utf-8-sig", newline="") as stream:
        reader = csv.DictReader(stream, strict=True)
        fields = reader.fieldnames or []
        if REQUIRED-set(fields) or len(set(fields)) != len(fields):
            raise ValueError("Missing or duplicate columns")
        for row in reader:
            if None in row or None in row.values() or not all(row[k] for k in IDENTITY):
                raise ValueError(f"Incomplete row {reader.line_num}")
            if match and row["session"] != f"{match[1]}-{match[2]}":
                raise ValueError("Session does not match filename")
            if rows and any(rows[0][k] != row[k] for k in IDENTITY+("animationMode","releaseTag") if k in row):
                raise ValueError("Mixed sessions or settings")
            row["ms"], row["frame"] = float(row["ms"]), int(row["frame"])
            if not math.isfinite(row["ms"]) or row["ms"] < 0 or row["frame"] < 1 or (
                    rows and (rows[-1]["frame"] >= row["frame"] or rows[-1]["ms"] >= row["ms"])):
                raise ValueError("Invalid frame or timestamp order")
            rows.append(row)
    if not rows:
        raise ValueError("No recorded samples")
    return rows


def connected(a, b):
    return (a is not None and b["frame"] == a["frame"]+1 and 0 < b["ms"]-a["ms"] <= 120
            and a["epochId"] == b["epochId"] and a["weaponForm"] == b["weaponForm"]
            and a["camera"] == b["camera"])


def histogram(rows, key, skip=()):
    if not any(r.get(key) not in MISSING for r in rows):
        return None
    return dict(Counter(r[key] for r in rows if r.get(key) not in MISSING and r[key] not in skip))


def count(rows, key):
    if any(r.get(key) in ("1", "0") for r in rows):
        return sum(r.get(key) == "1" for r in rows)


def window(rows, i, horizon):
    for j in range(i, len(rows)):
        if rows[j]["ms"]-rows[i]["ms"] > horizon or (j > i and not connected(rows[j-1], rows[j])):
            break
        yield rows[j]


def release_intervals(rows, neutral):
    """Observed input-off motion. Never bridge an epoch, missing sample, or equipment change."""
    keys = ("toggled", "animationSprint", "syncSprintState", "externalAnimationState", "x", "y")
    if neutral:
        keys += ("buttons", "forward", "right")
    if any(not any(r.get(k) not in (None,"","Unknown","nan") and
                   (k in ("x","y","right","forward") or r[k]!="-1") for r in rows) for k in keys):
        return None
    intervals = []
    run = []

    def finish():
        if len(run) < 2:
            return
        a,b = run[0],run[-1]
        elapsed = b["ms"]-a["ms"]
        # X and Y can legitimately equal -1, unlike missing state flags.
        p,q = ([float(r["x"]),float(r["y"])] for r in (a,b))
        displacement = math.dist(p,q)
        intervals.append(dict(first=a["frame"],last=b["frame"],epoch=a["epochId"],
            timestamp=a["timestamp"],duration_ms=elapsed,samples=len(run),
            start_xy=p,end_xy=q,displacement=displacement,
            net_xy_per_s=1000*displacement/elapsed,ap_before=number(a,"ap"),ap_after=number(b,"ap"),
            wof_writes=count(run,"wofAccelerationApplied"),
            wof_debits=sum(float(r["wofAPDrained"])>0 for r in run)
                if all(number(r,"wofAPDrained") is not None for r in run) else None))

    for r in rows:
        match = (r["sprint"]=="0" and r["vanilla"]=="1" and r["toggled"]=="0"
                 and r["animationSprint"]=="1" and r["syncSprintState"]=="0"
                 and r["camera"]=="3P" and r["ground"]=="1" and r["reason"]=="none"
                 and r["external"]=="0" and r["externalAnimationState"]=="0"
                 and all(r[k] not in (None,"","Unknown") and math.isfinite(float(r[k])) for k in ("x","y"))
                 and (not neutral or (r["dir"]=="None" and r["buttons"]=="0"
                                     and number(r,"forward")==number(r,"right")==0)))
        if run and (not match or not connected(run[-1],r)):
            finish()
            run.clear()
        if match:
            run.append(r)
    finish()
    return intervals


def animation_coupling(rows):
    """Look for a specific three-frame signature, not proof of causation or a visible clip."""
    if count(rows,"animationEnterRequested") is None or not histogram(rows,"animationOwner"):
        return None
    entries = []
    releases = release_intervals(rows,False)
    neutral = release_intervals(rows,True)
    for i,a in enumerate(rows):
        if not (a.get("animationEnterRequested")=="1" and a.get("animationEnterAccepted")=="1"
                and a.get("animationOwner")=="WOF" and a.get("animationDispatchExecuted","1")=="1"):
            continue
        span = [a]
        ended = "end_of_recording"
        seen_active = False
        exit_request = clear = None
        for j in range(i+1,len(rows)):
            r = rows[j]
            if not connected(span[-1],r):
                ended = "discontinuity"
                break
            if r.get("animationEnterRequested")=="1":
                ended = "next_entry"
                break
            span.append(r)
            if exit_request is None and r.get("animationExitRequested")=="1":
                exit_request = r
            if r.get("animationSprint")=="1" or r["vanilla"]=="1":
                seen_active = True
            if seen_active and r.get("animationSprint")==r.get("syncSprintState")==r["vanilla"]=="0":
                clear = r
                ended = "graph_and_actor_clear"
                break
        graph = actor = simultaneous = None
        # The snapshot is taken BEFORE the receipt on this row. The paired
        # stop in E4.1d can therefore share a row with the first graph rise.
        keys = ("animationSprint","syncSprintState","vanilla","toggled")
        def known(row):
            return all(row.get(k) in ("0","1") for k in keys)
        if len(span)>=2 and known(a) and known(span[1]):
            b = span[1]
            graph = (all(a[k]=="0" for k in keys) and b["animationSprint"]=="1"
                     and b["syncSprintState"]==b["toggled"]=="0")
            simultaneous = graph and b["vanilla"]=="1"
        if graph and not simultaneous and len(span)>=3 and known(span[2]):
            c = span[2]
            actor = (c["animationSprint"]==c["vanilla"]=="1" and c["syncSprintState"]==
                     c["toggled"]=="0")
        actor_row = span[1] if simultaneous else span[2] if actor else None
        def linked_intervals(items):
            if actor_row is None or items is None:
                return None
            return [p["first"] for p in items if actor_row["frame"]<=p["first"]<=span[-1]["frame"]]
        accepted = exit_request.get("animationExitAccepted") if exit_request else None
        entries.append(dict(frame=a["frame"],timestamp=a["timestamp"],provider=a.get("animationProvider"),
            graph_next_sync_off=graph,actor_next_pending_off=actor,actor_already_at_graph=simultaneous,
            graph_frame=span[1]["frame"] if graph else None,actor_frame=actor_row["frame"] if actor_row else None,
            graph_ms=span[1]["ms"]-a["ms"] if graph else None,
            actor_ms=actor_row["ms"]-a["ms"] if actor_row else None,
            shift_off_intervals=linked_intervals(releases),neutral_intervals=linked_intervals(neutral),
            observed_through=span[-1]["frame"],observation_end=ended,
            exit_request_frame=exit_request["frame"] if exit_request else None,
            exit_accepted=(accepted=="1") if accepted in ("0","1") else None,
            clear_frame=clear["frame"] if clear else None,
            clear_after_accepted_exit_ms=clear["ms"]-exit_request["ms"]
                if accepted=="1" and clear and clear["frame"]>exit_request["frame"] else None))
    def hits(key):
        return sum(e[key] is True for e in entries) if any(e[key] is not None for e in entries) else None
    return dict(accepted_wof_entries=len(entries),graph_next_sync_off=hits("graph_next_sync_off"),
                actor_already_at_graph=hits("actor_already_at_graph"),
                actor_next_pending_off=hits("actor_next_pending_off"),
                incomplete_sequences=sum(e["graph_next_sync_off"] is None or
                    (e["graph_next_sync_off"] and not e["actor_already_at_graph"] and
                     e["actor_next_pending_off"] is None) for e in entries),
                exit_requests=count(rows,"animationExitRequested"),linked_accepted_exits=hits("exit_accepted"),
                cleared_after_accepted_exit=sum(e["clear_after_accepted_exit_ms"] is not None for e in entries)
                    if any(e["exit_accepted"] and e["clear_frame"] for e in entries) else None,
                entries=entries,shift_off_intervals=releases,neutral_intervals=neutral)


def animation(rows):
    events = []
    cases = Counter()
    for row in rows:
        if row.get("camera")!="3P" or row["dir"] not in AXES:
            continue
        group = ("Vanilla" if row["vanilla"]=="1" else "WOF" if
                 row["wofAccelerationApplied"]=="1" and row["sprint"]=="1" else
                 "Run" if row.get("run")=="1" and row["sprint"]=="0"
                 and row["wofAccelerationApplied"]=="0" and row["reason"]=="none" else None)
        if group:
            cases[(group,row["dir"],row["weaponForm"],row.get("observedAnimationState","Unknown"))]+=1
    requested = ["animationEnterRequested", "animationExitRequested"]
    active = False
    repeated = direction_changes = 0
    graph = {}
    for key in ("animationSprint", "syncSprintState", "graphSprintCamera"):
        pairs = [(a[key], b[key], a["dir"], b["dir"]) for a, b in zip(rows, rows[1:])
                 if connected(a, b) and a.get(key) not in MISSING and b.get(key) not in MISSING]
        graph[key] = dict(comparisons=len(pairs),
                          changes=sum(x != y for x, y, _, _ in pairs) if pairs else None,
                          on_turn=sum(x != y and d1 != d2 and d1 in AXES and d2 in AXES
                                      for x, y, d1, d2 in pairs) if pairs else None)
    for i, row in enumerate(rows):
        prev = rows[i-1] if i and connected(rows[i-1], row) else None
        if not prev:
            active = False
        for key in requested:
            if row.get(key) != "1":
                continue
            enter = key == requested[0]
            accepted = row.get(key.replace("Requested", "Accepted"))
            if enter and active:
                repeated += 1
            if accepted == "1":
                active = enter
            if prev and prev["dir"] != row["dir"] and {prev["dir"], row["dir"]} <= set(AXES):
                direction_changes += 1
            trial = dict(frame=row["frame"], timestamp=row["timestamp"], direction=row["dir"],
                         action="enter" if enter else "exit", accepted=accepted if accepted in ("1","0") else None)
            span = []
            for p in window(rows, i, 500):
                if p is not row and any(p.get(k) == "1" for k in requested):
                    # The paired exit is dispatched after sampling this graph.
                    # Keep the acknowledgement, never read past that exit.
                    if (enter and p.get("animationMode")=="PairedProbe" and
                            p.get("animationExitRequested")=="1" and p.get("animationEnterRequested")=="0"):
                        span.append(p)
                    break
                span.append(p)
            trial["observed_ms"] = span[-1]["ms"]-row["ms"]
            # A graph transition is separate evidence, not proof of a clip.
            trial["graph_transition_ms"] = None
            for a,b in zip([prev]+span,span):
                if (a and a.get("animationSprint")==str(int(not enter)) and
                        b.get("animationSprint")==str(int(enter))):
                    trial["graph_transition_ms"]=b["ms"]-row["ms"]
                    break
            trial["owned_graph_ms"]=None
            if enter and accepted=="1" and row.get("animationOwner")=="WOF" and row.get("vanilla")=="0":
                for b in span[1:]:
                    if (b.get("vanilla")!="0" or b.get("animationOwner")!="WOF" or b.get("external")=="1"
                            or b.get("dir")!="F" or b.get("sprint")!="1" or b.get("reason")!="none"
                            or b.get("combatOverride") not in MISSING|{"none"} or b.get("externalAnimationState")=="1"
                            or b["weaponForm"]!=row["weaponForm"] or b["camera"]!="3P"):
                        break
                    if any(row.get(k)=="0" and b.get(k)=="1" for k in ("animationSprint","syncSprintState")):
                        trial["owned_graph_ms"]=b["ms"]-row["ms"]
                        break
            for k in ("fovAnimator", "worldFOV", "cameraDistance"):
                base = number(prev, k) if prev else None
                trial[k+"_max_delta"] = max((abs(v-base) for p in span if base is not None
                                             and (v := number(p, k)) is not None), default=None)
            events.append(trial)
    available = count(rows, requested[0]) is not None
    gate_names = ("thread","runtime","eventName","slotProvider","holder2","manager4","notifyThunk",
                  "notifyCode","managerCode","player","thirdPerson","cell","actorLoaded","identity",
                  "vanilla","pendingVanilla","controls","actorFlags","external","recheck","cameraGate",
                  "weapon","actions","AP","ground","equippedForm","slotChanged","freshDriven","liveCamera","liveSprint","liveAP","invalidated")
    masks = Counter()
    for row in rows:
        if row.get("animationEntryAttempt")!="1":
            continue
        bits=int(row.get("animationEntryGateMask","0") or 0)
        reason=row.get("animationEntryRejectReason","")
        if bits==1 and (reason.startswith("queue") or reason in
                        ("revoked","writeLost","NoCurrentWrite","TaskInterfaceUnavailable","MainLoopUnavailable")):
            masks[reason]+=1
        else:
            masks.update(name for i,name in enumerate(gate_names) if bits & (1<<i))
    attempts=count(rows,"animationEntryAttempt")
    entries=count(rows,"animationEnterRequested")
    entry_blocks = Counter(r["animationEntryRejectReason"] for r in rows if
        r.get("animationEntryAttempt")=="1" and r.get("animationEntryRejectReason") not in MISSING|{"none"})
    delivered = sum(p["action"]=="enter" for p in events)
    # A reported graph change is subsequent evidence only when no other
    # movement owner or combat action has taken over during the observation.
    linked = sum(p["action"]=="enter" and p["accepted"]=="1" and
                 p["owned_graph_ms"] is not None for p in events)
    visible = any(r.get("animationSprint") in ("0","1") or r.get("syncSprintState") in ("0","1") for r in rows)
    intent = any(r.get("desiredAnimationState")=="ForwardSprint" or
                 r.get("animationFailureReason")=="entryUnsafe" for r in rows)
    level = 4 if linked else 3 if delivered else 2 if attempts or intent else 1 if visible else None
    queued={r["animationQueueFrame"] for r in rows if r.get("animationQueued")=="1" and r.get("animationQueueFrame") not in MISSING|{"0"}}
    dispatched=[r for r in rows if r.get("animationDispatchExecuted")=="1"]
    ages=[v for r in dispatched if (v:=number(r,"animationQueueAgeMs")) is not None]
    return dict(coupling=animation_coupling(rows),
                task_requests=len(queued) if "animationQueued" in rows[0] else None,
                actual_calls=len(dispatched) if "animationDispatchExecuted" in rows[0] else None,
                task_median_ms=median(ages) if ages else None,
                input_task_threads=dict(Counter(r["animationInputThread"]+"->"+r["animationTaskThread"]
                    for r in rows if r.get("animationTaskThread") not in MISSING|{"0"} and "animationInputThread" in r)),
                entry_attempts=attempts,delivery_fraction=entries/attempts if attempts and entries is not None else None,
                rejection_reasons=dict(entry_blocks) if attempts is not None else None,
                failed_checks=dict(masks) if attempts is not None else None,
                routes=histogram(rows,"animationProvider",("Unknown",)),
                cancel_reasons=histogram(rows,"animationCancelReason",("none",)),
                level=level,owned_transitions=linked if available else None,visual_pose=None,
                blocked_exits=sum(r.get("animationStage")=="ExitBlocked" for r in rows) if attempts is not None else None,
                requests=events if available else None, repeated_enter_requests=repeated if available else None,
                cases=[dict(owner=o,direction=d,form=f,observed=s,samples=n)
                       for (o,d,f,s),n in cases.items()],
                requests_on_turn=direction_changes if available else None, actual_clip_restarts=None,
                request_counts={k:count(rows,k) for k in requested},
                accepted={key:sum(p["accepted"]=="1" for p in events if p["action"]==key)
                          if count(rows,"animation"+key.title()+"Accepted") is not None else None
                          for key in ("enter","exit")},
                graph_changes_with_acceptance={key:sum(p["accepted"]=="1" and
                    p["graph_transition_ms"] is not None for p in events if p["action"]==key)
                    if graph["animationSprint"]["comparisons"] and
                    count(rows,"animation"+key.title()+"Accepted") is not None else None
                    for key in ("enter","exit")},
                rejected_exits=sum(p["action"]=="exit" and p["accepted"]=="0" for p in events)
                    if count(rows, "animationExitAccepted") is not None else None,
                graph=graph, owner=histogram(rows,"animationOwner"),
                fallback=histogram(rows,"animationFallbackReason",("none",)),
                failure=histogram(rows,"animationFailureReason",("none",)))


def combat(rows):
    trials = []
    for i, (a,b) in enumerate(zip(rows, rows[1:]), 1):
        # Include a same-frame cancellation. Never interpolate across missing input.
        if not connected(a,b):
            continue
        for key in ("primaryHeld","secondaryHeld","isReloading"):
            if a.get(key)!="0" or b.get(key)!="1":
                continue
            span = list(window(rows,i,500))
            for j in range(1,len(span)):
                if span[j-1].get(key)=="0" and span[j].get(key)=="1":
                    span=span[:j]
                    break
            was_boosted = a["wofAccelerationApplied"]=="1"
            cancel = next((p["ms"]-b["ms"] for p in span if p["wofAccelerationApplied"]=="0"),None)
            fired = None
            if key=="primaryHeld" and a.get("isFiring")=="0":
                fired = next((p["ms"]-b["ms"] for p in span if p.get("isFiring")=="1"),None)
            trials.append(dict(frame=b["frame"], input=key, was_boosted=was_boosted,
                               cancel_ms=cancel if was_boosted else None,
                               interval_ms=b["ms"]-a["ms"], firing_state_ms=fired,
                               confirmed_bullet=None))
    results = Counter()
    current = None
    for row in rows:
        result = row.get("sprintResumeResult")
        if result in ("applied","notApplied","cancelled") and (
                not connected(current,row) or result!=current.get("sprintResumeResult")):
            results[result]+=1
        current = row
    usable = results["applied"]+results["notApplied"]
    delays = [p["cancel_ms"] for p in trials if p["cancel_ms"] is not None]
    return dict(events=trials if count(rows,"primaryHeld") is not None else None,
                median_cancel_ms=median(delays) if delays else None,
                override=histogram(rows,"combatOverride"),resume_requested=count(rows,"sprintResumeRequested"),
                resume_result_edges=dict(results) if histogram(rows,"sprintResumeResult") is not None else None,
                applied_fraction=results["applied"]/usable if usable else None)


def action_points(rows):
    # E4 debits on the input tick AFTER a confirmed WOF filter output.
    # Count all measured debits, including those whose preceding row is missing.
    totals = defaultdict(float)
    seconds = defaultdict(float)
    overlap = Counter()
    receipts = mismatches = 0
    known = total = unpaired = 0
    previous = None
    for row in rows:
        paid = number(row,"wofAPDrained")
        dt = number(row,"apGameDt")
        if paid is not None:
            if paid < 0:
                raise ValueError("Negative WOF debit")
            before, after = number(row, "wofAPBefore"), number(row, "wofAPAfter")
            if before is not None and after is not None:
                receipts += 1
                mismatches += int(abs((before-after)-paid) > .0005)
            known+=1
            total+=paid
            combat_override = row.get("combatOverride")
            flags = dict(god_mode=god_mode(row),free_cost=free_cost(row),
                         vanilla=row["vanilla"]=="1", air=row["ground"]=="0",
                         camera=row["camera"]!="3P", released=row["sprint"]=="0",
                         combat=row["reason"]=="combat" or combat_override not in MISSING|{"none"},
                         external=row["external"]=="1" or row.get("externalMovementDetected") in
                                  ("1","candidate","graphDriven") or row.get("externalAnimationState")=="1")
            if paid>0:
                overlap.update(k for k,v in flags.items() if v)
            if (connected(previous,row) and previous["dir"] in AXES and previous["sprint"]=="1"
                    and not (god_mode(previous) or god_mode(row) or free_cost(row))
                    and previous["wofAccelerationApplied"]=="1" and dt is not None and 0<dt<=.15):
                axis = previous["dir"]
                totals[axis]+=paid
                seconds[axis]+=dt
            else:
                unpaired+=paid
        previous=row
    by_axis = {k:dict(recorded=totals[k],game_seconds=v,per_game_second=totals[k]/v)
               for k,v in seconds.items()}
    return dict(known_rows=known, immediate_observations=receipts,
                immediate_mismatches=mismatches if receipts else None, recorded_total=total if known else None, unpaired=unpaired if known else None,
                by_prior_direction=by_axis if known else None, possible_overlap=dict(overlap) if known else None,
                decisions=histogram(rows,"apDrainOwner"), confirmed_double_debit=None)


def loop_evidence(path, rows):
    """Only consume log lines belonging to the selected CSV launch."""
    tag={"E4.1c":"E41c","E4.1d":"E41d","E4.2":"E42","E4.2a":"E42","E4.3":"E42","E4.3a":"E42","E4.3b":"E42","E4.3c":"E42","E4.3d":"E42","E4.3e":"E42","E4.3f":"E42","E4.3g":"E42","E4.3h":"E42","E4.5":"E42","E4.5a":"E42","E4.6":"E42","E4.6a":"E42","E4.6b":"E42","E4.7":"E42","E4.7a":"E42","E5":"E42","E5a":"E42","E5b":"E42","E5c":"E42","E5d":"E42","E5e":"E42","E5f":"E42","E5g":"E42","E5h":"E42","E6.2":"E42","E6.2a":"E42","E6.3":"E42","E6.4":"E42","E6.4a":"E42","E6.5":"E42","E6.6":"E42","E6.6a":"E42","E6.7":"E42","E6.7a":"E42","E6.7b":"E42","E6.8":"E42","E7.0":"E42","E7.1":"E42","E7.2":"E42","E7.3":"E42","E7.4":"E42","E7.5":"E42","E8.0":"E42"}.get(rows[0].get("releaseTag"))
    if tag is None:
        return None
    sid=rows[0]["session"]
    log=path.with_name("WOF-"+sid+".log")
    if not log.is_file():
        return None
    registrations=set()
    ticks=set()
    refused=set()
    blockers=Counter()
    total=wrong=background=0
    with log.open(encoding="utf-8-sig",errors="replace") as source:
        for line in source:
            if f"[{sid}] {tag} " not in line:
                continue
            if m:=re.search(r"registered source=MainLoopTail mainTid=(\d+)",line):
                registrations.add(m[1])
            elif m:=re.search(r"loop first active tick tid=(\d+)",line):
                ticks.add(m[1])
            elif m:=re.search(r"loop refused tid=(\d+)",line):
                refused.add(m[1])
            elif m:=re.search(r"dispatch disabled reason=(\w+)",line):
                blockers[m[1]]+=1
            elif m:=re.search(r"ticks=(\d+) wrongTid=(\d+) background=(\d+)",line):
                total=max(total,int(m[1]))
                wrong=max(wrong,int(m[2]))
                background=max(background,int(m[3]))
    sent=[r.get("animationTaskThread") for r in rows if r.get("animationDispatchExecuted")=="1"]
    return dict(registered_threads=sorted(registrations),active_threads=sorted(ticks),
                rejected_threads=sorted(refused),install_failures=dict(blockers),
                ticks_at_receipt=total or None,wrong_thread_ticks=wrong if total else None,
                background_ticks_with_pending_mail=background if total else None,
                delivered_on_verified_thread=(len(registrations)==1 and ticks==registrations and
                   all(tid in registrations for tid in sent)) if sent and registrations and ticks else None)


def analyze(path):
    path=locate(path)
    rows=load(path)
    anim = animation(rows)
    ap = action_points(rows)
    camera = (anim["fallback"] or {}).get("cameraEnabled",0)
    decisions = ap["decisions"] or {}
    findings=[]
    pump=loop_evidence(path,rows)
    anim["main_loop"]=pump
    if pump and pump["install_failures"]:
        findings.append("Main loop unavailable. Inspect install_failures. Movement remains independent.")
    if pump and pump["registered_threads"] and not pump["active_threads"]:
        findings.append("Main loop registered. No verified active tick in this log.")
    if pump and pump["delivered_on_verified_thread"] is False:
        findings.append("Dispatch thread disagrees with the main loop evidence.")
    if (anim["rejection_reasons"] or {}).get("TaskThreadMismatch"):
        findings.append("Deferred callback ran on a different thread. No Graph call for those attempts.")
    if (anim["failure"] or {}).get("entryUnsafe"):
        findings.append("Legacy entryUnsafe was logged before dispatch. No per-check masks were recorded.")
    if (anim["rejection_reasons"] or {}).get("InvalidThread"):
        findings.append("Entry stopped at the input vs task thread check before provider lookup.")
    if anim["rejection_reasons"]:
        findings.append("Pre-dispatch checks failed. Review failed_checks, provider and masks per attempt.")
    if camera and anim["request_counts"]["animationEnterRequested"]==0:
        findings.append("No entry requests. Sprint camera guard active. Check MWB ThirdPersonSprintFOV and effective MWB_Custom.ini.")
    if decisions.get("bindingsUnavailable")==len(rows):
        findings.append("No AP provider. Check APBindings and E4 AP provider in the matching WOF log.")
    if ap["immediate_mismatches"]:
        findings.append("Immediate AP deltas differ from recorded debit. Review individual frames.")
    if (ap["possible_overlap"] or {}).get("god_mode"):
        findings.append("WOF AP debit during confirmed god mode. See violation_frames.god_mode_debit.")
    if (ap["possible_overlap"] or {}).get("free_cost"):
        findings.append("WOF AP debit during an explicit free-cost decision. See violation_frames.free_cost_debit.")
    rises=[]
    for a,b in zip(rows,rows[1:]):
        if not (connected(a,b) and a["vanilla"]=="0" and b["vanilla"]=="1" and
                b["dir"]=="F" and b["sprint"]=="1"):
            continue
        protected=b["external"]=="1" or b.get("externalAnimationState")=="1" or b["reason"]=="external"
        context="outsideThirdPerson" if b["camera"]!="3P" else ("external" if protected else ("ordinary" if b["reason"]=="none" else "other"))
        rises.append(dict(frame=b["frame"],timestamp=b["timestamp"],context=context,
                          guard=b.get("guard"),ap=number(b,"ap"),reason=b["reason"],
                          animation_driven=b.get("externalAnimationState")))
    vanilla_rises=len(rises)
    rise_contexts=dict(Counter(r["context"] for r in rises))
    return dict(findings=findings,release=rows[0].get("releaseTag"),vanilla_forward_rises=vanilla_rises,
                vanilla_rise_contexts=rise_contexts,vanilla_rise_events=rises,
                ap_verification=analyze_ap(rows),session=rows[0]["session"],version=rows[0]["pluginVersion"],mode=rows[0]["forwardMode"],
                animation_mode=rows[0].get("animationMode"),through=rows[-1]["timestamp"],
                recorded_rows=len(rows), discontinuities=sum(not connected(a,b) for a,b in zip(rows,rows[1:])),
                animation=anim, combat=combat(rows), ap=ap)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source",nargs="?",type=Path,default=location())
    parser.add_argument("--json",action="store_true")
    args=parser.parse_args()
    try:
        d=analyze(args.source)
        if args.json:
            print(json.dumps(d,indent=2,allow_nan=False))
        else:
            print(d["session"],d["version"],d["mode"],d["recorded_rows"],"recorded rows")
            for finding in d["findings"]:
                print(finding)
            print("Release",d["release"],"observed vanilla F rises",d["vanilla_forward_rises"],d["vanilla_rise_contexts"])
            coupling=d["animation"]["coupling"]
            if coupling:
                summary={k:v for k,v in coupling.items() if k!="entries" and not k.endswith("_intervals")}
                for k in ("shift_off_intervals","neutral_intervals"):
                    intervals=coupling[k]
                    summary[k]=len(intervals) if intervals is not None else None
                print("Animation sequence",json.dumps(summary))
            for section in ("animation","combat","ap","ap_verification"):
                print(section,json.dumps({k:v for k,v in d[section].items() if k not in ("requests","events","cases","block_trials","coupling")}))
            print("null = unavailable. Recorded bursts only. Pose, bullet and AP attribution require separate evidence.")
        return 0
    except (ValueError, OSError, csv.Error, OverflowError) as exc:
        print("E4 analysis failed",exc,file=sys.stderr)
        return 2


if __name__=="__main__":
    sys.exit(main())
