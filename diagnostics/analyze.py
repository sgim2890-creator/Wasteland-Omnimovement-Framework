"""Inspect one WOF session using the position samples as an independent speed source."""

import argparse
import csv
import json
import math
import os
import re
from statistics import median, pstdev
import sys
from collections import Counter
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path


DIRECTIONS = ("F", "B", "L", "R", "FL", "FR", "BL", "BR")
FIELDS = set("""
session ms frame prevFrame camera yaw pitch actorYaw forward right sprint vanilla state dir
desiredX desiredY appliedX appliedY x y z vx vy speed actualDeg errorDeg baseline ratio ap
ground weapon animation zk external reason backend failure level intervalMs segment
virtualSprint effectiveSprint originalSpeed requestedSpeed appliedSpeed experiment gunState weaponForm
""".split())
SESSION = re.compile(r"WOF-(\d{8}-\d{6}-\d{3}-\d+)\.(log|csv)$")
COUNTERS = ("inputCalls", "filterCalls", "playerCalls", "writeCalls", "tableCalls",
            "wrongCalls", "staleCalls")
PROBES = ("BackProbe", "BackTable", "BackRequest")
E1_AXES = {"B": (-1, 0), "L": (0, -1), "R": (0, 1), "F": (1, 0)}
E1_DIRECTIONS = ("B", "L", "R")
E2_FIELDS = {"owner", "overlapBlocked", "e2Stage", "source", "writeCalls", "callback",
             "prevApplied", "run", "referenceCap"}
E3_FIELDS = {"activePreset", "inertiaState", "inertiaEnabled", "releaseStartMs", "releaseSeconds",
             "plannedSpeed", "baseSpeed", "boostFraction", "wofAccelerationApplied"}
SETTLE_MS = 500
REQUIRED_MS = 2000


def session_dir():
    docs = Path.home() / "Documents"
    if os.name == "nt":
        import ctypes
        path = ctypes.create_unicode_buffer(260)
        if ctypes.windll.shell32.SHGetFolderPathW(None, 5, None, 0, path) == 0:
            docs = Path(path.value)
    return docs / "My Games" / "Fallout4" / "F4SE" / "WOF"


def locate(path, *, allow_log=False):
    """A log-only latest launch must never silently select an older CSV."""
    if path.is_dir():
        files = [f for f in path.iterdir() if SESSION.fullmatch(f.name) and f.is_file()]
        if not files:
            raise ValueError(f"세션 파일 없음 — {path}")
        newest = max(f.stem.rsplit("-", 1)[0] for f in files)
        stems = {f.stem for f in files if f.stem.rsplit("-", 1)[0] == newest}
        if len(stems) != 1:
            raise ValueError("동일 시각에 여러 세션이 있습니다. CSV를 직접 지정하세요.")
        path = path / (stems.pop() + ".csv")
    if path.suffix.lower() == ".log":
        path = path.with_suffix(".csv")
    if (allow_log and SESSION.fullmatch(path.name) and path.with_suffix(".log").is_file()):
        # The CSV may be absent (disabled) or have only a header (early failure).
        return path
    if not path.is_file() or path.suffix.lower() != ".csv":
        raise ValueError(f"선택한 세션의 CSV 없음 — {path} (EnableMovementCSV=1 필요)")
    return path


def f4se_launch(log, sid):
    """The F4SE initialize line holds a Windows FILETIME. Never pair by mtime alone."""
    if not log.is_file():
        return None
    try:
        with log.open(encoding="utf-8-sig", errors="replace") as stream:
            header = re.match(r"F4SE runtime: initialize \(version = ([\d.]+) "
                              r"([A-Fa-f0-9]{8}) ([A-Fa-f0-9]{16}),", stream.readline())
            if not header:
                return dict(match="unknown_header")
            launch = datetime.fromtimestamp((int(header[3], 16) - 116444736000000000) / 1e7)
            wof = datetime.strptime(sid.rsplit("-", 1)[0], "%Y%m%d-%H%M%S-%f")
            delay = (wof - launch).total_seconds()
            result = dict(launch=launch.isoformat(timespec="milliseconds"), delay_s=round(delay, 3))
            # A second launch without WOF can leave stale WOF session files behind.
            # With no shared PID in f4se.log, even a close match is only a candidate.
            if delay < 0 or delay > 180:
                return dict(**result, match="newer_launch" if delay < 0 else "outside_window")
            plugin = next((line.strip() for line in stream if line.startswith(
                "plugin WastelandOmnimovement.dll (") and " loaded correctly " in line), None)
            return dict(**result, match="clock_candidate", f4se=header[1], runtime=header[2],
                        loaded_message=plugin)
    except (OSError, ValueError, OverflowError):
        return dict(match="unreadable")


def journal(path):
    """Only interpret the journal paired with this exact session, including launch failures."""
    match = SESSION.fullmatch(path.name)
    log = path.with_suffix(".log")
    if not match or not log.is_file():
        return None
    sid = match[1]
    startup = []
    last = None
    try:
        with log.open(encoding="utf-8-sig") as f:
            for n, line in enumerate(f, 1):
                if not line.strip():
                    continue
                stamp, _, message = line.rstrip().partition(f" [{sid}] ")
                if not message or not re.fullmatch(r"\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}\.\d{3}", stamp):
                    raise ValueError(f"WOF 로그 형식 또는 세션 불일치 — {log.name} 행 {n}")
                if "frame=" in message:
                    last = message
                elif len(startup) < 40:
                    startup.append(message)
    except PermissionError as exc:
        raise ValueError(f"{log.name} 접근 불가. 게임이 실행 중이면 종료 후 다시 분석하세요.") from exc
    if not startup and not last:
        raise ValueError(f"WOF 로그가 비어 있습니다 — {log.name}")
    return dict(session=sid, startup=startup, last_sample=last,
                f4se=f4se_launch(path.parent.parent / "f4se.log", sid))


def show_journal(info, has_samples):
    if info:
        print("WOF 세션", info["session"])
        if info["f4se"]:
            print("F4SE 실행 시각 대조", info["f4se"])
            if info["f4se"]["match"] == "newer_launch":
                print("주의. F4SE가 이 WOF 세션 뒤에 다시 실행되었습니다. 아래 기록은 이전 실행입니다.")
        for line in info["startup"]:
            print(" ", line)
        if info["last_sample"]:
            print("마지막 상태 기록", info["last_sample"])
    if not has_samples:
        print("이 세션의 CSV 표본이 없습니다. 입력·속도·ZK 연동을 판정할 수 없습니다.")
        print("시작 로그에서 초기화 실패와 EnableMovementCSV 설정을 확인하세요.")


def finite(*values):
    return all(math.isfinite(v) for v in values)


def angle_diff(a, b):
    return abs(math.degrees(math.remainder(a - b, math.tau)))


@dataclass
class Sample:
    row: dict

    def __post_init__(self):
        r = self.row
        self.ms = float(r["ms"])
        self.frame = int(r["frame"])
        self.prev = int(r["prevFrame"])
        self.interval = int(r["intervalMs"])
        self.segment = int(r["segment"])
        if not finite(self.ms) or self.ms < 0 or self.frame < 0 or self.interval <= 0:
            raise ValueError("시간 또는 프레임 오류")
        self.x, self.y, self.z, self.yaw, self.f, self.r, self.ap = (
            float(r[k]) for k in ("x", "y", "z", "yaw", "forward", "right", "ap")
        )
        self.god_mode = r.get("godMode") == "1"
        self.ap_depleted = math.isfinite(self.ap) and (self.ap < 0 or self.ap == 0 and not self.god_mode)
        self.ap_invalid = self.god_mode and not math.isfinite(self.ap)
        self.god_mode_debit = (self.god_mode and r.get("wofAPDrained") not in (None,"","Unknown")
                               and float(r["wofAPDrained"]) > 0)
        self.level = int(r["level"])
        self.direction = r["dir"]
        self.weapon = r["weapon"]
        form = r["weaponForm"]
        if not re.fullmatch(r"(?:0[xX])?[a-fA-F0-9]{1,8}", form):
            raise ValueError("weaponForm은 16진수 또는 0이어야 합니다")
        self.weapon_form = f"{int(form, 16):08X}"
        self.gun_state = int(r["gunState"])
        self.vanilla = r["vanilla"] == "1"
        self.virtual = r["virtualSprint"] == "1"
        self.effective = r["effectiveSprint"] == "1"
        self.request = self.vanilla or self.virtual or self.effective or r["sprint"] == "1"
        self.probe = r["backend"] in PROBES
        self.e1 = r["backend"] == "E1"
        self.e2 = r["backend"] == "E2"
        self.e35 = self.e2 and r.get("pluginVersion") in ("0.2.5","0.2.6","0.2.7","0.2.8","0.2.9","0.3.0","0.3.1","0.3.2","0.3.3","0.3.5","0.3.6","0.3.7","0.3.7.1","0.4.0","0.4.0.1","0.4.0.2","0.4.0.3","0.4.0.4","0.4.0.5","0.4.0.6","0.4.0.7","0.4.0.8","0.6.2.0","0.6.2.1","0.6.3.0","0.6.4.0","0.6.4.1","0.6.5.0","0.6.6.0","0.6.6.1","0.6.7.0","0.6.7.1","0.6.7.2","0.6.8.0","0.7.0.0","0.7.1.0","0.7.1.1","0.7.2.0","0.7.3.0","0.7.4.0","0.7.4.1","0.7.5.0","1.0.0.1")
        self.e3 = self.e35 or (self.e2 and r.get("pluginVersion") == "0.2.0")
        self.full = self.e35 and r.get("forwardMode") == "FullWOFForward"
        self.phase = r.get("inertiaState") if self.e3 else None
        self.transient = self.phase in ("Entry", "Turn", "Release")
        self.release = False
        self.epoch = r.get("epochId")
        self.multiplier = None
        self.trial = None
        self.applied = r["state"] in ("OmniSprinting", "VirtualSprint", "E1", "E2", *PROBES) and self.level >= 4
        if self.e3:
            if (E3_FIELDS - r.keys() or not r.get("activePreset") or not self.phase or
                    r["inertiaEnabled"] not in ("0","1")):
                raise ValueError("E3 프리셋·관성 상태 열 누락 또는 오류")
            if self.phase == "Release" and self.applied:
                start, duration = float(r["releaseStartMs"]), float(r["releaseSeconds"])*1000
                self.release = (r["inertiaEnabled"] == "1" and r["sprint"] == "0"
                                and r["activePreset"] != "Legacy"
                                and 0 <= start <= self.ms and self.ms-start < duration <= 1000
                                and r["camera"] == "3P" and r["ground"] == "1"
                                and r["external"] == "0" and r["reason"] == "none"
                                and self.direction in DIRECTIONS and (self.direction != "F" or self.full))
        self.hybrid_error = ((self.virtual or r["state"] == "VirtualSprint") and
                             (self.vanilla or r["sprint"] != "1" or r["backend"] != "Hybrid"))
        self.key = (self.segment, self.weapon, self.weapon_form, self.direction, self.request, self.vanilla,
                    self.virtual, self.effective, r["backend"], r["experiment"])
        if self.probe or self.e1 or self.e2:
            self.key += (self.gun_state, r.get("run"), r["sprint"], self.applied)
        if self.e2:
            if E2_FIELDS - r.keys() or r["e2Stage"] not in ("A", "AB"):
                raise ValueError("E2 CSV 헤더 또는 실험 단계 오류")
            if r.get("speedMultiplier"):
                self.multiplier = float(r["speedMultiplier"])
                if not math.isfinite(self.multiplier) or self.multiplier <= 0:
                    raise ValueError("speedMultiplier 오류")
            self.key += (r["owner"], r["source"], r["e2Stage"], r.get("inCombat"),
                         self.epoch, self.multiplier)

    def event(self):
        return {k: self.row[k] for k in ("ms", "frame", "dir", "forward", "right", "yaw",
                "actorYaw", "sprint", "vanilla", "state", "virtualSprint", "effectiveSprint",
                "backend", "failure", "reason", "animation", "external", "camera", "level",
                "originalSpeed", "requestedSpeed", "appliedSpeed", "speed", "actualDeg",
                "x", "y", "z", "ap", "godMode", "weapon", "gunState", "weaponForm", "zk", "ground", "prevFrame",
                "callback", "run", "guard", "buttons", "flags", "actions", "inCombat",
                "filterSpeed", "backCap", "backReference",
                "controllerSpeed", "referenceCap", "owner", "overlapBlocked", "e2Stage", "source",
                "pluginVersion", "speedMultiplier", "measurementValidity", "exclusionReason", "epochId",
                "request", "resumeAttempt", "returnSource", "slopeStatus", "collisionStatus",
                "restoreStatus", "toggled", "activePreset", "inertiaState", "inertiaCancelReason",
                "movementOwner", "runtimeBaselineValid", "validationBaselineValid", *COUNTERS) if k in self.row}

    def invalid(self):
        r = self.row
        if r["camera"] != "3P":
            return "camera"
        if r["external"] != "0" or r["ground"] != "1":
            return "external_or_ground"
        if r["reason"] != "none":
            return "suspended"
        if self.direction not in DIRECTIONS or not finite(self.x, self.y, self.z, self.yaw, self.f, self.r):
            return "no_input_or_position"
        if max(abs(self.f), abs(self.r)) < 1e-5 or r["vanilla"] not in ("0", "1"):
            return "no_vector_or_sprint_state"
        if self.probe and self.direction == "B" and (self.f > -.95 or abs(self.r) > .05):
            return "not_straight_back"
        if self.e1:
            if self.direction not in E1_AXES:
                return "not_cardinal"
            f, right = E1_AXES[self.direction]
            if abs(self.f - f) > .050001 or abs(self.r - right) > .050001:
                return "partial_axis"
            if any(r[k] not in ("0", "1") for k in ("sprint", "virtualSprint", "effectiveSprint")):
                return "unknown_sprint"
        if self.e2:
            if r.get("slopeStatus", "").lower() in ("slope", "steep", "detected", "1"):
                return "known_slope"
            if r.get("collisionStatus", "").lower() in ("collision", "blocked", "detected", "1"):
                return "known_collision"
            f = int("F" in self.direction) - int("B" in self.direction)
            right = int("R" in self.direction) - int("L" in self.direction)
            # The engine can normalize full digital diagonals before capture.
            # Preserve the full-stick requirement and reject mixed/partial axes.
            scales = (1., math.sqrt(.5)) if f and right else (1.,)
            if math.hypot(self.f, self.r) < .95 or not any(
                    abs(self.f - f*scale) <= .050001 and abs(self.r - right*scale) <= .050001
                    for scale in scales):
                return "partial_axis"
            if any(r[k] not in ("0", "1") for k in
                   ("sprint", "virtualSprint", "effectiveSprint", "overlapBlocked")):
                return "unknown_state"
            if e2_conflict(self):
                return "ownership_conflict"
            if r["failure"] != "none":
                return r["failure"]
        if not self.request and r["sprint"] not in ("0", "1"):
            return "unknown_sprint"
        return None


def interrupted(start, prev, cur):
    if cur.prev != prev.frame or cur.ms - prev.ms > 2.5 * prev.interval:
        return "gap"
    if cur.e2 and cur.epoch != prev.epoch:
        return "epoch_change"
    if cur.key != prev.key:
        return "transition"
    if angle_diff(start.yaw, cur.yaw) > 1.0:
        return "camera_turn"
    if abs(cur.z - start.z) > 0.25:
        return "z_change"
    return None


def probe_link(a, b):
    # The command is recorded at a, the resulting position at b. The table probe
    # writes a speed query result and may operate even when no damper filter runs.
    backend = a.row["backend"]
    speed = float(a.row["appliedSpeed"])
    if (a.row["state"] != backend or not a.applied or b.row.get("prevApplied") != "1"
            or b.level < 5 or not math.isfinite(speed) or speed <= 0):
        return False
    if backend == "BackTable":
        return int(b.row.get("tableCalls", 0)) > int(a.row.get("tableCalls", 0)) > 0
    return a.row.get("callback") == "1"


def e1_window(samples, post):
    first = post[0]
    def excursion(field):
        values = [float(s.row[field]) for s in post]
        return max(angle_diff(values[0], value) for value in values) if finite(*values) else None
    # Write counters count calls, not samples. For a held interval we require
    # a new output between every pair of observations and prior-frame linkage.
    counters = [int(s.row["writeCalls"]) for s in post if "writeCalls" in s.row]
    known = len(counters) == len(post)
    idle = known and counters[0] == counters[-1] and all(
        not s.applied and not math.isfinite(float(s.row["appliedSpeed"])) for s in post)
    linked = known and all(
        probe_link(a, b) and y > x and math.isfinite(float(a.row["requestedSpeed"]))
        and float(a.row["requestedSpeed"]) > 0
        for a, b, x, y in zip(post, post[1:], counters, counters[1:]))
    kind = "unverified"
    if not first.virtual and first.effective == first.vanilla:
        if first.direction == "F" and first.vanilla and idle:
            kind = "forward"
        elif first.direction in E1_DIRECTIONS and not first.vanilla:
            if first.row["sprint"] == "1" and linked:
                kind = "applied"
            elif not first.request and idle and all(s.row["state"] == "Running" for s in post):
                kind = "ordinary"
    return dict(kind=kind, first_frame=samples[0].frame, camera_yaw_deg=excursion("yaw"),
                actor_yaw_deg=excursion("actorYaw"), writes_linked=linked, writes_idle=idle)


def side_command(row):
    if not row.get("controllerSpeed") or not row.get("referenceCap"):
        return "unknown"
    raw, cap, target, applied = (float(row[k]) for k in (
        "controllerSpeed", "referenceCap", "requestedSpeed", "appliedSpeed"))
    if not finite(raw, target, applied) or raw <= 0 or row.get("run") != "1":
        return "invalid"
    calibrated = math.isfinite(cap) and cap > 0
    expected = min(raw * 1.5, cap) if calibrated else raw * 1.25
    if expected <= raw or not all(math.isclose(v, expected, rel_tol=1e-5) for v in (target, applied)):
        return "mismatch"
    return "calibrated" if calibrated else "fallback"


def e2_conflict(s):
    r = s.row
    unified = s.e35 and s.applied and r["sprint"]=="1"
    if s.virtual or s.effective != (s.vanilla or unified):
        return True
    if s.e35 and ((r.get("forwardControl")=="1") != (s.applied and s.direction=="F")
                  or (r.get("forwardMode")=="Observation" and s.applied)):
        return True
    if s.applied:
        return (s.vanilla or r["owner"] != "E2" or r["state"] != "E2" or
                (r["sprint"] != "1" and not s.release) or r["run"] != "1" or s.direction not in DIRECTIONS or
                (s.phase == "Release" and not s.release) or
                (s.direction == "F" and not s.full) or r["overlapBlocked"] == "1" or
                (r["e2Stage"] == "A" and s.direction in ("FL", "FR")))
    return (r["owner"] != ("Vanilla" if s.vanilla else "None") or
            (s.vanilla and r["source"] != "vanilla") or
            r["state"] == "E2" or math.isfinite(float(r["appliedSpeed"])))


def forward_reference_check(post, speeds, intervals):
    """Certify XY stationarity independently from the runtime HUD and command."""
    if post[0].weapon == "3" and post[0].weapon_form == "00000000":
        return "unknown_weapon"
    if any(s.row.get("run") != "1" or s.row.get("callback") != "1" for s in post):
        return "unconfirmed_run"
    if any(not .005 <= dt <= .125001 for dt in intervals):
        return "sample_interval"
    if any(v <= 0 or not math.isfinite(v) for v in speeds):
        return "no_displacement"
    # Use every interval. Divide the entire post-settle span into equal
    # blocks as close to 250 ms as possible, with no discarded tail.
    total = sum(intervals)
    n = max(8, round(total / .25))
    block = total / n
    distances = [0.] * n
    i = 0
    t = 0.
    for v, dt in zip(speeds, intervals):
        end = t + dt
        while i < n - 1 and end >= (i+1)*block:
            split = (i+1)*block
            distances[i] += (split-t)*v
            t = split
            i += 1
        distances[i] += (end-t)*v
        t = end
    middle = median(distances)
    if min(distances) < .9*middle or max(distances) > 1.1*middle:
        return "unstable_speed"
    return None


def e2_window(samples, post):
    check = e1_window(samples, post)
    first = post[0]
    held = first.row["sprint"] == "1"
    kind = "unverified"
    if check["writes_idle"]:
        if first.vanilla and first.direction in ("F", "FL", "FR"):
            kind = "vanilla" if held else "vanilla_toggle"
        elif not first.request and all(s.row["state"] == "Running" for s in post):
            kind = "ordinary"
    elif check["writes_linked"] and first.applied:
        kind = "applied"
    # Derive target from mapped input and yaw. Command components may be absent
    # when the vanilla sprint owns motion, but its direction can still be tested.
    speeds, intervals, errors = [], [], []
    target_x = target_y = forward = right = 0.
    for a, b in zip(post, post[1:]):
        dt = (b.ms - a.ms) / 1000
        dx, dy = b.x - a.x, b.y - a.y
        speeds.append(math.hypot(dx, dy) / dt)
        intervals.append(dt)
        heading = a.yaw + math.atan2(a.r, a.f)
        if dx or dy:
            errors.append(angle_diff(math.atan2(dx, dy), heading))
        target_x += dt * math.sin(heading)
        target_y += dt * math.cos(heading)
        forward += dx * math.sin(a.yaw) + dy * math.cos(a.yaw)
        right += dx * math.cos(a.yaw) - dy * math.sin(a.yaw)
    seconds = (post[-1].ms - first.ms) / 1000
    norm = math.hypot(target_x, target_y)
    if first.direction == "F" and (first.vanilla or first.applied):
        check["reference_exclusion"] = forward_reference_check(post, speeds, intervals)
    check.update(kind=kind if norm > 0 else "unverified", owner=first.row["owner"], source=first.row["source"],
                 trial_id=first.trial, epoch_id=first.epoch, speed_multiplier=first.multiplier,
                 measurement_validity=Counter(s.row.get("measurementValidity","unknown") for s in post),
                 _errors=errors, _intervals=intervals, error_p95_deg=p95(errors),
                 desired_deg=math.degrees(math.atan2(target_x, target_y)) if norm else None,
                 median=median(speeds), _speeds=speeds,
                 target_unit_x=target_x/norm if norm else None,
                 target_unit_y=target_y/norm if norm else None,
                 vx=(post[-1].x-first.x)/seconds, vy=(post[-1].y-first.y)/seconds,
                 forward_speed=forward/seconds, right_speed=right/seconds)
    return check


def measure(samples):
    # Drop full intervals touching the initial half-second. No interpolation over gaps.
    post = [s for s in samples if s.ms - samples[0].ms >= SETTLE_MS]
    if not post or post[-1].ms - post[0].ms < REQUIRED_MS:
        return None
    first, last = post[0], post[-1]
    elapsed = (last.ms - first.ms) / 1000
    distance = error_time = peak = 0.0
    stationary = False
    for a, b in zip(post, post[1:]):
        # At b we observe the result of a. Never read WOF's velocity or ratio here.
        dx, dy = b.x - a.x, b.y - a.y
        dt = (b.ms - a.ms) / 1000
        length = math.hypot(dx, dy)
        distance += length
        peak = max(peak, length / dt)
        if length < 1e-6:
            stationary = True
        else:
            desired = a.yaw + math.atan2(a.r, a.f)
            error_time += dt * angle_diff(math.atan2(dx, dy), desired)
    if not finite(distance, peak, error_time):
        raise ValueError("좌표 변화량 범위 초과")
    ok_ap = all(math.isfinite(s.ap) for s in post)
    errors = sorted({s.row["failure"] for s in post} - {"none"})
    def mean_command(key):
        if key not in first.row:
            return None
        values = [float(s.row[key]) for s in post[:-1]]
        return sum(values) / len(values) if finite(*values) else None
    dx, dy = last.x - first.x, last.y - first.y
    return dict(weapon=first.weapon, direction=first.direction, sprint=first.request,
                **({"e1": e1_window(samples, post)} if first.e1 else {}),
                **({"e2": e2_window(samples, post)} if first.e2 else {}),
                back_probe=first.probe, run=first.row.get("run"),
                probe_linked=(first.probe and all(probe_link(a, b) for a, b in zip(post, post[1:]))),
                weapon_form=first.weapon_form, gun_states=sorted({s.gun_state for s in post}),
                relaxed_candidate=all(s.weapon == "3" and s.gun_state == 1 for s in post),
                hybrid_error=any(s.hybrid_error for s in post),
                vanilla=first.vanilla, start_ms=first.ms, end_ms=last.ms, seconds=elapsed,
                virtual=first.virtual, effective=first.effective, experiment=first.row["experiment"],
                speed=distance / elapsed, peak=peak, stationary=stationary,
                original=mean_command("originalSpeed"), requested=mean_command("requestedSpeed"),
                filter_speed=mean_command("filterSpeed"), back_cap=mean_command("backCap"),
                controller_speed=mean_command("controllerSpeed"), learned_back=mean_command("backReference"),
                engine_applied=mean_command("appliedSpeed"), delta=[dx, dy, last.z - first.z],
                actual_deg=math.degrees(math.atan2(dx, dy)) if dx or dy else None,
                begin=first.event(), end=last.event(),
                animations=sorted({s.row["animation"] for s in post}),
                error_deg=None if stationary else error_time / elapsed,
                ap_per_s=(first.ap - last.ap) / elapsed if ok_ap else None,
                any_applied=any(s.applied for s in post[:-1]),
                applied=all(s.applied for s in post[:-1]), failures=errors,
                observed=all(s.level >= 5 for s in post[1:]),
                backend=sorted({s.row["backend"] for s in post}))


def weighted_speed(windows):
    if not windows:
        return None
    return sum(w["speed"] * w["seconds"] for w in windows) / sum(w["seconds"] for w in windows)


def e1_key(window):
    return (window["weapon"], window["weapon_form"], window["gun_states"][0], window["run"])


def e1_releases(samples, ordinary, backend="e1"):
    # A press and release can happen between CSV rows. Start the counter comparison
    # at the first unheld row, never blame a write during the preceding held span.
    results = []
    by_frame = {w[backend]["first_frame"]: w for w in ordinary}
    def adjacent(a, b):
        return (a.frame == b.prev and b.ms - a.ms <= 2.5 * a.interval
                and not (a.god_mode or b.god_mode)
                and (backend != "e2" or a.epoch == b.epoch))
    for i in range(1, len(samples)):
        prev, row = samples[i-1:i+1]
        if prev.god_mode or row.god_mode:
            continue
        if not (prev.applied and prev.row["sprint"] == "1" and row.row["sprint"] == "0"):
            continue
        item = dict(direction=prev.direction, frame=row.frame, ms=row.ms, stopped=None,
                    checked_ms=0, recovery_speed=None, recovery_ratio=None)
        if backend == "e2":
            item.update(weapon=prev.weapon, weapon_form=prev.weapon_form, epoch_id=prev.epoch)
        results.append(item)
        if not adjacent(prev, row):
            continue
        # An E3 taper is legal only on the same held axis, in one bounded
        # period starting at the release. A restart while unheld is a leak.
        tail = row
        first_idle = None
        leak = False
        release_start = row.row.get("releaseStartMs")
        taper = 0
        for j in range(i, len(samples)):
            cur = samples[j]
            if cur.row["sprint"] != "0" or (j > i and not adjacent(tail, cur)):
                break
            tail = cur
            if (not first_idle and cur.release and cur.direction == prev.direction and
                    cur.row["releaseStartMs"] == release_start and
                    (cur.weapon, cur.weapon_form) == (prev.weapon, prev.weapon_form)):
                taper += 1
                continue
            first_idle = first_idle or cur
            leak |= cur.applied or math.isfinite(float(cur.row["appliedSpeed"]))
        if prev.e3:
            item.update(taper_samples=taper, first_idle_frame=first_idle.frame if first_idle else None)
        item["checked_ms"] = tail.ms - row.ms
        if leak:
            item["stopped"] = False
        elif first_idle and tail is not first_idle and "writeCalls" in row.row:
            item["stopped"] = first_idle.row["writeCalls"] == tail.row["writeCalls"]
        w = by_frame.get(first_idle.frame) if first_idle else None
        if (w and item["stopped"] and prev.direction == row.direction and
                (prev.weapon, prev.weapon_form, prev.gun_state, prev.row.get("run")) == e1_key(w)):
            item["recovery_speed"] = w["speed"]
            # A return interval cannot serve as its own independent baseline.
            base = weighted_speed([v for v in ordinary if v["direction"] == prev.direction
                                   and e1_key(v) == e1_key(w) and v["end_ms"] < prev.ms
                                   and (backend != "e2" or v["e2"]["epoch_id"] == prev.epoch)])
            if base:
                item["recovery_ratio"] = w["speed"] / base
    return results


def compare_e1(windows, samples):
    classes = {"ordinary": [], "forward": [], "applied": []}
    for w in windows:
        check = w["e1"]
        kind = check["kind"]
        # A failed direction test must remain visible on an applied window.
        if (kind not in classes or w["failures"] or w["error_deg"] is None or
                (kind != "applied" and w["error_deg"] > 5)):
            check["kind"] = "unverified"
        else:
            classes[kind].append(w)
    groups = []
    for key in dict.fromkeys(e1_key(w) for w in windows if w["direction"] in E1_DIRECTIONS):
        forward = weighted_speed([w for w in classes["forward"] if e1_key(w)[:2] == key[:2]])
        directions = {}
        for d in E1_DIRECTIONS:
            def select(kind):
                return [w for w in classes[kind] if e1_key(w) == key and w["direction"] == d]
            ordinary, applied = select("ordinary"), select("applied")
            normal, speed = weighted_speed(ordinary), weighted_speed(applied)
            duration = sum(w["seconds"] for w in applied)
            def peak(field):
                values = [w["e1"][field] for w in applied]
                return max(values) if values and None not in values else None
            directions[d] = dict(ordinary_speed=normal, applied_speed=speed,
                ordinary_windows=len(ordinary), applied_windows=len(applied),
                ordinary_ratio=speed / normal if normal and speed is not None else None,
                forward_ratio=speed / forward if forward and speed is not None else None,
                error_deg=sum(w["seconds"]*w["error_deg"] for w in applied)/duration if duration else None,
                camera_yaw_deg=peak("camera_yaw_deg"), actor_yaw_deg=peak("actor_yaw_deg"))
        groups.append(dict(weapon=key[0], weapon_form=key[1], gun_state=key[2], run=key[3],
                           forward_speed=forward, directions=directions))
    releases = e1_releases(samples, classes["ordinary"])
    side_commands = {d: Counter(side_command(s.row) for s in samples if s.applied and s.direction == d)
                     for d in ("L", "R")}
    commands = {}
    for d in E1_DIRECTIONS:
        held = [s for s in samples if s.direction == d and s.row["sprint"] == "1"]
        outcomes = Counter()
        for s in held:
            cause = next((s.row.get(k) for k in ("guard", "reason", "failure")
                          if s.row.get(k) not in (None, "", "0", "none")), None)
            outcomes[cause or ("applied" if s.applied else s.row["state"])] += 1
        commands[d] = dict(held=len(held), level5=sum(s.level >= 5 for s in held), outcomes=outcomes)
    return dict(groups=groups, releases=releases, commands=commands, side_commands=side_commands, stopped=(
        False if any(r["stopped"] is False for r in releases) else
        True if releases and all(r["stopped"] for r in releases) else None))


def e2_command(s):
    row = s.row
    if not row.get("controllerSpeed"):
        return "unknown"
    raw, cap, target, applied = (float(row[k]) for k in (
        "controllerSpeed", "referenceCap", "requestedSpeed", "appliedSpeed"))
    if s.e3 and row["inertiaEnabled"] == "1":
        planned = float(row["plannedSpeed"])
        if not finite(planned, applied, target) or not math.isclose(planned, applied, rel_tol=1e-5):
            return "mismatch"
        if s.transient:
            base, fraction = float(row["baseSpeed"]), float(row["boostFraction"])
            if not (finite(base, fraction) and 0 <= fraction <= 1 and 0 < base <= target and
                    math.isclose(base, raw, rel_tol=1e-5) and
                    math.isclose(applied, base+(target-base)*fraction, rel_tol=1e-5)):
                return "mismatch"
            # Verify the full cap separately, after checking the actual output.
            applied = target
    if math.isnan(raw) and s.direction == "B" and row["source"] == "rear":
        # The final filter may receive a rear target learned from earlier ordinary
        # runs even if there was no upstream controller callback on this frame.
        raw = float(row.get("backReference") or "nan")
        if not finite(raw, target, applied) or raw <= 0:
            return "unknown"
        expected = min(raw*1.5, cap) if cap > 0 else raw*1.5
        return ("learned_rear" if all(math.isclose(v, expected, rel_tol=1e-5)
                                     for v in (target, applied)) else "mismatch")
    if not finite(raw, target, applied) or raw <= 0:
        return "invalid"
    calibrated = math.isfinite(cap) and cap > 0
    if calibrated:
        normalized = row.get("pluginVersion") == "0.1.6" or s.e3
        if s.multiplier is None and normalized:
            return "unknown"
        if normalized and not .95 <= s.multiplier <= 1.05:
            return "invalid"
        unscaled = min(cap, raw * (1.8 if s.direction == "B" else 1.5))
        if unscaled <= raw:
            return "mismatch"
        expected = unscaled * (s.multiplier if normalized else 1.)
    else:
        expected = raw * {"B": 1.5, "BL": 1.4, "BR": 1.4}.get(s.direction, 1.25)
    if expected <= raw or not all(math.isclose(v, expected, rel_tol=1e-5) for v in (target, applied)):
        return "mismatch"
    source = "forward" if s.direction == "F" else "rear" if s.direction == "B" else "side" if s.direction in ("L", "R") else "diagonal"
    if calibrated and math.isclose(unscaled, cap, rel_tol=1e-6):
        source = "forwardLimit"
    if row["source"] != source:
        return "source_mismatch"
    return "calibrated" if calibrated else "fallback"


def p95(values):
    """Nearest-rank P95 of observed intervals, never inferred from the mean."""
    return sorted(values)[math.ceil(.95*len(values))-1] if values else None


def e2_stats(windows):
    if not windows:
        return None
    duration = sum(w["seconds"] for w in windows)
    intervals = [v for w in windows for v in w["e2"]["_speeds"]]
    errors = [v for w in windows for v in w["e2"]["_errors"]]
    return dict(windows=len(windows), trials=len({w["e2"]["trial_id"] for w in windows}),
                longest_s=max(w["seconds"] for w in windows),
                camera_yaw_max_deg=max(w["e2"]["camera_yaw_deg"] for w in windows),
                error_p95_deg=p95(errors), seconds=duration, average=weighted_speed(windows),
                median=median(intervals), peak=max(intervals),
                error_deg=sum(w["seconds"] * w["error_deg"] for w in windows) / duration,
                gun_states=sorted({state for w in windows for state in w["gun_states"]}),
                owners=Counter(w["e2"]["owner"] for w in windows))


L6_LABELS = {
    "unstable_forward": "전방 속도·무기·표본 간격 부적합",
    "ap_depleted": "AP 고갈 중 WOF 쓰기",
    "ap_invalid": "유효하지 않은 AP에서 WOF 쓰기",
    "god_mode_debit": "무적 모드에서 WOF AP 차감",
    "missing_forward": "전방 바닐라 기준 없음", "missing_ordinary": "일반 구간 없음",
    "missing_shift": "질주 구간 없음", "invalid_window": "이동 근거 부족",
    "speed_ratio": "전방 대비 95~105% 이탈", "diagonal_peak": "대각 최고 105% 초과",
    "direction_error": "방향 오차 5° 초과", "no_gain": "일반 속도 이하",
    "no_command_proof": "보정값·출처 미확인", "conflicting_owner": "제어 충돌",
    "release_missing": "해제 미관측", "release_unknown": "쓰기 중단 미확인",
    "release_write": "해제 후 쓰기", "recovery_unknown": "복귀 속도비 미확인",
    "recovery_ratio": "복귀 속도비 95~105% 이탈",
    "sustained_overspeed": "2초 이상 전방 대비 105% 초과",
    "command_mismatch": "명령 또는 출처 불일치", "excess_writes": "입력 프레임 수보다 쓰기 많음",
}


def held_bout(a, b):
    # Losing a stable window to yaw or height while a key is still held does
    # not create a new independent run. Require a new observed input bout.
    return (a.direction == b.direction and a.row["sprint"] == b.row["sprint"]
            and (a.weapon, a.weapon_form, a.epoch) == (b.weapon, b.weapon_form, b.epoch))


def excess_writes(a, b):
    return (a.epoch == b.epoch and a.frame == b.prev and
            int(b.row["writeCalls"])-int(a.row["writeCalls"]) > b.frame-a.frame)


def overspeed(windows, ref):
    if not ref or not windows:
        return None
    total = longest = 0.
    count = 0
    for w in windows:
        streak = 0.
        for speed, dt in zip(w["e2"]["_speeds"], w["e2"]["_intervals"]):
            if speed/ref > 1.05:
                count += 1
                total += dt
                streak += dt
                longest = max(streak, longest)
            else:
                streak = 0.
    return dict(intervals=count, total_s=total, longest_s=longest)


def speed_comparisons(directions, ref):
    values = {d: v["shift"]["average"] for d, v in directions.items() if v["shift"]}
    def asymmetry(a, b):
        if a not in values or b not in values:
            return None
        left, right = values[a], values[b]
        return dict(delta=left-right, pct=200*abs(left-right)/(left+right) if left+right else None)
    deviations = {d: (speed/ref-1)*100 for d, speed in values.items()} if ref else {}
    diagonals = [d for d in values if len(d)==2 and directions[d]["overspeed"]]
    return dict(directions=len(values), deviation_pct=deviations,
                max_abs_deviation_pct=max(map(abs, deviations.values()), default=None),
                stddev=pstdev(values.values()) if len(values)>1 else None,
                range=max(values.values())-min(values.values()) if len(values)>1 else None,
                left_right=asymmetry("L","R"), forward_backward=asymmetry("F","B"),
                diagonal_tested=diagonals, diagonal_overspeed=[
                    d for d in diagonals if directions[d]["overspeed"]["intervals"]] if diagonals else None)


def strict_result(stats, selected, reasons):
    # Numeric failures are distinct from missing tests and visual checks.
    bad = reasons & {"speed_ratio", "diagonal_peak", "direction_error", "no_gain",
                     "conflicting_owner", "release_write", "recovery_ratio", "sustained_overspeed",
                     "command_mismatch", "excess_writes", "ap_depleted", "ap_invalid", "god_mode_debit"}
    held = [s for s in selected if s.row["sprint"]=="1"]
    shift = stats["shift"]
    status = ("FAIL" if bad else "NOT TESTED" if not held else
              "INSUFFICIENT DATA" if reasons or not shift else "NUMERIC PASS")
    short = sum(s.applied and s.level>=5 and s.row["prevApplied"]=="1" and
                not s.invalid() for s in held)
    return dict(result=status, reasons=sorted(reasons), manual_required=True,
                observed=True if shift else None, held_samples=len(held),
                level5_samples=short,
                repeat_observed=bool(shift and shift["trials"]>=2))


def e2_level6(groups, windows, samples, releases):
    """Explain missing evidence per weapon. Even clean measurements need a visual review."""
    issues = []
    for group in groups:
        key = (group["weapon"], group["weapon_form"])
        epoch = group["epoch_id"]
        local = [w for w in windows if (w["weapon"], w["weapon_form"]) == key and w["e2"]["epoch_id"] == epoch]
        rows = [s for s in samples if (s.weapon, s.weapon_form) == key and s.epoch == epoch]
        edges = [r for r in releases if (r["weapon"], r["weapon_form"]) == key and r["epoch_id"] == epoch]
        blocked = {}
        ref = group["forward_speed"]
        for d, stats in group["directions"].items():
            reasons = set()
            if not ref:
                reasons.add("missing_forward")
            if stats["overspeed"] and stats["overspeed"]["longest_s"]*1000 >= REQUIRED_MS:
                reasons.add("sustained_overspeed")
            if not stats["ordinary"]:
                reasons.add("missing_ordinary")
            if not stats["shift"]:
                reasons.add("missing_shift")
            for w in local:
                if w["direction"] != d:
                    continue
                kind = w["e2"]["kind"]
                if w["e2"].get("reference_exclusion"):
                    reasons.add("unstable_forward")
                if kind == "unverified":
                    reasons.add("invalid_window")
                elif w["error_deg"] > 5:
                    reasons.add("direction_error")
                if kind in ("applied", "vanilla"):
                    if stats["ordinary"] and w["speed"] <= stats["ordinary"]["average"]:
                        reasons.add("no_gain")
                    if ref and not .95 <= w["speed"]/ref <= 1.05:
                        reasons.add("speed_ratio")
                    if ref and len(d) == 2 and w["peak"]/ref > 1.05:
                        reasons.add("diagonal_peak")
            selected = [s for s in rows if s.direction == d and not s.god_mode]
            applied = [s for s in selected if s.applied]
            if any(s.applied and s.direction==d and s.ap_depleted for s in rows):
                reasons.add("ap_depleted")
            if any(s.applied and s.direction==d and s.ap_invalid for s in rows):
                reasons.add("ap_invalid")
            if any(s.direction==d and s.god_mode_debit for s in rows):
                reasons.add("god_mode_debit")
            if any(e2_conflict(s) for s in selected):
                reasons.add("conflicting_owner")
            if any(excess_writes(a,b) and b.direction == d for a,b in zip(rows, rows[1:])):
                reasons.add("excess_writes")
            if any(e2_command(s) in ("mismatch", "source_mismatch", "invalid") for s in applied):
                reasons.add("command_mismatch")
            if any(e2_command(s) == "unknown" for s in applied):
                reasons.add("no_command_proof")
            if applied:
                checks = [r for r in edges if r["direction"] == d]
                if not checks:
                    reasons.add("release_missing")
                if any(r["stopped"] is False for r in checks):
                    reasons.add("release_write")
                if any(r["stopped"] is None for r in checks):
                    reasons.add("release_unknown")
                ratios = [r["recovery_ratio"] for r in checks if r["recovery_ratio"] is not None]
                if checks and not ratios:
                    reasons.add("recovery_unknown")
                if any(not .95 <= ratio <= 1.05 for ratio in ratios):
                    reasons.add("recovery_ratio")
            for reason in sorted(reasons):
                blocked.setdefault(reason, []).append(d)
            stats["strict"] = strict_result(stats, selected, reasons)
        issues.append(dict(weapon=key[0], weapon_form=key[1], epoch_id=epoch, blockers=blocked))
    return dict(status="unverified", groups=issues, missing_weapon_data=not bool(groups),
                manual_checks=["camera_input", "terrain", "collision", "between_sample_writes"])


def e2_returns(samples):
    # The stock request can be declined, or accepted without entering sprint.
    results = []
    for i, s in enumerate(samples):
        if s.row.get("resumeAttempt") != "1":
            continue
        sent = s.row.get("request") == "1"
        item = dict(frame=s.frame, ms=s.ms, sent=sent, vanilla_ms=None,
                    source=s.row.get("returnSource") or "unknown",
                    outcome="unknown" if sent else "not_sent", reason="end_of_samples" if sent else None)
        results.append(item)
        if not sent:
            continue
        prior = s
        for j in range(i+1, len(samples)):
            b = samples[j]
            stop = ("gap" if prior.frame != b.prev or b.ms - prior.ms > 2.5*prior.interval else
                    "epoch" if b.epoch != s.epoch else "released" if b.row["sprint"] != "1" else
                    "direction" if b.direction != "F" else "weapon" if
                    (s.weapon, s.weapon_form) != (b.weapon, b.weapon_form) else b.invalid())
            if stop:
                item["reason"] = stop
                break
            if b.vanilla:
                item.update(outcome="vanilla_observed", vanilla_ms=b.ms-s.ms, reason=None)
                break
            if b.ms-s.ms >= 500:
                item.update(outcome="no_vanilla_500ms", reason=None)
                break
            prior = b
    return results


def session_aggregate(samples, groups, returns, releases):
    outcomes = Counter(r["outcome"] for r in returns)
    success = outcomes["vanilla_observed"]
    known = len(returns)-outcomes["unknown"]
    level = max(s.level for s in samples)
    coverage = Counter(s.row.get("measurementValidity", "unknown") for s in samples)
    excluded = Counter(s.row.get("exclusionReason") or "unknown" for s in samples
                       if s.row.get("measurementValidity") == "excluded")
    ratios = [r["recovery_ratio"] for r in releases if r["recovery_ratio"] is not None]
    return dict(runtime_validity=coverage, runtime_exclusions=excluded,
                terrain=Counter(s.row.get("slopeStatus") or "Unknown" for s in samples),
                collisions=Counter(s.row.get("collisionStatus") or "Unknown" for s in samples),
                highest_recorded_level=level, level_counts=Counter(s.level for s in samples),
                forward_return=dict(available="resumeAttempt" in samples[0].row,
                    attempts=len(returns), known=known, success=success, unknown=outcomes["unknown"],
                    by_source={k: Counter(r["outcome"] for r in returns if r["source"]==k)
                               for k in sorted({r["source"] for r in returns})},
                    not_sent=outcomes["not_sent"], no_vanilla=outcomes["no_vanilla_500ms"],
                    unknown_reasons=Counter(r["reason"] for r in returns if r["outcome"]=="unknown"),
                    known_rate=success/known if known else None,
                    overall_rate=success/len(returns) if returns else None),
                release=dict(total=len(releases), stopped=sum(r["stopped"] is True for r in releases),
                    leak=sum(r["stopped"] is False for r in releases),
                    unknown=sum(r["stopped"] is None for r in releases),
                    restored=sum(.95 <= x <= 1.05 for x in ratios),
                    recovery_failed=sum(not .95 <= x <= 1.05 for x in ratios),
                    recovery_unknown=len(releases)-len(ratios)),
                external=dict(samples=sum(s.row["external"]=="1" for s in samples),
                    writes=sum(s.applied and s.row["external"]=="1" for s in samples),
                    yield_states=Counter(s.row.get("yield", "unknown") for s in samples
                                         if s.row["external"]=="1")),
                anomalies=dict(excess_write_intervals=sum(excess_writes(a,b) for a,b in zip(samples,samples[1:])),
                    ap_depleted_writes=sum(s.applied and s.ap_depleted for s in samples),
                    ap_invalid_writes=sum(s.applied and s.ap_invalid for s in samples),
                    god_mode_debits=sum(s.god_mode_debit for s in samples),
                    ownership_conflicts=sum(e2_conflict(s) for s in samples),
                    application_during_suspension=sum(s.applied and (s.row["reason"]!="none" or
                        s.row["camera"]!="3P" or s.row["ground"]!="1") for s in samples),
                    failed_samples=sum(s.row["failure"]!="none" for s in samples)),
                outcomes=Counter(v["strict"]["result"] for g in groups for v in g["directions"].values()))


def compare_e2(windows, samples):
    if __package__:
        from .intervals import summarize
    else:
        from intervals import summarize
    commands, turns, turn_outcomes = {}, Counter(), Counter()
    for a, b in zip(samples, samples[1:]):
        if (a.frame == b.prev and a.epoch == b.epoch and b.ms - a.ms <= 2.5*a.interval and
                a.row["sprint"] == b.row["sprint"] == "1" and
                a.direction != b.direction and a.direction in DIRECTIONS and b.direction in DIRECTIONS):
            turns[f"{a.direction}>{b.direction}"] += 1
            turn_outcomes[f"{a.row['owner']}>{b.row['owner']}"] += 1
    for direction in DIRECTIONS:
        group = [s for s in samples if s.direction == direction]
        held = [s for s in group if s.row["sprint"] == "1"]
        excluded = Counter()
        for s in group:
            reason = next((s.row.get(k) for k in ("guard", "reason", "failure")
                           if s.row.get(k) not in (None, "", "0", "none")), None)
            if reason or s.invalid():
                excluded[reason or s.invalid()] += 1
            elif s.row["sprint"] == "1" and not (s.applied or s.vanilla):
                excluded["no_owner"] += 1
        commands[direction] = dict(samples=len(group), held=len(held),
            ordinary=sum(s.row["sprint"] == "0" and not s.vanilla and
                         s.row["state"] == "Running" for s in group),
            vanilla_held=sum(s.vanilla for s in held),
            vanilla=sum(s.vanilla for s in group), virtual=sum(s.virtual for s in group),
            applied=sum(s.applied for s in group), level5=sum(s.level >= 5 for s in group),
            overlap_blocked=sum(s.row["overlapBlocked"] == "1" for s in group),
            ownership_conflicts=sum(e2_conflict(s) for s in group),
            owners=Counter(s.row["owner"] for s in group),
            sources=Counter(s.row["source"] for s in group),
            commands=Counter(e2_command(s) for s in group if s.applied), excluded=excluded,
            changes_out=sum(n for transition, n in turns.items() if transition.startswith(direction + ">")))
    valid = []
    for w in windows:
        if w["failures"] or w["error_deg"] is None:
            w["e2"]["kind"] = "unverified"
        if w["e2"]["kind"] != "unverified":
            valid.append(w)
    ordinary = [w for w in valid if w["e2"]["kind"] == "ordinary" and w["error_deg"] <= 5]
    groups = []
    for weapon, form, epoch in dict.fromkeys((s.weapon, s.weapon_form, s.epoch) for s in samples
                                             if s.direction in DIRECTIONS):
        same = [w for w in valid if (w["weapon"], w["weapon_form"], w["e2"]["epoch_id"]) ==
                (weapon, form, epoch)]
        # Keep invalid trials in the direction table and fail/flag them there.
        # They must not supply a denominator for the other seven directions.
        baseline = weighted_speed([w for w in same if w["direction"] == "F" and
                                   w["vanilla"] and w["error_deg"] <= 5 and
                                   not w["e2"].get("reference_exclusion")])
        directions = {}
        for d in DIRECTIONS:
            local = [w for w in same if w["direction"] == d]
            base = e2_stats([w for w in local if w["e2"]["kind"] == "ordinary"])
            held_windows = [w for w in local if w["e2"]["kind"] in ("applied", "vanilla")]
            shift = e2_stats(held_windows)
            gain = shift["average"]/base["average"] if base and shift and base["average"] > 0 else None
            directions[d] = dict(ordinary=base, shift=shift,
                overspeed=overspeed(held_windows, baseline),
                ordinary_ratio=gain, increase_pct=(gain-1)*100 if gain is not None else None,
                forward_ratio=shift["average"]/baseline if baseline and shift else None,
                peak_forward_ratio=shift["peak"]/baseline if baseline and shift else None)
        groups.append(dict(weapon=weapon, weapon_form=form, epoch_id=epoch, forward_speed=baseline,
                           directions=directions, aggregate=speed_comparisons(directions, baseline)))
    for w in windows:
        for k in ("_speeds", "_errors", "_intervals"):
            del w["e2"][k]
    releases = e1_releases(samples, ordinary, "e2")
    returns = e2_returns(samples)
    level6 = e2_level6(groups, windows, samples, releases)
    intervals = summarize(samples, windows, releases)
    aggregate = session_aggregate(samples, groups, returns, releases)
    aggregate.update(interval_counts=intervals["counts"],
                     median_decrease_pct=intervals["median_decrease_pct"])
    return dict(stage=samples[0].row["e2Stage"], plugin_version=samples[0].row.get("pluginVersion"),
                commands=commands, groups=groups, forward_returns=returns, level6=level6,
                aggregate=aggregate, intervals=intervals,
                direction_changes=sum(turns.values()), transitions=turns, ownership_transitions=turn_outcomes,
                ownership_conflicts=sum(e2_conflict(s) for s in samples),
                double_owner=sum(s.applied and s.vanilla for s in samples),
                unverified_windows=len(windows)-len(valid), releases=releases,
                stopped=False if any(r["stopped"] is False for r in releases) else
                True if releases and all(r["stopped"] for r in releases) else None)


def compare(windows, weapon, form):
    same = [w for w in windows if w["weapon"] == weapon and w["weapon_form"] == form]
    forward = [w for w in same if w["direction"] == "F" and w["vanilla"] and not w["failures"]
               and w["error_deg"] is not None and w["error_deg"] <= 5.0 and not w["any_applied"]]
    baseline = weighted_speed(forward)
    result = {}
    for direction in DIRECTIONS:
        trials = [w for w in same if w["direction"] == direction]
        normal = weighted_speed([w for w in trials if not w["sprint"] and not w["failures"]])
        sprints = [w for w in trials if w["sprint"]]
        for w in sprints:
            ratio = w["speed"] / baseline if baseline else None
            w["ratio"] = ratio
            w["peak_ratio"] = w["peak"] / baseline if baseline else None
            w["faster_than_normal"] = w["speed"] > normal if normal is not None else None
            w["metrics_pass"] = (ratio is not None and 0.95 <= ratio <= 1.05
                                 and w["error_deg"] is not None and w["error_deg"] <= 5.0
                                 and (len(direction) == 1 or w["peak_ratio"] <= 1.05))
            if direction == "F":
                evidence = w["vanilla"] and not w["any_applied"]
            else:
                evidence = ((w["vanilla"] or w["virtual"]) and w["effective"] and
                            w["applied"] and w["observed"])
            w["evidence"] = evidence and not w["failures"] and not w["hybrid_error"]
        result[direction] = dict(normal_speed=normal, attempts=len(sprints),
                                 candidate=bool(sprints) and all(
                                     w["metrics_pass"] and w["evidence"] and w["faster_than_normal"]
                                     is True for w in sprints))
    return dict(weapon=weapon, weapon_form=form, baseline=baseline, directions=result,
                all_candidates=all(v["candidate"] for v in result.values()))


def compare_probe(windows):
    """Compare held B against unmodified B using only observed XY distance over time."""
    normal = {}
    probes = []
    for w in windows:
        if not w["back_probe"] or w["direction"] != "B":
            continue
        key = (w["backend"][0], w["weapon"], w["weapon_form"], tuple(w["gun_states"]), w["run"])
        clean = (not w["vanilla"] and not w["virtual"] and not w["effective"] and
                 not w["failures"] and w["error_deg"] is not None and w["error_deg"] <= 5.0)
        if not w["sprint"] and clean and not w["any_applied"] and w["speed"] > 0:
            normal.setdefault(key, []).append(w)
        if w["begin"]["sprint"] == "1" and not (w["vanilla"] or w["virtual"] or w["effective"]):
            probes.append((key, w, clean))
    for key, w, clean in probes:
        baseline = weighted_speed(normal.get(key))
        w["back_baseline"] = baseline
        w["back_ratio"] = w["speed"] / baseline if baseline else None
        w["target_delta_pct"] = 100.0 * (w["back_ratio"] / 1.5 - 1.0) if baseline else None
        # A command ratio is useful for finding overrides, but never proves acceleration.
        w["command_ratio"] = (w["engine_applied"] / w["original"]
                              if w["original"] and w["engine_applied"] is not None else None)
        w["applied_over_cap"] = (w["engine_applied"] / w["back_cap"]
                                 if w["back_cap"] and w["engine_applied"] is not None else None)
        source = w["controller_speed"] or w["learned_back"] or w["back_cap"]
        w["applied_over_source"] = (w["engine_applied"] / source
                                    if source and w["engine_applied"] is not None else None)
        w["probe_evidence"] = clean and w["probe_linked"] and baseline is not None


GUARD_FIELDS = ("reason", "gunState", "weapon", "weaponForm", "run", "flags", "actions",
                "inCombat", "ground", "vanilla", "callback", "buttons")
GUARD_SPEEDS = ("controllerSpeed", "filterSpeed", "requestedSpeed", "appliedSpeed")


def record_back_guard(groups, sample):
    """Keep suspended rows out of motion trials but preserve why they were suspended."""
    row = sample.row
    guard = row.get("guard") or "unreported"
    if guard not in groups:
        groups[guard] = dict(samples=0,
                             states={k: Counter() for k in GUARD_FIELDS if k in row},
                             speeds={k: dict(finite=0, positive=0) for k in GUARD_SPEEDS if k in row})
    group = groups[guard]
    group["samples"] += 1
    for key, values in group["states"].items():
        value = row[key] or "?"
        if key == "weaponForm":
            value = sample.weapon_form
        elif key in ("flags", "actions"):
            try:
                number = int(value, 16 if value.lower().startswith("0x") else 10)
                value = f"0x{number:08X}"
            except ValueError:
                value = "?"
        values[value] += 1
    for key, counts in group["speeds"].items():
        try:
            speed = float(row[key])
        except ValueError:
            continue
        if math.isfinite(speed):
            counts["finite"] += 1
            counts["positive"] += int(speed > 0)


def show_back_guards(groups):
    if not groups:
        return
    print("후방+질주 입력의 가드별 표본 수. 속도 열은 양수/유한값 개수이며 누락된 열은 생략합니다.")
    for guard, group in sorted(groups.items(), key=lambda item: -item[1]["samples"]):
        parts = []
        for field, counts in group["states"].items():
            top = [f"{k}({n})" for k, n in counts.most_common(4)]
            if len(counts) > 4:
                top.append(f"+{len(counts)-4}종")
            parts.append(f"{field}={','.join(top)}")
        print(f"  guard={guard} n={group['samples']}", *parts)
        print("   ", *(f"{k}={v['positive']}/{v['finite']}" for k, v in group["speeds"].items()))


def analyze(source, live=False):
    path = locate(Path(source), allow_log=True)
    info = journal(path)
    expected = SESSION.fullmatch(path.name)
    session = expected[1] if expected else ""
    if not path.is_file() and info:
        return dict(session=session, journal=info, has_samples=False)
    counts, breaks, failures, reasons, alerts = (Counter() for _ in range(5))
    guards, back_reasons, calls = Counter(), Counter(), {}
    back_guards = {}
    e1_samples, e2_samples = [], []
    windows, block, events = [], [], []

    def finish():
        if block:
            window = measure(block)
            if window:
                windows.append(window)
            else:
                breaks["short_segments"] += 1
            block.clear()

    last = None
    incomplete_tail = False
    def lines(handle):
        nonlocal incomplete_tail
        for line in handle:
            if live and not line.endswith("\n"):
                incomplete_tail = True
                break
            yield line
    with path.open(encoding="utf-8-sig", newline="") as handle:
        reader = csv.DictReader(lines(handle), strict=True)
        headers = reader.fieldnames or []
        if FIELDS - set(headers) or len(headers) != len(set(headers)):
            raise ValueError("CSV 헤더 중복 또는 필수 열 누락")
        for row in reader:
            if None in row or None in row.values():
                raise ValueError(f"불완전한 CSV 행 {reader.line_num}")
            if not row["session"] or (session and row["session"] != session):
                raise ValueError(f"세션 불일치 — 행 {reader.line_num}")
            session = row["session"]
            try:
                cur = Sample(row)
            except (ValueError, OverflowError) as exc:
                raise ValueError(f"CSV 행 {reader.line_num} 오류 — {exc}") from exc
            if last and (last.ms >= cur.ms or last.frame >= cur.frame):
                raise ValueError(f"프레임 또는 시간 역행 — 행 {reader.line_num}")
            if last and last.row["experiment"] != row["experiment"]:
                raise ValueError(f"실험 번호 혼합 — 행 {reader.line_num}")
            if last and last.row["backend"] != row["backend"]:
                raise ValueError(f"이동 방식 혼합 — 행 {reader.line_num}")
            if cur.e2 and last and last.row["e2Stage"] != row["e2Stage"]:
                raise ValueError(f"E2 실험 단계 혼합 — 행 {reader.line_num}")
            if cur.e2:
                if last and last.row.get("pluginVersion") != row.get("pluginVersion"):
                    raise ValueError(f"E2 플러그인 버전 혼합 — 행 {reader.line_num}")
                if last and cur.e3 and last.row["activePreset"] != row["activePreset"]:
                    raise ValueError(f"E3 프리셋 혼합 — 행 {reader.line_num}")
                cur.trial = last.trial if last and held_bout(last, cur) else cur.frame
            if (not last or cur.key != last.key or any(last.row.get(k) != row.get(k) for k in
                    ("state", "sprint", "failure", "reason", "camera", "ground", "external", "gunState", "guard"))):
                events.append(cur.event())
            last = cur
            counts["samples"] += 1
            if cur.god_mode:
                counts["god_mode"] += 1
                if cur.god_mode_debit:
                    alerts["god_mode_debit"] += 1
                if cur.applied and cur.ap_invalid:
                    alerts["ap_invalid"] += 1
            counts["applied"] += int(cur.applied)
            counts["sprint_request"] += int(cur.request)
            counts["3P"] += int(row["camera"] == "3P")
            counts["held"] += int(row["sprint"] == "1")
            counts["B"] += int(cur.direction == "B")
            counts["B_held"] += int(cur.direction == "B" and row["sprint"] == "1")
            counts["vanilla"] += int(cur.vanilla)
            counts["virtual"] += int(cur.virtual)
            counts["callback_seen"] += int(row.get("callback") == "1")
            counts["level5"] += int(cur.level >= 5)
            for k in COUNTERS:
                if k in row:
                    value = int(row[k])
                    if value < calls.get(k, 0):
                        raise ValueError(f"호출 횟수 역행 — {k} 행 {reader.line_num}")
                    calls[k] = value
            if row.get("guard") not in (None, "none", "0"):
                guards[row["guard"]] += 1
            if row["failure"] != "none":
                failures[row["failure"]] += 1
            if row["reason"] != "none":
                reasons[row["reason"]] += 1
            invalid = cur.invalid()
            if cur.e1:
                e1_samples.append(cur)
            if cur.e2:
                e2_samples.append(cur)
            if cur.direction == "B" and row["sprint"] == "1":
                record_back_guard(back_guards, cur)
                cause = next((row.get(k) for k in ("guard", "reason", "failure")
                              if row.get(k) not in (None, "", "0", "none")), None)
                back_reasons[cause or invalid or row["state"]] += 1
            if cur.e2:
                if e2_conflict(cur):
                    alerts["e2_conflict"] += 1
                elif cur.applied and invalid:
                    alerts[invalid] += 1
            elif cur.applied and cur.e1:
                if (invalid or cur.direction not in E1_DIRECTIONS or row["sprint"] != "1" or
                        cur.effective or cur.vanilla or cur.virtual or row["state"] != "E1"):
                    alerts[invalid or "e1_conflict"] += 1
            elif cur.applied and cur.probe:
                if (invalid or cur.direction != "B" or row["sprint"] != "1" or
                        cur.effective or cur.vanilla or cur.virtual):
                    alerts[invalid or "probe_conflict"] += 1
            elif cur.applied and (invalid or cur.ap_depleted or not cur.effective):
                alerts[invalid or ("ap_depleted" if cur.ap_depleted else "not_effective")] += 1
            if cur.hybrid_error:
                alerts["virtual_without_held_input_or_conflict"] += 1
            if cur.transient:
                counts["inertia_"+cur.phase] += 1
                invalid = invalid or "inertia_"+cur.phase
            # Free sprint observations remain available in telemetry. They cannot
            # supply an ordinary-cost reference or a strict movement trial.
            if cur.god_mode:
                invalid = invalid or "god_mode"
            stop = invalid or (interrupted(block[0], block[-1], cur) if block else None)
            if stop:
                breaks[stop] += 1
                finish()
            if not invalid:
                block.append(cur)
        finish()
    if not last:
        if info:
            return dict(session=session, journal=info, has_samples=False)
        raise ValueError("CSV 표본 없음")
    compare_probe(windows)
    normal = [w for w in windows if not w["back_probe"] and "e1" not in w and "e2" not in w]
    gear = sorted({(w["weapon"], w["weapon_form"]) for w in normal})
    groups = {f"{weapon}/{form}": compare(normal, weapon, form) for weapon, form in gear}
    extra = {}
    if last.e3:
        if __package__:
            from .inertia import analyze_e3, read_burst
            from .forward_trials import analyze_forward
        else:
            from inertia import analyze_e3, read_burst
            from forward_trials import analyze_forward
        burst_data = read_burst(path, e2_samples, live)
        extra["e3"] = analyze_e3(path, e2_samples, live, burst_data)
        extra["forward"] = analyze_forward(path,e2_samples,live,extra["e3"],windows,burst_data)
        sidecar=path.with_suffix(".transitions.csv")
        if last.row.get("animationMode") and sidecar.is_file() and sidecar.stat().st_size:
            if __package__:
                from .e4_trials import analyze as review
            else:
                from e4_trials import analyze as review
            try:
                result=review(sidecar)
                if (result["session"]!=session or result["version"]!=last.row["pluginVersion"] or
                    result["mode"]!=last.row["forwardMode"] or result["release"]!=last.row.get("releaseTag")):
                    raise ValueError("E4 session or version mismatch")
                extra["integration"]={k:result[k] for k in ("release","findings","vanilla_forward_rises","vanilla_rise_contexts")}
                extra["integration"]["animation"]={k:v for k,v in result["animation"].items() if k not in ("requests","cases")}
                extra["integration"]["ap"]={k:v for k,v in result["ap_verification"].items() if k!="block_trials"}
                extra["integration"]["movement_max_sample_level"]=max(int(x.row["level"]) for x in e2_samples)
            except (ValueError,OSError,csv.Error) as exc:
                extra["integration"]={"unavailable":str(exc)}
    return dict(session=session, experiment=last.row["experiment"], events=events, **extra,
                incomplete_tail=incomplete_tail, through=last.row.get("timestamp"),
                **({"e1": compare_e1(windows, e1_samples)} if last.e1 else {}),
                **({"e2": compare_e2(windows, e2_samples)} if last.e2 else {}),
                journal=info, has_samples=True, calls=calls, guards=guards,
                back_probe=last.probe, backend=last.row["backend"], back_held=back_reasons,
                counts=counts, breaks=breaks, failures=failures, back_guards=back_guards,
                reasons=reasons, unsafe_application=alerts, groups=groups, windows=windows)


def fmt(n):
    return "-" if n is None else f"{n:.3f}"


def show_e1(summary):
    for direction, stats in summary["commands"].items():
        print(direction, "질주 입력 표본", stats["held"], "L5", stats["level5"], dict(stats["outcomes"]))
    print("E1 좌표 실측. 진입 0.5초를 제외한 연속 2초 이상만 집계합니다.")
    print("카메라·배우 값은 안정 구간 시작 시점 대비 최대 수평 회전각입니다.")
    print("측면 적용 표본 수 (fallback 1.25배, calibrated 전방 요청 상한, mismatch 명령 불일치)")
    for direction, totals in summary["side_commands"].items():
        print(direction, dict(totals))
    if not summary["groups"]:
        print("B/L/R 비교 구간 없음")
    for group in summary["groups"]:
        print(f"weapon={group['weapon']}/{group['weapon_form']} gunState={group['gun_state']}",
              f"run={group['run']} 전방 바닐라={fmt(group['forward_speed'])}")
        print("방향 일반속도 적용속도 일반대비 전방대비 오차° 카메라° 배우° 일반/적용 구간 수")
        for direction, data in group["directions"].items():
            print(direction, *(fmt(data[k]) for k in ("ordinary_speed", "applied_speed",
                  "ordinary_ratio", "forward_ratio", "error_deg", "camera_yaw_deg", "actor_yaw_deg")),
                  f"{data['ordinary_windows']}/{data['applied_windows']}")
    show_releases(summary)


def show_releases(summary):
    label = {None: "unknown", True: "확인", False: "쓰기 감지"}
    print("질주 입력 해제 표본 이후 추가 쓰기 중단", label[summary["stopped"]])
    if not summary["releases"]:
        print("해제 후 일반 이동 복귀 속도 unknown")
    for r in summary["releases"]:
        print(f"{r['direction']} {r['ms']:.0f}ms", "쓰기 중단", label[r["stopped"]],
              f"관측 {r['checked_ms']:.0f}ms", "복귀 속도",
              fmt(r["recovery_speed"]) if r["recovery_speed"] is not None else "unknown",
              "이전 일반 이동 대비",
              fmt(r["recovery_ratio"]) if r["recovery_ratio"] is not None else "unknown")
    print("미측정 값은 - 또는 unknown으로 표시합니다. 회전 입력·장애물·경사는 별도 확인하세요.")


def show_e2(summary, windows):
    if __package__:
        from .intervals import show as show_intervals
    else:
        from intervals import show as show_intervals
    print("E2", summary["stage"], "플러그인", summary["plugin_version"] or "unknown",
          "질주 입력 유지 중 방향 전환", summary["direction_changes"],
          dict(summary["transitions"]))
    print("방향 전환 시 제어 주체", dict(summary["ownership_transitions"]))
    agg = summary["aggregate"]
    resume = agg["forward_return"]
    print("전방 복귀", resume["success"], "/", resume["attempts"], "미확인", resume["unknown"],
          "미전달", resume["not_sent"], "500ms 미진입", resume["no_vanilla"],
          "성공률(확인분/전체)", fmt(resume["known_rate"]), fmt(resume["overall_rate"]),
          "미확인 사유", dict(resume["unknown_reasons"]))
    print("전방 복귀 경로별 결과", {k:dict(v) for k,v in resume["by_source"].items()})
    print("해제 복귀", agg["release"], "외부 이동", agg["external"])
    print("최고 기록 Level", agg["highest_recorded_level"], "이상", agg["anomalies"],
          "방향별 수치 판정 수", dict(agg["outcomes"]))
    print("런타임 측정 분류", dict(agg["runtime_validity"]), "제외 사유", dict(agg["runtime_exclusions"]))
    print("경사", dict(agg["terrain"]), "충돌", dict(agg["collisions"]))
    print("바닐라와 E2 동시 적용 표본", summary["double_owner"], "제어 주체 불일치",
          summary["ownership_conflicts"], "증거 부족 구간", summary["unverified_windows"])
    print("방향 전체 일반 질주입력 바닐라 가상 E2 L5 중복차단 제어불일치 명령·출처·제외 사유")
    for d, values in summary["commands"].items():
        print(d, *(values[k] for k in ("samples", "ordinary", "held", "vanilla", "virtual", "applied", "level5",
                                      "overlap_blocked", "ownership_conflicts")),
              dict(values["commands"]), dict(values["sources"]), dict(values["excluded"]))
    print("0.5초 제외 후 연속 2초 이상을 독립 계산합니다. 평균은 XY 거리/시간, P95는 인접 표본의 방향 오차입니다.")
    print("실측은 좌표 이동을 뜻합니다. NUMERIC PASS는 수치만 충족하며 화면·평지·충돌 확인이 남습니다.")
    for g in summary["groups"]:
        print(f"weapon={g['weapon']}/{g['weapon_form']} epoch={g['epoch_id'] or 'unknown'} 전방 바닐라={fmt(g['forward_speed'])}")
        print("방향 일반 Shift 증가율% 전방비 오차° P95° 유효구간 반복 최장초 안정실측 L5표본 수치판정 사유")
        for d, v in g["directions"].items():
            normal, shift, result = v["ordinary"] or {}, v["shift"] or {}, v["strict"]
            print(d, fmt(normal.get("average")), fmt(shift.get("average")), fmt(v["increase_pct"]),
                  fmt(v["forward_ratio"]), fmt(shift.get("error_deg")), fmt(shift.get("error_p95_deg")),
                  shift.get("windows", 0), shift.get("trials", 0), fmt(shift.get("longest_s")),
                  "확인" if result["observed"] else "미확인", result["level5_samples"], result["result"],
                  " · ".join(L6_LABELS[k] for k in result["reasons"]) or "화면 확인 필요")
        print("방향 일반 중앙/최고, Shift 중앙/최고, 최고/전방, 105% 초과 최장초")
        for d, v in g["directions"].items():
            print(d, *(fmt((v[k] or {}).get(field)) for k in ("ordinary","shift") for field in ("median","peak")),
                  fmt(v["peak_forward_ratio"]), fmt((v["overspeed"] or {}).get("longest_s")))
        a = g["aggregate"]
        print("측정 방향 수", a["directions"], "최대 절대편차%", fmt(a["max_abs_deviation_pct"]),
              "표준편차", fmt(a["stddev"]), "좌우·전후 비대칭%(차이/두 속도 평균)",
              fmt((a["left_right"] or {}).get("pct")), fmt((a["forward_backward"] or {}).get("pct")),
              "대각 최고 105% 초과", a["diagonal_overspeed"] if a["diagonal_tested"] else "unknown")
    print("시작ms 종료ms 방향 종류 주체 목표° 실제° 오차° 목표단위X Y vx vy 전후속도 좌우속도 카메라° 배우°")
    for w in windows:
        e = w["e2"]
        print(round(w["start_ms"]), round(w["end_ms"]), w["direction"], e["kind"], e["owner"],
              fmt(e["desired_deg"]), fmt(w["actual_deg"]), fmt(w["error_deg"]),
              *(fmt(e[k]) for k in ("target_unit_x", "target_unit_y", "vx", "vy", "forward_speed", "right_speed",
                                    "camera_yaw_deg", "actor_yaw_deg")))
    show_releases(summary)
    show_intervals(summary["intervals"])
    if summary["level6"]["missing_weapon_data"]:
        print("Level 6 미검증. 장비별 방향 입력 자료가 없습니다.")
    for gear in summary["level6"]["groups"]:
        reasons = [f"{L6_LABELS[code]}({','.join(dirs)})" for code, dirs in gear["blockers"].items()]
        print(f"Level 6 미검증 {gear['weapon']}/{gear['weapon_form']}", " · ".join(reasons) or "화면 확인 필요")
    print("시선 입력·지형·충돌·CSV 표본 사이의 중복 쓰기는 직접 확인하세요. Level 6을 자동 판정하지 않습니다.")


def show(report):
    show_journal(report["journal"], report["has_samples"])
    if "integration" in report:
        print("E4",report["integration"])
    if report.get("incomplete_tail"):
        print("기록 중인 마지막 행은 제외했습니다. 마지막 완전한 표본", report.get("through"))
    if not report["has_samples"]:
        return
    print(f"WOF  {report['session']}   Experiment={report['experiment']} Backend={report['backend']}")
    if report["calls"]:
        print("마지막 CSV 표본까지의 누적 호출 횟수", report["calls"])
    print("표본 집계 (호출 횟수와 별도)")
    for name in ("counts", "back_held", "breaks", "failures", "reasons", "guards", "unsafe_application"):
        print(name, dict(report[name]))
    show_back_guards(report["back_guards"])
    if "e2" in report:
        if "e3" in report:
            if __package__:
                from .inertia import show_e3
            else:
                from inertia import show_e3
            show_e3(report["e3"])
            if __package__:
                from .forward_trials import show_forward
            else:
                from forward_trials import show_forward
            show_forward(report["forward"])
        show_e2(report["e2"], report["windows"])
        return
    if "e1" in report:
        show_e1(report["e1"])
    if report["back_probe"]:
        print("후방 진단 목표 1.50배. 같은 무기·자세·달리기 상태의 S를 기준으로 비교합니다.")
        trials = [w for w in report["windows"] if "back_ratio" in w]
        if not trials and report["back_guards"] and all(
                set(group["states"]["reason"]).isdisjoint(("none", "?"))
                for group in report["back_guards"].values()):
            print("후방+질주 입력이 감지된 모든 표본에서 개입이 중단됐습니다. 가드와 중단 사유를 확인하세요.")
        elif not trials:
            print("유효한 Shift+S 구간 없음. 평지에서 시선을 고정하고 S와 Shift+S를 각각 4초 이상 유지하세요.")
        for w in trials:
            print(f"{w['start_ms']:.0f}-{w['end_ms']:.0f} ms",
                  "S 좌표속도", fmt(w["back_baseline"]), "Shift+S 좌표속도", fmt(w["speed"]),
                  "좌표 속도비", fmt(w["back_ratio"]), "목표 대비 편차(%)", fmt(w["target_delta_pct"]),
                  "적용/원래값", fmt(w["command_ratio"]),
                  "적용/기준", fmt(w["applied_over_source"]), "엔진 요청", fmt(w["controller_speed"]),
                  "학습값", fmt(w["learned_back"]), "후방 한도", fmt(w["back_cap"]), "필터값", fmt(w["filter_speed"]),
                  "적용·좌표 연결 확인" if w["probe_evidence"] else "기준·적용·방향 증거 부족")
            if w["back_ratio"] is not None and w["back_ratio"] <= 1:
                print("  이 구간의 평균 좌표속도는 일반 후방 이동보다 증가하지 않았습니다.")
    for group in report["groups"].values():
        print(f"weapon={group['weapon']}  weaponForm={group['weapon_form']}  전방 기준={fmt(group['baseline'])}")
        print("방향  비질주속도  질주구간수  수치·증거 후보")
        for direction, d in group["directions"].items():
            print(f"{direction:>3}   {fmt(d['normal_speed']):>8}   {d['attempts']:4}        {d['candidate']}")
    print("시작ms 종료ms 무기상태/Form 총기상태 방향 입력 원래값 요청값 적용값 좌표속도 평균비 최고비 오차° AP소모/s 판정")
    for w in report["windows"]:
        status = "비질주"
        if "e1" in w:
            status = w["e1"]["kind"]
        elif w["back_probe"]:
            status = "후방 진단" if "back_ratio" in w else "대조"
        elif w["sprint"]:
            if w["ratio"] is None:
                status = "전방 기준 없음"
            elif not w["metrics_pass"] or w["faster_than_normal"] is False:
                status = "수치 미달"
            elif not w["evidence"] or w["faster_than_normal"] is None:
                status = "증거 부족"
            else:
                status = "수치 충족"
        print(int(w["start_ms"]), int(w["end_ms"]), f"{w['weapon']}/{w['weapon_form']}",
              w["gun_states"], w["direction"],
              "Shift" if w["begin"]["sprint"] == "1" else "일반", fmt(w["original"]), fmt(w["requested"]),
              fmt(w["engine_applied"]), fmt(w["speed"]), fmt(w.get("ratio")),
              fmt(w.get("peak_ratio")), fmt(w["error_deg"]), fmt(w["ap_per_s"]), status,
              " ".join(w["failures"]))
    print("평지·충돌·장비·대각선 최고비·AP는 직접 검토하세요. 검증 Level을 자동 승격하지 않습니다.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", nargs="?", type=Path, default=session_dir(),
                        help="WOF CSV, 로그 또는 세션 폴더 (기본값은 최신 세션)")
    parser.add_argument("--json", action="store_true", help="JSON을 표준 출력으로 전송")
    parser.add_argument("--live", action="store_true", help="실행 중 끝에 줄바꿈이 없는 마지막 행만 제외")
    args = parser.parse_args()
    try:
        result = analyze(args.source, live=args.live)
        if args.json:
            print(json.dumps(result, allow_nan=False, indent=2))
        else:
            show(result)
    except (OSError, ValueError, csv.Error, OverflowError) as exc:
        print(f"WOF 분석 오류 — {exc}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
